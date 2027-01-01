#include "native_range_document.hpp"
#include "paint_value_document.hpp"
#include <dcl/windows_bars.hpp>
#include "toolbar_document.hpp"
#include "popup_document.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_actions.hpp>
#include "main_menu_document.hpp"
#include "text_edit_document.hpp"
#include "combo_box_document.hpp"
#include "list_box_document.hpp"
#include "action_list_document.hpp"
#include "image_list_document.hpp"
#include "test_support.hpp"
#include "png_compressed_fixtures.hpp"
#include <dcl/persistence.hpp>
#include <dcl/forms.hpp>
#include <dcl/form_fragments.hpp>
#include <dcl/windows.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include "presentation_value_document.hpp"
#include "accessibility_value_document.hpp"
#include "../src/persistence/opaque_form_access.hpp"
#include <array>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <algorithm>

#include "typed_event_document.hpp"

namespace DclTests::Writer
{
	int Functional();
}

namespace DclTests::Codec
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		using E = TFormErrorCode;
		unsigned Factories = 0;

		std::string Fixture(const char* Name)
		{
			std::ifstream File(std::string(DCL_FIXTURES) + "/" + Name, std::ios::binary);
			if (!File)
			{
				throw std::runtime_error("fixture unavailable");
			}
			std::ostringstream Text;
			Text << File.rdbuf();
			return Text.str();
		}

		std::string Replace(std::string Text, std::string_view Before, std::string_view After)
		{
			const auto Position = Text.find(Before);
			if (Position == std::string::npos)
			{
				throw std::runtime_error("test replacement not found: " + std::string(Before));
			}
			Text.replace(Position, Before.size(), After);
			return Text;
		}

		TFormClassCatalog Builtins()
		{
			const std::array<const TClassDescriptor*, 16> Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(),
				&TButton::StaticClass(), &TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(),
				&TActionList::StaticClass(), &TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(),
				&TMenuItem::StaticClass(), &TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			return TFormClassCatalog(Types);
		}

		std::string Ident(unsigned Value)
		{
			char Buffer[33]{};
			std::snprintf(Buffer, sizeof Buffer, "%032x", Value);
			return std::string(Buffer);
		}

		TFormNode& Node(TFormDocument& Document, std::string_view Id)
		{
			for (auto& Value : Document.GetData().Nodes)
			{
				if (Value.Id == Id)
				{
					return Value;
				}
			}
			throw std::runtime_error("test node missing");
		}

		TFormProperty& Property(TFormNode& Node, std::string_view Name)
		{
			for (auto& Value : Node.Properties)
			{
				if (Value.Name == Name)
				{
					return Value;
				}
			}
			throw std::runtime_error("test property missing");
		}

		template<class F>
		void Error(F&& Operation, E Expected, std::string_view Path = {}, bool CheckPath = true)
		{
			try
			{
				Operation();
				CHECK(false);
			}
			catch (const TFormError& Failure)
			{
				if (Failure.GetDiagnostic().Code != Expected || (CheckPath && Failure.GetDiagnostic().Path != Path))
					std::fprintf(stderr, "Expected %u at %.*s, got %u at %s (%s)\n", unsigned(Expected), int(Path.size()), Path.data(),
						unsigned(Failure.GetDiagnostic().Code), Failure.GetDiagnostic().Path.c_str(), Failure.what());
				CHECK(Failure.GetDiagnostic().Code == Expected);
				if (CheckPath)
				{
					CHECK(Failure.GetDiagnostic().Path == Path);
				}
				CHECK(!Failure.GetDiagnostic().Expected.empty());
				if (Expected != E::Syntax)
				{
					CHECK(!Failure.GetDiagnostic().Byte);
				}
			}
		}

		class TTarget : public TComponent
		{
		public:
			explicit TTarget(TConstructionKey Key)
				: TComponent(Key)
			{
				++Factories;
			}

			TComponentRef<TComponent> GetLink() const
			{
				return {};
			}

			void SetLink(TComponentRef<TComponent>)
			{
			}

			static Dcl::TComponentPtr<Dcl::TComponent> CreateRegistered(const Dcl::TConstructionContext& Context)
			{
				++Factories;
				return MakeComponent<TTarget>(Context);
			}

			using TIdentityClass = TTarget;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TTarget", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					const std::array Props{ MakeProperty<TTarget, TComponentRef<TComponent>, &TTarget::GetLink, &TTarget::SetLink>(
						"Link", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue) };
					const std::array<TPropertyAssignment, 1> Defaults{ { { "Link", TComponentRef<TComponent>{} } } };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Props.begin(), Props.end()), {},
						Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
				}();
				return Type;
			}
		};

		class TNumbers : public TComponent
		{
		public:
			explicit TNumbers(TConstructionKey Key)
				: TComponent(Key)
			{
				++Factories;
			}

			std::int64_t GetValue() const
			{
				return 0;
			}

			void SetValue(std::int64_t)
			{
			}

			bool GetFlag() const
			{
				return false;
			}

			void SetFlag(bool)
			{
			}

			std::string GetText() const
			{
				return "";
			}

			void SetText(std::string_view)
			{
			}

			TComponentRef<TComponent> GetTarget() const
			{
				return {};
			}

			void SetTarget(TComponentRef<TComponent>)
			{
			}

			static Dcl::TComponentPtr<Dcl::TComponent> CreateRegistered(const Dcl::TConstructionContext& Context)
			{
				++Factories;
				return MakeComponent<TNumbers>(Context);
			}

			using TIdentityClass = TNumbers;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TNumbers", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					constexpr auto P = TPropertyRole::PersistentValue;
					const std::array Props{ MakeProperty<TNumbers, std::int64_t, &TNumbers::GetValue, &TNumbers::SetValue>("Value", nullptr, P),
						MakeProperty<TNumbers, std::int64_t, &TNumbers::GetValue, &TNumbers::SetValue>("A/B~C", nullptr, P),
						MakeProperty<TNumbers, bool, &TNumbers::GetFlag, &TNumbers::SetFlag>("Flag", nullptr, P),
						MakeProperty<TNumbers, std::string, &TNumbers::GetText, &TNumbers::SetText>("Text", nullptr, P),
						MakeProperty<TNumbers, TComponentRef<TComponent>, &TNumbers::GetTarget, &TNumbers::SetTarget>(
							"Target", &TTarget::StaticIdentity(), P) };
					const std::array<TPropertyAssignment, 5> Defaults{ { { "Value", std::int64_t{ 0 } }, { "A/B~C", std::int64_t{ 0 } },
						{ "Flag", false }, { "Text", std::string("") }, { "Target", TComponentRef<TComponent>{} } } };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Props.begin(), Props.end()), {},
						Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
				}();
				return Type;
			}
		};

		TFormClassCatalog Synthetic()
		{
			const std::array<const TClassDescriptor*, 3> Types{ &TForm::StaticClass(), &TTarget::StaticClass(), &TNumbers::StaticClass() };
			return TFormClassCatalog(Types);
		}

		void Roundtrip()
		{
			const auto Catalog = Builtins();
			auto Document = ReadForm(Fixture("ownership-parent.dclForm"), Catalog);
			CHECK(Document.GetData().Nodes.size() == 4);
			CHECK(Document.GetData().Nodes[2].Class == "TButton");
			CHECK(Document.GetData().Nodes[1].Components[0] == Document.GetData().Nodes[2].Id);
			CHECK(Document.GetData().Nodes[2].Parent.Id == Document.GetData().Root);
			CHECK(Document.GetData().Nodes[2].Events[0].Symbol == "OnApply");
			CHECK(std::get<std::string>(Property(Document.GetData().Nodes[2], "Caption").Value) == "Apply ✓ 😀");
			const auto FormProperties = TForm::StaticClass().PreparePersistentValues().GetValues().size();
			CHECK(Document.GetData().Nodes[0].Properties.size() == FormProperties);
			const auto Bytes = WriteForm(Document, Catalog);
			CHECK(Bytes.ends_with('\n') && Bytes.find('\r') == std::string::npos && !Bytes.starts_with("\xEF\xBB\xBF"));
			CHECK(Bytes.find("Apply ✓ 😀") != std::string::npos);
			const auto Again = ReadForm(Bytes, Catalog);
			CHECK(Again == Document && WriteForm(Again, Catalog) == Bytes);
			auto Positioned =
				ReadForm(R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{"Geometry":{"x":-1600,"y":45}}}})", Catalog);
			const auto& Geometry =
				std::get<TFormGeometry>(std::get<TControlGeometry>(Property(Positioned.GetData().Nodes.front(), "Geometry").Value));
			CHECK(Geometry.DesktopPosition.X == -1600 && Geometry.DesktopPosition.Y == 45);
			const auto PositionedBytes = WriteForm(Positioned, Catalog);
			CHECK(PositionedBytes.find(R"("x": -1600)") != std::string::npos && PositionedBytes.find(R"("y": 45)") != std::string::npos);
			CHECK(ReadForm(PositionedBytes, Catalog) == Positioned);
			const auto Copy = Document;
			Document.GetData().Nodes[0].Properties.clear();
			const auto Normalized = NormalizeForm(Document, Catalog);
			CHECK(Document.GetData().Nodes[0].Properties.empty());
			CHECK(Normalized.GetData().Nodes[0].Properties.size() == FormProperties && Copy.GetData().Nodes[0].Properties.size() == FormProperties);
			auto Moved = std::move(Document);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Document.GetData();
				}));
			Document = Moved;
			CHECK(Document == Moved);
			const auto Minimal = ReadForm(Fixture("minimal.dclForm"), Catalog);
			CHECK(Minimal.GetData().Nodes[0].Properties.size() == FormProperties);
			CHECK(WriteForm(ReadForm(WriteForm(Minimal, Catalog), Catalog), Catalog) == WriteForm(Minimal, Catalog));
		}

		void StrictParsing()
		{
			const auto Catalog = Builtins();
			const std::string Base =
				R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{},"events":{},"components":[]},"zOrder":{"Main":[]}})";
			for (const std::string Key : { "desktopXPx", "desktopYPx" })
			{
				const auto Input = Replace(Base, R"("properties":{})", R"("properties":{"Geometry":{")" + Key + R"(":1}})");
				Error(
					[&]
					{
						ReadForm(Input, Catalog);
					},
					E::UnknownField, "/root/properties/Geometry/" + Key);
			}
			Error(
				[&]
				{
					ReadForm(Fixture("duplicate-key.dclForm"), Catalog);
				},
				E::DuplicateKey, "/root/properties/Geometry/clientWidth");
			Error(
				[&]
				{
					ReadForm(Fixture("invalid-bounds.dclForm"), Catalog);
				},
				E::InvalidValue, "/root/properties/Geometry");
			Error(
				[&]
				{
					ReadForm(Fixture("unresolved-parent.dclForm"), Catalog);
				},
				E::InvalidParent, "/root/components/0/parent");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"version\":10", "\"version\":10,\"\\u0076ersion\":1"), Catalog);
				},
				E::DuplicateKey, "/version");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"name\":\"Main\"", "\"name\":\"Main\",\"na\\u006de\":\"Other\""), Catalog);
				},
				E::DuplicateKey, "/root/name");
			for (const auto Token : { "1.0", "1e0", "\"1\"", "true" })
			{
				Error(
					[&]
					{
						ReadForm(Replace(Base, "\"version\":10", std::string("\"version\":") + Token), Catalog);
					},
					E::InvalidType, "/version");
			}
			for (const auto Token : { "9223372036854775808", "-9223372036854775809", "18446744073709551616" })
			{
				Error(
					[&]
					{
						ReadForm(Replace(Base, "\"version\":10", std::string("\"version\":") + Token), Catalog);
					},
					E::IntegerRange, "/version");
			}
			for (const auto Text : { Base + "true", std::string("/*comment*/") + Base, Replace(Base, "\"properties\":{}", "\"properties\":{,}"),
					 std::string("\xEF\xBB\xBF") + Base, Base.substr(0, Base.size() - 3) })
			{
				Error(
					[&]
					{
						ReadForm(Text, Catalog);
					},
					E::Syntax, {}, false);
			}
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"version\":10", "\"version\":2"), Catalog);
				},
				E::UnsupportedVersion, "/version");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"version\":10", "\"version\":4"), Catalog);
				},
				E::UnsupportedVersion, "/version");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"version\":10", "\"version\":8"), Catalog);
				},
				E::UnsupportedVersion, "/version");
			Error(
				[&]
				{
					ReadForm(Replace(Base, R"("version":10)", R"("version":10,"format":"Other.Form")"), Catalog);
				},
				E::UnknownField, "/format");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"name\":\"Main\"", "\"other\":0,\"name\":\"Main\""), Catalog);
				},
				E::UnknownField, "/root/other");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"name\":\"Main\",", ""), Catalog);
				},
				E::MissingField, "/root/name");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "TForm", "TControl"), Catalog);
				},
				E::UnknownClass, "/root/class");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"properties\":{}", "\"properties\":{\"Wrong\":1}"), Catalog);
				},
				E::UnknownProperty, "/root/properties/Wrong");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"properties\":{}", "\"properties\":{\"Name\":\"Main\"}"), Catalog);
				},
				E::ForbiddenProperty, "/root/properties/Name");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"events\":{}", "\"events\":{\"NotPublished\":\"Click\"}"), Catalog);
				},
				E::UnknownEvent, "/root/events/NotPublished");
			for (const auto Token : { "1", "\"true\"", "null" })
			{
				Error(
					[&]
					{
						ReadForm(Replace(Base, "\"properties\":{}", std::string("\"properties\":{\"Visible\":") + Token + "}"), Catalog);
					},
					E::InvalidType, "/root/properties/Visible");
			}
			for (const auto Text : { "\\ud800", "\\udc00", "bad\\u0000text" })
			{
				const auto Invalid = Replace(Base, "\"properties\":{}", std::string("\"properties\":{\"Caption\":\"") + Text + "\"}");
				if (std::string_view(Text).starts_with("bad"))
				{
					Error(
						[&]
						{
							ReadForm(Invalid, Catalog);
						},
						E::InvalidValue, "/root/properties/Caption");
				}
				else
				{
					Error(
						[&]
						{
							ReadForm(Invalid, Catalog);
						},
						E::Syntax, {}, false);
				}
			}
			const auto BadUtf = Replace(Base, "Main", std::string("\xC0\xAF", 2));
			Error(
				[&]
				{
					ReadForm(BadUtf, Catalog);
				},
				E::Syntax, {}, false);
			const auto EmptyHandler = Replace(Fixture("ownership-parent.dclForm"), "OnApply", "");
			Error(
				[&]
				{
					ReadForm(EmptyHandler, Catalog);
				},
				E::InvalidEvent, "/root/components/0/components/0/events/OnClick");
		}

		void ProgrammaticValidation()
		{
			const auto Catalog = Builtins();
			const auto Base = ReadForm(Fixture("ownership-parent.dclForm"), Catalog);
			const auto Bad = [&](auto Edit, E Code, std::string_view Path = {})
			{
				auto Changed = Base;
				Edit(Changed);
				const auto Copy = Changed;
				Error(
					[&]
					{
						WriteForm(Changed, Catalog);
					},
					Code, Path, !Path.empty());
				CHECK(Copy == Changed);
			};
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Parent.Id = Ident(99);
				},
				E::UnresolvedReference, "/root/components/0/components/0/parent");
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Parent.Id = Ident(3);
				},
				E::InvalidParent);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(2)).Parent.Id = Ident(2);
				},
				E::VisualCycle, "/root/components/0/parent");
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Parent.Id.reset();
				},
				E::InvalidParent);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).HasParent = false;
				},
				E::MissingField);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(2)).Class = "TForm";
				},
				E::InvalidParent);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Name = "bad-name";
				},
				E::InvalidName);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(2)).Name = "STATUS";
				},
				E::DuplicateName, "/root/components/1/name");
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Id = Ident(2);
				},
				E::DuplicateId);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Id = "0000000000000000000000000000000A";
				},
				E::InvalidId);
			Bad(
				[](auto& D)
				{
					D.GetData().ZOrder[0].Children.pop_back();
				},
				E::ZOrderMismatch);
			Bad(
				[](auto& D)
				{
					D.GetData().ZOrder[0].Children[0] = Ident(3);
				},
				E::ZOrderMismatch);
			Bad(
				[](auto& D)
				{
					D.GetData().ZOrder.pop_back();
				},
				E::ZOrderMismatch);
			Bad(
				[](auto& D)
				{
					D.GetData().ZOrder.emplace_back(Ident(3));
				},
				E::ZOrderMismatch);
			Bad(
				[](auto& D)
				{
					D.GetData().Nodes[0].Components.push_back(Ident(3));
				},
				E::InvalidOwnership);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Components.push_back(D.GetData().Root);
				},
				E::InvalidOwnership);
			Bad(
				[](auto& D)
				{
					D.GetData().Nodes.emplace_back();
					D.GetData().Nodes.back().Id = Ident(55);
				},
				E::InvalidOwnership);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Properties.emplace_back("Geometry", TControlGeometry(TChildGeometry{ { 0, 0 }, 1, 1 }));
				},
				E::DuplicateKey);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(3)).Events.emplace_back("OnClick", "Other");
				},
				E::DuplicateKey);
			Bad(
				[](auto& D)
				{
					Property(Node(D, Ident(3)), "Caption").Value.emplace<std::string>("\xED\xA0\x80", 3);
				},
				E::InvalidUnicode);
			Bad(
				[](auto& D)
				{
					Node(D, Ident(2)).Class = "TComponent";
				},
				E::UnknownField);
			TClassRegistry Runtime;
			RegisterWindowsClasses(Runtime);
			Runtime.Register(TNumbers::StaticClass(), &TNumbers::CreateRegistered);
			const auto SyntheticCatalog = Synthetic();
			auto Numbers = ReadForm(Fixture("minimal.dclForm"), SyntheticCatalog);
			auto& Root = Numbers.GetData().Nodes[0];
			Root.Components.emplace_back(Ident(2));
			Numbers.GetData().Nodes.emplace_back();
			Node(Numbers, Ident(1));
			auto& N = Numbers.GetData().Nodes.back();
			N.Id = Ident(2);
			N.Class = "TNumbers";
			N.Name = "Values";
			N.Properties.emplace_back("Value", TFormValue(std::int64_t{ 9007199254740993LL }));
			N.Properties.emplace_back("A/B~C", TFormValue(INT64_MIN));
			const auto Written = WriteForm(Numbers, SyntheticCatalog);
			CHECK(Written.find("9007199254740993") != std::string::npos && Written.find("-9223372036854775808") != std::string::npos);
			auto Again = ReadForm(Written, SyntheticCatalog);
			CHECK(Again == NormalizeForm(Numbers, SyntheticCatalog));
			Property(Node(Again, Ident(2)), "Value").Value.emplace<std::int64_t>(INT64_MAX);
			CHECK(WriteForm(Again, SyntheticCatalog).find("9223372036854775807") != std::string::npos);
			Error(
				[&]
				{
					ReadForm(Written, Catalog);
				},
				E::UnknownClass, "/root/components/0/class");
			Property(Node(Again, Ident(2)), "A/B~C").Value.emplace<bool>(true);
			Error(
				[&]
				{
					WriteForm(Again, SyntheticCatalog);
				},
				E::InvalidType, "/root/components/0/properties/A~1B~0C");
			auto References = NormalizeForm(Numbers, SyntheticCatalog);
			Property(Node(References, Ident(2)), "Text").Value.emplace<std::string>("a\0b", 3);
			const auto Embedded = WriteForm(References, SyntheticCatalog);
			CHECK(ReadForm(Embedded, SyntheticCatalog) == References);
			CHECK(Embedded.find("a\\u0000b") != std::string::npos);
			Node(References, Ident(2)).Properties.emplace_back("Extra", TFormValue(std::int64_t{ 1 }));
			Error(
				[&]
				{
					WriteForm(References, SyntheticCatalog);
				},
				E::UnknownProperty, "/root/components/0/properties/Extra");
			References = NormalizeForm(Numbers, SyntheticCatalog);
			for (unsigned Index = 3; Index <= 4; ++Index)
			{
				Node(References, Ident(1)).Components.emplace_back(Ident(Index));
				auto& Target = References.GetData().Nodes.emplace_back();
				Target.Id = Ident(Index);
				Target.Name = std::string("Target") + std::to_string(Index);
				Target.Class = "TTarget";
				Target.Properties.emplace_back("Link", TFormValue(std::in_place_type<TDocumentReference>, Ident(Index == 3 ? 4 : 3)));
			}
			Property(Node(References, Ident(2)), "Target").Value.emplace<TDocumentReference>(Ident(3));
			const auto ReferenceBytes = WriteForm(References, SyntheticCatalog);
			CHECK(ReadForm(ReferenceBytes, SyntheticCatalog) == NormalizeForm(References, SyntheticCatalog));
			CHECK(ReferenceBytes.find("\"$ref\"") != std::string::npos);
			Property(Node(References, Ident(2)), "Target").Value.emplace<TDocumentReference>(Ident(1));
			Error(
				[&]
				{
					WriteForm(References, SyntheticCatalog);
				},
				E::InvalidReference, "/root/components/0/properties/Target");
			CHECK(Factories == 0);
		}

		void Limits()
		{
			const auto Catalog = Builtins();
			const std::string Base =
				R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{},"events":{},"components":[]},"zOrder":{"Main":[]}})";
			TFormLimits Limit;
			Limit.InputBytes = Base.size();
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Error(
				[&]
				{
					ReadForm(Base + " ", Catalog, Limit);
				},
				E::LimitExceeded);
			Limit = {};
			Limit.JsonDepth = 3;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Limit.JsonDepth = 2;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			const auto GeometryInput =
				Replace(Base, "\"properties\":{}", "\"properties\":{\"Geometry\":{\"x\":0,\"y\":0,\"clientWidth\":80,\"clientHeight\":24}}");
			Limit = {};
			Limit.JsonDepth = 4;
			CHECK(ReadForm(GeometryInput, Catalog, Limit).GetData().Nodes.size() == 1);
			Limit.JsonDepth = 3;
			Error(
				[&]
				{
					ReadForm(GeometryInput, Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			Limit = {};
			Limit.Components = 1;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Error(
				[&]
				{
					ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			Limit = {};
			Limit.OwnershipDepth = 3;
			CHECK(ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit).GetData().Nodes.size() == 4);
			Limit.OwnershipDepth = 2;
			Error(
				[&]
				{
					ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			const auto FormProperties = TForm::StaticClass().PreparePersistentValues().GetValues().size();
			Limit = {};
			Limit.ContainerEntries = FormProperties;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Limit.ContainerEntries = FormProperties - 1;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, "/root/properties");
			Limit.ContainerEntries = 4;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, "/root");
			Limit = {};
			Limit.PropertyEntries = FormProperties;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes[0].Properties.size() == FormProperties);
			Limit.PropertyEntries = FormProperties - 1;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, "/root/properties");
			Limit = {};
			Limit.StringBytes = 32;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Limit.StringBytes = 31;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, "/root/id");
			Limit = {};
			Limit.NameBytes = 4;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes[0].Name == "Main");
			Limit.NameBytes = 3;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::LimitExceeded, "/root/name");
			Limit = {};
			Limit.SymbolBytes = 7;
			CHECK(ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit).GetData().Nodes.size() == 4);
			Limit.SymbolBytes = 6;
			Error(
				[&]
				{
					ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			Limit = {};
			Limit.EventEntries = 1;
			CHECK(ReadForm(Fixture("ownership-parent.dclForm"), Catalog, Limit).GetData().Nodes.size() == 4);
			const auto TwoEvents =
				Replace(Fixture("ownership-parent.dclForm"), "\"OnClick\": \"OnApply\"", "\"OnClick\": \"OnApply\",\"Other\":\"Second\"");
			Error(
				[&]
				{
					ReadForm(TwoEvents, Catalog, Limit);
				},
				E::LimitExceeded, {}, false);
			Limit = {};
			Limit.Components = 4097;
			CHECK(ReadForm(Base, Catalog, Limit).GetData().Nodes.size() == 1);
			Limit = {};
			Limit.NameBytes = 0;
			Error(
				[&]
				{
					ReadForm(Base, Catalog, Limit);
				},
				E::InvalidLimits);
			auto Big = Base;
			Big.resize(16 * 1024 * 1024, ' ');
			CHECK(ReadForm(Big, Catalog).GetData().Nodes.size() == 1);
			Big.push_back(' ');
			Error(
				[&]
				{
					ReadForm(Big, Catalog);
				},
				E::LimitExceeded);
			Limit = {};
			Limit.InputBytes = Big.size();
			CHECK(ReadForm(Big, Catalog, Limit).GetData().Nodes.size() == 1);
			auto Document = ReadForm(Base, Catalog);
			Property(Document.GetData().Nodes[0], "Caption").Value.emplace<std::string>(1024 * 1024 + 1, 'x');
			CHECK(ReadForm(WriteForm(Document, Catalog), Catalog) == Document);
			Document = ReadForm(Base, Catalog);
			Document.GetData().Nodes[0].Name.assign(128, 'N');
			CHECK(ReadForm(WriteForm(Document, Catalog), Catalog) == Document);
			Document.GetData().Nodes[0].Name.push_back('N');
			Error(
				[&]
				{
					WriteForm(Document, Catalog);
				},
				E::LimitExceeded, "/root/name");
			auto Example = ReadForm(Fixture("ownership-parent.dclForm"), Catalog);
			Node(Example, Ident(3)).Events[0].Symbol.assign(256, 'H');
			CHECK(ReadForm(WriteForm(Example, Catalog), Catalog) == Example);
			Node(Example, Ident(3)).Events[0].Symbol.push_back('H');
			Error(
				[&]
				{
					WriteForm(Example, Catalog);
				},
				E::LimitExceeded, {}, false);
			const auto SyntheticCatalog = Synthetic();
			auto Many = ReadForm(Base, SyntheticCatalog);
			Many.GetData().Nodes.reserve(4097);
			Many.GetData().Nodes[0].Components.reserve(4096);
			for (unsigned Index = 2; Index <= 4096; ++Index)
			{
				Many.GetData().Nodes[0].Components.emplace_back(Ident(Index));
				auto& Child = Many.GetData().Nodes.emplace_back();
				Child.Id = Ident(Index);
				Child.Class = "TTarget";
				Child.Name = std::string("N") + std::to_string(Index);
			}
			const auto ManyBytes = WriteForm(Many, SyntheticCatalog);
			CHECK(ReadForm(ManyBytes, SyntheticCatalog).GetData().Nodes.size() == 4096);
			Many.GetData().Nodes[0].Components.emplace_back(Ident(4097));
			auto& Extra = Many.GetData().Nodes.emplace_back();
			Extra.Id = Ident(4097);
			Extra.Name = "Extra";
			Extra.Class = "TTarget";
			CHECK(ReadForm(WriteForm(Many, SyntheticCatalog), SyntheticCatalog).GetData().Nodes.size() == 4097);
			auto Deep = ReadForm(Base, SyntheticCatalog);
			Deep.GetData().Nodes.reserve(33);
			for (unsigned Index = 2; Index <= 32; ++Index)
			{
				Deep.GetData().Nodes.back().Components.emplace_back(Ident(Index));
				auto& Child = Deep.GetData().Nodes.emplace_back();
				Child.Id = Ident(Index);
				Child.Name = "Child";
				Child.Class = "TTarget";
			}
			CHECK(ReadForm(WriteForm(Deep, SyntheticCatalog), SyntheticCatalog).GetData().Nodes.size() == 32);
			Deep.GetData().Nodes.back().Components.emplace_back(Ident(33));
			auto& TooDeep = Deep.GetData().Nodes.emplace_back();
			TooDeep.Id = Ident(33);
			TooDeep.Name = "Child";
			TooDeep.Class = "TTarget";
			Error(
				[&]
				{
					WriteForm(Deep, SyntheticCatalog);
				},
				E::LimitExceeded, {}, false);
		}

		void MetadataMapLimits()
		{
			std::vector<std::string> PropertyNames(0), EventNames(0);
			std::vector<TPropertyDescriptor> Props(std::initializer_list<TPropertyDescriptor>{});
			std::vector<TEventDescriptor> Events(std::initializer_list<TEventDescriptor>{});
			std::vector<TPropertyAssignment> Defaults(0);
			PropertyNames.reserve(250);
			EventNames.reserve(257);
			Props.reserve(250);
			Events.reserve(257);
			Defaults.reserve(250);
			for (unsigned Index = 0; Index < 250; ++Index)
			{
				PropertyNames.emplace_back(std::string("P") + std::to_string(Index));
				Props.emplace_back(MakeProperty<TNumbers, std::int64_t, &TNumbers::GetValue, &TNumbers::SetValue>(
					PropertyNames.back(), nullptr, TPropertyRole::PersistentValue));
				Defaults.emplace_back(PropertyNames.back(), TPropertyValue(std::int64_t{ 0 }));
			}
			for (unsigned Index = 0; Index < 257; ++Index)
			{
				EventNames.emplace_back(std::string("E") + std::to_string(Index));
				Events.emplace_back(
					EventNames.back(),
					+[](TComponent&) -> TEvent<>&
					{
						throw std::runtime_error("accessor must not run");
					});
			}
			const auto Inherited = TForm::StaticClass().PreparePersistentValues().GetValues().size();
			const auto ExactCount = 256 - Inherited;
			const Dcl::TClassIdentity Exact_Identity("ExactMaps", &TForm::StaticIdentity());
			const TClassDescriptor Exact(Exact_Identity, &TForm::StaticClass(),
				(
					[&]
					{
						const auto Table = std::span(Props).first(ExactCount);
						return std::vector<Dcl::TPropertyDescriptor>(Table.begin(), Table.end());
					}()),
				(
					[&]
					{
						const auto Table = std::span(Events).first(256);
						return std::vector<Dcl::TEventDescriptor>(Table.begin(), Table.end());
					}()),
				Dcl::TClassConstruction::Abstract,
				(
					[&]
					{
						const auto Table = std::span(Defaults).first(ExactCount);
						return std::vector<Dcl::TPropertyAssignment>(Table.begin(), Table.end());
					}()));
			const std::array<const TClassDescriptor*, 1> ExactTypes{ &Exact };
			const TFormClassCatalog ExactCatalog(ExactTypes);
			auto Data = ReadForm(Fixture("minimal.dclForm"), Builtins());
			Data.GetData().Nodes[0].Class = "ExactMaps";
			for (unsigned Index = 0; Index < 256; ++Index)
			{
				Data.GetData().Nodes[0].Events.emplace_back(EventNames[Index], "Handler");
			}
			const auto Bytes = WriteForm(Data, ExactCatalog);
			const auto Read = ReadForm(Bytes, ExactCatalog);
			CHECK(Read.GetData().Nodes[0].Properties.size() == 256 && Read.GetData().Nodes[0].Events.size() == 256);
			CHECK(WriteForm(Read, ExactCatalog) == Bytes);
			TFormLimits Limits;
			Limits.PropertyEntries = 255;
			Error(
				[&]
				{
					ReadForm(Bytes, ExactCatalog, Limits);
				},
				E::LimitExceeded, "/root/properties");
			Limits = {};
			Limits.EventEntries = 255;
			Error(
				[&]
				{
					ReadForm(Bytes, ExactCatalog, Limits);
				},
				E::LimitExceeded, "/root/events");
			const Dcl::TClassIdentity Over_Identity("OverMaps", &TForm::StaticIdentity());
			const TClassDescriptor Over(Over_Identity, &TForm::StaticClass(),
				(
					[&]
					{
						const auto Table = std::span(Props).first(ExactCount + 1);
						return std::vector<Dcl::TPropertyDescriptor>(Table.begin(), Table.end());
					}()),
				std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Abstract,
				(
					[&]
					{
						const auto Table = std::span(Defaults).first(ExactCount + 1);
						return std::vector<Dcl::TPropertyAssignment>(Table.begin(), Table.end());
					}()));
			const std::array<const TClassDescriptor*, 1> OverTypes{ &Over };
			const TFormClassCatalog OverCatalog(OverTypes);
			Data.GetData().Nodes[0].Class = "OverMaps";
			Data.GetData().Nodes[0].Events.emplace_back("E256", "Handler");
			const auto Larger = ReadForm(WriteForm(Data, OverCatalog), OverCatalog);
			CHECK(Larger.GetData().Nodes[0].Properties.size() == 257 && Larger.GetData().Nodes[0].Events.size() == 257);
			auto Container = ReadForm(Fixture("minimal.dclForm"), Synthetic());
			const auto Entries = static_cast<unsigned>(Container.GetData().Nodes.front().Properties.size());
			Container.GetData().Nodes.reserve(Entries + 2);
			for (unsigned Index = 2; Index <= Entries + 1; ++Index)
			{
				Container.GetData().Nodes[0].Components.emplace_back(Ident(Index));
				auto& Child = Container.GetData().Nodes.emplace_back();
				Child.Id = Ident(Index);
				Child.Class = "TTarget";
				Child.Name = std::string("N") + std::to_string(Index);
			}
			Limits = {};
			Limits.ContainerEntries = Entries;
			CHECK(ReadForm(WriteForm(Container, Synthetic(), Limits), Synthetic(), Limits).GetData().Nodes.size() == Entries + 1);
			Container.GetData().Nodes[0].Components.emplace_back(Ident(Entries + 2));
			auto& Child = Container.GetData().Nodes.emplace_back();
			Child.Id = Ident(Entries + 2);
			Child.Class = "TTarget";
			Child.Name = "Extra";
			Error(
				[&]
				{
					WriteForm(Container, Synthetic(), Limits);
				},
				E::LimitExceeded, "/root/components");
		}

		void DiagnosticAndOwnershipEvidence()
		{
			const auto Catalog = Builtins();
			const std::string Base =
				R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{},"events":{},"components":[]},"zOrder":{"Main":[]}})";
			const auto BadCaption = Replace(Base, "\"properties\":{}", "\"properties\":{\"Caption\":12}");
			try
			{
				ReadForm(BadCaption, Catalog);
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				CHECK(Error.GetDiagnostic().ComponentId == Ident(1));
				CHECK(Error.GetDiagnostic().Code == E::InvalidType);
				CHECK(Error.GetDiagnostic().Path == "/root/properties/Caption");
			}
			try
			{
				ReadForm(Fixture("invalid-bounds.dclForm"), Catalog);
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				CHECK(Error.GetDiagnostic().Cause != nullptr);
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						std::rethrow_exception(Error.GetDiagnostic().Cause);
					}));
				CHECK(Error.GetDiagnostic().Code == E::InvalidValue && Error.GetDiagnostic().Path == "/root/properties/Geometry" &&
					Error.GetDiagnostic().ComponentId == Ident(1));
			}
			try
			{
				ReadForm(Base + "broken", Catalog);
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				CHECK(Error.GetDiagnostic().Byte.has_value());
				CHECK(*Error.GetDiagnostic().Byte > 0 && *Error.GetDiagnostic().Byte <= Base.size() + 6);
			}
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"properties\":{}", "\"properties\":{\"Geometry\":[]}"), Catalog);
				},
				E::InvalidType, "/root/properties/Geometry");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"properties\":{}", "\"properties\":{\"Geometry\":{\"wrong\":1}}"), Catalog);
				},
				E::UnknownField, "/root/properties/Geometry/wrong");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"components\":[]", "\"components\":[[]]"), Catalog);
				},
				E::InvalidType, "/root/components/0");
			Error(
				[&]
				{
					ReadForm(Replace(Base, "\"components\":[]", "\"components\":[null]"), Catalog);
				},
				E::InvalidType, "/root/components/0");
			TFormDocument Detached;
			{
				const Dcl::TClassIdentity Local_Identity("TransientMetadata", &TComponent::StaticIdentity());
				const TClassDescriptor Local(Local_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {},
					TVisualCapabilities{ true, true, true });
				const std::array<const TClassDescriptor*, 1> Types{ &Local };
				const TFormClassCatalog LocalCatalog(Types);
				Detached = ReadForm(Replace(Base, "TForm", "TransientMetadata"), LocalCatalog);
			}
			CHECK(Detached.GetData().Nodes[0].Class == "TransientMetadata");
			CHECK(Detached.GetData().Nodes[0].Properties.empty());
			const Dcl::TClassIdentity Replacement_Identity("TransientMetadata", &TComponent::StaticIdentity());
			const TClassDescriptor Replacement(Replacement_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {},
				TVisualCapabilities{ true, true, true });
			const std::array<const TClassDescriptor*, 1> ReplacementTypes{ &Replacement };
			const TFormClassCatalog ReplacementCatalog(ReplacementTypes);
			CHECK(ReadForm(WriteForm(Detached, ReplacementCatalog), ReplacementCatalog) == Detached);
			const std::array<const TClassDescriptor*, 2> Duplicate{ &Replacement, &Replacement };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TFormClassCatalog Bad(Duplicate);
				}));
			auto Shuffled = ReadForm(Fixture("ownership-parent.dclForm"), Catalog);
			const auto Canonical = WriteForm(Shuffled, Catalog);
			std::reverse(Shuffled.GetData().Nodes.begin(), Shuffled.GetData().Nodes.end());
			std::reverse(Shuffled.GetData().ZOrder.begin(), Shuffled.GetData().ZOrder.end());
			CHECK(WriteForm(Shuffled, Catalog) == Canonical);
			auto Round = ReadForm(Canonical, Catalog);
			Property(Node(Round, Ident(3)), "Geometry").Value = TControlGeometry(TChildGeometry{ { INT_MAX, 0 }, 1, 24 });
			Error(
				[&]
				{
					WriteForm(Round, Catalog);
				},
				E::InvalidValue, "/root/components/0/components/0/properties/Geometry");
			const auto EmptyRootId = Ident(1);
			auto BadBytes = Replace(Base, "\"properties\":{}", "\"properties\":{\"Width\":1,}");
			Error(
				[&]
				{
					ReadForm(BadBytes, Catalog);
				},
				E::Syntax, {}, false);
			CHECK(Factories == 0);
		}

		class TDefaultTextProbe : public TComponent
		{
		public:
			std::string_view GetText() const
			{
				return "";
			}

			void SetText(std::string_view)
			{
			}

			std::wstring_view GetWide() const
			{
				return L"";
			}

			void SetWide(std::wstring_view)
			{
			}
		};

		std::string EscapedPropertyPath(std::string_view Name)
		{
			std::string Result("/root/properties/");
			for (const char Character : Name)
			{
				if (Character == '/')
				{
					Result += "~1";
				}
				else if (Character == '~')
				{
					Result += "~0";
				}
				else
				{
					Result += Character;
				}
			}
			return std::string(Result);
		}

		template<class F>
		void GeneratedError(F&& Operation, E Code, std::string_view Path)
		{
			try
			{
				Operation();
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				CHECK(Error.GetDiagnostic().Code == Code);
				CHECK(Error.GetDiagnostic().Path == Path);
				CHECK(Error.GetDiagnostic().ComponentId == Ident(1));
				CHECK(!Error.GetDiagnostic().Byte);
			}
		}

		void GeneratedMetadataContent()
		{
			const std::string Base = R"({"version":10,"root":{"class":"DefaultRoot","name":"Main","properties":{}}})";
			const auto Programmatic = [&]
			{
				auto Document = ReadForm(Fixture("minimal.dclForm"), Builtins());
				Document.GetData().Nodes[0].Class = "DefaultRoot";
				Document.GetData().Nodes[0].Properties.clear();
				return Document;
			};
			TFormLimits Limits;
			Limits.StringBytes = 32;
			const auto KeyCase = [&](std::string_view Name, std::optional<E> Failure)
			{
				const std::array Props{ MakeProperty<TNumbers, std::int64_t, &TNumbers::GetValue, &TNumbers::SetValue>(
					Name, nullptr, TPropertyRole::PersistentValue) };
				const std::array<TPropertyAssignment, 1> Defaults{ { { Name, std::int64_t{ 1 } } } };
				const Dcl::TClassIdentity Type_Identity("DefaultRoot", &TComponent::StaticIdentity());
				const TClassDescriptor Type(Type_Identity, &TComponent::StaticClass(), std::vector(Props.begin(), Props.end()), {},
					Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, true, true });
				const std::array<const TClassDescriptor*, 1> Types{ &Type };
				const TFormClassCatalog Catalog(Types);
				const auto Path = EscapedPropertyPath(Name);
				const auto Omitted = Programmatic();
				auto Explicit = Omitted;
				Explicit.GetData().Nodes[0].Properties.emplace_back(Name, TFormValue(std::int64_t{ 1 }));
				const auto ExplicitSource = Replace(Base, "\"properties\":{}", std::string("\"properties\":{\"") + std::string(Name) + "\":1}");
				if (Failure)
				{
					GeneratedError(
						[&]
						{
							ReadForm(Base, Catalog, Limits);
						},
						*Failure, Path);
					for (const auto* Input : std::array<const TFormDocument*, 2>{ &Omitted, &Explicit })
					{
						const auto Before = *Input;
						GeneratedError(
							[&]
							{
								NormalizeForm(*Input, Catalog, Limits);
							},
							*Failure, Path);
						GeneratedError(
							[&]
							{
								WriteForm(*Input, Catalog, Limits);
							},
							*Failure, Path);
						CHECK(*Input == Before);
					}
					if (*Failure == E::InvalidUnicode)
					{
						Error(
							[&]
							{
								ReadForm(ExplicitSource, Catalog, Limits);
							},
							E::Syntax, {}, false);
					}
					else
					{
						Error(
							[&]
							{
								ReadForm(ExplicitSource, Catalog, Limits);
							},
							*Failure, Path);
					}
				}
				else
				{
					const auto Read = ReadForm(Base, Catalog, Limits);
					const auto WithExplicit = ReadForm(ExplicitSource, Catalog, Limits);
					CHECK(Read == WithExplicit && NormalizeForm(Omitted, Catalog, Limits) == Read);
					CHECK(NormalizeForm(Explicit, Catalog, Limits) == Read);
					const auto Bytes = WriteForm(Read, Catalog);
					CHECK(ReadForm(Bytes, Catalog, Limits) == Read);
					CHECK(WriteForm(Omitted, Catalog) == WriteForm(Explicit, Catalog));
					CHECK(Read.GetData().Nodes[0].Properties[0].Name == Name);
				}
				CHECK(Factories == 0);
			};
			KeyCase(std::string(33, 'P'), E::LimitExceeded);
			KeyCase(std::string("P/~") + std::string(30, 'P'), E::LimitExceeded);
			KeyCase(std::string_view("P/~\xFF", 4), E::InvalidUnicode);
			KeyCase(std::string(32, 'P'), {});
			KeyCase(std::string("P/~") + std::string(29, 'P'), {});
			KeyCase("Value", {});
			std::string UnicodeKey("");
			for (unsigned Index = 0; Index < 16; ++Index)
			{
				UnicodeKey += "λ";
			}
			KeyCase(UnicodeKey, {});
			UnicodeKey += "λ";
			KeyCase(UnicodeKey, E::LimitExceeded);

			const auto DefaultTextCase = [&](bool Wide, const TPropertyValue& Default, const TFormValue& ExplicitValue, std::optional<E> Failure)
			{
				const auto Descriptor = Wide
					? MakeProperty<TDefaultTextProbe, std::wstring, &TDefaultTextProbe::GetWide, &TDefaultTextProbe::SetWide>(
						  "Text", nullptr, TPropertyRole::PersistentValue)
					: MakeProperty<TDefaultTextProbe, std::string, &TDefaultTextProbe::GetText, &TDefaultTextProbe::SetText>(
						  "Text", nullptr, TPropertyRole::PersistentValue);
				const std::array Props{ Descriptor };
				const std::array<TPropertyAssignment, 1> Defaults{ { { "Text", Default } } };
				const Dcl::TClassIdentity Type_Identity("DefaultRoot", &TComponent::StaticIdentity());
				const TClassDescriptor Type(Type_Identity, &TComponent::StaticClass(), std::vector(Props.begin(), Props.end()), {},
					Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, true, true });
				const std::array<const TClassDescriptor*, 1> Types{ &Type };
				const TFormClassCatalog Catalog(Types);
				const auto Omitted = Programmatic();
				auto Explicit = Omitted;
				Explicit.GetData().Nodes[0].Properties.emplace_back("Text", ExplicitValue);
				if (Failure)
				{
					GeneratedError(
						[&]
						{
							ReadForm(Base, Catalog, Limits);
						},
						*Failure, "/root/properties/Text");
					GeneratedError(
						[&]
						{
							NormalizeForm(Omitted, Catalog, Limits);
						},
						*Failure, "/root/properties/Text");
					GeneratedError(
						[&]
						{
							WriteForm(Omitted, Catalog, Limits);
						},
						*Failure, "/root/properties/Text");
					// Malformed UTF-16 metadata has no valid UTF-8 spelling to supply.
					if (!Wide || *Failure != E::InvalidUnicode)
					{
						GeneratedError(
							[&]
							{
								NormalizeForm(Explicit, Catalog, Limits);
							},
							*Failure, "/root/properties/Text");
						GeneratedError(
							[&]
							{
								WriteForm(Explicit, Catalog, Limits);
							},
							*Failure, "/root/properties/Text");
					}
				}
				else
				{
					const auto Read = ReadForm(Base, Catalog, Limits);
					CHECK(Read == NormalizeForm(Explicit, Catalog, Limits));
					const auto Bytes = WriteForm(Read, Catalog);
					CHECK(ReadForm(Bytes, Catalog, Limits) == Read);
					CHECK(WriteForm(Omitted, Catalog) == WriteForm(Explicit, Catalog));
				}
				CHECK(Omitted.GetData().Nodes[0].Properties.empty() && Factories == 0);
			};
			DefaultTextCase(false, TPropertyValue(std::in_place_type<std::string>, 33, 's'), TFormValue(std::in_place_type<std::string>, 33, 's'),
				E::LimitExceeded);
			DefaultTextCase(true, TPropertyValue(std::in_place_type<std::wstring>, 33, L's'), TFormValue(std::in_place_type<std::string>, 33, 's'),
				E::LimitExceeded);
			DefaultTextCase(false, TPropertyValue(std::in_place_type<std::string>, "\xFF", 1), TFormValue(std::in_place_type<std::string>, "\xFF", 1),
				E::InvalidUnicode);
			DefaultTextCase(
				true, TPropertyValue(std::in_place_type<std::wstring>, 1, wchar_t{ 0xD800 }), TFormValue(std::int64_t{ 0 }), E::InvalidUnicode);
			DefaultTextCase(
				false, TPropertyValue(std::in_place_type<std::string>, 32, 's'), TFormValue(std::in_place_type<std::string>, 32, 's'), {});
			DefaultTextCase(
				true, TPropertyValue(std::in_place_type<std::wstring>, 32, L's'), TFormValue(std::in_place_type<std::string>, 32, 's'), {});
			UnicodeKey.resize(32);
			DefaultTextCase(true, TPropertyValue(std::in_place_type<std::wstring>, 16, L'λ'),
				TFormValue(std::in_place_type<std::string>, UnicodeKey.data(), UnicodeKey.size()), {});
		}

		void Fragments()
		{
			const auto Catalog = Builtins();
			TFormFragment F;
			TFormNode P;
			P.Id = Ident(1);
			P.Class = "TPanel";
			P.Name = "Panel1";
			P.HasParent = true;
			TFormNode B;
			B.Id = Ident(2);
			B.Class = "TButton";
			B.Name = "Button1";
			B.HasParent = true;
			B.Parent = TDocumentReference(P.Id);
			B.Events.emplace_back("OnClick", "Clicked");
			F.Nodes.emplace_back(P);
			F.Nodes.emplace_back(B);
			F.OwnershipRoots = { P.Id, B.Id };
			F.SelectionRoots = { P.Id };
			F.VisualRoots = { P.Id };
			auto& Order = F.ZOrder.emplace_back(P.Id);
			Order.Children.push_back(B.Id);
			const auto Normal = NormalizeFragment(F, Catalog);
			const auto Bytes = WriteFragment(F, Catalog);
			CHECK(ReadFragment(Bytes, Catalog) == Normal);
			CHECK(WriteFragment(ReadFragment(Bytes, Catalog), Catalog) == Bytes);
			CHECK(Normal.Nodes[1].Events == B.Events && Normal.Nodes[1].Parent == B.Parent);
			const auto Refuse = [&](const auto& Operation, E Code)
			{
				Error(Operation, Code, {}, false);
			};
			Refuse(
				[&]
				{
					ReadForm(Bytes, Catalog);
				},
				E::UnknownField);
			Refuse(
				[&]
				{
					ReadFragment(Fixture("minimal.dclForm"), Catalog);
				},
				E::UnknownField);
			Refuse(
				[&]
				{
					ReadFragment(Replace(Bytes, "DCL.ComponentFragment", "DCL.Form"), Catalog);
				},
				E::InvalidFormat);
			Refuse(
				[&]
				{
					ReadFragment(Replace(Bytes, "\"version\": 10", "\"version\": 2"), Catalog);
				},
				E::UnsupportedVersion);
			Refuse(
				[&]
				{
					ReadFragment(Replace(Bytes, "\"version\": 10", "\"version\": 9"), Catalog);
				},
				E::UnsupportedVersion);
			Refuse(
				[&]
				{
					ReadFragment(Replace(Bytes, "\"version\": 10", "\"version\": 10, \"version\": 10"), Catalog);
				},
				E::DuplicateKey);
			Refuse(
				[&]
				{
					ReadFragment(Bytes + "false", Catalog);
				},
				E::Syntax);
			Refuse(
				[&]
				{
					ReadFragment(Replace(Bytes, "\"visualRoots\"", "\"unknown\""), Catalog);
				},
				E::UnknownField);
			auto Invalid = F;
			Invalid.VisualRoots.clear();
			Refuse(
				[&]
				{
					NormalizeFragment(Invalid, Catalog);
				},
				E::InvalidParent);
			Invalid = F;
			Invalid.SelectionRoots.clear();
			Refuse(
				[&]
				{
					NormalizeFragment(Invalid, Catalog);
				},
				E::InvalidOwnership);
			Invalid = F;
			Invalid.ZOrder[0].Children.clear();
			Refuse(
				[&]
				{
					NormalizeFragment(Invalid, Catalog);
				},
				E::ZOrderMismatch);
			Invalid = F;
			Invalid.Nodes[0].Class = "TForm";
			Refuse(
				[&]
				{
					NormalizeFragment(Invalid, Catalog);
				},
				E::InvalidParent);
			Invalid = F;
			Invalid.Nodes[0].Components = { B.Id };
			Invalid.OwnershipRoots = { P.Id };
			Invalid.SelectionRoots = { P.Id, B.Id };
			Refuse(
				[&]
				{
					NormalizeFragment(Invalid, Catalog);
				},
				E::InvalidOwnership);
			auto Limits = TFormLimits{};
			Limits.Components = 1;
			Refuse(
				[&]
				{
					ReadFragment(Bytes, Catalog, Limits);
				},
				E::LimitExceeded);
			Limits = TFormLimits{};
			Limits.InputBytes = Bytes.size() - 1;
			Refuse(
				[&]
				{
					ReadFragment(Bytes, Catalog, Limits);
				},
				E::LimitExceeded);
			TFormFragment DuplicateNames;
			TFormNode A;
			A.Id = Ident(10);
			A.Class = "TComponent";
			A.Name = "Data1";
			TFormNode C(A);
			C.Id = Ident(11);
			DuplicateNames.Nodes.emplace_back(A);
			DuplicateNames.Nodes.emplace_back(C);
			DuplicateNames.OwnershipRoots = { A.Id, C.Id };
			DuplicateNames.SelectionRoots = DuplicateNames.OwnershipRoots;
			CHECK(ReadFragment(WriteFragment(DuplicateNames, Catalog), Catalog).Nodes.size() == 2);
			const Dcl::TClassIdentity NoFactory_Identity("FragmentNoFactory", &TComponent::StaticIdentity());
			const TClassDescriptor NoFactory(NoFactory_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract);
			const std::array<const TClassDescriptor*, 2> NoFactories{ &NoFactory, &TComponent::StaticClass() };
			const TFormClassCatalog NoFactoryCatalog(NoFactories);
			auto NoCtor = DuplicateNames;
			NoCtor.Nodes[0].Class = "FragmentNoFactory";
			Refuse(
				[&]
				{
					NormalizeFragment(NoCtor, NoFactoryCatalog);
				},
				E::UnknownClass);
			const std::array<const TClassDescriptor*, 2> Types{ &TTarget::StaticClass(), &TComponent::StaticClass() };
			const TFormClassCatalog RefCatalog(Types);
			auto Reference = DuplicateNames;
			Reference.Nodes[0].Class = "TTarget";
			Reference.Nodes[0].Properties.emplace_back("Link", TDocumentReference(C.Id));
			CHECK(
				ReadFragment(WriteFragment(Reference, RefCatalog), RefCatalog).Nodes[0].Properties[0].Value == TFormValue(TDocumentReference(C.Id)));
			Reference.Nodes[0].Properties[0].Value = TDocumentReference(Ident(99));
			Refuse(
				[&]
				{
					NormalizeFragment(Reference, RefCatalog);
				},
				E::UnresolvedReference);
		}

