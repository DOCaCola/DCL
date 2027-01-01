#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/windows_custom.hpp>
#include <optional>
#include <array>
#include <string>
#include <vector>
#include <dcl/list_view_data.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TListViewState;
		struct TListItemTracking;
		struct TListReportOptions;
		struct TListViewAccessibilityAccess;
	}

	template<>
	struct TEventCppType<TPixelPoint>
	{
		static constexpr std::string_view Name = "Dcl::TPixelPoint", Header = "dcl/geometry.hpp";
	};

	struct TListLabelEdit
	{
		int Row = -1;
		std::string Key;
		std::wstring Text;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TListLabelEdit>
	{
		static constexpr std::string_view Name = "Dcl::TListLabelEdit", Header = "dcl/windows_list_view.hpp";
	};

	class TListView;

	enum class TListItemDragMode
	{
		Manual,
		Automatic
	};

	struct TListColumnReorder
	{
		int Column, OldDisplayIndex, NewDisplayIndex;
		bool Cancel = false;
	};

	template<>
	struct TEventCppType<TListColumnReorder>
	{
		static constexpr std::string_view Name = "Dcl::TListColumnReorder", Header = "dcl/windows_list_view.hpp";
	};

	struct TListDataArgs
	{
		int Row, Column;
		std::span<wchar_t> Text;
		int ImageIndex = -1;
	};

	struct TListFindArgs
	{
		int StartRow;
		std::wstring_view Prefix;
		bool Wrap;
		int Result = -1;
	};

	template<>
	struct TEventCppType<TListDataArgs>
	{
		static constexpr std::string_view Name = "Dcl::TListDataArgs", Header = "dcl/windows_list_view.hpp";
	};

	template<>
	struct TEventCppType<TListFindArgs>
	{
		static constexpr std::string_view Name = "Dcl::TListFindArgs", Header = "dcl/windows_list_view.hpp";
	};
	enum class TListViewStyle
	{
		Report,
		Icon,
		SmallIcon,
		List
	};

	struct TListViewSelection
	{
		std::vector<std::string> Keys;
		std::string PrimaryKey, FocusedKey;
		bool operator==(const TListViewSelection&) const = default;
	};
	enum class TListViewSelectionOrigin
	{
		Pointer,
		Keyboard
	};

	struct TListViewSelectionChangeContext
	{
		TListViewSelectionOrigin Origin;
		bool Control = false, Shift = false;
		bool operator==(const TListViewSelectionChangeContext&) const = default;
	};

	namespace Detail
	{
		struct TListDataDefaults
		{
			inline static constexpr TListViewStyle Style = TListViewStyle::Report;
			inline static constexpr bool ShowColumnHeaders = true;
			inline static constexpr bool MultiSelect = false;
			inline static constexpr std::optional<TLogicalSize> IconSpacing{};
			inline static constexpr int AutomaticSpacing = -1;
			inline static constexpr const char* EmptyKey = "";

			static TListColumnCollection Columns()
			{
				static const TListColumnCollection Value(std::array{ TListViewColumn{ L"", -1 } });
				return Value;
			}

			static TListItemCollection Items()
			{
				return {};
			}

			static TListGroupCollection Groups()
			{
				return {};
			}
		};
	}

	class TListView : public TWinControl
	{
	public:
		TBorderStyle GetBorderStyle() const
		{
			return GetClientBorderStyle();
		}

		void SetBorderStyle(TBorderStyle Value)
		{
			SetClientBorderStyle(Value);
		}

		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;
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
		DCL_API explicit TListView(TConstructionKey Key, TListViewStyle Style = Detail::TListDataDefaults::Style);
		DCL_API TListViewStyle GetStyle() const;
		DCL_API void SetStyle(TListViewStyle);
		DCL_API bool GetHeaderTabStop() const;
		DCL_API void SetHeaderTabStop(bool Value);
		__declspec(property(get = GetHeaderTabStop, put = SetHeaderTabStop)) bool HeaderTabStop;
		DCL_API bool GetShowColumnHeaders() const;
		DCL_API void SetShowColumnHeaders(bool);
		DCL_API bool GetMultiSelect() const;
		DCL_API void SetMultiSelect(bool);
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API bool BeginLabelEdit(std::string_view Key);
		DCL_API bool BeginLabelEdit(int Row);
		DCL_API void EndLabelEdit(bool Cancel);
		DCL_API TEvent<TListLabelEdit&>& GetOnEditing() noexcept;
		DCL_API TEvent<TListLabelEdit&>& GetOnEdited() noexcept;
		DCL_API bool GetOwnerData() const;
		DCL_API void SetOwnerData(bool);
		__declspec(property(get = GetOwnerData, put = SetOwnerData)) bool OwnerData;
		DCL_API bool GetAllowColumnReorder() const;
		DCL_API void SetAllowColumnReorder(bool);
		__declspec(property(get = GetAllowColumnReorder, put = SetAllowColumnReorder)) bool AllowColumnReorder;
		DCL_API bool GetGridLines() const;
		DCL_API void SetGridLines(bool Value);
		__declspec(property(get = GetGridLines, put = SetGridLines)) bool GridLines;
		DCL_API bool GetLabelTips() const;
		DCL_API void SetLabelTips(bool);
		__declspec(property(get = GetLabelTips, put = SetLabelTips)) bool LabelTips;
		DCL_API bool GetHideSelection() const;
		DCL_API void SetHideSelection(bool);
		__declspec(property(get = GetHideSelection, put = SetHideSelection)) bool HideSelection;
		DCL_API bool GetCheckBoxes() const;
		DCL_API void SetCheckBoxes(bool);
		__declspec(property(get = GetCheckBoxes, put = SetCheckBoxes)) bool CheckBoxes;
		DCL_API int GetItemCount() const;
		DCL_API void SetItemCount(int Count);
		DCL_API void UpdateItems(int First, int Last);
		DCL_API void UpdateAll();
		DCL_API std::vector<int> GetSelectedRows() const;
		DCL_API void SetSelectedRows(std::span<const int> Rows);
		DCL_API int GetFocusedRow() const;
		DCL_API void SetFocusedRow(int Row);
		DCL_API void EnsureVisible(int Row);
		DCL_API std::vector<int> GetColumnOrder() const;
		DCL_API void SetColumnOrder(std::span<const int> Order);
		DCL_API int GetColumnWidth(int Column) const;
		DCL_API void SetColumnWidth(int Column, int Width);
		DCL_API int GetColumnPixelWidth(int Column) const;
		DCL_API void SetColumnPixelWidth(int Column, int Pixels);
		DCL_API int GetContextRow() const;
		DCL_API bool GetItemChecked(int Row) const;
		DCL_API void SetItemChecked(int Row, bool Checked);
		DCL_API TEvent<TListDataArgs&>& GetOnData() noexcept;
		DCL_API TEvent<TListFindArgs&>& GetOnDataFind() noexcept;
		DCL_API TEvent<int, int>& GetOnDataHint() noexcept;
		DCL_API TEvent<int, int, bool>& GetOnRowSelectionChange() noexcept;
		DCL_API TEvent<int>& GetOnColumnClick() noexcept;
		DCL_API TEvent<int, TPixelPoint>& GetOnColumnRightClick() noexcept;
		DCL_API TEvent<TListColumnReorder&>& GetOnColumnReordering() noexcept;
		DCL_API TEvent<int>& GetOnColumnDragged() noexcept;
		DCL_API TEvent<int, int>& GetOnColumnWidthChanged() noexcept;
		DCL_API TEvent<int, bool>& GetOnItemChecked() noexcept;
		DCL_API TListViewSelection GetCurrentSelection() const;
		DCL_API void SetCurrentSelection(const TListViewSelection&);
		DCL_API std::optional<TListViewSelectionChangeContext> GetSelectionChangeContext() const;
		DCL_API void SetIconSpacing(std::optional<TLogicalSize>);
		DCL_API std::optional<TLogicalSize> GetIconSpacing() const;
		DCL_API TListColumnCollection GetColumns() const;
		DCL_API void SetColumns(const TListColumnCollection&);
		DCL_API TListItemCollection GetItems() const;
		DCL_API void SetItems(const TListItemCollection&);
		DCL_API TListGroupCollection GetGroups() const;
		DCL_API void SetGroups(const TListGroupCollection&);
		DCL_API void SetData(const TListColumnCollection&, const TListItemCollection&, const TListGroupCollection&);
		DCL_API const TListViewItem* FindItem(std::string_view Key) const;
		DCL_API bool GetGroupCollapsed(std::string_view Key) const;
		DCL_API void SetGroupCollapsed(std::string_view Key, bool Value);
		DCL_API std::string_view GetSelectedKey() const;
		DCL_API std::string_view GetFocusedKey() const;
		DCL_API std::string_view GetConfiguredSelectedKey() const;
		DCL_API std::string_view GetConfiguredFocusedKey() const;
		DCL_API void SetSelectedKey(std::string_view Key);
		DCL_API void SetFocusedKey(std::string_view Key);
		DCL_API void SetConfiguredSelectedKey(std::string_view Key);
		DCL_API void SetConfiguredFocusedKey(std::string_view Key);
		DCL_API int GetActivatedRow() const;
		DCL_API std::string_view GetActivatedKey() const;
		DCL_API TListItemDragMode GetItemDragMode() const;
		DCL_API void SetItemDragMode(TListItemDragMode Mode);
		__declspec(property(get = GetItemDragMode, put = SetItemDragMode)) TListItemDragMode ItemDragMode;
		DCL_API TDropMode GetDropMode() const;
		DCL_API void SetDropMode(TDropMode Value);
		__declspec(property(get = GetDropMode, put = SetDropMode)) TDropMode DropMode;
		// The row whose native drag started the last item drag.
		DCL_API std::string_view GetDraggedKey() const;
		DCL_API std::optional<TPixelBounds> GetItemRect(std::string_view Key) const;
		DCL_API std::string_view HitTest(TPixelPoint ClientPosition) const;
		DCL_API void EnsureVisible(std::string_view Key);
		DCL_API TComponentRef<TImageList> GetSmallImages() const;
		DCL_API TComponentRef<TImageList> GetLargeImages() const;
		DCL_API void SetSmallImages(TComponentRef<TImageList>);
		DCL_API void SetLargeImages(TComponentRef<TImageList>);
		DCL_API void BeginUpdate();
		DCL_API void EndUpdate();
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnActivate() noexcept;
		DCL_API TEvent<>& GetOnBackgroundClick() noexcept;
		DCL_API TEvent<>& GetOnItemDrag() noexcept;
		using TIdentityClass = TListView;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API HWND AdditionalTabStop() const override;
		DCL_API bool PreparePopupPoint(POINT, bool) override;

		virtual void SelectionChanged()
		{
		}

		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API LRESULT DispatchWindowMessage(Detail::TWindowMessage& Event) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API ~TListView() noexcept override;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API void ApplyCaption(const std::wstring&) override;

	private:
		DCL_API bool NativeDataRequest(NMHDR& Notice, LRESULT& Result) override;
		DCL_API bool NativeQuery(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		void ChangeColumnWidth(int Column, int Width, std::optional<int> Pixels);
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;
		DCL_API bool HasNativePresentationWork() const noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi) override;
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TListViewAccessibilityAccess;
		DCL_API void SizeNativeIntrinsic() override;
		friend class TListDataDialog;
		friend struct Detail::TListItemTracking;
		friend struct Detail::TPopupAccess;
		void SetReportOption(bool Detail::TListReportOptions::* Field, bool Value, bool Recreate);
		bool StoredOwnerData_ = false;
		TListViewStyle Style_;
		bool GridLines_ = false;
		static void ProjectReadOnly(TComponent& Target);
		bool CanEditLabels() const;
		bool EditLabelEvent(int Row, const wchar_t* Text, bool Starting);
		static void ProjectGridLines(TComponent& Target);
		bool ShowColumnHeaders_ = Detail::TListDataDefaults::ShowColumnHeaders;
		bool MultiSelect_ = Detail::TListDataDefaults::MultiSelect;
		std::optional<TLogicalSize> IconSpacing_ = Detail::TListDataDefaults::IconSpacing;
		std::shared_ptr<Detail::TListViewState> List_;
		TEvent<> OnSelectionChange_, OnActivate_, OnBackgroundClick_, OnItemDrag_;
	};
}
