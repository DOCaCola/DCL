void GroupedSpinValues()
{
	struct TSpinTag
	{
	};

	TNativeFixtureLease<TSpinTag> Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Amounts";
	auto& Amount = Form.Create<TNumericUpDown>();
	Amount.Parent = &Form;
	Amount.Name = "Amount";
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	CHECK(Save().find("ThousandsSeparator") == std::string::npos);
	const TDecimal Balance(INT64_MIN, 2);
	Amount.DecimalPlaces = 2;
	Amount.SetRange(Balance, TDecimal(INT64_MAX, 2), Balance);
	Amount.ThousandsSeparator = true;
	auto Copy = LoadForm(Lease.Ui(), Save());
	auto& Stored = *GetFormComponent<TNumericUpDown>(Copy.GetRoot(), "Amount").Get();
	CHECK(Stored.ThousandsSeparator && Stored.Value == Balance);
	auto& Manager = Form.Create<TActionManager>();
	auto& Bar = Manager.AddActionBar();
	auto& Ribbon = Form.Create<TRibbon>();
	Ribbon.Parent = &Form;
	auto& Group = Ribbon.AddPage(L"Home").AddGroup(L"Values");
	Group.ActionBar = TComponentRef<TActionBarItem>(Bar);
	auto& Hosted = Form.Create<TRibbonSpinEdit>();
	Hosted.Parent = &Group;
	auto& Item = Bar.AddItem();
	Item.Caption = L"Balance";
	Item.Control = TComponentRef<TWinControl>(Hosted);
	Hosted.DecimalPlaces = 2;
	Hosted.SetRange(Balance, TDecimal(INT64_MAX, 2), Balance);
	Form.Realize();
	const std::wstring Plain(Hosted.GetEditText());
	const std::wstring Grouped(Amount.GetEditText());
	CHECK(Hosted.HandleAllocated() && !Plain.empty());
	wchar_t Mark[16]{}, Separator[16]{}, Pattern[32]{};
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, Mark, 16));
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, Separator, 16));
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SGROUPING, Pattern, 32));
	CHECK(Plain == std::wstring(L"-92233720368547758") + Mark + L"08");
	if (*Separator && *Pattern >= L'1' && *Pattern <= L'9')
		CHECK(Plain != Grouped && Grouped.find(Separator) != Grouped.npos);
	Hosted.ThousandsSeparator = true;
	CHECK(Hosted.GetEditText() == Grouped);
	unsigned Changes = 0;
	Amount.GetOnValueChanged().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Amount.ThousandsSeparator = false;
	CHECK(Amount.GetEditText() == Plain && Changes == 0);
	Amount.ThousandsSeparator = true;
	Amount.Value = TDecimal(0, 2);
	const auto Editor = GetDlgItem(Amount.GetHandle(), 1);
	SetWindowTextW(Editor, Grouped.c_str());
	NativeSendMessage(Editor, WM_CHAR, VK_RETURN, 1);
	CHECK(Amount.Value == Balance && Amount.GetEditText() == Grouped && Changes == 2);
	if (*Separator)
	{
		const auto Invalid = std::wstring(L"1") + Mark + L"2" + Separator + L"3";
		SetWindowTextW(Editor, Invalid.c_str());
		NativeSendMessage(Editor, WM_CHAR, VK_RETURN, 1);
		CHECK(Amount.Value == Balance && Amount.GetEditText() == Grouped && Changes == 2);
	}
	Amount.Step(1);
	CHECK(Amount.Value == TDecimal(INT64_MIN + 100, 2) && Changes == 3);
}

class TPathEditProbe final : public TPathEdit
{
public:
	explicit TPathEditProbe(TConstructionKey Key)
		: TPathEdit(Key)
	{
	}

	unsigned Calls = 0;
	std::optional<std::wstring> Answer;

protected:
	std::optional<std::wstring> PickPath() override
	{
		++Calls;
		return Answer;
	}
};

