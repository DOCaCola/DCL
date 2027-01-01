#pragma once
#include <dcl/windows_custom.hpp>

namespace Dcl
{
	struct TGridCoord
	{
		int Col = 0;
		int Row = 0;
		bool operator==(const TGridCoord&) const = default;
	};

	struct TGridSelection
	{
		TGridCoord First, Last;
		bool operator==(const TGridSelection&) const = default;
	};
	enum class TGridOption : unsigned
	{
		FixedVertLine = 1,
		FixedHorzLine = 2,
		VertLine = 4,
		HorzLine = 8,
		RangeSelect = 16,
		RowSelect = 32,
		Editing = 64,
		Tabs = 128,
		ColSizing = 256,
		RowSizing = 512,
		ColMoving = 1024,
		RowMoving = 2048,
		ThumbTracking = 4096,
		DrawFocusSelected = 8192,
		FixedColClick = 16384,
		FixedRowClick = 32768
	};
	using TGridOptions = unsigned;

	constexpr TGridOptions operator|(TGridOption A, TGridOption B)
	{
		return static_cast<unsigned>(A) | static_cast<unsigned>(B);
	}

	constexpr TGridOptions operator|(TGridOptions A, TGridOption B)
	{
		return A | static_cast<unsigned>(B);
	}

	struct TGridDrawArgs
	{
		TGridCoord Cell;
		HDC Dc;
		RECT Bounds;
		bool Fixed, Selected, Focused;
	};

	struct TGridSelectArgs
	{
		TGridCoord Cell;
		bool Allow = true;
	};

	struct TGridMovedArgs
	{
		int From, To;
	};

	struct TGridEditArgs
	{
		TGridCoord Cell;
		std::wstring Text;
	};

	template<>
	struct TEventCppType<TGridCoord>
	{
		static constexpr std::string_view Name = "Dcl::TGridCoord", Header = "dcl/windows_grids.hpp";
	};

	template<>
	struct TEventCppType<TGridDrawArgs>
	{
		static constexpr std::string_view Name = "Dcl::TGridDrawArgs", Header = "dcl/windows_grids.hpp";
	};

	template<>
	struct TEventCppType<TGridSelectArgs>
	{
		static constexpr std::string_view Name = "Dcl::TGridSelectArgs", Header = "dcl/windows_grids.hpp";
	};

	template<>
	struct TEventCppType<TGridMovedArgs>
	{
		static constexpr std::string_view Name = "Dcl::TGridMovedArgs", Header = "dcl/windows_grids.hpp";
	};

	template<>
	struct TEventCppType<TGridEditArgs>
	{
		static constexpr std::string_view Name = "Dcl::TGridEditArgs", Header = "dcl/windows_grids.hpp";
	};

	namespace Detail
	{
		struct TDrawGridData;
		struct TDrawGridAccess;
		struct TGridPeerAccess;
	} // namespace Detail

