#include "cold_code.hpp"
#include "control_input.hpp"
#include <dcl/windows_data_grid.hpp>
#include <dcl/windows_colors.hpp>
#include <dcl/compiled_form_values.hpp>
#include "stored_grid_fields.hpp"
#include <dcl/windows_metadata_rows.hpp>
#include "grid_axis.hpp"
#include "calendar_math.hpp"
#include "cell_editors.hpp"
#include <dcl/windows_color_lists.hpp>
#include <dcl/windows_modern.hpp>
#include "color_mode.hpp"
#include "native_theme_access.hpp"
#include "native_tooltip.hpp"
#include "native_font_access.hpp"
#include <vssym32.h>
#include "scroll_geometry.hpp"
#include "accessibility_grid_parts.hpp"
#include "accessibility_native_peers.hpp"
#include "owned_forms_access.hpp"
#include "../../core/accessibility_access.hpp"
#include <utility>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <numeric>
#include <unordered_map>
#include <unordered_set>
#include <dcl/windows_checked_items.hpp>
#include "glyph_raster.hpp"
#include "tree_glyph.hpp"
#include "grid_tree_layout.hpp"
#include "grid_test_access.hpp"
#include "drag_image.hpp"
#include "hint_text.hpp"

namespace Dcl
{
#include "virtual_grid_values.inc"
#include "virtual_grid_filter.inc"
#include "command_root.hpp"

	namespace
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		thread_local HWND ScaleWindow;
		thread_local UINT TestDpi;
#endif
		UINT GridScale(HWND Window)
		{
#ifdef DCL_RUNTIME_INSTRUMENTED
			if (Window && Window == ScaleWindow)
				return TestDpi;
#endif
			return Window ? GetDpiForWindow(Window) : 96;
		}

		struct TGridDC
		{
			HWND W;
			HDC Dc;

			~TGridDC()
			{
				if (Dc)
					ReleaseDC(W, Dc);
			}
		};

		bool Contains(TGridSelection S, TGridCoord P)
		{
			return P.Col >= S.First.Col && P.Col <= S.Last.Col && P.Row >= S.First.Row && P.Row <= S.Last.Row;
		}

		// Subtract a rectangle without expanding ranges to individual cells.
		void Subtract(std::vector<TGridSelection>& Out, TGridSelection S, TGridSelection Cut)
		{
			auto A = S.First, B = S.Last;
			const int L = std::max(A.Col, Cut.First.Col), R = std::min(B.Col, Cut.Last.Col), T = std::max(A.Row, Cut.First.Row),
					  Bottom = std::min(B.Row, Cut.Last.Row);
			if (R < L || Bottom < T)
			{
				Out.push_back(S);
				return;
			}
			if (A.Row < T)
				Out.push_back({ A, { B.Col, T - 1 } });
			if (B.Row > Bottom)
				Out.push_back({ { A.Col, Bottom + 1 }, B });
			if (A.Col < L)
				Out.push_back({ { A.Col, T }, { L - 1, Bottom } });
			if (B.Col > R)
				Out.push_back({ { R + 1, T }, { B.Col, Bottom } });
		}
	}

#ifdef DCL_RUNTIME_INSTRUMENTED
	void Detail::TGridTestAccess::SetScale(HWND Window, UINT Dpi)
	{
		ScaleWindow = Window;
		TestDpi = Dpi;
	}
#endif
#include "virtual_grid_tip.inc"

	struct TDataGrid::TState
	{
		explicit TState(TDataGrid& G)
			: SelectionChange(G)
			, Scroll(G)
			, ColumnMoved(G)
			, SortCompare(G)
			, SortChange(G)
			, FilterChange(G)
			, HeaderButtonClick(G)
			, Expanding(G)
			, Expanded(G)
			, Collapsing(G)
			, Collapsed(G)
			, MeasureRow(G)
			, BeginEdit(G)
			, ValidateEdit(G)
			, EndEdit(G)
			, CellSpan(G)
			, CellState(G)
			, CellStyle(G)
			, DrawCell(G)
			, CellClick(G)
			, RowActivate(G)
			, ColumnClick(G)
			, ColumnRightClick(G)
			, ColumnResized(G)
			, Owner(G)
		{
		}

		std::shared_ptr<TDataGridSource> Source;
		std::shared_ptr<TDataGridRows> Stored;
		int SourceCount = 0;
		std::shared_ptr<const std::vector<int>> Base, Map;
		TFilters Filters;
		std::shared_ptr<TFilterPopup> Popup;
		int FilterColumn = 0;
		bool AllowFiltering = false;
		std::uint64_t FilterRevision = 1;

		bool CanFilter(int Col) const
		{
			return AllowFiltering && Column(Col).AllowFilter;
		}

		std::vector<TDataGridSortKey> Keys;
		std::optional<TDataGridSortKey> ManualIndicator;
		TEvent<TDataGridSortCompare&> SortCompare;
		TEvent<> SortChange, FilterChange;
		TEvent<TDataGridHeaderButton&> HeaderButtonClick;
		bool OpeningFilter = false;
		TEvent<TDataGridTreeChange&> Expanding;
		TEvent<const TDataGridTreeRow&> Expanded;
		TEvent<TDataGridTreeChange&> Collapsing;
		TEvent<const TDataGridTreeRow&> Collapsed;
		TEvent<TDataGridMeasureRow&> MeasureRow;
		TEvent<TDataGridBeginEdit&> BeginEdit;
		TEvent<TDataGridValidateEdit&> ValidateEdit;
		TEvent<const TDataGridEndEdit&> EndEdit;
		TEvent<TDataGridCellSpan&> CellSpan;
		TEvent<TDataGridCellState&> CellState;
		TEvent<TDataGridCellStyle&> CellStyle;
		TEvent<TDataGridDrawCell&> DrawCell;
		TEvent<const TDataGridEditCell&> CellClick, RowActivate;
		TEvent<int, bool&> ColumnClick;
		TEvent<int, TPixelPoint> ColumnRightClick;
		TEvent<int, int> ColumnResized;
		bool HeaderTabStop = false, LabelTips = true, LockFrozenColumns = false;
		int HeaderHintWidth = TControlHint::DefaultMaxWidth;
		int HeaderFocus = -1;
		TGridLabelTip Tip;
		int SearchColumn = -1;
		std::wstring Prefix;
		DWORD SearchTick = 0;
		std::unique_ptr<TEditing> Editing;
		TComponentRef<TDataGrid> Owner;

		struct TOverride
		{
			int Row, Height;
		};

		std::unordered_map<std::uint64_t, TOverride> Heights;
		bool AllowRowResize = false, Measuring = false;
		std::vector<int> Wrapped;
		int Guide = -1, StartY = 0, StartBottom = 0;
		std::uint64_t HeightRevision = 0;

		void ResetMeasurements()
		{
			++HeightRevision;
			Y.ClearMeasurements();
		}

		std::shared_ptr<TTree> Tree;
		int TreeColumn = 0;
		bool TreeLines = false;
		Detail::TTreeGlyphPainter Glyphs;
		std::vector<std::uint64_t> SelectedIds;

		// The source can reorder its records before notifying us. Retain identities
		// only for the rows that actually occupy pixels in the viewport.
		struct TVisibleRow
		{
			std::uint64_t Id;
			int Top, Bottom;
		};

		struct TPreviousView;
		std::vector<TVisibleRow> Viewport;
		void RememberFocus();
		std::optional<std::uint64_t> CurrentId, AnchorId, TopId;
		std::uint64_t ColumnRevision = 1;
		TDataGridColumns Columns;
		std::vector<int> Visible;
		std::vector<std::pair<int, TDataGridColumnKind>> Fields;
		Detail::TGridAxis X{ 0, 0, 0, 100 }, Y{ 1, 1, 1, 0 };
		TGridCoord LastOrigin{};
		TDataGridClipboardCopy ClipboardCopy = TDataGridClipboardCopy::Cells;
		TDataGridScrollMode SmoothScroll = TDataGridScrollMode::None;
		int CharacterWidth = 1;

		bool UsesPixels(bool Horizontal) const noexcept
		{
			return SmoothScroll == TDataGridScrollMode::Both ||
				SmoothScroll == (Horizontal ? TDataGridScrollMode::Horizontal : TDataGridScrollMode::Vertical);
		}

		// Each origin is relative to the first non-fixed cell, in this axis's scroll units.
		std::int64_t ScrollPosition(bool Horizontal, UINT Dpi) const
		{
			const auto& A = Horizontal ? X : Y;
			return UsesPixels(Horizontal) ? A.Position(Dpi) : A.First - A.Fixed;
		}

		struct TScrollOrigin
		{
			int Col, Row, Left, Top;

			bool Holding(int Fixed) const
			{
				return Fixed && (Col > Fixed || Left > 0);
			}
		};

		TScrollOrigin ScrollOrigin() const
		{
			return { X.First, Y.First, X.Inset, Y.Inset };
		}

		RECT FrozenDivider(UINT Dpi) const;
		void UpdateDivider(TScrollOrigin Previous) const;
		void FinishScroll(TScrollOrigin Previous, bool Input);
		struct TScrollRange;
		TScrollRange ScrollRange(bool Horizontal, UINT Dpi) const;

		TPixelSize Page{};
		HIMAGELIST NativeImages = nullptr;
		TPixelSize NativeImageSize{};
		int ImageStep = 0;
		TPixelSize ImageSize{};

		Detail::TGridTreeLayout TreeLayout(UINT Dpi) const
		{
			return { Dpi, ImageInset(TreeColumn) ? ImageSize.Width : 0 };
		}

		int ImageInset(int Col) const
		{
			return Column(Col).ImageField >= 0 ? ImageStep : 0;
		}

		std::int64_t WheelY = 0;
		void ScrollBy(std::int64_t DX, std::int64_t DY) const;
		bool Updating = false, RowSelect = false, MultiSelect = true;
		bool ShowIndicator = false, AllowUserToAddRows = false, HorizontalLines = true, VerticalLines = true;
		std::optional<std::uint64_t> NewId;
		std::vector<TDataGridValue> Footer;
		std::vector<TDataGridValue> Summarize(const std::shared_ptr<TDataGridSource>& Records, int Count, const auto& SourceIndex, const auto& Check,
			std::span<const int> Changed) const;

		TPixelSize Reserved(UINT Dpi) const
		{
			return { ShowIndicator ? MulDiv(24, Dpi, 96) : 0, Footer.empty() ? 0 : Y.Pixels(0, Dpi) };
		}

		bool GridLines = false, AlternatingRows = false;

		std::optional<TPixelPoint> Pointer;
		std::optional<TGridCoord> Hot;
		Detail::TNativeThemeLease Items, Header;

		void Measure(TDataGrid& Grid, HWND Window)
		{
			if (!Detail::TNativeFontAccess::HasView(Grid))
				return;
			const auto Dpi = GridScale(Window);
			auto& Themes = Detail::TNativeThemeAccess::Pool(Grid);
			using Lookup = Detail::TNativeThemeLookup;
			Items =
				Themes.Prepare(TDpi(Dpi), Detail::DarkModeEnabled() ? L"DarkMode_Explorer::ListView" : L"Explorer::ListView", Lookup::OptionalExact);
			if (Tree)
				Glyphs.Prepare(Themes, TDpi(Dpi));
			Header = Themes.Prepare(TDpi(Dpi), Detail::DarkModeEnabled() ? L"DarkMode_ItemsView::Header" : L"Header", Lookup::OptionalExact);

			TGridDC Lease{ Window, GetDC(Window) };

			if (!Lease.Dc)
				throw std::system_error(GetLastError(), std::system_category(), "Data grid metrics DC");
			auto SelectedFont = Detail::TNativeFontAccess::Select(Grid, Lease.Dc);
			TEXTMETRICW Metrics{};
			if (!GetTextMetricsW(Lease.Dc, &Metrics))
				throw std::system_error(GetLastError(), std::system_category(), "Data grid font metrics");
			CharacterWidth = Metrics.tmAveCharWidth;
			const int Height = Metrics.tmHeight + 2 * GetSystemMetricsForDpi(SM_CYEDGE, Dpi);
			SIZE Size{};
			if (Header)
				GetThemePartSize(Header->GetHandle(), Lease.Dc, HP_HEADERITEM, HIS_NORMAL, nullptr, TS_TRUE, &Size);
			int Heading = std::max<int>(Height, Size.cy);
			for (int Index : Visible)
			{
				const auto& C = Columns.Get(Index);
				if (!C.VerticalHeader)
					continue;
				SIZE Extent{};
				if (GetTextExtentPoint32W(Lease.Dc, C.Caption.c_str(), static_cast<int>(C.Caption.size()), &Extent))
					Heading = std::max(Heading, static_cast<int>(Extent.cx) + MulDiv(20, Dpi, 96));
			}
			TPixelSize Icon{};
			if (auto List = Grid.GetImages(); (NativeImages || List) &&
				std::ranges::any_of(Visible,
					[&](int I)
					{
						return Columns.Get(I).ImageField >= 0;
					}))
				Icon = NativeImages ? NativeImageSize : List.Get()->AcquireNativeView(TDpi(Dpi)).GetPixelSize();
			ImageSize = Icon;
			const int Step = Icon.Width ? Icon.Width + MulDiv(3, Dpi, 96) : 0;
			if (std::exchange(ImageStep, Step) != Step)
				ResetMeasurements();
			Y.SetMeasuredPixels(Heading, std::max(Height, Icon.Height));
		}

		std::uint64_t Revision = 1, SelectionRevision = 1, FocusRevision = 1;
		TGridCoord Current{ -1, -1 }, Anchor{ -1, -1 };
		// The current cell is always the span origin. Vertical navigation follows
		// the column through which the user entered that span.
		int EntryColumn = -1;
		std::optional<TGridCoord> Hit(TPixelPoint Point, TGridCoord* Addressed = nullptr) const;
		TGridCoord EntryAddress(TGridCoord Cell) const;
		bool StepRow(TGridCoord& Target, int Direction) const;
		std::vector<TGridSelection> Selection, DragBase;
		bool AddRange = false, RemoveRange = false;
		bool Activating = false;
		TGridCoord PressedCell{};
		std::uint64_t PressRevision = 0;
		int Preview = -1;
		enum class TDrag
		{
			None,
			Graphic,
			Cells,
			Filter,
			RowResize,
			Resize,
			Heading
		} Drag{};
		int Pressed = -1, StartX = 0, StartWidth = 0;
		Detail::TDragImage Ghost;
		RECT DropLine{};
		void BeginHeadingDrag(TDataGrid&, const RECT&);
		void ClearHeadingDrag(HWND);
		void MoveHeading(TPixelPoint Point);
		int ColumnDropTarget(int Pixel, RECT& Line) const;
		int VerticalWheel = 0, HorizontalWheel = 0;
		TEvent<> SelectionChange;
		TEvent<TDataGridScrollMode> Scroll;
		TEvent<const TGridMovedArgs&> ColumnMoved;

		void ResetDrag()
		{
			Drag = TDrag::None;
			Guide = Preview = Pressed = -1;
			AddRange = RemoveRange = false;
			DragBase.clear();
		}

		const TDataGridColumn& Column(int Index) const
		{
			return Columns.Get(Visible.at(Index));
		}

		int SearchFieldColumn() const
		{
			return SearchColumn >= 0 ? SearchColumn : (Tree && TreeColumn < X.Count ? TreeColumn : 0);
		}

		TGridCoord KeyboardCell() const
		{
			return HeaderFocus >= 0 ? TGridCoord{ HeaderFocus, -1 } : Current;
		}

		bool Selected(TGridCoord P) const
		{
			return std::ranges::any_of(Selection,
				[&](auto R)
				{
					return Contains(R, P);
				});
		}

		TDataGridCellState StateOf(TDataGridEditCell P)
		{
			const auto& C = Column(P.Cell.Col);
			TDataGridCellState Result{ P, C.Enabled, C.Selectable, C.Empty };
			if (CellState.GetBindingKind() != TEventBindingKind::Empty && Owner.Get()->IsApplicationReady())
				CellState.Invoke(Result);
			return Result;
		}

		void ResetSelection()
		{
			Selection.clear();
			Current = Anchor = X.Count && Y.Count > 1 ? TGridCoord{ 0, 0 } : TGridCoord{ -1, -1 };
			EntryColumn = Current.Col;
			if (Current.Col >= 0)
				Selection.push_back({ Current, { RowSelect ? X.Count - 1 : 0, 0 } });
		}
	};

	namespace
	{
		using TFace = TDataGridPresentation;
		constexpr TContentColorDefaults GridColors{ TSystemColor::Window, TSystemColor::WindowText };
		bool DirectInput(TFace Face);
	}

