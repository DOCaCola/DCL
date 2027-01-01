struct TBitRequestProbe
{
	unsigned Close = 0, Help = 0;

	static LRESULT CALLBACK Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Probe = *reinterpret_cast<TBitRequestProbe*>(Data);
		if (M == WM_CLOSE)
		{
			++Probe.Close;
			return 0;
		}
		if (M == WM_HELP)
		{
			++Probe.Help;
			return TRUE;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Message, Id);
		return DefSubclassProc(Window, M, W, L);
	}
};

void CheckButtonImageLayout(TForm& Form, TBitBtn& Button)
{
	Button.SetKind(TBitButtonKind::Help);
	Button.SetLocalCaption(L"Text");
	constexpr COLORREF Sentinel = RGB(227, 53, 191);
	TPaintedMemoryDc Memory(100, 70);
	const RECT Clip{ 4, 4, 86, 60 };
	for (const auto Layout : { TButtonLayout::Left, TButtonLayout::Right, TButtonLayout::Top, TButtonLayout::Bottom })
	{
		Button.SetLayout(Layout);
		Memory.Fill(Sentinel);
		NMCUSTOMDRAW Draw{};
		Draw.hdr = { Button.GetHandle(), static_cast<UINT_PTR>(GetDlgCtrlID(Button.GetHandle())), NM_CUSTOMDRAW };
		Draw.dwDrawStage = CDDS_PREPAINT;
		Draw.hdc = Memory.Get();
		Draw.rc = Clip;
		CHECK(NativeSendMessage(Form.GetHandle(), WM_NOTIFY, Draw.hdr.idFrom, reinterpret_cast<LPARAM>(&Draw)) == CDRF_SKIPDEFAULT);
		CHECK(Memory.Pixel(2, 2) == Sentinel && Memory.Pixel(92, 62) == Sentinel && Memory.Pixel(12, 12) != Sentinel);
		const auto Placed = Detail::MeasureButtonContent({ 0, 0, 110, 90 }, Layout, TDpi{ 192 }, 5, 4, { 32, 32 }, { 36, 18 });
		switch (Layout)
		{
			case TButtonLayout::Left:
				CHECK(Placed.Icon.X == 10 && Placed.Label.left == 50);
				break;
			case TButtonLayout::Right:
				CHECK(Placed.Label.left == 10 && Placed.Icon.X == 54);
				break;
			case TButtonLayout::Top:
				CHECK(Placed.Icon.Y == 10 && Placed.Label.top == 50);
				break;
			case TButtonLayout::Bottom:
				CHECK(Placed.Label.top == 10 && Placed.Icon.Y == 36);
				break;
		}
	}
}

void CheckDarkButtonGlyph(TButtonControl& Box, int Part, int PartState, UINT Flags)
{
	const auto W = Box.GetHandle();
	Box.Enabled = !(Flags & CDIS_DISABLED);
	RECT Client{};
	GetClientRect(W, &Client);
	TPaintedMemoryDc Actual(Client.right, Client.bottom), Expected(Client.right, Client.bottom);
	Actual.Fill(SystemColor(COLOR_BTNFACE));
	NMCUSTOMDRAW Draw{};
	Draw.hdr = { W, static_cast<UINT_PTR>(GetDlgCtrlID(W)), NM_CUSTOMDRAW };
	Draw.dwDrawStage = CDDS_PREPAINT;
	Draw.hdc = Actual.Get();
	Draw.rc = Client;
	Draw.uItemState = Flags;
	CHECK(NativeSendMessage(GetParent(W), WM_NOTIFY, Draw.hdr.idFrom, reinterpret_cast<LPARAM>(&Draw)) == CDRF_SKIPDEFAULT);
	const auto Theme = OpenThemeDataForDpi(nullptr, L"DarkMode_Explorer::Button", GetDpiForWindow(W));
	SIZE Size{};
	const bool Themed = Theme && SUCCEEDED(GetThemePartSize(Theme, Expected.Get(), Part, PartState, nullptr, TS_DRAW, &Size));
	if (!Themed)
		Size = { NativeLength(Box, 13), NativeLength(Box, 13) };
	const int Y = (Client.bottom - Size.cy) / 2;
	RECT Glyph{ 0, Y, Size.cx, Y + Size.cy };
	const auto Background = Actual.Pixel(Client.right - 1, 0);
	Expected.Fill(Background);
	if (Themed)
		CHECK(SUCCEEDED(DrawThemeBackground(Theme, Expected.Get(), Part, PartState, &Glyph, nullptr)));
	if (Theme)
		CloseThemeData(Theme);
	bool Same = true, HasInk = false;
	for (int Row = Glyph.top; Row < Glyph.bottom; ++Row)
		for (int X = 0; X < Size.cx; ++X)
		{
			const auto Pixel = Actual.Pixel(X, Row);
			HasInk |= Pixel != Background;
			Same &= Pixel == Expected.Pixel(X, Row);
		}
	CHECK(HasInk);
	if (Themed)
		CHECK(Same);
	Box.Enabled = true;
}

