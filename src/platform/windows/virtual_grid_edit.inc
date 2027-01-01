namespace
{
	using TEditKind = TDataGridEditor;
	using TGridValueKind = TDataGridColumnKind;

	TCivilDateTime GridClock(std::chrono::milliseconds Time)
	{
		const std::chrono::hh_mm_ss Parts(Time);
		return { { 2000, 1, 1 }, static_cast<int>(Parts.hours().count()), static_cast<int>(Parts.minutes().count()),
			static_cast<int>(Parts.seconds().count()), static_cast<int>(Parts.subseconds().count()) };
	}

	std::chrono::milliseconds GridTime(TCivilDateTime Time)
	{
		using namespace std::chrono;
		return hours(Time.GetHour()) + minutes(Time.GetMinute()) + seconds(Time.GetSecond()) + milliseconds(Time.GetMillisecond());
	}

	// The text editor uses a reversible representation independent of the display mask.
	std::wstring GridEditText(const TDataGridValue& V)
	{
		if (V.IsEmpty())
			return {};
		std::string Text;
		switch (*V.GetKind())
		{
			case TGridValueKind::Integer:
				return std::to_wstring(V.GetInteger());
			case TGridValueKind::Float:
			{
				char Buffer[48];
				auto Result = std::to_chars(Buffer, Buffer + sizeof Buffer, V.GetFloat());
				Text.assign(Buffer, Result.ptr);
				break;
			}
			case TGridValueKind::Currency:
				return V.GetCurrency().ToString();
			case TGridValueKind::Date:
				Text = FormatCivilValue(V.GetDate());
				break;
			case TGridValueKind::Time:
				Text = FormatCivilValue(GridClock(V.GetTime())).substr(11);
				break;
			case TGridValueKind::DateTime:
				Text = FormatCivilValue(V.GetDateTime());
				break;
			case TGridValueKind::Text:
				return std::wstring(V.GetText());
		}
		return { Text.begin(), Text.end() };
	}

	TDataGridValue ParseGridEdit(TGridValueKind Kind, std::wstring_view Text)
	{
		TDataGridValue Value;
		if (Kind == TGridValueKind::Text)
		{
			Value.SetText(Text);
			return Value;
		}
		if (Text.empty())
			return Value;
		if (std::ranges::any_of(Text,
				[](wchar_t C)
				{
					return C > 127;
				}))
			throw std::invalid_argument("Expected a number or civil date.");
		std::string S;
		S.reserve(Text.size());
		for (wchar_t C : Text)
			S.push_back(static_cast<char>(C));
		if (Kind == TGridValueKind::Integer || Kind == TGridValueKind::Float)
		{
			const auto Parse = [&](auto& N)
			{
				auto R = std::from_chars(S.data(), S.data() + S.size(), N);
				if (R.ec != std::errc{} || R.ptr != S.data() + S.size())
					throw std::invalid_argument("Invalid number.");
			};
			if (Kind == TGridValueKind::Integer)
			{
				std::int64_t Number;
				Parse(Number);
				Value.SetInteger(Number);
			}
			else
			{
				double Number;
				Parse(Number);
				Value.SetFloat(Number);
			}
		}
		else if (Kind == TGridValueKind::Currency)
			Value.SetCurrency(TDecimal::Parse(Text));
		else
		{
			if (Kind == TGridValueKind::Time)
				S = "2000-01-01T" + S;
			const auto Date = ParseCivilValue(S);
			if (Kind == TGridValueKind::Date && std::holds_alternative<TCivilDate>(Date))
				Value.SetDate(std::get<TCivilDate>(Date));
			else if (Kind != TGridValueKind::Date && std::holds_alternative<TCivilDateTime>(Date))
			{
				const auto Time = std::get<TCivilDateTime>(Date);
				if (Kind == TGridValueKind::Time)
					Value.SetTime(GridTime(Time));
				else
					Value.SetDateTime(Time);
			}
			else
				throw std::invalid_argument("Invalid civil date.");
		}
		return Value;
	}
}

struct TDataGrid::TEditing final : Detail::TCellEditors
{
	explicit TEditing(TDataGrid& Owner)
		: TCellEditors(Owner)
		, Grid(Owner)
	{
	}

	TDataGrid& Grid;
	TDataGridEditCell Target{};
	TDataGridValue Original;
	TEditKind Type{};
	TGridValueKind Kind{};
	bool Busy = false, Dirty = false;

