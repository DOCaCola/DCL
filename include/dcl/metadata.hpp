#pragma once
#include <dcl/class_traits.hpp>
#include <dcl/api.hpp>
#include <dcl/geometry.hpp>
#include <dcl/font.hpp>
#include <dcl/color.hpp>
#include <dcl/paint_values.hpp>
#include <dcl/scroll_bar_value.hpp>
#include <dcl/civil.hpp>
#include <dcl/accessibility.hpp>

#include <dcl/events.hpp>
#include <dcl/string_list.hpp>
#include <dcl/image_collection.hpp>
#include <dcl/status_bar_panels.hpp>
#include <dcl/list_view_data.hpp>
#include <dcl/combo_ex_items.hpp>
#include <dcl/grid_tracks.hpp>
#include <dcl/grid_collections.hpp>
#include <dcl/trend_history.hpp>
#include <dcl/gesture_values.hpp>
#include <dcl/file_dialog_data.hpp>

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <dcl/index_set.hpp>
#include <vector>

namespace Dcl
{
	namespace Detail
	{
		struct TComponentModules;
		struct TComponentPackageAccess;
		struct TPreparedEditAccess;
	}
	class TFormClassCatalog;

	using TComponentFactory = TComponentPtr<TComponent> (*)(const TConstructionContext&);

	template<class T>
		requires std::derived_from<T, TComponent>
	constexpr TComponentFactory MakeComponentFactory()
	{
		if constexpr (std::is_abstract_v<T>)
			return nullptr;
		else
			return +[](const TConstructionContext& Context) -> TComponentPtr<TComponent>
			{
				return MakeComponent<T>(Context);
			};
	}

	enum class TValueKind
	{
		String,
		Utf16String,
		Integer,
		Boolean,
		ComponentReference,
		Utf16StringList,
		ImageCollection,
		StatusBarPanelCollection,
		ListColumnCollection,
		ListItemCollection,
		ListGroupCollection,
		FileDialogFilterCollection,
		Geometry,
		Font,
		Color,
		AccessibleText,
		AccessibleRole,
		IndexSet,
		Pen,
		Brush,
		ScrollBar,
		Civil,
		ComboExItems,
		Insets,
		GridTracks,
		HeaderSections,
		ValueItemProps,
		GestureDefinitions,
		TrendSeries,
		TrendScale,
		TrendReferenceLine,
		DataGridColumns
	};
	struct TComponentGraphNode;
	struct TComponentGraphView;
	enum class TPropertyGroupLoadPhase
	{
		Ordinary,
		BeforeOwnership,
		AfterScalars
	};
	enum class TReferenceLoadPhase
	{
		References,
		Attachments
	};
	enum class TReferenceDeletion
	{
		Refuse,
		Clear
	};
	// Shared references may point at any compatible component. An exclusive
	// reference is one-to-one by contract: its target serves only this referrer, so
	// copying the referrer copies the target, and pasting creates a fresh target.
	enum class TReferenceLink
	{
		Shared,
		Exclusive
	};
	// Whether a text property may contain line breaks. Single-line text is
	// rejected by Validate, so loading, the inspector and the setters share the rule.
	enum class TTextLines
	{
		Multiple,
		Single
	};
	// The inspector groups properties and events by category in its categorized
	// view. Misc holds everything without a more specific category.
	enum class TPropertyCategory
	{
		Misc,
		Accessibility,
		Action,
		Appearance,
		Behavior,
		Data,
		Design,
		DragDrop,
		Focus,
		Key,
		Layout,
		Mouse
	};
	DCL_API std::wstring_view PropertyCategoryName(TPropertyCategory Category);
	enum class TPreparedApplyPhase
	{
		All,
		BeforeOwnership,
		Scalars
	};
	enum class TPropertyRole
	{
		Structural,
		PersistentValue,
		RuntimeOnly
	};

	using TPropertyValue = std::variant<std::string, std::wstring, std::int64_t, bool, TComponentRef<TComponent>, TStringList, TImageCollection,
		TStatusBarPanelCollection, TListColumnCollection, TListItemCollection, TListGroupCollection, TFileDialogFilterCollection, TControlGeometry,
		TFontValue, TColorValue, TAccessibleText, TAccessibleRole, TIndexSet, TPenValue, TBrushValue, TControlScrollBarValue, TCivilPropertyValue,
		TComboExItems, TInsets, TGridTracks, THeaderSections, TValueItemProps, TGestureDefinitions, TTrendSeries, TTrendScale,
		TOptionalTrendReferenceLine, TDataGridColumns>;

	enum class TPropertyWireFormat
	{
		Typed,
		Number,
		SingleImage,
		Decimal
	};

	struct TPropertyChoice
	{
		TPropertyChoice() = default;

		TPropertyChoice(TPropertyValue V, std::wstring_view Symbol, std::wstring_view Caption = {})
			: Value(std::move(V))
			, Label(Caption.empty() ? Symbol : Caption)
			, WireName(Symbol)
		{
		}

		TPropertyValue Value;
		std::wstring Label;
		std::wstring WireName;
	};

	struct TMetadataChoice
	{
		std::wstring Label = L"", Token = L"";
		TMetadataChoice() = default;

		TMetadataChoice(std::wstring_view LabelValue, std::wstring_view TokenValue)
			: Label(LabelValue)
			, Token(TokenValue)
		{
		}

