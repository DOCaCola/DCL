#pragma once
#include <dcl/api.hpp>

#include <dcl/metadata.hpp>
#include <filesystem>
#include <limits>
#include <map>

namespace Dcl
{
	namespace Detail
	{
		struct TComponentModules;
		struct TComponentPackageAccess;
		struct TOpaqueFormStorage;
		struct TOpaqueFormAccess;
	}
	enum class TFormDocumentPolicy
	{
		Strict,
		DesignerPreserveUnknown
	};

	// Read-only views from validated payloads. Retain the payload or its document
	// while using Json, including when a view has been copied.
	class TFormOpaqueEntry
	{
	public:
		TFormOpaqueEntry(const TFormOpaqueEntry&) = default;

		std::string_view GetName() const noexcept
		{
			return Name_;
		}

		std::string_view GetJson() const noexcept
		{
			return Json_;
		}

	private:
		friend struct Detail::TOpaqueFormAccess;

		TFormOpaqueEntry(std::string_view Key, std::string_view Value)
			: Name_(Key)
			, Json_(Value)
		{
		}

		std::string Name_;
		std::string_view Json_;
	};

	class TFormOpaqueReference
	{
	public:
		TFormOpaqueReference(const TFormOpaqueReference&) = default;

		std::string_view GetPath() const noexcept
		{
			return Path_;
		}

		std::string_view GetId() const noexcept
		{
			return Id_;
		}

	private:
		friend struct Detail::TOpaqueFormAccess;

		TFormOpaqueReference(std::string_view Location, std::string_view Target)
			: Path_(Location)
			, Id_(Target)
		{
		}

		std::string Path_, Id_;
	};

	class TFormOpaquePayload
	{
	public:
		TFormOpaquePayload(const TFormOpaquePayload&) noexcept = default;
		TFormOpaquePayload& operator=(const TFormOpaquePayload&) noexcept = default;
		DCL_API std::span<const TFormOpaqueEntry> GetProperties() const noexcept;
		DCL_API std::span<const TFormOpaqueEntry> GetEvents() const noexcept;
		DCL_API std::span<const TFormOpaqueReference> GetReferences() const noexcept;
		DCL_API bool operator==(const TFormOpaquePayload&) const;

	private:
		friend struct Detail::TOpaqueFormAccess;

		explicit TFormOpaquePayload(std::shared_ptr<const Detail::TOpaqueFormStorage> Storage)
			: Storage_(Storage)
		{
		}

		std::shared_ptr<const Detail::TOpaqueFormStorage> Storage_;
	};

	using TFormStringList = Detail::TOwnedStrings<char>;

	struct TDocumentReference
	{
		// Id addresses a local node. A module target keeps its ownership path.
		std::optional<std::string> Id;
		std::string Module, Path;

		TDocumentReference(std::string_view ModuleName, std::string_view ComponentPath)
			: Module(ModuleName)
			, Path(ComponentPath)
		{
		}

		TDocumentReference() = default;

		explicit TDocumentReference(std::string_view Value)
			: Id(std::in_place, Value)
		{
		}

		TDocumentReference(const TDocumentReference&) = default;
		TDocumentReference& operator=(const TDocumentReference&) = default;
		bool operator==(const TDocumentReference&) const = default;
	};

	struct TFormExplicitAccessibleText
	{
		std::string Text;
		bool operator==(const TFormExplicitAccessibleText&) const = default;
	};

	using TFormAccessibleText = std::variant<TAutomaticAccessibleText, TFormExplicitAccessibleText>;

	using TFormValue = std::variant<std::int64_t, bool, std::string, TDocumentReference, TFormStringList, TImageCollection,
		TFormStatusBarPanelCollection, TFormListColumnCollection, TFormListItemCollection, TFormListGroupCollection, TFormFileDialogFilterCollection,
		TControlGeometry, TFontValue, TColorValue, TFormAccessibleText, TAccessibleRole, TIndexSet, TPenValue, TBrushValue, TControlScrollBarValue,
		TComboExItems, TInsets, TGridTracks, THeaderSections, TValueItemProps, TGestureDefinitions, TTrendSeries, TTrendScale,
		TOptionalTrendReferenceLine, TDataGridColumns>;

	struct TFormProperty
	{
		std::string Name;
		TFormValue Value;

		TFormProperty()
			: Name("")
			, Value(std::int64_t{ 0 })
		{
		}

		TFormProperty(std::string_view Key, const TFormValue& Data)
			: Name(Key)
			, Value(Data)
		{
		}

		TFormProperty(const TFormProperty&) = default;
		TFormProperty& operator=(const TFormProperty&) = default;
		bool operator==(const TFormProperty&) const = default;
	};

	struct TFormEvent
	{
		std::string Name, Symbol;
		std::string ReceiverId;

