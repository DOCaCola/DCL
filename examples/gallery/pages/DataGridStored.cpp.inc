// A football league after matchday 15. The grid's Rows property stores the 18 clubs in the form in alphabetical order,
// one value per field, and the grid edits, sorts and filters them as its own TDataGridRows source. Sorting and filtering
// change only the view. Played and points follow won, drawn and lost, so the page writes them back after each result.
// The club colors are stored as color values for the Color presentation, and OnDrawCell paints the recent form as dots.
class TDataGridStoredPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridStored::Fields FormFields;

	static constexpr int ClubField = 0, PlayedField = 1, WonField = 2, DrawnField = 3, LostField = 4, GoalsForField = 5, GoalsAgainstField = 6,
						 PointsField = 7, FormField = 8, ColorsField = 10, FieldCount = 11;
	// Sort keys and cell coordinates count the visible columns. The Colors column sits between Club and P.
	static constexpr int ClubColumn = 0, WonColumn = 3, GoalsForColumn = 6, PointsColumn = 8, FormColumn = 9;

	// Keeps the records as the form stored them for Reset.
	void ConfigureExample() override
	{
		formTable = Demo<TDataGrid>("League").Rows;
	}

	// Sort keys name the visible Pts and W columns.
	void Handle_OptionClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("League");
		if (OptionChecked())
		{
			grid.SetSortKeys(std::array{
				TDataGridSortKey{ PointsColumn, TListSortIndicator::Descending }, TDataGridSortKey{ WonColumn, TListSortIndicator::Descending } });
		}
		else
			grid.ClearSort();
		Log(sender, L"OnClick", OptionChecked() ? L"Ranked by points, then wins" : L"Stored order");
	}

	void Handle_UnbeatenClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("League");
		if (Control<TCheckBox>("Views.Example.Options.Unbeaten").Checked)
		{
			grid.SetRowFilter(
				[](const TDataGridSource& source, int row)
				{
					TDataGridValue form;
					source.GetValue(row, FormField, form);
					return !form.IsEmpty() && form.Text.find(L'L') == std::wstring_view::npos;
				});
			Log(sender, L"OnClick", std::format(L"{} clubs unbeaten in their last five", grid.RowCount));
		}
		else
		{
			grid.SetRowFilter({});
			Log(sender, L"OnClick", std::format(L"All {} clubs", grid.RowCount));
		}
	}

	// Writing at GetRowCount() appends a record. The other fields stay null until they are written, so a newcomer has no
	// recent form and no next match yet.
	void Handle_AddClubClick(TComponent& sender)
	{
		struct TNewcomer
		{
			std::wstring_view Name;
			COLORREF Color;
		};

		static constexpr std::array<TNewcomer, 3> newcomers{ TNewcomer{ L"Redcliffe Town", RGB(180, 40, 30) },
			TNewcomer{ L"Elmstead Villa", RGB(120, 30, 80) }, TNewcomer{ L"Copperfield United", RGB(190, 110, 50) } };
		const auto& newcomer = newcomers[added++ % newcomers.size()];
		auto& grid = Demo<TDataGrid>("League");
		const auto stored = grid.GetStoredRows();
		const int row = stored->GetRowCount();
		TDataGridValue value;
		value.Text = newcomer.Name;
		stored->SetValue(row, ClubField, value);
		value = {};
		value.Integer = newcomer.Color;
		stored->SetValue(row, ColorsField, value);
		value.Integer = 0;
		for (int field = PlayedField; field <= PointsField; ++field)
			stored->SetValue(row, field, value);
		grid.RefreshSource();
		for (int shown = 0; shown < grid.RowCount; ++shown)
		{
			if (grid.GetSourceRow(shown) == row)
				grid.SelectCell({ ClubColumn, shown });
		}
		Log(sender, L"OnClick", std::format(L"Added {}: {} clubs stored", ClubName(row), stored->GetRowCount()));
	}

	void Handle_RemoveClubClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("League");
		const auto stored = grid.GetStoredRows();
		const int row = grid.GetSourceRow(grid.GetCurrentCell().Row);
		const auto club = ClubName(row);
		stored->DeleteRow(row);
		grid.RefreshSource();
		Log(sender, L"OnClick", std::format(L"Removed {}: {} clubs stored", club, stored->GetRowCount()));
	}

	// Assigning Rows replaces the stored records, as loading the form does.
	void Handle_ResetClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("League");
		grid.Rows = formTable;
		added = 0;
		Log(sender, L"OnClick", std::format(L"Table reset from the form: {} clubs stored", grid.GetStoredRows()->GetRowCount()));
	}

	// Played and points are computed, so they open no editor.
	void Handle_EditStarting(TComponent& sender, TDataGridBeginEdit& edit)
	{
		if (edit.Field != PlayedField && edit.Field != PointsField)
			return;
		edit.Allow = false;
		Log(sender, L"OnBeginEdit", L"Played and points follow the results");
	}

	// A result needs a number. An empty value keeps the editor open.
	void Handle_ValidateResult(TComponent&, TDataGridValidateEdit& edit)
	{
		if (edit.Field >= WonField && edit.Field <= GoalsAgainstField && edit.Value.IsEmpty())
			edit.Accept = false;
	}

	// After a changed result the page recomputes played and points in the stored record. RefreshSource then applies the
	// ranking to the new points.
	void Handle_ResultEdited(TComponent& sender, const TDataGridEndEdit& edit)
	{
		if (!edit.Changed)
			return;
		auto& grid = Demo<TDataGrid>("League");
		const int row = edit.SourceRow;
		if (edit.Field < WonField || edit.Field > LostField)
		{
			Log(sender, L"OnEndEdit", std::format(L"{} of {} changed", grid.Columns.Get(edit.Cell.Col).Caption, ClubName(row)));
			return;
		}
		const auto stored = grid.GetStoredRows();
		const auto won = Number(row, WonField), drawn = Number(row, DrawnField), lost = Number(row, LostField);
		TDataGridValue value;
		value.Integer = won + drawn + lost;
		stored->SetValue(row, PlayedField, value);
		value.Integer = 3 * won + drawn;
		stored->SetValue(row, PointsField, value);
		grid.RefreshSource();
		Log(sender, L"OnEndEdit",
			std::format(L"{}: {} won, {} drawn, {} lost, {} points", ClubName(row), won, drawn, lost, Number(row, PointsField)));
	}

	void Handle_StylePoints(TComponent&, TDataGridCellStyle& style)
	{
		style.Bold = style.Field == PointsField;
	}

	void Handle_FormDotsClick(TComponent& sender)
	{
		formDots = Control<TCheckBox>("Views.Example.Options.FormDots").Checked;
		Demo<TDataGrid>("League").Invalidate();
		Log(sender, L"OnClick", formDots ? L"Recent form drawn as colored dots" : L"Recent form as letters");
	}

	// Paints the last five results as dots over the cell background: green for a win, gray for a draw, red for a loss.
	void Handle_DrawForm(TComponent&, TDataGridDrawCell& draw)
	{
		if (!formDots || draw.Phase != TDataGridDrawPhase::Content || draw.Field != FormField)
			return;
		TDataGridValue form;
		Demo<TDataGrid>("League").GetStoredRows()->GetValue(draw.SourceRow, FormField, form);
		if (form.IsEmpty())
			return;
		SelectObject(draw.Dc, GetStockObject(DC_BRUSH));
		SelectObject(draw.Dc, GetStockObject(DC_PEN));
		int index = 0;
		for (const auto result : form.Text)
		{
			if (result == L' ')
				continue;
			const auto color = ResultColor(result);
			SetDCBrushColor(draw.Dc, color);
			SetDCPenColor(draw.Dc, color);
			const auto dot = FormDot(draw.Bounds, index++);
			Ellipse(draw.Dc, dot.left, dot.top, dot.right, dot.bottom);
		}
		draw.Handled = true;
	}

	// A heading click sorts the view. The stored records keep their alphabetical order.
	void Handle_TableSorted(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("League");
		const auto keys = grid.GetSortKeys();
		if (keys.empty())
		{
			Log(sender, L"OnSortChange", L"Stored order");
			return;
		}
		Log(sender, L"OnSortChange",
			std::format(L"Sorted by {}, {}. The first stored club is still {}", grid.Columns.Get(keys.front().Column).Caption,
				keys.front().Direction == TListSortIndicator::Descending ? L"descending" : L"ascending", ClubName(0)));
	}

