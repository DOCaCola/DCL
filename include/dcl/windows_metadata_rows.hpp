#pragma once
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_list_data_dialog.hpp>

namespace Dcl
{
	// References are explicit adapter tokens. Document IDs never masquerade as live references.
	struct TMetadataReferenceValue
	{
		std::wstring Label, Token;
		std::vector<TMetadataChoice> Choices;
		bool operator==(const TMetadataReferenceValue&) const = default;
	};

	using TMetadataValue = std::variant<std::string, std::wstring, std::int64_t, bool, TMetadataReferenceValue, TStringList, TImageCollection,
		TStatusBarPanelCollection, TListColumnCollection, TListItemCollection, TListGroupCollection, TFileDialogFilterCollection, TControlGeometry,
		TFontValue, TColorValue, TAccessibleText, TAccessibleRole, TIndexSet, TPenValue, TBrushValue, TControlScrollBarValue, TCivilPropertyValue,
		TComboExItems, TInsets, TGridTracks, THeaderSections, TValueItemProps, TGestureDefinitions, TTrendSeries, TTrendScale,
		TOptionalTrendReferenceLine, TDataGridColumns>;
	DCL_API TMetadataValue MetadataValue(const TPropertyValue& NonReference);
	DCL_API std::wstring MetadataValueText(const TMetadataValue&);
	DCL_API std::wstring MetadataDisplayText(std::wstring_view);
	enum class TMetadataContextStepKind
	{
		Owner,
		Reference
	};

	struct TMetadataContextStep
	{
		TMetadataContextStepKind Kind;
		std::string Property;
	};

	class TMetadataPresentationSource
	{
	public:
		DCL_API virtual ~TMetadataPresentationSource();
		virtual const TClassDescriptor& GetType() const = 0;
		virtual TMetadataValue Read(std::string_view Property) const = 0;
		// A missing/unknown link returns no source. No descriptor or live reference is fabricated.
		virtual std::unique_ptr<TMetadataPresentationSource> Follow(const TMetadataContextStep&) const = 0;
	};

	// One editable member of a record value. Rows show members as child rows of
	// the record row; each member edit replaces the whole record.
	struct TMetadataRecordMember
	{
		std::string Key;
		std::wstring Label, Description;
		TMetadataValue Value;
		std::vector<TMetadataChoice> Choices;
		bool operator==(const TMetadataRecordMember&) const = default;
	};

	struct TMetadataIntegerRange
	{
		int Min, Max, Step = 1;
		bool operator==(const TMetadataIntegerRange&) const = default;
	};

	struct TMetadataEditorContext
	{
		std::optional<TMetadataIntegerRange> IntegerRange;
		bool Hidden = false, SingleSelection = false;
		std::string Name;
		std::wstring DisplayName;
		std::wstring Description, ReadOnlyReason;
		std::optional<std::wstring> DisplayValue;
		std::optional<TPropertyEditorKind> Editor;
		std::optional<std::vector<TMetadataChoice>> Choices;
		std::optional<TPropertyDialogValue> DialogValue;
		std::optional<TImageListDialogOptions> ImageOptions;
		std::optional<TCivilEditorLimits> CivilLimits;
		std::optional<TFontEditorDialogOptions> FontOptions;
		std::optional<TColorEditorDialogOptions> ColorOptions;
		std::optional<TListDataEditorKind> ListKind;
		std::wstring ImageSourceToken;
		std::array<std::wstring, 2> ListImageSourceTokens;
		bool RemapImageSource = false;
		std::vector<TMetadataRecordMember> Members;
	};

	struct TMetadataPropertyAssignment
	{
		std::string Name;
		TPropertyValue Value;
	};

	struct TMetadataPatchResult
	{
		std::vector<TMetadataPropertyAssignment> Values;
		std::wstring Error;
		std::optional<TImageListEditValue> ImageRemap;
	};

	struct TMetadataTextResult
	{
		std::optional<TMetadataValue> Value;
		std::wstring Error;
	};

	class TMetadataPropertyProvider : public TPropertyPresentation
	{
	public:
		DCL_API ~TMetadataPropertyProvider() override;

		const TMetadataPropertyProvider* GetMetadataProvider() const noexcept final
		{
			return this;
		}

		// The parent chain can continue through this property when its value is ParentColor.
		virtual bool SupportsParentColor() const noexcept
		{
			return false;
		}

