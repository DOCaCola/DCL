namespace
{
	constexpr bool ValueOption(unsigned Flags, TValueKeyOption Option)
	{
		return (Flags & static_cast<unsigned>(Option)) != 0;
	}

	constexpr bool ValueOption(unsigned Flags, TValueDisplayOption Option)
	{
		return (Flags & static_cast<unsigned>(Option)) != 0;
	}

	unsigned NormalizeKeyOptions(unsigned Before, unsigned After)
	{
		if (ValueOption(After, TValueKeyOption::Add) && !ValueOption(After, TValueKeyOption::Edit))
		{
			if (ValueOption(Before, TValueKeyOption::Edit))
				return After & ~static_cast<unsigned>(TValueKeyOption::Add);
			return After | TValueKeyOption::Edit;
		}
		return After;
	}

	struct TValueKeyLess
	{
		bool operator()(std::wstring_view A, std::wstring_view B) const
		{
			return CompareStringOrdinal(A.data(), Detail::CheckedIntegerCast<int>(A.size()), B.data(), Detail::CheckedIntegerCast<int>(B.size()),
					   TRUE) == CSTR_LESS_THAN;
		}
	};

	bool EqualValueKey(std::wstring_view A, std::wstring_view B)
	{
		return CompareStringOrdinal(A.data(), Detail::CheckedIntegerCast<int>(A.size()), B.data(), Detail::CheckedIntegerCast<int>(B.size()), TRUE) ==
			CSTR_EQUAL;
	}

	std::pair<std::wstring, std::wstring> ValueParts(const std::wstring& S)
	{
		auto I = S.find(L'=');
		if (I == S.npos)
			throw std::invalid_argument("Value list entries must contain key=value.");
		return { S.substr(0, I), S.substr(I + 1) };
	}

	void CheckValueList(const TStringList& Strings, const TStringList& Titles, unsigned Keys, unsigned Display, const TValueItemProps& Props)
	{
		if (Titles.GetCount() != 2 || Keys > 15 || Display > 7 || Strings.GetCount() > static_cast<std::size_t>(INT_MAX - 2))
			throw std::invalid_argument("Invalid value list dimensions or options.");
		std::set<std::wstring, TValueKeyLess> Names;
		for (const auto& S : Strings.GetValues())
		{
			auto [Key, Value] = ValueParts(S);
			if (Key.empty() || S.find(L'\0') != S.npos)
				throw std::invalid_argument("A key must have a name.");
			if (!Names.insert(Key).second && ValueOption(Keys, TValueKeyOption::Unique))
				throw std::invalid_argument("A unique key is required.");
		}
		ValidateValueItemProps(Props);
		std::set<std::wstring, TValueKeyLess> Configured;
		for (const auto& P : Props.GetValues())
		{
			if (!Configured.insert(P.Key).second)
				throw std::invalid_argument("Duplicate item properties key.");
			if (!Names.contains(P.Key))
				throw std::invalid_argument("ItemProps names an absent key.");
			Detail::TMaskPattern Mask(P.EditMask);
		}
	}

	TValueItemProps RetainKeyProperties(const TStringList& Strings, const TValueItemProps& Props)
	{
		std::set<std::wstring, TValueKeyLess> Names;
		for (const auto& S : Strings.GetValues())
			Names.insert(ValueParts(S).first);
		std::vector<TValueItemProp> Kept;
		for (const auto& P : Props.GetValues())
			if (Names.contains(P.Key))
				Kept.push_back(P);
		return TValueItemProps(Kept);
	}
} // namespace

TValueListEditor::TValueListEditor(TConstructionKey K)
	: TDrawGrid(K)
	, Titles_(std::array<std::wstring_view, 2>{ L"Key", L"Value" })
	, Validate_(*this)
	, GetPickList_(*this)
	, EditButtonClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 306, 300 });
	SetColCount(2);
	SetDefaultRowHeight(18);
	SetDefaultColWidth(150);
	SetOptions(TGridOption::FixedVertLine | TGridOption::FixedHorzLine | TGridOption::VertLine | TGridOption::HorzLine | TGridOption::Editing |
		TGridOption::Tabs | TGridOption::ColSizing | TGridOption::ThumbTracking);
	Project();
}

