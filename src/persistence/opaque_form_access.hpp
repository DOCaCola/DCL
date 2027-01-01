#pragma once
#include <dcl/persistence.hpp>
#include <set>

namespace Dcl::Detail
{
	struct TFormSourceSpan
	{
		std::size_t Begin = 0, End = 0;
	};

	struct TOpaqueFormReferenceToken
	{
		TFormSourceSpan Span;
		std::size_t Reference = 0;
		std::string Original;
	};

	struct TOpaqueFormStorage
	{
		virtual void Materialize(TFormNode&, const TClassDescriptor&, const TFormLimits&) const = 0;
		virtual std::shared_ptr<TOpaqueFormStorage> Clone() const = 0;
		virtual ~TOpaqueFormStorage() = default;
		std::shared_ptr<const std::string> Source;
		TFormSourceSpan Node, Identity, IdentityMember, ClassToken, Name, Parent, Components, PropertiesObject, EventsObject;
		std::size_t JsonDepth = 0, ContainerEntries = 0, StringBytes = 0, StringListBytes = 0, SymbolBytes = 0;
		std::size_t ImageDimension = 0, PngBytes = 0;
		std::string OriginalId = "", OriginalClass = "", OriginalName = "";
		bool HasParent = false;
		bool HadChildren = false;
		TDocumentReference OriginalParent;
		std::vector<TFormOpaqueEntry> Properties = std::vector<TFormOpaqueEntry>(std::initializer_list<TFormOpaqueEntry>{});
		std::vector<TFormOpaqueEntry> Events = std::vector<TFormOpaqueEntry>(std::initializer_list<TFormOpaqueEntry>{});
		std::vector<TFormOpaqueReference> References = std::vector<TFormOpaqueReference>(std::initializer_list<TFormOpaqueReference>{});
		std::set<std::pair<std::string, std::string>> ModuleProperties;
		std::vector<TOpaqueFormReferenceToken> ReferenceTokens = std::vector<TOpaqueFormReferenceToken>(0);

		std::string_view Bytes(TFormSourceSpan Span) const noexcept
		{
			return std::string_view(*Source).substr(Span.Begin, Span.End - Span.Begin);
		}
	};

	struct TOpaqueFormAccess
	{
		static DCL_API void RemapReferences(TFormNode& Node, std::span<const std::pair<std::string, std::string>> Map, const TFormLimits& Limits);

		static TFormOpaqueEntry Entry(std::string_view Name, std::string_view Json)
		{
			return TFormOpaqueEntry(Name, Json);
		}

		static TFormOpaqueReference Reference(std::string_view Path, std::string_view Id)
		{
			return TFormOpaqueReference(Path, Id);
		}

		static const TOpaqueFormStorage& Get(const TFormOpaquePayload& Payload) noexcept
		{
			return *Payload.Storage_;
		}

		static TFormOpaquePayload Make(std::shared_ptr<const TOpaqueFormStorage> Storage)
		{
			return TFormOpaquePayload(Storage);
		}
	};
}