		TMetadataChoice(const TMetadataChoice&) = default;
		TMetadataChoice& operator=(const TMetadataChoice&) = default;
		bool operator==(const TMetadataChoice&) const = default;
	};

	class TPreparedPropertyWrite
	{
	public:
		DCL_API virtual ~TPreparedPropertyWrite();
		// Preparation owns every resource; publication changes logical state without callbacks.
		virtual bool IsCurrent() const = 0;
		virtual void Publish() noexcept = 0;
		virtual void Complete() = 0;
	};

	using TPropertyWritePreparer = std::unique_ptr<TPreparedPropertyWrite> (*)(
		TComponent&, std::span<const TPropertyValue> Expected, std::span<const TPropertyValue> Candidate);

	class TMetadataPropertyProvider;

	class TPropertyPresentation
	{
	public:
		DCL_API virtual ~TPropertyPresentation();

		enum class TRole
		{
			None,
			LogicalOrder,
			ChildAdoption
		};

		virtual TRole GetRole() const noexcept
		{
			return TRole::None;
		}

		virtual const TMetadataPropertyProvider* GetMetadataProvider() const noexcept
		{
			return nullptr;
		}
	};

	struct TPropertySetMember
	{
		std::string Name;
		std::int64_t Bit;
	};

	enum class TCompiledFormWrite
	{
		Setter,
		Operation,
		RelativeEdge,
		RelativeRelation
	};

	class TPropertyDescriptor
	{
	public:
		using TGetter = TPropertyValue (*)(const TComponent&);
		using TSetter = void (*)(TComponent&, const TPropertyValue&);
		using TValidator = void (*)(const TPropertyValue&);
		using TReceiverValidator = void (*)(TComponent&);
		using TReferenceTypeResolver = const TClassIdentity& (*)();

		DCL_API TPropertyDescriptor(std::string_view Name, TValueKind Kind, TGetter Getter, TSetter Setter,
			const TClassIdentity* ReferenceType = nullptr, TPropertyRole Role = TPropertyRole::RuntimeOnly, TValidator Validator = nullptr,
			TValidator RangeValidator = nullptr, TReceiverValidator ReceiverValidator = nullptr, std::wstring_view Description = {},
			std::span<const TPropertyChoice> Choices = {}, TReferenceLoadPhase ReferencePhase = TReferenceLoadPhase::References,
			TReferenceTypeResolver ReferenceTypeResolver = nullptr, TPropertyWritePreparer WritePreparer = nullptr,
			std::shared_ptr<const TPropertyPresentation> Presentation = {}, TReferenceDeletion ReferenceDeletion = TReferenceDeletion::Refuse);

		DCL_API std::string_view GetName() const noexcept;
		DCL_API TValueKind GetKind() const noexcept;
		DCL_API std::wstring_view GetDescription() const noexcept;
		DCL_API std::span<const TPropertyChoice> GetChoices() const noexcept;

		std::span<const TPropertySetMember> GetSetMembers() const noexcept
		{
			return SetMembers_;
		}

		TPropertyWireFormat GetWireFormat() const noexcept
		{
			return WireFormat_;
		}

		// Select the generated Set<Property> call or the typed CompiledValues operation.
		TPropertyDescriptor&& WithCompiledWrite(TCompiledFormWrite Operation, unsigned Argument = 0) && noexcept
		{
			CompiledArgument_ = Argument;
			CompiledWrite_ = Operation;
			return std::move(*this);
		}

		TPropertyDescriptor&& WithCompiledRead(std::string_view Reader) &&
		{
			CompiledRead_ = Reader;
			return std::move(*this);
		}

		std::string_view GetCompiledRead() const noexcept
		{
			return CompiledRead_;
		}

		unsigned GetCompiledArgument() const noexcept
		{
			return CompiledArgument_;
		}

		TCompiledFormWrite GetCompiledWrite() const noexcept
		{
			return CompiledWrite_;
		}

		DCL_API TPropertyDescriptor WithWireFormat(TPropertyWireFormat Format) const;
		DCL_API TPropertyDescriptor WithSetMembers(std::vector<TPropertySetMember> Members) const;
		DCL_API TPropertyDescriptor WithSetMembers(std::initializer_list<std::string_view> Names) const;
		DCL_API bool IsReadOnly() const noexcept;
		DCL_API TPropertyRole GetRole() const noexcept;

		bool HasPreparedWrite() const noexcept
		{
			return WritePreparer_ != nullptr;
		}

		const TPropertyPresentation* GetPresentation() const noexcept
		{
			return Presentation_.get();
		}

		const TMetadataPropertyProvider* GetMetadataProvider() const noexcept
		{
			return Presentation_ ? Presentation_->GetMetadataProvider() : nullptr;
		}

		DCL_API TPropertyDescriptor WithPresentation(std::shared_ptr<const TPropertyPresentation>) const;
		DCL_API TPropertyDescriptor WithReferenceLink(TReferenceLink Link) const;

		TReferenceLink GetReferenceLink() const noexcept
		{
			return ReferenceLink_;
		}

		DCL_API TPropertyDescriptor WithTextLines(TTextLines Lines) const;

		TTextLines GetTextLines() const noexcept
		{
			return TextLines_;
		}

		DCL_API TPropertyDescriptor WithCategory(TPropertyCategory Category) const;

		TPropertyCategory GetCategory() const noexcept
		{
			return Category_;
		}

