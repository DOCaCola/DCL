#pragma once
#include <dcl/windows_grids.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/grid_collections.hpp>
#include <dcl/civil.hpp>
#include <dcl/windows_edits.hpp>
#include <chrono>
#include <functional>
#include <variant>

namespace Dcl
{
	// A source owns its rows. The grid borrows one value at a time on the UI thread.
	class TDataGridValue
	{
	public:
		void Clear() noexcept
		{
			Value_.emplace<std::monostate>();
		}

		bool IsEmpty() const noexcept
		{
			return Value_.index() == 0;
		}

		std::optional<TDataGridColumnKind> GetKind() const noexcept
		{
			if (IsEmpty())
				return std::nullopt;
			return static_cast<TDataGridColumnKind>(Value_.index() - 1);
		}

		DCL_API int Compare(const TDataGridValue& Other) const;

		std::wstring_view GetText() const
		{
			static_cast<void>(std::get<TText>(Value_));
			return Text_;
		}

		void SetText(std::wstring_view Text)
		{
			Text_.assign(Text);
			Value_.emplace<TText>();
		}

		__declspec(property(get = GetText, put = SetText)) std::wstring_view Text;

		std::int64_t GetInteger() const
		{
			return std::get<std::int64_t>(Value_);
		}

		void SetInteger(std::int64_t V)
		{
			Value_ = V;
		}

		__declspec(property(get = GetInteger, put = SetInteger)) std::int64_t Integer;

		double GetFloat() const
		{
			return std::get<double>(Value_);
		}

		DCL_API void SetFloat(double V);
		__declspec(property(get = GetFloat, put = SetFloat)) double Float;

		TDecimal GetCurrency() const
		{
			return std::get<TDecimal>(Value_);
		}

		void SetCurrency(TDecimal V)
		{
			Value_ = V.Rescale(4);
		}

		__declspec(property(get = GetCurrency, put = SetCurrency)) TDecimal Currency;

		TCivilDate GetDate() const
		{
			return std::get<TCivilDate>(Value_);
		}

		void SetDate(TCivilDate V)
		{
			Value_ = V;
		}

		__declspec(property(get = GetDate, put = SetDate)) TCivilDate Date;

		std::chrono::milliseconds GetTime() const
		{
			return std::get<std::chrono::milliseconds>(Value_);
		}

		DCL_API void SetTime(std::chrono::milliseconds V);
		__declspec(property(get = GetTime, put = SetTime)) std::chrono::milliseconds Time;

		TCivilDateTime GetDateTime() const
		{
			return std::get<TCivilDateTime>(Value_);
		}

		void SetDateTime(TCivilDateTime V)
		{
			Value_ = V;
		}

		__declspec(property(get = GetDateTime, put = SetDateTime)) TCivilDateTime DateTime;

	private:
		// Alternatives follow TDataGridColumnKind after the empty value.
		struct TText
		{
		};

		std::wstring Text_;
		std::variant<std::monostate, TText, std::int64_t, double, TDecimal, TCivilDate, std::chrono::milliseconds, TCivilDateTime> Value_;
	};

	struct TDataGridEditCell
	{
		TGridCoord Cell;
		int SourceRow, Field;
		std::uint64_t RowId;
	};