	struct TAction
	{
		bool& Flag;

		explicit TAction(bool& F)
			: Flag(F)
		{
			Flag = true;
		}

		~TAction()
		{
			Flag = false;
		}
	};

	void EditorChanged() override
	{
		Dirty = true;
		Grid.PublishAccessibilityChanges(std::array{ TAccessibleChange{} });
	}

	void EditorKey(UINT Key, bool Shift) override
	{
		Grid.EditKey(Key, Shift);
	}

	TWinControl& Configure(const TDataGridColumn& Column)
	{
		Type = Column.GetEditor();
		Kind = Column.Kind;
		switch (Type)
		{
			case TEditKind::Text:
			{
				auto& C = Prepare<TTextEdit>();
				C.SetMultiline(Column.WordWrap);
				return C;
			}
			case TEditKind::CheckCombo:
				return Prepare<TCheckComboBox>();
			case TEditKind::Lookup:
				return Prepare<TLookupComboBox>();
			case TEditKind::PopupMemo:
				return Prepare<TPopupMemoEdit>();
			case TEditKind::Mask:
				return Prepare<TMaskEdit>();
			case TEditKind::Buttoned:
				return Prepare<TButtonedEdit>();
			case TEditKind::Combo:
				return Prepare<TComboBox>();
			case TEditKind::ComboEx:
				return Prepare<TComboBoxEx>();
			case TEditKind::Color:
				return Prepare<TColorBox>();
			case TEditKind::Calendar:
			case TEditKind::Date:
			{
				TDatePicker& C = Type == TEditKind::Calendar ? Prepare<TCalendarPicker>() : Prepare<TDatePicker>();
				C.SetMinYear(1753);
				C.SetMaxYear(9998);
				return C;
			}
			case TEditKind::Time:
				return Prepare<TTimePicker>();
			case TEditKind::Number:
			{
				auto& C = Prepare<TNumberBox>();
				C.SetMode(TNumberBoxMode::Float);
				return C;
			}
			case TEditKind::NumericUpDown:
			{
				auto& C = Prepare<TNumericUpDown>();
				const unsigned Scale = Kind == TGridValueKind::Currency ? 4 : 0;
				C.SetRange({}, {}, {});
				C.SetIncrement(TDecimal(1));
				C.SetDecimalPlaces(Scale);
				C.SetRange({ INT64_MIN, Scale }, { INT64_MAX, Scale }, {});
				return C;
			}
			default:
				throw std::logic_error("No editor for this column.");
		}
	}

	Detail::TCellEditorValue Initial(TWinControl& Control, const TDataGridValue& V) const
	{
		const bool Empty = V.IsEmpty();
		switch (Type)
		{
			case TEditKind::Number:
				return Empty ? 0.0 : V.GetFloat();
			case TEditKind::NumericUpDown:
				return Empty ? TDecimal{} : Kind == TGridValueKind::Integer ? TDecimal(V.GetInteger()) : V.GetCurrency();
			case TEditKind::Calendar:
			case TEditKind::Date:
			{
				if (!Empty)
					return V.GetDate();
				SYSTEMTIME Now{};
				GetLocalTime(&Now);
				return TCivilDate(Now.wYear, Now.wMonth, Now.wDay);
			}
			case TEditKind::Time:
				return GridClock(Empty ? std::chrono::milliseconds{} : V.GetTime());
			case TEditKind::Combo:
			case TEditKind::ComboEx:
			{
				Detail::TCellChoice Choice{ -1, GridEditText(V) };
				const auto Match = [&](auto& C)
				{
					const auto& Items = C.GetItems();
					for (std::size_t I = 0; I < Items.GetCount(); ++I)
					{
						if constexpr (requires { Items.Get(I).Caption; })
						{
							if (Items.Get(I).Caption != Choice.Text)
								continue;
						}
						else if (C.GetItem(I) != Choice.Text)
							continue;
						Choice.Index = static_cast<int>(I);
						break;
					}
					if (!Empty && Choice.Index < 0 && C.GetStyle() == TComboBoxStyle::DropDownList)
						throw std::invalid_argument("No matching choice in the editor list.");
				};
				if (Type == TEditKind::Combo)
					Match(static_cast<TComboBox&>(Control));
				else
					Match(static_cast<TComboBoxEx&>(Control));
				return Choice;
			}
			case TEditKind::Color:
			{
				auto& C = static_cast<TColorBox&>(Control);
				for (std::size_t I = 0; I < C.GetColorCount(); ++I)
					if (Empty || V.GetText() == C.GetColorName(I))
						return C.GetColor(I);
				throw std::invalid_argument("Expected a name from the color list.");
			}
			default:
				return GridEditText(V);
		}
	}