#include "virtual_grid_cells.inc"
#include "virtual_grid_edit.inc"
#include "virtual_grid_rows.inc"

	TDataGrid::TDataGrid(TConstructionKey Key)
		: TCustomControl(Key, TCustomPaintStyle::Opaque)
		, Data_(std::make_unique<TState>(*this))
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 360, 180 });
	}

	TDataGrid::~TDataGrid() noexcept = default;

	TEvent<const TDataGridEditCell&>& TDataGrid::GetOnCellClick()
	{
		return Data_->CellClick;
	}

	DWORD TDataGrid::AdditionalWindowStyle() const noexcept
	{
		return WS_HSCROLL | WS_VSCROLL | WS_CLIPCHILDREN;
	}

	std::optional<TContentColorDefaults> TDataGrid::GetContentColorDefaults() const
	{
		return GridColors;
	}

	TDataGridColumns TDataGrid::GetColumns() const
	{
		GetContext().CheckThread();
		return Data_->Columns;
	}

	void TDataGrid::SetColumns(const TDataGridColumns& Updated)
	{
		CheckMutable();
		ValidateDataGridColumns(Updated);
		if (Updated == Data_->Columns)
			return;
		const TComponentRef<TDataGrid> Self(*this);
		CancelEdit();
		if (!Self)
			return;
		if (Data_->Stored)
			Data_->Stored->Data_->SetFields(Updated);
		Data_->Columns = Updated;
		ColumnsChanged();
	}

	void TDataGrid::ColumnsChanged(bool FollowField)
	{
		auto& S = *Data_;
		S.Prefix.clear();
		S.HeaderFocus = -1;
		const auto Before = std::exchange(S.Fields, {});
		const int Left = S.X.First, Inset = S.X.Inset;
		S.Visible.clear();
		S.Wrapped.clear();
		S.ResetMeasurements();
		int Fixed = 0;
		for (int I = 0; I < static_cast<int>(S.Columns.GetCount()); ++I)
		{
			const auto& C = S.Columns.Get(I);
			if (!C.Visible)
				continue;
			if (C.WordWrap && C.Presentation == TFace::Text)
				S.Wrapped.push_back(static_cast<int>(S.Visible.size()));
			S.Visible.push_back(I);
			S.Fields.emplace_back(C.Field < 0 ? I : C.Field, C.Kind);
			if (C.Frozen)
				++Fixed;
		}
		S.X = Detail::TGridAxis(static_cast<int>(S.Visible.size()), Fixed, Fixed, 100);
		for (int I = 0; I < S.X.Count; ++I)
			S.X.SetSize(I, S.Column(I).Width);
		// Match repeated fields by occurrence. Formatting alone needs no row work.
		std::vector<int> Next(Before.size(), -1), Previous(S.X.Count, -1);
		for (int I = 0; I < static_cast<int>(Before.size()); ++I)
		{
			for (int J = 0; J < S.X.Count; ++J)
			{
				if (Previous[J] < 0 && S.Fields[J].first == Before[I].first)
				{
					Next[I] = J;
					Previous[J] = I;
					break;
				}
			}
		}
		const auto Move = [&](int I)
		{
			return I >= 0 && I < static_cast<int>(Next.size()) ? Next[I] : -1;
		};
		if (!FollowField)
			S.X.First = Left;
		else if (Move(Left) >= Fixed)
			S.X.First = Move(Left);
		if (S.X.First == Move(Left))
			S.X.Inset = Inset;
		const TComponentRef<TDataGrid> Self(*this);
		if (S.Fields == Before)
		{
			if (S.AllowFiltering)
			{
				FilterButtonsChanged();
				if (!Self)
					return;
			}
			RememberSelection();
			RefreshFooter();
			if (Self)
				UpdateLayout();
			return;
		}
		++S.ColumnRevision;
		S.FilterColumn = std::max(0, Move(S.FilterColumn));
		if (!Before.empty() && S.TreeColumn < static_cast<int>(Before.size()))
			S.TreeColumn = std::max(0, Move(S.TreeColumn));
		if (S.ManualIndicator && (S.ManualIndicator->Column = Move(S.ManualIndicator->Column)) < 0)
			S.ManualIndicator.reset();
		const auto Retired = [&](auto& Key)
		{
			const int Old = Key.Column;
			Key.Column = Move(Old);
			return Key.Column < 0 || S.Fields[Key.Column].second != Before[Old].second;
		};
		const auto LostKeys = std::erase_if(S.Keys, Retired);
		const auto LostFilters = std::erase_if(S.Filters.Columns, Retired);
		if (Before.empty() || S.Fields.empty())
		{
			S.ResetSelection();
			++S.SelectionRevision;
		}
		else
		{
			std::vector<TGridSelection> Reordered;
			bool Changed = false;
			for (auto R : S.Selection)
			{
				if (S.RowSelect)
				{
					R.Last.Col = S.X.Count - 1;
					Reordered.push_back(R);
					continue;
				}
				int Kept = 0;
				for (int C = 0; C < S.X.Count; ++C)
				{
					if (Previous[C] < R.First.Col || Previous[C] > R.Last.Col)
						continue;
					++Kept;
					if (!Reordered.empty() && Reordered.back().Last.Col == C - 1 && Reordered.back().First.Row == R.First.Row &&
						Reordered.back().Last.Row == R.Last.Row)
						Reordered.back().Last.Col = C;
					else
						Reordered.push_back({ { C, R.First.Row }, { C, R.Last.Row } });
				}
				Changed |= Kept != R.Last.Col - R.First.Col + 1;
			}
			if (Changed)
				++S.SelectionRevision;
			S.Selection = std::move(Reordered);
			if (S.Current.Col >= 0)
			{
				const int Col = Move(S.Current.Col);
				if (Col >= 0)
					S.Current.Col = Col;
				else if (!S.Selection.empty())
					S.Current = S.Selection.front().First;
				else
					S.Current.Col = std::min(S.Current.Col, S.X.Count - 1);
				S.EntryColumn = Col >= 0 ? Move(S.EntryColumn) : S.Current.Col;
				if (Move(S.Anchor.Col) < 0)
					S.Anchor = S.Current;
				else
					S.Anchor.Col = Move(S.Anchor.Col);
			}
		}
		++S.Revision;
		RememberSelection();
		if (LostKeys || LostFilters)
			ApplyRows(S.Source, S.SourceCount, S.Base, S.Keys, S.Filters, false);
		else
		{
			RefreshFooter();
			if (Self)
				PublishStructure();
		}
	}

	void TDataGrid::StructureChanged()
	{
		auto& S = *Data_;
		++S.Revision;
		++S.SelectionRevision;
		S.ResetSelection();
		RememberSelection();
		PublishStructure();
	}

	bool TDataGrid::EndRowInteraction()
	{
		auto& S = *Data_;
		const TComponentRef<TDataGrid> Self(*this);
		if (S.Popup)
		{
			CloseFilter();
			if (!Self)
				return false;
		}
		using D = TState::TDrag;
		// Header tracking belongs to the column layout and survives changes to the rows.
		const bool Header = S.Drag == D::Resize || S.Drag == D::Heading || S.Drag == D::Filter;
		if (S.Drag != D::None && (!Header || S.PressRevision != S.ColumnRevision))
		{
			CancelInteraction();
			if (GetHandle() && GetCapture() == GetHandle())
				ReleaseCapture();
			if (!Self)
				return false;
		}
		return true;
	}

	void TDataGrid::PublishStructure()
	{
		if (!EndRowInteraction())
			return;
		const TComponentRef<TDataGrid> Self(*this);
		UpdateLayout();
		if (Self && !GetHandle())
			RememberTop();
		if (Self && IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	std::shared_ptr<TDataGridSource> TDataGrid::GetSource() const
	{
		GetContext().CheckThread();
		return Data_->Source;
	}

#include "virtual_grid_order.inc"

#ifdef DCL_RUNTIME_INSTRUMENTED
	std::size_t Detail::TStoredGridTestAccess::RowStateEntries(const TDataGrid& Grid)
	{
		const auto& S = *Grid.Data_;
		return S.Heights.size() + (S.Tree ? S.Tree->Nodes.size() : 0);
	}
#endif

#include "virtual_grid_popup.inc"
#include "virtual_grid_graphics.inc"

	bool TDataGrid::IsNewRow(int Row) const
	{
		GetContext().CheckThread();
		return Data_->NewId && Row == GetRowCount() - 1;
	}

	int TDataGrid::GetSourceRow(int Row) const
	{
		GetContext().CheckThread();
		if (Row < 0 || Row >= GetRowCount())
			throw std::out_of_range("Invalid display row.");
		if (IsNewRow(Row))
			return Data_->SourceCount;
		if (Data_->Tree)
			return Data_->Tree->At(Row).Source;
		return Data_->Map ? (*Data_->Map)[Row] : Row;
	}

	std::uint64_t TDataGrid::GetRowId(int Row) const
	{
		const auto R = GetSourceRow(Row);
		return IsNewRow(Row) ? *Data_->NewId : GetSource()->GetRowId(R);
	}

	int TDataGrid::GetRowCount() const
	{
		GetContext().CheckThread();
		return Data_->Y.Count - 1;
	}

	int TDataGrid::GetColCount() const
	{
		GetContext().CheckThread();
		return Data_->X.Count;
	}

	void TDataGrid::ReadValue(TGridCoord P, TDataGridValue& Value) const
	{
		const auto& S = *Data_;
		const auto& C = S.Column(P.Col);
		Value.Clear();
		if (IsNewRow(P.Row))
			return;
		const auto Source = S.Source;
		Source->GetValue(GetSourceRow(P.Row), C.Field < 0 ? S.Visible[P.Col] : C.Field, Value);
	}

	std::wstring TDataGrid::GetDisplayText(TGridCoord P) const
	{
		GetContext().CheckThread();
		const auto& S = *Data_;
		P = Origin(P);
		if (P.Row >= 0 && (S.CellState.GetBindingKind() != TEventBindingKind::Empty ? GetCellState(P).Empty : S.Column(P.Col).Empty))
			return {};
		const auto Records = S.Columns;
		const auto& Column = Records.Get(S.Visible.at(P.Col));
		if (P.Row == -1)
			return Column.Caption;
		TDataGridValue V;
		ReadValue(P, V);
		return std::wstring(TGridFormatter{}.Display(Column, V));
	}

	int TDataGrid::GetDefaultRowHeight() const
	{
		GetContext().CheckThread();
		return Data_->Y.DefaultSize;
	}

	void TDataGrid::SetDefaultRowHeight(int Height)
	{
		CheckMutable();
		if (Height < 0)
			throw std::invalid_argument("Invalid default row height.");
		Data_->Heights.clear();
		++Data_->HeightRevision;
		Data_->Y.DefaultSize = Height;
		Data_->Y.SetSizes();
		UpdateLayout();
	}

#include "virtual_grid_heights.inc"

	int TDataGrid::GetColWidth(int Col) const
	{
		GetContext().CheckThread();
		return Data_->X.Size(Col);
	}

	void TDataGrid::SetColWidth(int Col, int Width)
	{
		CheckMutable();
		auto& S = *Data_;
		S.X.Check(Col);
		if (Width < S.Column(Col).MinWidth)
			throw std::invalid_argument("Column width below minimum.");
		if (Width == S.X.Size(Col))
			return;
		const auto Old = S.Columns.GetValues();
		std::vector<TDataGridColumn> Updated(Old.begin(), Old.end());
		Updated[S.Visible[Col]].Width = Width;
		S.Columns = TDataGridColumns(Updated);
		S.X.SetSize(Col, Width);
		S.ResetMeasurements();
		UpdateLayout();
	}

	void TDataGrid::MoveColumn(int From, int To)
	{
		ReorderColumn(From, To, false);
	}

	void TDataGrid::ReorderColumn(int From, int To, bool InputChange)
	{
		CheckMutable();
		auto& S = *Data_;
		S.X.Check(From);
		S.X.Check(To);
		if (From == To)
			return;
		const TComponentRef<TDataGrid> Alive(*this);
		if (!CommitEdit() || !Alive)
			return;
		if (S.Column(From).Frozen != S.Column(To).Frozen)
			throw std::invalid_argument("Columns cannot cross the frozen boundary.");
		const auto Old = S.Columns.GetValues();
		std::vector<TDataGridColumn> Updated(Old.begin(), Old.end());
		for (int I = 0; I < static_cast<int>(Updated.size()); ++I)
			if (Updated[I].Field == -1)
				Updated[I].Field = I;
		const int Step = From < To ? 1 : -1;
		for (int I = From; I != To; I += Step)
			std::swap(Updated[S.Visible[I]], Updated[S.Visible[I + Step]]);
		S.Columns = TDataGridColumns(Updated);
		const TComponentRef<TDataGrid> Self(*this);
		ColumnsChanged(false);
		if (InputChange && Self && IsApplicationReady())
			S.ColumnMoved.Invoke(TGridMovedArgs{ From, To });
	}

	TEvent<const TGridMovedArgs&>& TDataGrid::GetOnColumnMoved()
	{
		return Data_->ColumnMoved;
	}

	TEvent<>& TDataGrid::GetOnSelectionChange()
	{
		return Data_->SelectionChange;
	}

	int TDataGrid::GetTopRow() const
	{
		GetContext().CheckThread();
		return Data_->Y.First - 1;
	}

	int TDataGrid::GetLeftCol() const
	{
		GetContext().CheckThread();
		return Data_->X.First;
	}

#include "virtual_grid_scroll.inc"

	void TDataGrid::SetTopRow(int Row)
	{
		GetSourceRow(Row);
		if (Data_->UsesPixels(false) && GetHandle())
		{
			const auto Dpi = GridScale(GetHandle());
			ScrollViewport(Data_->ScrollPosition(true, Dpi), Data_->Y.Prefix(Row + 1, Dpi) - Data_->Y.Prefix(1, Dpi));
			return;
		}
		ScrollTo({ GetLeftCol(), Row + 1 });
	}

	void TDataGrid::SetLeftCol(int Col)
	{
		GetContext().CheckThread();
		Data_->X.Check(Col);
		if (Col < Data_->X.Fixed)
			throw std::invalid_argument("Frozen column cannot be the scroll origin.");
		if (Data_->UsesPixels(true) && GetHandle())
		{
			const auto Dpi = GridScale(GetHandle());
			ScrollViewport(Data_->X.Prefix(Col, Dpi) - Data_->X.Prefix(Data_->X.Fixed, Dpi), Data_->ScrollPosition(false, Dpi));
			return;
		}
		ScrollTo({ Col, Data_->Y.First });
	}

	RECT TDataGrid::DataArea() const
	{
		RECT R{};
		GetClientRect(GetHandle(), &R);
		const auto Dpi = GridScale(GetHandle());
		const auto Fixed = Data_->Reserved(Dpi);
		R.left = Fixed.Width;
		R.bottom = std::max<LONG>(0, R.bottom - Fixed.Height);
		return R;
	}

	void TDataGrid::UpdateLayout(bool Redraw)
	{
		auto W = GetHandle();
		auto& S = *Data_;
		if (!W || S.Updating)
			return;
		const TComponentRef<TDataGrid> Self(*this);
		if (Redraw)
			S.Tip.Hide();
		const auto Previous = S.ScrollOrigin();
		S.Measure(*this, W);
		auto Area = DataArea();
		const auto Dpi = GridScale(W);
		const int Height = Area.bottom + ((GetWindowLongPtrW(W, GWL_STYLE) & WS_HSCROLL) ? GetSystemMetricsForDpi(SM_CYHSCROLL, Dpi) : 0);
		const int RowsHeight = Height - S.Y.Pixels(0, Dpi);
		if (!MeasureRows(S.Y.First, 1, GridEnd(RowsHeight, S.Y.Inset)))
			return;
		if (S.Y.First > 1 && S.Y.First >= S.Y.OriginFor(S.Y.Count - 1, Height, GridScale(W)) && !MeasureRows(S.Y.Count - 1, -1, RowsHeight))
			return;
		S.Updating = true;
		if (S.SmoothScroll != TDataGridScrollMode::None)
			PublishViewport();
		else
		{
			S.LastOrigin = Detail::GridScrollLimits(W, S.X, S.Y, Dpi, S.Reserved(Dpi));
			Detail::PublishGridAxis(W, S.X, SB_HORZ, S.LastOrigin.Col);
			if (!Self)
				return;
			Detail::PublishGridAxis(W, S.Y, SB_VERT, S.LastOrigin.Row);
		}
		if (!Self)
			return;
		S.Updating = false;
		if (Redraw)
			ViewportChanged(true);
		else
			// A source refresh compares both viewports after the scroll limits have settled.
			S.UpdateDivider(Previous);
	}

	void TDataGrid::ViewportChanged(bool Redraw)
	{
		auto& S = *Data_;
		const auto Self = S.Owner;
		const bool WasHeading = S.Hot && S.Hot->Row < 0;
		RememberTop();
		TrackHot(S.Pointer);
		PositionEditor();
		if (!Self)
			return;
		if (Redraw)
			Invalidate();
		if (WasHeading || (S.Hot && S.Hot->Row < 0))
			RefreshHint();
	}

	void TDataGrid::ScrollTo(TGridCoord P, bool InputChange)
	{
		Data_->Tip.Hide();
		CheckMutable();
		auto& S = *Data_;
		auto W = GetHandle();
		if (!W)
		{
			S.X.First = P.Col;
			S.Y.First = P.Row;
			RememberTop();
			return;
		}
		if (S.SmoothScroll != TDataGridScrollMode::None)
		{
			const auto Dpi = GridScale(W);
			ScrollViewport(
				S.UsesPixels(true) ? S.X.Position(Dpi) : P.Col - S.X.Fixed, S.UsesPixels(false) ? S.Y.Position(Dpi) : P.Row - S.Y.Fixed, InputChange);
			return;
		}
		const auto Previous = S.ScrollOrigin();
		P.Col = std::clamp(P.Col, S.X.Fixed, S.LastOrigin.Col);

		const auto Dpi = GridScale(W);
		auto Area = DataArea();
		bool Publish = false;
		if (P.Row != S.Y.First && S.Y.Count > 1)
		{
			P.Row = std::clamp(P.Row, 1, S.Y.Count - 1);
			if (P.Row >= S.LastOrigin.Row && !MeasureRows(S.Y.Count - 1, -1, Area.bottom - S.Y.Pixels(0, Dpi)))
				return;
			if (!MeasureRows(P.Row, 1, Area.bottom - S.Y.Pixels(0, Dpi)))
				return;
			const auto Limit = Detail::GridScrollLimits(W, S.X, S.Y, Dpi, S.Reserved(Dpi));
			if (Limit.Row != S.LastOrigin.Row)
			{
				S.LastOrigin = Limit;
				Publish = true;
			}
		}
		P.Row = std::clamp(P.Row, S.Y.Fixed, S.LastOrigin.Row);
		const auto Shift = [&](Detail::TGridAxis& A, int Next, bool Horizontal)
		{
			if (A.First == Next)
				return;
			auto R = Area;
			if (Horizontal)
				R.bottom += S.Reserved(Dpi).Height;
			else
				R.left = 0;
			auto& Edge = Horizontal ? R.left : R.top;
			Edge = static_cast<LONG>(std::min<std::int64_t>(INT_MAX, Edge + A.Prefix(A.Fixed, Dpi)));
			const auto Delta = A.Prefix(A.First, Dpi) - A.Prefix(Next, Dpi);
			A.First = Next;
			if (Horizontal || !Publish)
				SetScrollPos(W, Horizontal ? SB_HORZ : SB_VERT, Next, TRUE);
			ShiftGridPixels(W, R, Horizontal, Delta, S.CellSpan.GetBindingKind() != TEventBindingKind::Empty);
		};
		Shift(S.X, P.Col, true);
		Shift(S.Y, P.Row, false);
		if (Publish)
			Detail::PublishGridAxis(W, S.Y, SB_VERT, S.LastOrigin.Row);
		S.Y.TrimMeasurements(std::max<LONG>(1, Area.bottom));
		S.FinishScroll(Previous, InputChange);
	}

	RECT TDataGrid::CellRect(TGridCoord P) const
	{
		GetContext().CheckThread();
		const auto& S = *Data_;
		const auto Dpi = GridScale(GetHandle());
		if (P.Row < -1 || P.Row >= GetRowCount())
			throw std::out_of_range("Invalid display row.");
		if (P.Row >= 0 && S.CellSpan.GetBindingKind() != TEventBindingKind::Empty)
			return SpanRect(GetCellSpan(P));
		int X = S.X.Offset(P.Col, Dpi), Y = S.Y.Offset(P.Row + 1, Dpi);
		if ((P.Col >= S.X.Fixed && P.Col < S.X.First) || (P.Row >= 0 && P.Row + 1 < S.Y.First))
			return {};
		X = GridEnd(X, S.Reserved(Dpi).Width);
		return { X, Y, GridEnd(X, S.X.Pixels(P.Col, Dpi)), GridEnd(Y, S.Y.Pixels(P.Row + 1, Dpi)) };
	}

	void TDataGrid::InvalidateCell(TGridCoord Cell)
	{
		const auto Bounds = CellRect(Cell);
		if (Data_->Tip.Window && Data_->Hot == Cell)
			Data_->Tip.Hide();
		const auto W = GetHandle();
		if (!W || IsRectEmpty(&Bounds))
			return;
		RECT Damage{};
		const auto Client = CellArea(Cell);
		if (IntersectRect(&Damage, &Client, &Bounds))
			InvalidateRect(W, &Damage, FALSE);
	}

	void TDataGrid::InvalidateRow(int Row)
	{
		if (Row < -1 || Row >= GetRowCount())
			throw std::out_of_range("Invalid display row.");
		const auto W = GetHandle();
		if (!W)
			return;
		if (Data_->Tip.Window && Data_->Hot && Data_->Hot->Row == Row)
			Data_->Tip.Hide();
		const auto Strip = RowStrip(Row);
		if (!IsRectEmpty(&Strip))
			InvalidateRect(W, &Strip, FALSE);
	}

	RECT TDataGrid::RowStrip(int Row) const
	{
		const auto& Y = Data_->Y;
		const auto Dpi = GridScale(GetHandle());
		auto Strip = DataArea();
		Strip.left = 0;
		Strip.top = Y.Offset(Row + 1, Dpi);
		if ((Row >= 0 && Row + 1 < Y.First) || Strip.top >= Strip.bottom)
			return {};
		Strip.bottom = std::min<LONG>(Strip.bottom, GridEnd(Strip.top, Y.Pixels(Row + 1, Dpi)));
		if (Row >= 0)
			Strip.top = std::max<LONG>(Strip.top, Y.Pixels(0, Dpi));
		return Strip;
	}

	std::optional<RECT> TDataGrid::NativePopupAnchor() const
	{
		const auto& S = *Data_;
		if (S.HeaderFocus >= 0)
			return CellRect({ S.HeaderFocus, -1 });
		if (S.Current.Row < 0)
			return {};
		if (S.RowSelect)
			return RowStrip(S.Current.Row);
		const auto Area = CellArea(S.Current);
		const auto Cell = CellRect(S.Current);
		RECT Clipped{};
		IntersectRect(&Clipped, &Area, &Cell);
		return Clipped;
	}

	std::optional<TGridCoord> TDataGrid::TState::Hit(TPixelPoint P, TGridCoord* Addressed) const
	{
		const auto& Grid = *Owner.Get();
		const auto Dpi = GridScale(Grid.GetHandle());
		if (!Footer.empty() && Grid.GetHandle() && P.Y >= Grid.DataArea().bottom)
			return {};
		const int C = X.Hit(P.X - Reserved(Dpi).Width, Dpi), R = Y.Hit(P.Y, Dpi);
		if (C < 0 || R < 0)
			return {};
		const TGridCoord At{ C, R - 1 };
		if (Addressed)
			*Addressed = At;
		return Grid.Origin(At);
	}

	std::optional<TGridCoord> TDataGrid::CellAt(TPixelPoint P) const
	{
		GetContext().CheckThread();
		return Data_->Hit(P);
	}

	void TDataGrid::TrackHot(std::optional<TPixelPoint> Point)
	{
		auto& S = *Data_;
		S.Pointer = Point;
		const auto New = Point ? CellAt(*Point) : std::nullopt;
		if (New == S.Hot)
			return;
		S.Tip.Hide();
		if (S.LabelTips && New && New->Row >= 0 && S.Drag == TState::TDrag::None && GetHandle())
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_HOVER | TME_LEAVE, GetHandle(), HOVER_DEFAULT };
			TrackMouseEvent(&Track);
		}
		const auto Previous = std::exchange(S.Hot, New);
		if (Previous && New && Previous->Row >= 0 && Previous->Row == New->Row && Previous->Col < S.X.Count &&
			S.Column(Previous->Col).Presentation == TFace::Text && S.Column(New->Col).Presentation == TFace::Text)
			return;
		if (Previous && Previous->Row == -1)
		{
			if (Previous->Col < S.X.Count)
				InvalidateCell(*Previous);
		}
		else if (Previous && Previous->Row < GetRowCount())
			InvalidateRow(Previous->Row);
		if (New && New->Row == -1)
			InvalidateCell(*New);
		else if (New && (!Previous || Previous->Row != New->Row))
			InvalidateRow(New->Row);
	}

	bool TDataGrid::GetShowIndicator() const
	{
		GetContext().CheckThread();
		return Data_->ShowIndicator;
	}

	void TDataGrid::SetShowIndicator(bool Value)
	{
		CheckMutable();
		if (std::exchange(Data_->ShowIndicator, Value) != Value)
			UpdateLayout();
	}

	bool TDataGrid::GetHorizontalLines() const
	{
		GetContext().CheckThread();
		return Data_->HorizontalLines;
	}

	void TDataGrid::SetHorizontalLines(bool Value)
	{
		CheckMutable();
		if (std::exchange(Data_->HorizontalLines, Value) != Value)
			Invalidate();
	}

	bool TDataGrid::GetVerticalLines() const
	{
		GetContext().CheckThread();
		return Data_->VerticalLines;
	}

	void TDataGrid::SetVerticalLines(bool Value)
	{
		CheckMutable();
		if (std::exchange(Data_->VerticalLines, Value) != Value)
			Invalidate();
	}

	bool TDataGrid::GetAllowUserToAddRows() const
	{
		GetContext().CheckThread();
		return Data_->AllowUserToAddRows;
	}

	void TDataGrid::SetAllowUserToAddRows(bool Value)
	{
		CheckMutable();
		auto& S = *Data_;
		const TComponentRef<TDataGrid> Self(*this);
		if (Value == S.AllowUserToAddRows || !CommitEdit() || !Self)
			return;
		S.AllowUserToAddRows = Value;
		ApplyRows(S.Source, S.SourceCount, S.Base, S.Keys, S.Filters, false);
	}

	bool TDataGrid::GetGridLines() const
	{
		GetContext().CheckThread();
		return Data_->GridLines;
	}

	void TDataGrid::SetGridLines(bool Value)
	{
		CheckMutable();
		if (std::exchange(Data_->GridLines, Value) != Value)
			Invalidate();
	}

	bool TDataGrid::GetAlternatingRows() const
	{
		GetContext().CheckThread();
		return Data_->AlternatingRows;
	}

	void TDataGrid::SetAlternatingRows(bool Value)
	{
		CheckMutable();
		if (std::exchange(Data_->AlternatingRows, Value) != Value)
			Invalidate();
	}

	bool TDataGrid::GetRowSelect() const
	{
		GetContext().CheckThread();
		return Data_->RowSelect;
	}

	void TDataGrid::SetRowSelect(bool Value)
	{
		CheckMutable();
		if (Data_->RowSelect == Value)
			return;
		Data_->RowSelect = Value;
		SelectionModeChanged();
	}

	bool TDataGrid::GetMultiSelect() const
	{
		GetContext().CheckThread();
		return Data_->MultiSelect;
	}

	void TDataGrid::SetMultiSelect(bool Value)
	{
		CheckMutable();
		if (Data_->MultiSelect == Value)
			return;
		Data_->MultiSelect = Value;
		SelectionModeChanged();
	}

	HIMAGELIST TDataGrid::GetNativeImages() const
	{
		GetContext().CheckThread();
		return Data_->NativeImages;
	}

	void TDataGrid::SetNativeImages(HIMAGELIST Images)
	{
		CheckMutable();
		auto& S = *Data_;
		if (S.NativeImages == Images)
			return;
		TPixelSize Size{};
		if (Images && !ImageList_GetIconSize(Images, &Size.Width, &Size.Height))
			throw std::invalid_argument("Invalid data grid image list.");
		S.NativeImages = Images;
		S.NativeImageSize = Size;
		UpdateLayout();
	}

	void TDataGrid::ImagesChanged()
	{
		if (!Data_->NativeImages)
			UpdateLayout();
	}