	class TDrawGrid : public TCustomControl
	{
	public:
		DCL_API explicit TDrawGrid(TConstructionKey);
		DCL_API int GetColCount() const;
		DCL_API void SetColCount(int);
		__declspec(property(get = GetColCount, put = SetColCount)) int ColCount;
		DCL_API int GetRowCount() const;
		DCL_API void SetRowCount(int);
		__declspec(property(get = GetRowCount, put = SetRowCount)) int RowCount;
		DCL_API int GetFixedCols() const;
		DCL_API void SetFixedCols(int);
		__declspec(property(get = GetFixedCols, put = SetFixedCols)) int FixedCols;
		DCL_API int GetFixedRows() const;
		DCL_API void SetFixedRows(int);
		__declspec(property(get = GetFixedRows, put = SetFixedRows)) int FixedRows;
		DCL_API int GetDefaultColWidth() const;
		DCL_API void SetDefaultColWidth(int);
		__declspec(property(get = GetDefaultColWidth, put = SetDefaultColWidth)) int DefaultColWidth;
		DCL_API int GetDefaultRowHeight() const;
		DCL_API void SetDefaultRowHeight(int);
		__declspec(property(get = GetDefaultRowHeight, put = SetDefaultRowHeight)) int DefaultRowHeight;
		DCL_API int GetLeftCol() const;
		DCL_API void SetLeftCol(int);
		__declspec(property(get = GetLeftCol, put = SetLeftCol)) int LeftCol;
		DCL_API int GetTopRow() const;
		DCL_API void SetTopRow(int);
		__declspec(property(get = GetTopRow, put = SetTopRow)) int TopRow;
		DCL_API int GetCol() const;
		DCL_API void SetCol(int);
		__declspec(property(get = GetCol, put = SetCol)) int Col;
		DCL_API int GetRow() const;
		DCL_API void SetRow(int);
		__declspec(property(get = GetRow, put = SetRow)) int Row;
		DCL_API TGridOptions GetOptions() const;
		DCL_API void SetOptions(TGridOptions);
		__declspec(property(get = GetOptions, put = SetOptions)) TGridOptions Options;
		DCL_API TEvent<TGridDrawArgs&>& GetOnDrawCell();
		DCL_API TEvent<TGridSelectArgs&>& GetOnSelectCell();
		DCL_API TEvent<const TGridCoord&>& GetOnFixedCellClick();
		DCL_API TEvent<>& GetOnSelectionChange();
		DCL_API TEvent<>& GetOnTopLeftChanged();
		DCL_API TEvent<const TGridMovedArgs&>& GetOnColumnMoved();
		DCL_API TEvent<const TGridMovedArgs&>& GetOnRowMoved();
		DCL_API TEvent<TGridEditArgs&>& GetOnGetEditText();
		DCL_API TEvent<TGridEditArgs&>& GetOnSetEditText();
		DCL_API int GetColWidth(int Col) const;
		DCL_API int GetRowHeight(int Row) const;
		DCL_API void SetColWidth(int Col, int Size);
		DCL_API void SetRowHeight(int Row, int Size);
		DCL_API void MoveColumn(int From, int To);
		DCL_API void MoveRow(int From, int To);
		DCL_API virtual bool SelectCell(TGridCoord, bool Extend = false);
		DCL_API TGridSelection GetSelection() const;
		DCL_API RECT CellRect(TGridCoord) const;
		DCL_API std::optional<TGridCoord> CellAt(TPixelPoint) const;
		DCL_API bool BeginEdit();
		DCL_API bool EndEdit(bool Commit);
		DCL_API HWND GetEditorHandle() const;
		using TIdentityClass = TDrawGrid;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	protected:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API ~TDrawGrid() noexcept override;
		DCL_API void ApplyCellSelection(TGridCoord, bool Extend);
		DCL_API virtual void DrawCellContent(TGridDrawArgs&);
		DCL_API virtual std::wstring CellText(TGridCoord) const;
		DCL_API virtual bool CanEdit(TGridCoord) const;
		DCL_API virtual void StoreText(TGridCoord, const std::wstring&);
		DCL_API HWND CreatePickEditor(const RECT&, const TStringList&, const std::wstring&, bool ReadOnly);
		DCL_API virtual HWND CreateCellEditor(TGridCoord, const RECT&, const std::wstring&);
		DCL_API virtual bool ValidateEdit(TGridCoord, std::wstring&);
		DCL_API virtual void EditButton(TGridCoord);
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void Resize(TPixelSize) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TDrawGridAccess;
		friend struct TCompiledFormReads;
		friend struct Detail::TGridPeerAccess;
		friend class TStringGrid;
		std::unique_ptr<Detail::TDrawGridData> Grid_;
		bool SelectRange(TGridCoord Current, TGridCoord Anchor);
		void ApplyRange(TGridCoord Current, TGridCoord Anchor);
		bool SelectInputCell(TGridCoord Current, bool Extend, std::optional<TGridCoord> Anchor = {});
		void ChangeAxis(bool Columns, int Count, int Fixed);
		void MoveAxis(bool Columns, int From, int To);
		void ScrollTo(TGridCoord);
		void RefreshGrid();
	};

	class TStringGrid : public TDrawGrid
	{
	public:
		DCL_API explicit TStringGrid(TConstructionKey);
		DCL_API std::wstring GetCell(int Col, int Row) const;
		DCL_API void SetCell(int Col, int Row, const std::wstring&);
		__declspec(property(get = GetCell, put = SetCell)) std::wstring Cells[][];
		DCL_API TStringList GetColumn(int Col) const;
		DCL_API void SetColumn(int Col, const TStringList&);
		DCL_API TStringList GetRowValues(int Row) const;
		DCL_API void SetRowValues(int Row, const TStringList&);
		__declspec(property(get = GetColumn, put = SetColumn)) TStringList Cols[];
		__declspec(property(get = GetRowValues, put = SetRowValues)) TStringList Rows[];
		DCL_API void* GetObject(int Col, int Row) const;
		DCL_API void SetObject(int Col, int Row, void*);
		__declspec(property(get = GetObject, put = SetObject)) void* Objects[][];
		using TIdentityClass = TStringGrid;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::wstring CellText(TGridCoord) const override;
		DCL_API void StoreText(TGridCoord, const std::wstring&) override;
	};
} // namespace Dcl