		TReferenceLoadPhase GetReferenceLoadPhase() const noexcept
		{
			return ReferencePhase_;
		}

		TReferenceDeletion GetReferenceDeletion() const noexcept
		{
			return ReferenceDeletion_;
		}

		DCL_API const TClassIdentity* GetReferenceType() const;
		DCL_API void Validate(const TPropertyValue& Value) const;
		DCL_API void ValidateReferenceType(const TClassDescriptor& Type) const;
		DCL_API TPropertyValue Get(const TComponent& Component) const;
		DCL_API void Set(TComponent& Component, const TPropertyValue& Value) const;

	private:
		friend class TPreparedPropertyValues;
		friend class TClassDescriptor;
		friend class TPreparedPropertyEdit;
		friend struct Detail::TPreparedEditAccess;
		DCL_API void ValidateAssignment(TComponent& Component, const TPropertyValue& Value) const;
		const std::string Name_;
		const TValueKind Kind_;
		const std::wstring Description_;
		const std::vector<TPropertyChoice> Choices_;
		std::vector<TPropertySetMember> SetMembers_;
		TPropertyWireFormat WireFormat_ = TPropertyWireFormat::Typed;
		TReferenceLink ReferenceLink_ = TReferenceLink::Shared;
		TTextLines TextLines_ = TTextLines::Multiple;
		TPropertyCategory Category_ = TPropertyCategory::Misc;
		unsigned CompiledArgument_ = 0;
		std::string CompiledRead_;
		TCompiledFormWrite CompiledWrite_ = TCompiledFormWrite::Setter;
		const TGetter Getter_;
		const TSetter Setter_;
		const TClassIdentity* const ReferenceType_;
		const TReferenceTypeResolver ReferenceTypeResolver_;
		const TPropertyRole Role_;
		const TReferenceLoadPhase ReferencePhase_;
		const TReferenceDeletion ReferenceDeletion_;
		const TValidator Validator_;
		const TValidator RangeValidator_;
		const TReceiverValidator ReceiverValidator_;
		const TPropertyWritePreparer WritePreparer_;
		std::shared_ptr<const TPropertyPresentation> Presentation_;
	};

	struct TPropertyAssignment
	{
		std::string_view Name;
		TPropertyValue Value;
	};

	class TComponentGraphUnavailable : public std::exception
	{
	public:
		DCL_API TComponentGraphUnavailable(std::string_view Id, std::string_view Class, std::string_view Rule);

		std::string_view GetId() const noexcept
		{
			return Id_;
		}

		std::string_view GetClassNameUtf8() const noexcept
		{
			return Class_;
		}

		std::string_view GetRule() const noexcept
		{
			return Rule_;
		}

		const char* what() const noexcept override
		{
			return "Component class dependency is unavailable.";
		}

	private:
		std::string Id_, Class_, Rule_;
	};

	class TComponentClassAvailability
	{
	public:
		std::string_view Id;

		std::string_view GetClassNameUtf8() const noexcept
		{
			return Class_;
		}

		bool IsClassAvailable() const noexcept
		{
			return Type_ != nullptr;
		}

		DCL_API const TClassDescriptor& RequireClass(std::string_view Rule) const;

		void SetClass(std::string_view Name, const TClassDescriptor* Type) noexcept
		{
			Class_ = Name;
			Type_ = Type;
		}

	private:
		std::string_view Class_;
		const TClassDescriptor* Type_ = nullptr;
	};

	struct TOwnedComponentValues : public TComponentClassAvailability
	{
		TOwnedComponentValues() = default;

		TOwnedComponentValues(
			std::string_view NodeId, std::string_view Class, const TClassDescriptor* Type, std::span<const TPropertyAssignment> Values)
			: Values_(Values)
		{
			Id = NodeId;
			SetClass(Class, Type);
		}

		std::span<const TPropertyAssignment> GetValues(std::string_view Rule) const
		{
			(void)RequireClass(Rule);
			return Values_;
		}

	private:
		std::span<const TPropertyAssignment> Values_;
	};

	class TPropertyGroupDescriptor
	{
	public:
		using TValidator = void (*)(std::span<const TPropertyValue>);
		using TApply = void (*)(TComponent&, std::span<const TPropertyValue>);
		using TReceiverValidator = TPropertyDescriptor::TReceiverValidator;
		using TPatch = void (*)(std::span<const TPropertyValue>, std::span<TPropertyValue>, std::span<const std::string_view>);
		DCL_API TPropertyGroupDescriptor(std::string_view Name, std::span<const std::string_view> Members, TValidator Validator, TApply Apply,
			TReceiverValidator ReceiverValidator, TPatch Patch = nullptr, TPropertyGroupLoadPhase Phase = TPropertyGroupLoadPhase::Ordinary,
			TPropertyWritePreparer WritePreparer = nullptr);

		TPropertyGroupLoadPhase GetLoadPhase() const noexcept
		{
			return Phase_;
		}

		DCL_API std::string_view GetName() const noexcept;
		DCL_API std::span<const std::string> GetMembers() const noexcept;
		DCL_API void Validate(std::span<const TPropertyValue> Values) const;
		DCL_API void PreparePatch(
			std::span<const TPropertyValue> Current, std::span<TPropertyValue> Candidate, std::span<const std::string_view> Supplied) const;

		bool HasPreparedWrite() const noexcept
		{
			return WritePreparer_ != nullptr;
		}

