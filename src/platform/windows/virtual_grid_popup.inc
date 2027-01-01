namespace
{
	// Rows are painted and exposed to accessibility by the check list itself.
	class TFilterList final : public TCheckListBox
	{
		std::wstring Prefix;
		DWORD LastKey = 0;

	public:
		using TCheckListBox::TCheckListBox;

	protected:
		DWORD AdditionalWindowStyle() const noexcept override
		{
			return LBS_NODATA | LBS_OWNERDRAWFIXED;
		}

		bool NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result) override
		{
			if (Message == LB_RESETCONTENT || Message == WM_KILLFOCUS)
				Prefix.clear();
			if (Message != WM_CHAR || W <= L' ' || W == 127)
				return TCheckListBox::NativeMessage(Message, W, L, Result);

			// Native type-to-select needs strings. Match against the same labels as the painter.
			const DWORD Now = GetMessageTime();
			if (Now - LastKey > 1000)
				Prefix.clear();
			LastKey = Now;
			const wchar_t Key = static_cast<wchar_t>(W);
			const bool Cycle = Prefix.size() == 1 && CompareStringOrdinal(Prefix.data(), 1, &Key, 1, TRUE) == CSTR_EQUAL;
			const auto N = GetItemCount();
			const auto Selected = GetCurrentIndex();
			const auto Start = Selected ? *Selected + (Cycle || Prefix.empty()) : 0;
			if (!Cycle)
				Prefix.push_back(Key);
			Result = 0;
			for (std::size_t I = 0; I < N; ++I)
			{
				const auto Index = (Start + I) % N;
				const auto Text = GetItem(Index);
				const int Length = static_cast<int>(Prefix.size());
				if (Text.size() >= Prefix.size() && CompareStringOrdinal(Text.data(), Length, Prefix.data(), Length, TRUE) == CSTR_EQUAL)
				{
					SetSelectedIndex(Index);
					break;
				}
			}
			return true;
		}
	};

	// This popup accepts keyboard focus, including regular tab traversal and the
	// default and cancel buttons of an owned form.
	class TGridFilterForm final : public TForm
	{
	public:
		using TForm::TForm;

	protected:
		void ConfigureFrame(DWORD& Style, DWORD& ExStyle) const override
		{
			Style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
			ExStyle = WS_EX_TOOLWINDOW;
		}
	};
}

struct TDataGrid::TFilterPopup : std::enable_shared_from_this<TFilterPopup>
{
	TComponentRef<TDataGrid> Grid;
	int Col;
	TComponentPtr<TGridFilterForm> Form;
	TTextEdit* Search;
	TCheckListBox* List;
	TCheckBox* All;
	TLabel* Status;
	bool Exclude = true, ReplaceCondition = false;
	TFilterValues Choices;
	std::vector<TDataGridValue> Values;
	std::vector<std::wstring> Labels;
	std::vector<std::size_t> Matches;

	TFilterPopup(TDataGrid& G, int C)
		: Grid(G)
		, Col(C)
		, Form(MakeComponent<TGridFilterForm>(TConstructionContext(G.GetContext())))
	{
		if (const auto* F = G.Data_->Filters.Find(C); F && F->Values)
		{
			Exclude = F->Exclude;
			Choices = *F->Values;
		}
	}