void PathEdit()
{
	struct TPathTag
	{
	};

	TNativeFixtureLease<TPathTag> Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Browse";
	auto& Path = Form.Create<TPathEdit>();
	Path.Name = "Path";
	Path.Parent = &Form;
	CHECK(Path.PathKind == TPathKind::File && Path.AutoCompleteMode == TAutoCompleteMode::Suggest);
	Path.PathKind = TPathKind::Folder;
	Path.AutoCompleteMode = TAutoCompleteMode::SuggestAppend;
	Path.DialogTitle = L"Choose a folder";
	Path.Text = LR"(C:\Test folder)";
	auto Copy = LoadForm(Lease.Ui(), WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog()));
	auto& Stored = *GetFormComponent<TPathEdit>(Copy.GetRoot(), "Path").Get();
	CHECK(Stored.PathKind == Path.PathKind && Stored.AutoCompleteMode == Path.AutoCompleteMode && Stored.Text == Path.Text &&
		Stored.DialogTitle == Path.DialogTitle);

	auto& Field = Form.Create<TPathEditProbe>();
	Field.Parent = &Form;
	Form.Realize();
	const auto Editor = GetDlgItem(Field.GetHandle(), 1);
	const auto Button = GetDlgItem(Field.GetHandle(), 4);
	CHECK(Editor && Button);
	unsigned Changes = 0;
	Field.GetOnChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++Changes;
		});
	CHECK(SetWindowTextW(Editor, L"draft"));
	CHECK(Field.Text == L"draft" && Changes == 1);
	Field.AutoCompleteMode = TAutoCompleteMode::Append;
	Field.PathKind = TPathKind::Folder;
	Field.AutoCompleteMode = TAutoCompleteMode::None;
	Field.AutoCompleteMode = TAutoCompleteMode::Suggest;
	CHECK(Editor == GetDlgItem(Field.GetHandle(), 1) && Field.GetEditText() == L"draft");
	NativeSendMessage(Button, BM_CLICK, 0, 0);
	CHECK(Field.Calls == 1 && Changes == 1 && Field.Text == L"draft");
	Field.Answer = Path.Text;
	NativeSendMessage(Editor, WM_KEYDOWN, VK_F4, 1);
	CHECK(Field.Calls == 2 && Changes == 2 && Field.Text == Path.Text && Field.GetEditText() == Field.Text);
	Field.ReadOnly = true;
	CHECK(!IsWindowEnabled(Button) && !Field.Browse());
	NativeSendMessage(Editor, WM_KEYDOWN, VK_F4, 1);
	CHECK(Field.Calls == 2 && Changes == 2);
	Field.ReadOnly = false;
	CHECK(IsWindowEnabled(Button));
	Field.RecreateHandle();
	CHECK(Field.GetEditText() == Path.Text);
	using Microsoft::WRL::ComPtr;
	ComPtr<IRawElementProviderFragment> Parent, Child;
	CHECK(NativeAccessibleRaw(Field).As(&Parent) == S_OK);
	CHECK(Parent->Navigate(NavigateDirection_FirstChild, &Child) == S_OK && Child);
	ComPtr<IRawElementProviderSimple> Browse;
	CHECK(Child.As(&Browse) == S_OK);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Browse.Get(), UIA_InvokePatternId);
	Field.ReadOnly = true;
	VARIANT Enabled{};
	CHECK(Browse->GetPropertyValue(UIA_IsEnabledPropertyId, &Enabled) == S_OK && Enabled.vt == VT_BOOL && Enabled.boolVal == VARIANT_FALSE);
	VariantClear(&Enabled);
	CHECK(FAILED(Invoke->Invoke()) && Field.Calls == 2);
	Field.ReadOnly = false;
	Field.Answer = L"new folder";
	CHECK(Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Field.Calls == 3 && Field.Text == L"new folder" && Changes == 3);
	auto& App = Lease.App();
	const auto Original = App.GetColorMode();
	for (const auto Mode : { TColorMode::Dark, TColorMode::Light })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		// Both completion popups already exist, without typing a machine-specific path.
		std::vector<HWND> Popups;
		EnumThreadWindows(
			GetCurrentThreadId(),
			[](HWND Window, LPARAM Data) -> BOOL
			{
				wchar_t Class[64]{};
				if (GetClassNameW(Window, Class, 64) && !wcscmp(Class, L"Auto-Suggest Dropdown"))
					reinterpret_cast<std::vector<HWND>*>(Data)->push_back(Window);
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&Popups));
		CHECK(Popups.size() == 2);
		const bool Dark = Mode == TColorMode::Dark;
		for (const auto Popup : Popups)
		{
			const auto List = FindWindowExW(Popup, nullptr, WC_LISTVIEWW, nullptr);
			CHECK(List && ListView_GetBkColor(List) == (Dark ? RGB(0x29, 0x31, 0x34) : GetSysColor(COLOR_WINDOW)));
			const auto Scroll = FindWindowExW(Popup, nullptr, WC_SCROLLBARW, nullptr);
			const auto Grip = FindWindowExW(Popup, Scroll, WC_SCROLLBARW, nullptr);
			CHECK(Scroll && Grip && (GetPropW(Scroll, L"Dcl.DarkAppearance") != nullptr) == Dark);
			CHECK((GetPropW(Grip, L"Dcl.DarkAppearance") != nullptr) == Dark);
			if (Dark)
			{
				// Exercise the shell's draw notification even for an empty list.
				TPaintedMemoryDc Image(160, 24);
				DRAWITEMSTRUCT Row{ ODT_LISTVIEW, 0, 0, ODA_DRAWENTIRE, 0, List, Image.Get(), { 0, 0, 160, 24 } };
				NativeSendMessage(Popup, WM_DRAWITEM, 0, reinterpret_cast<LPARAM>(&Row));
				CHECK(Image.Pixel(1, 1) == RGB(0x29, 0x31, 0x34));
				Row.itemState = ODS_SELECTED;
				NativeSendMessage(Popup, WM_DRAWITEM, 0, reinterpret_cast<LPARAM>(&Row));
				CHECK(Image.Pixel(1, 1) == GetSysColor(COLOR_HIGHLIGHT));
			}
		}
	}
	App.SetColorMode(Original);
	App.ProcessMessages();
}