	private:
		friend class TPreparedPropertyValues;
		friend class TClassDescriptor;
		const std::string Name_;
		const std::vector<std::string> Members_;
		const TValidator Validator_;
		const TApply Apply_;
		const TReceiverValidator ReceiverValidator_;
		const TPatch Patch_;
		const TPropertyGroupLoadPhase Phase_;
		const TPropertyWritePreparer WritePreparer_;
	};

	class TPreparedPropertyValues
	{
	public:
		DCL_API ~TPreparedPropertyValues();
		DCL_API TPreparedPropertyValues(const TPreparedPropertyValues& Other);
		DCL_API TPreparedPropertyValues& operator=(const TPreparedPropertyValues& Other);
		DCL_API TPreparedPropertyValues(TPreparedPropertyValues&& Other) noexcept;
		DCL_API TPreparedPropertyValues& operator=(TPreparedPropertyValues&& Other) noexcept;
		DCL_API std::span<const TPropertyAssignment> GetValues() const noexcept;
		DCL_API const TPropertyValue& Get(std::string_view Name) const;
		DCL_API void Apply(TComponent& Component, TPreparedApplyPhase Phase = TPreparedApplyPhase::All) const;

	private:
		friend class TClassDescriptor;
		DCL_API TPreparedPropertyValues(const TClassDescriptor& Type, std::size_t Count, std::size_t GroupCount);
		struct TStorage;
		std::unique_ptr<TStorage> Storage_;
	};

	class TPreparedPropertyEdit
	{
	public:
		DCL_API ~TPreparedPropertyEdit();
		TPreparedPropertyEdit(const TPreparedPropertyEdit&) = delete;
		TPreparedPropertyEdit& operator=(const TPreparedPropertyEdit&) = delete;
		DCL_API TPreparedPropertyEdit(TPreparedPropertyEdit&&) noexcept;
		DCL_API TPreparedPropertyEdit& operator=(TPreparedPropertyEdit&&) noexcept;
		DCL_API bool HasChanges() const noexcept;
		DCL_API bool IsCurrent() const;
		DCL_API bool WasPublished() const noexcept;
		DCL_API void Apply();

	private:
		friend class TClassDescriptor;
		friend struct Detail::TPreparedEditAccess;
		struct TStorage;
		DCL_API explicit TPreparedPropertyEdit(std::unique_ptr<TStorage>);
		DCL_API bool ApplyGuarded(const std::function<bool()>&);
		std::unique_ptr<TStorage> Storage_;
	};

	struct TPropertyValidationRefusal
	{
		std::string Property, Group, Message;
		std::exception_ptr Error;
	};

	struct TPropertyEditPreparation
	{
		std::optional<TPreparedPropertyEdit> Edit;
		std::optional<TPropertyValidationRefusal> Refusal;
	};

	class TEventDescriptor
	{
	public:
		using TAccessor = std::function<TEventBase&(TComponent&)>;

		template<class F>
			requires requires(F Accessor, TComponent& C) {
				{ Accessor(C) };
				std::remove_reference_t<std::invoke_result_t<F, TComponent&>>::Signature();
			}
		TEventDescriptor(std::string_view Name, F Accessor, std::wstring_view Description = {})
			: TEventDescriptor(
				  Name, std::remove_reference_t<std::invoke_result_t<F, TComponent&>>::Signature(),
				  [Accessor](TComponent& C) -> TEventBase&
				  {
					  return Accessor(C);
				  },
				  Description)
		{
		}

		DCL_API std::string_view GetName() const noexcept;
		DCL_API const TEventSignature& GetSignature() const noexcept;
		DCL_API std::wstring_view GetDescription() const noexcept;
		DCL_API TEventBase& Get(TComponent& Component) const;

		std::string_view GetCompiledRead() const noexcept
		{
			return CompiledRead_;
		}

		TEventDescriptor WithCompiledRead(std::string Getter) &&
		{
			CompiledRead_ = std::move(Getter);
			return std::move(*this);
		}

		DCL_API TEventDescriptor WithCategory(TPropertyCategory Category) const;

		TPropertyCategory GetCategory() const noexcept
		{
			return Category_;
		}

	private:
		DCL_API TEventDescriptor(std::string_view Name, TEventSignature Signature, TAccessor Accessor, std::wstring_view Description = {});
		const std::string Name_;
		const TEventSignature Signature_;
		const TAccessor Accessor_;
		std::string CompiledRead_;
		const std::wstring Description_;
		TPropertyCategory Category_ = TPropertyCategory::Misc;
	};

	struct TPropertyGroupReplacement
	{
		std::string_view InheritedName;
		std::optional<std::string_view> ReplacementName; // nullopt explicitly removes a fully withheld group.
	};

	class TClassDescriptor
	{
	public:
		using TGraphValidator = void (*)(const TComponentGraphNode&, const TComponentGraphView&);
		using TOwnerValidator = void (*)(const TClassDescriptor&);
		using TCompositionValidator = void (*)(std::span<const TOwnedComponentValues>, const TComponentGraphView&);