void TValueListEditor::Project()
{
	const int Fixed = ValueOption(Display_, TValueDisplayOption::ColumnTitles) ? 1 : 0;
	const int Count = Fixed + std::max(1, static_cast<int>(Strings_.GetCount()) + (ValueOption(Keys_, TValueKeyOption::Add) ? 1 : 0));
	if (GetFixedRows() > Fixed)
		SetFixedRows(Fixed);
	SetRowCount(Count);
	SetFixedRows(Fixed);
	SetFixedCols(ValueOption(Keys_, TValueKeyOption::Edit) ? 0 : 1);
	if (GetHandle())
	{
		RECT R{};
		GetClientRect(GetHandle(), &R);
		Resize({ R.right, R.bottom });
	}
	Invalidate();
}

void TValueListEditor::Resize(TPixelSize Client)
{
	TDrawGrid::Resize(Client);
	if (ValueOption(Display_, TValueDisplayOption::AutoColResize) && GetHandle() && Client.Width > 0)
	{
		const auto Width = PixelsToLogical(Client, *GetWindowDpi()).Width;
		if (!ValueOption(Display_, TValueDisplayOption::KeyColFixed))
		{
			const int First = std::max(1, Width / 2);
			if (GetColWidth(0) != First)
				SetColWidth(0, First);
		}
		const int Last = std::max(1, Width - GetColWidth(0));
		if (GetColWidth(1) != Last)
			SetColWidth(1, Last);
	}
}

void TValueListEditor::SetStrings(const TStringList& S)
{
	CheckMutable();
	auto P = RetainKeyProperties(S, Props_);
	CheckValueList(S, Titles_, Keys_, Display_, P);
	EndEdit(false);
	Strings_ = S;
	Props_ = std::move(P);
	Project();
}

void TValueListEditor::SetTitleCaptions(const TStringList& S)
{
	CheckMutable();
	CheckValueList(Strings_, S, Keys_, Display_, Props_);
	Titles_ = S;
	Invalidate();
}

void TValueListEditor::SetKeyOptions(TValueKeyOptions V)
{
	CheckMutable();
	V = NormalizeKeyOptions(Keys_, V);
	CheckValueList(Strings_, Titles_, V, Display_, Props_);
	EndEdit(false);
	Keys_ = V;
	Project();
}

void TValueListEditor::SetDisplayOptions(TValueDisplayOptions V)
{
	CheckMutable();
	CheckValueList(Strings_, Titles_, Keys_, V, Props_);
	EndEdit(false);
	Display_ = V;
	Project();
}

void TValueListEditor::SetItemProps(const TValueItemProps& P)
{
	CheckMutable();
	CheckValueList(Strings_, Titles_, Keys_, Display_, P);
	EndEdit(false);
	Props_ = P;
	Invalidate();
}

TValueItemProp TValueListEditor::GetItemProp(std::wstring_view Key) const
{
	GetContext().CheckThread();
	for (const auto& P : Props_.GetValues())
		if (EqualValueKey(P.Key, Key))
			return P;
	TValueItemProp P;
	P.Key = Key;
	return P;
}

void TValueListEditor::SetItemProp(const TValueItemProp& P)
{
	auto Span = Props_.GetValues();
	std::vector<TValueItemProp> Next(Span.begin(), Span.end());
	auto I = std::ranges::find_if(Next,
		[&](const auto& Current)
		{
			return EqualValueKey(Current.Key, P.Key);
		});
	if (I == Next.end())
		Next.push_back(P);
	else
		*I = P;
	SetItemProps(TValueItemProps(Next));
}

std::wstring TValueListEditor::CellText(TGridCoord P) const
{
	if (P.Row < GetFixedRows())
		return Titles_.GetValues()[P.Col];
	const auto I = static_cast<std::size_t>(P.Row - GetFixedRows());
	if (I >= Strings_.GetCount())
		return {};
	auto [Key, Value] = ValueParts(Strings_.GetValues()[I]);
	return P.Col ? Value : Key;
}

bool TValueListEditor::CanEdit(TGridCoord P) const
{
	if (!TDrawGrid::CanEdit(P))
		return false;
	if (static_cast<std::size_t>(P.Row - GetFixedRows()) == Strings_.GetCount())
		return P.Col == 0 && ValueOption(Keys_, TValueKeyOption::Add);
	return !GetItemProp(CellText({ 0, P.Row })).ReadOnly && (P.Col || ValueOption(Keys_, TValueKeyOption::Edit));
}

