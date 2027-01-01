#include "trend_values.hpp"
#include <dcl/metadata.hpp>
#include <dcl/component_graph.hpp>
#include "layout_metadata.hpp"
#include "geometry_value.hpp"
#include "presentation_values.hpp"
#include "accessibility_access.hpp"
#include "prepared_edit_access.hpp"

#include <array>
#include <algorithm>

namespace Dcl
{
	namespace
	{

		TValueKind KindOf(const TPropertyValue& Value)
		{
			if (std::holds_alternative<std::string>(Value))
			{
				return TValueKind::String;
			}
			if (std::holds_alternative<std::int64_t>(Value))
			{
				return TValueKind::Integer;
			}
			if (std::holds_alternative<std::wstring>(Value))
			{
				return TValueKind::Utf16String;
			}
			if (std::holds_alternative<bool>(Value))
			{
				return TValueKind::Boolean;
			}
			if (std::holds_alternative<TIndexSet>(Value))
				return TValueKind::IndexSet;
			if (std::holds_alternative<TStringList>(Value))
				return TValueKind::Utf16StringList;
			if (std::holds_alternative<TImageCollection>(Value))
				return TValueKind::ImageCollection;
			if (std::holds_alternative<TStatusBarPanelCollection>(Value))
				return TValueKind::StatusBarPanelCollection;
			if (std::holds_alternative<TListColumnCollection>(Value))
				return TValueKind::ListColumnCollection;
			if (std::holds_alternative<TListItemCollection>(Value))
				return TValueKind::ListItemCollection;
			if (std::holds_alternative<TListGroupCollection>(Value))
				return TValueKind::ListGroupCollection;
			if (std::holds_alternative<TFileDialogFilterCollection>(Value))
				return TValueKind::FileDialogFilterCollection;
			if (std::holds_alternative<TControlGeometry>(Value))
				return TValueKind::Geometry;
			if (std::holds_alternative<TFontValue>(Value))
				return TValueKind::Font;
			if (std::holds_alternative<TColorValue>(Value))
				return TValueKind::Color;
			if (std::holds_alternative<TAccessibleText>(Value))
				return TValueKind::AccessibleText;
			if (std::holds_alternative<TAccessibleRole>(Value))
				return TValueKind::AccessibleRole;
			if (std::holds_alternative<TPenValue>(Value))
				return TValueKind::Pen;
			if (std::holds_alternative<TBrushValue>(Value))
				return TValueKind::Brush;
			if (std::holds_alternative<TControlScrollBarValue>(Value))
				return TValueKind::ScrollBar;
			if (std::holds_alternative<TTrendSeries>(Value))
				return TValueKind::TrendSeries;
			if (std::holds_alternative<TOptionalTrendReferenceLine>(Value))
				return TValueKind::TrendReferenceLine;
			if (std::holds_alternative<TTrendScale>(Value))
				return TValueKind::TrendScale;
			if (std::holds_alternative<TGestureDefinitions>(Value))
				return TValueKind::GestureDefinitions;
			if (std::holds_alternative<TDataGridColumns>(Value))
				return TValueKind::DataGridColumns;
			if (std::holds_alternative<THeaderSections>(Value))
				return TValueKind::HeaderSections;
			if (std::holds_alternative<TValueItemProps>(Value))
				return TValueKind::ValueItemProps;
			if (std::holds_alternative<TGridTracks>(Value))
				return TValueKind::GridTracks;
			if (std::holds_alternative<TInsets>(Value))
				return TValueKind::Insets;
			if (std::holds_alternative<TComboExItems>(Value))
				return TValueKind::ComboExItems;
			if (std::holds_alternative<TCivilPropertyValue>(Value))
				return TValueKind::Civil;
			return TValueKind::ComponentReference;
		}

		bool EqualChoice(const TPropertyValue& A, const TPropertyValue& B)
		{
			if (A.index() != B.index())
				return false;
			switch (A.index())
			{
				case 0:
					return std::get<std::string>(A) == std::get<std::string>(B);
				case 1:
					return std::get<std::wstring>(A) == std::get<std::wstring>(B);
				case 2:
					return std::get<std::int64_t>(A) == std::get<std::int64_t>(B);
				case 3:
					return std::get<bool>(A) == std::get<bool>(B);
				case 5:
					return std::get<TStringList>(A) == std::get<TStringList>(B);
				case 6:
					return std::get<TImageCollection>(A) == std::get<TImageCollection>(B);
				case 7:
					return std::get<TStatusBarPanelCollection>(A) == std::get<TStatusBarPanelCollection>(B);
				case 8:
					return std::get<TListColumnCollection>(A) == std::get<TListColumnCollection>(B);
				case 9:
					return std::get<TListItemCollection>(A) == std::get<TListItemCollection>(B);
				case 10:
					return std::get<TListGroupCollection>(A) == std::get<TListGroupCollection>(B);
				case 11:
					return std::get<TFileDialogFilterCollection>(A) == std::get<TFileDialogFilterCollection>(B);
				case 12:
					return std::get<TControlGeometry>(A) == std::get<TControlGeometry>(B);
				case 13:
					return std::get<TFontValue>(A) == std::get<TFontValue>(B);
				case 14:
					return std::get<TColorValue>(A) == std::get<TColorValue>(B);
				case 15:
					return std::get<TAccessibleText>(A) == std::get<TAccessibleText>(B);
				case 16:
					return std::get<TAccessibleRole>(A) == std::get<TAccessibleRole>(B);
				case 17:
					return std::get<TIndexSet>(A) == std::get<TIndexSet>(B);
				case 18:
					return std::get<TPenValue>(A) == std::get<TPenValue>(B);
				case 19:
					return std::get<TBrushValue>(A) == std::get<TBrushValue>(B);
				case 28:
					return std::get<TTrendSeries>(A) == std::get<TTrendSeries>(B);
				case 30:
					return std::get<TOptionalTrendReferenceLine>(A) == std::get<TOptionalTrendReferenceLine>(B);
				case 29:
					return std::get<TTrendScale>(A) == std::get<TTrendScale>(B);
				case 27:
					return std::get<TGestureDefinitions>(A) == std::get<TGestureDefinitions>(B);
				case 31:
					return std::get<TDataGridColumns>(A) == std::get<TDataGridColumns>(B);
				case 25:
					return std::get<THeaderSections>(A) == std::get<THeaderSections>(B);
				case 26:
					return std::get<TValueItemProps>(A) == std::get<TValueItemProps>(B);
				case 24:
					return std::get<TGridTracks>(A) == std::get<TGridTracks>(B);
				case 23:
					return std::get<TInsets>(A) == std::get<TInsets>(B);
				case 22:
					return std::get<TComboExItems>(A) == std::get<TComboExItems>(B);
				case 21:
					return std::get<TCivilPropertyValue>(A) == std::get<TCivilPropertyValue>(B);
				case 20:
					return std::get<TControlScrollBarValue>(A) == std::get<TControlScrollBarValue>(B);
				default:
					return false;
			}
		}

		void ValidatePresentation(std::wstring_view Text)
		{
			for (std::size_t I = 0; I < Text.size(); ++I)
			{
				const auto C = Text[I];
				if (!C)
					throw std::invalid_argument("Presentation text contains a null character.");
				if (C >= 0xd800 && C <= 0xdbff)
				{
					if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
						throw std::invalid_argument("Invalid presentation Unicode.");
				}
				else if (C >= 0xdc00 && C <= 0xdfff)
					throw std::invalid_argument("Invalid presentation Unicode.");
			}
		}

		TComponentRef<TComponent> ReadOwner(const TComponent& Component)
		{
			auto* Owner = Component.GetOwner();
			return Owner ? TComponentRef<TComponent>(*Owner) : TComponentRef<TComponent>{};
		}

		class TValidationRefused final : public std::exception
		{
		public:
			TPropertyValidationRefusal Result;

			TValidationRefused(std::string_view Property, std::string_view Group, const std::exception& E)
				: Result{ std::string(Property), std::string(Group), E.what(), std::current_exception() }
			{
			}
		};