		DCL_API TClassDescriptor(const TClassIdentity& Identity, const TClassDescriptor* Base, std::vector<TPropertyDescriptor> Properties,
			std::vector<TEventDescriptor> Events, TClassConstruction Construction, std::vector<TPropertyAssignment> Defaults = {},
			std::vector<TPropertyGroupDescriptor> Groups = {}, std::optional<TVisualCapabilities> Capabilities = {},
			TOwnerValidator OwnerValidator = nullptr, TCompositionValidator CompositionValidator = nullptr, TGraphValidator GraphValidator = nullptr,
			std::span<const std::string_view> WithheldInheritedProperties = {}, std::optional<TLayoutCapabilities> LayoutCapabilities = {},
			std::span<const TPropertyGroupReplacement> GroupReplacements = {}, std::string_view LogicalParentProperty = {},
			const TClassDescriptor* ChildProperties = nullptr);

		const TClassDescriptor* GetChildProperties() const noexcept
		{
			return ChildProperties_;
		}

		DCL_API TClassDescriptor(const TClassDescriptor& Child, const TClassDescriptor& Contributions);
		TClassDescriptor(const TClassDescriptor&) = delete;
		TClassDescriptor& operator=(const TClassDescriptor&) = delete;

		DCL_API std::string_view GetName() const noexcept;

		const TClassIdentity& GetIdentity() const noexcept
		{
			return Identity_;
		}

		DCL_API const TClassDescriptor* GetBase() const noexcept;
		DCL_API std::span<const TPropertyDescriptor> GetDeclaredProperties() const noexcept;
		DCL_API std::span<const TPropertyDescriptor* const> GetEffectiveProperties() const noexcept;

		std::span<const std::string> GetDeclaredWithheldInheritedProperties() const noexcept
		{
			return WithheldInheritedProperties_;
		}

		DCL_API std::span<const TEventDescriptor> GetDeclaredEvents() const noexcept;
		DCL_API const TPropertyDescriptor* FindProperty(std::string_view Name) const noexcept;
		DCL_API const TEventDescriptor* FindEvent(std::string_view Name) const noexcept;
		DCL_API bool IsA(const TClassDescriptor& Base) const noexcept;

		bool IsA(const TClassIdentity& Base) const noexcept
		{
			return Identity_.IsA(Base);
		}

		DCL_API std::span<const TPropertyAssignment> GetDeclaredDefaults() const noexcept;
		DCL_API const TPropertyValue* FindDefault(std::string_view Name) const noexcept;
		DCL_API std::span<const TPropertyGroupDescriptor> GetDeclaredGroups() const noexcept;

		std::span<const TPropertyGroupDescriptor* const> GetEffectiveGroups() const noexcept
		{
			return EffectiveGroups_;
		}

		DCL_API TVisualCapabilities GetVisualCapabilities() const noexcept;

		TLayoutCapabilities GetLayoutCapabilities() const noexcept
		{
			return LayoutCapabilities_;
		}

		std::string_view GetLogicalParentProperty() const noexcept
		{
			return LogicalParentProperty_;
		}

		bool CanConstruct() const noexcept
		{
			return Construction_ == TClassConstruction::Concrete;
		}

		DCL_API void ValidateOwner(const TClassDescriptor& Owner) const;
		DCL_API bool HasCompositionValidator() const noexcept;
		DCL_API bool HasGraphValidator() const noexcept;
		DCL_API bool HasBeforeOwnershipGroups() const noexcept;
		DCL_API void ValidateGraph(const TComponentGraphNode&, const TComponentGraphView&) const;
		DCL_API void ValidateComposition(std::span<const TOwnedComponentValues> Children, const TComponentGraphView&) const;
		DCL_API void ValidateVisualParent(const TClassDescriptor& Parent) const;
		DCL_API TPreparedPropertyValues PreparePersistentValues(std::span<const TPropertyAssignment> Supplied = {}) const;
		DCL_API TPreparedPropertyValues PreparePersistentPatch(
			std::span<const TPropertyAssignment> Current, std::span<const TPropertyAssignment> Patch) const;
		DCL_API TPreparedPropertyEdit PrepareEdit(TComponent& Target, std::span<const TPropertyAssignment> Patch) const;
		DCL_API TPropertyEditPreparation TryPrepareEdit(TComponent& Target, std::span<const TPropertyAssignment> Patch) const;

	private:
		friend class TClassRegistry;
		TPreparedPropertyValues PreparePersistentValuesCore(std::span<const TPropertyAssignment>, bool Classify) const;
		TPreparedPropertyValues PreparePersistentPatchCore(
			std::span<const TPropertyAssignment>, std::span<const TPropertyAssignment>, bool Classify) const;
		TPreparedPropertyValues PreparePersistentPatchValuesCore(
			const TPreparedPropertyValues&, std::span<const TPropertyAssignment>, bool Classify) const;
		friend struct Detail::TPreparedEditAccess;
		TPreparedPropertyEdit PrepareEditCore(TComponent&, std::span<const TPropertyAssignment>, bool Classify, bool RetainedDesign = false) const;
		const TClassIdentity& Identity_;
		const TClassDescriptor* const Base_;
		const std::vector<TPropertyDescriptor> Properties_;
		std::vector<const TPropertyDescriptor*> EffectiveProperties_ = std::vector<const TPropertyDescriptor*>(0);
		const std::vector<std::string> WithheldInheritedProperties_;
		const std::vector<TEventDescriptor> Events_;
		const TClassConstruction Construction_;
		std::vector<std::string> DefaultNames_;
		std::vector<TPropertyAssignment> Defaults_;
		const std::vector<TPropertyGroupDescriptor> Groups_;
		std::vector<const TPropertyGroupDescriptor*> EffectiveGroups_ = std::vector<const TPropertyGroupDescriptor*>(0);
		const TVisualCapabilities Capabilities_;
		const TLayoutCapabilities LayoutCapabilities_;
		const TOwnerValidator OwnerValidator_;
		const TCompositionValidator CompositionValidator_;
		const TGraphValidator GraphValidator_;
		const std::string LogicalParentProperty_;
		const TClassDescriptor* ChildProperties_ = nullptr;
		bool Contextual_ = false;
	};