void ButtonFocusCues()
{
	struct TFocusTag
	{
	};

	TNativeFixtureLease<TFocusTag> Lease;
	auto& Form = *Lease.Host();
	auto& Check = Form.Create<TCheckBox>();
	auto& Radio = Form.Create<TRadioButton>();
	auto& Tri = Form.Create<TCheckBox>();
	Check.Parent = &Form;
	Radio.Parent = &Form;
	Tri.Parent = &Form;
	Check.Caption = L"&Minimize";
	Radio.Caption = L"Right";
	Tri.Caption = L"First line\nSecond line";
	Tri.SetAllowGrayed(true);
	Tri.SetState(TCheckBoxState::Grayed);
	Check.SetGeometry(TChildGeometry{ { 10, 10 }, 175, 30 });
	Radio.SetGeometry(TChildGeometry{ { 10, 50 }, 175, 30 });
	Tri.SetGeometry(TChildGeometry{ { 10, 90 }, 175, 52 });
	const auto Mode = Lease.App().GetColorMode();
	Lease.App().SetColorMode(TColorMode::Light);
	ShowHost(Form);
	const auto Verify = [&](TWinControl& Button, DWORD Style)
	{
		const HWND W = Button.GetHandle();
		SetWindowLongPtrW(W, GWL_STYLE, (GetWindowLongPtrW(W, GWL_STYLE) & ~(BS_CENTER | BS_VCENTER)) | Style);
		SetFocus(W);
		CHECK(GetFocus() == W);
		RECT Client{};
		GetClientRect(W, &Client);
		TPaintedMemoryDc Plain(Client.right, Client.bottom), Focused(Client.right, Client.bottom);
		const auto Print = [&](TPaintedMemoryDc& Image, WORD Action)
		{
			NativeSendMessage(W, WM_UPDATEUISTATE, MAKEWPARAM(Action, UISF_HIDEFOCUS), 0);
			CHECK(((NativeSendMessage(W, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) != 0) == (Action == UIS_SET));
			Image.Fill(SystemColor(COLOR_BTNFACE));
			NativeSendMessage(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		};
		Print(Plain, UIS_SET);
		Print(Focused, UIS_CLEAR);
		RECT Focus{};
		for (int Y = 0; Y < Client.bottom; ++Y)
			for (int X = 0; X < Client.right; ++X)
				if (Plain.Pixel(X, Y) != Focused.Pixel(X, Y))
				{
					const RECT Pixel{ X, Y, X + 1, Y + 1 };
					UnionRect(&Focus, &Focus, &Pixel);
				}
		CHECK(!IsRectEmpty(&Focus));
		if (!Lease.App().IsDarkModeEnabled())
		{
			CHECK(Focus.right < Client.right - 3);
			return;
		}
		auto Area = Client;
		SIZE Size{};
		const int Part = &Button == &Radio ? BP_RADIOBUTTON : BP_CHECKBOX;
		const auto Theme = OpenThemeDataForDpi(nullptr, L"DarkMode_Explorer::Button", GetDpiForWindow(W));
		if (!Theme || FAILED(GetThemePartSize(Theme, Plain.Get(), Part, 1, nullptr, TS_DRAW, &Size)))
			Size = { NativeLength(Button, 13), NativeLength(Button, 13) };
		if (Theme)
			CloseThemeData(Theme);
		const auto Margin = Size.cx + NativeLength(Button, 4);
		if (Style & BS_LEFTTEXT)
			Area.right -= Margin;
		else
			Area.left += Margin;
		const auto Old = SelectObject(Plain.Get(), reinterpret_cast<HFONT>(NativeSendMessage(W, WM_GETFONT, 0, 0)));
		RECT Caption{ 0, 0, Area.right - Area.left, Area.bottom };
		DrawTextW(Plain.Get(), Button.GetCaption().data(), static_cast<int>(Button.GetCaption().size()), &Caption,
			DT_CALCRECT | ((Style & BS_MULTILINE) ? DT_WORDBREAK : DT_SINGLELINE));
		SelectObject(Plain.Get(), Old);
		const auto Extra = Area.right - Area.left - Caption.right;
		const auto X = (Style & BS_CENTER) == BS_CENTER ? Extra / 2 : (Style & BS_CENTER) == BS_RIGHT ? Extra : 0;
		OffsetRect(&Caption, Area.left + X, (Area.bottom - Caption.bottom) / 2);
		InflateRect(&Caption, 2, 1);
		IntersectRect(&Caption, &Caption, &Client);
		CHECK(EqualRect(&Caption, &Focus));
	};
	Verify(Check, BS_LEFT);
	Verify(Radio, BS_LEFT);
	Lease.App().SetColorMode(TColorMode::Dark);
	if (Lease.App().IsDarkModeEnabled())
	{
		Check.SetChecked(true);
		CheckDarkButtonGlyph(Check, BP_CHECKBOX, CBS_CHECKEDNORMAL, 0);
		const auto Opened = Detail::NativeThemeCounts().Opened;
		CheckDarkButtonGlyph(Check, BP_CHECKBOX, CBS_CHECKEDHOT, CDIS_HOT);
		CheckDarkButtonGlyph(Check, BP_CHECKBOX, CBS_CHECKEDPRESSED, CDIS_SELECTED);
		CheckDarkButtonGlyph(Check, BP_CHECKBOX, CBS_CHECKEDDISABLED, CDIS_DISABLED);
		CheckDarkButtonGlyph(Tri, BP_CHECKBOX, CBS_MIXEDNORMAL, 0);
		for (bool Selected : { false, true })
		{
			Radio.SetChecked(Selected);
			CheckDarkButtonGlyph(Radio, BP_RADIOBUTTON, Selected ? RBS_CHECKEDNORMAL : RBS_UNCHECKEDNORMAL, 0);
			CheckDarkButtonGlyph(Radio, BP_RADIOBUTTON, Selected ? RBS_CHECKEDHOT : RBS_UNCHECKEDHOT, CDIS_HOT);
			CheckDarkButtonGlyph(Radio, BP_RADIOBUTTON, Selected ? RBS_CHECKEDPRESSED : RBS_UNCHECKEDPRESSED, CDIS_SELECTED);
			CheckDarkButtonGlyph(Radio, BP_RADIOBUTTON, Selected ? RBS_CHECKEDDISABLED : RBS_UNCHECKEDDISABLED, CDIS_DISABLED);
		}
		CHECK(Detail::NativeThemeCounts().Opened == Opened);
		Verify(Check, BS_LEFT);
		Verify(Radio, BS_RIGHT | BS_LEFTTEXT);
		Verify(Tri, BS_CENTER | BS_MULTILINE);
		Tri.SetGeometry(TChildGeometry{ { 10, 90 }, 175, 26 });
		Verify(Tri, BS_CENTER | BS_MULTILINE);
	}
	Lease.App().SetColorMode(Mode);
}

void CommandLinks()
{
	struct TCommandLinkTag
	{
	};

	TNativeFixtureLease<TCommandLinkTag> Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Commands";
	auto& Link = Form.Create<TButton>();
	Link.Name = "Save";
	Link.Parent = &Form;
	Link.Caption = L"&Save settings";
	Link.SetGeometry(TChildGeometry{ { 10, 10 }, 320, 86 });
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	const auto Plain = Save();
	CHECK(Plain.find("CommandLinkHint") == std::string::npos && Plain.find("ElevationRequired") == std::string::npos);
	Link.Style = TButtonStyle::CommandLink;
	Link.CommandLinkHint = L"Apply to all users";
	Link.ElevationRequired = true;
	Form.SetDefaultButton(TComponentRef<TButton>(Link));
	auto Copy = LoadForm(Lease.Ui(), Save());
	auto& Saved = *GetFormComponent<TButton>(Copy.GetRoot(), "Save").Get();
	CHECK(Saved.Style == TButtonStyle::CommandLink && Saved.CommandLinkHint == Link.CommandLinkHint && Saved.ElevationRequired);
	Form.Realize();
	const auto Type = [&]
	{
		return GetWindowLongPtrW(Link.GetHandle(), GWL_STYLE) & BS_TYPEMASK;
	};
	const auto Note = [&]
	{
		wchar_t Text[96]{};
		DWORD Capacity = static_cast<DWORD>(std::size(Text));
		CHECK(NativeSendMessage(Link.GetHandle(), BCM_GETNOTE, reinterpret_cast<WPARAM>(&Capacity), reinterpret_cast<LPARAM>(Text)));
		return std::wstring(Text);
	};
	CHECK(Type() == BS_DEFCOMMANDLINK && Note() == Link.CommandLinkHint);
	const HWND Window = Link.GetHandle();
	auto Peer = NativeAccessibleRaw(Link);
	const auto CheckText = [&](PROPERTYID Property, std::wstring_view Expected)
	{
		VARIANT Text{};
		CHECK(Peer->GetPropertyValue(Property, &Text) == S_OK && Text.vt == VT_BSTR && std::wstring_view(Text.bstrVal) == Expected);
		VariantClear(&Text);
	};
	CheckText(UIA_NamePropertyId, L"Save settings");
	CheckText(UIA_HelpTextPropertyId, Link.CommandLinkHint);
	Link.CommandLinkHint = L"This computer only";
	CHECK(Note() == Link.CommandLinkHint);
	CheckText(UIA_FullDescriptionPropertyId, Link.CommandLinkHint);
	Link.ElevationRequired = false;
	CHECK(Link.GetHandle() == Window && Note() == Link.CommandLinkHint);
	const auto OriginalMode = Lease.App().GetColorMode();
	Lease.App().SetColorMode(TColorMode::Dark);
	if (Lease.App().IsDarkModeEnabled())
	{
		const auto Px = [&](int Value)
		{
			return NativeLength(Link, Value);
		};
		TPaintedMemoryDc Memory(Px(320), Px(86));
		const auto Draw = [&]
		{
			Memory.Fill(SystemColor(COLOR_BTNFACE));
			NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Get()), PRF_CLIENT | PRF_ERASEBKGND);
		};
		const auto HasInk = [&](int Top, int Bottom, COLORREF Ink)
		{
			for (int Y = Px(Top); Y < Px(Bottom); ++Y)
			{
				for (int X = Px(40); X < Px(210); ++X)
				{
					if (Memory.Pixel(X, Y) == Ink)
						return true;
				}
			}
			return false;
		};
		Draw();
		CHECK(HasInk(7, 30, SystemColor(COLOR_WINDOWTEXT)));
		CHECK(HasInk(30, 55, SystemColor(COLOR_WINDOWTEXT)));
		const auto Glyph = [&]
		{
			std::vector<COLORREF> Pixels;
			for (int Y = Px(6); Y < Px(40); ++Y)
			{
				for (int X = Px(6); X < Px(36); ++X)
					Pixels.push_back(Memory.Pixel(X, Y));
			}
			return Pixels;
		};
		const auto Arrow = Glyph();
		CHECK(std::ranges::any_of(Arrow,
			[&](COLORREF Pixel)
			{
				return Pixel != Arrow.front();
			}));
		Link.ElevationRequired = true;
		Draw();
		CHECK(Glyph() != Arrow && HasInk(7, 30, SystemColor(COLOR_WINDOWTEXT)));
		Link.Enabled = false;
		Draw();
		CHECK(HasInk(7, 30, SystemColor(COLOR_GRAYTEXT)) && HasInk(30, 55, SystemColor(COLOR_GRAYTEXT)));
		Link.Enabled = true;
		Link.ElevationRequired = false;
	}
	Lease.App().SetColorMode(OriginalMode);
	int Clicks = 0;
	Link.GetOnClick().BindRuntime(Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Link);
			++Clicks;
		});
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 20));
	NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(20, 20));
	CHECK(Clicks == 1);
	Link.ElevationRequired = true;
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	NativeSendMessage(Window, WM_KEYUP, VK_SPACE, 1);
	CHECK(Clicks == 2);
	Link.Style = TButtonStyle::PushButton;
	CHECK(Type() == BS_DEFPUSHBUTTON);
	Link.Style = TButtonStyle::CommandLink;
	CHECK(Type() == BS_DEFCOMMANDLINK && Note() == Link.CommandLinkHint);
	auto& Images = Form.Create<TImageList>();
	Images.SetDisplaySize({ 28, 28 });
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	Actions.SetImages(TComponentRef<TImageList>(Images));
	auto& Action = Actions.Add();
	Action.Caption = L"Save";
	Action.SetImageIndex(0);
	Link.SetAction(TComponentRef<TAction>(Action));
	const auto HasActionImage = [&]
	{
		BUTTON_IMAGELIST List{};
		CHECK(NativeSendMessage(Link.GetHandle(), BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&List)));
		// The native button also represents its shield with an image list.
		int Width{}, Height{};
		CHECK(List.himl && List.himl != BCCL_NOGLYPH && ImageList_GetIconSize(List.himl, &Width, &Height));
		return TPixelSize{ Width, Height } == Images.AcquireNativeView(*Link.GetWindowDpi()).GetPixelSize();
	};
	CHECK(!HasActionImage());
	Link.ElevationRequired = false;
	CHECK(HasActionImage());
	Link.ElevationRequired = true;
	CHECK(!HasActionImage());
	Link.ElevationRequired = false;
	CHECK(HasActionImage() && Clicks == 2);
}