		template<class F>
		void DeclaredValidation(bool Classify, std::string_view Property, std::string_view Group, F&& Call)
		{
			if (!Classify)
			{
				Call();
				return;
			}
			try
			{
				Call();
			}
			catch (const std::invalid_argument& E)
			{
				throw TValidationRefused(Property, Group, E);
			}
			catch (const std::out_of_range& E)
			{
				throw TValidationRefused(Property, Group, E);
			}
		}

	} // namespace

	TPropertyDescriptor::TPropertyDescriptor(std::string_view Name, TValueKind Kind, TGetter Getter, TSetter Setter,
		const TClassIdentity* ReferenceType, TPropertyRole Role, TValidator Validator, TValidator RangeValidator,
		TReceiverValidator ReceiverValidator, std::wstring_view Description, std::span<const TPropertyChoice> Choices,
		TReferenceLoadPhase ReferencePhase, TReferenceTypeResolver ReferenceTypeResolver, TPropertyWritePreparer WritePreparer,
		std::shared_ptr<const TPropertyPresentation> Presentation, TReferenceDeletion ReferenceDeletion)
		: Name_(Name)
		, Kind_(Kind)
		, Description_(Description)
		, Choices_(Choices.begin(), Choices.end())
		, Getter_(Getter)
		, Setter_(Setter)
		, ReferenceType_(ReferenceType)
		, ReferenceTypeResolver_(ReferenceTypeResolver)
		, Role_(Role)
		, ReferencePhase_(ReferencePhase)
		, ReferenceDeletion_(ReferenceDeletion)
		, Validator_(Validator)
		, RangeValidator_(RangeValidator)
		, ReceiverValidator_(ReceiverValidator)
		, WritePreparer_(WritePreparer)
		, Presentation_(std::move(Presentation))
	{
		if (ReferenceDeletion != TReferenceDeletion::Refuse && ReferenceDeletion != TReferenceDeletion::Clear)
			throw std::invalid_argument("Unknown reference deletion policy.");
		if (ReferenceDeletion == TReferenceDeletion::Clear &&
			(Kind != TValueKind::ComponentReference || Role != TPropertyRole::PersistentValue || !Setter))
			throw std::invalid_argument("Deletion clearing requires a writable persistent reference.");
		if (ReferencePhase != TReferenceLoadPhase::References && ReferencePhase != TReferenceLoadPhase::Attachments)
			throw std::invalid_argument("Unknown reference load phase.");
		if (ReferencePhase == TReferenceLoadPhase::Attachments &&
			(Kind != TValueKind::ComponentReference || Role != TPropertyRole::PersistentValue || !Setter))
			throw std::invalid_argument("Attachment phase requires a writable persistent reference.");
		if (Name.empty() || !Getter)
		{
			throw std::invalid_argument("A property requires a name and getter.");
		}
		if (ReferenceType && ReferenceTypeResolver)
			throw std::invalid_argument("Reference type pointer and resolver are mutually exclusive.");
		if ((ReferenceType || ReferenceTypeResolver) && Kind != TValueKind::ComponentReference)
		{
			throw std::invalid_argument("Only a reference property can specify a reference class.");
		}
		if (Role != TPropertyRole::Structural && Role != TPropertyRole::PersistentValue && Role != TPropertyRole::RuntimeOnly)
		{
			throw std::invalid_argument("Unknown property storage role.");
		}
		if (Role == TPropertyRole::PersistentValue && (!Setter || !ReceiverValidator))
		{
			throw std::invalid_argument("Persistent properties require a setter and receiver validation.");
		}
		if (WritePreparer && Role != TPropertyRole::PersistentValue)
			throw std::invalid_argument("Prepared writes require a writable persistent property.");
	}

	std::string_view TPropertyDescriptor::GetName() const noexcept
	{
		return Name_;
	}

	TPropertyPresentation::~TPropertyPresentation() = default;

	TPropertyDescriptor TPropertyDescriptor::WithPresentation(std::shared_ptr<const TPropertyPresentation> Presentation) const
	{
		auto Result = *this;
		Result.Presentation_ = std::move(Presentation);
		return Result;
	}

	TPropertyDescriptor TPropertyDescriptor::WithWireFormat(TPropertyWireFormat Format) const
	{
		if (((Format == TPropertyWireFormat::Number || Format == TPropertyWireFormat::Decimal) && Kind_ != TValueKind::Utf16String) ||
			(Format == TPropertyWireFormat::SingleImage && Kind_ != TValueKind::ImageCollection))
			throw std::invalid_argument("Wire format is incompatible with the property type.");
		auto Result = *this;
		Result.WireFormat_ = Format;
		return Result;
	}

	TPropertyDescriptor TPropertyDescriptor::WithReferenceLink(TReferenceLink Link) const
	{
		if (Kind_ != TValueKind::ComponentReference || Role_ != TPropertyRole::PersistentValue || !Setter_)
			throw std::invalid_argument("A reference link requires a writable persistent reference.");
		auto Result = *this;
		Result.ReferenceLink_ = Link;
		return Result;
	}

	TPropertyDescriptor TPropertyDescriptor::WithSetMembers(std::initializer_list<std::string_view> Names) const
	{
		if (Names.size() > 63)
			throw std::invalid_argument("Too many set members.");
		std::vector<TPropertySetMember> Members;
		for (auto Name : Names)
			Members.push_back({ std::string(Name), std::int64_t{ 1 } << Members.size() });
		return WithSetMembers(std::move(Members));
	}

	TPropertyDescriptor TPropertyDescriptor::WithTextLines(TTextLines Lines) const
	{
		if (Kind_ != TValueKind::String && Kind_ != TValueKind::Utf16String)
			throw std::invalid_argument("A text line rule requires a text property.");
		auto Result = *this;
		Result.TextLines_ = Lines;
		return Result;
	}

	TPropertyDescriptor TPropertyDescriptor::WithCategory(TPropertyCategory Category) const
	{
		auto Result = *this;
		Result.Category_ = Category;
		return Result;
	}

	std::wstring_view PropertyCategoryName(TPropertyCategory Category)
	{
		switch (Category)
		{
			case TPropertyCategory::Misc:
				return L"Misc";
			case TPropertyCategory::Accessibility:
				return L"Accessibility";
			case TPropertyCategory::Action:
				return L"Action";
			case TPropertyCategory::Appearance:
				return L"Appearance";
			case TPropertyCategory::Behavior:
				return L"Behavior";
			case TPropertyCategory::Data:
				return L"Data";
			case TPropertyCategory::Design:
				return L"Design";
			case TPropertyCategory::DragDrop:
				return L"Drag Drop";
			case TPropertyCategory::Focus:
				return L"Focus";
			case TPropertyCategory::Key:
				return L"Key";
			case TPropertyCategory::Layout:
				return L"Layout";
			case TPropertyCategory::Mouse:
				return L"Mouse";
		}
		throw std::invalid_argument("Unknown property category.");
	}

	TPropertyDescriptor TPropertyDescriptor::WithSetMembers(std::vector<TPropertySetMember> Members) const
	{
		if ((Kind_ != TValueKind::Integer && Kind_ != TValueKind::Utf16StringList) || Members.empty())
			throw std::invalid_argument("A named set requires an integer or string-list property and its members.");
		std::int64_t Used = 0;
		for (auto It = Members.begin(); It != Members.end(); ++It)
		{
			if (It->Bit <= 0 || (It->Bit & (It->Bit - 1)) || (Used & It->Bit) || It->Name.empty() ||
				std::any_of(Members.begin(), It,
					[&](const auto& M)
					{
						return M.Name == It->Name;
					}))
				throw std::invalid_argument("Set members require distinct names and single bits.");
			Used |= It->Bit;
		}
		auto Result = *this;
		Result.SetMembers_ = std::move(Members);
		return Result;
	}

	TValueKind TPropertyDescriptor::GetKind() const noexcept
	{
		return Kind_;
	}

	std::wstring_view TPropertyDescriptor::GetDescription() const noexcept
	{
		return Description_;
	}

	std::span<const TPropertyChoice> TPropertyDescriptor::GetChoices() const noexcept
	{
		return Choices_;
	}

	bool TPropertyDescriptor::IsReadOnly() const noexcept
	{
		return Setter_ == nullptr;
	}

