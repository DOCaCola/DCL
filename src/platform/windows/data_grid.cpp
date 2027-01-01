#include "cold_code.hpp"
#include "control_input.hpp"
#include "grid_axis.hpp"
#include <dcl/compiled_form_values.hpp>
#include "color_mode.hpp"
#include "scroll_geometry.hpp"
#include "grid_pick_edit.hpp"
#include "control_access.hpp"
#include "data_grid_access.hpp"
#include <dcl/windows_grid_editors.hpp>
#include <dcl/windows_widgets.hpp>
#include "mask_pattern.hpp"
#include <dcl/windows_metadata_rows.hpp>
#include <commctrl.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <utility>
#include "callback_failure.hpp"
#include "utf_conversion.hpp"

namespace Dcl
{
	namespace Detail
	{
		struct TGridEntry
		{
			std::wstring Text;
			void* Object = nullptr;
			bool operator==(const TGridEntry&) const = default;
		};

		using TGridEntries = std::map<std::pair<int, int>, TGridEntry>; // Row first for form streaming.

		struct TDataGridModel
		{
			TGridAxis Columns{ 5, 1, 1, 64 }, Rows{ 5, 1, 1, 24 };
			TGridOptions Options = 31;
			TGridEntries Entries;

			void Check(TGridCoord P) const
			{
				Columns.Check(P.Col);
				Rows.Check(P.Row);
			}

			bool operator==(const TDataGridModel&) const = default;
		};

		struct TDrawGridData : TDataGridModel
		{
			explicit TDrawGridData(TDrawGrid& C)
				: Draw(C)
				, Select(C)
				, FixedCellClick(C)
				, SelectionChange(C)
				, TopLeft(C)
				, ColumnMoved(C)
				, RowMoved(C)
				, GetText(C)
				, SetText(C)
			{
			}

			int VerticalWheelResidual = 0, HorizontalWheelResidual = 0;
			bool UpdatingScrollBars = false;
			TGridCoord Current{ 1, 1 }, Anchor{ 1, 1 }, Editing{};
			HWND Editor{};
			TComponentPtr<TGridPickEdit> Pick;
			bool Ending = false;
			bool UsingEditButton = false;
			std::uint64_t StructureRevision = 1;
			enum class TGesture
			{
				None,
				Select,
				FixedClick,
				SizeColumn,
				SizeRow,
				MoveColumn,
				MoveRow
			} Gesture{};
			int StartIndex{}, StartPixel{}, StartSize{};
			TGridCoord PressedHeader;
			TEvent<TGridDrawArgs&> Draw;
			TEvent<TGridSelectArgs&> Select;
			TEvent<const TGridCoord&> FixedCellClick;
			TEvent<> SelectionChange, TopLeft;
			TEvent<const TGridMovedArgs&> ColumnMoved, RowMoved;
			TEvent<TGridEditArgs&> GetText, SetText;
		};
	} // namespace Detail

	namespace
	{
		bool Has(TGridOptions Options, TGridOption Flag)
		{
			return (Options & static_cast<unsigned>(Flag)) != 0;
		}

		void InvalidateGridCell(TDrawGrid& Grid, TGridCoord Cell)
		{
			if (const auto Window = Grid.GetHandle())
			{
				const auto Bounds = Grid.CellRect(Cell);
				RECT Client{}, Damage{};
				GetClientRect(Window, &Client);
				if (IntersectRect(&Damage, &Client, &Bounds))
					InvalidateRect(Window, &Damage, FALSE);
			}
		}

		// The cell area without its right and bottom grid lines.
		RECT CellContent(RECT Bounds, TGridOptions Options, bool Fixed)
		{
			if (Has(Options, Fixed ? TGridOption::FixedVertLine : TGridOption::VertLine))
				--Bounds.right;
			if (Has(Options, Fixed ? TGridOption::FixedHorzLine : TGridOption::HorzLine))
				--Bounds.bottom;
			return Bounds;
		}

		// The client pixels covered by the visible part of a selection.
		RECT SelectionBounds(const TDrawGrid& Grid, const TGridSelection& Selection)
		{
			const TGridCoord First{ std::max(Selection.First.Col, Grid.GetLeftCol()), std::max(Selection.First.Row, Grid.GetTopRow()) };
			if (First.Col > Selection.Last.Col || First.Row > Selection.Last.Row)
				return {};
			const auto TopLeft = Grid.CellRect(First), BottomRight = Grid.CellRect(Selection.Last);
			return { TopLeft.left, TopLeft.top, BottomRight.right, BottomRight.bottom };
		}

		int MovedIndex(int I, int From, int To)
		{
			if (I == From)
				return To;
			if (From < I && I <= To)
				return I - 1;
			if (To <= I && I < From)
				return I + 1;
			return I;
		}

		UINT GridDpi(const TDrawGrid& G)
		{
			return G.GetHandle() ? GetDpiForWindow(G.GetHandle()) : 96;
		}

		TStringList StringValues(const std::vector<std::wstring>& Values)
		{
			std::vector<std::wstring_view> Views(Values.begin(), Values.end());
			return TStringList(Views);
		}
	} // namespace