	void Finish(bool Apply, bool Restore)
	{
		if (!Grid || Grid.Get()->Data_->Popup.get() != this)
			return;
		auto Keep = shared_from_this();
		auto& G = *Grid.Get();
		G.Data_->Popup.reset();
		Form->SetVisible(false);
		if (!Grid)
			return;
		G.Invalidate();
		if (Restore && G.GetHandle())
			SetFocus(G.GetHandle());
		if (!Grid)
			return;
		const auto* F = G.Data_->Filters.Find(Col);
		const bool Changed = F && F->Condition ? ReplaceCondition
			: F                                ? F->Exclude != Exclude || F->Values->size() != Choices.size() ||
				std::ranges::any_of(Choices,
					[&](const auto& V)
					{
						return !F->Values->contains(V);
					})
				: !Exclude || !Choices.empty();
		if (Apply && Changed)
		{
			const std::vector<TDataGridValue> Selected(Choices.begin(), Choices.end());
			const auto Before = G.Data_->Revision;
			G.SetColumnFilter(Col, Selected, Exclude);
			if (Grid && G.Data_->Revision != Before && G.IsApplicationReady())
				G.Data_->FilterChange.Invoke();
		}
		if (Grid)
			G.PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	void CheckAll()
	{
		All->SetState(Choices.empty() ? (Exclude ? TCheckBoxState::Checked : TCheckBoxState::Unchecked) : TCheckBoxState::Grayed);
	}

	bool Collect()
	{
		auto Keep = shared_from_this();
		auto& G = *Grid.Get();
		auto& S = *G.Data_;
		const auto Revision = S.Revision;
		const auto Current = [&]
		{
			if (!Grid || S.Revision != Revision || S.Popup.get() != this)
				throw TGridOrderSuperseded{};
		};
		const auto C = S.Column(Col);
		const int Field = C.Field < 0 ? S.Visible[Col] : C.Field;
		const auto Source = S.Source;
		const auto Filters = S.Filters;
		TGridFormatter Format;
		TDataGridValue V;
		TFilterValues Seen;
		const int N = S.Base ? static_cast<int>(S.Base->size()) : S.SourceCount;
		try
		{
			const auto Add = [&](int Row)
			{
				if (!Filters.Accept(*Source, Row, V, Current, Col))
					return;
				V.Clear();
				Source->GetValue(Row, Field, V);
				Current();
				if (!Seen.insert(V).second)
					return;
				auto Label = Format.Display(C, V);
				if (Label.empty())
					Label = V.IsEmpty() ? L"(Blank)" : L"(Empty text)";
				Labels.emplace_back(Label);
				Values.push_back(std::move(V));
			};
			const auto* Tree = Source ? Source->GetHierarchy() : nullptr;
			const auto Visit = [&](auto& Recurse, int ParentRow, int Count) -> void
			{
				for (int I = 0; I < Count; ++I)
				{
					const int Row = ParentRow >= 0 ? Tree->GetChildRow(ParentRow, I) : S.Base ? (*S.Base)[I] : I;
					Current();
					Add(Row);
					if (Tree)
					{
						const bool Branch = Tree->HasChildren(Row);
						Current();
						if (Branch)
						{
							const int Children = Tree->GetChildCount(Row);
							Current();
							Recurse(Recurse, Row, Children);
						}
					}
				}
			};
			Visit(Visit, -1, N);
		}
		catch (const TGridOrderSuperseded&)
		{
			return false;
		}
		return true;
	}

	void Update()
	{
		auto Keep = shared_from_this();
		const auto Needle = Search->GetEditText();
		std::vector<std::wstring_view> DisplayLabels;
		std::vector<std::size_t> Checked;
		Matches.clear();
		for (std::size_t I = 0; I < Labels.size(); ++I)
		{
			if (!MatchesGridText(Labels[I], Needle, false, false))
				continue;
			if (Choices.contains(Values[I]) != Exclude)
				Checked.push_back(Matches.size());
			Matches.push_back(I);
			DisplayLabels.emplace_back(Labels[I]);
		}
		List->SetItems(DisplayLabels, {}, TIndexSet(Checked), {}, {});
		Status->SetCaption(DisplayLabels.empty() ? L"No matching values" : L"");
		CheckAll();
	}

	void Open()
	{
		auto& G = *Grid.Get();
		Form->Visible = false;
		Form->SetWindowOwner(TComponentRef<TForm>(*Detail::ParentForm(G)));
		Form->SetCaption(L"Filter " + G.Data_->Column(Col).Caption);
		RECT R = G.CellRect({ Col, -1 });
		const auto View = G.CellArea({ Col, -1 });
		IntersectRect(&R, &R, &View);
		MapWindowPoints(G.GetHandle(), nullptr, reinterpret_cast<POINT*>(&R), 2);
		MONITORINFO M{ sizeof(M) };
		GetMonitorInfoW(MonitorFromRect(&R, MONITOR_DEFAULTTONEAREST), &M);
		Form->SetGeometry(TFormGeometry{ { R.left, R.bottom }, { 276, 334 } });
		const auto Add = [&](auto& Control, int X, int Y, int W, int H)
		{
			Control.SetParent(Form.get());
			Control.SetGeometry(TChildGeometry{ { X, Y }, W, H });
		};
		Search = &Form->Create<TTextEdit>();
		Add(*Search, 8, 8, 260, 25);
		Search->SetTextHint(L"Search values");
		All = &Form->Create<TCheckBox>();
		Add(*All, 8, 36, 260, 23);
		All->SetCaption(L"Select all");
		List = &Form->Create<TFilterList>();
		Add(*List, 8, 61, 260, 205);
		Status = &Form->Create<TLabel>();
		Add(*Status, 8, 271, 260, 20);
		auto& Clear = Form->Create<TButton>();
		Add(Clear, 8, 298, 100, 27);
		Clear.SetCaption(L"Clear filter");
		auto& Ok = Form->Create<TButton>();
		Add(Ok, 122, 298, 68, 27);
		Ok.SetCaption(L"OK");
		auto& Cancel = Form->Create<TButton>();
		Add(Cancel, 198, 298, 70, 27);
		Cancel.SetCaption(L"Cancel");
		Form->SetDefaultButton(TComponentRef<TButton>(Ok));
		Form->SetCancelButton(TComponentRef<TButton>(Cancel));
		Search->GetOnAccept().BindRuntime(*Form,
			[this](TComponent&)
			{
				Finish(true, true);
			});
		Search->GetOnCancel().BindRuntime(*Form,
			[this](TComponent&)
			{
				Finish(false, true);
			});
		Search->GetOnEditChange().BindRuntime(*Form,
			[this](TComponent&)
			{
				Update();
			});
		All->GetOnClick().BindRuntime(*Form,
			[this](TComponent&)
			{
				ReplaceCondition = true;
				Exclude = All->GetChecked();
				Choices.clear();
				Update();
			});
		List->GetOnClickCheck().BindRuntime(*Form,
			[this](TComponent&, int I)
			{
				ReplaceCondition = true;
				const auto& V = Values.at(Matches.at(I));
				if (List->GetCheckedIndices().Contains(I) == Exclude)
					Choices.erase(V);
				else
					Choices.insert(V);
				CheckAll();
			});
		Clear.GetOnClick().BindRuntime(*Form,
			[this](TComponent&)
			{
				ReplaceCondition = true;
				Exclude = true;
				Choices.clear();
				Finish(true, true);
			});
		Ok.GetOnClick().BindRuntime(*Form,
			[this](TComponent&)
			{
				Finish(true, true);
			});
		Cancel.GetOnClick().BindRuntime(*Form,
			[this](TComponent&)
			{
				Finish(false, true);
			});
		Form->GetOnDeactivate().BindRuntime(*Form,
			[this](TComponent&)
			{
				Finish(false, false);
			});
		Form->Realize();
		if (!Collect())
			return;
		Update();
		if (!Grid || G.Data_->Popup.get() != this)
			return;
		RECT Popup{};
		GetWindowRect(Form->GetHandle(), &Popup);
		const int Width = Popup.right - Popup.left, Height = Popup.bottom - Popup.top;
		const int X = std::clamp(R.right - Width, M.rcWork.left, std::max(M.rcWork.left, M.rcWork.right - Width));
		const int Y = R.bottom + Height <= M.rcWork.bottom ? R.bottom : std::max(M.rcWork.top, R.top - Height);
		SetWindowPos(Form->GetHandle(), nullptr, X, Y, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
		Form->Show();
		if (Grid && G.Data_->Popup.get() == this)
			SetFocus(Search->GetHandle());
	}
};

TEvent<TDataGridHeaderButton&>& TDataGrid::GetOnHeaderButtonClick()
{
	return Data_->HeaderButtonClick;
}

bool TDataGrid::GetAllowFiltering() const
{
	GetContext().CheckThread();
	return Data_->AllowFiltering;
}

void TDataGrid::SetAllowFiltering(bool Value)
{
	CheckMutable();
	if (Data_->AllowFiltering == Value)
		return;
	Data_->AllowFiltering = Value;
	FilterButtonsChanged();
}

void TDataGrid::FilterButtonsChanged()
{
	++Data_->FilterRevision;
	if (Data_->Popup)
	{
		CloseFilter();
		return;
	}
	Invalidate();
	PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

int TDataGrid::GetOpenFilterColumn() const
{
	GetContext().CheckThread();
	return Data_->Popup ? Data_->Popup->Col : -1;
}

void TDataGrid::OpenFilter(int Col)
{
	ShowFilter(Col, false);
}

void TDataGrid::ShowFilter(int Col, bool InputChange)
{
	CheckMutable();
	auto& S = *Data_;
	S.X.Check(Col);
	if (!S.CanFilter(Col) || !IsApplicationReady() || !GetHandle() || S.OpeningFilter || GetOpenFilterColumn() == Col)
		return;
	const TComponentRef<TDataGrid> Self(*this);
	const auto ColumnStamp = S.ColumnRevision;
	CloseFilter();
	if (!Self || S.ColumnRevision != ColumnStamp || !S.CanFilter(Col) || S.Popup || !GetHandle())
		return;
	if (S.UsesPixels(true) && Col >= S.X.Fixed)
	{
		const auto Dpi = GridScale(GetHandle());
		const auto End = S.X.Prefix(Col + 1, Dpi) - S.X.Prefix(S.X.Fixed, Dpi);
		const auto At = S.X.Position(Dpi);
		const int Width = std::min(S.Page.Width, S.X.Pixels(Col, Dpi));
		if (End > At + S.Page.Width || End - Width < At)
		{
			ScrollViewport(End > At + S.Page.Width ? End - S.Page.Width : End - Width, S.ScrollPosition(false, Dpi), InputChange);
			if (!Self || S.ColumnRevision != ColumnStamp || !S.CanFilter(Col) || S.Popup || !GetHandle())
				return;
		}
	}
	TDataGridHeaderButton Button{ Col, FilterRect(Col) };
	S.OpeningFilter = true;
	try
	{
		S.HeaderButtonClick.Invoke(Button);
	}
	catch (...)
	{
		if (Self)
			S.OpeningFilter = false;
		throw;
	}
	if (!Self)
		return;
	S.OpeningFilter = false;
	if (!Button.Allow || S.ColumnRevision != ColumnStamp || !S.CanFilter(Col) || !IsApplicationReady() || !GetHandle())
		return;
	auto Popup = std::make_shared<TFilterPopup>(*this, Col);
	S.FilterColumn = Col;
	S.Popup = Popup;
	try
	{
		Popup->Open();
	}
	catch (...)
	{
		if (Self && S.Popup == Popup)
			S.Popup.reset();
		throw;
	}
	if (Self && S.Popup == Popup)
	{
		Invalidate();
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}
}

void TDataGrid::CloseFilter()
{
	CheckMutable();
	if (Data_->Popup)
		Data_->Popup->Finish(false, true);
}

RECT TDataGrid::FilterRect(int Col) const
{
	auto R = CellRect({ Col, -1 });
	const auto Dpi = GridScale(GetHandle());
	R.right -= MulDiv(4, Dpi, 96);
	R.left = std::max(R.left, R.right - MulDiv(16, Dpi, 96));
	return R;
}