	TPropertyRole TPropertyDescriptor::GetRole() const noexcept
	{
		return Role_;
	}

	const TClassIdentity* TPropertyDescriptor::GetReferenceType() const
	{
		return ReferenceTypeResolver_ ? &ReferenceTypeResolver_() : ReferenceType_;
	}

	void TPropertyDescriptor::Validate(const TPropertyValue& Value) const
	{
		if (KindOf(Value) != Kind_)
		{
			throw std::invalid_argument("Property value kind does not match its descriptor.");
		}
		if (Kind_ == TValueKind::Integer && !SetMembers_.empty())
		{
			auto Unknown = std::get<std::int64_t>(Value);
			for (const auto& Member : SetMembers_)
				Unknown &= ~Member.Bit;
			if (Unknown)
				throw std::invalid_argument("Set value contains an undeclared bit.");
		}
		if (TextLines_ == TTextLines::Single)
		{
			const bool Broken = Kind_ == TValueKind::String ? std::get<std::string>(Value).find_first_of("\r\n") != std::string::npos
															: std::get<std::wstring>(Value).find_first_of(L"\r\n") != std::wstring::npos;
			if (Broken)
				throw std::invalid_argument("This text must be a single line.");
		}
		if (Kind_ == TValueKind::Geometry)
			Detail::ValidateControlGeometryValue(std::get<TControlGeometry>(Value));
		if (Kind_ == TValueKind::Font)
			Detail::ValidateFontValue(std::get<TFontValue>(Value));
		if (Kind_ == TValueKind::Color)
			Detail::ValidateColorValue(std::get<TColorValue>(Value));
		if (Kind_ == TValueKind::Pen)
			Detail::ValidatePenValue(std::get<TPenValue>(Value));
		if (Kind_ == TValueKind::Brush)
			Detail::ValidateBrushValue(std::get<TBrushValue>(Value));
		if (Kind_ == TValueKind::TrendSeries)
			Detail::ValidateTrendSeries(std::get<TTrendSeries>(Value));
		if (Kind_ == TValueKind::TrendReferenceLine)
			Detail::ValidateTrendReferenceLine(std::get<TOptionalTrendReferenceLine>(Value));
		if (Kind_ == TValueKind::TrendScale)
			Detail::ValidateTrendScale(std::get<TTrendScale>(Value));
		if (Kind_ == TValueKind::GestureDefinitions)
			ValidateGestureDefinitions(std::get<TGestureDefinitions>(Value));
		if (Kind_ == TValueKind::DataGridColumns)
			ValidateDataGridColumns(std::get<TDataGridColumns>(Value));
		if (Kind_ == TValueKind::HeaderSections)
			ValidateHeaderSections(std::get<THeaderSections>(Value));
		if (Kind_ == TValueKind::ValueItemProps)
			ValidateValueItemProps(std::get<TValueItemProps>(Value));
		if (Kind_ == TValueKind::GridTracks)
			ValidateGridTracks(std::get<TGridTracks>(Value));
		if (Kind_ == TValueKind::Insets)
			ValidateInsets(std::get<TInsets>(Value));
		if (Kind_ == TValueKind::ScrollBar)
			Detail::ValidateControlScrollBarValue(std::get<TControlScrollBarValue>(Value));
		if (Kind_ == TValueKind::AccessibleText)
			Detail::ValidateAccessibleText(std::get<TAccessibleText>(Value));
		if (Kind_ == TValueKind::AccessibleRole)
			(void)Detail::AccessibleRoleName(std::get<TAccessibleRole>(Value));
		if (Kind_ == TValueKind::Utf16StringList)
			for (const auto& Text : std::get<TStringList>(Value).GetValues())
			{
				for (std::size_t I = 0; I < Text.size(); ++I)
				{
					const auto C = Text[I];
					if (C >= 0xd800 && C <= 0xdbff)
					{
						if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
							throw std::invalid_argument("String-list Unicode is invalid.");
					}
					else if (C >= 0xdc00 && C <= 0xdfff)
						throw std::invalid_argument("String-list Unicode is invalid.");
				}
			}
		if (!Choices_.empty() &&
			std::none_of(Choices_.begin(), Choices_.end(),
				[&](const auto& C)
				{
					return EqualChoice(C.Value, Value);
				}))
		{
			throw std::invalid_argument("Property value is outside its enumeration choices.");
		}
		if (RangeValidator_)
		{
			RangeValidator_(Value);
		}
		if (Validator_)
		{
			Validator_(Value);
		}
	}

	void TPropertyDescriptor::ValidateReferenceType(const TClassDescriptor& Type) const
	{
		const auto* Reference = GetReferenceType();
		if (Kind_ != TValueKind::ComponentReference || (Reference && !Type.IsA(*Reference)))
		{
			throw std::invalid_argument("Property reference has an incompatible class.");
		}
	}

	TPropertyValue TPropertyDescriptor::Get(const TComponent& Component) const
	{
		Component.GetContext().CheckThread();
		auto Value = Getter_(Component);
		if (KindOf(Value) != Kind_)
		{
			throw std::logic_error("Property getter returned a different registered value kind.");
		}
		return Value;
	}

	void TPropertyDescriptor::ValidateAssignment(TComponent& Component, const TPropertyValue& Value) const
	{
		Component.CheckMutable();
		if (!Setter_)
		{
			throw std::logic_error("Property is read-only.");
		}
		Validate(Value);
		if (ReceiverValidator_)
		{
			ReceiverValidator_(Component);
		}
		if (Kind_ == TValueKind::ComponentReference)
		{
			const auto& Reference = std::get<TComponentRef<TComponent>>(Value);
			const auto* Target = Reference.Get();
			if (Reference.GetIdentity() != 0 && !Target)
			{
				throw std::invalid_argument("Property reference is expired or incomplete.");
			}
			if (Target)
			{
				Component.CheckRelationship(*Target);
				if (const auto* Type = GetReferenceType(); Type && !Target->GetClassIdentity().IsA(*Type))
				{
					throw std::invalid_argument("Property reference has incompatible class.");
				}
				Component.CheckRelationship(*Target);
			}
		}
		Component.CheckMutable();
	}

	void TPropertyDescriptor::Set(TComponent& Component, const TPropertyValue& Value) const
	{
		TDispatchScope Assignment(Component.GetContext());
		ValidateAssignment(Component, Value);
		Setter_(Component, Value);
	}

	TPropertyGroupDescriptor::TPropertyGroupDescriptor(std::string_view Name, std::span<const std::string_view> Members, TValidator Validator,
		TApply Apply, TReceiverValidator ReceiverValidator, TPatch Patch, TPropertyGroupLoadPhase Phase, TPropertyWritePreparer WritePreparer)
		: Name_(Name)
		, Members_(Members.begin(), Members.end())
		, Validator_(Validator)
		, Apply_(Apply)
		, ReceiverValidator_(ReceiverValidator)
		, Patch_(Patch)
		, Phase_(Phase)
		, WritePreparer_(WritePreparer)
	{
		if (Phase != TPropertyGroupLoadPhase::Ordinary && Phase != TPropertyGroupLoadPhase::BeforeOwnership &&
			Phase != TPropertyGroupLoadPhase::AfterScalars)
			throw std::invalid_argument("Unknown property group load phase.");
		if (Name.empty() || Members.empty() || !Validator || !Apply || !ReceiverValidator)
		{
			throw std::invalid_argument("A property group requires members and typed operations.");
		}
	}

	std::string_view TPropertyGroupDescriptor::GetName() const noexcept
	{
		return Name_;
	}

	std::span<const std::string> TPropertyGroupDescriptor::GetMembers() const noexcept
	{
		return Members_;
	}

	void TPropertyGroupDescriptor::Validate(std::span<const TPropertyValue> Values) const
	{
		if (Values.size() != Members_.size())
		{
			throw std::invalid_argument("Property group value count does not match its members.");
		}
		Validator_(Values);
	}

	void TPropertyGroupDescriptor::PreparePatch(
		std::span<const TPropertyValue> Current, std::span<TPropertyValue> Candidate, std::span<const std::string_view> Supplied) const
	{
		if (Current.size() != Members_.size() || Candidate.size() != Members_.size())
			throw std::invalid_argument("Property group patch count does not match.");
		if (Patch_)
			Patch_(Current, Candidate, Supplied);
	}

