#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_custom.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_list_data_dialog.hpp>
#include <vector>
#include <array>

namespace Dcl
{
	namespace Detail
	{
		struct TPropertyGridState;
		struct TPreparedGridRows;
		struct TGridEditLease;
		struct TPropertyGridAccessibilityAccess;
		struct TPropertyGridChoicesAccess;
	}
	enum class TPropertyEditorKind
	{
		Text,
		Choice,
		Parent,
		Dialog,
		Reference
	};
	enum class TPropertyAcceptCause
	{
		Enter,
		Focus,
		Navigation,
		Choice,
		Explicit
	};
	// Categorized groups top-level rows under collapsible category rows; it and
	// Alphabetical sort the top-level rows by name. Unsorted keeps the given order.
	enum class TPropertySort
	{
		Categorized,
		Alphabetical,
		Unsorted
	};
	// A small picture drawn before the value text.
	enum class TPropertyPreview
	{
		None,
		Color,
		Image
	};

	enum class TPropertyGridPresentation
	{
		Default,
		CheckBox,
		Slider,
		Buttons
	};

	enum class TPropertyGridPath
	{
		None,
		File,
		Folder
	};

	enum class TPropertyGridButtonGlyph
	{
		None,
		Bold,
		Italic,
		Underline,
		Strikeout
	};

	struct TPropertyGridButton
	{
		std::wstring Caption;
		std::optional<TImageAsset> Image;
		// A nonzero single bit toggles that flag in the row's decimal value.
		std::int64_t Bit = 0;
		std::wstring Hint;
		// A glyph replaces the visible caption. The caption or hint still names the button.
		TPropertyGridButtonGlyph Glyph = TPropertyGridButtonGlyph::None;
		bool operator==(const TPropertyGridButton&) const = default;
	};

	struct TPropertyGridButtonClick
	{
		std::string Key;
		std::size_t Index;
	};

	template<>
	struct TEventCppType<TPropertyGridButtonClick>
	{
		static constexpr std::string_view Name = "Dcl::TPropertyGridButtonClick", Header = "dcl/windows_property_grid.hpp";
	};

	struct TPropertyGridRowImage
	{
		std::string_view Key;
		std::wstring_view Category;
		std::string_view PropertyName;
		int ImageIndex = -1;
	};

	template<>
	struct TEventCppType<TPropertyGridRowImage>
	{
		static constexpr std::string_view Name = "Dcl::TPropertyGridRowImage", Header = "dcl/windows_property_grid.hpp";
	};

	struct TPropertyChoicePreview
	{
		TColorValue Color = TParentColor{};
		std::optional<TImageAsset> Image;
		bool operator==(const TPropertyChoicePreview&) const = default;
	};

	struct TPropertyGridRow
	{
		std::string Key = "", Parent = "";
		std::wstring Name = L"", Description = L"", Value = L"", ChoiceToken = L"";
		// Category of a top-level row; an empty category is shown as Misc.
		std::wstring Category = L"";
		// A top-level row can also supply the image for its generated category.
		int ImageIndex = -1, CategoryImageIndex = -1;
		TPropertyDialogValue DialogValue;
		TPropertyEditorKind Editor = TPropertyEditorKind::Text;
		std::optional<TCivilEditorLimits> CivilLimits;
		TPropertyGridPath Path = TPropertyGridPath::None;

		bool HasDialogButton() const noexcept
		{
			return Editor == TPropertyEditorKind::Dialog || Path != TPropertyGridPath::None;
		}

		bool ReadOnly = false, Mixed = false, Expanded = true, UnlistedReference = false;
		bool HasMembers = false;
		// The value differs from the default and is drawn bold.
		bool NonDefault = false;
		TPropertyPreview Preview = TPropertyPreview::None;
		TColorValue PreviewColor = TParentColor{};
		std::optional<TImageAsset> PreviewImage;
		std::vector<TPropertyChoicePreview> ChoicePreviews;
		std::wstring CueText;
		TPropertyGridPresentation Presentation = TPropertyGridPresentation::Default;
		int Min = 0, Max = 100, Step = 1;
		std::vector<TPropertyGridButton> Buttons;
		std::optional<TExplicitFont> FontBasis;