bool TValueListEditor::ValidateEdit(TGridCoord P, std::wstring& Text)
{
	auto Key = CellText({ 0, P.Row });
	if (P.Col == 0)
	{
		if (Text.empty() || Text.find(L'=') != Text.npos)
			return false;
		if (ValueOption(Keys_, TValueKeyOption::Unique) && !EqualValueKey(Key, Text))
			for (const auto& S : Strings_.GetValues())
				if (EqualValueKey(ValueParts(S).first, Text))
					return false;
	}
	else
	{
		const auto Rule = GetItemProp(Key);
		if (!Rule.EditMask.empty())
		{
			Detail::TMaskPattern Mask(Rule.EditMask);
			try
			{
				Text = Mask.Value(Mask.AcceptDisplay(Text) ? Text : Mask.Format(Text));
			}
			catch (const std::invalid_argument&)
			{
				return false;
			}
		}
	}
	TValueValidateArgs A{ P, Key, Text };
	Validate_.Invoke(A);
	Text = std::move(A.Value);
	return A.Allow;
}

void TValueListEditor::StoreText(TGridCoord P, const std::wstring& Text)
{
	auto Span = Strings_.GetValues();
	std::vector<std::wstring> Lines(Span.begin(), Span.end());
	auto Index = static_cast<std::size_t>(P.Row - GetFixedRows());
	auto Props = Props_;
	if (Index == Lines.size())
	{
		Lines.push_back(Text + L"=");
	}
	else
	{
		auto [Key, Value] = ValueParts(Lines[Index]);
		Lines[Index] = P.Col ? Key + L"=" + Text : Text + L"=" + Value;
		if (!P.Col && Key != Text)
		{
			auto Values = Props.GetValues();
			std::vector<TValueItemProp> Next(Values.begin(), Values.end());
			for (auto& V : Next)
				if (EqualValueKey(V.Key, Key))
					V.Key = Text;
			Props = TValueItemProps(Next);
		}
	}
	auto S = StringValues(Lines);
	CheckValueList(S, Titles_, Keys_, Display_, Props);
	Strings_ = S;
	Props_ = Props;
	Project();
}

bool TValueListEditor::Input(const TCustomInput& V)
{
	if (V.Kind == TCustomInputKind::KeyDown && V.Key == VK_DELETE && V.Control && ValueOption(Keys_, TValueKeyOption::Delete))
	{
		const int I = GetRow() - GetFixedRows();
		auto Span = Strings_.GetValues();
		if (I >= 0 && static_cast<std::size_t>(I) < Span.size())
		{
			std::vector<std::wstring> Next(Span.begin(), Span.end());
			Next.erase(Next.begin() + I);
			SetStrings(StringValues(Next));
		}
		return true;
	}
	if (V.Kind == TCustomInputKind::KeyDown && V.Key == VK_INSERT && ValueOption(Keys_, TValueKeyOption::Add))
	{
		SelectCell({ 0, GetRowCount() - 1 });
		BeginEdit();
		return true;
	}
	const int OldWidth = GetColWidth(0);
	const TComponentRef<TValueListEditor> Self(*this);
	auto Handled = TDrawGrid::Input(V);
	if (Self && GetHandle() && ValueOption(Display_, TValueDisplayOption::AutoColResize) && OldWidth != GetColWidth(0))
	{
		RECT Client{};
		GetClientRect(GetHandle(), &Client);
		Resize({ Client.right, Client.bottom });
	}
	return Handled;
}

TStringList TValueListEditor::GetStrings() const
{
	GetContext().CheckThread();
	return Strings_;
}

TStringList TValueListEditor::GetTitleCaptions() const
{
	GetContext().CheckThread();
	return Titles_;
}

TValueKeyOptions TValueListEditor::GetKeyOptions() const
{
	GetContext().CheckThread();
	return Keys_;
}

TValueDisplayOptions TValueListEditor::GetDisplayOptions() const
{
	GetContext().CheckThread();
	return Display_;
}

TValueItemProps TValueListEditor::GetItemProps() const
{
	GetContext().CheckThread();
	return Props_;
}

TEvent<TValueValidateArgs&>& TValueListEditor::GetOnValidate()
{
	return Validate_;
}

TEvent<TValuePickListArgs&>& TValueListEditor::GetOnGetPickList()
{
	return GetPickList_;
}

TEvent<TValueButtonArgs&>& TValueListEditor::GetOnEditButtonClick()
{
	return EditButtonClick_;
}