void ButtonVariants()
{
	CommandLinks();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& First = Root.Create<TToggleBox>();
	auto& Second = Root.Create<TToggleBox>();
	First.Parent = &Root;
	Second.Parent = &Root;
	First.SetAllowGrayed(true);
	Second.SetChecked(true);
	std::string Events;
	First.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			CHECK(First.GetState() == TCheckBoxState::Grayed);
			Events += 'G';
		});
	First.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			Events += 'C';
		});
	auto& Painted = Root.Create<TBitBtn>();
	Painted.Parent = &Root;
	auto& Wrapped = Root.Create<TButton>();
	Wrapped.Parent = &Root;
	Wrapped.Caption = L"Line one\nLine two";
	Root.Realize();
	const auto* ModalProperty = TButton::StaticClass().FindProperty("ModalResult");
	CHECK(ModalProperty &&
		Throws<std::invalid_argument>(
			[&]
			{
				ModalProperty->Validate(std::string("Aborted"));
			}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			TBitBtn::StaticClass().FindProperty("Kind")->Validate(std::string("Other"));
		}));
	// Control captions may contain line breaks; command captions are single-line.
	const TPropertyValue TwoLines(std::in_place_type<std::wstring>, L"Line one\nLine two");
	TButton::StaticClass().FindProperty("Caption")->Validate(TwoLines);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			TMenuItem::StaticClass().FindProperty("Caption")->Validate(TwoLines);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			TAction::StaticClass().FindProperty("Caption")->Validate(TwoLines);
		}));
	CHECK(!(GetWindowLongPtrW(Wrapped.GetHandle(), GWL_STYLE) & BS_MULTILINE));
	Wrapped.WordWrap = true;
	CHECK(GetWindowLongPtrW(Wrapped.GetHandle(), GWL_STYLE) & BS_MULTILINE);
	CheckButtonImageLayout(Root, Painted);
	auto& Images = Root.Create<TImageList>();
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Ancillary)));
	Painted.SetImages(TComponentRef<TImageList>(Images));
	Painted.SetImageIndex(1);
	const auto Assets = Images.GetImages();
	const TImageListEditRequest Move{ Painted.GetImages(),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(),
			TImageCollection(std::array{ Assets.GetAsset(1), Assets.GetAsset(0) }), { 1, 0 } } };
	PrepareImageListEdit(std::span(&Move, 1)).Apply();
	CHECK(Painted.GetImageIndex() == 0);
	const TImageListEditRequest Remove{ Painted.GetImages(),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(), TImageCollection(std::array{ Assets.GetAsset(0) }),
			{ std::nullopt, 0 } } };
	PrepareImageListEdit(std::span(&Remove, 1)).Apply();
	CHECK(Painted.GetImageIndex() == -1 && Painted.GetImages().Get() == &Images);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Painted.SetImageIndex(1);
		}));
	const auto Style = GetWindowLongPtrW(First.GetHandle(), GWL_STYLE);
	CHECK((Style & BS_TYPEMASK) == BS_3STATE && (Style & BS_PUSHLIKE) && (Style & WS_TABSTOP));
	NativeSendMessage(First.GetHandle(), BM_CLICK, 0, 0);
	CHECK(Events == "GC" && Second.GetChecked());
	CHECK(NativeSendMessage(First.GetHandle(), BM_GETCHECK, 0, 0) == BST_INDETERMINATE);

	using ButtonResult = TButtonModalResult;
	using Result = TModalResult;
	const std::array Cases{ std::pair{ ButtonResult::Accepted, Result::Accepted }, std::pair{ ButtonResult::Cancelled, Result::Cancelled },
		std::pair{ ButtonResult::Yes, Result::Yes }, std::pair{ ButtonResult::No, Result::No },
		std::pair{ ButtonResult::AbortChoice, Result::AbortChoice }, std::pair{ ButtonResult::Retry, Result::Retry },
		std::pair{ ButtonResult::Ignore, Result::Ignore }, std::pair{ ButtonResult::All, Result::All } };
	for (const auto& [Configured, Expected] : Cases)
	{
		TOwnedDialog Dialog(Lease.Ui(), Root);
		auto& Button = Dialog.Form->Create<TBitBtn>();
		Button.Parent = Dialog.Form.get();
		CHECK(Button.ModalResult == ButtonResult::None);
		const std::array KindForResult{ TBitButtonKind::Custom, TBitButtonKind::OK, TBitButtonKind::Cancel, TBitButtonKind::Yes, TBitButtonKind::No,
			TBitButtonKind::Abort, TBitButtonKind::Retry, TBitButtonKind::Ignore, TBitButtonKind::All };
		Button.SetKind(KindForResult.at(static_cast<std::size_t>(Configured)));
		CHECK(Button.ModalResult == Configured && !Button.GetCaption().empty());
		CHECK(Dialog.Form->GetDefaultButton().Get() == Dialog.Ok && Dialog.Form->GetCancelButton().Get() == Dialog.Cancel);
		unsigned Calls = 0;
		Button.GetOnClick().BindRuntime(*Dialog.Form,
			[&](TComponent&)
			{
				++Calls;
				CHECK(!Detail::TFormTestAccess::ModalResult(*Dialog.Form));
			});
		Dialog.Realize();
		TOwnedActor Actor;
		Actor.Call = [&]
		{
			NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
			const auto Actual = Detail::TFormTestAccess::ModalResult(*Dialog.Form);
			CHECK(Actual == Expected);
			if (!Actual)
				Dialog.Form->FinishModal(Result::Aborted);
		};
		Actor.Attach(*Dialog.Form);
		Actor.Post(*Dialog.Form);
		CHECK(Dialog.Form->ShowModal(Root, SW_HIDE) == Expected);
		CHECK(Actor.Calls == 1 && Calls == 1);
		if (Actor.Error)
			std::rethrow_exception(Actor.Error);
	}
	{
		TBitRequestProbe Probe;
		TOwnedDialog Dialog(Lease.Ui(), Root);
		auto& Bit = Dialog.Form->Create<TBitBtn>();
		Bit.Parent = Dialog.Form.get();
		unsigned Clicks = 0;
		Bit.GetOnClick().BindRuntime(*Dialog.Form,
			[&](TComponent&)
			{
				++Clicks;
			});
		Dialog.Realize();
		CHECK(SetWindowSubclass(Dialog.Form->GetHandle(), TBitRequestProbe::Message, 702, reinterpret_cast<DWORD_PTR>(&Probe)));
		TOwnedActor Requests;
		Requests.Call = [&]
		{
			Bit.SetKind(TBitButtonKind::Help);
			NativeSendMessage(Bit.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Clicks == 1 && Probe.Help == 1 && !Detail::TFormTestAccess::ModalResult(*Dialog.Form));
			Bit.SetKind(TBitButtonKind::Close);
			NativeSendMessage(Bit.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Clicks == 2 && Probe.Close == 1 && !Detail::TFormTestAccess::ModalResult(*Dialog.Form));
			Bit.SetModalResult(ButtonResult::Retry);
			NativeSendMessage(Bit.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Clicks == 3 && Probe.Close == 1);
			if (!Detail::TFormTestAccess::ModalResult(*Dialog.Form))
				Dialog.Form->FinishModal(Result::Aborted);
		};
		Requests.Attach(*Dialog.Form);
		Requests.Post(*Dialog.Form);
		CHECK(Dialog.Form->ShowModal(Root, SW_HIDE) == Result::Retry);
		if (Requests.Error)
			std::rethrow_exception(Requests.Error);
	}
	{
		TOwnedDialog Dialog(Lease.Ui(), Root);
		auto& Commands = Dialog.Form->Create<TActionList>();
		Dialog.Form->SetActionList(TComponentRef<TActionList>(Commands));
		auto& Action = Commands.Add();
		Action.SetCaption(L"&Confirm");
		auto& Bit = Dialog.Form->Create<TBitBtn>();
		Bit.Parent = Dialog.Form.get();
		Bit.SetKind(TBitButtonKind::Yes);
		Bit.SetAction(TComponentRef<TAction>(Action));
		unsigned Local = 0, Executed = 0;
		Bit.GetOnClick().BindRuntime(*Dialog.Form,
			[&](TComponent&)
			{
				++Local;
			});
		Action.GetOnExecute().BindRuntime(*Dialog.Form,
			[&](TComponent&)
			{
				++Executed;
			});
		Dialog.Realize();
		TOwnedActor Bound;
		Bound.Call = [&]
		{
			NativeSendMessage(Bit.GetHandle(), BM_CLICK, 0, 0);
			if (!Detail::TFormTestAccess::ModalResult(*Dialog.Form))
				Dialog.Form->FinishModal(Result::Aborted);
		};
		Bound.Attach(*Dialog.Form);
		Bound.Post(*Dialog.Form);
		CHECK(Dialog.Form->ShowModal(Root, SW_HIDE) == Result::Yes && Executed == 1 && Local == 0);
		if (Bound.Error)
			std::rethrow_exception(Bound.Error);
	}
	TOwnedDialog Override(Lease.Ui(), Root);
	Override.Ok->ModalResult = ButtonResult::Retry;
	Override.Realize();
	TOwnedActor Actor;
	Actor.Call = [&]
	{
		NativeSendMessage(Override.Ok->GetHandle(), BM_CLICK, 0, 0);
	};
	Actor.Attach(*Override.Form);
	Actor.Post(*Override.Form);
	CHECK(Override.Form->ShowModal(Root, SW_HIDE) == Result::Accepted && Override.Accepts == 1);
	if (Actor.Error)
		std::rethrow_exception(Actor.Error);
}