	class TClassRegistry
	{
	public:
		TClassRegistry()
			: Classes_(0)
		{
		}

		DCL_API void Register(const TClassDescriptor& Descriptor, TComponentFactory Factory);

		std::size_t GetClassCount() const noexcept
		{
			return Classes_.size();
		}

		const TClassDescriptor& GetClass(std::size_t Index) const
		{
			return *Classes_.at(Index).Type;
		}

		DCL_API const TClassDescriptor* Find(std::string_view Name) const noexcept;
		DCL_API TComponentFactory GetFactory(const TClassDescriptor&) const noexcept;
		DCL_API bool CanCreate(std::string_view Name) const noexcept;
		DCL_API TComponentPtr<TComponent> Create(std::string_view Name, const TConstructionContext& Context) const;

	private:
		friend class TFormClassCatalog;
		friend struct Detail::TComponentPackageAccess;
		std::shared_ptr<const Detail::TComponentModules> Modules_;

		struct TEntry
		{
			const TClassDescriptor* Type;
			TComponentFactory Factory;
		};

		std::vector<TEntry> Classes_;
	};

	namespace Detail
	{

		struct TComponentAccess
		{
			template<class T, class U>
			static auto As(U* Object) -> std::conditional_t<std::is_const_v<U>, const T*, T*>
			{
				if (!Object || !Object->Class_().IsA(T::StaticIdentity()))
					return nullptr;
				// An inherited identity cannot distinguish a behavior subclass from its base or siblings.
				if constexpr (!std::same_as<T, typename T::TIdentityClass>)
				{
					if (Object->CppType_ != typeid(T))
						return nullptr;
				}
				return static_cast<std::conditional_t<std::is_const_v<U>, const T*, T*>>(Object);
			}

			template<class T>
			static T& Require(TComponent& Object)
			{
				if (auto* Typed = As<T>(&Object))
					return *Typed;
				throw std::bad_cast();
			}
		};

		template<class T, class U>
		decltype(auto) DescriptorReceiver(U& Component)
		{
			auto* Receiver = TComponentAccess::As<T>(&Component);
			if (!Receiver)
				throw std::invalid_argument("Descriptor receiver has an incompatible C++ type.");
			return *Receiver;
		}

		template<class V>
		constexpr TValueKind ValueKind()
		{
			if constexpr (std::same_as<V, std::string>)
			{
				return TValueKind::String;
			}
			else if constexpr (std::same_as<V, std::wstring>)
			{
				return TValueKind::Utf16String;
			}
			else if constexpr (std::same_as<V, TIndexSet>)
			{
				return TValueKind::IndexSet;
			}
			else if constexpr (std::same_as<V, TStringList>)
			{
				return TValueKind::Utf16StringList;
			}
			else if constexpr (std::same_as<V, TTrendSeries>)
			{
				return TValueKind::TrendSeries;
			}
			else if constexpr (std::same_as<V, TOptionalTrendReferenceLine>)
			{
				return TValueKind::TrendReferenceLine;
			}
			else if constexpr (std::same_as<V, TTrendScale>)
			{
				return TValueKind::TrendScale;
			}
			else if constexpr (std::same_as<V, TGestureDefinitions>)
			{
				return TValueKind::GestureDefinitions;
			}
			else if constexpr (std::same_as<V, TDataGridColumns>)
			{
				return TValueKind::DataGridColumns;
			}
			else if constexpr (std::same_as<V, THeaderSections>)
			{
				return TValueKind::HeaderSections;
			}
			else if constexpr (std::same_as<V, TValueItemProps>)
			{
				return TValueKind::ValueItemProps;
			}
			else if constexpr (std::same_as<V, TGridTracks>)
			{
				return TValueKind::GridTracks;
			}
			else if constexpr (std::same_as<V, TInsets>)
			{
				return TValueKind::Insets;
			}
			else if constexpr (std::same_as<V, TComboExItems>)
			{
				return TValueKind::ComboExItems;
			}
			else if constexpr (std::same_as<V, TImageCollection>)
			{
				return TValueKind::ImageCollection;
			}
			else if constexpr (std::same_as<V, TStatusBarPanelCollection>)
			{
				return TValueKind::StatusBarPanelCollection;
			}
			else if constexpr (std::same_as<V, TListColumnCollection>)
			{
				return TValueKind::ListColumnCollection;
			}
			else if constexpr (std::same_as<V, TListItemCollection>)
			{
				return TValueKind::ListItemCollection;
			}
			else if constexpr (std::same_as<V, TFileDialogFilterCollection>)
			{
				return TValueKind::FileDialogFilterCollection;
			}
			else if constexpr (std::same_as<V, TControlGeometry>)
			{
				return TValueKind::Geometry;
			}
			else if constexpr (std::same_as<V, TFontValue>)
			{
				return TValueKind::Font;
			}
			else if constexpr (std::same_as<V, TColorValue>)
			{
				return TValueKind::Color;
			}
			else if constexpr (std::same_as<V, TPenValue>)
			{
				return TValueKind::Pen;
			}
			else if constexpr (std::same_as<V, TBrushValue>)
			{
				return TValueKind::Brush;
			}
			else if constexpr (std::same_as<V, TCivilPropertyValue>)
			{
				return TValueKind::Civil;
			}
			else if constexpr (std::same_as<V, TControlScrollBarValue>)
			{
				return TValueKind::ScrollBar;
			}
			else if constexpr (std::same_as<V, TAccessibleText>)
			{
				return TValueKind::AccessibleText;
			}
			else if constexpr (std::same_as<V, TAccessibleRole>)
			{
				return TValueKind::AccessibleRole;
			}
			else if constexpr (std::same_as<V, TListGroupCollection>)
			{
				return TValueKind::ListGroupCollection;
			}
			else if constexpr (std::same_as<V, bool>)
			{
				return TValueKind::Boolean;
			}
			else if constexpr (std::same_as<V, std::int64_t>)
			{
				return TValueKind::Integer;
			}
			else
			{
				static_assert(std::same_as<V, TComponentRef<TComponent>>);
				return TValueKind::ComponentReference;
			}
		}

