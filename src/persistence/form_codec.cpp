#include "module_reference.hpp"
#include "../core/trend_numbers.hpp"
#include <dcl/component_graph.hpp>
#include <dcl/persistence.hpp>
#include <dcl/form_fragments.hpp>
#include "value_conversion.hpp"
#include "frame_identity.hpp"
#include "form_tab_order.hpp"
#include "../form_files/file_bytes.hpp"
#include "../form_files/form_path.hpp"
#include "gesture_library.hpp"
#include "json_string.hpp"
#include "../core/file_dialog_validation.hpp"
#include "../core/geometry_value.hpp"
#include "../core/presentation_values.hpp"
#include "component_closure.hpp"
#include "opaque_form_access.hpp"
#include "validation_dependencies.hpp"
#include <json.hpp>
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <mutex>
#include <climits>
#include <limits>
#include <map>
#include <set>
#include <ranges>
#include <tuple>

namespace Dcl
{
	std::string Detail::FrameMemberId(std::string_view Instance, std::string_view Local)
	{
		const auto Input = std::string(Instance) + std::string(Local);
		std::array<unsigned char, 32> Hash{};
		if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(Input.data())),
				static_cast<ULONG>(Input.size()), Hash.data(), static_cast<ULONG>(Hash.size())) < 0)
			throw std::runtime_error("Cannot derive frame member identity.");
		constexpr std::string_view Hex = "0123456789abcdef";
		std::string Result;
		for (std::size_t I = 0; I < 16; ++I)
		{
			Result += Hex[Hash[I] >> 4];
			Result += Hex[Hash[I] & 15];
		}
		return Result;
	}

	std::span<const TFormOpaqueEntry> TFormOpaquePayload::GetProperties() const noexcept
	{
		return Storage_->Properties;
	}

	std::span<const TFormOpaqueEntry> TFormOpaquePayload::GetEvents() const noexcept
	{
		return Storage_->Events;
	}

	std::span<const TFormOpaqueReference> TFormOpaquePayload::GetReferences() const noexcept
	{
		return Storage_->References;
	}

	bool TFormOpaquePayload::operator==(const TFormOpaquePayload& Other) const
	{
		if (Storage_ == Other.Storage_)
			return true;
		const auto& A = *Storage_;
		const auto& B = *Other.Storage_;
		if (A.Bytes(A.ClassToken) != B.Bytes(B.ClassToken) || A.Bytes(A.EventsObject) != B.Bytes(B.EventsObject) ||
			!std::ranges::equal(A.References, B.References,
				[](const auto& L, const auto& R)
				{
					return L.GetPath() == R.GetPath() && L.GetId() == R.GetId();
				}))
			return false;
		auto Left = A.PropertiesObject.Begin;
		auto Right = B.PropertiesObject.Begin;
		for (std::size_t Index = 0; Index < A.ReferenceTokens.size(); ++Index)
		{
			const auto& First = A.ReferenceTokens[Index].Span;
			const auto& Second = B.ReferenceTokens[Index].Span;
			if (A.Bytes({ Left, First.Begin }) != B.Bytes({ Right, Second.Begin }))
				return false;
			Left = First.End;
			Right = Second.End;
		}
		if (A.Bytes({ Left, A.PropertiesObject.End }) != B.Bytes({ Right, B.PropertiesObject.End }))
			return false;
		return true;
	}

	TFormDocument::TFormDocument()
		: Data_(std::make_unique<TFormDocumentData>())
	{
	}

	TFormDocument::~TFormDocument() = default;
	TFormDocument::TFormDocument(TFormDocument&&) noexcept = default;
	TFormDocument& TFormDocument::operator=(TFormDocument&&) noexcept = default;

	TFormDocument::TFormDocument(const TFormDocument& Other)
		: Data_(Other.Data_ ? std::make_unique<TFormDocumentData>(*Other.Data_) : nullptr)
	{
	}

	TFormDocument& TFormDocument::operator=(const TFormDocument& Other)
	{
		auto Prepared = Other.Data_ ? std::make_unique<TFormDocumentData>(*Other.Data_) : nullptr;
		Data_.swap(Prepared);
		return *this;
	}

	TFormDocumentData& TFormDocument::GetData()
	{
		if (!Data_)
		{
			throw std::logic_error("Form document was moved.");
		}
		return *Data_;
	}

	const TFormDocumentData& TFormDocument::GetData() const
	{
		if (!Data_)
		{
			throw std::logic_error("Form document was moved.");
		}
		return *Data_;
	}

	bool TFormDocument::operator==(const TFormDocument& Other) const
	{
		return Data_ && Other.Data_ ? *Data_ == *Other.Data_ : Data_ == Other.Data_;
	}

	namespace
	{
		std::span<const TClassDescriptor* const> RegisteredCatalogClasses(
			const TClassRegistry& Origin, std::span<const TClassDescriptor* const> Classes)
		{
			for (const auto* Type : Classes)
				if (!Type || Origin.Find(Type->GetName()) != Type)
					throw std::invalid_argument("Catalog requires exact classes from its origin registry.");
			return Classes;
		}
	}

	struct Detail::TContextualClasses
	{
		std::mutex Mutex;
		std::map<std::pair<const TClassDescriptor*, const TClassDescriptor*>, TClassDescriptor> Types;
	};

	const TClassDescriptor& TFormClassCatalog::PropertyClass(const TClassDescriptor& Child, const TClassDescriptor* Parent) const
	{
		const auto* Added = Parent ? Parent->GetChildProperties() : nullptr;
		if (!Added)
			return Child;
		std::lock_guard Lock(Contextual_->Mutex);
		return Contextual_->Types.try_emplace(std::pair{ &Child, Added }, Child, *Added).first->second;
	}

	const TClassDescriptor& TFormClassCatalog::PropertyClass(const TFormDocumentData& Data, const TFormNode& Node) const
	{
		const auto* Type = Find(Node.Class);
		if (!Type)
			throw std::invalid_argument("Unavailable component class.");
		if (Node.Parent.Id)
		{
			const auto Parent = std::find_if(Data.Nodes.begin(), Data.Nodes.end(),
				[&](const auto& Item)
				{
					return Item.Id == *Node.Parent.Id;
				});
			if (Parent != Data.Nodes.end())
				return PropertyClass(*Type, Find(Parent->Class));
		}
		return PropertyClass(*Type, Find(Node.FragmentParentClass));
	}

	TFormClassCatalog::TFormClassCatalog(const TClassRegistry& Origin, std::span<const TClassDescriptor* const> Classes)
		: TFormClassCatalog(RegisteredCatalogClasses(Origin, Classes))
	{
		Modules_ = Origin.Modules_;
		KnownClasses_.clear();
		KnownClasses_.reserve(Origin.GetClassCount());
		for (std::size_t I = 0; I < Origin.GetClassCount(); ++I)
			KnownClasses_.push_back(&Origin.GetClass(I));
	}

	TFormClassCatalog::TFormClassCatalog(std::span<const TClassDescriptor* const> Classes)
		: Classes_(Classes.begin(), Classes.end())
		, KnownClasses_(0)
		, Contextual_(std::make_shared<Detail::TContextualClasses>())
	{
		for (std::size_t Index = 0; Index < Classes_.size(); ++Index)
		{
			if (!Classes_[Index])
			{
				throw std::invalid_argument("Catalog class cannot be null.");
			}
			for (std::size_t Previous = 0; Previous < Index; ++Previous)
			{
				if (Classes_[Previous]->GetName() == Classes_[Index]->GetName())
				{
					throw std::invalid_argument("Duplicate eligible class name.");
				}
			}
			(void)Classes_[Index]->PreparePersistentValues();
			for (auto* Type = Classes_[Index]; Type; Type = Type->GetBase())
				if (std::find(KnownClasses_.begin(), KnownClasses_.end(), Type) == KnownClasses_.end())
					KnownClasses_.push_back(Type);
		}
	}

	const TClassDescriptor* TFormClassCatalog::Find(std::string_view Name) const noexcept
	{
		for (const auto* Type : Classes_)
		{
			if (Type->GetName() == Name)
			{
				return Type;
			}
		}
		return nullptr;
	}

	TFormClassStatus TFormClassCatalog::Classify(std::string_view Name) const noexcept
	{
		if (Find(Name))
			return TFormClassStatus::Available;
		for (const auto* Type : KnownClasses_)
			if (Type->GetName() == Name)
				return TFormClassStatus::Ineligible;
		return TFormClassStatus::Unknown;
	}

	TFormDiagnostic::TFormDiagnostic(TFormErrorCode Error, std::string_view Pointer, std::string_view Id, std::string_view Wanted,
		std::string_view Found, std::optional<std::size_t> Position, std::exception_ptr Exception)
		: Code(Error)
		, Path(Pointer)
		, ComponentId(Id)
		, ComponentClass("")
		, Expected(Wanted)
		, Actual(Found)
		, Byte(Position)
		, Cause(Exception)
	{
	}

	TFormError::TFormError(TFormDiagnostic Diagnostic)
		: Diagnostic_(std::make_shared<const TFormDiagnostic>(Diagnostic))
	{
	}

	const TFormDiagnostic& TFormError::GetDiagnostic() const noexcept
	{
		return *Diagnostic_;
	}

	const char* TFormError::what() const noexcept
	{
		return Diagnostic_->Expected.c_str();
	}

	namespace
	{
		using E = TFormErrorCode;

		[[noreturn]] void Fail(E Code, std::string_view Path, std::string_view Expected, std::string_view Actual = {}, std::string_view Id = {},
			std::exception_ptr Cause = {}, std::optional<std::size_t> Byte = {})
		{
			throw TFormError(TFormDiagnostic(Code, Path, Id, Expected, Actual, Byte, Cause));
		}

		[[noreturn]] void WithClass(const TFormError& Error, std::string_view Id, std::string_view Class)
		{
			auto Diagnostic = Error.GetDiagnostic();
			if (Diagnostic.ComponentId.empty())
				Diagnostic.ComponentId = Id;
			if (Diagnostic.ComponentClass.empty())
				Diagnostic.ComponentClass = Class;
			throw TFormError(Diagnostic);
		}

		std::string PathKey(std::string_view Base, std::string_view Key)
		{
			std::string Result(Base);
			Result += '/';
			for (const char C : Key)
			{
				if (C == '~')
				{
					Result += "~0";
				}
				else if (C == '/')
				{
					Result += "~1";
				}
				else
				{
					Result += C;
				}
			}
			return std::string(Result);
		}

		std::string PathIndex(std::string_view Base, std::size_t Index)
		{
			const auto Number = std::to_string(Index);
			return PathKey(Base, Number);
		}

		void CheckLimits(const TFormLimits& Limits)
		{
			const TFormLimits Hard;
			const std::array<std::pair<std::size_t, std::size_t>, 12> Pairs{ { { Limits.ImageDimension, Hard.ImageDimension },
				{ Limits.PngBytes, Hard.PngBytes }, { Limits.InputBytes, (std::numeric_limits<std::size_t>::max)() },
				{ Limits.JsonDepth, Hard.JsonDepth }, { Limits.Components, Hard.Components }, { Limits.OwnershipDepth, Hard.OwnershipDepth },
				{ Limits.ContainerEntries, Hard.ContainerEntries }, { Limits.PropertyEntries, Hard.PropertyEntries },
				{ Limits.EventEntries, Hard.EventEntries }, { Limits.StringBytes, Hard.StringBytes }, { Limits.NameBytes, Hard.NameBytes },
				{ Limits.SymbolBytes, Hard.SymbolBytes } } };
			for (const auto [Value, Maximum] : Pairs)
			{
				if (!Value || Value > Maximum)
				{
					Fail(E::InvalidLimits, "", "Positive limits at or below hard bounds");
				}
			}
		}

		void Bound(std::size_t Count, std::size_t Limit, std::string_view Path)
		{
			if (Count > Limit)
			{
				Fail(E::LimitExceeded, Path, "Value within inclusive limit", std::to_string(Count));
			}
		}

		std::wstring DecodeUtf8(std::string_view Text, std::string_view Path)
		{
			std::wstring Result(L"");
			for (std::size_t Index = 0; Index < Text.size();)
			{
				const auto First = static_cast<unsigned char>(Text[Index++]);
				std::uint32_t Point = First;
				unsigned More = 0;
				std::uint32_t Minimum = 0;
				if (First <= 0x7F)
				{
				}
				else if (First >= 0xC2 && First <= 0xDF)
				{
					More = 1;
					Point &= 0x1F;
					Minimum = 0x80;
				}
				else if (First >= 0xE0 && First <= 0xEF)
				{
					More = 2;
					Point &= 0x0F;
					Minimum = 0x800;
				}
				else if (First >= 0xF0 && First <= 0xF4)
				{
					More = 3;
					Point &= 7;
					Minimum = 0x10000;
				}
				else
				{
					Fail(E::InvalidUnicode, Path, "Valid UTF-8");
				}
				if (More > Text.size() - Index)
				{
					Fail(E::InvalidUnicode, Path, "Complete UTF-8 sequence");
				}
				while (More--)
				{
					const auto Next = static_cast<unsigned char>(Text[Index++]);
					if ((Next & 0xC0) != 0x80)
					{
						Fail(E::InvalidUnicode, Path, "UTF-8 continuation");
					}
					Point = (Point << 6) | (Next & 0x3F);
				}
				if (Point < Minimum || Point > 0x10FFFF || (Point >= 0xD800 && Point <= 0xDFFF))
				{
					Fail(E::InvalidUnicode, Path, "Unicode scalar value");
				}
				if (Point <= 0xFFFF)
				{
					Result += static_cast<wchar_t>(Point);
				}
				else
				{
					Point -= 0x10000;
					Result += static_cast<wchar_t>(0xD800 + (Point >> 10));
					Result += static_cast<wchar_t>(0xDC00 + (Point & 0x3FF));
				}
			}
			return std::wstring(Result);
		}

		std::string EncodeUtf8(std::wstring_view Text, std::string_view Path)
		{
			std::string Result("");
			for (std::size_t Index = 0; Index < Text.size(); ++Index)
			{
				std::uint32_t Point = static_cast<std::uint16_t>(Text[Index]);
				if (Point >= 0xD800 && Point <= 0xDBFF)
				{
					if (++Index == Text.size() || Text[Index] < 0xDC00 || Text[Index] > 0xDFFF)
					{
						Fail(E::InvalidUnicode, Path, "Valid UTF-16 metadata value");
					}
					Point = 0x10000 + ((Point - 0xD800) << 10) + Text[Index] - 0xDC00;
				}
				else if (Point >= 0xDC00 && Point <= 0xDFFF)
				{
					Fail(E::InvalidUnicode, Path, "Valid UTF-16 metadata value");
				}
				if (Point < 0x80)
				{
					Result += static_cast<char>(Point);
				}
				else if (Point < 0x800)
				{
					Result += static_cast<char>(0xC0 | (Point >> 6));
					Result += static_cast<char>(0x80 | (Point & 63));
				}
				else if (Point < 0x10000)
				{
					Result += static_cast<char>(0xE0 | (Point >> 12));
					Result += static_cast<char>(0x80 | ((Point >> 6) & 63));
					Result += static_cast<char>(0x80 | (Point & 63));
				}
				else
				{
					Result += static_cast<char>(0xF0 | (Point >> 18));
					Result += static_cast<char>(0x80 | ((Point >> 12) & 63));
					Result += static_cast<char>(0x80 | ((Point >> 6) & 63));
					Result += static_cast<char>(0x80 | (Point & 63));
				}
			}
			return std::string(Result);
		}

		void Text(std::string_view Value, std::string_view Path, const TFormLimits& Limits)
		{
			Bound(Value.size(), Limits.StringBytes, Path);
			(void)DecodeUtf8(Value, Path);
		}

		bool ValidId(std::string_view Id)
		{
			return Id.size() == 32 &&
				std::all_of(Id.begin(), Id.end(),
					[](char C)
					{
						return (C >= '0' && C <= '9') || (C >= 'a' && C <= 'f');
					});
		}

		void Id(std::string_view Value, std::string_view Path)
		{
			if (!ValidId(Value))
			{
				Fail(E::InvalidId, Path, "32 lowercase hexadecimal characters", Value);
			}
		}

		std::string FoldName(std::string_view Name)
		{
			std::string Result(Name);
			for (auto& C : Result)
			{
				if (C >= 'A' && C <= 'Z')
				{
					C = static_cast<char>(C + 32);
				}
			}
			return std::string(Result);
		}

		enum class RKind
		{
			Null,
			Integer,
			Boolean,
			String,
			Object,
			Array,
			Number
		};

		struct TRaw
		{
			RKind Kind;
			std::string Key, Path, String, Pending, LocalId, OriginalReference;
			std::size_t Begin = 0, End = 0, KeyBegin = 0, KeyEnd = 0, PendingBegin = 0, PendingEnd = 0;
			std::int64_t Integer = 0;
			bool Boolean = false;
			std::vector<std::unique_ptr<TRaw>> Children;
			enum class TSchema
			{
				Top,
				Node,
				Properties,
				Events,
				Order,
				Reference,
				Components,
				Children,
				PropertyArray,
				GenericObject,
				GenericArray
			} Schema = TSchema::Top;
			std::size_t StringBytes = 0;

			TRaw(RKind Kind, std::string_view Key, std::string_view Path)
				: Kind(Kind)
				, Key(Key)
				, Path(Path)
				, String("")
				, Pending("")
				, Children(0)
			{
			}
		};

		class TSax : public nlohmann::json_sax<nlohmann::json>
		{
		public:
			explicit TSax(std::string_view Source, const TFormLimits& Limits, bool Fragment = false, TRaw::TSchema RootSchema = TRaw::TSchema::Top)
				: Source_(Source)
				, Limits_(Limits)
				, Fragment_(Fragment)
				, RootSchema_(RootSchema)
				, Stack_(0)
			{
			}

			std::unique_ptr<TRaw> Root;

			bool null() override
			{
				Add(RKind::Null);
				return true;
			}

			bool boolean(bool Value) override
			{
				Add(RKind::Boolean).Boolean = Value;
				return true;
			}

			bool number_integer(number_integer_t Value) override
			{
				Add(RKind::Integer).Integer = Value;
				return true;
			}

			bool number_unsigned(number_unsigned_t Value) override
			{
				if (Value > static_cast<std::uint64_t>(INT64_MAX))
					Add(RKind::Number);
				else
					Add(RKind::Integer).Integer = static_cast<std::int64_t>(Value);
				return true;
			}

			bool number_float(number_float_t, const string_t&) override
			{
				Add(RKind::Number);
				return true;
			}

			bool string(string_t& Value) override
			{
				const auto Path = NextPath();
				Text(Value, Path, Limits_);
				if (!Stack_.empty() && Stack_.back()->Schema == TRaw::TSchema::PropertyArray)
				{
					auto& Parent = *Stack_.back();
					if ((Parent.Children.empty() || Parent.Children.front()->Kind == RKind::String) &&
						Value.size() > Limits_.StringBytes - Parent.StringBytes)
						Fail(E::LimitExceeded, Path, "String-list aggregate bytes within limit");
					Parent.StringBytes += Value.size();
				}
				Add(RKind::String).String.assign(Value);
				return true;
			}

			bool binary(binary_t&) override
			{
				Fail(E::InvalidType, NextPath(), "JSON text values");
			}

			bool start_object(std::size_t) override
			{
				return Start(RKind::Object);
			}

			bool start_array(std::size_t) override
			{
				return Start(RKind::Array);
			}

			bool key(string_t& Key) override
			{
				auto& Parent = *Stack_.back();
				const auto [Begin, End] = Lexeme(RKind::String);
				Parent.PendingBegin = Begin;
				Parent.PendingEnd = End;
				const auto Path = PathKey(Parent.Path, Key);
				Text(Key, Path, Limits_);
				const auto Allowed = [&](std::initializer_list<std::string_view> Fields)
				{
					if (std::find(Fields.begin(), Fields.end(), Key) == Fields.end())
					{
						Fail(E::UnknownField, Path, "Known structural field", Key);
					}
				};
				if (Parent.Schema == TRaw::TSchema::Top)
				{
					if (Fragment_)
						Allowed(
							{ "format", "version", "selectionRoots", "components", "zOrder", "visualRoots", "externalReferences", "linkedOwners" });
					else
						Allowed({ "version", "root", "zOrder", "modules" });
				}
				if (Parent.Schema == TRaw::TSchema::Node)
				{
					if (Fragment_)
						Allowed({ "id", "class", "name", "parent", "parentClass", "properties", "events", "components", "frame", "overrides" });
					else
						Allowed({ "class", "name", "parent", "properties", "events", "components", "frame", "overrides" });
				}
				if (Parent.Schema == TRaw::TSchema::Reference)
				{
					Allowed({ "$ref", "module" });
				}
				for (const auto& Child : Parent.Children)
				{
					if (Child->Key == Key)
					{
						Fail(E::DuplicateKey, Path, "Unique decoded object key", Key);
					}
				}
				std::size_t Limit = Limits_.ContainerEntries;
				if (Parent.Key == "properties")
				{
					Limit = (std::min)(Limit, Limits_.PropertyEntries);
				}
				if (Parent.Key == "events")
				{
					Limit = (std::min)(Limit, Limits_.EventEntries);
				}
				Bound(Parent.Children.size() + 1, Limit, Parent.Path);
				Parent.Pending.assign(Key);
				return true;
			}

			bool end_object() override
			{
				EndContainer();
				return true;
			}

			bool end_array() override
			{
				EndContainer();
				return true;
			}

			bool parse_error(std::size_t Position, const std::string& Token, const nlohmann::detail::exception& Error) override
			{
				Fail(
					E::Syntax, NextPath(), "Strict valid JSON/UTF-8", Token, {}, std::make_exception_ptr(std::runtime_error(Error.what())), Position);
			}

		private:
			// SAX has already validated each token. This cursor records its original
			// encoding; it neither decodes values nor recognizes the document grammar.
			std::string_view Source_;
			std::size_t Cursor_ = 0;
			const TFormLimits& Limits_;
			bool Fragment_;
			TRaw::TSchema RootSchema_;
			std::vector<TRaw*> Stack_;
			std::size_t Components_ = 0;

			std::size_t NextToken() const
			{
				auto At = Cursor_;
				while (At < Source_.size() &&
					(Source_[At] == ' ' || Source_[At] == '\t' || Source_[At] == '\r' || Source_[At] == '\n' || Source_[At] == ',' ||
						Source_[At] == ':'))
					++At;
				return At;
			}

			std::pair<std::size_t, std::size_t> Lexeme(RKind Kind)
			{
				const auto Begin = NextToken();
				auto End = Begin + 1;
				if (Kind == RKind::String)
				{
					while (Source_[End] != '"')
					{
						if (Source_[End] == '\\')
							++End;
						++End;
					}
					++End;
				}
				else if (Kind == RKind::Integer || Kind == RKind::Number)
				{
					while (End < Source_.size() && std::string_view("0123456789.eE+-").find(Source_[End]) != std::string_view::npos)
						++End;
				}
				else if (Kind == RKind::Null)
					End = Begin + 4;
				else if (Kind == RKind::Boolean)
					End = Begin + (Source_[Begin] == 't' ? 4 : 5);
				Cursor_ = End;
				return { Begin, End };
			}

			void EndContainer()
			{
				Cursor_ = NextToken() + 1;
				auto& Node = *Stack_.back();
				Node.End = Cursor_;
				if (Node.Schema == TRaw::TSchema::Node || Node.Schema == TRaw::TSchema::Top)
				{
					const auto Empty = [&](std::string_view Name, RKind Type)
					{
						if (!std::ranges::any_of(Node.Children,
								[&](const auto& Child)
								{
									return Child->Key == Name;
								}))
							Node.Children.emplace_back(std::make_unique<TRaw>(Type, Name, PathKey(Node.Path, Name)));
					};
					if (Node.Schema == TRaw::TSchema::Node)
					{
						Empty("properties", RKind::Object);
						Empty("events", RKind::Object);
						Empty("components", RKind::Array);
					}
					else
						Empty("zOrder", RKind::Object);
				}
				Stack_.pop_back();
			}

			std::string NextPath() const
			{
				if (Stack_.empty())
				{
					return std::string("");
				}
				const auto& Parent = *Stack_.back();
				return Parent.Kind == RKind::Array ? PathIndex(Parent.Path, Parent.Children.size()) : PathKey(Parent.Path, Parent.Pending);
			}

			TRaw& Add(RKind Kind)
			{
				const auto Path = NextPath();
				if (!Stack_.empty() && Stack_.back()->Schema == TRaw::TSchema::PropertyArray &&
					((Kind != RKind::String && Kind != RKind::Object && Kind != RKind::Integer) ||
						(!Stack_.back()->Children.empty() && Stack_.back()->Children.front()->Kind != Kind)))
					Fail(E::InvalidType, Path, "Uniform string, object or integer array element");
				const std::string_view Key = Stack_.empty() ? std::string_view{} : std::string_view(Stack_.back()->Pending);
				auto Node = std::make_unique<TRaw>(Kind, Key, Path);
				const auto [Begin, End] = Lexeme(Kind);
				Node->Begin = Begin;
				Node->End = End;
				if (Kind == RKind::Integer || Kind == RKind::Number)
					Node->String.assign(Source_.substr(Begin, End - Begin));
				if (!Stack_.empty())
				{
					Node->KeyBegin = Stack_.back()->PendingBegin;
					Node->KeyEnd = Stack_.back()->PendingEnd;
				}
				auto* Address = Node.get();
				if (Stack_.empty())
				{
					Root = std::move(Node);
				}
				else
				{
					auto& Parent = *Stack_.back();
					Bound(Parent.Children.size() + 1, Limits_.ContainerEntries, Parent.Path);
					Parent.Children.push_back(std::move(Node));
				}
				return *Address;
			}

			bool Start(RKind Kind)
			{
				Bound(Stack_.size() + 1, Limits_.JsonDepth, NextPath());
				auto Schema = RootSchema_;
				bool Valid = false;
				if (Stack_.empty())
				{
					Valid = Kind == RKind::Object;
				}
				else
				{
					const auto& Parent = *Stack_.back();
					using S = TRaw::TSchema;
					if (Fragment_ && Parent.Schema == S::Top && Parent.Pending == "components")
					{
						Valid = Kind == RKind::Array;
						Schema = S::Components;
					}
					if (Fragment_ && Parent.Schema == S::Top && (Parent.Pending == "selectionRoots" || Parent.Pending == "visualRoots"))
					{
						Valid = Kind == RKind::Array;
						Schema = S::Children;
					}
					if (Fragment_ && Parent.Schema == S::Top && (Parent.Pending == "externalReferences" || Parent.Pending == "linkedOwners"))
					{
						Valid = Kind == RKind::Array;
						Schema = S::PropertyArray;
					}
					if (Parent.Schema == S::Top && Parent.Pending == "modules")
					{
						Valid = Kind == RKind::Object;
						Schema = S::GenericObject;
					}
					if (Parent.Schema == S::Top && Parent.Pending == "root")
					{
						Valid = Kind == RKind::Object;
						Schema = S::Node;
					}
					if (Parent.Schema == S::Top && Parent.Pending == "zOrder")
					{
						Valid = Kind == RKind::Object;
						Schema = S::Order;
					}
					if (Parent.Schema == S::Node && Parent.Pending == "overrides")
					{
						Valid = Kind == RKind::Object;
						Schema = S::GenericObject;
					}
					if (Parent.Schema == S::Node && Parent.Pending == "properties")
					{
						Valid = Kind == RKind::Object;
						Schema = S::Properties;
					}
					if (Parent.Schema == S::Node && Parent.Pending == "events")
					{
						Valid = Kind == RKind::Object;
						Schema = S::Events;
					}
					if (Parent.Schema == S::Node && Parent.Pending == "components")
					{
						Valid = Kind == RKind::Array;
						Schema = S::Components;
					}
					if (Parent.Schema == S::Components)
					{
						Valid = Kind == RKind::Object;
						Schema = S::Node;
					}
					if (Parent.Schema == S::Order)
					{
						Valid = Kind == RKind::Array;
						Schema = S::Children;
					}
					if (Parent.Schema == S::PropertyArray)
					{
						Valid = Kind == RKind::Object;
						Schema = S::GenericObject;
					}
					if (Parent.Schema == S::GenericObject || Parent.Schema == S::GenericArray)
					{
						Valid = Kind == RKind::Object || Kind == RKind::Array;
						Schema = Kind == RKind::Object ? S::GenericObject : S::GenericArray;
					}
					if (Parent.Schema == S::Properties)
					{
						Valid = Kind == RKind::Object || Kind == RKind::Array;
						Schema = Kind == RKind::Array ? S::PropertyArray : S::GenericObject;
					}
				}
				if (!Valid)
				{
					Fail(E::InvalidType, NextPath(), "Schema container kind");
				}
				if (Schema == TRaw::TSchema::Node)
				{
					Bound(++Components_, Limits_.Components, NextPath());
				}
				auto& Node = Add(Kind);
				Node.Schema = Schema;
				Stack_.push_back(&Node);
				return true;
			}
		};

		void Kind(const TRaw& Value, RKind Expected)
		{
			if (Expected == RKind::Integer && Value.Kind == RKind::Number && Value.String.find_first_of(".eE") == Value.String.npos)
				Fail(E::IntegerRange, Value.Path, "Signed 64-bit integer", Value.String);
			if (Value.Kind != Expected)
			{
				Fail(E::InvalidType, Value.Path, "Required JSON kind", std::to_string(static_cast<int>(Value.Kind)));
			}
		}

		const std::string& NumericToken(const TRaw& V)
		{
			if (V.Kind != RKind::Integer && V.Kind != RKind::Number)
				Fail(E::InvalidType, V.Path, "JSON number");
			return V.String;
		}

		const TRaw* Find(const TRaw& Object, std::string_view Key)
		{
			for (const auto& Child : Object.Children)
			{
				if (Child->Key == Key)
				{
					return Child.get();
				}
			}
			return nullptr;
		}

		const TRaw& Required(const TRaw& Object, std::string_view Key)
		{
			if (const auto* Value = Find(Object, Key))
			{
				return *Value;
			}
			Fail(E::MissingField, PathKey(Object.Path, Key), "Required structural field", Key);
		}

		TRaw* Find(TRaw& Object, std::string_view Key)
		{
			return const_cast<TRaw*>(Find(std::as_const(Object), Key));
		}

		TRaw& Required(TRaw& Object, std::string_view Key)
		{
			return const_cast<TRaw&>(Required(std::as_const(Object), Key));
		}

		void Fields(const TRaw& Object, std::initializer_list<std::string_view> Allowed)
		{
			Kind(Object, RKind::Object);
			for (const auto& Value : Object.Children)
			{
				if (std::find(Allowed.begin(), Allowed.end(), Value->Key) == Allowed.end())
				{
					Fail(E::UnknownField, Value->Path, "Known structural field", Value->Key);
				}
			}
		}

#include "image_base64.inc"
#include "image_codec.inc"

#include "list_codec.inc"
#include "file_dialog_codec.inc"

#include "grid_collections_codec.inc"

#include "geometry_codec.inc"
#include "presentation_codec.inc"
#include "typed_records.inc"
#include "accessibility_codec.inc"

		TFormValue RawArray(const TRaw& Raw, const TPropertyDescriptor& Property, const TFormLimits& Limits)
		{
			if (Property.GetKind() == TValueKind::IndexSet)
			{
				if (Raw.Children.size() > Limits.ContainerEntries)
					Fail(E::LimitExceeded, Raw.Path, "Bounded index set");
				std::vector<std::size_t> Values;
				Values.reserve(Raw.Children.size());
				for (const auto& Child : Raw.Children)
				{
					Kind(*Child, RKind::Integer);
					if (Child->Integer < 0 || !std::in_range<std::size_t>(Child->Integer) ||
						(!Values.empty() && static_cast<std::size_t>(Child->Integer) <= Values.back()))
						Fail(E::InvalidValue, Child->Path, "Ascending unique nonnegative index");
					Values.push_back(static_cast<std::size_t>(Child->Integer));
				}
				return TIndexSet(Values);
			}
			if (Property.GetKind() == TValueKind::TrendSeries)
				return ReadRecords<TTrendSeries>(Raw, Limits, ReadTrendSeriesStyleRecord);
			if (Property.GetKind() == TValueKind::GestureDefinitions)
				return ReadGestureDefinitions(Raw, Limits);
			if (Property.GetKind() == TValueKind::DataGridColumns)
				return ReadRecords<TDataGridColumns>(Raw, Limits, ReadDataGridColumnRecord);
			if (Property.GetKind() == TValueKind::HeaderSections)
				return ReadRecords<THeaderSections>(Raw, Limits, ReadHeaderSectionRecord);
			if (Property.GetKind() == TValueKind::ValueItemProps)
				return ReadRecords<TValueItemProps>(Raw, Limits, ReadValueItemPropRecord);
			if (Property.GetKind() == TValueKind::GridTracks)
				return ReadRecords<TGridTracks>(Raw, Limits, ReadGridTrackRecord);
			if (Property.GetKind() == TValueKind::ComboExItems)
				return ReadRecords<TComboExItems>(Raw, Limits, ReadComboExItemRecord);
			if (Property.GetKind() == TValueKind::FileDialogFilterCollection)
				return RawFileFilters(Raw, Limits);
			if (Property.GetKind() == TValueKind::ListColumnCollection)
				return RawListColumns(Raw, Limits);
			if (Property.GetKind() == TValueKind::ListItemCollection)
				return RawListItems(Raw, Limits);
			if (Property.GetKind() == TValueKind::ListGroupCollection)
				return RawListGroups(Raw, Limits);
			if (Property.GetKind() == TValueKind::StatusBarPanelCollection)
				return ReadRecords<TFormStatusBarPanelCollection>(Raw, Limits, ReadFormStatusBarPanelRecord, StatusBarPanelHardBounds::Count);
			if (Property.GetKind() == TValueKind::ImageCollection)
				return RawImages(Raw, Limits);
			std::vector<std::string_view> Values(0);
			Values.reserve(Raw.Children.size());
			for (const auto& Child : Raw.Children)
			{
				Kind(*Child, RKind::String);
				Values.emplace_back(Child->String);
			}
			return TFormValue(std::in_place_type<TFormStringList>, std::span<const std::string_view>(Values));
		}

		TFormValue RawRecord(const TRaw& Raw, const TPropertyDescriptor& Property, const TPropertyValue* Base, const TFormLimits& Limits)
		{
			switch (Property.GetKind())
			{
				case TValueKind::TrendReferenceLine:
					return TOptionalTrendReferenceLine{ ReadTrendReferenceLineRecord(
						Raw, Limits, std::get<TOptionalTrendReferenceLine>(*Base).value_or(TTrendReferenceLine{})) };
				case TValueKind::TrendScale:
					return ReadTrendScaleRecord(Raw, std::get<TTrendScale>(*Base));
				case TValueKind::Pen:
					return RawPen(Raw, std::get<TPenValue>(*Base));
				case TValueKind::Brush:
					return RawBrush(Raw, std::get<TBrushValue>(*Base));
				case TValueKind::Insets:
					return RawInsets(Raw, std::get<TInsets>(*Base));
				case TValueKind::ScrollBar:
					return RawScrollBar(Raw, std::get<TControlScrollBarValue>(*Base));
				default:
					Fields(Raw, { "$ref", "module" });
					const auto& Ref = Required(Raw, "$ref");
					Kind(Ref, RKind::String);
					if (const auto* M = Find(Raw, "module"))
					{
						Kind(*M, RKind::String);
						if (M->String.empty() || Ref.String.empty())
							Fail(E::InvalidReference, Raw.Path, "Module name and component path");
						return TDocumentReference(M->String, Ref.String);
					}
					return TDocumentReference(Ref.String);
			}
		}

		TFormValue RawProperty(const TRaw& Raw, const TPropertyDescriptor* Property, const TPropertyValue* Default, const TFormLimits& Limits)
		{
			if (!Property)
				Fail(E::UnknownProperty, Raw.Path, "Registered property", Raw.Key);
			if (Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
				Fail(E::ForbiddenProperty, Raw.Path, "Writable persistent value", Raw.Key);
			const auto Members = Property->GetSetMembers();
			if (!Members.empty() && Property->GetKind() == TValueKind::Integer)
			{
				Kind(Raw, RKind::Array);
				std::int64_t Bits = 0;
				for (const auto& Entry : Raw.Children)
				{
					Kind(*Entry, RKind::String);
					const auto It = std::ranges::find(Members, Entry->String, &TPropertySetMember::Name);
					if (It == Members.end())
						Fail(E::InvalidValue, Entry->Path, "Declared set member", Entry->String);
					if (Bits & It->Bit)
						Fail(E::InvalidValue, Entry->Path, "Distinct set members", Entry->String);
					Bits |= It->Bit;
				}
				return TFormValue{ Bits };
			}
			const auto Choices = Property->GetChoices();
			if (!Choices.empty() && Property->GetKind() == TValueKind::Integer)
			{
				Kind(Raw, RKind::String);
				const auto Name = DecodeUtf8(Raw.String, Raw.Path);
				const auto It = std::ranges::find(Choices, Name, &TPropertyChoice::WireName);
				if (It == Choices.end())
					Fail(E::InvalidValue, Raw.Path, "Declared enumeration name", Raw.String);
				return std::get<std::int64_t>(It->Value);
			}
			if (Property->GetWireFormat() == TPropertyWireFormat::Decimal)
				return NumericToken(Raw);
			if (Property->GetWireFormat() == TPropertyWireFormat::Number)
				return Detail::TrendNumberText(ReadFiniteNumber(Raw));
			if (Property->GetWireFormat() == TPropertyWireFormat::SingleImage)
				return RawImages(Raw, Limits, true);
			if (Property->GetKind() == TValueKind::Integer && Raw.Kind == RKind::Number)
				Kind(Raw, RKind::Integer);
			switch (Property->GetKind())
			{
				case TValueKind::Font:
					return RawFont(Raw, std::get<TFontValue>(*Default));
				case TValueKind::Color:
					return RawColor(Raw);
				case TValueKind::Geometry:
					return RawGeometry(Raw, std::get<TControlGeometry>(*Default));
				case TValueKind::AccessibleText:
					return RawAccessibleText(Raw);
				case TValueKind::AccessibleRole:
					return RawAccessibleRole(Raw);
				default:
					break;
			}
			switch (Raw.Kind)
			{
				case RKind::Integer:
					return TFormValue(std::in_place_type<std::int64_t>, Raw.Integer);
				case RKind::Boolean:
					return TFormValue(std::in_place_type<bool>, Raw.Boolean);
				case RKind::String:
					return TFormValue(std::in_place_type<std::string>, Raw.String.data(), Raw.String.size());
				case RKind::Array:
					return RawArray(Raw, *Property, Limits);
				case RKind::Null:
					if (Property && Property->GetKind() == TValueKind::TrendReferenceLine)
						return TOptionalTrendReferenceLine{};
					return TFormValue(std::in_place_type<TDocumentReference>);
				case RKind::Object:
					return RawRecord(Raw, *Property, Default, Limits);
				default:
					Fail(E::InvalidType, Raw.Path, "Scalar or document reference");
			}
		}

		void RawParent(const TRaw& Raw, TDocumentReference& Parent)
		{
			if (Raw.Kind == RKind::Null)
			{
				Parent.Id.reset();
				return;
			}
			Kind(Raw, RKind::String);
			Parent.Id.emplace(Raw.String);
		}

		struct TJsonFormStorage final : Detail::TOpaqueFormStorage
		{
			void Materialize(TFormNode&, const TClassDescriptor&, const TFormLimits&) const override;

			std::shared_ptr<Detail::TOpaqueFormStorage> Clone() const override
			{
				return std::make_shared<TJsonFormStorage>(*this);
			}
		};

		TFormOpaquePayload PreserveNode(const TRaw& Raw, const TFormNode& Node, std::string_view Source, const TFormLimits& Limits)
		{
			const auto& Children = Required(Raw, "components");
			const auto CutBegin = Children.Children.empty() ? Raw.End : Children.Begin + 1;
			const auto CutEnd = Children.Children.empty() ? Raw.End : Children.End - 1;
			const auto Removed = CutEnd - CutBegin;
			auto Bytes = std::make_shared<std::string>("");
			Bytes->reserve(Raw.End - Raw.Begin - Removed);
			Bytes->append(Source.substr(Raw.Begin, CutBegin - Raw.Begin));
			Bytes->append(Source.substr(CutEnd, Raw.End - CutEnd));
			auto Result = std::make_shared<TJsonFormStorage>();
			Result->Source = Bytes;
			const auto Offset = [&](std::size_t Position)
			{
				return Position - Raw.Begin - (Position >= CutEnd ? Removed : 0);
			};
			const auto Span = [&](const TRaw& Value)
			{
				if (!Value.End)
					return Detail::TFormSourceSpan{};
				return Detail::TFormSourceSpan{ Offset(Value.Begin), Offset(Value.End) };
			};
			Result->Node = Span(Raw);
			Result->Name = Span(Required(Raw, "name"));
			if (const auto* Ident = Find(Raw, "id"))
			{
				Result->Identity = Span(*Ident);
				const auto It = std::ranges::find_if(Raw.Children,
					[&](const auto& Child)
					{
						return Child.get() == Ident;
					});
				if (std::next(It) == Raw.Children.end() || !(*std::next(It))->End)
					Result->IdentityMember = { Offset((*std::prev(It))->End), Offset(Ident->End) };
				else
					Result->IdentityMember = { Offset(Ident->KeyBegin), Offset((*std::next(It))->KeyBegin) };
			}
			Result->ClassToken = Span(Required(Raw, "class"));
			Result->Components = Span(Required(Raw, "components"));
			Result->PropertiesObject = Span(Required(Raw, "properties"));
			Result->EventsObject = Span(Required(Raw, "events"));
			Result->OriginalId = Node.Id;
			Result->OriginalClass = Required(Raw, "class").String;
			Result->OriginalName = Required(Raw, "name").String;
			Result->HasParent = Node.HasParent;
			Result->HadChildren = !Node.Components.empty();
			if (Find(Raw, "parent"))
			{
				const auto& Parent = Required(Raw, "parent");
				Result->Parent = Span(Parent);
				RawParent(Parent, Result->OriginalParent);
			}
			const auto Entries = [&](std::string_view Key, auto& Out)
			{
				const auto& Values = Required(Raw, Key);
				Kind(Values, RKind::Object);
				Out.reserve(Values.Children.size());
				for (const auto& Value : Values.Children)
				{
					if (Value->Key.empty())
						Fail(Key == "events" ? E::UnknownEvent : E::UnknownProperty, Value->Path, "Nonempty persisted member name", {}, Node.Id);
					Out.push_back(Detail::TOpaqueFormAccess::Entry(Value->Key, Result->Bytes(Span(*Value))));
				}
			};
			Entries("properties", Result->Properties);
			Entries("events", Result->Events);
			for (const auto& Event : Required(Raw, "events").Children)
			{
				Kind(*Event, RKind::String);
				Bound(Event->String.size(), Limits.SymbolBytes, Event->Path);
				Result->SymbolBytes = (std::max)(Result->SymbolBytes, Event->String.size());
				if (Event->String.empty())
					Fail(E::InvalidEvent, Event->Path, "Nonempty event symbol", {}, Node.Id);
			}
			const auto References = [&](auto&& Self, const TRaw& Value, const std::string& Property) -> void
			{
				if (Value.Kind == RKind::Object)
					if (const auto* Reference = Find(Value, "$ref"))
					{
						if (const auto* Module = Find(Value, "module"))
						{
							Fields(Value, { "$ref", "module" });
							Kind(*Reference, RKind::String);
							Kind(*Module, RKind::String);
							Result->ModuleProperties.emplace(Module->String, Property);
							return;
						}
						Fields(Value, { "$ref" });
						Kind(*Reference, RKind::String);
						Id(Reference->String, Reference->Path);
						Result->ReferenceTokens.push_back({ Span(*Reference), Result->References.size(),
							Reference->OriginalReference.empty() ? Reference->String : Reference->OriginalReference });
						Result->References.push_back(
							Detail::TOpaqueFormAccess::Reference(Reference->Path.substr(Raw.Path.size()), Reference->String));
						return;
					}
				for (const auto& Child : Value.Children)
					Self(Self, *Child, Property);
			};
			for (const auto& Property : Required(Raw, "properties").Children)
				References(References, *Property, Property->Key);
			const auto Bounds = [&](auto&& Self, const TRaw& Value, std::size_t Depth) -> void
			{
				if (Value.Kind == RKind::Object || Value.Kind == RKind::Array)
					Result->JsonDepth = (std::max)(Result->JsonDepth, Depth);
				Result->ContainerEntries = (std::max)(Result->ContainerEntries, Value.Children.size());
				Result->StringBytes = (std::max)({ Result->StringBytes, Value.Key.size(), Value.String.size() });
				if (Value.Kind == RKind::Array &&
					std::all_of(Value.Children.begin(), Value.Children.end(),
						[](const auto& Child)
						{
							return Child->Kind == RKind::String;
						}))
				{
					std::size_t Bytes = 0;
					for (const auto& Child : Value.Children)
						Bytes += Child->String.size();
					Result->StringListBytes = (std::max)(Result->StringListBytes, Bytes);
				}
				for (const auto& Child : Value.Children)
					Self(Self, *Child, Depth + 1);
			};
			Bounds(Bounds, Required(Raw, "properties"), 2);
			Bounds(Bounds, Required(Raw, "events"), 2);
			const auto ImageShape = [](const TRaw& Value)
			{
				if (Value.Kind != RKind::Object || Value.Children.size() != 1)
					return false;
				const auto* Resolutions = Find(Value, "variants");
				if (!Resolutions || Resolutions->Kind != RKind::Array)
					return false;
				return !Resolutions->Children.empty() &&
					std::all_of(Resolutions->Children.begin(), Resolutions->Children.end(),
						[](const auto& Resolution)
						{
							if (Resolution->Kind != RKind::Object)
								return false;
							if (const auto* Png = Find(*Resolution, "png"))
								return Resolution->Children.size() == 1 && Png->Kind == RKind::String;
							const auto* Width = Find(*Resolution, "width");
							const auto* Height = Find(*Resolution, "height");
							const auto* Tag = Find(*Resolution, "kind");
							if (!Width || !Height || !Tag || Width->Kind != RKind::Integer || Height->Kind != RKind::Integer ||
								Tag->Kind != RKind::String)
								return false;
							const auto Text = [&](std::string_view Key)
							{
								const auto* V = Find(*Resolution, Key);
								return V && V->Kind == RKind::String;
							};
							if (Tag->String == "colorIcon")
								return Resolution->Children.size() == 6 && Text("format") && Text("pixels") && Text("and");
							if (Tag->String == "monoIcon")
								return Resolution->Children.size() == 5 && Text("and") && Text("xor");
							if (Tag->String == "bitmap")
							{
								const auto* Mask = Find(*Resolution, "mask");
								return Resolution->Children.size() == (Mask ? 6 : 5) && Text("alpha") && Text("pixels") &&
									(!Mask || Mask->Kind == RKind::String);
							}
							return false;
						});
			};
			const auto Images = [&](auto&& Self, const TRaw& Value) -> void
			{
				if (ImageShape(Value) ||
					(Value.Kind == RKind::Array && !Value.Children.empty() &&
						std::all_of(Value.Children.begin(), Value.Children.end(),
							[&](const auto& Item)
							{
								return ImageShape(*Item);
							})))
				{
					const auto Image = [&](const TRaw& Asset)
					{
						const auto& Resolutions = Required(Asset, "variants").Children;
						for (const auto& R : Resolutions)
						{
							if (Find(*R, "png"))
							{
								const auto P = ReadPngPayload(*R, Limits);
								Result->PngBytes = (std::max)(Result->PngBytes, P.Bytes.size());
								Result->ImageDimension = (std::max)({ Result->ImageDimension, std::size_t(P.Width), std::size_t(P.Height) });
							}
							else
							{
								const auto Entry = RawImageResolution(*R, Limits);
								Result->ImageDimension =
									(std::max)({ Result->ImageDimension, std::size_t(Entry.GetWidth()), std::size_t(Entry.GetHeight()) });
							}
						}
					};
					if (Value.Kind == RKind::Object)
						Image(Value);
					else
						for (const auto& Asset : Value.Children)
							Image(*Asset);
					return;
				}
				for (const auto& Child : Value.Children)
					Self(Self, *Child);
			};
			for (const auto& Property : Required(Raw, "properties").Children)
				Images(Images, *Property);
			return Detail::TOpaqueFormAccess::Make(Result);
		}

		void ModelNodes(std::vector<const TRaw*> Roots, TFormDocumentData& Data, const TFormClassCatalog& Catalog, const TFormLimits& Limits,
			TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict, std::string_view Source = {})
		{
			auto Queue = Roots;
			for (std::size_t Position = 0; Position < Queue.size(); ++Position)
			{
				const auto& Node = *Queue[Position];
				Fields(Node, { "id", "class", "name", "parent", "parentClass", "properties", "events", "components", "frame", "overrides" });
				Data.Nodes.emplace_back();
				auto& Target = Data.Nodes.back();
				try
				{
					if (Node.LocalId.empty())
					{
						const auto& Ident = Required(Node, "id");
						Kind(Ident, RKind::String);
						Target.Id = Ident.String;
						Id(Target.Id, Ident.Path);
					}
					else
						Target.Id = Node.LocalId;
					for (std::size_t Previous = 0; Previous + 1 < Data.Nodes.size(); ++Previous)
					{
						if (Data.Nodes[Previous].Id == Target.Id)
						{
							Fail(E::DuplicateId, Node.Path, "Unique document ID", Target.Id, Target.Id);
						}
					}
					const auto& Class = Required(Node, "class");
					Kind(Class, RKind::String);
					Target.Class.assign(Class.String);
					const auto* Type = Catalog.Find(Target.Class);
					if (!Type &&
						(Policy == TFormDocumentPolicy::Strict || Catalog.Classify(Target.Class) == TFormClassStatus::Ineligible ||
							Target.Class.empty()))
						Fail(E::UnknownClass, Class.Path, "Explicitly eligible class", Target.Class, Target.Id);
					const auto& Name = Required(Node, "name");
					Kind(Name, RKind::String);
					Target.Name.assign(Name.String);
					if (Node.Path == "/root" && Target.Class != "TDataModule")
						Target.HasParent = true;
					if (const auto* Parent = Find(Node, "parent"))
					{
						Target.HasParent = true;
						RawParent(*Parent, Target.Parent);
					}
					if (const auto* External = Find(Node, "parentClass"))
					{
						Kind(*External, RKind::String);
						Target.FragmentParentClass = External->String;
					}
					const auto& Properties = Required(Node, "properties");
					Kind(Properties, RKind::Object);
					const auto& Events = Required(Node, "events");
					Kind(Events, RKind::Object);
					if (Type)
					{
						Target.Events.reserve(Events.Children.size());
						for (const auto& Event : Events.Children)
						{
							if (Event->Kind != RKind::Null || !Find(Node, "frame"))
								Kind(*Event, RKind::String);
							Target.Events.emplace_back(Event->Key, Event->String);
						}
					}
					const auto& Children = Required(Node, "components");
					Kind(Children, RKind::Array);
					Target.Components.reserve(Children.Children.size());
					for (const auto& Child : Children.Children)
					{
						Kind(*Child, RKind::Object);
						if (Child->LocalId.empty())
						{
							const auto& ChildId = Required(*Child, "id");
							Kind(ChildId, RKind::String);
							Target.Components.emplace_back(ChildId.String);
						}
						else
							Target.Components.emplace_back(Child->LocalId);
						Queue.push_back(Child.get());
					}
					if (!Type)
					{
						Target.Opaque = PreserveNode(Node, Target, Source, Limits);
					}
				}
				catch (const TFormError& Error)
				{
					WithClass(Error, Target.Id, Target.Class);
				}
			}
			for (std::size_t I = 0; I < Data.Nodes.size(); ++I)
			{
				auto& Target = Data.Nodes[I];
				if (Target.Opaque || Find(*Queue[I], "frame"))
					continue;
				try
				{
					const auto& Properties = Required(*Queue[I], "properties");
					const auto& Type = Catalog.PropertyClass(Data, Target);
					Target.Properties.reserve(Properties.Children.size());
					for (const auto& Property : Properties.Children)
					{
						const auto* Descriptor = Type.FindProperty(Property->Key);
						if (!Descriptor && Target.Parent.Id &&
							!std::ranges::any_of(Data.Nodes,
								[&](const auto& N)
								{
									return N.Id == *Target.Parent.Id;
								}))
							continue;
						Target.Properties.emplace_back(Property->Key, RawProperty(*Property, Descriptor, Type.FindDefault(Property->Key), Limits));
					}
				}
				catch (const TFormError& Error)
				{
					WithClass(Error, Target.Id, Target.Class);
				}
			}
		}

		void ModelOrder(const TRaw& Raw, TFormDocumentData& Data)
		{
			const auto& Order = Required(Raw, "zOrder");
			Kind(Order, RKind::Object);
			Data.ZOrder.reserve(Order.Children.size());
			for (const auto& Entry : Order.Children)
			{
				Kind(*Entry, RKind::Array);
				auto& Target = Data.ZOrder.emplace_back(Entry->Key);
				Target.Children.reserve(Entry->Children.size());
				for (const auto& Child : Entry->Children)
				{
					Kind(*Child, RKind::String);
					Target.Children.emplace_back(Child->String);
				}
			}
		}

		TFormDocument Model(
			const TRaw& Raw, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy, std::string_view Source)
		{
			Fields(Raw, { "version", "root", "zOrder", "modules" });
			TFormDocument Document;
			auto& Data = Document.GetData();
			const auto& Version = Required(Raw, "version");
			Kind(Version, RKind::Integer);
			Data.Version = Version.Integer;
			if (const auto* Uses = Find(Raw, "modules"))
			{
				Kind(*Uses, RKind::Object);
				for (const auto& Use : Uses->Children)
				{
					Kind(*Use, RKind::String);
					Data.Modules.emplace(Use->Key, Use->String);
				}
			}
			const auto& Root = Required(Raw, "root");
			ModelNodes({ &Root }, Data, Catalog, Limits, Policy, Source);
			Data.Root = Data.Nodes.front().Id;
			ModelOrder(Raw, Data);
			return Document;
		}

		std::size_t FindNode(const TFormDocumentData& Data, std::string_view Ident, std::string_view Path)
		{
			for (std::size_t Index = 0; Index < Data.Nodes.size(); ++Index)
			{
				if (Data.Nodes[Index].Id == Ident)
				{
					return Index;
				}
			}
			Fail(E::UnresolvedReference, Path, "In-document component ID", Ident);
		}

		TPropertyValue MetadataValue(const TFormValue& Value, const TPropertyDescriptor& Property, std::string_view Path)
		{
			switch (Property.GetKind())
			{
				case TValueKind::Integer:
					if (const auto* Integer = std::get_if<std::int64_t>(&Value))
					{
						return TPropertyValue(std::in_place_type<std::int64_t>, *Integer);
					}
					break;
				case TValueKind::Boolean:
					if (const auto* Boolean = std::get_if<bool>(&Value))
					{
						return TPropertyValue(std::in_place_type<bool>, *Boolean);
					}
					break;
				case TValueKind::String:
					if (const auto* String = std::get_if<std::string>(&Value))
					{
						return TPropertyValue(std::in_place_type<std::string>, String->data(), String->size());
					}
					break;
				case TValueKind::Utf16String:
					if (const auto* String = std::get_if<std::string>(&Value))
					{
						const auto Wide = DecodeUtf8(*String, Path);
						return TPropertyValue(std::in_place_type<std::wstring>, Wide.data(), Wide.size());
					}
					break;
				case TValueKind::ComponentReference:
					if (std::holds_alternative<TDocumentReference>(Value))
					{
						return TPropertyValue(std::in_place_type<TComponentRef<TComponent>>);
					}
					break;
				case TValueKind::TrendSeries:
					if (const auto* V = std::get_if<TTrendSeries>(&Value))
						return *V;
					break;
				case TValueKind::TrendReferenceLine:
					if (const auto* V = std::get_if<TOptionalTrendReferenceLine>(&Value))
						return *V;
					break;
				case TValueKind::TrendScale:
					if (const auto* V = std::get_if<TTrendScale>(&Value))
						return *V;
					break;
				case TValueKind::GestureDefinitions:
					if (const auto* V = std::get_if<TGestureDefinitions>(&Value))
						return *V;
					break;
				case TValueKind::DataGridColumns:
					if (const auto* Items = std::get_if<TDataGridColumns>(&Value))
						return *Items;
					break;
				case TValueKind::HeaderSections:
					if (const auto* Items = std::get_if<THeaderSections>(&Value))
						return *Items;
					break;
				case TValueKind::ValueItemProps:
					if (const auto* Items = std::get_if<TValueItemProps>(&Value))
						return *Items;
					break;
				case TValueKind::GridTracks:
					if (const auto* Tracks = std::get_if<TGridTracks>(&Value))
						return *Tracks;
					break;
				case TValueKind::ComboExItems:
					if (const auto* Items = std::get_if<TComboExItems>(&Value))
						return *Items;
					break;
				case TValueKind::ImageCollection:
					if (const auto* Images = std::get_if<TImageCollection>(&Value))
						return *Images;
					break;
				case TValueKind::StatusBarPanelCollection:
					if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Value))
					{
						std::vector<TStatusBarPanel> Converted(0);
						Converted.reserve(Panels->GetCount());
						for (std::size_t I = 0; I < Panels->GetCount(); ++I)
						{
							const auto& P = Panels->GetPanel(I);
							Converted.push_back({ DecodeUtf8(P.Text, PathKey(PathIndex(Path, I), "text")), P.Width, P.Kind, P.Bevel });
						}
						try
						{
							return TStatusBarPanelCollection(Converted);
						}
						catch (const std::bad_alloc&)
						{
							throw;
						}
						catch (...)
						{
							Fail(E::InvalidValue, Path, "Valid ordered status panels", {}, {}, std::current_exception());
						}
					}
					break;
				case TValueKind::FileDialogFilterCollection:
					if (const auto* Data = std::get_if<TFormFileDialogFilterCollection>(&Value))
						return FileFiltersMetadata(*Data, Path);
					break;
				case TValueKind::Geometry:
					if (const auto* Geometry = std::get_if<TControlGeometry>(&Value))
						return *Geometry;
					break;
				case TValueKind::Font:
					if (const auto* Font = std::get_if<TFontValue>(&Value))
						return *Font;
					break;
				case TValueKind::Color:
					if (const auto* Color = std::get_if<TColorValue>(&Value))
						return *Color;
					break;
				case TValueKind::AccessibleText:
					if (const auto* Text = std::get_if<TFormAccessibleText>(&Value))
					{
						if (std::holds_alternative<TAutomaticAccessibleText>(*Text))
							return TAccessibleText{ TAutomaticAccessibleText{} };
						return TAccessibleText{ TExplicitAccessibleText{
							DecodeUtf8(std::get<TFormExplicitAccessibleText>(*Text).Text, PathKey(Path, "text")) } };
					}
					break;
				case TValueKind::AccessibleRole:
					if (const auto* Role = std::get_if<TAccessibleRole>(&Value))
						return *Role;
					break;
				case TValueKind::ListColumnCollection:
					if (const auto* Data = std::get_if<TFormListColumnCollection>(&Value))
						return ListMetadata(*Data, Path);
					break;
				case TValueKind::ListItemCollection:
					if (const auto* Data = std::get_if<TFormListItemCollection>(&Value))
						return ListMetadata(*Data, Path);
					break;
				case TValueKind::ListGroupCollection:
					if (const auto* Data = std::get_if<TFormListGroupCollection>(&Value))
						return ListMetadata(*Data, Path);
					break;
				case TValueKind::Pen:
					if (const auto* Pen = std::get_if<TPenValue>(&Value))
						return *Pen;
					break;
				case TValueKind::Brush:
					if (const auto* Brush = std::get_if<TBrushValue>(&Value))
						return *Brush;
					break;
				case TValueKind::Civil:
					if (const auto* Text = std::get_if<std::string>(&Value))
					{
						try
						{
							return ParseCivilValue(*Text);
						}
						catch (const std::invalid_argument&)
						{
							Fail(E::InvalidValue, Path, "Canonical civil value", *Text, {}, std::current_exception());
						}
					}
					break;
				case TValueKind::Insets:
					if (const auto* Insets = std::get_if<TInsets>(&Value))
						return *Insets;
					break;
				case TValueKind::ScrollBar:
					if (const auto* Bar = std::get_if<TControlScrollBarValue>(&Value))
						return *Bar;
					break;
				case TValueKind::IndexSet:
					if (const auto* Indices = std::get_if<TIndexSet>(&Value))
						return *Indices;
					break;
				case TValueKind::Utf16StringList:
					if (const auto* List = std::get_if<TFormStringList>(&Value))
					{
						std::vector<std::wstring> Owned(0);
						Owned.reserve(List->GetCount());
						for (std::size_t I = 0; I < List->GetCount(); ++I)
						{
							const auto Wide = DecodeUtf8(List->GetItem(I), PathIndex(Path, I));
							Owned.emplace_back(Wide);
						}
						std::vector<std::wstring_view> Views(0);
						Views.reserve(Owned.size());
						for (const auto& Text : Owned)
							Views.emplace_back(Text);
						return TPropertyValue(std::in_place_type<TStringList>, std::span<const std::wstring_view>(Views));
					}
					break;
			}
			Fail(E::InvalidType, Path, "Exact metadata value kind");
		}

		TFormValue DocumentValue(const TPropertyValue& Value, std::string_view Path)
		{
			return std::visit(
				[&](const auto& Scalar) -> TFormValue
				{
					using T = std::decay_t<decltype(Scalar)>;
					if constexpr (std::same_as<T, std::wstring>)
					{
						const auto Utf8 = EncodeUtf8(Scalar, Path);
						return TFormValue(std::in_place_type<std::string>, Utf8.data(), Utf8.size());
					}
					else if constexpr (std::same_as<T, TCivilPropertyValue>)
					{
						return FormatCivilValue(Scalar);
					}
					else if constexpr (std::same_as<T, TAccessibleText>)
					{
						if (std::holds_alternative<TAutomaticAccessibleText>(Scalar))
							return TFormAccessibleText{ TAutomaticAccessibleText{} };
						return TFormAccessibleText{ TFormExplicitAccessibleText{
							EncodeUtf8(std::get<TExplicitAccessibleText>(Scalar).Text, PathKey(Path, "text")) } };
					}
					else if constexpr (std::same_as<T, TStringList>)
					{
						std::vector<std::string> Owned(0);
						Owned.reserve(Scalar.GetCount());
						for (std::size_t I = 0; I < Scalar.GetCount(); ++I)
						{
							const auto Text = EncodeUtf8(Scalar.GetItem(I), PathIndex(Path, I));
							Owned.emplace_back(Text);
						}
						std::vector<std::string_view> Views(0);
						Views.reserve(Owned.size());
						for (const auto& Text : Owned)
							Views.emplace_back(Text);
						return TFormValue(std::in_place_type<TFormStringList>, std::span<const std::string_view>(Views));
					}
					else if constexpr (std::same_as<T, TStatusBarPanelCollection>)
					{
						std::vector<TFormStatusBarPanel> Panels(0);
						Panels.reserve(Scalar.GetCount());
						for (std::size_t I = 0; I < Scalar.GetCount(); ++I)
						{
							const auto& P = Scalar.GetPanel(I);
							Panels.push_back({ EncodeUtf8(P.Text, PathKey(PathIndex(Path, I), "text")), P.Width, P.Kind, P.Bevel });
						}
						return TFormStatusBarPanelCollection(Panels);
					}
					else if constexpr (std::same_as<T, TFileDialogFilterCollection>)
					{
						return FileFiltersDocument(Scalar, Path);
					}
					else if constexpr (std::same_as<T, TListColumnCollection> || std::same_as<T, TListItemCollection> ||
						std::same_as<T, TListGroupCollection>)
					{
						return ListDocument(Scalar, Path);
					}
					else if constexpr (std::same_as<T, std::string>)
					{
						return TFormValue(std::in_place_type<std::string>, Scalar.data(), Scalar.size());
					}
					else if constexpr (std::same_as<T, TComponentRef<TComponent>>)
					{
						if (Scalar.GetIdentity())
						{
							Fail(E::InvalidReference, Path, "Empty static reference default");
						}
						return TFormValue(std::in_place_type<TDocumentReference>);
					}
					else
					{
						return TFormValue(std::in_place_type<T>, Scalar);
					}
				},
				Value);
		}

		TFormStringList SetMemberNames(std::span<const TPropertySetMember> Members, std::int64_t Bits)
		{
			std::vector<std::string_view> Names;
			for (const auto& Member : Members)
			{
				if (Bits & Member.Bit)
					Names.push_back(Member.Name);
			}
			return TFormStringList(Names);
		}

		TFormValue CanonicalPropertyValue(const TPropertyValue& Value, const TPropertyDescriptor& Property, std::string_view Path)
		{
			auto Result = DocumentValue(Value, Path);
			const auto Members = Property.GetSetMembers();
			if (Members.empty() || Property.GetKind() != TValueKind::Utf16StringList)
				return Result;
			std::int64_t Bits = 0;
			for (const auto& Name : std::get<TFormStringList>(Result).GetValues())
			{
				const auto It = std::ranges::find(Members, Name, &TPropertySetMember::Name);
				if (It == Members.end() || (Bits & It->Bit))
					Fail(E::InvalidValue, Path, "Distinct declared set members", Name);
				Bits |= It->Bit;
			}
			return SetMemberNames(Members, Bits);
		}

		void ValidateGestureLimits(const TGestureDefinitions& Items, std::string_view Path, const TFormLimits& Limits)
		{
			Bound(Items.GetCount(), Limits.ContainerEntries, Path);
			for (const auto& G : Items.GetValues())
			{
				Bound(G.Points.size(), Limits.ContainerEntries, Path);
				Text(EncodeUtf8(G.Name, Path), Path, Limits);
			}
		}

		void ValidateDocumentValue(const TFormValue& Value, std::string_view Path, const TFormLimits& Limits)
		{
			if (const auto* Items = std::get_if<TTrendSeries>(&Value))
				Bound(Items->size(), Limits.ContainerEntries, Path);
			if (const auto* Items = std::get_if<TGestureDefinitions>(&Value))
				ValidateGestureLimits(*Items, Path, Limits);
			if (const auto* Items = std::get_if<TDataGridColumns>(&Value))
			{
				Bound(Items->GetCount(), Limits.ContainerEntries, Path);
				for (const auto& S : Items->GetValues())
				{
					Text(EncodeUtf8(S.Caption, Path), Path, Limits);
					Text(EncodeUtf8(S.Format, Path), Path, Limits);
					Text(EncodeUtf8(S.FooterText, Path), Path, Limits);
				}
			}
			if (const auto* Items = std::get_if<THeaderSections>(&Value))
			{
				Bound(Items->GetCount(), Limits.ContainerEntries, Path);
				for (const auto& S : Items->GetValues())
					Text(EncodeUtf8(S.Text, Path), Path, Limits);
			}
			if (const auto* Items = std::get_if<TValueItemProps>(&Value))
			{
				Bound(Items->GetCount(), Limits.ContainerEntries, Path);
				for (const auto& P : Items->GetValues())
				{
					Text(EncodeUtf8(P.Key, Path), Path, Limits);
					Text(EncodeUtf8(P.EditMask, Path), Path, Limits);
					Bound(P.PickList.GetCount(), Limits.ContainerEntries, Path);
					for (const auto& S : P.PickList.GetValues())
						Text(EncodeUtf8(S, Path), Path, Limits);
				}
			}
			if (const auto* Tracks = std::get_if<TGridTracks>(&Value))
				Bound(Tracks->GetCount(), Limits.ContainerEntries, Path);
			if (const auto* Items = std::get_if<TComboExItems>(&Value))
			{
				Bound(Items->GetCount(), Limits.ContainerEntries, Path);
				for (const auto& Item : Items->GetValues())
					Text(EncodeUtf8(Item.Caption, Path), Path, Limits);
			}
			if (const auto* Indices = std::get_if<TIndexSet>(&Value); Indices && Indices->GetCount() > Limits.ContainerEntries)
				Fail(E::LimitExceeded, Path, "Bounded index set");
			if (const auto* ValueText = std::get_if<TFormAccessibleText>(&Value))
			{
				if (const auto* Explicit = std::get_if<TFormExplicitAccessibleText>(ValueText))
					Text(Explicit->Text, PathKey(Path, "text"), Limits);
			}
			if (const auto* Font = std::get_if<TFontValue>(&Value))
			{
				if (const auto* Explicit = std::get_if<TExplicitFont>(Font))
				{
					const auto Family = PathKey(Path, "family");
					Text(EncodeUtf8(Explicit->Family, Family), Family, Limits);
				}
			}
			if (const auto* Data = std::get_if<TFormFileDialogFilterCollection>(&Value))
				ValidateFileFiltersDocument(*Data, Path, Limits);
			if (const auto* Data = std::get_if<TFormListColumnCollection>(&Value))
				ValidateListDocument(*Data, Path, Limits);
			if (const auto* Data = std::get_if<TFormListItemCollection>(&Value))
				ValidateListDocument(*Data, Path, Limits);
			if (const auto* Data = std::get_if<TFormListGroupCollection>(&Value))
				ValidateListDocument(*Data, Path, Limits);
			if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Value))
			{
				Bound(Panels->GetCount(), Limits.ContainerEntries, Path);
				for (std::size_t I = 0; I < Panels->GetCount(); ++I)
					Text(Panels->GetPanel(I).Text, PathKey(PathIndex(Path, I), "text"), Limits);
			}
			if (const auto* Images = std::get_if<TImageCollection>(&Value))
			{
				ValidateDocumentImages(*Images, Path, Limits);
			}
			if (const auto* String = std::get_if<std::string>(&Value))
				Text(*String, Path, Limits);
			if (const auto* List = std::get_if<TFormStringList>(&Value))
			{
				Bound(List->GetCount(), Limits.ContainerEntries, Path);
				std::size_t Bytes = 0;
				for (std::size_t I = 0; I < List->GetCount(); ++I)
				{
					const auto Item = List->GetItem(I);
					const auto Location = PathIndex(Path, I);
					Text(Item, Location, Limits);
					if (Item.size() > Limits.StringBytes - Bytes)
						Fail(E::LimitExceeded, Location, "String-list aggregate bytes within limit");
					Bytes += Item.size();
				}
			}
		}

		std::optional<std::string> DerivedComboCaption(const TFormNode& Node, const TClassDescriptor& Type)
		{
			if (!std::ranges::any_of(Type.GetEffectiveGroups(),
					[](const auto* G)
					{
						return G->GetName() == "ComboData";
					}))
				return {};
			const auto FindValue = [&](const char* Name) -> const TFormValue*
			{
				const auto It = std::ranges::find(Node.Properties, Name, &TFormProperty::Name);
				return It == Node.Properties.end() ? nullptr : &It->Value;
			};
			const auto Integer = [&](const char* Name)
			{
				const auto* V = FindValue(Name);
				return V ? std::get<std::int64_t>(*V) : std::get<std::int64_t>(*Type.FindDefault(Name));
			};
			const auto Index = Integer("SelectedIndex");
			if (Index < 0)
				return Integer("Style") == 0 ? std::optional<std::string>("") : std::nullopt;
			if (const auto* Items = FindValue("Items"))
			{
				const auto& List = std::get<TFormStringList>(*Items);
				if (static_cast<std::uint64_t>(Index) < List.GetCount())
					return std::string(List.GetItem(static_cast<std::size_t>(Index)));
			}
			else
			{
				const auto& List = std::get<TStringList>(*Type.FindDefault("Items"));
				if (static_cast<std::uint64_t>(Index) < List.GetCount())
					return EncodeUtf8(List.GetItem(static_cast<std::size_t>(Index)), "Items");
			}
			return {};
		}

		void NormalizeProperties(TFormNode& Node, const TClassDescriptor& Type, std::string_view Path, const TFormLimits& Limits)
		{
			const auto Base = PathKey(Path, "properties");
			Bound(Node.Properties.size(), (std::min)(Limits.ContainerEntries, Limits.PropertyEntries), Base);
			std::vector<TPropertyAssignment> Supplied(0);
			Supplied.reserve(Node.Properties.size());
			for (std::size_t Index = 0; Index < Node.Properties.size(); ++Index)
			{
				const auto& Entry = Node.Properties[Index];
				const auto Location = PathKey(Base, Entry.Name);
				Text(Entry.Name, Location, Limits);
				for (std::size_t Previous = 0; Previous < Index; ++Previous)
				{
					if (Node.Properties[Previous].Name == Entry.Name)
					{
						Fail(E::DuplicateKey, Location, "Unique property", Entry.Name, Node.Id);
					}
				}
				const auto* Property = Type.FindProperty(Entry.Name);
				if (!Property)
				{
					Fail(E::UnknownProperty, Location, "Registered property", Entry.Name, Node.Id);
				}
				if (Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
				{
					Fail(E::ForbiddenProperty, Location, "Writable persistent value", Entry.Name, Node.Id);
				}
				ValidateDocumentValue(Entry.Value, Location, Limits);
				const auto Value = [&]
				{
					try
					{
						auto Converted = MetadataValue(Entry.Value, *Property, Location);
						Property->Validate(Converted);
						if (Property->GetKind() == TValueKind::Geometry)
							Detail::ValidateControlGeometryShape(
								std::get<TControlGeometry>(Converted), std::get<TControlGeometry>(*Type.FindDefault(Entry.Name)));
						return Converted;
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (const TFormError&)
					{
						throw;
					}
					catch (...)
					{
						Fail(E::InvalidValue, Location, "Descriptor-valid value", Entry.Name, Node.Id, std::current_exception());
					}
				}();
				Supplied.emplace_back(Entry.Name, Value);
			}
			if (std::ranges::find(Supplied, "Caption", &TPropertyAssignment::Name) == Supplied.end())
			{
				if (const auto Caption = DerivedComboCaption(Node, Type))
					Supplied.emplace_back("Caption", DecodeUtf8(*Caption, Base));
			}
			// Groups are checked separately to identify the actual group in diagnostics.
			{
				for (const auto* Descriptor : Type.GetEffectiveGroups())
				{
					const auto& Group = *Descriptor;
					std::vector<TPropertyValue> Values(0);
					Values.reserve(Group.GetMembers().size());
					for (const auto& Member : Group.GetMembers())
					{
						const auto* Value = Type.FindDefault(Member);
						for (const auto& Input : Supplied)
						{
							if (Input.Name == Member)
							{
								Value = &Input.Value;
								break;
							}
						}
						if (!Value)
						{
							Fail(E::InvalidValue, PathKey(Base, Member), "Declared default", Member, Node.Id);
						}
						Values.emplace_back(*Value);
					}
					try
					{
						Group.Validate(Values);
						const auto Members = Group.GetMembers();
						const auto Exact = [&](const auto& Name)
						{
							return Type.FindProperty(Name)->GetWireFormat() == TPropertyWireFormat::Decimal;
						};
						if (std::ranges::any_of(Members, Exact))
						{
							// The declared precision belongs to the group. Apply it to supplied values and defaults alike.
							const auto Current = Values;
							const std::vector<std::string_view> Keys(Members.begin(), Members.end());
							Group.PreparePatch(Current, Values, Keys);
							for (std::size_t I = 0; I < Members.size(); ++I)
							{
								if (!Exact(Members[I]))
									continue;
								const auto At = std::ranges::find(Supplied, Members[I], &TPropertyAssignment::Name);
								if (At == Supplied.end())
									Supplied.emplace_back(Members[I], Values[I]);
								else
									At->Value = Values[I];
							}
						}
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (...)
					{
						Fail(E::InvalidGroup, Base, "Valid complete property group", Group.GetName(), Node.Id, std::current_exception());
					}
				}
			}
			const auto Prepared = Type.PreparePersistentValues(Supplied);
			Bound(Prepared.GetValues().size(), (std::min)(Limits.ContainerEntries, Limits.PropertyEntries), Base);
			std::vector<TFormProperty> Complete(0);
			Complete.reserve(Prepared.GetValues().size());
			for (const auto& Value : Prepared.GetValues())
			{
				const auto Location = PathKey(Base, Value.Name);
				Text(Value.Name, Location, Limits);
				const auto* Original = static_cast<const TFormValue*>(nullptr);
				if (Type.FindProperty(Value.Name)->GetKind() == TValueKind::ComponentReference ||
					Type.FindProperty(Value.Name)->GetKind() == TValueKind::StatusBarPanelCollection)
				{
					for (const auto& Entry : Node.Properties)
					{
						if (Entry.Name == Value.Name)
						{
							Original = &Entry.Value;
							break;
						}
					}
				}
				if (Original)
				{
					Complete.emplace_back(Value.Name, *Original);
				}
				else
				{
					Complete.emplace_back(Value.Name, CanonicalPropertyValue(Value.Value, *Type.FindProperty(Value.Name), Location));
				}
				ValidateDocumentValue(Complete.back().Value, Location, Limits);
			}
			Node.Properties.swap(Complete);
		}

		struct TNodeLocation
		{
			std::size_t Index, Depth;
			std::string Path;

			TNodeLocation()
				: Index(0)
				, Depth(0)
				, Path("")
			{
			}

			TNodeLocation(std::size_t Index, std::size_t Depth, std::string_view Path)
				: Index(Index)
				, Depth(Depth)
				, Path(Path)
			{
			}

			TNodeLocation(const TNodeLocation&) = default;
		};

		void ValidateOpaque(const TFormNode& Node, std::string_view Path, const TFormLimits& Limits, std::size_t Depth, bool Forest)
		{
			try
			{
				if (!Node.Opaque)
					Fail(E::UnknownClass, PathKey(Path, "class"), "Validated opaque class payload", Node.Class, Node.Id);
				const auto& Opaque = Detail::TOpaqueFormAccess::Get(*Node.Opaque);
				if (Node.Class != Opaque.OriginalClass || Node.HasParent != Opaque.HasParent)
					Fail(E::InvalidType, Path, "Preserved class and visual envelope", Node.Class, Node.Id);
				if (!Node.Properties.empty() || !Node.Events.empty())
					Fail(E::ForbiddenProperty, Path, "Opaque properties and events remain read-only", Node.Class, Node.Id);
				Bound(Opaque.Source->size(), Limits.InputBytes, Path);
				Bound(Opaque.Properties.size(), Limits.PropertyEntries, PathKey(Path, "properties"));
				Bound(Opaque.Events.size(), Limits.EventEntries, PathKey(Path, "events"));
				Bound(Opaque.ContainerEntries, Limits.ContainerEntries, Path);
				Bound(Opaque.StringBytes, Limits.StringBytes, Path);
				Bound(Opaque.StringListBytes, Limits.StringBytes, PathKey(Path, "properties"));
				Bound(Opaque.SymbolBytes, Limits.SymbolBytes, PathKey(Path, "events"));
				Bound(Opaque.ImageDimension, Limits.ImageDimension, PathKey(Path, "properties"));
				Bound(Opaque.PngBytes, Limits.PngBytes, PathKey(Path, "properties"));
				Bound(2 * Depth - 1 + Opaque.JsonDepth + (Forest ? 1 : 0), Limits.JsonDepth, Path);
			}
			catch (const TFormError& Error)
			{
				WithClass(Error, Node.Id, Node.Class);
			}
		}

		void ValidateFrameStructure(const TFormDocumentData& Data);

		TFormDocument Normalize(const TFormDocument& Input, const TFormClassCatalog& Catalog, const TFormLimits& Limits,
			const std::vector<std::string>* Forest = nullptr, TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict,
			std::vector<Detail::TFormValidationDependency>* Dependencies = nullptr)
		{
			CheckLimits(Limits);
			TFormDocument Result(Input);
			auto& Data = Result.GetData();
			Data.Unresolved.clear();
			const auto Version = Forest ? TFormFragment::CurrentVersion : TFormDocumentData::CurrentVersion;
			if (Data.Version != Version)
			{
				Fail(E::UnsupportedVersion, "/version", "Version " + std::to_string(Version), std::to_string(Data.Version));
			}
			Bound(Forest ? 4 : 2, Limits.ContainerEntries, "");
			Bound(Data.Nodes.size(), Limits.Components, "/root");
			if (Data.Nodes.empty())
			{
				Fail(E::InvalidOwnership, "/root", "One root ownership closure");
			}
			if (!Forest)
				Id(Data.Root, "/root/id");
			const auto Root = Forest ? Data.Nodes.size() : FindNode(Data, Data.Root, "/root/id");
			const bool Module = !Forest && Data.Nodes[Root].Class == "TDataModule";
			Bound(Data.Modules.size(), Limits.ContainerEntries, "/modules");
			for (const auto& [Name, File] : Data.Modules)
			{
				const auto Location = PathKey("/modules", Name);
				Text(Name, Location, Limits);
				Text(File, Location, Limits);
				Bound(Name.size(), Limits.NameBytes, Location);
				try
				{
					TComponent::ValidateName(Name);
					const std::filesystem::path Path(std::u8string_view(reinterpret_cast<const char8_t*>(File.data()), File.size()));
					if (Name.empty() || Path.has_root_path() || Path.filename().empty() || File.find('\0') != File.npos)
						Fail(E::InvalidValue, Location, "Module name and relative file path", File);
				}
				catch (const std::invalid_argument&)
				{
					Fail(E::InvalidName, Location, "Module name", Name);
				}
			}
			std::map<std::string_view, std::size_t> IndexById;
			for (std::size_t Index = 0; Index < Data.Nodes.size(); ++Index)
			{
				Id(Data.Nodes[Index].Id, "/root/id");
				if (!IndexById.emplace(Data.Nodes[Index].Id, Index).second)
				{
					Fail(E::DuplicateId, "/root/id", "Unique document ID", Data.Nodes[Index].Id);
				}
			}
			const auto Lookup = [&](std::string_view Id, std::string_view Path) -> std::size_t
			{
				const auto Position = IndexById.find(Id);
				if (Position == IndexById.end())
				{
					Fail(E::UnresolvedReference, Path, "In-document component ID", Id);
				}
				return Position->second;
			};
			std::map<std::string_view, std::set<std::string, std::less<>>> UnresolvedRules;
			std::string_view Consumer;
			std::set<std::tuple<std::string_view, std::string_view, std::string>> DependencyRules;
			auto RecordUnresolved = [&](std::string_view Id, std::string_view Class, std::string_view Rule)
			{
				const auto Position = Lookup(Id, "");
				const auto& StableId = Data.Nodes[Position].Id;
				if (Dependencies && !Consumer.empty())
				{
					const auto& StableConsumer = Data.Nodes[Lookup(Consumer, "")].Id;
					if (DependencyRules.emplace(StableConsumer, StableId, std::string(Rule)).second)
						Dependencies->emplace_back(StableConsumer, StableId, Rule);
				}
				auto& Rules = UnresolvedRules[StableId];
				if (Rules.find(Rule) != Rules.end())
					return;
				Rules.emplace(Rule);
				Data.Unresolved.emplace_back(Id, Class, Rule);
			};
			std::vector<TNodeLocation> Locations(0), Pending(0);
			Locations.reserve(Data.Nodes.size());
			Pending.reserve(Data.Nodes.size());
			std::vector<bool> Seen(Data.Nodes.size(), false);
			if (Forest)
			{
				Bound(Forest->size(), Limits.Components, "/components");
				if (Forest->empty())
					Fail(E::InvalidOwnership, "/components", "Nonempty ownership forest");
				for (std::size_t I = Forest->size(); I > 0; --I)
					Pending.emplace_back(Lookup((*Forest)[I - 1], "/components"), 1, PathIndex("/components", I - 1));
			}
			else
				Pending.emplace_back(Root, 1, "/root");
			while (!Pending.empty())
			{
				const auto Current = Pending.back();
				Pending.pop_back();
				if (Seen[Current.Index])
				{
					Fail(E::InvalidOwnership, Current.Path, "Acyclic, exclusively owned components");
				}
				Seen[Current.Index] = true;
				Bound(Current.Depth, Limits.OwnershipDepth, Current.Path);
				Locations.emplace_back(Current);
				const auto& Node = Data.Nodes[Current.Index];
				const auto Base = PathKey(Current.Path, "components");
				Bound(Node.Components.size(), Limits.ContainerEntries, Base);
				std::set<std::string> SiblingNames;
				for (std::size_t Index = 0; Index < Node.Components.size(); ++Index)
				{
					Text(Node.Components[Index], PathIndex(Base, Index), Limits);
					Id(Node.Components[Index], PathIndex(Base, Index));
					const auto Child = Lookup(Node.Components[Index], PathIndex(Base, Index));
					const auto Folded = FoldName(Data.Nodes[Child].Name);
					if (!Forest && Current.Index == Root && Folded == FoldName(Node.Name))
						Fail(E::DuplicateName, PathKey(PathIndex(Base, Index), "name"), "Name distinct from /root/name", Node.Name);
					if (!SiblingNames.emplace(Folded).second)
					{
						Fail(E::DuplicateName, PathKey(PathIndex(Base, Index), "name"), "Unique owned-sibling name", Data.Nodes[Child].Name,
							Data.Nodes[Child].Id);
					}
				}
				// Capacity/closure checks keep even malicious shared ownership bounded.
				if (Pending.size() + Node.Components.size() > Data.Nodes.size())
				{
					Fail(E::InvalidOwnership, Base, "Exclusive ownership tree");
				}
				for (std::size_t Index = Node.Components.size(); Index > 0; --Index)
				{
					Pending.emplace_back(
						Lookup(Node.Components[Index - 1], PathIndex(Base, Index - 1)), Current.Depth + 1, PathIndex(Base, Index - 1));
				}
			}
			if (Locations.size() != Data.Nodes.size())
			{
				Fail(E::InvalidOwnership, "/root", "Complete ownership closure without outside nodes");
			}
			std::vector<const TClassDescriptor*> Types(Data.Nodes.size());
			for (const auto& Location : Locations)
			{
				auto& Node = Data.Nodes[Location.Index];
				Consumer = Node.Id;
				const auto& Path = Location.Path;
				Text(Node.Id, PathKey(Path, "id"), Limits);
				Text(Node.Class, PathKey(Path, "class"), Limits);
				Text(Node.Name, PathKey(Path, "name"), Limits);
				Bound(Node.Name.size(), Limits.NameBytes, PathKey(Path, "name"));
				if (Node.Name.empty())
				{
					Fail(E::InvalidName, PathKey(Path, "name"), "Nonempty ASCII identifier", {}, Node.Id);
				}
				try
				{
					TComponent::ValidateName(Node.Name);
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (...)
				{
					Fail(E::InvalidName, PathKey(Path, "name"), "ASCII identifier", Node.Name, Node.Id, std::current_exception());
				}
				const auto* Type = Catalog.Find(Node.Class);
				if (!Type)
				{
					if (Policy == TFormDocumentPolicy::Strict || Catalog.Classify(Node.Class) == TFormClassStatus::Ineligible || Node.Class.empty())
						Fail(E::UnknownClass, PathKey(Path, "class"), "Explicitly eligible class", Node.Class, Node.Id);
					ValidateOpaque(Node, Path, Limits, Location.Depth, Forest != nullptr);
					Bound(5 + (Forest != nullptr) + Node.HasParent, Limits.ContainerEntries, Path);
					if (Location.Index == Root && (!Node.HasParent || Node.Parent.Id))
						Fail(E::InvalidParent, Path, "Visual root with null Parent", Node.Class, Node.Id);
					if (!Node.HasParent && Node.Parent.Id)
						Fail(E::InvalidParent, PathKey(Path, "parent"), "No hidden Parent on nonvisual node", {}, Node.Id);
					if (Node.Parent.Id)
						Id(*Node.Parent.Id, PathKey(Path, "parent"));
					RecordUnresolved(Node.Id, Node.Class, "UnavailableClass");
					continue;
				}
				if (!Node.FragmentParentClass.empty())
				{
					const auto* External = Catalog.Find(Node.FragmentParentClass);
					if (!Forest || Node.Parent.Id || !External || !External->GetChildProperties())
						Fail(E::InvalidParent, PathKey(Path, "parentClass"), "A fragment root with a contributing parent class");
				}
				Type = &Catalog.PropertyClass(Data, Node);
				if (Node.Opaque)
				{
					ValidateOpaque(Node, Path, Limits, Location.Depth, Forest != nullptr);
					try
					{
						Detail::TOpaqueFormAccess::Get(*Node.Opaque).Materialize(Node, *Type, Limits);
						Node.Opaque.reset();
					}
					catch (const TFormError& Error)
					{
						const auto& D = Error.GetDiagnostic();
						Fail(D.Code, std::string(Path) + D.Path, D.Expected, D.Actual, Node.Id, D.Cause, D.Byte);
					}
				}
				if (Forest && !Type->CanConstruct())
					Fail(E::UnknownClass, PathKey(Path, "class"), "Fragment class factory", Node.Class, Node.Id);
				Types[Location.Index] = Type;
				const auto Caps = Type->GetVisualCapabilities();
				Bound(5 + (Forest != nullptr) + Caps.Visual, Limits.ContainerEntries, Path);
				Bound(2 * Location.Depth + 1 + (Forest ? 1 : 0), Limits.JsonDepth, Path);
				if (Location.Index == Root)
				{
					if (!Module &&
						(!Caps.Visual || (!Caps.TopLevelOnly && !Caps.Frame) || !Caps.AcceptsChildren || !Node.HasParent || Node.Parent.Id))
					{
						Fail(E::InvalidParent, Path, "Top-level root form with null Parent", Node.Class, Node.Id);
					}
				}
				else if (Caps.TopLevelOnly || Node.Class == "TDataModule")
				{
					Fail(E::InvalidParent, Path, "No nested top-level forms", Node.Class, Node.Id);
				}
				if (Module)
				{
					if (Caps.Visual)
						Fail(E::InvalidParent, Path, "Only nonvisual components in a data module", Node.Class, Node.Id);
					if (Type && Detail::RequiresCommandRoot(*Type))
						Fail(E::InvalidOwnership, Path, "Action managers and popup action bars require a form", Node.Class, Node.Id);
				}
				if (!Node.Parent.Module.empty() || !Node.Parent.Path.empty())
					Fail(E::InvalidParent, Path, "Local parent");
				if (Node.HasParent != Caps.Visual)
				{
					Fail(Caps.Visual ? E::MissingField : E::UnknownField, PathKey(Path, "parent"), "Parent field exactly on visual nodes", {},
						Node.Id);
				}
				if (!Node.HasParent && Node.Parent.Id)
				{
					Fail(E::InvalidParent, PathKey(Path, "parent"), "No hidden Parent on a nonvisual node", {}, Node.Id);
				}
				if (Node.Parent.Id)
				{
					Text(*Node.Parent.Id, PathKey(Path, "parent"), Limits);
					Id(*Node.Parent.Id, PathKey(Path, "parent"));
				}
				try
				{
					NormalizeProperties(Node, *Type, Path, Limits);
				}
				catch (const TFormError& Error)
				{
					const auto& Diagnostic = Error.GetDiagnostic();
					if (!Diagnostic.ComponentId.empty())
					{
						throw;
					}
					Fail(Diagnostic.Code, Diagnostic.Path, Diagnostic.Expected, Diagnostic.Actual, Node.Id, Diagnostic.Cause, Diagnostic.Byte);
				}
				for (const auto& Property : Node.Properties)
				{
					if (std::holds_alternative<TImageCollection>(Property.Value))
					{
						const auto Default =
							CanonicalPropertyValue(*Type->FindDefault(Property.Name), *Type->FindProperty(Property.Name), Property.Name);
						if (Property.Value != Default)
						{
							Bound(2 * Location.Depth + 5, Limits.JsonDepth, PathKey(PathKey(Path, "properties"), Property.Name));
						}
					}
					if (const auto* Ref = std::get_if<TDocumentReference>(&Property.Value); Ref && (!Ref->Module.empty() || !Ref->Path.empty()))
					{
						const auto LocationPath = PathKey(PathKey(Path, "properties"), Property.Name);
						Text(Ref->Path, LocationPath, Limits);
						Text(Ref->Module, LocationPath, Limits);
						Bound(2, Limits.ContainerEntries, LocationPath);
						Bound(2 * Location.Depth + 2 + (Forest != nullptr), Limits.JsonDepth, LocationPath);
						try
						{
							if (Ref->Id || Ref->Module.empty())
								Fail(E::InvalidReference, LocationPath, "Qualified module reference");
							TComponent::ValidateName(Ref->Module);
							for (std::string_view Part = Ref->Path;;)
							{
								const auto Dot = Part.find('.');
								if (!Dot || Part.empty())
									Fail(E::InvalidReference, LocationPath, "Component ownership path", Ref->Path);
								TComponent::ValidateName(Part.substr(0, Dot));
								if (Dot == Part.npos)
									break;
								Part.remove_prefix(Dot + 1);
							}
						}
						catch (const std::invalid_argument&)
						{
							Fail(E::InvalidReference, LocationPath, "Module name and component ownership path", Ref->Path);
						}
					}
					if (const auto* Ref = std::get_if<TDocumentReference>(&Property.Value); Ref && Ref->Id)
					{
						Bound(2 * Location.Depth + 2 + (Forest ? 1 : 0), Limits.JsonDepth, PathKey(PathKey(Path, "properties"), Property.Name));
					}
				}
				const auto EventPath = PathKey(Path, "events");
				Bound(Node.Events.size(), (std::min)(Limits.ContainerEntries, Limits.EventEntries), EventPath);
				for (std::size_t Index = 0; Index < Node.Events.size(); ++Index)
				{
					const auto& Event = Node.Events[Index];
					const auto EventLocation = PathKey(EventPath, Event.Name);
					Text(Event.Name, EventLocation, Limits);
					Text(Event.Symbol, EventLocation, Limits);
					Bound(Event.Symbol.size(), Limits.SymbolBytes, EventLocation);
					for (std::size_t Previous = 0; Previous < Index; ++Previous)
					{
						if (Node.Events[Previous].Name == Event.Name)
						{
							Fail(E::DuplicateKey, EventLocation, "Unique event", Event.Name, Node.Id);
						}
					}
					const auto* Descriptor = Type->FindEvent(Event.Name);
					if (!Descriptor)
					{
						Fail(E::UnknownEvent, EventLocation, "Registered event name", Event.Name, Node.Id);
					}
					if (Event.Symbol.empty())
					{
						Fail(E::InvalidEvent, EventLocation, "Nonempty symbol for registered event", Event.Symbol, Node.Id);
					}
				}
			}
			std::set<const std::string*> OpaqueSources;
			std::size_t OpaqueBytes = 0;
			for (const auto& Location : Locations)
				if (const auto& Payload = Data.Nodes[Location.Index].Opaque)
				{
					const auto& Source = Detail::TOpaqueFormAccess::Get(*Payload).Source;
					if (OpaqueSources.insert(Source.get()).second)
					{
						if (Source->size() > Limits.InputBytes - OpaqueBytes)
							Fail(E::LimitExceeded, Location.Path, "Retained opaque bytes within input byte limit", {}, Data.Nodes[Location.Index].Id);
						OpaqueBytes += Source->size();
					}
				}
			for (const auto& Location : Locations)
			{
				const auto& Node = Data.Nodes[Location.Index];
				const auto* Type = Types[Location.Index];
				for (std::size_t I = 0; I < Node.Components.size(); ++I)
				{
					const auto Path = PathIndex(PathKey(Location.Path, "components"), I);
					const auto Child = Lookup(Node.Components[I], Path);
					const auto* ChildType = Types[Child];
					Consumer = Data.Nodes[Child].Id;
					if (!Type || !ChildType)
					{
						const auto& Missing = !Type ? Node : Data.Nodes[Child];
						RecordUnresolved(Missing.Id, Missing.Class, "Owner");
						continue;
					}
					try
					{
						ChildType->ValidateOwner(*Type);
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (...)
					{
						Fail(E::InvalidOwnership, Path, "Compatible owning class", Node.Class, Data.Nodes[Child].Id, std::current_exception());
					}
				}
			}
			for (const auto& Location : Locations)
			{
				const auto& Node = Data.Nodes[Location.Index];
				Consumer = Node.Id;
				const auto ParentPath = PathKey(Location.Path, "parent");
				if (Node.HasParent && Location.Index != Root)
				{
					if (!Node.Parent.Id && !Forest)
						Fail(E::InvalidParent, ParentPath, "Visual Parent reaching root", {}, Node.Id);
					if (Node.Parent.Id)
					{
						const auto Parent = Lookup(*Node.Parent.Id, ParentPath);
						if (!Data.Nodes[Parent].HasParent)
							Fail(E::InvalidParent, ParentPath, "Visual parent node", *Node.Parent.Id, Node.Id);
						if (Types[Location.Index] && Types[Parent])
						{
							try
							{
								Types[Location.Index]->ValidateVisualParent(*Types[Parent]);
							}
							catch (const std::bad_alloc&)
							{
								throw;
							}
							catch (...)
							{
								Fail(E::InvalidParent, ParentPath, "Compatible visual container", *Node.Parent.Id, Node.Id, std::current_exception());
							}
						}
						else
						{
							const auto& Missing = Types[Location.Index] ? Data.Nodes[Parent] : Node;
							RecordUnresolved(Missing.Id, Missing.Class, "VisualParent");
						}
						auto Current = Location.Index;
						for (std::size_t Steps = 0; Current != Root; ++Steps)
						{
							if (Steps >= Data.Nodes.size())
								Fail(E::VisualCycle, ParentPath, "Acyclic Parent path", {}, Node.Id);
							const auto& Link = Data.Nodes[Current];
							if (!Link.Parent.Id)
							{
								if (Forest)
									break;
								Fail(E::InvalidParent, ParentPath, "Parent path to root", {}, Node.Id);
							}
							Current = Lookup(*Link.Parent.Id, ParentPath);
						}
					}
				}
				for (const auto& Property : Node.Properties)
				{
					if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Property.Value))
					{
						std::vector<std::size_t> Assigned;
						for (std::size_t I = 0; I < Panels->GetCount(); ++I)
						{
							const auto& Id = Panels->GetPanel(I).Control;
							if (!Id)
								continue;
							const auto Path = PathKey(PathIndex(PathKey(PathKey(Location.Path, "properties"), Property.Name), I), "control");
							const auto Target = Lookup(*Id, Path);
							if (Data.Nodes[Target].Parent.Id != Node.Id || (Types[Target] && Types[Target]->GetVisualCapabilities().Windowless) ||
								std::ranges::find(Assigned, Target) != Assigned.end())
								Fail(E::InvalidReference, Path, "A distinct child of the status bar", *Id, Node.Id);
							Assigned.push_back(Target);
						}
					}
					if (const auto* Reference = std::get_if<TDocumentReference>(&Property.Value); Reference && Reference->Id)
					{
						const auto Path = PathKey(PathKey(Location.Path, "properties"), Property.Name);
						Text(*Reference->Id, Path, Limits);
						Id(*Reference->Id, Path);
						const auto Target = Lookup(*Reference->Id, Path);
						if (!Types[Target])
						{
							const auto& Missing = Data.Nodes[Target];
							RecordUnresolved(Missing.Id, Missing.Class, "ReferenceType");
							continue;
						}
						try
						{
							Types[Location.Index]->FindProperty(Property.Name)->ValidateReferenceType(*Types[Target]);
						}
						catch (const std::bad_alloc&)
						{
							throw;
						}
						catch (...)
						{
							Fail(E::InvalidReference, Path, "Compatible target class", *Reference->Id, Node.Id, std::current_exception());
						}
					}
				}
			}
			for (const auto& Location : Locations)
			{
				const auto& Node = Data.Nodes[Location.Index];
				if (!Node.Opaque)
					continue;
				Consumer = Node.Id;
				for (const auto& Reference : Node.Opaque->GetReferences())
				{
					const auto Path = Location.Path + std::string(Reference.GetPath());
					try
					{
						Id(Reference.GetId(), Path);
						(void)Lookup(Reference.GetId(), Path);
					}
					catch (const TFormError& Error)
					{
						WithClass(Error, Node.Id, Node.Class);
					}
					RecordUnresolved(Node.Id, Node.Class, "OpaqueReferenceType");
				}
			}
			Bound(Data.ZOrder.size(), Limits.ContainerEntries, "/zOrder");
			Bound(3, Limits.JsonDepth, "/zOrder");
			for (std::size_t Index = 0; Index < Data.ZOrder.size(); ++Index)
			{
				const auto& Entry = Data.ZOrder[Index];
				const auto Path = PathKey("/zOrder", Entry.Container);
				Text(Entry.Container, Path, Limits);
				Id(Entry.Container, Path);
				const auto Container = Lookup(Entry.Container, Path);
				if (!Data.Nodes[Container].HasParent || (Types[Container] && !Types[Container]->GetVisualCapabilities().AcceptsChildren))
				{
					Fail(E::ZOrderMismatch, Path, "Child-accepting container entry");
				}
				for (std::size_t Previous = 0; Previous < Index; ++Previous)
				{
					if (Data.ZOrder[Previous].Container == Entry.Container)
					{
						Fail(E::DuplicateKey, Path, "Unique visual container key");
					}
				}
				Bound(Entry.Children.size(), Limits.ContainerEntries, Path);
				std::size_t Expected = 0;
				for (const auto& Node : Data.Nodes)
				{
					if (Node.HasParent && Node.Parent.Id && *Node.Parent.Id == Entry.Container)
					{
						++Expected;
					}
				}
				if (Entry.Children.size() != Expected)
				{
					Fail(E::ZOrderMismatch, Path, "Exact immediate visual-child membership");
				}
				for (std::size_t ChildIndex = 0; ChildIndex < Entry.Children.size(); ++ChildIndex)
				{
					const auto ChildPath = PathIndex(Path, ChildIndex);
					Text(Entry.Children[ChildIndex], ChildPath, Limits);
					Id(Entry.Children[ChildIndex], ChildPath);
					const auto Child = Lookup(Entry.Children[ChildIndex], ChildPath);
					if (!Data.Nodes[Child].HasParent || !Data.Nodes[Child].Parent.Id || *Data.Nodes[Child].Parent.Id != Entry.Container)
					{
						Fail(E::ZOrderMismatch, ChildPath, "Child under declared Parent", Entry.Children[ChildIndex]);
					}
					for (std::size_t Previous = 0; Previous < ChildIndex; ++Previous)
					{
						if (Entry.Children[Previous] == Entry.Children[ChildIndex])
						{
							Fail(E::ZOrderMismatch, ChildPath, "Unique child membership");
						}
					}
				}
			}
			for (const auto& Location : Locations)
			{
				const auto& Current = Data.Nodes[Location.Index];
				const bool HasChildren = std::any_of(Data.Nodes.begin(), Data.Nodes.end(),
					[&](const auto& Node)
					{
						return Node.HasParent && Node.Parent.Id == Current.Id;
					});
				if ((Types[Location.Index] && Types[Location.Index]->GetVisualCapabilities().AcceptsChildren) ||
					(Current.Id == Data.Root && !Module) || HasChildren)
				{
					const auto& Node = Data.Nodes[Location.Index];
					if (std::none_of(Data.ZOrder.begin(), Data.ZOrder.end(),
							[&](const auto& Entry)
							{
								return Entry.Container == Node.Id;
							}))
					{
						Fail(E::ZOrderMismatch, PathKey("/zOrder", Node.Id), "Required container order including empty arrays", {}, Node.Id);
					}
				}
			}
			if (std::any_of(Types.begin(), Types.end(),
					[](const auto* Type)
					{
						return Type && (Type->HasGraphValidator() || Type->HasCompositionValidator());
					}))
			{
				struct TGraphStorage
				{
					std::vector<TPropertyAssignment> Values = std::vector<TPropertyAssignment>(0);
					std::vector<std::string_view> Children = std::vector<std::string_view>(0);
					std::vector<std::string_view> VisualChildren = std::vector<std::string_view>(0);
					std::vector<TComponentGraphReference> References = std::vector<TComponentGraphReference>(0);
					std::vector<TComponentGraphEvent> Events = std::vector<TComponentGraphEvent>(0);
				};

				std::vector<TGraphStorage> Storage(Data.Nodes.size());
				std::vector<TComponentGraphNode> Nodes(Data.Nodes.size());
				std::vector<TComponentGraphIndex> Index(0);
				Index.reserve(IndexById.size());
				for (const auto& [Id, Position] : IndexById)
					Index.push_back({ Id, Position });
				for (std::size_t I = 0; I < Data.Nodes.size(); ++I)
				{
					const auto& Node = Data.Nodes[I];
					auto& S = Storage[I];
					auto& N = Nodes[I];
					N.Id = Node.Id;
					N.SetClass(Node.Class, Types[I]);
					N.HasParent = Node.HasParent;
					N.Parent = Node.Parent.Id ? std::optional<std::string_view>(*Node.Parent.Id) : std::nullopt;
					S.Values.reserve(Node.Properties.size());
					S.References.reserve(Node.Properties.size());
					S.Children.reserve(Node.Components.size());
					S.Events.reserve(Node.Events.size());
					for (const auto& P : Node.Properties)
					{
						const auto Value = MetadataValue(P.Value, *Types[I]->FindProperty(P.Name), "");
						S.Values.emplace_back(P.Name, Value);
						if (const auto* R = std::get_if<TDocumentReference>(&P.Value))
							S.References.push_back({ P.Name, R->Id ? std::optional<std::string_view>(*R->Id) : std::nullopt });
					}
					if (Node.Opaque)
						for (const auto& Reference : Node.Opaque->GetReferences())
							S.References.push_back({ Reference.GetPath(), Reference.GetId() });
					for (const auto& Id : Node.Components)
					{
						S.Children.push_back(Id);
						Nodes[Lookup(Id, "")].Owner = Node.Id;
					}
					for (const auto& Event : Node.Events)
						S.Events.push_back({ Event.Name, Event.Symbol });
					N.Values = S.Values;
					N.Children = S.Children;
					N.References = S.References;
					N.Events = S.Events;
				}
				for (const auto& Order : Data.ZOrder)
				{
					const auto At = Lookup(Order.Container, "");
					auto& Children = Storage[At].VisualChildren;
					Children.reserve(Order.Children.size());
					for (const auto& Id : Order.Children)
						Children.push_back(Id);
					Nodes[At].VisualChildren = Children;
				}
				TComponentGraphView View{ Forest ? std::nullopt : std::optional<std::string_view>(Data.Root), Nodes, Index };
				if (Policy == TFormDocumentPolicy::DesignerPreserveUnknown)
				{
					View.UnresolvedReceiver = &RecordUnresolved;
					View.Unresolved = +[](void* Receiver, std::string_view Id, std::string_view Class, std::string_view Rule)
					{
						(*static_cast<const decltype(RecordUnresolved)*>(Receiver))(Id, Class, Rule);
					};
				}
				for (const auto& Location : Locations)
				{
					const auto* Type = Types[Location.Index];
					if (!Type || !Type->HasCompositionValidator())
						continue;
					Consumer = Data.Nodes[Location.Index].Id;
					const auto& Node = Data.Nodes[Location.Index];
					std::vector<TOwnedComponentValues> Children(0);
					Children.reserve(Node.Components.size());
					for (const auto& Id : Node.Components)
					{
						const auto I = Lookup(Id, Location.Path);
						const auto& Child = Data.Nodes[I];
						Children.emplace_back(Child.Id, Child.Class, Types[I], Storage[I].Values);
					}
					try
					{
						Type->ValidateComposition(Children, View);
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (...)
					{
						Fail(E::InvalidOwnership, PathKey(Location.Path, "components"), "Valid owned component composition", Node.Class, Node.Id,
							std::current_exception());
					}
				}
				for (const auto& Location : Locations)
					try
					{
						Consumer = Data.Nodes[Location.Index].Id;
						if (Types[Location.Index])
							Types[Location.Index]->ValidateGraph(Nodes[Location.Index], View);
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (const TComponentGraphError& Error)
					{
						const auto ErrorIndex = Lookup(Error.GetId(), Location.Path);
						const auto& ErrorNode = Data.Nodes[ErrorIndex];
						const auto At = std::find_if(Locations.begin(), Locations.end(),
							[&](const auto& L)
							{
								return L.Index == ErrorIndex;
							});
						const bool Ownership = Error.GetKind() == TComponentGraphErrorKind::Ownership,
								   Event = Error.GetKind() == TComponentGraphErrorKind::Event;
						const auto Path = Ownership ? PathKey(At->Path, "components")
													: PathKey(PathKey(At->Path, Event ? "events" : "properties"), Error.GetField());
						const auto Code = Ownership                                  ? E::InvalidOwnership
							: Event                                                  ? E::InvalidEvent
							: Error.GetKind() == TComponentGraphErrorKind::Reference ? E::InvalidReference
																					 : E::InvalidValue;
						Fail(Code, Path, Error.what(), {}, ErrorNode.Id, std::current_exception());
					}
					catch (...)
					{
						Fail(E::InvalidValue, Location.Path, "Valid component graph constraints", {}, Data.Nodes[Location.Index].Id,
							std::current_exception());
					}
			}
			std::sort(Data.Unresolved.begin(), Data.Unresolved.end(),
				[](const auto& A, const auto& B)
				{
					return std::tie(A.Id, A.Class, A.Rule) < std::tie(B.Id, B.Class, B.Rule);
				});
			Data.Unresolved.erase(std::unique(Data.Unresolved.begin(), Data.Unresolved.end()), Data.Unresolved.end());
			// Rebuild with copies in final capacity: leaf string moves are unsafe under
			// allocating noexcept constructors in the MSVC Debug STL.
			std::vector<TFormNode> Ordered(0);
			Ordered.reserve(Data.Nodes.size());
			for (const auto& Location : Locations)
			{
				const auto& Source = Data.Nodes[Location.Index];
				auto& Node = Ordered.emplace_back(Source);
				std::vector<const TFormEvent*> Events(Node.Events.size());
				for (std::size_t Index = 0; Index < Events.size(); ++Index)
				{
					Events[Index] = &Node.Events[Index];
				}
				std::sort(Events.begin(), Events.end(),
					[](const auto* A, const auto* B)
					{
						return A->Name < B->Name;
					});
				std::vector<TFormEvent> Sorted(0);
				Sorted.reserve(Events.size());
				for (const auto* Event : Events)
				{
					Sorted.emplace_back(*Event);
				}
				Node.Events.swap(Sorted);
			}
			Data.Nodes.swap(Ordered);
			Detail::ResolveTabOrders(Data, Catalog);
			if (!Forest)
				ValidateFrameStructure(Data);
			std::vector<const TFormZOrder*> Order(Data.ZOrder.size());
			for (std::size_t Index = 0; Index < Order.size(); ++Index)
			{
				Order[Index] = &Data.ZOrder[Index];
			}
			std::sort(Order.begin(), Order.end(),
				[](const auto* A, const auto* B)
				{
					return A->Container < B->Container;
				});
			std::vector<TFormZOrder> Sorted(0);
			Sorted.reserve(Order.size());
			for (const auto* Entry : Order)
			{
				Sorted.emplace_back(*Entry);
			}
			Data.ZOrder.swap(Sorted);
			return Result;
		}

		TFormDocument NormalizeWithContext(const TFormDocument& Input, const TFormClassCatalog& Catalog, const TFormLimits& Limits,
			const std::vector<std::string>* Forest = nullptr, TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict,
			std::vector<Detail::TFormValidationDependency>* Dependencies = nullptr)
		{
			try
			{
				return Normalize(Input, Catalog, Limits, Forest, Policy, Dependencies);
			}
			catch (const TFormError& Error)
			{
				if (!Error.GetDiagnostic().ComponentClass.empty())
					throw;
				const auto& Id = Error.GetDiagnostic().ComponentId;
				for (const auto& Node : Input.GetData().Nodes)
					if (Node.Id == Id)
						WithClass(Error, Node.Id, Node.Class);
				throw;
			}
		}

#include "frame_projection.inc"
#include "canonical_writer.inc"

		std::unique_ptr<TRaw> ParseJson(
			std::string_view Utf8, const TFormLimits& Limits, bool Fragment = false, TRaw::TSchema RootSchema = TRaw::TSchema::Top)
		{
			CheckLimits(Limits);
			Bound(Utf8.size(), Limits.InputBytes, "");
			if (Utf8.starts_with("\xEF\xBB\xBF"))
			{
				Fail(E::Syntax, "", "UTF-8 without BOM");
			}
			TSax Handler(Utf8, Limits, Fragment, RootSchema);
			if (!nlohmann::json::sax_parse(Utf8.begin(), Utf8.end(), &Handler, nlohmann::json::input_format_t::json, true, false))
			{
				Fail(E::Syntax, "", "Complete JSON text");
			}
			if (!Handler.Root)
			{
				Fail(E::Syntax, "", "One document object");
			}
			return std::move(Handler.Root);
		}

		void TJsonFormStorage::Materialize(TFormNode& Target, const TClassDescriptor& Type, const TFormLimits& Limits) const
		{
			if (Target.Class != OriginalClass)
				Fail(E::InvalidType, "/class", "Preserved original class", Target.Class, Target.Id);
			std::string Fields = "{\"properties\":";
			auto Cursor = PropertiesObject.Begin;
			for (const auto& Token : ReferenceTokens)
			{
				Fields.append(Bytes({ Cursor, Token.Span.Begin }));
				Fields += '"' + std::string(References[Token.Reference].GetId()) + '"';
				Cursor = Token.Span.End;
			}
			Fields.append(PropertiesObject.End ? Bytes({ Cursor, PropertiesObject.End }) : "{}");
			Fields.append(",\"events\":");
			Fields.append(EventsObject.End ? Bytes(EventsObject) : "{}");
			Fields.append("}");
			const auto Raw = ParseJson(Fields, Limits, false, TRaw::TSchema::Node);
			std::vector<TFormProperty> DecodedProperties(0);
			std::vector<TFormEvent> DecodedEvents(0);
			const auto& RawProperties = Required(*Raw, "properties");
			DecodedProperties.reserve(RawProperties.Children.size());
			for (const auto& P : RawProperties.Children)
				DecodedProperties.emplace_back(P->Key, RawProperty(*P, Type.FindProperty(P->Key), Type.FindDefault(P->Key), Limits));
			const auto& RawEvents = Required(*Raw, "events");
			DecodedEvents.reserve(RawEvents.Children.size());
			for (const auto& Event : RawEvents.Children)
			{
				Kind(*Event, RKind::String);
				DecodedEvents.emplace_back(Event->Key, Event->String);
			}
			Target.Properties.swap(DecodedProperties);
			Target.Events.swap(DecodedEvents);
		}
	} // namespace

	TGestureDefinitions Detail::ReadGestureLibrary(std::string_view Utf8)
	{
		const TFormLimits Limits;
		const auto Root = ParseJson(Utf8, Limits, false, TRaw::TSchema::GenericObject);
		Fields(*Root, { "format", "version", "gestures" });
		const auto& Format = Required(*Root, "format");
		Kind(Format, RKind::String);
		if (Format.String != "DCL.Gestures")
			Fail(E::InvalidValue, Format.Path, "DCL.Gestures", Format.String);
		const auto& Version = Required(*Root, "version");
		Kind(Version, RKind::Integer);
		if (Version.Integer != 1)
			Fail(E::UnsupportedVersion, Version.Path, "Version 1", std::to_string(Version.Integer));
		auto Definitions = ReadGestureDefinitions(Required(*Root, "gestures"), Limits);
		ValidateGestureDefinitions(Definitions);
		return Definitions;
	}

	std::string Detail::WriteGestureLibrary(const TGestureDefinitions& Definitions)
	{
		const TFormLimits Limits;
		ValidateGestureLimits(Definitions, "/gestures", Limits);
		TJsonWriter W(Limits);
		auto Root = W.Object();
		W.Key(Root, "format");
		W.String("DCL.Gestures");
		W.Key(Root, "version");
		W.Integer(1);
		W.Key(Root, "gestures");
		WriteTyped(W, Definitions);
		W.End(Root);
		return W.Finish();
	}

	Detail::TFormValidationResult Detail::NormalizePreservedWithDependencies(
		const TFormDocument& Input, const TFormClassCatalog& Catalog, const TFormLimits& Limits)
	{
		std::vector<TFormValidationDependency> Dependencies(0);
		auto Document = NormalizeWithContext(Input, Catalog, Limits, nullptr, TFormDocumentPolicy::DesignerPreserveUnknown, &Dependencies);
		std::sort(Dependencies.begin(), Dependencies.end(),
			[](const auto& A, const auto& B)
			{
				return std::tie(A.Consumer, A.Dependency, A.Rule) < std::tie(B.Consumer, B.Dependency, B.Rule);
			});
		return { std::move(Document), Dependencies };
	}

	void Detail::TOpaqueFormAccess::RemapReferences(TFormNode& Node, std::span<const std::pair<std::string, std::string>> Map, const TFormLimits&)
	{
		const auto& Stored = Get(*Node.Opaque);
		std::map<std::string_view, std::string_view> Ids;
		for (const auto& Entry : Map)
		{
			Id(Entry.first, "/mapping/source");
			Id(Entry.second, "/mapping/target");
			if (!Ids.emplace(Entry.first, Entry.second).second)
				Fail(E::DuplicateId, "/mapping/source", "Unique source identity", Entry.first, Node.Id);
		}
		auto Updated = Stored.Clone();
		for (auto& Ref : Updated->References)
		{
			if (const auto It = Ids.find(Ref.GetId()); It != Ids.end())
				Ref = Reference(Ref.GetPath(), It->second);
		}
		Node.Opaque = Make(std::move(Updated));
	}

	TPropertyValue Detail::ConvertFormValue(const TFormValue& Value, const TPropertyDescriptor& Property)
	{
		return MetadataValue(Value, Property, "");
	}

	TFormValue Detail::ConvertPropertyValue(const TPropertyValue& Value)
	{
		return DocumentValue(Value, "");
	}

	void Detail::ValidateFormLimits(const TFormLimits& Limits)
	{
		CheckLimits(Limits);
	}

	TFormDocument NormalizeForm(
		const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		return NormalizeWithContext(Document, Catalog, Limits, nullptr, Policy);
	}

	TFormDocument ReadForm(std::string_view Utf8, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		return ReadFormSources(Utf8, {}, {}, Catalog, Limits, Policy);
	}

#include "frame_sources.inc"

	std::string WriteForm(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		const auto Normalized = NormalizeWithContext(Document, Catalog, Limits, nullptr, Policy);
		const auto& Data = Normalized.GetData();
		TCanonicalWriter W(Limits, Catalog, Data);
		auto Object = W.Object();
		W.Key(Object, "version");
		W.Integer(Data.Version);
		if (!Data.Modules.empty())
		{
			W.Key(Object, "modules");
			auto Uses = W.Object();
			for (const auto& [Name, File] : Data.Modules)
			{
				W.Key(Uses, Name);
				W.String(File);
			}
			W.End(Uses);
		}
		W.Key(Object, "root");
		WriteNode(W, Data, FindNode(Data, Data.Root, ""));
		WriteHostOrder(W, Data, Object);
		W.End(Object);
		return W.Finish();
	}

	TFormFragment NormalizeFragment(
		const TFormFragment& Input, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		if (Input.Format != "DCL.ComponentFragment")
			Fail(E::InvalidFormat, "/format", "DCL.ComponentFragment", Input.Format);
		TFormDocument Graph;
		auto& Data = Graph.GetData();
		Data.Version = Input.Version;
		Data.Nodes = Input.Nodes;
		Data.ZOrder = Input.ZOrder;
		const auto Valid = NormalizeWithContext(Graph, Catalog, Limits, &Input.OwnershipRoots, Policy);
		TFormFragment Result(Input);
		Result.Nodes = Valid.GetData().Nodes;
		Result.ZOrder = Valid.GetData().ZOrder;
		Result.Unresolved = Valid.GetData().Unresolved;
		const auto& Nodes = Result.Nodes;
		const auto Find = [&](std::string_view Id) -> const TFormNode&
		{
			for (const auto& N : Nodes)
				if (N.Id == Id)
					return N;
			Fail(E::UnresolvedReference, "", "Fragment ID", Id);
		};
		const auto List = [&](const auto& Ids, std::string_view Path)
		{
			Bound(Ids.size(), Limits.Components, Path);
			for (std::size_t I = 0; I < Ids.size(); ++I)
			{
				Id(Ids[I], Path);
				Find(Ids[I]);
				if (std::find(Ids.begin(), Ids.begin() + I, Ids[I]) != Ids.begin() + I)
					Fail(E::DuplicateId, Path, "Unique fragment root", Ids[I]);
			}
		};
		List(Result.SelectionRoots, "/selectionRoots");
		List(Result.VisualRoots, "/visualRoots");
		if (Result.SelectionRoots.empty())
			Fail(E::InvalidOwnership, "/selectionRoots", "Nonempty selection roots");
		for (const auto& N : Nodes)
		{
			const auto Boundary = N.HasParent && !N.Parent.Id;
			const auto Listed = std::find(Result.VisualRoots.begin(), Result.VisualRoots.end(), N.Id) != Result.VisualRoots.end();
			if (Boundary != Listed)
				Fail(E::InvalidParent, "/visualRoots", "Exact boundary visual roots", N.Id);
		}
		for (const auto& Selected : Result.SelectionRoots)
		{
			auto Current = Selected;
			for (;;)
			{
				const TFormNode* Owner = nullptr;
				for (const auto& N : Nodes)
					if (std::find(N.Components.begin(), N.Components.end(), Current) != N.Components.end())
					{
						Owner = &N;
						break;
					}
				if (!Owner)
					break;
				if (std::find(Result.SelectionRoots.begin(), Result.SelectionRoots.end(), Owner->Id) != Result.SelectionRoots.end())
					Fail(E::InvalidOwnership, "/selectionRoots", "Ownership-normalized selection roots", Selected);
				Current = Owner->Id;
			}
			auto Parent = Detail::LogicalParent(Find(Selected), Catalog);
			while (Parent)
			{
				if (std::find(Result.SelectionRoots.begin(), Result.SelectionRoots.end(), *Parent) != Result.SelectionRoots.end())
					Fail(E::InvalidOwnership, "/selectionRoots", "Logical-hierarchy-normalized selection roots", Selected);
				Parent = Detail::LogicalParent(Find(*Parent), Catalog);
			}
		}
		const std::vector<std::string_view> Roots(Result.SelectionRoots.begin(), Result.SelectionRoots.end());
		const auto Closure = Detail::ComponentClosure(
			Valid, Catalog, Roots, Detail::TClosureRelations::Visual | Detail::TClosureRelations::Logical | Detail::TClosureRelations::Linked);
		if (Closure.size() != Nodes.size())
			Fail(E::InvalidOwnership, "/components", "Complete selection ownership/visual/logical/linked closure");
		// An empty path names the root; otherwise every dotted segment is a name.
		const auto PathText = [&](std::string_view Path, std::string_view At)
		{
			Text(Path, At, Limits);
			if (Path.starts_with('.') || Path.ends_with('.') || Path.find("..") != std::string_view::npos)
				Fail(E::InvalidReference, At, "Owner-qualified component path", Path);
		};
		Bound(Result.ExternalReferences.size(), Limits.Components, "/externalReferences");
		for (std::size_t I = 0; I < Result.ExternalReferences.size(); ++I)
		{
			const auto& External = Result.ExternalReferences[I];
			const auto At = "/externalReferences/" + std::to_string(I);
			const auto& N = Find(External.Component);
			const auto* Property = Catalog.Find(N.Class) ? Catalog.Find(N.Class)->FindProperty(External.Property) : nullptr;
			if (!Property || Property->GetKind() != TValueKind::ComponentReference)
				Fail(E::UnknownProperty, At + "/property", "Component reference property", External.Property, N.Id);
			for (const auto& P : N.Properties)
				if (P.Name == External.Property && std::get<TDocumentReference>(P.Value).Id)
					Fail(E::InvalidReference, At + "/property", "Empty copied value of an external reference", External.Property, N.Id);
			PathText(External.Path, At + "/path");
			for (std::size_t K = 0; K < I; ++K)
			{
				const auto& Earlier = Result.ExternalReferences[K];
				if (Earlier.Component == External.Component && Earlier.Property == External.Property)
					Fail(E::DuplicateKey, At, "Unique external reference", External.Property, N.Id);
			}
		}
		Bound(Result.LinkedOwners.size(), Limits.Components, "/linkedOwners");
		for (std::size_t I = 0; I < Result.LinkedOwners.size(); ++I)
		{
			const auto& Linked = Result.LinkedOwners[I];
			const auto At = "/linkedOwners/" + std::to_string(I);
			const auto Root = std::find(Result.OwnershipRoots.begin(), Result.OwnershipRoots.end(), Linked.Component);
			if (Root == Result.OwnershipRoots.end())
				Fail(E::InvalidOwnership, At + "/component", "Linked ownership root", Linked.Component);
			if (Linked.Owner.empty())
				Fail(E::InvalidOwnership, At + "/owner", "Owner-qualified owner path", Linked.Owner, Linked.Component);
			PathText(Linked.Owner, At + "/owner");
			for (std::size_t K = 0; K < I; ++K)
				if (Result.LinkedOwners[K].Component == Linked.Component)
					Fail(E::DuplicateId, At + "/component", "Unique linked owner", Linked.Component);
		}
		return TFormFragment(Result);
	}

	TFormFragment ReadFragment(std::string_view Utf8, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		auto Raw = ParseJson(Utf8, Limits, true);
		Fields(*Raw, { "format", "version", "selectionRoots", "components", "visualRoots", "zOrder", "externalReferences", "linkedOwners" });
		TFormFragment Fragment;
		const auto& Format = Required(*Raw, "format");
		Kind(Format, RKind::String);
		Fragment.Format = Format.String;
		const auto& Version = Required(*Raw, "version");
		Kind(Version, RKind::Integer);
		Fragment.Version = Version.Integer;
		if (Fragment.Version != TFormFragment::CurrentVersion)
			Fail(E::UnsupportedVersion, Version.Path, "Version 10", std::to_string(Fragment.Version));
		const auto Roots = [&](const char* Key, auto& Out)
		{
			const auto& List = Required(*Raw, Key);
			Kind(List, RKind::Array);
			for (const auto& Child : List.Children)
			{
				Kind(*Child, RKind::String);
				Out.push_back(Child->String);
			}
		};
		Roots("selectionRoots", Fragment.SelectionRoots);
		if (Find(*Raw, "visualRoots"))
			Roots("visualRoots", Fragment.VisualRoots);
		const auto Field = [&](const TRaw& Entry, const char* Key) -> const std::string&
		{
			const auto& Value = Required(Entry, Key);
			Kind(Value, RKind::String);
			return Value.String;
		};
		if (const auto* List = Find(*Raw, "externalReferences"))
			for (const auto& Entry : List->Children)
			{
				Fields(*Entry, { "component", "property", "path" });
				Fragment.ExternalReferences.push_back({ Field(*Entry, "component"), Field(*Entry, "property"), Field(*Entry, "path") });
			}
		if (const auto* List = Find(*Raw, "linkedOwners"))
			for (const auto& Entry : List->Children)
			{
				Fields(*Entry, { "component", "owner" });
				Fragment.LinkedOwners.push_back({ Field(*Entry, "component"), Field(*Entry, "owner") });
			}
		const auto& Forest = Required(*Raw, "components");
		Kind(Forest, RKind::Array);
		std::vector<const TRaw*> Queue;
		for (const auto& Child : Forest.Children)
		{
			Kind(*Child, RKind::Object);
			const auto& Ident = Required(*Child, "id");
			Kind(Ident, RKind::String);
			Fragment.OwnershipRoots.push_back(Ident.String);
			Queue.push_back(Child.get());
		}
		TFormDocument Graph;
		ModelNodes(Queue, Graph.GetData(), Catalog, Limits, Policy, Utf8);
		ModelOrder(*Raw, Graph.GetData());
		const TFrameSourceReader Sources = [&](const auto& File)
		{
			return Detail::ReadFileBytes(File, Limits.InputBytes);
		};
		TFrameSourceLoader Loader{ Sources, Catalog, Limits, Policy, {}, {} };
		Loader.ExpandNodes(Queue, Graph.GetData(), {}, true);
		RestoreImplicitOrder(Graph.GetData(), Fragment.OwnershipRoots, Catalog);
		Fragment.Nodes = Graph.GetData().Nodes;
		Fragment.ZOrder = Graph.GetData().ZOrder;
		return NormalizeFragment(Fragment, Catalog, Limits, Policy);
	}

	std::string WriteFragment(const TFormFragment& Input, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
	{
		const auto Valid = NormalizeFragment(Input, Catalog, Limits, Policy);
		TFormDocument Graph;
		Graph.GetData().Nodes = Valid.Nodes;
		Graph.GetData().ZOrder = Valid.ZOrder;
		for (auto& N : Graph.GetData().Nodes)
		{
			if (!N.Frame || !N.InheritedFrom.empty())
				continue;
			if (!N.Frame->SourcePath.is_absolute())
				throw std::invalid_argument("Clipboard frame requires its source file.");
			N.Frame->File = FramePathText(N.Frame->SourcePath);
		}
		TCanonicalWriter W(Limits, Catalog, Graph.GetData(), true);
		auto Object = W.Object();
		W.Key(Object, "format");
		W.String(Valid.Format);
		W.Key(Object, "version");
		W.Integer(Valid.Version);
		W.Key(Object, "selectionRoots");
		WriteStrings(W, Valid.SelectionRoots);
		W.Key(Object, "components");
		WriteArray(W, Valid.OwnershipRoots,
			[&](const auto& Root)
			{
				WriteNode(W, Graph.GetData(), FindNode(Graph.GetData(), Root, "/components"));
			});
		if (!Valid.VisualRoots.empty())
		{
			W.Key(Object, "visualRoots");
			WriteStrings(W, Valid.VisualRoots);
		}
		WriteHostOrder(W, Graph.GetData(), Object);
		if (!Valid.ExternalReferences.empty())
		{
			W.Key(Object, "externalReferences");
			WriteArray(W, Valid.ExternalReferences,
				[&](const auto& External)
				{
					auto Entry = W.Object();
					W.Key(Entry, "component");
					W.String(External.Component);
					W.Key(Entry, "property");
					W.String(External.Property);
					W.Key(Entry, "path");
					W.String(External.Path);
					W.End(Entry);
				});
		}
		if (!Valid.LinkedOwners.empty())
		{
			W.Key(Object, "linkedOwners");
			WriteArray(W, Valid.LinkedOwners,
				[&](const auto& Linked)
				{
					auto Entry = W.Object();
					W.Key(Entry, "component");
					W.String(Linked.Component);
					W.Key(Entry, "owner");
					W.String(Linked.Owner);
					W.End(Entry);
				});
		}
		W.End(Object);
		return W.Finish();
	}
} // namespace Dcl