		bool IsExpandable() const noexcept
		{
			return HasMembers || Editor == TPropertyEditorKind::Parent;
		}

		std::vector<TMetadataChoice> Choices = std::vector<TMetadataChoice>(0);
		TPropertyGridRow() = default;
		TPropertyGridRow(const TPropertyGridRow&) = default;
		TPropertyGridRow(TPropertyGridRow&&) = default;
		TPropertyGridRow& operator=(TPropertyGridRow&&) = default;
		TPropertyGridRow& operator=(const TPropertyGridRow&) = default;
	};

	struct TPropertyGridEdit
	{
		std::string Key = "";
		std::wstring Text = L"";
		std::optional<std::size_t> Choice;
		std::optional<TPropertyDialogValue> DialogValue;
		TPropertyAcceptCause Cause = TPropertyAcceptCause::Explicit;
	};

	struct TPropertyAcceptResult
	{
		bool Accepted = true;
		std::wstring Error = L"";
	};

	struct TPropertyDialogRequest
	{
		std::string Key;
		std::uint64_t Generation = 0;
		std::wstring Title;
		std::optional<TImageListDialogOptions> ImageOptions;
		std::optional<TStatusBarPanelsDialogOptions> PanelsOptions;
		std::optional<TListDataDialogOptions> ListOptions;
		std::optional<TCivilEditorLimits> CivilLimits;
		std::optional<TFontEditorDialogOptions> FontOptions;
		std::optional<TColorEditorDialogOptions> ColorOptions;
		std::optional<TPropertyDialogValue> DialogValue;
		std::function<bool()> Current;
		std::function<TPropertyAcceptResult(const TPropertyDialogValue&)> TryAccept;
	};