protected:
	TStringList formTable;
	int added = 0;
	bool formDots = true;

	static COLORREF ResultColor(wchar_t result)
	{
		switch (result)
		{
			case L'W':
				return RGB(46, 160, 67);
			case L'D':
				return RGB(150, 150, 150);
			default:
				return RGB(207, 52, 52);
		}
	}

	// The dot of the result at index in a Last five cell, vertically centered.
	RECT FormDot(const RECT& cell, int index)
	{
		const auto dpi = *Demo<TDataGrid>("League").GetWindowDpi();
		const int size = LogicalToPixels(TLogicalSize{ 10, 0 }, dpi).Width;
		const int gap = LogicalToPixels(TLogicalSize{ 5, 0 }, dpi).Width;
		const int inset = LogicalToPixels(TLogicalSize{ 8, 0 }, dpi).Width;
		const int left = cell.left + inset + index * (size + gap);
		const int top = (cell.top + cell.bottom - size) / 2;
		return { left, top, left + size, top + size };
	}

	std::wstring ClubName(int row)
	{
		TDataGridValue value;
		Demo<TDataGrid>("League").GetStoredRows()->GetValue(row, ClubField, value);
		return std::wstring(value.Text);
	}

	std::int64_t Number(int row, int field)
	{
		TDataGridValue value;
		Demo<TDataGrid>("League").GetStoredRows()->GetValue(row, field, value);
		return value.Integer;
	}
};