	template<>
	struct TEventCppType<TDataGridEditCell>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridEditCell", Header = "dcl/windows_data_grid.hpp";
	};

	struct TDataGridCellSpan : TDataGridEditCell
	{
		TGridCoord Origin;
		int ColumnSpan = 1, RowSpan = 1;
	};

	struct TDataGridCellState : TDataGridEditCell
	{
		bool Enabled = true, Selectable = true, Empty = false;

		bool CanSelect() const noexcept
		{
			return Enabled && Selectable && !Empty;
		}
	};

	struct TDataGridCellStyle : TDataGridEditCell
	{
		const TDataGridValue& Value;
		bool Selected, Focused, Hot;
		std::optional<COLORREF> Background, TextColor;
		bool Bold = false, Italic = false, Underline = false, StrikeOut = false;
		std::optional<COLORREF> LeftBorder, TopBorder, RightBorder, BottomBorder;
	};

	enum class TDataGridClipboardCopy
	{
		None,
		Cells,
		CellsWithHeadings
	};

	enum class TDataGridScrollMode
	{
		None,
		Horizontal,
		Vertical,
		Both
	};

	template<>
	struct TEventCppType<TDataGridScrollMode>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridScrollMode", Header = "dcl/windows_data_grid.hpp";
	};

	enum class TDataGridDrawPhase
	{
		Background,
		Content
	};

	struct TDataGridDrawCell : TDataGridEditCell
	{
		HDC Dc;
		RECT Bounds;
		const TDataGridCellStyle& Style;
		TDataGridDrawPhase Phase;
		bool Handled = false;
	};

	template<>
	struct TEventCppType<TDataGridCellSpan>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridCellSpan", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridCellState>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridCellState", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridCellStyle>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridCellStyle", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridDrawCell>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridDrawCell", Header = "dcl/windows_data_grid.hpp";
	};

	struct TDataGridBeginEdit : TDataGridEditCell
	{
		TWinControl& Editor;
		bool Allow = true;
	};

	struct TDataGridValidateEdit : TDataGridEditCell
	{
		const TDataGridValue& Original;
		TDataGridValue Value;
		bool Accept = true;
	};

	struct TDataGridEndEdit : TDataGridEditCell
	{
		bool Cancelled;
		bool Changed;
	};

	template<>
	struct TEventCppType<TDataGridBeginEdit>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridBeginEdit", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridValidateEdit>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridValidateEdit", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridEndEdit>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridEndEdit", Header = "dcl/windows_data_grid.hpp";
	};

	class TDataGridWriter
	{
	public:
		virtual ~TDataGridWriter() = default;

		// A flat source can reserve an identity for its next record. In that case
		// SetValue(GetRowCount(), Field, Value) appends it on the first accepted write.
		virtual std::optional<std::uint64_t> GetNewRowId() const
		{
			return {};
		}

		virtual bool CanEdit(int, int) const
		{
			return true;
		}

		// False rejects the value and keeps the editor open.
		virtual bool SetValue(int Row, int Field, const TDataGridValue& Value) = 0;
	};

	struct TDataGridSortKey
	{
		int Column;
		TListSortIndicator Direction = TListSortIndicator::Ascending;
		bool operator==(const TDataGridSortKey&) const = default;
	};

	struct TDataGridSortField
	{
		int Field;
		TListSortIndicator Direction;
		TDataGridColumnKind Kind;
	};

	struct TDataGridTreeRow
	{
		int Row, SourceRow;
		std::uint64_t RowId;
	};

	struct TDataGridTreeChange : TDataGridTreeRow
	{
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TDataGridTreeRow>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridTreeRow", Header = "dcl/windows_data_grid.hpp";
	};

	template<>
	struct TEventCppType<TDataGridTreeChange>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridTreeChange", Header = "dcl/windows_data_grid.hpp";
	};

	struct TDataGridMeasureRow
	{
		int Row, SourceRow;
		std::uint64_t RowId;
		int Height;
	};

	template<>
	struct TEventCppType<TDataGridMeasureRow>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridMeasureRow", Header = "dcl/windows_data_grid.hpp";
	};

	struct TDataGridSortCompare
	{
		int Column, Field;
		int FirstRow, SecondRow;
		const TDataGridValue& First;
		const TDataGridValue& Second;
		// Supply an ascending comparison, or leave empty for the column's default.
		std::optional<int> Result;
	};

	template<>
	struct TEventCppType<TDataGridSortCompare>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridSortCompare", Header = "dcl/windows_data_grid.hpp";
	};

	// Source rows 0 through GetRowCount()-1 are roots. Children use distinct,
	// nonnegative source indices understood by the same GetValue and GetRowId.
	class TDataGridHierarchy
	{
	public:
		virtual ~TDataGridHierarchy() = default;
		virtual bool HasChildren(int Row) const = 0;
		virtual int GetChildCount(int Parent) const = 0;
		virtual int GetChildRow(int Parent, int Index) const = 0;
	};

	class TDataGridSource
	{
	public:
		virtual ~TDataGridSource() = default;
		virtual int GetRowCount() const = 0;

		virtual TDataGridWriter* GetWriter() noexcept
		{
			return nullptr;
		}

		virtual const TDataGridHierarchy* GetHierarchy() const noexcept
		{
			return nullptr;
		}

		virtual std::uint64_t GetRowId(int Row) const = 0;
		virtual void GetValue(int Row, int Field, TDataGridValue& Value) const = 0;

		// Return true after reordering the supplied source indices, or false to use the grid comparator.
		virtual bool GetSortOrder(std::span<const TDataGridSortField>, std::span<int>) const
		{
			return false;
		}
	};

	namespace Detail
	{
		struct TStoredGridTestAccess;
	}

	// One typed vector per field. Rows are indexed in source order, independent of the view.
	class TDataGridRows final
		: public TDataGridSource
		, public TDataGridWriter
	{
	public:
		DCL_API explicit TDataGridRows(const TDataGridColumns& Columns, int Count = 0);
		DCL_API ~TDataGridRows() override;
		DCL_API int GetRowCount() const override;
		DCL_API std::uint64_t GetRowId(int Row) const override;
		DCL_API void GetValue(int Row, int Field, TDataGridValue& Value) const override;

		TDataGridWriter* GetWriter() noexcept override
		{
			return this;
		}

		DCL_API std::optional<std::uint64_t> GetNewRowId() const override;
		DCL_API bool SetValue(int Row, int Field, const TDataGridValue& Value) override;
		DCL_API void DeleteRow(int Row);
		DCL_API void DeleteRows(std::span<const int> SourceRows);
		DCL_API void Compact();
		DCL_API void Clear();

	private:
		friend class TDataGrid;
		friend struct Detail::TStoredGridTestAccess;
		struct TStorage;
		std::unique_ptr<TStorage> Data_;
	};

	using TDataGridRowFilter = std::function<bool(const TDataGridSource&, int)>;

	enum class TDataGridFilterOp
	{
		Contains,
		Equal,
		Greater,
		GreaterEqual,
		Less,
		LessEqual,
		Between,
		Today,
		Yesterday,
		Tomorrow,
		ThisWeek,
		ThisMonth,
		ThisYear
	};

	struct TDataGridHeaderButton
	{
		int Column;
		RECT ButtonRect;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TDataGridHeaderButton>
	{
		static constexpr std::string_view Name = "Dcl::TDataGridHeaderButton", Header = "dcl/windows_data_grid.hpp";
	};

	struct TDataGridFilterCondition
	{
		TDataGridFilterOp Op = TDataGridFilterOp::Contains;
		TDataGridValue First, Last;
		bool MatchCase = false;
	};

	struct TDataGridFindOptions
	{
		std::optional<int> Column;
		bool Previous = false, WholeCell = false, MatchCase = false;
	};

	namespace Detail
	{
		class TVirtualGridPeer;
		struct TVirtualGridParts;
	}

	class TDataGrid : public TCustomControl
	{
	public:
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;

		DCL_API explicit TDataGrid(TConstructionKey);
		using TIdentityClass = TDataGrid;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		// Borrowed at its native pixel size. Clear before destroying the list.
		DCL_API HIMAGELIST GetNativeImages() const;
		DCL_API void SetNativeImages(HIMAGELIST Images);
		__declspec(property(get = GetNativeImages, put = SetNativeImages)) HIMAGELIST NativeImages;
		DCL_API TEvent<const TDataGridEditCell&>& GetOnCellClick();
		DCL_API TDataGridColumns GetColumns() const;
		DCL_API void SetColumns(const TDataGridColumns& Updated);
		__declspec(property(get = GetColumns, put = SetColumns)) TDataGridColumns Columns;
		DCL_API std::shared_ptr<TDataGridRows> CreateRows(int Count = 0);
		DCL_API std::shared_ptr<TDataGridRows> GetStoredRows() const;
		DCL_API TStringList GetRows() const;
		DCL_API void SetRows(const TStringList& Values);
		__declspec(property(get = GetRows, put = SetRows)) TStringList Rows;
		DCL_API void SetSource(std::shared_ptr<TDataGridSource> Source);
		DCL_API std::shared_ptr<TDataGridSource> GetSource() const;
		DCL_API void RefreshSource();
		DCL_API void RefreshSource(int TopRow);
		DCL_API void InvalidateCell(TGridCoord Cell);
		DCL_API void InvalidateRow(int Row);
		DCL_API void UpdateCellValue(TGridCoord Cell);
		DCL_API void UpdateCellValues(std::span<const TGridCoord> Cells);
		DCL_API bool CanEdit(TGridCoord Cell) const;
		DCL_API bool BeginEdit();
		DCL_API bool CommitEdit();
		DCL_API void CancelEdit();
		DCL_API TWinControl* GetEditor() const;
		DCL_API TEvent<TDataGridBeginEdit&>& GetOnBeginEdit();
		DCL_API TEvent<TDataGridValidateEdit&>& GetOnValidateEdit();
		DCL_API TEvent<const TDataGridEndEdit&>& GetOnEndEdit();
		// Display coordinates are zero based. The header has row -1. No map is needed for the source order.
		DCL_API void SetRowMap(std::span<const int> Rows);
		DCL_API void ClearRowMap();
		DCL_API void SetRowFilter(TDataGridRowFilter Predicate);
		DCL_API bool GetAllowFiltering() const;
		DCL_API void SetAllowFiltering(bool Value);
		__declspec(property(get = GetAllowFiltering, put = SetAllowFiltering)) bool AllowFiltering;
		DCL_API void SetColumnCondition(int Col, const TDataGridFilterCondition& Condition);
		DCL_API std::optional<TDataGridFilterCondition> GetColumnCondition(int Col) const;
		DCL_API void SetColumnFilter(int Col, std::span<const TDataGridValue> Values, bool Exclude = false);
		DCL_API bool HasColumnFilter(int Col) const;
		DCL_API void ClearColumnFilter(int Col);
		DCL_API void ClearFilters();
		DCL_API TEvent<TDataGridHeaderButton&>& GetOnHeaderButtonClick();
		DCL_API TEvent<>& GetOnFilterChange();
		DCL_API int GetTreeColumn() const;
		DCL_API void SetTreeColumn(int Col);
		__declspec(property(get = GetTreeColumn, put = SetTreeColumn)) int TreeColumn;
		DCL_API bool GetTreeLines() const;
		DCL_API void SetTreeLines(bool Value);
		__declspec(property(get = GetTreeLines, put = SetTreeLines)) bool TreeLines;
		DCL_API bool HasChildren(int Row) const;
		DCL_API bool GetExpanded(int Row) const;
		DCL_API void SetExpanded(int Row, bool Expanded);
		DCL_API int GetLevel(int Row) const;
		DCL_API int GetParentRow(int Row) const;
		DCL_API void ExpandAll();
		DCL_API void CollapseAll();
		DCL_API TEvent<TDataGridTreeChange&>& GetOnExpanding();
		DCL_API TEvent<const TDataGridTreeRow&>& GetOnExpanded();
		DCL_API TEvent<TDataGridTreeChange&>& GetOnCollapsing();
		DCL_API TEvent<const TDataGridTreeRow&>& GetOnCollapsed();
		DCL_API bool FindCell(std::wstring_view Text, TDataGridFindOptions Options = {});
		DCL_API void OpenFilter(int Col);
		DCL_API void CloseFilter();
		DCL_API int GetOpenFilterColumn() const;
		DCL_API int GetSourceRow(int Row) const;
		DCL_API std::uint64_t GetRowId(int Row) const;
		DCL_API std::wstring GetDisplayText(TGridCoord Cell) const;
		DCL_API int GetRowCount() const;
		DCL_API int GetColCount() const;
		__declspec(property(get = GetRowCount)) int RowCount;
		__declspec(property(get = GetColCount)) int ColCount;
		DCL_API int GetDefaultRowHeight() const;
		DCL_API void SetDefaultRowHeight(int Height);
		__declspec(property(get = GetDefaultRowHeight, put = SetDefaultRowHeight)) int DefaultRowHeight;
		DCL_API bool GetAllowRowResize() const;
		DCL_API void SetAllowRowResize(bool Allow);
		__declspec(property(get = GetAllowRowResize, put = SetAllowRowResize)) bool AllowRowResize;
		DCL_API TEvent<TDataGridMeasureRow&>& GetOnMeasureRow();
		DCL_API void RefreshRowHeights();
		DCL_API void ResetRowHeight(int Row);
		DCL_API int GetRowHeight(int Row) const;
		DCL_API void SetRowHeight(int Row, int Height);
		DCL_API int GetColWidth(int Col) const;
		DCL_API void SetColWidth(int Col, int Width);
		DCL_API void MoveColumn(int From, int To);
		DCL_API bool GetLockFrozenColumns() const;
		DCL_API void SetLockFrozenColumns(bool Value);
		__declspec(property(get = GetLockFrozenColumns, put = SetLockFrozenColumns)) bool LockFrozenColumns;
		DCL_API void EnsureRowVisible(int Row);
		DCL_API TEvent<TDataGridScrollMode>& GetOnScroll();
		DCL_API int GetTopRow() const;
		DCL_API void SetTopRow(int Row);
		__declspec(property(get = GetTopRow, put = SetTopRow)) int TopRow;
		DCL_API int GetLeftCol() const;
		DCL_API void SetLeftCol(int Col);
		__declspec(property(get = GetLeftCol, put = SetLeftCol)) int LeftCol;
		DCL_API TEvent<TDataGridCellSpan&>& GetOnCellSpan();
		DCL_API TEvent<TDataGridCellState&>& GetOnCellState();
		DCL_API TEvent<TDataGridCellStyle&>& GetOnCellStyle();
		DCL_API TEvent<TDataGridDrawCell&>& GetOnDrawCell();
		DCL_API TDataGridCellSpan GetCellSpan(TGridCoord Cell) const;
		DCL_API TDataGridCellState GetCellState(TGridCoord Cell) const;
		DCL_API RECT CellRect(TGridCoord Cell) const;
		DCL_API std::optional<TGridCoord> CellAt(TPixelPoint Point) const;
		DCL_API std::wstring GetFooterText(int Col) const;
		DCL_API bool IsNewRow(int Row) const;
		DCL_API TDataGridScrollMode GetSmoothScroll() const;
		DCL_API void SetSmoothScroll(TDataGridScrollMode Value);
		__declspec(property(get = GetSmoothScroll, put = SetSmoothScroll)) TDataGridScrollMode SmoothScroll;
		DCL_API bool GetShowIndicator() const;
		DCL_API void SetShowIndicator(bool Value);
		__declspec(property(get = GetShowIndicator, put = SetShowIndicator)) bool ShowIndicator;

		DCL_API bool GetAllowUserToAddRows() const;
		DCL_API void SetAllowUserToAddRows(bool Value);
		__declspec(property(get = GetAllowUserToAddRows, put = SetAllowUserToAddRows)) bool AllowUserToAddRows;

		DCL_API bool GetHorizontalLines() const;
		DCL_API void SetHorizontalLines(bool Value);
		__declspec(property(get = GetHorizontalLines, put = SetHorizontalLines)) bool HorizontalLines;

		DCL_API bool GetVerticalLines() const;
		DCL_API void SetVerticalLines(bool Value);
		__declspec(property(get = GetVerticalLines, put = SetVerticalLines)) bool VerticalLines;

		DCL_API bool GetGridLines() const;
		DCL_API void SetGridLines(bool Value);
		__declspec(property(get = GetGridLines, put = SetGridLines)) bool GridLines;
		DCL_API bool GetAlternatingRows() const;
		DCL_API void SetAlternatingRows(bool Value);
		__declspec(property(get = GetAlternatingRows, put = SetAlternatingRows)) bool AlternatingRows;
		DCL_API void Sort(int Col, TListSortIndicator Direction = TListSortIndicator::Ascending, bool Add = false);
		DCL_API void SetSortKeys(std::span<const TDataGridSortKey> Keys);
		DCL_API std::span<const TDataGridSortKey> GetSortKeys() const;
		DCL_API void ClearSort();
		DCL_API void SetSortIndicator(int Col, TListSortIndicator Indicator);
		DCL_API TListSortIndicator GetSortIndicator(int Col) const;
		DCL_API TEvent<TDataGridSortCompare&>& GetOnSortCompare();
		DCL_API TEvent<>& GetOnSortChange();
		DCL_API bool GetRowSelect() const;
		DCL_API void SetRowSelect(bool Value);
		__declspec(property(get = GetRowSelect, put = SetRowSelect)) bool RowSelect;
		DCL_API bool GetMultiSelect() const;
		DCL_API void SetMultiSelect(bool Value);
		__declspec(property(get = GetMultiSelect, put = SetMultiSelect)) bool MultiSelect;
		DCL_API TDataGridClipboardCopy GetClipboardCopy() const;
		DCL_API void SetClipboardCopy(TDataGridClipboardCopy Value);
		__declspec(property(get = GetClipboardCopy, put = SetClipboardCopy)) TDataGridClipboardCopy ClipboardCopy;
		DCL_API TGridCoord GetCurrentCell() const;
		DCL_API std::span<const TGridSelection> GetSelection() const;
		DCL_API bool IsSelected(TGridCoord Cell) const;
		DCL_API void SelectCell(TGridCoord Cell, bool Extend = false, bool Add = false);
		// Row access uses display indices. Focus and selection are independent.
		DCL_API std::vector<int> GetSelectedRows() const;
		DCL_API std::vector<std::uint64_t> GetSelectedRowIds() const;
		DCL_API void SetSelectedRows(std::span<const int> Rows);
		DCL_API int GetFocusedRow() const;
		DCL_API void SetFocusedRow(int Row);
		DCL_API int GetSearchColumn() const;
		DCL_API void SetSearchColumn(int Column);
		__declspec(property(get = GetSearchColumn, put = SetSearchColumn)) int SearchColumn;
		DCL_API TEvent<const TDataGridEditCell&>& GetOnRowActivate();
		DCL_API TEvent<>& GetOnSelectionChange();
		DCL_API TEvent<const TGridMovedArgs&>& GetOnColumnMoved();
		DCL_API TEvent<int, bool&>& GetOnColumnClick();
		DCL_API TEvent<int, TPixelPoint>& GetOnColumnRightClick();
		DCL_API TEvent<int, int>& GetOnColumnResized();
		DCL_API bool GetHeaderTabStop() const;
		DCL_API void SetHeaderTabStop(bool Value);
		__declspec(property(get = GetHeaderTabStop, put = SetHeaderTabStop)) bool HeaderTabStop;
		DCL_API std::optional<TControlHint> GetHintAt(TPixelPoint Point) const override;
		DCL_API int GetHeaderHintWidth() const;
		DCL_API void SetHeaderHintWidth(int Value);
		__declspec(property(get = GetHeaderHintWidth, put = SetHeaderHintWidth)) int HeaderHintWidth;

		DCL_API bool GetLabelTips() const;
		DCL_API void SetLabelTips(bool Value);
		__declspec(property(get = GetLabelTips, put = SetLabelTips)) bool LabelTips;

	protected:
		DCL_API ~TDataGrid() noexcept override;
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void Resize(TPixelSize) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;
		DCL_API HCURSOR GetClientCursor() const override;
		DCL_API std::optional<RECT> NativePopupAnchor() const override;
		DCL_API bool PreparePopupPoint(POINT, bool) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct TCompiledFormWrites;
		void UseRows(std::shared_ptr<TDataGridRows> Storage);
		static TStringList EncodeRows(const std::shared_ptr<TDataGridRows>& Storage);
		static std::shared_ptr<TDataGridRows> DecodeRows(const TDataGridColumns&, const TStringList&);
		friend class Detail::TVirtualGridPeer;
		friend struct Detail::TVirtualGridParts;
		friend struct Detail::TStoredGridTestAccess;
		static TPropertyDescriptor ImagesProperty();
		using TGridImages = Detail::TGridImages<TDataGrid>;
		friend TGridImages;
		void ImagesChanged();
		std::shared_ptr<TGridImages> Images_;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		RECT ContentBounds(TGridCoord) const;
		bool ActivateGraphic(TGridCoord, std::optional<int> Value = {}, int Step = 0);
		void PublishEdit(const TDataGridEndEdit&);
		struct TEditing;
		void PositionEditor();
		void FinishEdit(bool Cancelled, bool Changed);
		void EditKey(UINT Key, bool Shift);
		void SetCellValue(TGridCoord Cell, std::wstring_view Value);
		struct TState;
		struct TMetadata;
		std::unique_ptr<TState> Data_;
		void ColumnsChanged(bool FollowField = true);
		void ReorderColumn(int From, int To, bool InputChange);
		void StructureChanged();
		bool EndRowInteraction();
		void PublishStructure();
		void HeaderClick(int Col, bool Shift, bool Control);
		void FocusHeader(int Col, bool Input = true);
		void ShowFilter(int Col, bool Input);
		bool StartEdit(bool Input);
		bool HeaderKey(const TCustomInput&);
		void AutoSizeColumn(int Col);
		void ResizeColumn(int Col, int Width, int Previous);
		int ContextColumn(POINT Screen, bool Keyboard) const;
		void ShowLabelTip(TPixelPoint Point);
		void HeaderOptionsChanged();
		void RememberSelection();
		enum class TReveal
		{
			None,
			Selection,
			Cell
		};
		void FinishSelection(bool Changed, bool Moved, bool InputChange, TReveal Reveal);
		bool TypeToFind(wchar_t Key);
		bool EditOrActivate();
		void FocusRow(int Row, TReveal Reveal);
		TGridCoord RowTarget(int Row) const;
		void RememberTop();
		struct TFilters;
		struct TFilterPopup;
		void FilterButtonsChanged();
		RECT FilterRect(int Col) const;
		void ApplyFilters(TFilters Filters);
		struct TTree;
		enum class TTreeAction
		{
			Rebuild,
			Refresh,
			Expand,
			Collapse,
			ExpandBranch,
			ExpandAll,
			CollapseAll
		};
		void ChangeTree(TTreeAction Action, int Row = -1);
		RECT TreeGlyph(int Row, int Level) const;
		bool TreeKey(const TCustomInput& V);
		void RefreshRows(std::shared_ptr<TDataGridSource> Source, std::optional<int> TopRow);
		void ApplyRows(std::shared_ptr<TDataGridSource> Source, int Count, std::shared_ptr<const std::vector<int>> Base,
			std::vector<TDataGridSortKey> Keys, TFilters Filters, bool Reset, TTreeAction Action = TTreeAction::Rebuild, int Branch = -1,
			std::optional<int> TopRow = {});
		void SelectAll();
		void CopySelection() const;
		RECT RowStrip(int Row) const;
		void SelectionModeChanged();
		void UpdateLayout(bool Redraw = true);
		RECT DataArea() const;
		RECT CellArea(TGridCoord P) const;
		void ViewportChanged(bool Redraw);
		void ScrollModeChanged();
		void ScrollViewport(std::int64_t X, std::int64_t Y, bool Input = false);
		void PublishViewport();
		bool PixelScrollMessage(bool Horizontal, WPARAM W);
		bool RevealCell(TGridCoord P, bool Input);
		TDataGridEditCell Address(TGridCoord P) const;
		TGridCoord Origin(TGridCoord P) const;
		bool Selectable(TGridCoord P) const;
		bool StepCell(TGridCoord& P, int DX, int DY, bool Include = false) const;
		void ResolveCurrent();
		RECT SpanRect(const TDataGridCellSpan& Span) const;
		void RefreshFooter(std::span<const int> Fields = {});

		void RowHeightChanged(int Row);
		int RowEdge(TPixelPoint Point) const;
		bool MeasureRows(int First, int Step, int Extent) const;
		void SetGuide(int Y);

		void ScrollTo(TGridCoord Origin, bool Input = false);
		void Choose(TGridCoord Cell, bool Extend, bool Add, bool Remove, bool Input, TReveal Reveal = TReveal::Selection);
		void ReadValue(TGridCoord Cell, TDataGridValue&) const;
		void TrackHot(std::optional<TPixelPoint> Point);
		struct TPainter;
		void PaintFooter(TPainter&, int Top, int Bottom);
		void PaintRow(TPainter&, int Row, int Top, int Bottom);
		void PaintCell(TPainter&, TGridCoord, const RECT&, bool Merged);
	};
}