#include "virtual_grid_list.inc"
#include "virtual_grid_header.inc"

	void TDataGrid::SelectionModeChanged()
	{
		auto& S = *Data_;
		if (S.Current.Col >= 0)
			Choose(S.EntryAddress(S.Current), false, false, false, false);
		else if (!S.Selection.empty() && (!S.RowSelect || !S.MultiSelect))
		{
			if (S.RowSelect)
			{
				const int First = S.Selection.front().First.Row;
				SetSelectedRows({ &First, 1 });
			}
			else
				Choose(S.Selection.front().First, false, false, false, false);
		}
		Invalidate();
	}

	TGridCoord TDataGrid::GetCurrentCell() const
	{
		GetContext().CheckThread();
		return Data_->Current;
	}

	std::span<const TGridSelection> TDataGrid::GetSelection() const
	{
		GetContext().CheckThread();
		return Data_->Selection;
	}

	bool TDataGrid::IsSelected(TGridCoord P) const
	{
		GetContext().CheckThread();
		P = Origin(P);
		if (P.Row >= 0 && !Selectable(P))
			return false;
		return Data_->Selected(P);
	}

	void TDataGrid::SelectCell(TGridCoord P, bool Extend, bool Add)
	{
		Choose(P, Extend, Add, false, false);
	}

	void TDataGrid::Choose(TGridCoord P, bool Extend, bool Add, bool Remove, bool InputChange, TReveal Reveal)
	{
		CheckMutable();
		auto& S = *Data_;
		S.X.Check(P.Col);
		GetSourceRow(P.Row);
		const int EntryColumn = P.Col;
		P = Origin(P);
		if (!Selectable(P))
			return;
		if (P != S.Current && GetEditor())
		{
			const auto Rev = S.Revision;
			const TComponentRef<TDataGrid> Alive(*this);
			if (!CommitEdit() || !Alive || S.Revision != Rev)
				return;
		}
		if (!S.MultiSelect)
			Extend = Add = false;
		const bool FromHeader = std::exchange(S.HeaderFocus, -1) >= 0;
		if (S.Anchor.Row < 0)
			Extend = false;
		const bool AnchorChanged = !Extend && S.Anchor != P;
		if (!Extend)
			S.Anchor = P;
		const auto A = S.Anchor;
		const TGridSelection Range{ { S.RowSelect ? 0 : std::min(A.Col, P.Col), std::min(A.Row, P.Row) },
			{ S.RowSelect ? S.X.Count - 1 : std::max(A.Col, P.Col), std::max(A.Row, P.Row) } };
		std::vector<TGridSelection> Next;
		if (Add || Remove)
			for (const auto& Existing : (S.Drag == TState::TDrag::Cells && S.AddRange ? S.DragBase : S.Selection))
				Subtract(Next, Existing, Range);
		if (!Remove)
			Next.push_back(Range);
		bool Changed = S.Selection != Next;
		if (Add && !Extend && !Remove && IsSelected(P))
			Changed = false;
		if (Changed)
		{
			++S.SelectionRevision;
			S.Selection = std::move(Next);
		}
		const bool Moved = FromHeader || P != S.Current;
		if (AnchorChanged && !Moved && !Changed)
		{
			S.AnchorId = S.CurrentId;
			++S.FocusRevision;
		}
		S.EntryColumn = EntryColumn;
		S.Current = P;
		FinishSelection(Changed, Moved, InputChange, Reveal);
	}

	void TDataGrid::FinishSelection(bool Changed, bool Moved, bool InputChange, TReveal Reveal)
	{
		auto& S = *Data_;
		// Moving just the focus must not revisit every selected row after Select All.
		if (Changed)
			RememberSelection();
		else if (Moved)
		{
			++S.FocusRevision;
			S.RememberFocus();
		}
		auto Target = S.Current;
		if (S.RowSelect && Reveal == TReveal::Selection)
			Target.Col = -1;
		if (Reveal != TReveal::None && Target.Row >= 0 && !RevealCell(Target, InputChange))
			return;
		if (!Changed && !Moved)
			return;
		Invalidate();
		if (!IsApplicationReady())
			return;
		const TComponentRef<TDataGrid> Self(*this);
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		if (Self && InputChange && Changed)
			S.SelectionChange.Invoke();
	}

	struct TDataGrid::TPainter
	{
		HWND Window;
		HDC Dc;
		const RECT& Damage;
		UINT Dpi;
		bool Dark, Focused, Cues, Enabled;
		int Width, Padding;
		COLORREF Background, Text;
		Detail::TNativeThemeLease Items, Header;
		TGridFormatter Formatter;
		TDataGridValue Value;

		int SelectedRow = -1;
		int FocusRow = -1;
		RECT FocusStrip{};
		std::uint64_t SelectionRevision = 0;
		bool RowSelected = false;

		bool Selected(const TState& S, TGridCoord Cell)
		{
			if (!S.RowSelect)
				return S.Selected(Cell);
			if (Cell.Row != SelectedRow || SelectionRevision != S.SelectionRevision)
			{
				SelectedRow = Cell.Row;
				SelectionRevision = S.SelectionRevision;
				RowSelected = S.Selected(Cell);
			}
			return RowSelected;
		}

		TPainter(TDataGrid& Grid, HDC Target, const RECT& Clip)
			: Window(Grid.GetHandle())
			, Dc(Target)
			, Damage(Clip)
			, Dpi(GridScale(Window))
			, Dark(Detail::DarkModeEnabled())
			, Focused(GetFocus() == Window)
			, Cues(Focused && !(SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
			, Enabled(Grid.GetEnabled())
			, Padding(MulDiv(6, Dpi, 96))
		{
			const auto Content = Detail::TNativeThemeAccess::View(Grid);
			const auto& Paper = Content->Background->GetProjection();
			const auto& Ink = (Enabled ? Content->Text : Content->DisabledText)->GetProjection();
			Background = Dark && Paper.Effective == TColorValue{ GridColors.Background } ? Detail::DarkViewBackground : Paper.Color;
			Text = Dark && Ink.Effective == TColorValue{ GridColors.Text } ? Detail::DarkViewText : Ink.Color;
			const auto& S = *Grid.Data_;
			Items = S.Items;
			Header = S.Header;
			const auto& X = S.X;
			Width = static_cast<int>(std::min<std::int64_t>(
				INT_MAX, S.Reserved(Dpi).Width + X.Prefix(X.Fixed, Dpi) + X.Prefix(X.Count, Dpi) - X.Prefix(X.First, Dpi) - X.Inset));
		}

#include "virtual_grid_graphic_paint.inc"
#include "virtual_grid_cell_paint.inc"

		void TreeCell(
			const TState& S, TGridCoord Cell, const RECT& Bounds, const RECT& Content, std::wstring_view Label, bool Selected, bool Hot) const
		{
			const auto Node = S.Tree->At(Cell.Row);
			const auto Layout = S.TreeLayout(Dpi);
			const auto Slot = Layout.Indent(Bounds, Node.Level);
			if (S.TreeLines)
			{
				int ChildrenTop = Bounds.bottom;
				if (!Selected && !Hot && Node.Children && Node.Children->Count)
				{
					if (S.ImageInset(Cell.Col))
						ChildrenTop = CenterGraphic(Bounds, S.ImageSize.Width, S.ImageSize.Height).bottom;
					else if (S.Column(Cell.Col).WordWrap)
					{
						auto R = Content;
						R.top += GetSystemMetricsForDpi(SM_CYEDGE, Dpi);
						if (R.right > R.left)
						{
							DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R, WrapFlags | DT_CALCRECT);
							ChildrenTop = R.bottom;
						}
					}
					else
					{
						TEXTMETRICW Metrics{};
						GetTextMetricsW(Dc, &Metrics);
						ChildrenTop = CenterGraphic(Bounds, 0, Metrics.tmHeight).bottom;
					}
				}
				Layout.DrawLines(Dc, Bounds, Slot, Damage, SystemColor(COLOR_GRAYTEXT), S.Y.Position(Dpi), ChildrenTop, *S.Tree, Node);
			}
			RECT Clip{};
			if (Node.Branch && IntersectRect(&Clip, &Bounds, &Damage))
			{
				const int Saved = SaveDC(Dc);
				IntersectClipRect(Dc, Clip.left, Clip.top, Clip.right, Clip.bottom);
				S.Glyphs.Draw(Dc, Layout.Sign(Slot), Clip, Node.Children != nullptr, Hot, Text);
				RestoreDC(Dc, Saved);
			}
		}

		void Fill(const RECT& R, COLORREF Color) const
		{
			SetDCBrushColor(Dc, Color);
			FillRect(Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		}

		// The native column detail lies under the translucent row highlights.
		void ColumnDetails(const Detail::TGridAxis& X, int Top, int Right) const
		{
			SIZE Size{};
			if (!Items || Top >= Damage.bottom || FAILED(GetThemePartSize(Items->GetHandle(), Dc, LVP_COLUMNDETAIL, 0, nullptr, TS_TRUE, &Size)))
				return;
			for (int C = X.Fixed ? 0 : X.First; C < X.Count && Right < Damage.right; C = (C + 1 == X.Fixed ? X.First : C + 1))
			{
				const int WidthPx = std::min(INT_MAX - Right, X.Pixels(C, Dpi) - (C == X.First ? X.Inset : 0));
				Right += WidthPx;
				if (Right <= Damage.left || WidthPx < Size.cx)
					continue;
				const RECT Edge{ Right - Size.cx, Top, Right, Damage.bottom };
				DrawThemeBackground(Items->GetHandle(), Dc, LVP_COLUMNDETAIL, 0, &Edge, &Damage);
			}
		}

		void Heading(RECT R, int State, TListSortIndicator Indicator) const
		{
			if (Dark)
				Detail::PaintDarkHeaderItem(Dc, R, State != HIS_NORMAL);
			else if (Header)
				DrawThemeBackground(Header->GetHandle(), Dc, HP_HEADERITEM, State, &R, &Damage);
			else
				DrawEdge(Dc, &R, State == HIS_PRESSED ? EDGE_SUNKEN : EDGE_RAISED, BF_RECT | BF_MIDDLE);
			if (Header && Indicator != TListSortIndicator::None)
			{
				const int Arrow = Indicator == TListSortIndicator::Ascending ? HSAS_SORTEDUP : HSAS_SORTEDDOWN;
				SIZE Size{};
				if (SUCCEEDED(GetThemePartSize(Header->GetHandle(), Dc, HP_HEADERSORTARROW, Arrow, nullptr, TS_TRUE, &Size)) &&
					Size.cx <= R.right - R.left)
				{
					R.left += (R.right - R.left - Size.cx) / 2;
					R.right = R.left + Size.cx;
					R.bottom = R.top + Size.cy;
					DrawThemeBackground(Header->GetHandle(), Dc, HP_HEADERSORTARROW, Arrow, &R, &Damage);
				}
			}
		}

		COLORREF Paper(const TState& S, int Row) const
		{
			if (!S.AlternatingRows || !(Row & 1))
				return Background;
			return RGB((GetRValue(Background) * 15 + GetRValue(Text)) / 16, (GetGValue(Background) * 15 + GetGValue(Text)) / 16,
				(GetBValue(Background) * 15 + GetBValue(Text)) / 16);
		}

		// Only the visible part of the tree indentation interrupts a row highlight.
		void RowParts(const TState& S, int Row, RECT Strip, const auto& Paint) const
		{
			const int Col = S.TreeColumn;
			if (S.Tree && Col < S.X.Count && (Col < S.X.Fixed || Col >= S.X.First))
			{
				const int Left = GridEnd(Strip.left, S.X.Offset(Col, Dpi));
				const int Start = Left + (Col == S.X.First ? S.X.Inset : 0);
				const auto Layout = S.TreeLayout(Dpi);
				const int End = GridEnd(Left, std::min(S.X.Pixels(Col, Dpi), Layout.SlotEnd(S.Tree->At(Row).Level) - Layout.Gap));
				if (Start < End)
				{
					if (Strip.left < Start)
						Paint(RECT{ Strip.left, Strip.top, Start, Strip.bottom });
					Strip.left = End;
				}
			}
			if (Strip.left < Strip.right)
				Paint(Strip);
		}

		void Item(const RECT& R, bool Selected, bool Hot) const
		{
			if ((!Selected && !Hot) || IsRectEmpty(&R))
				return;
			if (Items)
			{
				const int State = !Selected ? LISS_HOT : Hot ? LISS_HOTSELECTED : Focused ? LISS_SELECTED : LISS_SELECTEDNOTFOCUS;
				DrawThemeBackground(Items->GetHandle(), Dc, LVP_LISTITEM, State, &R, &Damage);
			}
			else if (Selected)
				FillRect(Dc, &R, SystemColorBrush(Focused ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
		}

		void Focus(RECT R) const
		{
			InflateRect(&R, -1, -1);
			if (IsRectEmpty(&R))
				return;
			// The monochrome focus brush inverts alternating pixels regardless of the row palette.
			const auto Ink = ::SetTextColor(Dc, RGB(0, 0, 0));
			const auto Paper = SetBkColor(Dc, RGB(255, 255, 255));
			DrawFocusRect(Dc, &R);
			SetBkColor(Dc, Paper);
			::SetTextColor(Dc, Ink);
		}
	};

	namespace
	{
		// Keep the full cell bounds for alignment and custom drawing. Only the
		// visible pixels of a partially exposed cell may reach a fixed strip.
		class TGridClip
		{
			HDC Dc;
			int Saved = 0;

		public:
			explicit TGridClip(HDC Target)
				: Dc(Target)
			{
			}

			void Apply(const RECT& R)
			{
				Saved = SaveDC(Dc);
				IntersectClipRect(Dc, R.left, R.top, R.right, R.bottom);
			}

			~TGridClip()
			{
				if (Saved)
					RestoreDC(Dc, Saved);
			}
		};
	}

#include "virtual_grid_heading_drag.inc"

	void TDataGrid::Paint(HDC Dc, const RECT& Damage)
	{
		const auto& S = *Data_;
		const TComponentRef<TDataGrid> Self(*this);
		const auto Revision = S.Revision;
		TPainter View(*this, Dc, Damage);
		View.Fill(Damage, View.Background);
		if (!S.GridLines)
			View.ColumnDetails(S.X, S.Y.Pixels(0, View.Dpi), S.Reserved(View.Dpi).Width);
		const auto Area = DataArea();
		SetBkMode(Dc, TRANSPARENT);
		int Top = 0;
		for (int R = 0; R < S.Y.Count && Top < Damage.bottom && Top < Area.bottom && Damage.top < Area.bottom; R = R == 0 ? S.Y.First : R + 1)
		{
			TGridClip RowClip(Dc);
			if (R == S.Y.First && S.Y.Inset)
			{
				RowClip.Apply({ 0, Top, Area.right, Area.bottom });
				Top -= S.Y.Inset;
			}
			const int Bottom = GridEnd(Top, S.Y.Pixels(R, View.Dpi));
			if (Bottom > Damage.top)
				PaintRow(View, R - 1, Top, Bottom);
			if (!Self || Revision != S.Revision)
				return;
			Top = Bottom;
		}
		// Spans cover the backgrounds of every constituent row.
		for (const auto& [Key, Bounds] : View.Merged)
		{
			TGridClip SpanClip(Dc);
			if (S.SmoothScroll != TDataGridScrollMode::None)
				SpanClip.Apply(CellArea({ Key.second, Key.first }));
			PaintCell(View, { Key.second, Key.first }, Bounds, true);
			if (!Self || Revision != S.Revision)
				return;
		}
		// Draw the row cue after spans, which otherwise cover it in the tree cell.
		if (View.FocusRow >= 0)
		{
			TGridClip FocusClip(Dc);
			FocusClip.Apply({ Area.left, S.Y.Pixels(0, View.Dpi), Area.right, Area.bottom });
			View.RowParts(S, View.FocusRow, View.FocusStrip,
				[&](RECT R)
				{
					View.Focus(R);
				});
		}
		if (!S.Footer.empty() && Damage.bottom > Area.bottom)
			PaintFooter(View, Area.bottom, Area.bottom + S.Reserved(View.Dpi).Height);
		if (S.ScrollOrigin().Holding(S.X.Fixed))
		{
			const auto Divider = S.FrozenDivider(View.Dpi);
			if (Damage.left < Divider.right && Damage.right > Divider.left)
				View.Fill(Divider, SystemColor(View.Dark ? COLOR_3DHIGHLIGHT : COLOR_3DDKSHADOW));
		}
		if (!IsRectEmpty(&S.DropLine))
			View.Fill(S.DropLine, SystemColor(COLOR_HIGHLIGHT));
		if (S.Guide >= 0)
			View.Fill({ 0, S.Guide - 1, View.Width, S.Guide + 1 }, SystemColor(COLOR_HIGHLIGHT));
	}

	RECT TDataGrid::TreeGlyph(int Row, int Level) const
	{
		return Data_->TreeLayout(GridScale(GetHandle())).Indent(CellRect({ Data_->TreeColumn, Row }), Level);
	}

	void TDataGrid::PaintFooter(TPainter& View, int Top, int Bottom)
	{
		const auto& S = *Data_;
		const RECT Strip{ View.Damage.left, Top, View.Damage.right, Bottom };
		View.Fill(Strip, SystemColor(COLOR_BTNFACE));
		View.Fill({ Strip.left, Top, Strip.right, Top + 1 }, SystemColor(COLOR_3DSHADOW));
		::SetTextColor(View.Dc, SystemColor(View.Enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
		int Left = S.Reserved(View.Dpi).Width;
		for (int C = S.X.Fixed ? 0 : S.X.First; C < S.X.Count && Left < View.Damage.right; C = (C + 1 == S.X.Fixed ? S.X.First : C + 1))
		{
			TGridClip ColumnClip(View.Dc);
			if (C == S.X.First && S.X.Inset)
			{
				ColumnClip.Apply({ Left, Top, View.Damage.right, Bottom });
				Left -= S.X.Inset;
			}
			const int Right = GridEnd(Left, S.X.Pixels(C, View.Dpi));
			RECT R{ Left, Top, Right, Bottom };
			Left = Right;
			if (Right <= View.Damage.left)
				continue;
			if (S.GridLines && S.VerticalLines)
				View.Fill({ Right - 1, Top, Right, Bottom }, SystemColor(COLOR_3DSHADOW));
			InflateRect(&R, -View.Padding, 0);
			const auto Text = GetFooterText(C);
			const auto Alignment = S.Column(C).GetAlignment();
			const UINT Flags = Alignment == THeaderAlignment::Right ? DT_RIGHT : Alignment == THeaderAlignment::Center ? DT_CENTER : DT_LEFT;
			if (R.left < R.right && !Text.empty())
				DrawTextW(
					View.Dc, Text.data(), static_cast<int>(Text.size()), &R, Flags | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
		}
	}

	void TDataGrid::PaintRow(TPainter& View, int Row, int Top, int Bottom)
	{
		auto& S = *Data_;
		const TComponentRef<TDataGrid> Self(*this);
		const auto Revision = S.Revision;
		const auto Dc = View.Dc;
		const auto Hover = S.Hot;
		const bool Header = Row < 0, Hot = View.Enabled && Hover && Hover->Row == Row;
		const bool SelectedRow = !Header && S.RowSelect && View.Selected(S, { 0, Row });
		const bool Current = View.Cues && S.HeaderFocus < 0 && !Header && S.Current.Row == Row;
		const RECT Strip{ S.Reserved(View.Dpi).Width, Top, View.Width, Bottom };
		if (S.ShowIndicator)
		{
			RECT R{ 0, Top, Strip.left, Bottom };
			View.Fill(R, SystemColor(COLOR_BTNFACE));
			View.Fill({ R.right - 1, Top, R.right, Bottom }, SystemColor(COLOR_3DSHADOW));
			if (!Header && (IsNewRow(Row) || S.Current.Row == Row))
				Detail::DrawSymbolGlyph(Dc, R, IsNewRow(Row) ? L'\xE710' : L'\xE76C', MulDiv(11, View.Dpi, 96), View.Text);
		}
		if (Header)
		{
			if (View.Width < View.Damage.right)
			{
				const RECT Rest{ View.Width, Top, View.Damage.right, Bottom };
				View.Fill(Rest, SystemColor(View.Dark || !View.Header ? COLOR_BTNFACE : COLOR_WINDOW));
			}
		}
		else
		{
			if (S.AlternatingRows && (Row & 1) && (S.Tree || (!SelectedRow && !Hot)))
				View.Fill(Strip, View.Paper(S, Row));
			if (SelectedRow || Hot)
				View.RowParts(S, Row, Strip,
					[&](RECT R)
					{
						View.Item(R, SelectedRow, Hot);
					});
		}
		int Left = Strip.left;
		for (int C = S.X.Fixed ? 0 : S.X.First; C < S.X.Count && Left < View.Damage.right; C = (C + 1 == S.X.Fixed ? S.X.First : C + 1))
		{
			TGridClip ColumnClip(View.Dc);
			if (C == S.X.First && S.X.Inset)
			{
				ColumnClip.Apply({ Left, Top, View.Damage.right, Bottom });
				Left -= S.X.Inset;
			}
			const int Right = GridEnd(Left, S.X.Pixels(C, View.Dpi));
			const RECT Bounds{ Left, Top, Right, Bottom };
			Left = Right;
			if (Right <= View.Damage.left || !RectVisible(Dc, &Bounds))
				continue;
			const TGridCoord Cell{ C, Row };
			if (!Header && S.CellSpan.GetBindingKind() != TEventBindingKind::Empty)
			{
				const auto Span = GetCellSpan(Cell);
				if (!Self || S.Revision != Revision)
					return;
				if (Span.ColumnSpan > 1 || Span.RowSpan > 1)
				{
					View.Merged.try_emplace(std::pair{ Span.Origin.Row, Span.Origin.Col }, SpanRect(Span));
					continue;
				}
			}
			PaintCell(View, Cell, Bounds, false);
			if (!Self || S.Revision != Revision)
				return;
		}
		if (Current && S.RowSelect)
		{
			if (S.Tree)
			{
				View.FocusRow = Row;
				View.FocusStrip = Strip;
			}
			else
				View.Focus(Strip);
		}
	}

	void TDataGrid::PaintCell(TPainter& View, TGridCoord Cell, const RECT& Bounds, bool Merged)
	{
		auto& S = *Data_;
		const auto Self = S.Owner;
		const auto Revision = S.Revision;
		const auto Dc = View.Dc;
		const int C = Cell.Col, Row = Cell.Row, Top = Bounds.top, Right = Bounds.right, Bottom = Bounds.bottom;
		const auto Hover = S.Hot;
		const bool Header = Row < 0, Hot = View.Enabled && Hover && Hover->Row == Row;
		const bool Styled = !Header && S.CellStyle.GetBindingKind() != TEventBindingKind::Empty && IsApplicationReady();
		const bool Custom = !Header && S.DrawCell.GetBindingKind() != TEventBindingKind::Empty && IsApplicationReady();
		TDataGridCellState State{};
		if (!Header)
		{
			if (Styled || Custom || S.CellState.GetBindingKind() != TEventBindingKind::Empty)
				State = S.StateOf(Address(Cell));
			else
			{
				const auto& Col = S.Column(C);
				State.Enabled = Col.Enabled;
				State.Selectable = Col.Selectable;
				State.Empty = Col.Empty;
			}
			if (!Self || S.Revision != Revision)
				return;
		}
		const bool Selected = !Header && State.CanSelect() && View.Selected(S, Cell);
		const bool SelectedRow = S.RowSelect && Selected;
		const bool SelectedCell = !S.RowSelect && Selected;
		const bool Current = View.Cues && S.HeaderFocus < 0 && !Header && S.Current.Row == Row;
		const bool TreeCell = !Header && S.Tree && C == S.TreeColumn;
		RECT HighlightBounds = Bounds;
		LONG ContentLeft = Bounds.left;
		if (TreeCell)
		{
			const auto Layout = S.TreeLayout(View.Dpi);
			const int Level = S.Tree->At(Row).Level;
			ContentLeft = Layout.ContentLeft(Bounds.left, Level);
			HighlightBounds.left = GridEnd(Bounds.left, Layout.SlotEnd(Level) - Layout.Gap);
		}
		if (Header)
		{
			const bool Down = S.Pressed == C && S.Drag == TState::TDrag::Heading;
			View.Heading(Bounds, Down ? HIS_PRESSED : Hot && Hover->Col == C ? HIS_HOT : HIS_NORMAL, GetSortIndicator(C));
		}
		else if (SelectedCell || Merged)
		{
			View.Fill(Bounds, S.Tree ? View.Paper(S, Row) : View.Background);
			View.Item(HighlightBounds, SelectedCell || SelectedRow, Hot);
		}
		if (!Header)
		{
			if (State.Empty)
				View.Value.Clear();
			else
				ReadValue(Cell, View.Value);
			if (!Self || S.Revision != Revision)
				return;
		}
		TDataGridCellStyle Style{ State, View.Value, Selected, Current && Cell == S.Current, Hot };
		if (Styled)
			S.CellStyle.Invoke(Style);
		if (!Self || S.Revision != Revision)
			return;
		TPainter::TSelectedFont CellFont{ Dc };
		if (Styled)
		{
			const int Bits = int(Style.Bold) | (Style.Italic << 1) | (Style.Underline << 2) | (Style.StrikeOut << 3);
			if (Bits)
				CellFont.Old = SelectObject(Dc, View.CellFont(Bits));
		}
		const bool BackgroundDone = Custom && View.CustomDraw(S.DrawCell, Style, Bounds, TDataGridDrawPhase::Background);
		if (!Self || S.Revision != Revision)
			return;
		if (!BackgroundDone && Style.Background)
			View.Fill(Bounds, *Style.Background);
		const auto& Column = S.Column(C);
		const auto Alignment = Column.GetAlignment();
		const auto Face = Column.Presentation;
		const auto Text = Header                       ? std::wstring_view(Column.Caption)
			: Face == TFace::Text || CommandFace(Face) ? View.Formatter.Display(Column, View.Value)
													   : std::wstring_view{};
		const bool Highlight = !View.Items && View.Focused && (SelectedRow || SelectedCell);
		const auto Ink = !State.Enabled ? SystemColor(COLOR_GRAYTEXT)
			: Style.TextColor           ? *Style.TextColor
			: Header && View.Enabled    ? SystemColor(View.Dark ? COLOR_INACTIVECAPTIONTEXT : COLOR_BTNTEXT)
			: Highlight                 ? SystemColor(COLOR_HIGHLIGHTTEXT)
										: View.Text;
		::SetTextColor(Dc, Ink);
		const bool Done = Custom && View.CustomDraw(S.DrawCell, Style, Bounds, TDataGridDrawPhase::Content);
		if (!Self || S.Revision != Revision)
			return;
		if (!Done && !State.Empty)
		{
			auto Where = Bounds;
			if (Header && (S.Filters.Find(C) || (S.CanFilter(C) && ((Hot && Hover->Col == C) || GetOpenFilterColumn() == C))))
			{
				const auto Button = FilterRect(C);
				Where.right = Button.left;
				const auto Filtered = S.Filters.Find(C) != nullptr;
				const auto Part = Filtered ? HP_HEADERDROPDOWNFILTER : HP_HEADERDROPDOWN;
				if (!View.Dark && View.Header && IsThemePartDefined(View.Header->GetHandle(), Part, HDDS_NORMAL))
					DrawThemeBackground(View.Header->GetHandle(), Dc, Part, S.Pressed == C || GetOpenFilterColumn() == C ? HDDS_HOT : HDDS_NORMAL,
						&Button, &View.Damage);
				else
					Detail::DrawSymbolGlyph(Dc, Button, Filtered ? L'\xE71C' : L'\xE70D', MulDiv(11, View.Dpi, 96), Ink);
			}
			InflateRect(&Where, -(Header && View.Dark ? MulDiv(5, View.Dpi, 96) : View.Padding), 0);
			if (TreeCell)
			{
				Where.left = ContentLeft;
				const bool Highlighted = S.RowSelect && !Merged ? View.Selected(S, Cell) : Selected;
				View.TreeCell(S, Cell, Bounds, Where, Text, Highlighted, Hot);
			}
			if (!Header && S.ImageInset(C))
			{
				if (!IsNewRow(Row))
				{
					const auto Source = S.Source;
					View.ImageIndex.Clear();
					Source->GetValue(GetSourceRow(Row), Column.ImageField, View.ImageIndex);
					if (!Self || S.Revision != Revision)
						return;
					View.Image(*this, Where, View.ImageIndex, false, Selected && View.Focused, View.Enabled && State.Enabled);
				}
				Where.left += S.ImageStep;
			}
			const UINT Flags = Alignment == THeaderAlignment::Right ? DT_RIGHT : Alignment == THeaderAlignment::Center ? DT_CENTER : DT_LEFT;
			if (!Header && Face != TFace::Text)
			{
				const bool Active = View.Enabled && State.Enabled && (!DirectInput(Face) || CanEdit(Cell));
				if (!Self || S.Revision != Revision)
					return;
				const bool Down = S.Drag == TState::TDrag::Graphic && S.PressedCell == Cell;
				if (Down && S.Preview >= 0)
					View.Value.SetInteger(S.Preview);
				View.Graphic(*this, Face, Where, Text, Hot && Hover->Col == C, Down, Active, Flags);
			}
			else if (Where.right > Where.left && !Text.empty())
			{
				if (Header && Column.VerticalHeader)
					View.VerticalCaption(Where, Text);
				else if (!Header && Column.WordWrap)
				{
					Where.top += GetSystemMetricsForDpi(SM_CYEDGE, View.Dpi);
					DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Where, Flags | WrapFlags);
				}
				else
					DrawTextW(
						Dc, Text.data(), static_cast<int>(Text.size()), &Where, Flags | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
			}
		}
		if (!Header && S.GridLines)
		{
			if (S.VerticalLines)
				View.Fill({ Right - 1, Top, Right, Bottom }, SystemColor(COLOR_3DSHADOW));
			if (S.HorizontalLines)
				View.Fill({ Bounds.left, Bottom - 1, Right, Bottom }, SystemColor(COLOR_3DSHADOW));
		}

		if (Style.LeftBorder)
			View.Fill({ Bounds.left, Top, Bounds.left + 1, Bottom }, *Style.LeftBorder);
		if (Style.TopBorder)
			View.Fill({ Bounds.left, Top, Right, Top + 1 }, *Style.TopBorder);
		if (Style.RightBorder)
			View.Fill({ Right - 1, Top, Right, Bottom }, *Style.RightBorder);
		if (Style.BottomBorder)
			View.Fill({ Bounds.left, Bottom - 1, Right, Bottom }, *Style.BottomBorder);
		if ((Current && !S.RowSelect && Cell == S.Current) || (View.Cues && Header && S.HeaderFocus == C))
			View.Focus(HighlightBounds);
	}

	void TDataGrid::Resize(TPixelSize Size)
	{
		TCustomControl::Resize(Size);
		UpdateLayout();
	}

	void TDataGrid::PresentationChanged(const TPresentationChange& Change)
	{
		TCustomControl::PresentationChanged(Change);
		if ((Change.Flags &
				(TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font | TPresentationChangeFlags::Colors |
					TPresentationChangeFlags::Theme)) != TPresentationChangeFlags::None)
		{
			Data_->ResetMeasurements();
			UpdateLayout();
		}
	}

	UINT TDataGrid::GetDialogCode() const
	{
		return DLGC_WANTARROWS | (Data_->Source ? DLGC_WANTCHARS : 0);
	}

	void TDataGrid::ReleaseInteraction()
	{
		// The visual root may already be gone even when this grid outlives it.
		// Detach transient UI without restoring focus, repainting or committing a draft.
		Data_->Tip.Hide();
		Data_->HeaderFocus = -1;
		Data_->ClearHeadingDrag(nullptr);
		Data_->ResetDrag();
		if (Data_->Editing)
			Data_->Editing->Release();
		Data_->Popup.reset();
	}

	void TDataGrid::CancelInteraction()
	{
		auto& S = *Data_;
		if (S.Drag == TState::TDrag::Resize)
		{
			const int Col = S.Pressed;
			S.ResetDrag();
			if (S.PressRevision == S.ColumnRevision && IsApplicationReady())
				SetColWidth(Col, S.StartWidth);
			return;
		}
		const bool Repaint = S.Drag == TState::TDrag::Graphic || S.Drag == TState::TDrag::Filter;
		if (S.Drag == TState::TDrag::RowResize)
			SetGuide(-1);
		if (S.Drag == TState::TDrag::Heading)
		{
			S.ClearHeadingDrag(GetHandle());
			if (S.Pressed < S.X.Count)
				InvalidateCell({ S.Pressed, -1 });
			if (S.Pointer && S.Pointer->Y < S.Y.Pixels(0, GridScale(GetHandle())))
				TrackHot(S.Pointer);
			else
				TrackHot({});
		}
		else if (Repaint)
			Invalidate();
		S.ResetDrag();
	}

	HCURSOR TDataGrid::GetClientCursor() const
	{
		POINT P{};
		GetCursorPos(&P);
		ScreenToClient(GetHandle(), &P);
		if (Data_->Drag == TState::TDrag::RowResize || RowEdge({ P.x, P.y }) >= 0)
			return LoadCursorW(nullptr, IDC_SIZENS);
		if (auto Hit = CellAt({ P.x, P.y }))
		{
			if (Hit->Row < 0 && CellRect(*Hit).right - P.x <= MulDiv(4, GridScale(GetHandle()), 96))
				return LoadCursorW(nullptr, IDC_SIZEWE);
			if (Hit->Row >= 0 && Data_->Column(Hit->Col).Presentation == TFace::Hyperlink)
			{
				const auto R = ContentBounds(*Hit);
				if (PtInRect(&R, P))
					return LoadCursorW(nullptr, IDC_HAND);
			}
		}
		return TCustomControl::GetClientCursor();
	}

	bool TDataGrid::Input(const TCustomInput& V)
	{
		using K = TCustomInputKind;
		using D = TState::TDrag;
		auto& S = *Data_;
		const auto P = V.ClientPosition;
		auto W = GetHandle();
		const auto Dpi = GridScale(W);
		if (S.Drag == D::Heading && (V.Kind == K::PointerMove || (V.Kind == K::PointerUp && V.Button == TPointerButton::Left)))
		{
			S.Pointer = P;
			if (V.Kind == K::PointerMove)
			{
				S.MoveHeading(P);
				return true;
			}
			const int From = S.Pressed;
			const bool Dragged = static_cast<bool>(S.Ghost);
			RECT Line{};
			const int To = Dragged ? S.ColumnDropTarget(P.X, Line) : -1;
			const auto Self = S.Owner;
			const auto Revision = S.PressRevision;
			CancelInteraction();
			if (GetCapture() == W)
				ReleaseCapture();
			if (!Self || S.ColumnRevision != Revision)
				return true;
			if (To >= 0)
				ReorderColumn(From, To, true);
			else if (!Dragged && CellAt(P) == TGridCoord{ From, -1 })
				HeaderClick(From, V.Shift, V.Control);
			return true;
		}
		if (V.Kind == K::PointerMove || V.Kind == K::PointerDown || V.Kind == K::PointerUp)
		{
			if (!S.Pointer)
			{
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, W, 0 };
				TrackMouseEvent(&Track);
			}
			TrackHot(P);
		}
		if ((V.Kind == K::KeyDown || V.Kind == K::KeyUp) && (V.Key == VK_APPS || (V.Key == VK_F10 && V.Shift)) &&
			(S.HeaderFocus >= 0 || S.Current.Row >= 0))
		{
			if (V.Kind == K::KeyDown && !V.Repeat)
				SendMessageW(W, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(W), -1);
			return true;
		}
		if (V.Kind == K::KeyDown && V.Control && !V.Alt && !V.Shift && !GetEditor())
		{
			if (V.Key == VK_ADD)
			{
				const auto Self = S.Owner;
				const auto ColumnVersion = S.ColumnRevision;
				for (int Col = 0; Col < S.X.Count; ++Col)
				{
					AutoSizeColumn(Col);
					if (!Self || S.ColumnRevision != ColumnVersion || GetHandle() != W)
						break;
				}
				return true;
			}
			if (S.HeaderFocus < 0 && V.Key == 'A' && S.MultiSelect)
			{
				SelectAll();
				return true;
			}
			if (S.HeaderFocus < 0 && (V.Key == 'C' || V.Key == VK_INSERT) && S.ClipboardCopy != TDataGridClipboardCopy::None)
			{
				CopySelection();
				return true;
			}
		}
		if (V.Kind == K::KeyDown && (S.HeaderFocus >= 0 || V.Key == VK_TAB))
			return HeaderKey(V);
		if (S.HeaderFocus >= 0 && V.Kind == K::Character)
			return true;
		if (V.Kind == K::Character && V.Key >= 32 && V.Key != 127 && (!V.Control || V.Alt))
		{
			const TComponentRef<TDataGrid> Alive(*this);
			if (!CanEdit(S.Current))
				return Alive && TypeToFind(static_cast<wchar_t>(V.Key));
			if (!Alive || !StartEdit(true))
				return false;
			if (Alive && GetEditor())
				SendMessageW(S.Editing->InputWindow(), WM_CHAR, V.Key, 1);
			return true;
		}
		if (V.Kind == K::Wheel || V.Kind == K::HorizontalWheel)
		{
			bool Horizontal = V.Kind == K::HorizontalWheel;
			auto& Axis = Horizontal ? S.X : S.Y;
			if (S.UsesPixels(Horizontal))
			{
				const auto Pixels = S.ScrollRange(Horizontal, Dpi);
				if (!Pixels.Last)
					return false;
				UINT Setting = 0;
				if (!SystemParametersInfoW(Horizontal ? SPI_GETWHEELSCROLLCHARS : SPI_GETWHEELSCROLLLINES, 0, &Setting, 0))
					throw std::system_error(GetLastError(), std::system_category(), "Read system wheel setting");

				const auto Step = Detail::ScrollWheelDistance(Setting, Pixels.Page, Pixels.Line);
				if (Horizontal)
				{
					const auto Wheel = Detail::AccumulateScrollWheel(V.WheelDelta, S.HorizontalWheel);
					S.HorizontalWheel = Wheel.Residual;
					if (Wheel.Notches && Step)
						S.ScrollBy(Step * Wheel.Notches, 0);
					return true;
				}
				const auto Units = S.WheelY + Step * V.WheelDelta;
				const auto Shift = Units / WHEEL_DELTA;
				S.WheelY = Units % WHEEL_DELTA;
				if (Shift)
					S.ScrollBy(0, -Shift);
				return true;
			}
			if ((Horizontal ? S.LastOrigin.Col : S.LastOrigin.Row) <= Axis.Fixed)
				return false;
			auto& Residual = Horizontal ? S.HorizontalWheel : S.VerticalWheel;
			auto Wheel = Detail::AccumulateScrollWheel(V.WheelDelta, Residual);
			Residual = Wheel.Residual;
			if (Wheel.Notches)
			{
				if (Horizontal)
					ScrollTo({ S.X.First + Wheel.Notches, S.Y.First }, true);
				else
					ScrollTo({ S.X.First, S.Y.First - 3 * Wheel.Notches }, true);
			}
			return true;
		}
		if (V.Kind == K::PointerDown && (V.Button == TPointerButton::Left || V.Button == TPointerButton::Right))
		{
			TGridCoord Addressed;
			auto Cell = S.Hit(P, &Addressed);
			const auto Area = DataArea();
			const bool Indicator = P.X >= 0 && P.X < Area.left && P.Y < Area.bottom;
			if (Indicator && S.X.Count)
			{
				const auto Row = S.Y.Hit(P.Y, GridScale(W));
				if (Row > 0)
					Cell = TGridCoord{ std::max(0, S.Current.Col), Row - 1 };
			}
			const bool Context = V.Button == TPointerButton::Right;
			if (Context && (!Cell || Cell->Row < 0))
				return false;
			const int Edge = Context ? -1 : RowEdge(P);
			if (!Cell && Edge < 0)
				return false;
			const TComponentRef<TDataGrid> Self(*this);
			const auto Revision = S.Revision;
			if (!CommitEdit() || !Self || S.Revision != Revision)
				return true;
			SetFocus(W);
			if (!Self || S.Revision != Revision || GetHandle() != W)
				return true;
			if (S.HeaderFocus >= 0)
			{
				FocusHeader(Cell && Cell->Row < 0 ? Cell->Col : -1);
				if (!Self || S.Revision != Revision)
					return true;
			}
			if (Context)
			{
				const auto Target = Indicator ? *Cell : Addressed;
				Choose(Target, false, S.MultiSelect && IsSelected(Target), false, true, TReveal::None);
				return true;
			}
			if (Edge >= 0)
			{
				if (V.DoubleClick)
				{
					ResetRowHeight(Edge);
					return true;
				}
				S.Drag = D::RowResize;
				S.Pressed = Edge;
				S.StartY = P.Y;
				S.StartBottom = CellRect({ S.X.First < S.X.Count ? S.X.First : 0, Edge }).bottom;
				SetGuide(S.StartBottom);
				Detail::CaptureGesture(W);
				return true;
			}
			if (Cell->Row >= 0 && !Selectable(*Cell))
				return true;
			if (Indicator)
			{
				Choose(*Cell, V.Shift, V.Control, V.Control && IsSelected(*Cell), true);
				return true;
			}
			if (S.Tree && Cell->Row >= 0 && (Cell->Col == S.TreeColumn || S.RowSelect))
			{
				const auto N = S.Tree->At(Cell->Row);
				if (N.Branch)
				{
					const auto Glyph = TreeGlyph(Cell->Row, N.Level);
					const bool Hit = Cell->Col == S.TreeColumn && PtInRect(&Glyph, { P.X, P.Y });
					if (Hit || V.DoubleClick)
					{
						if (!(Hit && V.DoubleClick))
							SetExpanded(Cell->Row, !N.Children);
						return true;
					}
				}
			}
			if (Cell->Row >= 0 && !V.Control && !V.Shift)
			{
				const auto Face = S.Column(Cell->Col).Presentation;
				if (CommandFace(Face) || DirectInput(Face))
				{
					const auto R = ContentBounds(*Cell);
					const bool Action = PtInRect(&R, { P.X, P.Y }) && (CommandFace(Face) || CanEdit(*Cell));
					if (!Self || Revision != S.Revision)
						return true;
					if (Action)
					{
						Choose(Addressed, false, false, false, true);
						if (!Self || Revision != S.Revision || W != GetHandle() || S.Current != *Cell)
							return true;
						S.Drag = D::Graphic;
						S.PressedCell = *Cell;
						S.PressRevision = S.Revision;
						if (Face == TFace::Slider || Face == TFace::Rating)
							S.Preview = GraphicPosition(Face, R, Dpi, P.X);
						InvalidateRect(W, &R, FALSE);
						Detail::CaptureGesture(W);
						return true;
					}
				}
			}
			if (V.DoubleClick && Cell->Row >= 0)
			{
				Choose(Addressed, false, false, false, true);
				if (Self && S.Revision == Revision && S.Current == *Cell)
					EditOrActivate();
				return true;
			}
			if (Cell->Row == -1 && V.DoubleClick && P.X >= FilterRect(Cell->Col).right)
			{
				AutoSizeColumn(Cell->Col);
				return true;
			}
			S.StartX = P.X;
			S.StartY = P.Y;
			S.Pressed = Cell->Col;
			S.StartWidth = GetColWidth(Cell->Col);
			if (Cell->Row == -1)
			{
				const auto Button = FilterRect(Cell->Col);
				S.PressRevision = S.ColumnRevision;
				S.Drag = P.X >= Button.right ? D::Resize : S.CanFilter(Cell->Col) && P.X >= Button.left ? D::Filter : D::Heading;
			}
			else
			{
				S.Drag = D::Cells;
				S.AddRange = S.MultiSelect && V.Control;
				S.RemoveRange = S.AddRange && !V.Shift && IsSelected(*Cell);
				if (S.AddRange)
					S.DragBase = S.Selection;
			}
			if (S.Drag == D::Heading)
				InvalidateCell(*Cell);
			else if (S.Drag != D::Cells)
				Invalidate();
			Detail::CaptureGesture(W);
			if (Self && S.Drag == D::Cells)
				Choose(Addressed, V.Shift, S.AddRange, S.RemoveRange, true);
			return true;
		}
		if ((V.Kind == K::PointerMove || (V.Kind == K::PointerUp && V.Button == TPointerButton::Left)) && S.Drag != D::None)
		{
			const auto Drag = S.Drag;
			const int From = S.Pressed;
			TGridCoord Addressed;
			auto Cell = S.Hit(P, &Addressed);
			const bool Done = V.Kind == K::PointerUp;
			if (Drag == D::Graphic)
			{
				const auto Pressed = S.PressedCell;
				const auto Revision = S.PressRevision;
				if (Revision != S.Revision)
				{
					CancelInteraction();
					if (GetCapture() == W)
						ReleaseCapture();
					return true;
				}
				const auto Face = S.Column(Pressed.Col).Presentation;
				if (!Done && CommandFace(Face))
					return true;
				const auto Self = S.Owner;
				const auto R = ContentBounds(Pressed);
				if (!Self || S.Revision != Revision || S.Drag != Drag)
					return true;
				const bool Hit = PtInRect(&R, { P.X, P.Y }) != FALSE;
				const bool Slider = Face == TFace::Slider;
				if ((Slider || Face == TFace::Rating) && !IsRectEmpty(&R))
				{
					const int Preview = GraphicPosition(Face, R, Dpi, P.X);
					if (std::exchange(S.Preview, Preview) != Preview)
						InvalidateRect(W, &R, FALSE);
				}
				if (Done)
				{
					const int Preview = S.Preview;
					CancelInteraction();
					if (GetCapture() == W)
						ReleaseCapture();
					if (Self && S.Revision == Revision && (Hit || Slider))
						ActivateGraphic(Pressed, Preview < 0 ? std::nullopt : std::optional(Preview));
				}
				return true;
			}
			if (Drag == D::RowResize)
			{
				const int Top = S.Y.Offset(From + 1, Dpi);
				const int Bottom = std::max(Top + 2, S.StartBottom + P.Y - S.StartY);
				if (!Done)
				{
					SetGuide(Bottom);
					return true;
				}
				const bool Changed = Bottom != S.StartBottom;
				const TComponentRef<TDataGrid> Self(*this);
				const auto Revision = S.Revision;
				CancelInteraction();
				if (GetCapture() == W)
					ReleaseCapture();
				if (Self && Changed && S.Revision == Revision)
					SetRowHeight(From, std::max(1, MulDiv(Bottom - Top, 96, Dpi)));
				return true;
			}
			if (Drag == D::Cells && Cell && Cell->Row >= 0 && *Cell != S.Current)
			{
				const TComponentRef<TDataGrid> Self(*this);
				Choose(Addressed, true, S.AddRange, S.RemoveRange, true);
				if (!Self || S.Drag != D::Cells)
					return true;
			}
			if (Done)
			{
				if (Drag == D::Resize)
					S.ResetDrag();
				else
					CancelInteraction();
				if (GetCapture() == W)
					ReleaseCapture();
			}
			if (Drag == D::Filter)
			{
				if (Done && Cell && Cell->Row == -1 && Cell->Col == From)
				{
					const auto R = FilterRect(From);
					if (P.X >= R.left && P.X < R.right)
						ShowFilter(From, true);
				}
			}
			else if (Drag == D::Resize)
			{
				const int Width = std::max(S.Column(From).MinWidth, S.StartWidth + MulDiv(P.X - S.StartX, 96, Dpi));
				if (Done)
					ResizeColumn(From, Width, S.StartWidth);
				else
					SetColWidth(From, Width);
			}
			return true;
		}
		if (V.Kind != K::KeyDown)
			return false;
		if (V.Key == VK_DOWN && V.Alt && S.X.Count)
		{
			const int Col = S.Current.Col < 0 ? S.FilterColumn : S.Current.Col;
			if (!S.CanFilter(Col))
				return false;
			ShowFilter(Col, true);
			return true;
		}
		if (S.Current.Col >= 0 && !V.Control && !V.Alt && !V.Shift)
		{
			const auto Face = S.Column(S.Current.Col).Presentation;
			if ((V.Key == VK_SPACE && Face == TFace::CheckBox) || ((V.Key == VK_SPACE || V.Key == VK_RETURN) && CommandFace(Face)))
			{
				ActivateGraphic(S.Current);
				return true;
			}
			if ((Face == TFace::Slider || Face == TFace::Rating) && (V.Key == VK_LEFT || V.Key == VK_RIGHT || V.Key == VK_UP || V.Key == VK_DOWN) &&
				CanEdit(S.Current))
			{
				ActivateGraphic(S.Current, {}, V.Key == VK_LEFT || V.Key == VK_DOWN ? -1 : 1);
				return true;
			}
		}
		if ((V.Key == VK_F2 || V.Key == VK_RETURN) && !V.Control && !V.Alt)
			return V.Key == VK_F2 ? StartEdit(true) : EditOrActivate();
		if (TreeKey(V))
			return true;
		if (V.Key != VK_SPACE && (V.Key < VK_PRIOR || V.Key > VK_DOWN))
			return false;
		const auto Navigate = [&](TGridCoord Target, TReveal Reveal = TReveal::Selection)
		{
			if (V.Control && S.MultiSelect && !V.Shift)
			{
				// Move the focus cue alone. Shift still extends from the previous anchor.
				const auto Cell = Origin(Target);
				const bool Moved = Cell != S.Current;
				if (S.Anchor.Row < 0)
					S.Anchor = Cell;
				S.EntryColumn = Target.Col;
				S.Current = Cell;
				FinishSelection(false, Moved, true, Reveal);
			}
			else
				Choose(Target, V.Shift, V.Control && V.Shift, false, true, Reveal);
		};
		if (S.Current.Row < 0 && S.RowSelect && S.Y.Count > 1 && S.X.Count)
		{
			auto First = RowTarget(S.Selection.empty() ? 0 : S.Selection.front().First.Row);
			if (First.Row >= 0)
				Navigate(First);
			return true;
		}
		ResolveCurrent();
		TGridCoord Next = S.Current;
		if (Next.Col < 0)
			return false;
		auto Client = DataArea();
		if (S.UsesPixels(false) && (V.Key == VK_PRIOR || V.Key == VK_NEXT))
		{
			const int Distance = V.Key == VK_PRIOR ? -S.Page.Height : S.Page.Height;
			const auto ScreenY = std::clamp(S.Y.Offset(Next.Row + 1, Dpi) - S.Y.Pixels(0, Dpi), 0, S.Page.Height - 1);
			auto Self = S.Owner;
			S.ScrollBy(0, Distance);
			if (!Self)
				return true;
			Next.Row = S.Y.IndexAt(S.Y.Position(Dpi) + ScreenY, Dpi) - 1;
			if (StepCell(Next, 0, Distance > 0 ? 1 : -1, true))
				Navigate(Next, TReveal::None);
			return true;
		}
		const int Last = S.Y.Hit(Client.bottom - 1, Dpi);
		const int Limit = Last < 0 ? S.Y.Count : Last + int(S.Y.Offset(Last, Dpi) + S.Y.Pixels(Last, Dpi) <= Client.bottom);
		const int Page = std::max(1, Limit - S.Y.First);
		switch (V.Key)
		{
			case VK_LEFT:
				--Next.Col;
				break;
			case VK_RIGHT:
				++Next.Col;
				break;
			case VK_UP:
			case VK_DOWN:
				if (S.StepRow(Next, V.Key == VK_UP ? -1 : 1))
					Navigate(Next);
				return true;
			case VK_HOME:
			case VK_END:
				if (S.RowSelect)
				{
					const int Direction = V.Key == VK_HOME ? 1 : -1;
					Next.Row = Direction > 0 ? 0 : S.Y.Count - 2;
					while (Next.Row >= 0 && Next.Row < S.Y.Count - 1)
					{
						const auto Target = RowTarget(Next.Row);
						if (Target.Row >= 0)
						{
							Navigate(Target);
							break;
						}
						Next.Row += Direction;
					}
					return true;
				}
				Next.Col = V.Key == VK_HOME ? 0 : S.X.Count - 1;
				if (V.Control)
					Next.Row = V.Key == VK_HOME ? 0 : S.Y.Count - 2;
				break;
			case VK_PRIOR:
			case VK_NEXT:
			{
				const int Direction = V.Key == VK_PRIOR ? -1 : 1;
				const int First = S.Y.First - 1;
				const int Edge = Direction < 0 ? First : First + Page - 1;
				if (S.RowSelect && (Edge - Next.Row) * Direction > 0)
					Next.Row = Edge;
				else
				{
					const int Distance = S.RowSelect ? std::max(1, Page - 1) : Page;
					const int Available = Direction < 0 ? Next.Row : S.Y.Count - 2 - Next.Row;
					Next.Row += Direction * std::min(Distance, Available);
				}
				break;
			}
			case VK_SPACE:
				Choose(S.EntryAddress(Next), false, V.Control, V.Control && IsSelected(Next), true);
				return true;
			default:
				return false;
		}
		Next.Col = std::clamp(Next.Col, 0, S.X.Count - 1);
		Next.Row = std::clamp(Next.Row, 0, S.Y.Count - 2);
		const bool Home = V.Key == VK_HOME, End = V.Key == VK_END;
		const int DX = Home ? 1 : End ? -1 : V.Key == VK_RIGHT ? 1 : V.Key == VK_LEFT ? -1 : 0;
		const int DY = DX ? 0 : (V.Key == VK_PRIOR ? -1 : 1);
		if (Next == S.Current)
			return true;
		if (!End && !Home && Origin(Next) == S.Current)
		{
			Next = S.Current;
			if (!StepCell(Next, DX, DY))
				return true;
		}
		else if (!StepCell(Next, DX, DY, true))
			return true;
		if (V.Key == VK_LEFT || V.Key == VK_RIGHT)
			Choose(Next, V.Shift, false, false, true, TReveal::Cell);
		else
			Navigate(Next);
		return true;
	}

	bool TDataGrid::NativeMessage(UINT Msg, WPARAM W, LPARAM L, LRESULT& Result)
	{
		auto& D = *Data_;
		if (Msg == WM_GETDLGCODE && IsApplicationReady())
		{
			const bool Header = D.HeaderFocus >= 0;
			if (W == VK_TAB && D.HeaderTabStop && D.X.Count && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0 &&
				(GetKeyState(VK_SHIFT) < 0) == Header)
			{
				Result = GetDialogCode() | DLGC_WANTTAB;
				return true;
			}
			if ((Header && (W == VK_RETURN || W == VK_SPACE || W == VK_LEFT || W == VK_RIGHT)) ||
				((Header || D.Current.Row >= 0) && (W == VK_APPS || (W == VK_F10 && GetKeyState(VK_SHIFT) < 0))))
			{
				Result = GetDialogCode() | DLGC_WANTMESSAGE;
				return true;
			}
		}
		if (Msg == WM_CONTEXTMENU && IsApplicationReady() && GetMode() == TCreationMode::Runtime)
		{
			const bool Keyboard = L == -1;
			POINT Screen{ static_cast<short>(LOWORD(L)), static_cast<short>(HIWORD(L)) };
			const int Col = ContextColumn(Screen, Keyboard);
			if (Col >= 0)
			{
				if (Keyboard)
				{
					const auto R = CellRect({ Col, -1 });
					Screen = { R.left, R.bottom };
					ClientToScreen(GetHandle(), &Screen);
				}
				Result = 0;
				D.ColumnRightClick.Invoke(Col, { Screen.x, Screen.y });
				return true;
			}
		}
		if (Msg == WM_MOUSEHOVER && GetMode() == TCreationMode::Runtime)
			ShowLabelTip({ static_cast<short>(LOWORD(L)), static_cast<short>(HIWORD(L)) });
		if (Msg == WM_KILLFOCUS && !D.Popup)
			D.HeaderFocus = -1;
		if (Msg == WM_KEYDOWN || Msg == WM_SYSKEYDOWN || Msg == WM_KILLFOCUS || Msg == WM_CANCELMODE || Msg == WM_LBUTTONDOWN ||
			Msg == WM_RBUTTONDOWN || Msg == WM_SHOWWINDOW || Msg == WM_DESTROY || (Msg == WM_ACTIVATEAPP && !W))
			D.Tip.Hide();
		if (Msg == Detail::TCellEditors::CheckFocus)
		{
			Result = 0;
			if (GetEditor() && !Data_->Editing->OwnsFocus() && !CommitEdit() && GetEditor())
				SetFocus(Data_->Editing->InputWindow());
			return true;
		}
		if (Msg == WM_KILLFOCUS || Msg == WM_LBUTTONDOWN || Msg == WM_RBUTTONDOWN || (Msg == WM_KEYDOWN && W >= VK_PRIOR && W <= VK_DOWN))
			Data_->Prefix.clear();
		if (Msg == WM_GETDLGCODE && W == VK_RETURN &&
			(CanEdit(Data_->Current) || (Data_->Current.Row >= 0 && Data_->RowActivate.GetBindingKind() != TEventBindingKind::Empty)))
		{
			Result = GetDialogCode() | DLGC_WANTMESSAGE;
			return true;
		}
		if (Msg == WM_MOUSELEAVE)
			TrackHot({});
		if (Msg == WM_SETFONT || Msg == WM_SETTINGCHANGE)
		{
			Data_->ResetMeasurements();
			UpdateLayout();
		}
		if (Msg == WM_SETFOCUS && D.HeaderTabStop && D.X.Count && Detail::TFormAccess::ReverseTabEntry(*this))
		{
			FocusHeader(std::max(0, D.Current.Col));
			return false;
		}
		if (Msg == WM_SETFOCUS || Msg == WM_KILLFOCUS || Msg == WM_UPDATEUISTATE)
			Invalidate();
		if ((Msg != WM_HSCROLL && Msg != WM_VSCROLL) || L || !IsApplicationReady())
			return false;
		auto& S = *Data_;
		const bool Horizontal = Msg == WM_HSCROLL;
		if (S.UsesPixels(Horizontal))
		{
			Result = 0;
			return PixelScrollMessage(Horizontal, W);
		}
		std::optional<int> Next;
		if (!Horizontal && S.Y.Count > 1 && (LOWORD(W) == SB_PAGEUP || LOWORD(W) == SB_PAGEDOWN))
		{
			auto Client = DataArea();
			const auto Dpi = GridScale(GetHandle());
			if (LOWORD(W) == SB_PAGEDOWN)
			{
				const int Last = S.Y.Hit(Client.bottom - 1, Dpi);
				if (Last < 0)
					Next = S.Y.Count - 1;
				else
					Next = std::max(S.Y.First + 1, Last + (S.Y.Offset(Last, Dpi) + S.Y.Pixels(Last, Dpi) <= Client.bottom));
			}
			else if (S.Y.First > 1)
			{
				if (!MeasureRows(S.Y.First - 1, -1, Client.bottom))
					return true;
				Next = S.Y.OriginFor(S.Y.First - 1, Client.bottom, Dpi);
			}
			else
				Next = S.Y.First;
		}
		else
			Next = Detail::GridScrollTarget(GetHandle(), Horizontal, Horizontal ? S.X : S.Y, W, true);
		if (!Next)
			return false;
		if (!Horizontal && (LOWORD(W) == SB_THUMBTRACK || LOWORD(W) == SB_THUMBPOSITION) && *Next == S.LastOrigin.Row)
			*Next = S.Y.Count - 1;
		ScrollTo({ Horizontal ? *Next : S.X.First, Horizontal ? S.Y.First : *Next }, true);
		Result = 0;
		return true;
	}

#include "prepared_stored_field.inc"
	DCL_BEGIN_COLD_CODE
#include "virtual_grid_metadata.inc"
	DCL_END_COLD_CODE
#include "accessibility_virtual_grid.inc"
}