	TDrawGrid::TDrawGrid(TConstructionKey Key)
		: TCustomControl(Key)
		, Grid_(std::make_unique<Detail::TDrawGridData>(*this))
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 320, 120 });
	}

	TDrawGrid::~TDrawGrid() noexcept = default;

	TStringGrid::TStringGrid(TConstructionKey Key)
		: TDrawGrid(Key)
	{
	}

	void TDrawGrid::ChangeAxis(bool Columns, int Count, int Fixed)
	{
		CheckMutable();
		if (Count < 1 || Fixed < 0 || Fixed >= Count)
			throw std::invalid_argument("A grid axis requires a selectable cell.");
		auto& A = Columns ? Grid_->Columns : Grid_->Rows;
		if (Count == A.Count && Fixed == A.Fixed)
			return;
		EndEdit(false);
		++Grid_->StructureRevision;
		A.Count = Count;
		A.Fixed = Fixed;
		A.First = std::clamp(A.First, Fixed, Count - 1);
		A.Trim();
		std::erase_if(Grid_->Entries,
			[&](const auto& E)
			{
				return (Columns ? E.first.second : E.first.first) >= Count;
			});
		auto& Active = Columns ? Grid_->Current.Col : Grid_->Current.Row;
		Active = std::clamp(Active, Fixed, Count - 1);
		Grid_->Anchor = Grid_->Current;
		RefreshGrid();
		if (IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	int TDrawGrid::GetColCount() const
	{
		GetContext().CheckThread();
		return Grid_->Columns.Count;
	}

	int TDrawGrid::GetFixedCols() const
	{
		GetContext().CheckThread();
		return Grid_->Columns.Fixed;
	}

	int TDrawGrid::GetDefaultColWidth() const
	{
		GetContext().CheckThread();
		return Grid_->Columns.DefaultSize;
	}

	int TDrawGrid::GetLeftCol() const
	{
		GetContext().CheckThread();
		return Grid_->Columns.First;
	}

	int TDrawGrid::GetCol() const
	{
		GetContext().CheckThread();
		return Grid_->Current.Col;
	}

	void TDrawGrid::SetColCount(int N)
	{
		if (N < 1)
			throw std::invalid_argument("Grid count must be positive.");
		ChangeAxis(true, N, std::min(GetFixedCols(), N - 1));
	}

	void TDrawGrid::SetFixedCols(int N)
	{
		ChangeAxis(true, GetColCount(), N);
	}

	void TDrawGrid::SetDefaultColWidth(int N)
	{
		CheckMutable();
		if (N < 1)
			throw std::invalid_argument("Grid extent must be positive.");
		Grid_->Columns.DefaultSize = N;
		Grid_->Columns.SetSizes();
		RefreshGrid();
	}

	int TDrawGrid::GetColWidth(int I) const
	{
		GetContext().CheckThread();
		return Grid_->Columns.Size(I);
	}

	void TDrawGrid::SetColWidth(int I, int N)
	{
		CheckMutable();
		auto& A = Grid_->Columns;
		A.Check(I);
		if (N < 1)
			throw std::invalid_argument("Grid extent must be positive.");
		A.SetSize(I, N);
		RefreshGrid();
	}

	int TDrawGrid::GetRowCount() const
	{
		GetContext().CheckThread();
		return Grid_->Rows.Count;
	}

	int TDrawGrid::GetFixedRows() const
	{
		GetContext().CheckThread();
		return Grid_->Rows.Fixed;
	}

	int TDrawGrid::GetDefaultRowHeight() const
	{
		GetContext().CheckThread();
		return Grid_->Rows.DefaultSize;
	}

	int TDrawGrid::GetTopRow() const
	{
		GetContext().CheckThread();
		return Grid_->Rows.First;
	}

	int TDrawGrid::GetRow() const
	{
		GetContext().CheckThread();
		return Grid_->Current.Row;
	}

	void TDrawGrid::SetRowCount(int N)
	{
		if (N < 1)
			throw std::invalid_argument("Grid count must be positive.");
		ChangeAxis(false, N, std::min(GetFixedRows(), N - 1));
	}

	void TDrawGrid::SetFixedRows(int N)
	{
		ChangeAxis(false, GetRowCount(), N);
	}

	void TDrawGrid::SetDefaultRowHeight(int N)
	{
		CheckMutable();
		if (N < 1)
			throw std::invalid_argument("Grid extent must be positive.");
		Grid_->Rows.DefaultSize = N;
		Grid_->Rows.SetSizes();
		RefreshGrid();
	}

	int TDrawGrid::GetRowHeight(int I) const
	{
		GetContext().CheckThread();
		return Grid_->Rows.Size(I);
	}

	void TDrawGrid::SetRowHeight(int I, int N)
	{
		CheckMutable();
		auto& A = Grid_->Rows;
		A.Check(I);
		if (N < 1)
			throw std::invalid_argument("Grid extent must be positive.");
		A.SetSize(I, N);
		RefreshGrid();
	}

	TEvent<TGridDrawArgs&>& TDrawGrid::GetOnDrawCell()
	{
		return Grid_->Draw;
	}

	TEvent<TGridSelectArgs&>& TDrawGrid::GetOnSelectCell()
	{
		return Grid_->Select;
	}

	TEvent<const TGridCoord&>& TDrawGrid::GetOnFixedCellClick()
	{
		return Grid_->FixedCellClick;
	}

	TEvent<>& TDrawGrid::GetOnSelectionChange()
	{
		return Grid_->SelectionChange;
	}

	TEvent<>& TDrawGrid::GetOnTopLeftChanged()
	{
		return Grid_->TopLeft;
	}

	TEvent<const TGridMovedArgs&>& TDrawGrid::GetOnColumnMoved()
	{
		return Grid_->ColumnMoved;
	}

	TEvent<const TGridMovedArgs&>& TDrawGrid::GetOnRowMoved()
	{
		return Grid_->RowMoved;
	}

	TEvent<TGridEditArgs&>& TDrawGrid::GetOnGetEditText()
	{
		return Grid_->GetText;
	}

	TEvent<TGridEditArgs&>& TDrawGrid::GetOnSetEditText()
	{
		return Grid_->SetText;
	}

	TGridOptions TDrawGrid::GetOptions() const
	{
		GetContext().CheckThread();
		return Grid_->Options;
	}

	void TDrawGrid::SetOptions(TGridOptions Options)
	{
		CheckMutable();
		if (Options & ~65535u)
			throw std::invalid_argument("Unknown grid option.");
		if (!Has(Options, TGridOption::Editing))
			EndEdit(false);
		const auto Changed = Grid_->Options ^ Options;
		Grid_->Options = Options;
		if (!Has(Options, TGridOption::RangeSelect))
			Grid_->Anchor = Grid_->Current;
		RefreshGrid();
		if ((Changed & (TGridOption::RangeSelect | TGridOption::RowSelect)) && IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	}

	TGridSelection TDrawGrid::GetSelection() const
	{
		GetContext().CheckThread();
		const auto A = Grid_->Anchor, B = Grid_->Current;
		bool Rows = Has(GetOptions(), TGridOption::RowSelect);
		return { { Rows ? GetFixedCols() : std::min(A.Col, B.Col), std::min(A.Row, B.Row) },
			{ Rows ? GetColCount() - 1 : std::max(A.Col, B.Col), std::max(A.Row, B.Row) } };
	}

	RECT TDrawGrid::CellRect(TGridCoord P) const
	{
		GetContext().CheckThread();
		const auto Dpi = GridDpi(*this);
		auto& X = Grid_->Columns;
		auto& Y = Grid_->Rows;
		const int L = X.Offset(P.Col, Dpi), T = Y.Offset(P.Row, Dpi);
		if (L < 0 || T < 0)
			return {};
		return { L, T, L + std::min(INT_MAX - L, X.Pixels(P.Col, Dpi)), T + std::min(INT_MAX - T, Y.Pixels(P.Row, Dpi)) };
	}

	std::optional<TGridCoord> TDrawGrid::CellAt(TPixelPoint P) const
	{
		GetContext().CheckThread();
		const auto Dpi = GridDpi(*this);
		TGridCoord Cell{ Grid_->Columns.Hit(P.X, Dpi), Grid_->Rows.Hit(P.Y, Dpi) };
		if (Cell.Col < 0 || Cell.Row < 0)
			return {};
		return Cell;
	}

	void TDrawGrid::RefreshGrid()
	{
		if (!GetHandle() || Grid_->UpdatingScrollBars)
			return;
		const auto [LastCol, LastRow] = Detail::GridScrollLimits(GetHandle(), Grid_->Columns, Grid_->Rows, GridDpi(*this));
		// Showing or hiding a native bar synchronously changes the client area.
		const TComponentRef<TDrawGrid> Self(*this);
		Grid_->UpdatingScrollBars = true;
		Detail::PublishGridAxis(GetHandle(), Grid_->Columns, SB_HORZ, LastCol);
		if (!Self)
			return;
		Detail::PublishGridAxis(GetHandle(), Grid_->Rows, SB_VERT, LastRow);
		if (!Self)
			return;
		Grid_->UpdatingScrollBars = false;
		if (Grid_->Editor)
		{
			const auto R = CellContent(CellRect(Grid_->Editing), GetOptions(), false);
			if (Grid_->Pick)
				Detail::TControlAccess::SetViewPixelBounds(*Grid_->Pick, { R.left, R.top, R.right - R.left, R.bottom - R.top });
			else
				SetWindowPos(Grid_->Editor, nullptr, R.left, R.top, R.right - R.left, R.bottom - R.top, SWP_NOZORDER | SWP_NOACTIVATE);
		}
		Invalidate();
	}

	void TDrawGrid::ScrollTo(TGridCoord P)
	{
		CheckMutable();
		if (P.Col < GetFixedCols() || P.Col >= GetColCount() || P.Row < GetFixedRows() || P.Row >= GetRowCount())
			throw std::out_of_range("Grid scroll origin outside the data area.");
		const TGridCoord Before{ GetLeftCol(), GetTopRow() };
		if (P == Before)
			return;
		Grid_->Columns.First = P.Col;
		Grid_->Rows.First = P.Row;
		RefreshGrid();
		if (IsApplicationReady() && Before != TGridCoord{ GetLeftCol(), GetTopRow() })
			Grid_->TopLeft.Invoke();
	}

	void TDrawGrid::SetLeftCol(int I)
	{
		ScrollTo({ I, GetTopRow() });
	}

	void TDrawGrid::SetTopRow(int I)
	{
		ScrollTo({ GetLeftCol(), I });
	}

	bool TDrawGrid::SelectCell(TGridCoord P, bool Extend)
	{
		return SelectRange(P, Extend ? Grid_->Anchor : P);
	}

	bool TDrawGrid::SelectRange(TGridCoord P, TGridCoord Anchor)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		Grid_->Check(P);
		if (P.Col < GetFixedCols() || P.Row < GetFixedRows())
			return false;
		const TComponentRef<TDrawGrid> Self(*this);
		if (P != Grid_->Current && IsApplicationReady())
		{
			TGridSelectArgs Args{ P };
			Grid_->Select.Invoke(Args);
			if (!Self || !Args.Allow || P.Col >= GetColCount() || P.Row >= GetRowCount())
				return false;
			if (!EndEdit(true) || !Self)
				return false;
			if (P.Col < GetFixedCols() || P.Row < GetFixedRows() || P.Col >= GetColCount() || P.Row >= GetRowCount())
				return false;
		}
		if (Anchor.Col < GetFixedCols() || Anchor.Row < GetFixedRows() || Anchor.Col >= GetColCount() || Anchor.Row >= GetRowCount())
			return false;
		ApplyRange(P, Has(GetOptions(), TGridOption::RangeSelect) ? Anchor : P);
		return true;
	}

	void TDrawGrid::ApplyCellSelection(TGridCoord P, bool Extend)
	{
		ApplyRange(P, Extend && Has(GetOptions(), TGridOption::RangeSelect) ? Grid_->Anchor : P);
	}

	bool TDrawGrid::SelectInputCell(TGridCoord P, bool Extend, std::optional<TGridCoord> Anchor)
	{
		const TComponentRef<TDrawGrid> Self(*this);
		const auto Before = GetSelection();
		const bool Accepted = Anchor ? SelectRange(P, *Anchor) : SelectCell(P, Extend);
		if (Accepted && Self && GetSelection() != Before && IsApplicationReady())
			Grid_->SelectionChange.Invoke();
		return Accepted && Self;
	}

	void TDrawGrid::ApplyRange(TGridCoord P, TGridCoord Anchor)
	{
		const TComponentRef<TDrawGrid> Self(*this);
		const auto Before = GetSelection();
		const TGridCoord Origin{ GetLeftCol(), GetTopRow() };
		Grid_->Current = P;
		Grid_->Anchor = Anchor;
		if (GetHandle())
		{
			RECT Client{};
			GetClientRect(GetHandle(), &Client);
			const auto Reveal = [&](const Detail::TGridAxis& A, int I, int Limit)
			{
				if (I < A.First)
					return I;
				const auto Dpi = GridDpi(*this);
				if (static_cast<std::int64_t>(A.Offset(I, Dpi)) + A.Pixels(I, Dpi) <= Limit)
					return A.First;
				return A.OriginFor(I, Limit, Dpi);
			};
			ScrollTo({ Reveal(Grid_->Columns, P.Col, Client.right), Reveal(Grid_->Rows, P.Row, Client.bottom) });
		}
		if (Self)
		{
			// Without scrolling only the old and the new selection change.
			if (GetHandle() && Origin == TGridCoord{ GetLeftCol(), GetTopRow() })
			{
				const auto Old = SelectionBounds(*this, Before), New = SelectionBounds(*this, GetSelection());
				InvalidateRect(GetHandle(), &Old, FALSE);
				InvalidateRect(GetHandle(), &New, FALSE);
			}
			if (IsApplicationReady())
				PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		}
	}

	void TDrawGrid::SetCol(int I)
	{
		SelectCell({ I, GetRow() });
	}

	void TDrawGrid::SetRow(int I)
	{
		SelectCell({ GetCol(), I });
	}

	void TDrawGrid::MoveAxis(bool Columns, int From, int To)
	{
		CheckMutable();
		auto& A = Columns ? Grid_->Columns : Grid_->Rows;
		A.Check(From);
		A.Check(To);
		if ((From < A.Fixed) != (To < A.Fixed))
			throw std::invalid_argument("Cannot move across fixed grid headers.");
		if (From == To)
			return;
		TDispatchScope Dispatch(GetContext());
		const TComponentRef<TDrawGrid> Self(*this);
		if (!EndEdit(true) || !Self || From >= A.Count || To >= A.Count)
			return;
		std::map<int, int> Sizes;
		for (auto [I, N] : A.Overrides())
			Sizes.emplace(MovedIndex(I, From, To), N);
		Detail::TGridEntries Cells;
		for (const auto& [Key, Entry] : Grid_->Entries)
		{
			auto [R, C] = Key;
			auto& I = Columns ? C : R;
			I = MovedIndex(I, From, To);
			Cells.emplace(std::pair{ R, C }, Entry);
		}
		++Grid_->StructureRevision;
		Grid_->Entries.swap(Cells);
		A.SetSizes(std::move(Sizes));
		for (auto* P : { &Grid_->Current, &Grid_->Anchor })
		{
			auto& I = Columns ? P->Col : P->Row;
			I = MovedIndex(I, From, To);
		}
		RefreshGrid();
		if (IsApplicationReady())
			(Columns ? Grid_->ColumnMoved : Grid_->RowMoved).Invoke(TGridMovedArgs{ From, To });
	}

	void TDrawGrid::MoveColumn(int From, int To)
	{
		MoveAxis(true, From, To);
	}

	void TDrawGrid::MoveRow(int From, int To)
	{
		MoveAxis(false, From, To);
	}

	std::wstring TDrawGrid::CellText(TGridCoord) const
	{
		return {};
	}

	void TDrawGrid::StoreText(TGridCoord, const std::wstring&)
	{
	}

	std::wstring TStringGrid::GetCell(int C, int R) const
	{
		GetContext().CheckThread();
		Grid_->Check({ C, R });
		auto It = Grid_->Entries.find({ R, C });
		return It == Grid_->Entries.end() ? std::wstring{} : It->second.Text;
	}

	void TStringGrid::SetCell(int C, int R, const std::wstring& Text)
	{
		CheckMutable();
		Grid_->Check({ C, R });
		if (Text.find(L'\0') != Text.npos)
			throw std::invalid_argument("Grid text contains a null character.");
		const std::pair Key{ R, C };
		auto& Entries = Grid_->Entries;
		const auto It = Entries.lower_bound(Key);
		if (It == Entries.end() || It->first != Key)
		{
			if (Text.empty())
				return;
			Entries.emplace_hint(It, Key, Detail::TGridEntry{ Text });
		}
		else
		{
			if (It->second.Text == Text)
				return;
			if (Text.empty() && !It->second.Object)
				Entries.erase(It);
			else
				It->second.Text = Text;
		}
		InvalidateGridCell(*this, { C, R });
	}

	std::wstring TStringGrid::CellText(TGridCoord P) const
	{
		return GetCell(P.Col, P.Row);
	}

	void TStringGrid::StoreText(TGridCoord P, const std::wstring& Text)
	{
		SetCell(P.Col, P.Row, Text);
	}

	void* TStringGrid::GetObject(int C, int R) const
	{
		GetContext().CheckThread();
		Grid_->Check({ C, R });
		const auto It = Grid_->Entries.find({ R, C });
		return It == Grid_->Entries.end() ? nullptr : It->second.Object;
	}

	void TStringGrid::SetObject(int C, int R, void* Value)
	{
		CheckMutable();
		Grid_->Check({ C, R });
		auto& E = Grid_->Entries[{ R, C }];
		E.Object = Value;
		if (!Value && E.Text.empty())
			Grid_->Entries.erase({ R, C });
	}

	TStringList TStringGrid::GetColumn(int C) const
	{
		Grid_->Columns.Check(C);
		std::vector<std::wstring> Values;
		for (int R = 0; R < GetRowCount(); ++R)
			Values.push_back(GetCell(C, R));
		return StringValues(Values);
	}

	TStringList TStringGrid::GetRowValues(int R) const
	{
		Grid_->Rows.Check(R);
		std::vector<std::wstring> Values;
		for (int C = 0; C < GetColCount(); ++C)
			Values.push_back(GetCell(C, R));
		return StringValues(Values);
	}

	void TStringGrid::SetColumn(int C, const TStringList& V)
	{
		Grid_->Columns.Check(C);
		if (V.GetCount() > static_cast<std::size_t>(GetRowCount()))
			throw std::out_of_range("Too many column values.");
		for (int R = 0; R < GetRowCount(); ++R)
			SetCell(C, R, R < V.GetCount() ? V.GetValues()[R] : std::wstring{});
	}

	void TStringGrid::SetRowValues(int R, const TStringList& V)
	{
		Grid_->Rows.Check(R);
		if (V.GetCount() > static_cast<std::size_t>(GetColCount()))
			throw std::out_of_range("Too many row values.");
		for (int C = 0; C < GetColCount(); ++C)
			SetCell(C, R, C < V.GetCount() ? V.GetValues()[C] : std::wstring{});
	}

	void TDrawGrid::DrawCellContent(TGridDrawArgs& Cell)
	{
		auto Bounds = Cell.Bounds;
		Bounds.left += 3;
		Bounds.right -= 2;
		const auto Text = CellText(Cell.Cell);
		DrawTextW(Cell.Dc, Text.c_str(), static_cast<int>(Text.size()), &Bounds, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
	}

	std::optional<TContentColorDefaults> TDrawGrid::GetContentColorDefaults() const
	{
		return TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
	}

	void TDrawGrid::Paint(HDC Dc, const RECT& Update)
	{
		const TComponentRef<TDrawGrid> Self(*this);

		struct THeaderTheme
		{
			HTHEME Value;

			~THeaderTheme()
			{
				if (Value)
					CloseThemeData(Value);
			}
		} Theme{ ::Dcl::Detail::OpenColorTheme(GetHandle(), L"HEADER") };

		const auto Sel = GetSelection();
		const auto Flags = GetOptions();
		const bool RowSelect = Has(Flags, TGridOption::RowSelect), FocusSelected = RowSelect || Has(Flags, TGridOption::DrawFocusSelected);
		const bool GridFocused = GetFocus() == GetHandle();
		auto Next = [](int I, const Detail::TGridAxis& A)
		{
			return I + 1 == A.Fixed ? A.First : I + 1;
		};
		bool Below = false;
		for (int R = GetFixedRows() ? 0 : GetTopRow(); R < GetRowCount() && !Below; R = Next(R, Grid_->Rows))
		{
			for (int C = GetFixedCols() ? 0 : GetLeftCol(); C < GetColCount(); C = Next(C, Grid_->Columns))
			{
				const TGridCoord P{ C, R };
				RECT Bounds = CellRect(P), Clip{};
				if (Bounds.top >= Update.bottom)
				{
					Below = true;
					break;
				}
				if (Bounds.left >= Update.right)
					break;
				if (!IntersectRect(&Clip, &Bounds, &Update))
					continue;
				bool Fixed = C < GetFixedCols() || R < GetFixedRows();
				bool Selected = !Fixed && C >= Sel.First.Col && C <= Sel.Last.Col && R >= Sel.First.Row && R <= Sel.Last.Row;
				bool Focused = P == Grid_->Current && GridFocused;
				// The focused cell keeps the window color unless whole rows are selected or the grid draws it selected; the cell under the editor is plain.
				const bool Editing = Grid_->Editor && P == Grid_->Editing;
				const bool Highlight = Selected && !Editing && (!Focused || FocusSelected);
				const auto Where = CellContent(Bounds, Flags, Fixed);
				if (Fixed && Theme.Value)
					DrawThemeBackground(Theme.Value, Dc, HP_HEADERITEM,
						Grid_->Gesture == Detail::TDrawGridData::TGesture::FixedClick && Grid_->PressedHeader == P ? HIS_PRESSED : HIS_NORMAL,
						&Bounds, &Clip);
				else
					FillRect(Dc, &Where, ::Dcl::SystemColorBrush(Fixed ? COLOR_BTNFACE : Highlight ? COLOR_HIGHLIGHT : COLOR_WINDOW));
				::SetTextColor(Dc, ::Dcl::SystemColor(Fixed ? COLOR_BTNTEXT : Highlight ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
				SetBkMode(Dc, TRANSPARENT);
				TGridDrawArgs Args{ P, Dc, Where, Fixed, Selected, Focused };
				DrawCellContent(Args);
				if (!Self || R >= GetRowCount() || C >= GetColCount())
					return;
				if (Where.right < Bounds.right)
				{
					RECT Line{ Where.right, Bounds.top, Bounds.right, Bounds.bottom };
					FillRect(Dc, &Line, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
				}
				if (Where.bottom < Bounds.bottom)
				{
					RECT Line{ Bounds.left, Where.bottom, Bounds.right, Bounds.bottom };
					FillRect(Dc, &Line, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
				}
				if (IsApplicationReady())
				{
					const int Saved = SaveDC(Dc);
					IntersectClipRect(Dc, Clip.left, Clip.top, Clip.right, Clip.bottom);
					try
					{
						Grid_->Draw.Invoke(Args);
					}
					catch (...)
					{
						RestoreDC(Dc, Saved);
						throw;
					}
					RestoreDC(Dc, Saved);
					if (!Self || R >= GetRowCount() || C >= GetColCount())
						return;
				}
				if (Focused && !Editing && !RowSelect)
				{
					auto Frame = Where;
					InflateRect(&Frame, -1, -1);
					DrawFocusRect(Dc, &Frame);
				}
			}
		}
		// Selected rows get one focus frame around the whole selection.
		if (RowSelect && GridFocused)
		{
			auto Frame = CellContent(SelectionBounds(*this, Sel), Flags, false);
			InflateRect(&Frame, -1, -1);
			if (!IsRectEmpty(&Frame))
				DrawFocusRect(Dc, &Frame);
		}
	}

	namespace
	{
		constexpr UINT GridEditKey = WM_APP + 0x487;

		LRESULT CALLBACK GridEditorProc(HWND Window, UINT Msg, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
		{
			HWND Editor = reinterpret_cast<HWND>(Data);
			if (Msg == WM_COMMAND && HIWORD(W) == BN_CLICKED && LOWORD(W) == 1 && GetDlgItem(Editor, 1) == reinterpret_cast<HWND>(L))
			{
				SendMessageW(GetParent(Editor), GridEditKey, VK_F4, reinterpret_cast<LPARAM>(Editor));
				return 0;
			}
			if (Msg == WM_GETDLGCODE)
				return DefSubclassProc(Window, Msg, W, L) | DLGC_WANTALLKEYS;
			if (Msg == WM_KEYDOWN && (W == VK_ESCAPE || W == VK_RETURN || W == VK_TAB))
			{
				SendMessageW(GetParent(Editor), GridEditKey, W, reinterpret_cast<LPARAM>(Editor));
				return 0;
			}
			if (Msg == WM_KILLFOCUS)
			{
				HWND Next = reinterpret_cast<HWND>(W);
				COMBOBOXINFO Combo{ sizeof(Combo) };
				if (Next != Editor && !IsChild(Editor, Next) && !(GetComboBoxInfo(Editor, &Combo) && Next == Combo.hwndList))
					SendMessageW(GetParent(Editor), GridEditKey, 0, reinterpret_cast<LPARAM>(Editor));
			}
			if (Msg == WM_NCDESTROY)
				RemoveWindowSubclass(Window, GridEditorProc, 1);
			return DefSubclassProc(Window, Msg, W, L);
		}
	} // namespace

	bool TDrawGrid::CanEdit(TGridCoord P) const
	{
		return P.Col >= GetFixedCols() && P.Row >= GetFixedRows();
	}

	HWND TDrawGrid::CreateCellEditor(TGridCoord, const RECT& R, const std::wstring& Text)
	{
		// The editor covers the cell inside its grid lines without a frame of its own.
		const auto Window = CreateWindowExW(0, L"EDIT", Text.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, R.left, R.top, R.right - R.left,
			R.bottom - R.top, GetHandle(), nullptr, GetModuleHandleW(nullptr), nullptr);
		if (Window)
			SendMessageW(Window, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(2, 2));
		return Window;
	}

	bool TDrawGrid::ValidateEdit(TGridCoord, std::wstring&)
	{
		return true;
	}

	void TDrawGrid::EditButton(TGridCoord)
	{
	}

	bool TDrawGrid::BeginEdit()
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (Grid_->Editor)
			return true;
		auto P = Grid_->Current;
		if (!IsApplicationReady() || !GetHandle() || !GetEnabled() || !Has(GetOptions(), TGridOption::Editing) || !CanEdit(P))
			return false;
		const TComponentRef<TDrawGrid> Self(*this);
		TGridEditArgs Args{ P, CellText(P) };
		Grid_->GetText.Invoke(Args);
		if (!Self || Grid_->Current != P || !GetHandle())
			return false;
		auto Window = CreateCellEditor(P, CellContent(CellRect(P), GetOptions(), false), Args.Text);
		if (!Self || Grid_->Current != P || !GetHandle())
			return false;
		if (!Window)
			throw std::system_error(GetLastError(), std::system_category(), "Create grid editor");
		COMBOBOXINFO Info{ sizeof(Info) };
		const bool Combo = GetComboBoxInfo(Window, &Info) != FALSE;
		auto Editor = reinterpret_cast<DWORD_PTR>(Window);
		if (!SetWindowSubclass(Window, GridEditorProc, 1, Editor) || (Combo && !SetWindowSubclass(Info.hwndItem, GridEditorProc, 1, Editor)) ||
			(GetDlgItem(Window, 1) && !Combo && !SetWindowSubclass(GetDlgItem(Window, 1), GridEditorProc, 1, Editor)))
		{
			DestroyWindow(Window);
			throw std::runtime_error("Subclass grid editor");
		}
		if (Grid_->Pick)
			Grid_->Pick->Install();
		Grid_->Editing = P;
		Grid_->Editor = Window;
		SendMessageW(Window, WM_SETFONT, SendMessageW(GetHandle(), WM_GETFONT, 0, 0), TRUE);
		const auto TextWindow = Combo ? Info.hwndItem : Window;
		SendMessageW(TextWindow, EM_SETSEL, 0, -1);
		SetFocus(TextWindow);
		return true;
	}

	HWND TDrawGrid::GetEditorHandle() const
	{
		GetContext().CheckThread();
		return Grid_->Editor;
	}

	bool TDrawGrid::EndEdit(bool Commit)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		auto W = Grid_->Editor;
		if (!W || Grid_->Ending)
			return true;

		struct TEnd
		{
			bool& Flag;

			~TEnd()
			{
				Flag = false;
			}
		} Finish{ Grid_->Ending };

		Grid_->Ending = true;
		const TComponentRef<TDrawGrid> Self(*this);
		if (Commit)
		{
			std::wstring Text(static_cast<std::size_t>(GetWindowTextLengthW(W)) + 1, L'\0');
			Text.resize(GetWindowTextW(W, Text.data(), static_cast<int>(Text.size())));
			TGridEditArgs Args{ Grid_->Editing, std::move(Text) };
			if (!ValidateEdit(Args.Cell, Args.Text) || !Self)
				return false;
			Grid_->SetText.Invoke(Args);
			if (!Self || Grid_->Editor != W)
				return false;
			StoreText(Grid_->Editing, Args.Text);
		}
		if (!Self)
			return false;
		Grid_->Editor = nullptr;
		if (Grid_->Pick)
			Grid_->Pick.reset();
		else
			DestroyWindow(W);
		Invalidate();
		return true;
	}

	void TDrawGrid::ReleaseInteraction()
	{
		Grid_->Gesture = Detail::TDrawGridData::TGesture::None;
		if (auto W = std::exchange(Grid_->Editor, nullptr))
		{
			if (Grid_->Pick)
				Grid_->Pick.reset();
			else
				DestroyWindow(W);
		}
	}

	void TDrawGrid::CancelInteraction()
	{
		using G = Detail::TDrawGridData::TGesture;
		const auto Previous = std::exchange(Grid_->Gesture, G::None);
		if (Previous == G::FixedClick)
		{
			const auto Cell = Grid_->PressedHeader;
			if (Cell.Col < GetColCount() && Cell.Row < GetRowCount())
				InvalidateGridCell(*this, Cell);
		}
	}

	UINT TDrawGrid::GetDialogCode() const
	{
		return DLGC_WANTARROWS | DLGC_WANTCHARS | (Has(GetOptions(), TGridOption::Tabs) ? DLGC_WANTTAB : 0);
	}

	void TDrawGrid::PresentationChanged(const TPresentationChange& Change)
	{
		TCustomControl::PresentationChanged(Change);
		if ((Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
			RefreshGrid();
	}

	void TDrawGrid::Resize(TPixelSize Size)
	{
		TCustomControl::Resize(Size);
		RefreshGrid();
	}

	bool TDrawGrid::Input(const TCustomInput& V)
	{
		using K = TCustomInputKind;
		using G = Detail::TDrawGridData::TGesture;
		const auto P = V.ClientPosition;
		auto Hit = CellAt(P);
		if (V.Kind == K::PointerDown && V.Button == TPointerButton::Left && Hit)
		{
			const auto R = CellRect(*Hit);
			const int Grip = std::max(2, MulDiv(4, GridDpi(*this), 96));
			const bool HeaderRow = Hit->Row < GetFixedRows(), HeaderCol = Hit->Col < GetFixedCols();
			auto& M = *Grid_;
			if (HeaderRow && Has(GetOptions(), TGridOption::ColSizing) && R.right - P.X <= Grip)
				M.Gesture = G::SizeColumn;
			else if (HeaderCol && Has(GetOptions(), TGridOption::RowSizing) && R.bottom - P.Y <= Grip)
				M.Gesture = G::SizeRow;
			else if (HeaderRow && !HeaderCol && Has(GetOptions(), TGridOption::ColMoving))
				M.Gesture = G::MoveColumn;
			else if (HeaderCol && !HeaderRow && Has(GetOptions(), TGridOption::RowMoving))
				M.Gesture = G::MoveRow;
			else if ((HeaderRow && Has(GetOptions(), TGridOption::FixedRowClick)) || (HeaderCol && Has(GetOptions(), TGridOption::FixedColClick)))
			{
				M.Gesture = G::FixedClick;
				M.PressedHeader = *Hit;
				InvalidateGridCell(*this, *Hit);
			}
			else if (!HeaderCol && !HeaderRow)
			{
				// A press on the current cell opens its editor at once.
				const bool Again = *Hit == Grid_->Current && !V.Shift && Has(GetOptions(), TGridOption::Editing);
				if (!SelectInputCell(*Hit, V.Shift))
					return true;
				if (V.DoubleClick || Again)
				{
					BeginEdit();
					return true;
				}
				M.Gesture = G::Select;
			}
			else
				return false;
			bool X = M.Gesture == G::SizeColumn || M.Gesture == G::MoveColumn;
			M.StartIndex = X ? Hit->Col : Hit->Row;
			M.StartPixel = X ? P.X : P.Y;
			M.StartSize = X ? GetColWidth(Hit->Col) : GetRowHeight(Hit->Row);
			SetFocus(GetHandle());
			Detail::CaptureGesture(GetHandle());
			return true;
		}
		if ((V.Kind == K::PointerMove || (V.Kind == K::PointerUp && V.Button == TPointerButton::Left)) && Grid_->Gesture != G::None)
		{
			auto Gesture = Grid_->Gesture;
			if (Gesture == G::SizeColumn || Gesture == G::SizeRow)
			{
				const int Delta = (Gesture == G::SizeColumn ? P.X : P.Y) - Grid_->StartPixel;
				const int Size = std::max(1, Grid_->StartSize + MulDiv(Delta, 96, GridDpi(*this)));
				if (Gesture == G::SizeColumn)
					SetColWidth(Grid_->StartIndex, Size);
				else
					SetRowHeight(Grid_->StartIndex, Size);
			}
			else if (Hit && Gesture == G::Select && Has(GetOptions(), TGridOption::RangeSelect))
			{
				const TComponentRef<TDrawGrid> Self(*this);
				SelectInputCell(*Hit, true);
				if (!Self)
					return true;
			}
			if (V.Kind == K::PointerUp || (Gesture == G::FixedClick && Hit != Grid_->PressedHeader))
			{
				const bool Click = Gesture == G::FixedClick && Hit == Grid_->PressedHeader;
				const int From = Grid_->StartIndex;
				CancelInteraction();
				if (GetCapture() == GetHandle())
					ReleaseCapture();
				if (Click && IsApplicationReady())
					Grid_->FixedCellClick.Invoke(*Hit);
				else if (Hit && Gesture == G::MoveColumn && Hit->Col >= GetFixedCols())
					MoveColumn(From, Hit->Col);
				else if (Hit && Gesture == G::MoveRow && Hit->Row >= GetFixedRows())
					MoveRow(From, Hit->Row);
			}
			return true;
		}
		if (V.Kind == K::Wheel || V.Kind == K::HorizontalWheel)
		{
			const bool Horizontal = V.Kind == K::HorizontalWheel;
			if (Horizontal && !(GetWindowLongPtrW(GetHandle(), GWL_STYLE) & WS_HSCROLL))
				return false;
			auto& Residual = Horizontal ? Grid_->HorizontalWheelResidual : Grid_->VerticalWheelResidual;
			const auto Wheel = Detail::AccumulateScrollWheel(V.WheelDelta, Residual);
			Residual = Wheel.Residual;
			if (Wheel.Notches)
			{
				if (Horizontal)
					SetLeftCol(std::clamp(GetLeftCol() + Wheel.Notches, GetFixedCols(), GetColCount() - 1));
				else
					SetTopRow(std::clamp(GetTopRow() - Wheel.Notches * 3, GetFixedRows(), GetRowCount() - 1));
			}
			return true;
		}
		if (V.Kind == K::Character && V.Key >= 32 && V.Key != 127 && !V.Control && BeginEdit())
		{
			SendMessageW(Grid_->Editor, WM_CHAR, V.Key, 0);
			return true;
		}
		if (V.Kind != K::KeyDown)
			return false;
		TGridCoord Next = Grid_->Current;
		RECT Client{};
		GetClientRect(GetHandle(), &Client);
		const int Bottom = Grid_->Rows.Hit(Client.bottom - 1, GridDpi(*this));
		const int Page = std::max(1, (Bottom < 0 ? GetRowCount() : Bottom) - GetTopRow());
		switch (V.Key)
		{
			case VK_F2:
			case VK_RETURN:
				return BeginEdit();
			case VK_LEFT:
				--Next.Col;
				break;
			case VK_RIGHT:
				++Next.Col;
				break;
			case VK_UP:
				--Next.Row;
				break;
			case VK_DOWN:
				++Next.Row;
				break;
			case VK_PRIOR:
				Next.Row -= std::min(Next.Row, Page);
				break;
			case VK_NEXT:
				Next.Row += std::min(GetRowCount() - 1 - Next.Row, Page);
				break;
			case VK_HOME:
				Next.Col = GetFixedCols();
				if (V.Control)
					Next.Row = GetFixedRows();
				break;
			case VK_END:
				Next.Col = GetColCount() - 1;
				if (V.Control)
					Next.Row = GetRowCount() - 1;
				break;
			case VK_TAB:
				if (!Has(GetOptions(), TGridOption::Tabs))
					return false;
				Next.Col += V.Shift ? -1 : 1;
				if (Next.Col >= GetColCount() && Next.Row < GetRowCount() - 1)
				{
					Next.Col = GetFixedCols();
					++Next.Row;
				}
				else if (Next.Col < GetFixedCols() && Next.Row > GetFixedRows())
				{
					Next.Col = GetColCount() - 1;
					--Next.Row;
				}
				break;
			default:
				return false;
		}
		Next.Col = std::clamp(Next.Col, GetFixedCols(), GetColCount() - 1);
		Next.Row = std::clamp(Next.Row, GetFixedRows(), GetRowCount() - 1);
		SelectInputCell(Next, V.Shift && V.Key != VK_TAB);
		return true;
	}

	bool TDrawGrid::NativeMessage(UINT Msg, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if ((Msg == WM_SETFOCUS || Msg == WM_KILLFOCUS) && GetHandle())
		{
			// The focused cell and the focus frame depend on keyboard focus.
			const auto Area = SelectionBounds(*this, GetSelection());
			InvalidateRect(GetHandle(), &Area, FALSE);
			return false;
		}
		if (Msg == GridEditKey && Grid_->Editor == reinterpret_cast<HWND>(L))
		{
			const TComponentRef<TDrawGrid> Self(*this);
			if (W == VK_F4)
			{
				Grid_->UsingEditButton = true;
				try
				{
					EditButton(Grid_->Editing);
				}
				catch (...)
				{
					if (Self)
						Grid_->UsingEditButton = false;
					throw;
				}
				if (Self)
					Grid_->UsingEditButton = false;
				Result = 0;
				return true;
			}
			if (!W && Grid_->UsingEditButton)
			{
				Result = 0;
				return true;
			}
			const bool Ended = EndEdit(W != VK_ESCAPE);
			if (Ended && Self && W)
			{
				SetFocus(GetHandle());
				if (W == VK_TAB)
					Input(TCustomInput{ TCustomInputKind::KeyDown, {}, TPointerButton::None, VK_TAB });
			}
			Result = 0;
			return true;
		}
		if ((Msg != WM_HSCROLL && Msg != WM_VSCROLL) || L || !IsApplicationReady())
			return false;
		const bool X = Msg == WM_HSCROLL;
		auto& A = X ? Grid_->Columns : Grid_->Rows;
		const auto Next = Detail::GridScrollTarget(GetHandle(), X, A, W, Has(GetOptions(), TGridOption::ThumbTracking));
		if (!Next)
			return false;
		if (X)
			SetLeftCol(*Next);
		else
			SetTopRow(*Next);
		Result = 0;
		return true;
	}

	void Detail::TGridPeerAccess::Select(TDrawGrid& G, TGridCoord Cell, const TGridSelection& Result, TAccessibleOperation Operation)
	{
		const auto Before = G.GetSelection();
		if (Before == Result)
			return;
		if (Operation == TAccessibleOperation::Select)
		{
			G.SelectInputCell(Cell, false);
			return;
		}
		// Keep the current end of each axis when an edge is extended or trimmed.
		const bool Left = G.GetCol() == Before.First.Col, Top = G.GetRow() == Before.First.Row;
		TGridCoord Current{ Left ? Result.First.Col : Result.Last.Col, Top ? Result.First.Row : Result.Last.Row };
		TGridCoord Anchor{ Left ? Result.Last.Col : Result.First.Col, Top ? Result.Last.Row : Result.First.Row };
		if (Has(G.GetOptions(), TGridOption::RowSelect))
		{
			Current.Col = G.GetCol();
			Anchor.Col = Current.Col;
		}
		G.SelectInputCell(Current, true, Anchor);
	}

	std::uint64_t Detail::TGridPeerAccess::Revision(const TDrawGrid& C)
	{
		return C.Grid_->StructureRevision;
	}

	std::wstring Detail::TGridPeerAccess::Text(const TDrawGrid& C, TGridCoord P)
	{
		return C.CellText(P);
	}

	DCL_BEGIN_COLD_CODE
#include "data_grid_metadata.inc"
	DCL_END_COLD_CODE
#include "value_list.inc"

#include "value_editor.inc"
	DCL_BEGIN_COLD_CODE
#include "value_list_metadata.inc"
	DCL_END_COLD_CODE
} // namespace Dcl