	std::optional<TDataGridValue> Candidate() const
	{
		if (!Dirty)
			return Original;
		if (Kind == TGridValueKind::Integer || Kind == TGridValueKind::Currency || Kind == TGridValueKind::Float)
		{
			auto Text = DraftText();
			if (Text && Text->empty())
				return TDataGridValue{};
		}
		auto Draft = Read();
		if (!Draft)
			return {};
		TDataGridValue V;
		if (const auto Text = std::get_if<std::wstring>(&*Draft))
			return ParseGridEdit(Kind, *Text);
		if (const auto Choice = std::get_if<Detail::TCellChoice>(&*Draft))
			V.SetText(Choice->Text);
		else if (const auto Color = std::get_if<TColorValue>(&*Draft))
		{
			auto& C = static_cast<TColorBox&>(*Active());
			for (std::size_t I = 0; I < C.GetColorCount(); ++I)
				if (C.GetColor(I) == *Color)
				{
					V.SetText(C.GetColorName(I));
					return V;
				}
			return {};
		}
		else if (Kind == TGridValueKind::Date)
			V.SetDate(std::get<TCivilDate>(*Draft));
		else if (Kind == TGridValueKind::Time)
			V.SetTime(GridTime(std::get<TCivilDateTime>(*Draft)));
		else if (Kind == TGridValueKind::Float)
			V.SetFloat(std::get<double>(*Draft));
		else if (Kind == TGridValueKind::Currency)
			V.SetCurrency(std::get<TDecimal>(*Draft));
		else
			V.SetInteger(std::get<TDecimal>(*Draft).GetCoefficient());
		return V;
	}

	std::wstring AccessibleText() const
	{
		if (auto Text = DraftText())
			return *Text;
		if (auto V = Candidate())
			return GridEditText(*V);
		return {};
	}

	TPixelBounds Bounds() const
	{
		auto P = Target.Cell;
		auto R = Grid.CellRect(P);
		const auto& S = *Grid.Data_;
		if (S.Tree && S.TreeColumn == P.Col)
			R.left = S.TreeLayout(GridScale(Grid.GetHandle())).ContentLeft(R.left, Grid.GetLevel(P.Row));
		R.left += S.ImageInset(P.Col);
		if (S.GridLines)
		{
			if (S.HorizontalLines)
				--R.bottom;
			if (S.VerticalLines)
				--R.right;
		}
		auto Client = Grid.CellArea(P);
		if (P.Col < S.X.Fixed && S.ScrollOrigin().Holding(S.X.Fixed))
			Client.right = std::min(Client.right, S.FrozenDivider(GridScale(Grid.GetHandle())).left);
		if (!IntersectRect(&R, &Client, &R))
			return {};
		return { R.left, R.top, R.right - R.left, R.bottom - R.top };
	}
};

TEvent<TDataGridBeginEdit&>& TDataGrid::GetOnBeginEdit()
{
	return Data_->BeginEdit;
}

TEvent<TDataGridValidateEdit&>& TDataGrid::GetOnValidateEdit()
{
	return Data_->ValidateEdit;
}

TEvent<const TDataGridEndEdit&>& TDataGrid::GetOnEndEdit()
{
	return Data_->EndEdit;
}

TWinControl* TDataGrid::GetEditor() const
{
	GetContext().CheckThread();
	return Data_->Editing ? Data_->Editing->Active() : nullptr;
}

bool TDataGrid::CanEdit(TGridCoord P) const
{
	GetContext().CheckThread();
	const auto& S = *Data_;
	if (P.Row < 0 || P.Row >= GetRowCount() || P.Col < 0 || P.Col >= S.X.Count || S.Column(P.Col).Editor == TEditKind::ReadOnly ||
		GetMode() == TCreationMode::Design)
		return false;
	if (Origin(P) != P || !Selectable(P))
		return false;
	const auto Face = S.Column(P.Col).Presentation;
	if (Face != TFace::Text && !DirectInput(Face))
		return false;
	const auto Source = S.Source;
	const auto Writer = Source->GetWriter();
	return Writer && Writer->CanEdit(GetSourceRow(P.Row), S.Fields[P.Col].first);
}