		TFormEvent()
			: Name("")
			, Symbol("")
		{
		}

		TFormEvent(std::string_view Key, std::string_view Handler)
			: Name(Key)
			, Symbol(Handler)
		{
		}

		TFormEvent(const TFormEvent&) = default;
		TFormEvent& operator=(const TFormEvent&) = default;
		bool operator==(const TFormEvent&) const = default;
	};
	class TFormDocument;

	struct TFormModuleSource
	{
		std::filesystem::path SourcePath;
		std::shared_ptr<const TFormDocument> Definition;
		std::wstring Error;
	};

	struct TFrameInstance
	{
		std::string File;
		std::filesystem::path SourcePath;
		std::shared_ptr<const TFormDocument> Definition;
		// Parallel to the normalized definition's ownership order.
		std::vector<std::string> InstanceIds;
		std::vector<std::string> OwnerPaths;
		DCL_API bool operator==(const TFrameInstance& Other) const;
	};

	struct TFormNode
	{
		std::string Id, Class, Name;
		bool HasParent = false;
		TDocumentReference Parent;
		std::string FragmentParentClass;
		std::vector<TFormProperty> Properties;
		std::vector<TFormEvent> Events;
		std::vector<std::string> Components;
		std::optional<TFormOpaquePayload> Opaque;
		std::optional<TFrameInstance> Frame;
		std::string InheritedFrom;

		TFormNode()
			: Id("")
			, Class("")
			, Name("")
			, Properties(0)
			, Events(0)
			, Components(0)
		{
		}

		TFormNode(const TFormNode&) = default;
		TFormNode& operator=(const TFormNode&) = default;
		bool operator==(const TFormNode&) const = default;
	};

	struct TFormZOrder
	{
		std::string Container;
		std::vector<std::string> Children;

		TFormZOrder()
			: Container("")
			, Children(0)
		{
		}

		explicit TFormZOrder(std::string_view Id)
			: Container(Id)
			, Children(0)
		{
		}

		TFormZOrder(const TFormZOrder&) = default;
		TFormZOrder& operator=(const TFormZOrder&) = default;
		bool operator==(const TFormZOrder&) const = default;
	};

	struct TFormUnresolvedRule
	{
		std::string Id, Class, Rule;

		TFormUnresolvedRule()
			: Id("")
			, Class("")
			, Rule("")
		{
		}

		TFormUnresolvedRule(std::string_view NodeId, std::string_view ClassName, std::string_view Request)
			: Id(NodeId)
			, Class(ClassName)
			, Rule(Request)
		{
		}

		TFormUnresolvedRule(const TFormUnresolvedRule&) = default;
		bool operator==(const TFormUnresolvedRule&) const = default;
	};

	struct TFormDocumentData
	{
		static constexpr std::int64_t CurrentVersion = 10;
		std::int64_t Version = CurrentVersion;
		std::string Root;
		std::map<std::string, std::string> Modules;
		// Resolved designer inputs, excluded from serialization and document equality.
		std::map<std::string, TFormModuleSource> ModuleSources;
		std::vector<TFormNode> Nodes;
		std::vector<TFormZOrder> ZOrder;
		std::vector<TFormUnresolvedRule> Unresolved = std::vector<TFormUnresolvedRule>(0);

		TFormDocumentData()
			: Root("")
			, Nodes(0)
			, ZOrder(0)
		{
		}

		TFormDocumentData(const TFormDocumentData&) = default;
		TFormDocumentData& operator=(const TFormDocumentData&) = default;

		// Unresolved is derived validation state, recomputed during normalization.
		// Content equality and saved markers depend on the preserved document only.
		bool operator==(const TFormDocumentData& Other) const
		{
			return Version == Other.Version && Root == Other.Root && Modules == Other.Modules && Nodes == Other.Nodes && ZOrder == Other.ZOrder;
		}
	};

	class TFormDocument
	{
	public:
		DCL_API TFormDocument();
		DCL_API ~TFormDocument();
		DCL_API TFormDocument(const TFormDocument& Other);
		DCL_API TFormDocument& operator=(const TFormDocument& Other);
		DCL_API TFormDocument(TFormDocument&&) noexcept;
		DCL_API TFormDocument& operator=(TFormDocument&&) noexcept;
		DCL_API TFormDocumentData& GetData();
		DCL_API const TFormDocumentData& GetData() const;
		DCL_API bool operator==(const TFormDocument& Other) const;

	private:
		std::unique_ptr<TFormDocumentData> Data_;
	};

	enum class TFormClassStatus
	{
		Available,
		Ineligible,
		Unknown
	};

	namespace Detail
	{
		struct TContextualClasses;
	}