	std::span<const TPropertyAssignment> TClassDescriptor::GetDeclaredDefaults() const noexcept
	{
		return Defaults_;
	}

	std::span<const TPropertyGroupDescriptor> TClassDescriptor::GetDeclaredGroups() const noexcept
	{
		return Groups_;
	}

	TVisualCapabilities TClassDescriptor::GetVisualCapabilities() const noexcept
	{
		return Capabilities_;
	}

	void TClassDescriptor::ValidateOwner(const TClassDescriptor& Owner) const
	{
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type->OwnerValidator_)
				Type->OwnerValidator_(Owner);
	}

	bool TClassDescriptor::HasGraphValidator() const noexcept
	{
		if (LayoutCapabilities_.AlignMask)
			return true;
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type->GraphValidator_)
				return true;
		return false;
	}

	bool TClassDescriptor::HasBeforeOwnershipGroups() const noexcept
	{
		for (const auto* Group : EffectiveGroups_)
			if (Group->GetLoadPhase() == TPropertyGroupLoadPhase::BeforeOwnership)
				return true;
		return false;
	}

	TComponentGraphUnavailable::TComponentGraphUnavailable(std::string_view Id, std::string_view Class, std::string_view Rule)
		: Id_(Id)
		, Class_(Class)
		, Rule_(Rule)
	{
	}

	const TClassDescriptor& TComponentClassAvailability::RequireClass(std::string_view Rule) const
	{
		if (!Type_)
			throw TComponentGraphUnavailable(Id, Class_, Rule);
		return *Type_;
	}

	void TClassDescriptor::ValidateGraph(const TComponentGraphNode& Node, const TComponentGraphView& View) const
	{
		View.CheckRule(
			[&]
			{
				Detail::ValidateLayoutGraph(Node, View);
			});
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type->GraphValidator_)
				View.CheckRule(
					[&]
					{
						Type->GraphValidator_(Node, View);
					});
	}

	bool TClassDescriptor::HasCompositionValidator() const noexcept
	{
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type->CompositionValidator_)
				return true;
		return false;
	}

	void TClassDescriptor::ValidateComposition(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& View) const
	{
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type->CompositionValidator_)
				View.CheckRule(
					[&]
					{
						Type->CompositionValidator_(Children, View);
					});
	}

	void TClassDescriptor::ValidateVisualParent(const TClassDescriptor& Parent) const
	{
		const auto Target = Parent.GetVisualCapabilities();
		if (!Capabilities_.Visual || Capabilities_.TopLevelOnly || !Target.Visual || !Target.AcceptsChildren)
		{
			throw std::invalid_argument("Class capabilities reject this visual parent.");
		}
	}

	const TPropertyValue* TClassDescriptor::FindDefault(std::string_view Name) const noexcept
	{
		if (!FindProperty(Name))
			return nullptr;
		for (const auto& Default : Defaults_)
		{
			if (Default.Name == Name)
			{
				return &Default.Value;
			}
		}
		return Base_ ? Base_->FindDefault(Name) : nullptr;
	}

	struct TPreparedPropertyValues::TStorage
	{
		// Copy leaves into reserved final slots. Debug strings and vectors can
		// allocate in their noexcept default/move constructors.
		struct TGroup
		{
			const TPropertyGroupDescriptor* Descriptor = nullptr;
			std::vector<TPropertyValue> Values;

			TGroup()
				: Values(0)
			{
			}

			explicit TGroup(const TPropertyGroupDescriptor& Group)
				: Descriptor(&Group)
				, Values(0)
			{
				Values.reserve(Group.GetMembers().size());
			}
		};

		const TClassDescriptor* Type;
		std::vector<TPropertyAssignment> Values;
		std::vector<const TPropertyDescriptor*> Properties;
		std::vector<TGroup> Groups;

		TStorage(const TClassDescriptor& Class, std::size_t Count, std::size_t GroupCount)
			: Type(&Class)
			, Values(0)
			, Properties(Count)
			, Groups(0)
		{
			Values.reserve(Count);
			Groups.reserve(GroupCount);
		}
	};

	TPreparedPropertyValues::TPreparedPropertyValues(const TClassDescriptor& Type, std::size_t Count, std::size_t GroupCount)
		: Storage_(std::make_unique<TStorage>(Type, Count, GroupCount))
	{
	}

	TPreparedPropertyValues::~TPreparedPropertyValues() = default;
	TPreparedPropertyValues::TPreparedPropertyValues(TPreparedPropertyValues&&) noexcept = default;
	TPreparedPropertyValues& TPreparedPropertyValues::operator=(TPreparedPropertyValues&&) noexcept = default;

	TPreparedPropertyValues::TPreparedPropertyValues(const TPreparedPropertyValues& Other)
		: Storage_(Other.Storage_ ? std::make_unique<TStorage>(*Other.Storage_) : nullptr)
	{
	}

	TPreparedPropertyValues& TPreparedPropertyValues::operator=(const TPreparedPropertyValues& Other)
	{
		auto Replacement = Other.Storage_ ? std::make_unique<TStorage>(*Other.Storage_) : nullptr;
		Storage_.swap(Replacement);
		return *this;
	}

	TPreparedPropertyValues TClassDescriptor::PreparePersistentValues(std::span<const TPropertyAssignment> Supplied) const
	{
		return PreparePersistentValuesCore(Supplied, false);
	}

	TPreparedPropertyValues TClassDescriptor::PreparePersistentValuesCore(std::span<const TPropertyAssignment> Supplied, bool Classify) const
	{
		const auto Count = std::count_if(EffectiveProperties_.begin(), EffectiveProperties_.end(),
			[](const auto* P)
			{
				return P->GetRole() == TPropertyRole::PersistentValue;
			});
		const auto GroupCount = EffectiveGroups_.size();
		TPreparedPropertyValues Result(*this, static_cast<std::size_t>(Count), GroupCount);
		std::size_t Position = 0;
		for (const auto* Property : EffectiveProperties_)
			if (Property->GetRole() == TPropertyRole::PersistentValue)
				Result.Storage_->Properties[Position++] = Property;
		std::sort(Result.Storage_->Properties.begin(), Result.Storage_->Properties.end(),
			[](const auto* A, const auto* B)
			{
				return A->GetName() < B->GetName();
			});
		for (std::size_t Index = 0; Index < Supplied.size(); ++Index)
		{
			const auto& Input = Supplied[Index];
			const auto* Property = FindProperty(Input.Name);
			if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
			{
				throw std::invalid_argument("Scalar input requires known writable persistent properties.");
			}
			for (std::size_t Previous = 0; Previous < Index; ++Previous)
			{
				if (Supplied[Previous].Name == Input.Name)
				{
					throw std::invalid_argument("Duplicate supplied property value.");
				}
			}
			DeclaredValidation(Classify, Property->GetName(), {},
				[&]
				{
					Property->Validate(Input.Value);
				});
		}
		for (const auto* Property : Result.Storage_->Properties)
		{
			const auto* Default = FindDefault(Property->GetName());
			if (!Default)
			{
				throw std::invalid_argument("Persistent property has no declared default.");
			}
			DeclaredValidation(Classify, Property->GetName(), {},
				[&]
				{
					Property->Validate(*Default);
				});
			const TPropertyValue* Value = Default;
			for (const auto& Input : Supplied)
			{
				if (Input.Name == Property->GetName())
				{
					Value = &Input.Value;
					break;
				}
			}
			if (Property->GetKind() == TValueKind::Geometry)
				DeclaredValidation(Classify, Property->GetName(), {},
					[&]
					{
						Detail::ValidateControlGeometryShape(std::get<TControlGeometry>(*Value), std::get<TControlGeometry>(*Default));
					});
			Result.Storage_->Values.emplace_back(Property->GetName(), *Value);
		}
		for (const auto* Group : EffectiveGroups_)
		{
			auto& Prepared = Result.Storage_->Groups.emplace_back(*Group);
			for (const auto& Member : Group->GetMembers())
				Prepared.Values.emplace_back(Result.Get(Member));
			DeclaredValidation(Classify, {}, Group->GetName(),
				[&]
				{
					Group->Validate(Prepared.Values);
				});
		}
		return Result;
	}

	std::span<const TPropertyAssignment> TPreparedPropertyValues::GetValues() const noexcept
	{
		return Storage_ ? std::span<const TPropertyAssignment>(Storage_->Values) : std::span<const TPropertyAssignment>{};
	}

	TPreparedPropertyValues TClassDescriptor::PreparePersistentPatch(
		std::span<const TPropertyAssignment> Current, std::span<const TPropertyAssignment> Patch) const
	{
		return PreparePersistentPatchCore(Current, Patch, false);
	}

	TPreparedPropertyValues TClassDescriptor::PreparePersistentPatchCore(
		std::span<const TPropertyAssignment> Current, std::span<const TPropertyAssignment> Patch, bool Classify) const
	{
		const auto Before = PreparePersistentValuesCore(Current, Classify);
		return PreparePersistentPatchValuesCore(Before, Patch, Classify);
	}

	TPreparedPropertyValues TClassDescriptor::PreparePersistentPatchValuesCore(
		const TPreparedPropertyValues& Before, std::span<const TPropertyAssignment> Patch, bool Classify) const
	{
		std::vector<TPropertyAssignment> Merged(Before.GetValues().begin(), Before.GetValues().end());
		for (std::size_t I = 0; I < Patch.size(); ++I)
		{
			const auto* Property = FindProperty(Patch[I].Name);
			if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
				throw std::invalid_argument("Patch requires a writable persistent property.");
			for (std::size_t J = 0; J < I; ++J)
				if (Patch[I].Name == Patch[J].Name)
					throw std::invalid_argument("Duplicate patch key.");
			DeclaredValidation(Classify, Property->GetName(), {},
				[&]
				{
					Property->Validate(Patch[I].Value);
				});
			for (auto& Value : Merged)
				if (Value.Name == Patch[I].Name)
				{
					Value.Value = Patch[I].Value;
					break;
				}
		}
		for (const auto* Descriptor : EffectiveGroups_)
		{
			const auto& Group = *Descriptor;
			std::vector<TPropertyValue> Old(0), Candidate(0);
			std::vector<std::string_view> Names(0);
			Old.reserve(Group.GetMembers().size());
			Candidate.reserve(Group.GetMembers().size());
			Names.reserve(Patch.size());
			for (const auto& Member : Group.GetMembers())
			{
				Old.emplace_back(Before.Get(Member));
				for (const auto& Value : Merged)
					if (Value.Name == Member)
					{
						Candidate.emplace_back(Value.Value);
						break;
					}
				for (const auto& Value : Patch)
					if (Value.Name == Member)
						Names.emplace_back(Member);
			}
			DeclaredValidation(Classify, {}, Group.GetName(),
				[&]
				{
					Group.PreparePatch(Old, Candidate, Names);
				});
			for (std::size_t I = 0; I < Group.GetMembers().size(); ++I)
				for (auto& Value : Merged)
					if (Value.Name == Group.GetMembers()[I])
					{
						Value.Value = Candidate[I];
						break;
					}
		}
		return PreparePersistentValuesCore(Merged, Classify);
	}