bool TDataGrid::BeginEdit()
{
	return StartEdit(false);
}

bool TDataGrid::StartEdit(bool InputChange)
{
	CheckMutable();
	if (GetEditor())
		return true;
	if (!GetHandle() || !GetEnabled() || !IsApplicationReady())
		return false;
	TDispatchScope Scope(GetContext());
	auto& S = *Data_;
	const auto P = S.Current;
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = S.Revision;
	const auto Same = [&]
	{
		return Self && S.Revision == Revision && P == S.Current;
	};
	if (S.Activating || !CanEdit(P) || !Same() || S.Column(P.Col).Presentation != TFace::Text)
		return false;
	if (!S.Editing)
		S.Editing = std::make_unique<TEditing>(*this);
	auto& E = *S.Editing;
	if (E.Busy)
		return false;
	TEditing::TAction Guard(E.Busy);
	E.Target = { P, GetSourceRow(P.Row), S.Fields[P.Col].first, GetRowId(P.Row) };
	ReadValue(P, E.Original);
	if (!Same())
		return false;
	auto& C = E.Configure(S.Column(P.Col));
	TDataGridBeginEdit Args{ E.Target, C };
	S.BeginEdit.Invoke(Args);
	if (!Same() || !Args.Allow)
		return false;
	Choose(S.EntryAddress(P), false, false, false, false, TReveal::None);
	if (!Same() || !RevealCell(P, InputChange))
		return false;
	if (!Same())
		return false;
	const auto Cell = E.Bounds();
	if (!Cell.Width || !Cell.Height)
		return false;
	E.Dirty = false;
	E.Show(Cell, E.Initial(C, E.Original));
	if (!Same() || !E.Active())
		return false;
	PublishAccessibilityChanges(std::array{ TAccessibleChange{} });
	return true;
}

void TDataGrid::FinishEdit(bool Cancelled, bool Changed)
{
	auto& S = *Data_;
	auto& E = *S.Editing;
	const TDataGridEndEdit Args{ E.Target, Cancelled, Changed };
	const TComponentRef<TDataGrid> Self(*this);
	E.Hide();
	if (!Self)
		return;
	PublishEdit(Args);
}

void TDataGrid::PublishEdit(const TDataGridEndEdit& Args)
{
	const TComponentRef<TDataGrid> Self(*this);
	if (Args.Changed && IsNewRow(Args.Cell.Row) && Args.RowId == *Data_->NewId)
	{
		const auto Source = Data_->Source;
		if (Source->GetRowCount() != Args.SourceRow + 1 || Source->GetRowId(Args.SourceRow) != Args.RowId)
			throw std::logic_error("The grid writer did not append the reserved record.");
		RefreshSource();
		if (Self && Data_->CurrentId == Args.RowId)
			Choose(Data_->Current, false, false, false, false);
	}
	else if (Args.Changed && Args.Cell.Row < GetRowCount() && GetRowId(Args.Cell.Row) == Args.RowId)
		UpdateCellValue(Args.Cell);
	else
	{
		Invalidate();
		if (IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{} });
	}
	if (Self && IsApplicationReady())
		Data_->EndEdit.Invoke(Args);
}

void TDataGrid::CancelEdit()
{
	CheckMutable();
	if (!GetEditor())
		return;
	TDispatchScope Scope(GetContext());
	FinishEdit(true, false);
}

bool TDataGrid::CommitEdit()
{
	CheckMutable();
	if (!GetEditor())
		return true;
	TDispatchScope Scope(GetContext());
	auto& S = *Data_;
	auto& E = *S.Editing;
	if (E.Busy)
		return false;
	TEditing::TAction Guard(E.Busy);
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = S.Revision;
	std::optional<TDataGridValue> Candidate;
	try
	{
		Candidate = E.Candidate();
	}
	catch (const std::invalid_argument&)
	{
		return false;
	}
	catch (const std::out_of_range&)
	{
		return false;
	}
	if (!Candidate)
		return false;
	TDataGridValidateEdit Test{ E.Target, E.Original, std::move(*Candidate) };
	S.ValidateEdit.Invoke(Test);
	if (!Self || !E.Active() || Revision != S.Revision || !Test.Accept)
		return false;
	if (!Test.Value.IsEmpty() && Test.Value.GetKind() != E.Kind)
		return false;
	const auto Source = S.Source;
	if (!CanEdit(E.Target.Cell) || GetRowId(E.Target.Cell.Row) != E.Target.RowId || !Self || !E.Active() || S.Revision != Revision)
		return false;
	const bool Changed = Test.Value.GetKind() == TGridValueKind::Text && Test.Original.GetKind() == TGridValueKind::Text
		? Test.Value.GetText() != Test.Original.GetText()
		: Test.Value.Compare(Test.Original) != 0;
	if (Changed && !Source->GetWriter()->SetValue(E.Target.SourceRow, E.Target.Field, Test.Value))
		return false;
	if (!Self || !E.Active() || Revision != S.Revision)
		return false;
	FinishEdit(false, Changed);
	return true;
}

