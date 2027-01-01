HWND TDrawGrid::CreatePickEditor(const RECT& R, const TStringList& Items, const std::wstring& Text, bool ReadOnly)
{
	auto Pick = MakeComponent<Detail::TGridPickEdit>(TConstructionContext(GetContext()));
	Pick->Visible = false;
	Pick->ReadOnly = ReadOnly;
	Pick->Attach(*this);
	Pick->Realize();
	Detail::TControlAccess::SetViewPixelBounds(*Pick, { R.left, R.top, R.right - R.left, R.bottom - R.top });
	std::vector<std::wstring_view> Labels(Items.GetValues().begin(), Items.GetValues().end());
	const auto Match = std::ranges::find(Labels, Text);
	Pick->SetItems(Labels, Match == Labels.end() ? std::nullopt : std::optional<std::size_t>(Match - Labels.begin()));
	Pick->SetText(Text);
	Pick->PopupAccessibilityRoot = TComponentRef<TWinControl>(*Pick);
	Pick->Picked = [this]
	{
		EndEdit(true);
	};
	Pick->Visible = true;
	Grid_->Pick = std::move(Pick);
	return Grid_->Pick->GetHandle();
}

HWND TValueListEditor::CreateCellEditor(TGridCoord P, const RECT& R, const std::wstring& Text)
{
	if (!P.Col)
		return TDrawGrid::CreateCellEditor(P, R, Text);
	auto Key = CellText({ 0, P.Row });
	auto Prop = GetItemProp(Key);
	const TComponentRef<TValueListEditor> Self(*this);
	TValuePickListArgs A{ Key, Prop.PickList };
	GetPickList_.Invoke(A);
	if (!Self || !GetHandle() || GetCol() != P.Col || GetRow() != P.Row)
		return nullptr;
	if (Prop.EditStyle == TValueEditStyle::PickList || (Prop.EditStyle == TValueEditStyle::Simple && A.Items.GetCount()))
	{
		return CreatePickEditor(R, A.Items, Text, false);
	}
	const auto Display = Prop.EditMask.empty() ? Text : Detail::TMaskPattern(Prop.EditMask).Format(Text);
	auto W = TDrawGrid::CreateCellEditor(P, R, Display);
	if (W && !Prop.EditMask.empty())
	{
		try
		{
			Detail::InstallInplaceMask(*this, W, Detail::TMaskPattern(Prop.EditMask));
		}
		catch (...)
		{
			DestroyWindow(W);
			throw;
		}
	}
	if (W && Prop.EditStyle == TValueEditStyle::Ellipsis)
	{
		const int Width = std::max(16L, R.bottom - R.top);
		RECT Client{};
		GetClientRect(W, &Client);
		HWND B = CreateWindowExW(0, WC_BUTTONW, L"\u2026", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, std::max(0L, Client.right - Width), 0, Width,
			Client.bottom, W, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
		if (!B)
		{
			DestroyWindow(W);
			return nullptr;
		}
		SendMessageW(W, EM_SETMARGINS, EC_RIGHTMARGIN, MAKELPARAM(0, Width));
	}
	return W;
}

void TValueListEditor::EditButton(TGridCoord P)
{
	auto W = GetEditorHandle();
	if (!W)
		return;
	std::wstring Text(GetWindowTextLengthW(W) + 1, L'\0');
	Text.resize(GetWindowTextW(W, Text.data(), static_cast<int>(Text.size())));
	TValueButtonArgs A{ CellText({ 0, P.Row }), Text };
	const TComponentRef<TValueListEditor> Self(*this);
	EditButtonClick_.Invoke(A);
	if (Self && GetEditorHandle() == W)
		SetWindowTextW(W, A.Value.c_str());
}