#include "property_write.inc"

	const TPropertyValue& TPreparedPropertyValues::Get(std::string_view Name) const
	{
		if (!Storage_)
		{
			throw std::logic_error("Prepared values were moved.");
		}
		for (const auto& Value : Storage_->Values)
		{
			if (Value.Name == Name)
			{
				return Value.Value;
			}
		}
		throw std::invalid_argument("Unknown prepared property name.");
	}

	void TPreparedPropertyValues::Apply(TComponent& Component, TPreparedApplyPhase Phase) const
	{
		TDispatchScope Application(Component.GetContext());
		Component.CheckMutable();
		if (!Storage_)
		{
			throw std::logic_error("Prepared values were moved.");
		}
		if (!Component.GetClassIdentity().IsA(Storage_->Type->GetIdentity()))
		{
			throw std::invalid_argument("Prepared values require a compatible class descriptor.");
		}
		Component.CheckMutable();
		if (Phase != TPreparedApplyPhase::All && Phase != TPreparedApplyPhase::BeforeOwnership && Phase != TPreparedApplyPhase::Scalars)
			throw std::invalid_argument("Unknown prepared application phase.");
		const auto SelectedGroup = [&](const auto& Group)
		{
			return Phase == TPreparedApplyPhase::All ||
				(Phase == TPreparedApplyPhase::BeforeOwnership) == (Group.Descriptor->GetLoadPhase() == TPropertyGroupLoadPhase::BeforeOwnership);
		};
		const auto SelectedProperty = [&](const TPropertyDescriptor& Property)
		{
			if (Phase == TPreparedApplyPhase::All)
				return true;
			for (const auto& Group : Storage_->Groups)
			{
				const auto Members = Group.Descriptor->GetMembers();
				if (std::find(Members.begin(), Members.end(), Property.GetName()) != Members.end())
					return SelectedGroup(Group);
			}
			return Phase == TPreparedApplyPhase::Scalars && Property.GetKind() != TValueKind::ComponentReference;
		};
		for (std::size_t Index = 0; Index < Storage_->Properties.size(); ++Index)
		{
			if (!SelectedProperty(*Storage_->Properties[Index]))
				continue;
			Storage_->Properties[Index]->ValidateAssignment(Component, Storage_->Values[Index].Value);
		}
		for (const auto& Group : Storage_->Groups)
		{
			if (!SelectedGroup(Group))
				continue;
			if (Phase == TPreparedApplyPhase::Scalars)
				for (const auto& Name : Group.Descriptor->GetMembers())
					if (Storage_->Type->FindProperty(Name)->GetKind() == TValueKind::ComponentReference)
						throw std::invalid_argument("Reference groups require resolved application.");
			Group.Descriptor->ReceiverValidator_(Component);
			Group.Descriptor->Validate(Group.Values);
		}
		Component.CheckMutable();
		Detail::TAccessiblePublicationBatch Accessibility(Component.GetContext());
		const auto ApplyGroups = [&](bool AfterScalars)
		{
			for (const auto& Group : Storage_->Groups)
			{
				if (SelectedGroup(Group) && (Group.Descriptor->GetLoadPhase() == TPropertyGroupLoadPhase::AfterScalars) == AfterScalars)
				{
					Group.Descriptor->Apply_(Component, Group.Values);
					Component.CheckMutable();
				}
			}
		};
		ApplyGroups(false);
		for (std::size_t Index = 0; Index < Storage_->Properties.size(); ++Index)
		{
			if (!SelectedProperty(*Storage_->Properties[Index]))
				continue;
			bool Grouped = false;
			for (const auto& Group : Storage_->Groups)
			{
				const auto Members = Group.Descriptor->GetMembers();
				if (std::find(Members.begin(), Members.end(), Storage_->Properties[Index]->GetName()) != Members.end())
				{
					Grouped = true;
					break;
				}
			}
			if (!Grouped)
			{
				Storage_->Properties[Index]->Set(Component, Storage_->Values[Index].Value);
				Component.CheckMutable();
			}
		}
		ApplyGroups(true);
	}

	TEventDescriptor::TEventDescriptor(std::string_view Name, TEventSignature Signature, TAccessor Accessor, std::wstring_view Description)
		: Name_(Name)
		, Signature_(std::move(Signature))
		, Accessor_(Accessor)
		, Description_(Description)
	{
		if (Name.empty() || !Accessor)
		{
			throw std::invalid_argument("An event descriptor requires a name and accessor.");
		}
	}

	std::string_view TEventDescriptor::GetName() const noexcept
	{
		return Name_;
	}

	TEventDescriptor TEventDescriptor::WithCategory(TPropertyCategory Category) const
	{
		auto Result = *this;
		Result.Category_ = Category;
		return Result;
	}

	std::wstring_view TEventDescriptor::GetDescription() const noexcept
	{
		return Description_;
	}

	const TEventSignature& TEventDescriptor::GetSignature() const noexcept
	{
		return Signature_;
	}

	TEventBase& TEventDescriptor::Get(TComponent& Component) const
	{
		Component.GetContext().CheckThread();
		return Accessor_(Component);
	}

	TClassIdentity::TClassIdentity(std::string_view Name, const TClassIdentity* Base)
		: TClassIdentity(Name, Base, Base ? Base->GetTraits() : TClassTraits{})
	{
	}

	TClassIdentity::TClassIdentity(std::string_view Name, const TClassIdentity* Base, TClassTraits Traits)
		: Name_(Name)
		, Base_(Base)
		, Traits_(std::move(Traits))
	{
		if (Name.empty())
			throw std::invalid_argument("A class identity requires a name.");
	}

	void TClassIdentity::ValidateVisualParent(const TClassIdentity& Parent) const
	{
		if (!Traits_.Visual.Visual || Traits_.Visual.TopLevelOnly || !Parent.Traits_.Visual.Visual || !Parent.Traits_.Visual.AcceptsChildren)
			throw std::invalid_argument("Class capabilities reject this visual parent.");
	}

	bool TClassIdentity::IsA(const TClassIdentity& Base) const noexcept
	{
		for (auto* Type = this; Type; Type = Type->Base_)
			if (Type == &Base)
				return true;
		return false;
	}

	TClassDescriptor::TClassDescriptor(const TClassIdentity& Identity, const TClassDescriptor* Base, std::vector<TPropertyDescriptor> Properties,
		std::vector<TEventDescriptor> Events, TClassConstruction Construction, std::vector<TPropertyAssignment> Defaults,
		std::vector<TPropertyGroupDescriptor> Groups, std::optional<TVisualCapabilities> Capabilities, TOwnerValidator OwnerValidator,
		TCompositionValidator CompositionValidator, TGraphValidator GraphValidator, std::span<const std::string_view> WithheldInheritedProperties,
		std::optional<TLayoutCapabilities> LayoutCapabilities, std::span<const TPropertyGroupReplacement> GroupReplacements,
		std::string_view LogicalParentProperty, const TClassDescriptor* ChildProperties)
		: Identity_(Identity)
		, Base_(Base)
		, Properties_(std::move(Properties))
		, WithheldInheritedProperties_(WithheldInheritedProperties.begin(), WithheldInheritedProperties.end())
		, Events_(std::move(Events))
		, Construction_(Construction)
		, Defaults_(std::move(Defaults))
		, Groups_(std::move(Groups))
		, Capabilities_(Capabilities.value_or(Base ? Base->GetVisualCapabilities() : TVisualCapabilities{}))
		, LayoutCapabilities_(LayoutCapabilities.value_or(Base ? Base->GetLayoutCapabilities() : TLayoutCapabilities{}))
		, OwnerValidator_(OwnerValidator)
		, CompositionValidator_(CompositionValidator)
		, GraphValidator_(GraphValidator)
		, LogicalParentProperty_(LogicalParentProperty.empty() && Base ? Base->GetLogicalParentProperty() : LogicalParentProperty)
		, ChildProperties_(ChildProperties ? ChildProperties
				  : Base                   ? Base->GetChildProperties()
										   : nullptr)
	{
		DefaultNames_.reserve(Defaults_.size());
		for (const auto& Value : Defaults_)
			DefaultNames_.emplace_back(Value.Name);
		for (std::size_t I = 0; I < Defaults_.size(); ++I)
			Defaults_[I].Name = DefaultNames_[I];
		if (Identity.GetBase() != (Base ? &Base->GetIdentity() : nullptr))
			throw std::invalid_argument("Class metadata requires its identity's exact base metadata.");
		if (Base)
			EffectiveProperties_.assign(Base->GetEffectiveProperties().begin(), Base->GetEffectiveProperties().end());
		for (std::size_t I = 0; I < WithheldInheritedProperties_.size(); ++I)
		{
			const auto Key = WithheldInheritedProperties_[I];
			if (!Base || !Base->FindProperty(Key))
				throw std::invalid_argument("Withholding requires an available inherited property.");
			if (std::find(WithheldInheritedProperties_.begin(), WithheldInheritedProperties_.begin() + I, Key) !=
				WithheldInheritedProperties_.begin() + I)
				throw std::invalid_argument("Duplicate withheld inherited property.");
			std::erase_if(EffectiveProperties_,
				[&](const auto* P)
				{
					return P->GetName() == Key;
				});
		}
		for (const auto& Property : Properties_)
			EffectiveProperties_.push_back(&Property);
		if (!LogicalParentProperty.empty() && Base && !Base->GetLogicalParentProperty().empty())
			throw std::invalid_argument("An inherited logical parent relationship cannot be redeclared.");
		if (!LogicalParentProperty_.empty())
		{
			const auto* Property = FindProperty(LogicalParentProperty_);
			if (!Property || Property->GetKind() != TValueKind::ComponentReference || Property->GetRole() != TPropertyRole::PersistentValue ||
				Property->IsReadOnly())
				throw std::invalid_argument("Logical parent requires an effective mutable persistent reference property.");
		}
		for (std::size_t Index = 0; Index < Properties_.size(); ++Index)
		{
			const auto& Property = Properties_[Index];
			ValidatePresentation(Property.GetDescription());
			const auto Choices = Property.GetChoices();
			for (std::size_t I = 0; I < Choices.size(); ++I)
			{
				if (Choices[I].Label.empty() || Choices[I].WireName.empty() || KindOf(Choices[I].Value) != Property.GetKind() ||
					Property.GetKind() == TValueKind::ComponentReference ||
					(Property.GetKind() == TValueKind::IndexSet || Property.GetKind() == TValueKind::Utf16StringList ||
						Property.GetKind() == TValueKind::ImageCollection || Property.GetKind() == TValueKind::StatusBarPanelCollection ||
						Property.GetKind() == TValueKind::ListColumnCollection || Property.GetKind() == TValueKind::ListItemCollection ||
						Property.GetKind() == TValueKind::ListGroupCollection || Property.GetKind() == TValueKind::FileDialogFilterCollection ||
						Property.GetKind() == TValueKind::Geometry || Property.GetKind() == TValueKind::Font ||
						Property.GetKind() == TValueKind::Color || Property.GetKind() == TValueKind::AccessibleText ||
						Property.GetKind() == TValueKind::Pen || Property.GetKind() == TValueKind::Brush ||
						Property.GetKind() == TValueKind::Insets || Property.GetKind() == TValueKind::ScrollBar ||
						Property.GetKind() == TValueKind::Civil || Property.GetKind() == TValueKind::TrendSeries ||
						Property.GetKind() == TValueKind::TrendReferenceLine || Property.GetKind() == TValueKind::TrendScale ||
						Property.GetKind() == TValueKind::GestureDefinitions || Property.GetKind() == TValueKind::DataGridColumns ||
						Property.GetKind() == TValueKind::HeaderSections || Property.GetKind() == TValueKind::ValueItemProps ||
						Property.GetKind() == TValueKind::GridTracks || Property.GetKind() == TValueKind::ComboExItems))
					throw std::invalid_argument("Invalid property enumeration choice.");
				ValidatePresentation(Choices[I].Label);
				ValidatePresentation(Choices[I].WireName);
				if (Choices[I].Label.find_first_of(L"\r\n") != std::wstring_view::npos)
					throw std::invalid_argument("Enumeration labels require single-line native text.");
				Property.Validate(Choices[I].Value);
				for (std::size_t J = 0; J < I; ++J)
					if (EqualChoice(Choices[I].Value, Choices[J].Value) || Choices[I].Label == Choices[J].Label ||
						Choices[I].WireName == Choices[J].WireName)
						throw std::invalid_argument("Duplicate property enumeration choice.");
			}
			const auto PropertyName = Properties_[Index].GetName();
			for (auto* Declaring = Base; Declaring; Declaring = Declaring->Base_)
				for (const auto& Inherited : Declaring->Properties_)
					if (Inherited.GetName() == PropertyName)
						throw std::invalid_argument("A property cannot redeclare an inherited name.");
			for (std::size_t Previous = 0; Previous < Index; ++Previous)
			{
				if (Properties_[Previous].GetName() == PropertyName)
				{
					throw std::invalid_argument("Duplicate property name in a class descriptor.");
				}
			}
		}
		for (std::size_t Index = 0; Index < Events_.size(); ++Index)
		{
			ValidatePresentation(Events_[Index].GetDescription());
			const auto EventName = Events_[Index].GetName();
			if (Base && Base->FindEvent(EventName))
			{
				throw std::invalid_argument("An event cannot redeclare an inherited name.");
			}
			for (std::size_t Previous = 0; Previous < Index; ++Previous)
			{
				if (Events_[Previous].GetName() == EventName)
				{
					throw std::invalid_argument("Duplicate event name in a class descriptor.");
				}
			}
		}
		if ((Capabilities_.Windowless && (!Capabilities_.Visual || Capabilities_.AcceptsChildren || Capabilities_.TopLevelOnly)) ||
			(Base && Base->GetVisualCapabilities().Windowless && !Capabilities_.Windowless) ||
			(!Capabilities_.Visual && (Capabilities_.AcceptsChildren || Capabilities_.TopLevelOnly)) ||
			(Base && Base->GetVisualCapabilities().Visual && !Capabilities_.Visual) ||
			(Base && Base->GetVisualCapabilities().TopLevelOnly && !Capabilities_.TopLevelOnly))
		{
			throw std::invalid_argument("Invalid visual class capabilities.");
		}
		const auto Layout = LayoutCapabilities_;
		if ((Layout.AlignMask & ~63U) || (Layout.SupportsOrder && !Layout.AlignMask) ||
			((!Capabilities_.Visual || Capabilities_.TopLevelOnly) && (Layout.AlignMask || Layout.SupportsOrder)) ||
			(!Capabilities_.Visual && (Layout.SupportsMinWidth || Layout.SupportsMinHeight)))
			throw std::invalid_argument("Invalid layout class capabilities.");
		for (const auto& Requirement : std::array{ std::pair{ "Align", Layout.AlignMask != 0 }, std::pair{ "LayoutOrder", Layout.SupportsOrder },
				 std::pair{ "MinWidth", Layout.SupportsMinWidth }, std::pair{ "MinHeight", Layout.SupportsMinHeight } })
		{
			const auto* Property = FindProperty(Requirement.first);
			if (Requirement.second)
			{
				if (!Property || Property->GetRole() != TPropertyRole::PersistentValue || Property->GetKind() != TValueKind::Integer ||
					Property->IsReadOnly())
					throw std::invalid_argument("Layout capability requires writable persistent integer properties.");
			}
			else if (Capabilities_.Visual && Property && Property->GetRole() == TPropertyRole::PersistentValue)
				throw std::invalid_argument("Persistent layout property requires its class capability.");
		}
		if (Layout.AlignMask)
		{
			const auto* Property = FindProperty("Align");
			unsigned Mask = 0;
			for (const auto& Choice : Property->GetChoices())
			{
				const auto Value = std::get<std::int64_t>(Choice.Value);
				if (Value < 0 || Value > 5)
					throw std::invalid_argument("Invalid layout alignment choice.");
				Mask |= 1U << Value;
			}
			if (Mask != Layout.AlignMask)
				throw std::invalid_argument("Layout alignment choices differ from the capability.");
		}
		for (std::size_t Index = 0; Index < Defaults_.size(); ++Index)
		{
			const auto& Default = Defaults_[Index];
			const auto* Property = FindProperty(Default.Name);
			if (!Property || Property->GetRole() != TPropertyRole::PersistentValue)
			{
				throw std::invalid_argument("Defaults_ require known persistent properties.");
			}
			for (std::size_t Previous = 0; Previous < Index; ++Previous)
			{
				if (Defaults_[Previous].Name == Default.Name)
				{
					throw std::invalid_argument("Duplicate property default.");
				}
			}
			Property->Validate(Default.Value);
			if (const auto* Reference = std::get_if<TComponentRef<TComponent>>(&Default.Value); Reference && Reference->GetIdentity() != 0)
			{
				throw std::invalid_argument("Reference defaults must be empty.");
			}
		}
		for (const auto& Group : Groups_)
			EffectiveGroups_.push_back(&Group);
		const auto Inherited = Base_ ? Base_->GetEffectiveGroups() : std::span<const TPropertyGroupDescriptor* const>{};
		for (std::size_t I = 0; I < GroupReplacements.size(); ++I)
		{
			const auto& R = GroupReplacements[I];
			const auto From = std::find_if(Inherited.begin(), Inherited.end(),
				[&](const auto* G)
				{
					return G->GetName() == R.InheritedName;
				});
			if (From == Inherited.end())
				throw std::invalid_argument("Group replacement requires an available inherited group.");
			if (R.ReplacementName && R.ReplacementName->empty())
				throw std::invalid_argument("An empty group replacement name is invalid.");
			const auto To = std::find_if(Groups_.begin(), Groups_.end(),
				[&](const auto& G)
				{
					return R.ReplacementName && G.GetName() == *R.ReplacementName;
				});
			if (R.ReplacementName && To == Groups_.end())
				throw std::invalid_argument("Group replacement requires an own group.");
			if (!R.ReplacementName &&
				std::any_of(Groups_.begin(), Groups_.end(),
					[&](const auto& G)
					{
						return G.GetName() == R.InheritedName;
					}))
				throw std::invalid_argument("Group removal cannot declare an own group with the removed name.");
			for (std::size_t J = 0; J < I; ++J)
				if (GroupReplacements[J].InheritedName == R.InheritedName ||
					(R.ReplacementName && GroupReplacements[J].ReplacementName == R.ReplacementName))
					throw std::invalid_argument("Duplicate property group replacement.");
			const auto BaseMembers = (*From)->GetMembers();
			const bool AllAvailable = std::ranges::all_of(BaseMembers,
				[&](const auto& Name)
				{
					return FindProperty(Name) != nullptr;
				});
			if (AllAvailable && R.ReplacementName)
			{
				const auto Members = To->GetMembers();
				if (Members.size() <= BaseMembers.size() || !std::ranges::equal(BaseMembers, Members.first(BaseMembers.size())))
					throw std::invalid_argument("A group extension must retain the ordered base members and append new members.");
				for (const auto& Name : Members.subspan(BaseMembers.size()))
				{
					const auto* Property = FindProperty(Name);
					if (!Property || Base_->FindProperty(Name) || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
						throw std::invalid_argument("A group extension must append writable persistent properties declared by this class.");
				}
				continue;
			}
			std::size_t Remaining = 0;
			bool Removed = false;
			for (const auto& MemberName : (*From)->GetMembers())
			{
				if (!FindProperty(MemberName))
				{
					Removed = true;
					continue;
				}
				++Remaining;
				if (R.ReplacementName && std::count(To->GetMembers().begin(), To->GetMembers().end(), MemberName) != 1)
					throw std::invalid_argument("Replacement must retain exactly the available inherited group members.");
			}
			if (!Removed || (R.ReplacementName ? To->GetMembers().size() != Remaining : Remaining != 0))
				throw std::invalid_argument("Group replacement requires actual withholding and exact remaining membership.");
		}
		for (const auto* Group : Inherited)
			if (std::none_of(GroupReplacements.begin(), GroupReplacements.end(),
					[&](const auto& R)
					{
						return R.InheritedName == Group->GetName();
					}))
				EffectiveGroups_.push_back(Group);
		for (std::size_t I = 0; I < EffectiveGroups_.size(); ++I)
		{
			const auto& Group = *EffectiveGroups_[I];
			for (const auto& Member : Group.GetMembers())
			{
				const auto* Property = FindProperty(Member);
				if (!Property || Property->GetRole() != TPropertyRole::PersistentValue ||
					std::count(Group.GetMembers().begin(), Group.GetMembers().end(), Member) != 1)
					throw std::invalid_argument("Unknown, nonpersistent or duplicate group member.");
				if (Group.GetLoadPhase() == TPropertyGroupLoadPhase::BeforeOwnership && Property->GetKind() == TValueKind::ComponentReference)
					throw std::invalid_argument("BeforeOwnership group cannot contain references.");
			}
			for (std::size_t J = 0; J < I; ++J)
			{
				const auto& Other = *EffectiveGroups_[J];
				if (Group.GetName() == Other.GetName())
					throw std::invalid_argument("Duplicate or shadowed property group.");
				for (const auto& Member : Group.GetMembers())
					if (std::find(Other.GetMembers().begin(), Other.GetMembers().end(), Member) != Other.GetMembers().end())
						throw std::invalid_argument("Overlapping property group members.");
			}
		}
		const bool CompleteDefaults = std::all_of(EffectiveProperties_.begin(), EffectiveProperties_.end(),
			[&](const auto* P)
			{
				return P->GetRole() != TPropertyRole::PersistentValue || FindDefault(P->GetName());
			});
		if (CanConstruct() || CompleteDefaults)
		{
			(void)PreparePersistentValues();
		}
	}

	TClassDescriptor::TClassDescriptor(const TClassDescriptor& Child, const TClassDescriptor& Contributions)
		: Identity_(Child.Identity_)
		, Base_(&Child)
		, EffectiveProperties_(Child.EffectiveProperties_)
		, Construction_(Child.Construction_)
		, Defaults_(Contributions.Defaults_)
		, EffectiveGroups_(Child.EffectiveGroups_)
		, Capabilities_(Child.Capabilities_)
		, LayoutCapabilities_(Child.LayoutCapabilities_)
		, OwnerValidator_(nullptr)
		, CompositionValidator_(nullptr)
		, GraphValidator_(nullptr)
		, LogicalParentProperty_(Child.LogicalParentProperty_)
		, ChildProperties_(Child.ChildProperties_)
		, Contextual_(true)
	{
		for (const auto* Property : Contributions.GetEffectiveProperties())
		{
			if (FindProperty(Property->GetName()))
				throw std::invalid_argument("A parent-contributed property conflicts with a child property.");
			EffectiveProperties_.push_back(Property);
		}
		for (const auto* Group : Contributions.GetEffectiveGroups())
			EffectiveGroups_.push_back(Group);
	}

	std::string_view TClassDescriptor::GetName() const noexcept
	{
		return Identity_.GetName();
	}

	const TClassDescriptor* TClassDescriptor::GetBase() const noexcept
	{
		return Base_;
	}

	std::span<const TPropertyDescriptor> TClassDescriptor::GetDeclaredProperties() const noexcept
	{
		return Properties_;
	}

	std::span<const TPropertyDescriptor* const> TClassDescriptor::GetEffectiveProperties() const noexcept
	{
		return EffectiveProperties_;
	}

	std::span<const TEventDescriptor> TClassDescriptor::GetDeclaredEvents() const noexcept
	{
		return Events_;
	}

	const TPropertyDescriptor* TClassDescriptor::FindProperty(std::string_view Name) const noexcept
	{
		for (const auto* Property : EffectiveProperties_)
			if (Property->GetName() == Name)
				return Property;
		return nullptr;
	}

	bool TClassDescriptor::IsA(const TClassDescriptor& Base) const noexcept
	{
		return Identity_.IsA(Base.Identity_);
	}

	const TEventDescriptor* TClassDescriptor::FindEvent(std::string_view Name) const noexcept
	{
		for (const auto& Event : Events_)
		{
			if (Event.GetName() == Name)
			{
				return &Event;
			}
		}
		return Base_ ? Base_->FindEvent(Name) : nullptr;
	}

	void TClassRegistry::Register(const TClassDescriptor& Descriptor, TComponentFactory Factory)
	{
		if (Find(Descriptor.GetName()))
		{
			throw std::invalid_argument("A class identifier is already registered.");
		}
		if (Descriptor.GetBase() && Find(Descriptor.GetBase()->GetName()) != Descriptor.GetBase())
		{
			throw std::invalid_argument("Register the exact base descriptor before the derived class.");
		}
		if (Factory && !Descriptor.CanConstruct())
			throw std::invalid_argument("An abstract class cannot register a construction factory.");
		Classes_.push_back({ &Descriptor, Factory });
	}

	const TClassDescriptor* TClassRegistry::Find(std::string_view Name) const noexcept
	{
		for (const auto& Entry : Classes_)
		{
			if (Entry.Type->GetName() == Name)
			{
				return Entry.Type;
			}
		}
		return nullptr;
	}

	TComponentFactory TClassRegistry::GetFactory(const TClassDescriptor& Type) const noexcept
	{
		for (const auto& Entry : Classes_)
			if (Entry.Type == &Type)
				return Entry.Factory;
		return nullptr;
	}

	bool TClassRegistry::CanCreate(std::string_view Name) const noexcept
	{
		const auto* Type = Find(Name);
		return Type && GetFactory(*Type);
	}

	TComponentPtr<TComponent> TClassRegistry::Create(std::string_view Name, const TConstructionContext& Context) const
	{
		Detail::TConstructionScope Construction(Context);
		const auto* Descriptor = Find(Name);
		if (!Descriptor)
		{
			throw std::invalid_argument("Unknown component class.");
		}
		const auto Factory = GetFactory(*Descriptor);
		if (!Factory)
		{
			throw std::logic_error("Class has no construction factory.");
		}
		return Detail::CheckFactoryResult(Factory(Context), Descriptor->GetIdentity(), Context);
	}

	TComponentPtr<TComponent> Detail::CheckFactoryResult(
		TComponentPtr<TComponent> Result, const TClassIdentity& Expected, const TConstructionContext& Context)
	{
		Context.GetUiContext().CheckThread();
		if (!Result)
		{
			throw std::logic_error("Class factory returned no component.");
		}
		if (Result->GetOwner())
		{
			// The owner is the deletion authority; this returned pointer is an alias.
			(void)Result.release();
			throw std::logic_error("Class factory returned an already-owned component.");
		}
		const TComponentRef<TComponent> Lifetime(*Result);
		if (!Result->IsConstructionComplete() || !Result->GetConstructionContext().Matches(Context))
		{
			throw std::logic_error("Class factory result has incompatible construction identity.");
		}
		const TClassIdentity* Actual = nullptr;
		std::exception_ptr Error;
		{
			TDispatchScope Validation(Result->GetContext());
			try
			{
				Actual = &Result->GetClassIdentity();
			}
			catch (...)
			{
				Error = std::current_exception();
			}
		}
		// Lookup callbacks and cleanup from this scope finish before publication.
		// The incoming pointer may now be a retired or owner-held alias.
		auto* Component = Lifetime.Get();
		const bool Owned = Component && Component->GetOwner();
		if (!Component || Owned)
		{
			(void)Result.release();
		}
		if (Error)
		{
			std::rethrow_exception(Error);
		}
		if (!Component)
		{
			throw std::logic_error("Class factory result was disposed during descriptor lookup.");
		}
		if (Owned)
		{
			throw std::logic_error("Class factory result acquired ownership during descriptor lookup.");
		}
		if (Actual != &Expected || !Component->IsConstructionComplete() || !Component->GetConstructionContext().Matches(Context))
		{
			throw std::logic_error("Class factory did not return an unowned instance of its descriptor.");
		}
		return Result;
	}

	const Dcl::TClassIdentity& TComponent::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TComponent", nullptr);
		return Identity;
	}

	const TClassDescriptor& TComponent::StaticClass()
	{
		static const Dcl::TClassDescriptor Descriptor = []
		{
			const std::array Properties{ MakeProperty<TComponent, std::string, &TComponent::GetName, &TComponent::SetName>(
											 "Name", nullptr, TPropertyRole::Structural,
											 [](const TPropertyValue& Value)
											 {
												 TComponent::ValidateName(std::get<std::string>(Value));
											 },
											 L"The component name, unique within its owner.")
											 .WithCategory(TPropertyCategory::Design),
				MakeReadOnlyProperty<TComponent, TComponentRef<TComponent>, &ReadOwner>(
					"Owner", nullptr, TPropertyRole::Structural, nullptr, L"The component that owns this component.")
					.WithCategory(TPropertyCategory::Design) };

			return TClassDescriptor(
				StaticIdentity(), nullptr, std::vector(Properties.begin(), Properties.end()), {}, Dcl::TClassConstruction::Concrete);
		}();
		return Descriptor;
	}

	const TClassIdentity& TComponent::GetClassIdentity() const
	{
		return StaticIdentity();
	}

} // namespace Dcl