void EditFamily()
{
	PathEdit();
	GroupedSpinValues();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& IP = Root.Create<TIPAddress>();
	IP.Parent = &Root;
	CHECK(IP.FilledFieldCount == 0);
	IP.Address = L"127.0.0.1";
	CHECK(IP.FilledFieldCount == 4);
	auto& Memo = Root.Create<TTextEdit>();
	Memo.Parent = &Root;
	Memo.Multiline = true;
	Memo.SetText(L"committed");
	auto& Mask = Root.Create<TMaskEdit>();
	Mask.Parent = &Root;
	auto& Hot = Root.Create<THotKey>();
	Hot.Parent = &Root;
	auto& Label = Root.Create<TLabeledEdit>();
	Label.Parent = &Root;
	auto& Buttons = Root.Create<TButtonedEdit>();
	Buttons.Parent = &Root;
	auto& Decimal = Root.Create<TNumericUpDown>();
	Decimal.Parent = &Root;
	auto& Domain = Root.Create<TDomainUpDown>();
	Domain.Parent = &Root;
	Mask.SetEditMask(L"!999;0;_");
	Mask.SetText(L"1");
	CHECK(Mask.GetEditText() == L"__1");
	Mask.SetText(L"");
	Mask.SetEditMask(L">LL-00;0;_");
	Mask.SetText(L"ab1");
	const TShortcut Shortcut{ 'K', true, true, false };
	Hot.SetHotKey(Shortcut);
	Label.SetLabelCaption(L"Quantity");
	Label.SetLabelPosition(TLabelPosition::Left);
	Buttons.SetRightButtonVisible(true);
	Buttons.SetRightButtonCaption(L"Go");
	Decimal.SetDecimalPlaces(2);
	Decimal.SetRange(TDecimal::Parse(L"-2.00"), TDecimal::Parse(L"10.00"), TDecimal::Parse(L"1.10"));
	Decimal.SetIncrement(TDecimal::Parse(L"0.05"));
	const std::array<std::wstring_view, 3> Choices{ L"First", L"Second", L"Third" };
	Domain.SetItems(TStringList(Choices));
	Domain.SetItemIndex(0);
	Domain.SetWrap(true);
	Root.Realize();
	CHECK(!IsWindowVisible(Root.GetHandle()));
	CHECK(IP.FilledFieldCount == 4);
	IP.Address = L"";
	CHECK(SetWindowTextW(FindWindowExW(IP.GetHandle(), nullptr, WC_EDITW, nullptr), L"12"));
	CHECK(IP.FilledFieldCount == 1 && IP.Address.empty());
	IP.RecreateHandle();
	CHECK(IP.FilledFieldCount == 1 && IP.Address.empty());
	NativeSendMessage(Memo.GetHandle(), EM_SETSEL, 0, -1);
	NativeSendMessage(Memo.GetHandle(), WM_CHAR, 0xd840, 1);
	CHECK(Memo.GetEditStatus() == TTextEditStatus::Invalid);
	const auto Incomplete = Memo.GetEditText();
	const auto Selection = Memo.GetSelection();
	Memo.CharCase = TEditCharCase::UpperCase;
	Memo.TextHint = L"Memo";
	Memo.WordWrap = false;
	Memo.HorizontalScroll = true;
	CHECK(Memo.GetEditStatus() == TTextEditStatus::Invalid && Memo.GetEditText() == Incomplete && Memo.GetSelection() == Selection);
	CHECK(Memo.GetText() == L"committed");
	Memo.MaxLength = 0;
	CHECK(NativeSendMessage(Memo.GetHandle(), EM_GETLIMITTEXT, 0, 0) == UINT_MAX);
	NativeSendMessage(Memo.GetHandle(), WM_CHAR, 0xdc00, 1);
	CHECK(Memo.GetEditStatus() == TTextEditStatus::Ready && Memo.GetText() == L"committed");
	const auto Edit = GetDlgItem(Mask.GetHandle(), 1);
	Mask.MaxLength = 2;
	Mask.CharCase = TEditCharCase::LowerCase;
	CHECK(NativeSendMessage(Edit, EM_GETLIMITTEXT, 0, 0) == 5);
	CHECK(Mask.GetEditText() == L"AB-1_" && !Mask.GetMaskCompleted());
	NativeSendMessage(Edit, WM_KILLFOCUS, 0, 0);
	CHECK(!Mask.GetMaskCompleted());
	NativeSendMessage(Edit, EM_SETSEL, 4, 4);
	NativeSendMessage(Edit, WM_CHAR, 'x', 0);
	CHECK(!Mask.GetMaskCompleted());
	NativeSendMessage(Edit, WM_CHAR, '2', 0);
	CHECK(Mask.GetMaskCompleted() && Mask.GetText() == L"AB12");
	NativeSendMessage(Edit, WM_UNDO, 0, 0);
	CHECK(!Mask.GetMaskCompleted());
	NativeSendMessage(Edit, EM_SETSEL, 4, 4);
	NativeSendMessage(Edit, WM_CHAR, '2', 0);
	CHECK(Mask.GetMaskCompleted());
	CHECK(NativeSendMessage(Hot.GetHandle(), HKM_GETHOTKEY, 0, 0) == MAKEWORD('K', HOTKEYF_CONTROL | HOTKEYF_SHIFT));
	unsigned Changed = 0;
	Hot.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changed;
		});
	NativeSendMessage(Hot.GetHandle(), HKM_SETHOTKEY, MAKEWORD(VK_F2, HOTKEYF_ALT), 0);
	NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(Hot.GetControlId(), EN_CHANGE), reinterpret_cast<LPARAM>(Hot.GetHandle()));
	CHECK(Changed == 1 && Hot.GetHotKey()->Key == VK_F2 && Hot.GetHotKey()->Alt);
	RECT LabelBounds{}, EditBounds{};
	CHECK(NativeSendMessage(GetDlgItem(Label.GetHandle(), 2), WM_GETFONT, 0, 0) != 0);
	GetWindowRect(GetDlgItem(Label.GetHandle(), 2), &LabelBounds);
	GetWindowRect(GetDlgItem(Label.GetHandle(), 1), &EditBounds);
	CHECK(LabelBounds.right < EditBounds.left && Label.GetComponentCount() == 0);
	unsigned Clicks = 0;
	Buttons.Text = L"Open report";
	CHECK(Buttons.GetEditText() == L"Open report");
	Buttons.RecreateHandle();
	CHECK(Buttons.GetEditText() == L"Open report");
	Buttons.GetOnRightButtonClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++Clicks;
		});
	NativeSendMessage(GetDlgItem(Buttons.GetHandle(), 4), BM_CLICK, 0, 0);
	CHECK(Clicks == 1);
	Buttons.MaxLength = 2;
	Buttons.CharCase = TEditCharCase::LowerCase;
	Buttons.LeftButtonVisible = true;
	Buttons.RightButtonEnabled = false;
	Buttons.RecreateHandle();
	const auto Field = GetDlgItem(Buttons.GetHandle(), 1);
	const auto LeftButton = GetDlgItem(Buttons.GetHandle(), 3), RightButton = GetDlgItem(Buttons.GetHandle(), 4);
	CHECK(Buttons.GetEditText() == L"Open report" && !IsWindowEnabled(RightButton) && IsWindowEnabled(LeftButton));
	Buttons.MaxLength = 100000;
	CHECK(NativeSendMessage(Field, EM_GETLIMITTEXT, 0, 0) == 100000);
	Buttons.MaxLength = 0;
	CHECK(NativeSendMessage(Field, EM_GETLIMITTEXT, 0, 0) == INT_MAX - 1);
	Buttons.MaxLength = 2;
	CHECK(NativeSendMessage(Field, EM_GETLIMITTEXT, 0, 0) == 2);
	NativeSendMessage(Field, EM_SETSEL, 0, -1);
	// An overlong replacement exercises the same native limit without the rejected keystroke's alert.
	NativeSendMessage(Field, WM_CHAR, L'A', 1);
	NativeSendMessage(Field, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"BC"));
	CHECK(Buttons.Text == L"ab" && Buttons.GetEditText() == L"ab");
	NativeSendMessage(RightButton, BM_CLICK, 0, 0);
	CHECK(Clicks == 1);
	auto& Images = Root.Create<TImageList>();
	CHECK(Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba))) == 0);
	Buttons.Images = TComponentRef<TImageList>(Images);
	Buttons.LeftButtonImageIndex = 0;
	CHECK(NativeSendMessage(LeftButton, BM_GETIMAGE, IMAGE_ICON, 0) != 0 && !NativeSendMessage(RightButton, BM_GETIMAGE, IMAGE_ICON, 0));
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Ancillary)));
	Buttons.RightButtonImageIndex = 1;
	Images.Move(0, 1);
	CHECK(Buttons.LeftButtonImageIndex == 0 && Buttons.RightButtonImageIndex == 1);
	const auto Moved = Images.GetImages();
	const std::array Entries{ Moved.GetAsset(1), Moved.GetAsset(0) };
	const TImageListEditRequest Request{ Buttons.GetImages(),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), TImageCollection(Entries), { 1, 0 } } };
	PrepareImageListEdit(std::span(&Request, 1)).Apply();
	CHECK(Buttons.RightButtonImageIndex == 0 && Buttons.LeftButtonImageIndex == 1);
	Images.Remove(1);
	CHECK(Buttons.LeftButtonImageIndex == -1 && !NativeSendMessage(LeftButton, BM_GETIMAGE, IMAGE_ICON, 0));
	unsigned Opens = 0;
	auto& Menu = Root.Create<TContextMenu>();
	Menu.AddItem(TMenuItemKind::Command).Caption = L"Run";
	Menu.GetOnOpening().BindRuntime(Root,
		[&](TComponent&)
		{
			++Opens;
			CHECK(Menu.GetPopupComponent().Get() == &Buttons);
			Menu.CancelOpening();
		});
	Buttons.RightButtonEnabled = true;
	Buttons.LeftButtonDropDownMenu = TComponentRef<TContextMenu>(Menu);
	Buttons.RightButtonDropDownMenu = TComponentRef<TContextMenu>(Menu);
	Root.Show();
	NativeSendMessage(LeftButton, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
	Buttons.LeftButtonDropDownMenu = {};
	NativeSendMessage(RightButton, BM_CLICK, 0, 0);
	CHECK(Opens == 2 && Clicks == 1);
	Buttons.RightButtonDropDownMenu = {};
	NativeSendMessage(RightButton, BM_CLICK, 0, 0);
	CHECK(Clicks == 2);
	Root.SetVisible(false);
	auto SpinDelta = [](TCustomEditBox& C, int Amount)
	{
		NMUPDOWN Notification{};
		Notification.hdr = { GetDlgItem(C.GetHandle(), 5), 5, UDN_DELTAPOS };
		Notification.iDelta = Amount;
		NativeSendMessage(C.GetHandle(), WM_NOTIFY, 5, reinterpret_cast<LPARAM>(&Notification));
	};
	unsigned ValueChanges = 0;
	Decimal.GetOnValueChanged().BindRuntime(Root,
		[&](TComponent&)
		{
			++ValueChanges;
		});
	Decimal.SetValue(Decimal.GetValue());
	CHECK(ValueChanges == 0);
	SpinDelta(Decimal, 1);
	CHECK(ValueChanges == 1);
	CHECK(Decimal.GetValue() == TDecimal::Parse(L"1.15"));
	const auto NumberEdit = GetDlgItem(Decimal.GetHandle(), 1);
	unsigned TextChanges = 0;
	Decimal.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++TextChanges;
		});
	SetWindowTextW(NumberEdit, L"bad");
	CHECK(TextChanges == 1 && ValueChanges == 1);
	NativeSendMessage(NumberEdit, WM_KILLFOCUS, 0, 0);
	wchar_t DecimalMark[16]{};
	CHECK(GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, DecimalMark, 16) > 0);
	CHECK(Decimal.GetEditText() == std::wstring(L"1") + DecimalMark + L"15");
	Decimal.SetRange(TDecimal(INT64_MIN, 2), TDecimal(INT64_MAX, 2), TDecimal(INT64_MAX - 1, 2));
	Decimal.Step(2);
	CHECK(Decimal.GetValue().GetCoefficient() == INT64_MAX);
	CHECK(TDecimal::Parse(L"-9223372036.854775808").GetCoefficient() == INT64_MIN);
	Decimal.SetIncrement(TDecimal(-2, 2));
	Decimal.Step(1);
	CHECK(Decimal.GetValue().GetCoefficient() == INT64_MAX - 2);
	SpinDelta(Domain, 1);
	CHECK(Domain.GetItemIndex() == 2 && Domain.GetEditText() == L"Third");
	const auto ChoicesEdit = GetDlgItem(Domain.GetHandle(), 1);
	SetWindowTextW(ChoicesEdit, L"sec");
	NativeSendMessage(ChoicesEdit, WM_CHAR, VK_RETURN, 0);
	CHECK(Domain.GetItemIndex() == 1);
	Domain.SetReadOnly(true);
	NativeSendMessage(ChoicesEdit, WM_CHAR, L't', 0);
	CHECK(Domain.GetItemIndex() == 2 && Domain.GetEditText() == L"Third");
	NativeSendMessage(ChoicesEdit, WM_KEYDOWN, VK_UP, 0);
	CHECK(Domain.GetItemIndex() == 1);
	NativeSendMessage(ChoicesEdit, WM_KEYDOWN, VK_DOWN, 0);
	CHECK(Domain.GetItemIndex() == 2);
	Mask.RecreateHandle();
	CHECK(Mask.GetEditText() == L"AB-12" && Mask.GetMaskCompleted());
	Mask.SetText(L"");
	Mask.SetEditMask(L"");
	CHECK(NativeSendMessage(GetDlgItem(Mask.GetHandle(), 1), EM_GETLIMITTEXT, 0, 0) == 2);
}