void TDataGrid::PositionEditor()
{
	if (!GetEditor())
		return;
	auto& E = *Data_->Editing;
	const auto Cell = E.Bounds();
	if (Cell.Width && Cell.Height)
		E.Move(Cell);
	else if (!E.Busy)
	{
		// An empty viewport can occur while minimizing the form. Keep the draft until layout resumes.
		auto Client = DataArea();
		if (Client.bottom > Data_->Y.Pixels(0, GridScale(GetHandle())) && Client.right > Client.left && !CommitEdit() && GetEditor())
		{
			TEditing::TAction Guard(E.Busy);
			Choose(Data_->EntryAddress(E.Target.Cell), false, false, false, false, TReveal::Cell);
		}
	}
}

void TDataGrid::EditKey(UINT Key, bool Shift)
{
	if (Key == VK_ESCAPE)
	{
		CancelEdit();
		return;
	}
	const TComponentRef<TDataGrid> Self(*this);
	auto& S = *Data_;
	const auto Revision = S.Revision;
	auto P = S.Current;
	const auto Append = IsNewRow(P.Row) ? S.NewId : std::nullopt;
	if (!CommitEdit() || !Self || GetEditor())
		return;
	if (Append && S.Revision == Revision + 1 && S.CurrentId == Append)
		P = S.Current;
	else if (Revision != S.Revision || P != S.Current)
		return;
	if (Key == VK_TAB)
	{
		const int Direction = Shift ? -1 : 1;
		do
		{
			P.Col += Direction;
			if (P.Col < 0 || P.Col >= S.X.Count)
			{
				P.Col = Shift ? S.X.Count - 1 : 0;
				P.Row += Direction;
			}
			if (P.Row < 0 || P.Row >= GetRowCount())
			{
				SendMessageW(GetAncestor(GetHandle(), GA_ROOT), WM_NEXTDLGCTL, Shift, 0);
				return;
			}
		}
		while (!CanEdit(P));
	}
	else if (Key == VK_RETURN)
		P.Row += Shift ? -1 : 1;
	else if (Key == VK_LEFT || Key == VK_RIGHT)
		P.Col += Key == VK_LEFT ? -1 : 1;
	else
		P.Row += Key == VK_UP ? -1 : 1;
	if (Key != VK_TAB)
	{
		const int DX = P.Col - S.Current.Col, DY = P.Row - S.Current.Row;
		P = S.Current;
		if (!(DY ? S.StepRow(P, DY) : StepCell(P, DX, DY)))
			return;
	}
	if (P.Col < 0 || P.Col >= S.X.Count || P.Row < 0 || P.Row >= GetRowCount())
		return;
	Choose(P, false, false, false, true, TReveal::Cell);
	if (Self && Key == VK_TAB && S.Current == P)
		StartEdit(true);
}

void TDataGrid::SetCellValue(TGridCoord P, std::wstring_view Text)
{
	if (!CanEdit(P))
		throw std::logic_error("Cell is read-only.");
	if (!GetEditor() || Data_->Current != P)
	{
		Choose(P, false, false, false, true, TReveal::Cell);
		if (Data_->Current != P || !BeginEdit())
			throw std::logic_error("Cell edit was refused.");
	}
	auto& E = *Data_->Editing;
	if (E.DraftText())
	{
		if (!SetWindowTextW(E.InputWindow(), std::wstring(Text).c_str()))
			throw std::invalid_argument("Invalid editor text.");
	}
	else
		E.Replace(E.Initial(*E.Active(), ParseGridEdit(E.Kind, Text)));
	E.Dirty = true;
	if (!CommitEdit())
		throw std::invalid_argument("Cell value was rejected.");
}