		template<class T>
		concept TMetadataInteger = std::same_as<T, signed char> || std::same_as<T, unsigned char> || std::same_as<T, short> ||
			std::same_as<T, unsigned short> || std::same_as<T, int> || std::same_as<T, unsigned int> || std::same_as<T, long> ||
			std::same_as<T, unsigned long> || std::same_as<T, long long> || std::same_as<T, unsigned long long>;

		template<class F>
		struct TIntegerSetterArgument
		{
			using Type = void;
		};

		template<class C, class A>
		struct TIntegerSetterArgument<void (C::*)(A)>
		{
			using Type = A;
		};

		template<class C, class A>
		struct TIntegerSetterArgument<void (C::*)(A) noexcept>
		{
			using Type = A;
		};

		template<class T, class V, auto Getter>
		constexpr bool IsReadableProperty()
		{
			if constexpr (!std::derived_from<T, TComponent> || !std::is_invocable_v<decltype(Getter), const T&>)
			{
				return false;
			}
			else if constexpr (std::same_as<V, std::int64_t>)
			{
				return TMetadataInteger<std::remove_cvref_t<std::invoke_result_t<decltype(Getter), const T&>>>;
			}
			else if constexpr (std::same_as<V, bool>)
			{
				return std::same_as<std::remove_cvref_t<std::invoke_result_t<decltype(Getter), const T&>>, bool>;
			}
			else if constexpr (std::same_as<V, std::wstring>)
			{
				using R = std::remove_cvref_t<std::invoke_result_t<decltype(Getter), const T&>>;
				return std::same_as<R, std::wstring> || std::same_as<R, std::wstring_view>;
			}
			else
			{
				return (std::same_as<V, std::string> || std::same_as<V, TComponentRef<TComponent>> || std::same_as<V, TIndexSet> ||
						   std::same_as<V, TStringList> || std::same_as<V, TComboExItems> || std::same_as<V, TImageCollection> ||
						   std::same_as<V, TStatusBarPanelCollection> || std::same_as<V, TListColumnCollection> ||
						   std::same_as<V, TListItemCollection> || std::same_as<V, TListGroupCollection> ||
						   std::same_as<V, TFileDialogFilterCollection> || std::same_as<V, TControlGeometry> || std::same_as<V, TFontValue> ||
						   std::same_as<V, TColorValue> || std::same_as<V, TAccessibleText> || std::same_as<V, TAccessibleRole> ||
						   std::same_as<V, TPenValue> || std::same_as<V, TBrushValue> || std::same_as<V, TControlScrollBarValue> ||
						   std::same_as<V, TTrendSeries> || std::same_as<V, TOptionalTrendReferenceLine> || std::same_as<V, TTrendScale> ||
						   std::same_as<V, TGestureDefinitions> || std::same_as<V, TDataGridColumns> || std::same_as<V, THeaderSections> ||
						   std::same_as<V, TValueItemProps> || std::same_as<V, TGridTracks> || std::same_as<V, TInsets>) &&
					std::is_constructible_v<V, std::invoke_result_t<decltype(Getter), const T&>>;
			}
		}

		template<class T, class V, auto Setter>
		constexpr bool IsWritableProperty()
		{
			if constexpr (std::same_as<V, std::int64_t>)
			{
				using TArgument = typename TIntegerSetterArgument<decltype(Setter)>::Type;
				using TInteger = std::remove_cvref_t<TArgument>;
				if constexpr (!TMetadataInteger<TInteger>)
				{
					return false;
				}
				else
				{
					return (std::same_as<TArgument, TInteger> || std::same_as<TArgument, const TInteger&>) &&
						std::is_invocable_v<decltype(Setter), T&, const TInteger&>;
				}
			}
			else if constexpr (std::same_as<V, bool> || std::same_as<V, std::wstring>)
			{
				using A = typename TIntegerSetterArgument<decltype(Setter)>::Type;
				return (std::same_as<A, V> || std::same_as<A, const V&> || (std::same_as<V, std::wstring> && std::same_as<A, std::wstring_view>)) &&
					std::is_invocable_v<decltype(Setter), T&, const V&>;
			}
			else
			{
				return std::is_invocable_v<decltype(Setter), T&, const V&>;
			}
		}