		DCL_API TMetadataEditorContext Prepare(const TMetadataPresentationSource&, const TPropertyDescriptor&) const;
		DCL_API TMetadataPatchResult Convert(const TPropertyDescriptor&, const TPropertyDialogValue&) const;
		// Replaces one declared member of Record. A refused value returns Error text.
		DCL_API TMetadataTextResult WithMember(
			const TPropertyDescriptor&, const TMetadataValue& Record, std::string_view Member, const TMetadataValue& Value) const;

	protected:
		virtual TMetadataEditorContext DoPrepare(const TMetadataPresentationSource&, const TPropertyDescriptor&) const = 0;
		virtual TMetadataPatchResult DoConvert(const TPropertyDescriptor&, const TPropertyDialogValue&) const = 0;
		// Providers that declare record members in their editor context override this.
		DCL_API virtual TMetadataTextResult DoWithMember(
			const TPropertyDescriptor&, const TMetadataValue& Record, std::string_view Member, const TMetadataValue& Value) const;
	};

	struct TMetadataPropertySnapshot
	{
		const TPropertyDescriptor* Property;
		TMetadataValue Value;
		TMetadataEditorContext Context;
		std::wstring ReadOnlyReason;
	};

	struct TMetadataObjectSnapshot
	{
		const TClassDescriptor* Type;
		std::vector<TMetadataPropertySnapshot> Properties;
	};
	enum class TMetadataRowPolicy
	{
		Runtime,
		Document
	};
	DCL_API TMetadataObjectSnapshot CaptureMetadataRows(const TMetadataPresentationSource&, TMetadataRowPolicy = TMetadataRowPolicy::Runtime);

	struct TMetadataRowOptions
	{
		enum class TReferenceChoices
		{
			Prepared,
			OnDemand
		};
		TMetadataRowPolicy Policy = TMetadataRowPolicy::Runtime;
		bool Groups = true;
		TReferenceChoices ReferenceChoices = TReferenceChoices::Prepared;
	};

	class TMetadataRowPlan
	{
	public:
		const TPropertyGridRow& GetRow() const noexcept
		{
			return Row_;
		}

		const TPropertyDescriptor* GetProperty() const noexcept
		{
			return Property_;
		}

		const TMetadataEditorContext& GetContext() const noexcept
		{
			return Context_;
		}

		bool IsRecordMember() const noexcept
		{
			return !MemberKey_.empty();
		}

	private:
		friend class TMetadataRows;
		TPropertyGridRow Row_;
		const TPropertyDescriptor* Property_ = nullptr;
		TMetadataEditorContext Context_;
		std::string GeometryField_;
		std::vector<TControlGeometry> Geometries_;
		std::string MemberKey_;
		std::vector<TMetadataValue> Records_;
		std::wstring LineBreak_;
	};

	class TMetadataRows
	{
	public:
		DCL_API TMetadataRows(std::span<const TMetadataObjectSnapshot>, TMetadataRowOptions = {});

		std::span<const TMetadataRowPlan> GetRows() const noexcept
		{
			return Rows_;
		}

		DCL_API const TMetadataRowPlan* Find(std::string_view Key) const noexcept;
		// Compound fields clone the selected object's captured value. Pass the
		// snapshot index when applying one field across a multiple selection.
		DCL_API TMetadataTextResult Convert(std::string_view Key, std::wstring_view Text, std::span<const TMetadataChoice> Choices,
			std::optional<std::size_t> Choice = {}, std::size_t ObjectIndex = 0) const;
		DCL_API TMetadataPatchResult ConvertDialog(std::string_view Key, const TPropertyDialogValue&, std::size_t ObjectIndex = 0) const;

	private:
		std::vector<TMetadataRowPlan> Rows_;
	};

	// Stock metadata declares its coupled field names and navigation here. Packages
	// can provide their own implementation of TMetadataPropertyProvider.
	enum class TStockPropertyPresentation
	{
		ImageCollection,
		ImageProfile,
		ImageIndex,
		ListColumns,
		ListItems,
		ListGroups,
		ListSpacing,
		ListSpacingHeight,
		ListSelectedKey,
		ListFocusedKey,
		FileFilters,
		StringList,
		StatusBarPanels,
		Geometry,
		Font,
		Color,
		AccessibleText,
		Pen,
		Brush,
		Picture,
		ScrollBar,
		Civil,
		ComboExItems,
		Insets,
		GridTracks,
		GridCells,
		DataGridRows,
		DataGridColumns,
		HeaderSections,
		ValueItemProps,
		GestureDefinitions,
		TrendSeries,
		TrendScale,
		TrendReferenceLine,
		NamedSet
	};
	DCL_API std::shared_ptr<const TPropertyPresentation> StockPropertyPresentation(TStockPropertyPresentation);
}