	class TFormClassCatalog
	{
	public:
		DCL_API explicit TFormClassCatalog(std::span<const TClassDescriptor* const> Classes);
		DCL_API TFormClassCatalog(const TClassRegistry& Origin, std::span<const TClassDescriptor* const> Classes);
		TFormClassCatalog(const TFormClassCatalog&) = default;
		TFormClassCatalog& operator=(const TFormClassCatalog&) = default;
		DCL_API const TClassDescriptor* Find(std::string_view Name) const noexcept;
		DCL_API const TClassDescriptor& PropertyClass(const TClassDescriptor& Child, const TClassDescriptor* Parent) const;
		DCL_API const TClassDescriptor& PropertyClass(const TFormDocumentData&, const TFormNode&) const;
		DCL_API TFormClassStatus Classify(std::string_view Name) const noexcept;

	private:
		friend struct Detail::TComponentPackageAccess;
		std::shared_ptr<const Detail::TComponentModules> Modules_;
		std::vector<const TClassDescriptor*> Classes_;
		std::vector<const TClassDescriptor*> KnownClasses_;
		std::shared_ptr<Detail::TContextualClasses> Contextual_;
	};

	struct TFormLimits
	{
		std::size_t ImageDimension = (std::numeric_limits<int>::max)(), PngBytes = (std::numeric_limits<std::size_t>::max)();
		std::size_t InputBytes = 16 * 1024 * 1024;
		std::size_t JsonDepth = 128;
		std::size_t Components = (std::numeric_limits<std::size_t>::max)();
		std::size_t OwnershipDepth = 32;
		std::size_t ContainerEntries = (std::numeric_limits<std::size_t>::max)();
		std::size_t PropertyEntries = (std::numeric_limits<std::size_t>::max)();
		std::size_t EventEntries = (std::numeric_limits<std::size_t>::max)();
		std::size_t StringBytes = (std::numeric_limits<std::size_t>::max)();
		std::size_t NameBytes = 128;
		std::size_t SymbolBytes = 256;
	};
	enum class TFormErrorCode
	{
		Syntax,
		DuplicateKey,
		LimitExceeded,
		MissingField,
		UnknownField,
		InvalidType,
		IntegerRange,
		InvalidUnicode,
		InvalidFormat,
		UnsupportedVersion,
		InvalidId,
		DuplicateId,
		InvalidName,
		DuplicateName,
		UnknownClass,
		UnknownProperty,
		ForbiddenProperty,
		InvalidValue,
		InvalidGroup,
		UnknownEvent,
		InvalidEvent,
		InvalidOwnership,
		InvalidParent,
		VisualCycle,
		UnresolvedReference,
		InvalidReference,
		ZOrderMismatch,
		InvalidLimits
	};

	struct TFormDiagnostic
	{
		TFormErrorCode Code;
		std::string Path, ComponentId, ComponentClass, Expected, Actual;
		std::optional<std::size_t> Byte;
		std::exception_ptr Cause;
		DCL_API TFormDiagnostic(TFormErrorCode Code, std::string_view Path, std::string_view Id, std::string_view Expected, std::string_view Actual,
			std::optional<std::size_t> Byte, std::exception_ptr Cause);
		TFormDiagnostic(const TFormDiagnostic&) = default;
		TFormDiagnostic& operator=(const TFormDiagnostic&) = default;
	};

	class TFormError : public std::exception
	{
	public:
		DCL_API explicit TFormError(TFormDiagnostic Diagnostic);
		DCL_API const TFormDiagnostic& GetDiagnostic() const noexcept;
		DCL_API const char* what() const noexcept override;

	private:
		std::shared_ptr<const TFormDiagnostic> Diagnostic_;
	};

	using TFrameSourceReader = std::function<std::string(const std::filesystem::path&)>;

	struct TEmbeddedForm
	{
		std::string Bytes;
		TFrameSourceReader ReadFrame;
	};

	DCL_API TFormDocument ReadForm(const TEmbeddedForm& Source, const TFormClassCatalog& Catalog, const TFormLimits& Limits = {},
		TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
	DCL_API TFormDocument ReadFormSources(std::string_view Utf8, const std::filesystem::path& Host, const TFrameSourceReader& Reader,
		const TFormClassCatalog& Catalog, const TFormLimits& Limits = {}, TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
	DCL_API void ApplyFrameDefinition(
		TFormDocument& Host, std::string_view InstanceId, std::string_view File, const TFormDocument& Definition, const TFormLimits& Limits = {});
	DCL_API std::optional<TFormNode> InheritedFrameValues(const TFormDocumentData&, const TFormNode&);
	DCL_API TFormDocument ReadForm(std::string_view Utf8, const TFormClassCatalog& Catalog, const TFormLimits& Limits = {},
		TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
	DCL_API TFormDocument NormalizeForm(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormLimits& Limits = {},
		TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
	DCL_API std::string WriteForm(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormLimits& Limits = {},
		TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);

} // namespace Dcl