#include "text_edit_codec_tests.inc"
#include "combo_box_codec_tests.inc"
#include "list_box_codec_tests.inc"
#include "action_list_codec_tests.inc"
#include "main_menu_codec_tests.inc"
#include "toolbar_codec_tests.inc"
#include "status_bar_panel_codec_tests.inc"
#include "popup_codec_tests.inc"
#include "image_list_codec_tests.inc"
#include "image_list_codec_edges.inc"
#include "png_compressed_codec_tests.inc"
#include "presentation_codec_tests.inc"
#include "paint_value_codec_tests.inc"
#include "scroll_bar_value_codec_tests.inc"
#include "accessibility_codec_tests.inc"
#include "unknown_codec_tests.inc"
#include "unknown_graph_codec_tests.inc"
#include "unknown_fragment_codec_tests.inc"
#include "unknown_image_codec_tests.inc"
	} // namespace

	int SelectionModes()
	{
		Run("Selection mode typed values, strict persistence and opaque integer arrays", ListCodec);
		if (Failures)
			return 1;
		return DclTests::Writer::Functional();
	}

	int Entry(std::string_view First)
	{
		struct TCase
		{
			std::string_view Name;
			void (*Call)();
		};

		const std::array Cases{
			TCase{ "typed accessible values, explicit empty and schema refusal", AccessibilityValuesCodec },
			TCase{ "typed font and color values, strict codec and opaque data", PresentationValuesCodec },
			TCase{ "typed pen and brush values and strict codec", PaintValuesCodec },
			TCase{ "unknown painted values and event preservation", UnknownPaintValues },
			TCase{ "typed scroll bar values and strict codec", ScrollBarValuesCodec },
			TCase{ "unknown scroll bar values preservation", UnknownScrollBarValues },
			TCase{ "lossless unknown-class document data", UnknownPreservation },
			TCase{ "availability-aware known graph rules", UnknownGraphRules },
			TCase{ "unknown-class fragment data and closure", UnknownFragments },
			TCase{ "bounded opaque fields and collections", UnknownLimits },
			TCase{ "exact opaque PNG data and aggregate bounds", UnknownImagePayload },
			TCase{ "toolbar local presentation, graphs and strict format 4",
				+[]
				{
					ToolbarCodec();
					PopupCodec();
					StatusBarPanelCodec();
				} },
			TCase{ "PNG image schema, limits, references and closure",
				+[]
				{
					ImageCodec();
					NativeImageCodec();
					ImageVariantCodec();
				} },
			TCase{ "main menu defaults, tuples, references and forest closure", MenuCodec },
			TCase{ "combo immutable lists, strict codec and pure patches", ComboCodec },
			TCase{ "list positional values, strict codec and independent patches", ListCodec },
			TCase{ "action ownership, shortcuts and first form reference", ActionCodec },
			TCase{ "text edit defaults and coupled strict codec", TextEditCodec },
			TCase{ "component fragment forest codec", Fragments },
			TCase{ "Production range values, typed symbols and unknown preservation",
				+[]
				{
					const auto Components = GetBuiltinFormComponents();
					const auto D = DclRangeTests::Document();
					const auto Bytes = WriteForm(D, Components->GetCatalog());
					CHECK(ReadForm(Bytes, Components->GetCatalog()) == D);
					auto Unknown = Bytes;
					const auto At = Unknown.find("TUpDown");
					CHECK(At != Unknown.npos);
					Unknown.replace(At, 7, "TUnavailableSpin");
					const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
					const auto Opaque = ReadForm(Unknown, Components->GetCatalog(), {}, Policy);
					CHECK(ReadForm(WriteForm(Opaque, Components->GetCatalog(), {}, Policy), Components->GetCatalog(), {}, Policy) == Opaque);
					const auto Found = std::find_if(Opaque.GetData().Nodes.begin(), Opaque.GetData().Nodes.end(),
						[](const auto& N)
						{
							return N.Id == DclRangeTests::SpinId;
						});
					CHECK(Found != Opaque.GetData().Nodes.end() && Found->Opaque && Found->Opaque->GetEvents().size() == 2);
				} },
			TCase{ "Open typed event wire records",
				+[]
				{
					const auto Types = DclTestEvents::Components();
					const auto D = DclTestEvents::Document();
					CHECK(ReadForm(WriteForm(D, Types->GetCatalog()), Types->GetCatalog()) == D);
					auto Bytes = WriteForm(D, Types->GetCatalog());
					const auto At = Bytes.find("TTypedEventFixture");
					CHECK(At != Bytes.npos);
					Bytes.replace(At, std::string_view("TTypedEventFixture").size(), "TUnavailableTypedFixture");
					const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
					const auto Opaque = ReadForm(Bytes, Types->GetCatalog(), {}, Policy);
					const auto Restored = ReadForm(WriteForm(Opaque, Types->GetCatalog(), {}, Policy), Types->GetCatalog(), {}, Policy);
					CHECK(Restored == Opaque && Restored.GetData().Nodes[1].Opaque->GetEvents().size() == 8);
				} },
			TCase{ "normalized deterministic roundtrip", Roundtrip },
			TCase{ "strict SAX and diagnostic paths", StrictParsing },
			TCase{ "programmatic validation and synthetic values", ProgrammaticValidation },
			TCase{ "inclusive hard and lowered limits", Limits },
			TCase{ "exact metadata map and container limits", MetadataMapLimits },
			TCase{ "diagnostics and owned document evidence", DiagnosticAndOwnershipEvidence },
			TCase{ "generated metadata keys and default text", GeneratedMetadataContent },
			TCase{ "image canonical padding and neutral array boundaries", ImageCodecEdges },
			TCase{ "strict compressed PNG data and Adam7", CompressedPngCodec },
		};
		auto Begin = Cases.begin();
		if (!First.empty())
			Begin = std::find_if(Begin, Cases.end(),
				[&](const auto& C)
				{
					return C.Name == First;
				});
		if (Begin == Cases.end())
			return 2;
		for (auto At = Begin; At != Cases.end(); ++At)
			Run(At->Name.data(), At->Call);
		CHECK(Factories == 0);
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Codec