	struct TPropertyDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TPropertyDialogValue> DialogValue;
	};

	class TPropertyGrid : public TCustomControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TPropertyGrid(TConstructionKey Key);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TComponentRef<TComponent> GetTarget() const;
		DCL_API void SetTarget(TComponentRef<TComponent>);
		__declspec(property(get = GetTarget, put = SetTarget)) TComponentRef<TComponent> Target;
		DCL_API void RefreshView();
		DCL_API std::wstring_view GetPropertyNameFilter() const;
		DCL_API bool SetPropertyNameFilter(std::wstring_view Value);
		__declspec(property(get = GetPropertyNameFilter, put = SetPropertyNameFilter)) std::wstring_view PropertyNameFilter;
		DCL_API void SetRows(std::span<const TPropertyGridRow> Rows);
		DCL_API std::vector<TPropertyGridRow> GetRows() const;
		__declspec(property(get = GetRows, put = SetRows)) std::vector<TPropertyGridRow> Rows;
		DCL_API void UpdateRow(TPropertyGridRow Row);
		DCL_API void Clear();
		DCL_API std::size_t GetRowCount() const;
		DCL_API const TPropertyGridRow& GetRow(std::size_t Index) const;
		DCL_API const TPropertyGridRow* FindRow(std::string_view Key) const;
		DCL_API std::string_view GetSelectedKey() const;
		DCL_API const TPropertyGridRow* GetSelectedRow() const;
		DCL_API bool SelectRow(std::string_view Key);
		DCL_API bool SetExpanded(std::string_view Key, bool Expanded);
		DCL_API int GetDivider() const;
		DCL_API void SetDivider(int Value);
		__declspec(property(get = GetDivider, put = SetDivider)) int Divider;
		DCL_API int GetScrollOffset() const;
		DCL_API bool SetScrollOffset(int Value);
		__declspec(property(get = GetScrollOffset, put = SetScrollOffset)) int ScrollOffset;
		DCL_API TPropertySort GetPropertySort() const;
		DCL_API void SetPropertySort(TPropertySort Value);
		__declspec(property(get = GetPropertySort, put = SetPropertySort)) TPropertySort PropertySort;
		DCL_API std::optional<int> GetRowHeightPixels() const;
		DCL_API std::optional<TPixelBounds> GetRowRect(std::string_view Key) const;
		DCL_API std::vector<TMetadataChoice> ResolveChoices(std::string_view Key);
		DCL_API bool BeginEdit();
		DCL_API bool HasPendingEdit() const;
		DCL_API TWinControl* GetEditControl() const;
		DCL_API bool AcceptEdit(TPropertyAcceptCause Cause = TPropertyAcceptCause::Explicit);
		DCL_API void CancelEdit();
		DCL_API std::wstring_view GetError() const;
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnAccepted() noexcept;
		DCL_API TEvent<>& GetOnError() noexcept;
		DCL_API TEvent<const TPropertyGridButtonClick&>& GetOnButtonClick() noexcept;
		DCL_API TEvent<TPropertyGridRowImage&>& GetOnGetRowImage() noexcept;
		using TIdentityClass = TPropertyGrid;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TPropertyGrid() noexcept override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API virtual TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit);
		DCL_API virtual std::optional<std::wstring> EditPath(TPropertyGridPath, std::wstring_view Title, std::wstring_view Value);
		DCL_API virtual TPropertyDialogResult EditDialog(const TPropertyDialogRequest& Request);
		DCL_API TPropertyDialogResult EditPropertyDialog(const TPropertyDialogRequest&, const TPropertyDescriptor*);
		DCL_API void Paint(HDC BorrowedDc, const RECT& Update) override;
		DCL_API bool Input(const TCustomInput& Input) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result) override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API HCURSOR GetClientCursor() const override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;

	private:
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		friend struct Detail::TPopupAccess;
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TPropertyGridAccessibilityAccess;
		friend struct Detail::TPropertyGridChoicesAccess;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi Dpi) override;
		DCL_API TWinControl* NativePopupSource(TWinControl&) override;
		DCL_API std::uint64_t NativePopupGeneration() const override;
		DCL_API std::optional<RECT> NativePopupAnchor() const override;
		DCL_API void SizeNativeIntrinsic() override;
		DCL_API void ProjectNativeIntrinsic() override;
		DCL_API bool NativeIntrinsicLayoutActive() const override;
		void ActivatePart(std::size_t Index, std::optional<int> Value = {});
		bool StartEdit(bool Pick);
		bool ApplyEdit(TPropertyAcceptCause, const TPropertyGridEdit* Direct);
		DCL_API void PrepareEditors();
		DCL_API std::unique_ptr<Detail::TPreparedGridRows> PrepareRows(std::span<const TPropertyGridRow>, bool DynamicReferences, TPropertySort Sort);
		DCL_API void PublishRows(Detail::TPreparedGridRows&) noexcept;
		DCL_API void CompleteRows(Detail::TPreparedGridRows&);
		DCL_API bool CheckBinding();
		DCL_API std::vector<TMetadataChoice> ResolveBoundChoices(std::string_view);
		DCL_API std::shared_ptr<Detail::TGridEditLease> PrepareBoundEdit(std::string_view, std::uint64_t);
		DCL_API TPropertyAcceptResult AcceptBoundValue(const TPropertyGridEdit&, bool&, std::uint64_t&, bool&);
		DCL_API void RetireBoundView();
		DCL_API void Measure();
		DCL_API void PrepareArrange();
		DCL_API void Arrange();
		DCL_API void RequestArrange();
		DCL_API void ProjectArrange();
		DCL_API void CloseEditor();
		DCL_API void OpenDialog();
		DCL_API void EditorChanged();
		DCL_API void MoveRow(int Index, bool Edit);
		DCL_API void FocusCheck(std::uint64_t Generation);
		DCL_API static LRESULT CALLBACK EditorProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		std::unique_ptr<Detail::TPropertyGridState> Grid_;
		TEvent<> OnSelectionChange_, OnAccepted_, OnError_;
		TEvent<const TPropertyGridButtonClick&> OnButtonClick_;
		TEvent<TPropertyGridRowImage&> OnGetRowImage_;
		using TGridImages = Detail::TGridImages<TPropertyGrid>;
		friend TGridImages;

		void ImagesChanged()
		{
			Invalidate();
		}

		std::shared_ptr<TGridImages> Images_;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
	};
}