		template<TMetadataInteger Destination, TMetadataInteger Source>
		Destination CheckedIntegerCast(Source Value)
		{
			if (!std::in_range<Destination>(Value))
			{
				throw std::out_of_range("Integer property value is outside the destination integer range.");
			}
			return static_cast<Destination>(Value);
		}

		template<class T, class V, auto Getter, auto Setter>
		struct TPropertyAdapter
		{
			static void Validate(const TPropertyValue& Value)
			{
				if constexpr (std::same_as<V, std::int64_t> && Setter != nullptr)
				{
					using TInteger = std::remove_cvref_t<typename TIntegerSetterArgument<decltype(Setter)>::Type>;
					(void)CheckedIntegerCast<TInteger>(std::get<std::int64_t>(Value));
				}
			}

			static void ValidateReceiver(TComponent& Component)
			{
				(void)DescriptorReceiver<T>(Component);
			}

			static TPropertyValue Get(const TComponent& Component)
			{
				if constexpr (std::same_as<V, std::int64_t>)
				{
					return CheckedIntegerCast<std::int64_t>(std::invoke(Getter, DescriptorReceiver<T>(Component)));
				}
				else if constexpr (std::same_as<V, std::string> || std::same_as<V, std::wstring>)
				{
					using R = std::remove_cvref_t<std::invoke_result_t<decltype(Getter), const T&>>;
					if constexpr (std::same_as<R, V>)
					{
						const auto& Text = std::invoke(Getter, DescriptorReceiver<T>(Component));
						return TPropertyValue(std::in_place_type<V>, Text.data(), Text.size());
					}
					else
					{
						return TPropertyValue(std::in_place_type<V>, std::invoke(Getter, DescriptorReceiver<T>(Component)));
					}
				}
				else
				{
					return V(std::invoke(Getter, DescriptorReceiver<T>(Component)));
				}
			}

			static void Set(TComponent& Component, const TPropertyValue& Value)
			{
				auto& Receiver = DescriptorReceiver<T>(Component);
				if constexpr (std::same_as<V, std::int64_t>)
				{
					using TInteger = std::remove_cvref_t<typename TIntegerSetterArgument<decltype(Setter)>::Type>;
					const auto Converted = CheckedIntegerCast<TInteger>(std::get<std::int64_t>(Value));
					std::invoke(Setter, Receiver, Converted);
				}
				else
				{
					std::invoke(Setter, Receiver, std::get<V>(Value));
				}
			}
		};

	} // namespace Detail

	template<class T, auto Accessor>
		requires(std::derived_from<T, TComponent> && std::is_invocable_v<decltype(Accessor), T&> &&
			std::derived_from<std::remove_reference_t<std::invoke_result_t<decltype(Accessor), T&>>, TEventBase>)
	TEventDescriptor MakeEvent(std::string_view Name, std::wstring_view Description = {})
	{
		using Event = std::remove_reference_t<std::invoke_result_t<decltype(Accessor), T&>>;
		return { Name,
			[](TComponent& C) -> Event&
			{
				return std::invoke(Accessor, Detail::DescriptorReceiver<T>(C));
			},
			Description };
	}

	template<class T, class V, auto Getter, auto Setter>
		requires(Detail::IsReadableProperty<T, V, Getter>() && Detail::IsWritableProperty<T, V, Setter>())
	TPropertyDescriptor MakeProperty(std::string_view Name, const TClassIdentity* ReferenceType = nullptr,
		TPropertyRole Role = TPropertyRole::RuntimeOnly, TPropertyDescriptor::TValidator Validator = nullptr, std::wstring_view Description = {},
		std::span<const TPropertyChoice> Choices = {}, TPropertyWritePreparer WritePreparer = nullptr,
		TReferenceDeletion ReferenceDeletion = TReferenceDeletion::Refuse)
	{
		using TAdapter = Detail::TPropertyAdapter<T, V, Getter, Setter>;
		return { Name, Detail::ValueKind<V>(), &TAdapter::Get, &TAdapter::Set, ReferenceType, Role, Validator, &TAdapter::Validate,
			&TAdapter::ValidateReceiver, Description, Choices, TReferenceLoadPhase::References, nullptr, WritePreparer, {}, ReferenceDeletion };
	}

	template<class T, class V, auto Getter>
		requires(Detail::IsReadableProperty<T, V, Getter>())
	TPropertyDescriptor MakeReadOnlyProperty(std::string_view Name, const TClassIdentity* ReferenceType = nullptr,
		TPropertyRole Role = TPropertyRole::RuntimeOnly, TPropertyDescriptor::TValidator Validator = nullptr, std::wstring_view Description = {},
		std::span<const TPropertyChoice> Choices = {}, TReferenceDeletion ReferenceDeletion = TReferenceDeletion::Refuse)
	{
		using TAdapter = Detail::TPropertyAdapter<T, V, Getter, nullptr>;
		return { Name, Detail::ValueKind<V>(), &TAdapter::Get, nullptr, ReferenceType, Role, Validator, nullptr, &TAdapter::ValidateReceiver,
			Description, Choices, TReferenceLoadPhase::References, nullptr, nullptr, {}, ReferenceDeletion };
	}

} // namespace Dcl