void SpeedButtonGroups()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Host = Root.Create<TPanel>();
	Host.Parent = &Root;
	auto& First = Root.Create<TSpeedButton>();
	auto& Second = Root.Create<TSpeedButton>();
	First.Parent = &Host;
	Second.Parent = &Host;
	First.SetGroupIndex(1);
	Second.SetGroupIndex(1);
	Second.SetDown(true);
	std::string Order;
	First.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			CHECK(First.GetDown() && !Second.GetDown());
			Order += 'G';
		});
	First.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			Order += 'C';
		});
	auto& Actions = Root.Create<TActionList>();
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& A = Actions.Add();
	auto& B = Actions.Add();
	A.Caption = L"&First";
	B.Caption = L"&Second";
	unsigned CallsA = 0, CallsB = 0;
	A.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++CallsA;
		});
	B.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++CallsB;
		});
	Root.Realize();
	const auto One = Detail::TAccessibilityAccess::Create(First);
	const auto Two = Detail::TAccessibilityAccess::Create(Second);
	CHECK(One->Read(0).Patterns.Contains(TAccessiblePattern::Toggle));
	One->Execute({ 0, TAccessibleOperation::Toggle, {} });
	CHECK(Order == "GC" && !Second.GetDown());
	First.SetDown(false);
	CHECK(First.GetDown());
	Second.SetAllowAllUp(true);
	CHECK(First.GetAllowAllUp());
	A.SetChecked(true);
	First.SetAction(TComponentRef<TAction>(A));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Second.SetDown(true);
		}));
	auto& OtherParent = Root.Create<TPanel>();
	OtherParent.Parent = &Root;
	auto& ForeignPeer = Root.Create<TSpeedButton>();
	ForeignPeer.Parent = &OtherParent;
	ForeignPeer.SetGroupIndex(1);
	ForeignPeer.SetDown(true);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			First.Parent = &OtherParent;
		}));
	CHECK(First.GetParent() == &Host && ForeignPeer.GetDown());
	First.SetAction({});
	A.SetChecked(false);
	First.SetGroupIndex(0);
	CHECK(!First.GetDown());
	Second.SetGroupIndex(0);
	First.SetAction(TComponentRef<TAction>(A));
	Second.SetAction(TComponentRef<TAction>(B));
	A.Caption = L"&Other";
	CHECK(First.GetCaption() == L"&Other" && Second.GetCaption() == L"&Second");
	One->Execute({ 0, TAccessibleOperation::Invoke, {} });
	Two->Execute({ 0, TAccessibleOperation::Invoke, {} });
	CHECK(CallsA == 1 && CallsB == 1 && Order == "GC");
	CHECK(Detail::TBarTestAccess::DispatchMnemonic(Root, L'O'));
	CHECK(CallsA == 2 && CallsB == 1 && Order == "GC");
	Second.SetAction(TComponentRef<TAction>(A));
	A.Caption = L"&Shared";
	CHECK(One->Read(0).Name == L"Shared" && Two->Read(0).Name == L"Shared");
	using Microsoft::WRL::ComPtr;
	ComPtr<IRawElementProviderFragment> ParentFragment, Child;
	const auto ParentRaw = NativeAccessibleRaw(Host);
	CHECK(ParentRaw.As(&ParentFragment) == S_OK);
	CHECK(ParentFragment->Navigate(NavigateDirection_FirstChild, &Child) == S_OK && Child);
	ComPtr<IRawElementProviderSimple> ChildRaw;
	ComPtr<IUnknown> Pattern;
	ComPtr<IInvokeProvider> Invoke;
	CHECK(Child.As(&ChildRaw) == S_OK && ChildRaw->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && Pattern);
	CHECK(Pattern.As(&Invoke) == S_OK && Invoke->Invoke() == S_OK);
	const auto Pump = []
	{
		MSG Message{};
		while (PeekMessageW(&Message, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&Message);
	};
	Pump();
	CHECK(CallsA == 3 && CallsB == 1);
	CHECK(Invoke->Invoke() == S_OK);
	const auto Generation = Detail::TFormTestAccess::NativeWindowGeneration(Host);
	const std::array Mutation{ TPropertyAssignment{ "Caption", std::wstring(L"Obsolete") } };
	auto BeforeRecreation = TAction::StaticClass().PrepareEdit(A, Mutation);
	CHECK(BeforeRecreation.IsCurrent());
	Host.RecreateHandle();
	CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Host) > Generation && !BeforeRecreation.IsCurrent());
	Pump();
	CHECK(Invoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE && CallsA == 3);
	CHECK(First.GetCaption() == L"&Shared" && Second.GetCaption() == L"&Shared");
	One->Execute({ 0, TAccessibleOperation::Invoke, {} });
	Two->Execute({ 0, TAccessibleOperation::Invoke, {} });
	CHECK(CallsA == 5 && CallsB == 1);
	const auto Identity = A.GetIdentity();
	Actions.Erase(A);
	Actions.Update();
	Host.RecreateHandle();
	for (auto* Button : { &First, &Second })
	{
		CHECK(!Button->GetAction() && Button->GetAction().GetIdentity() == Identity);
		CHECK(!Button->GetEnabled());
		const auto Peer = Detail::TAccessibilityAccess::Create(*Button);
		CHECK(!Peer->Read(0).Enabled && Peer->Read(0).Name == L"Shared");
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Peer->Execute({ 0, TAccessibleOperation::Invoke, {} });
			}));
	}
	CHECK(Order == "GC" && CallsA == 5 && CallsB == 1);
}
