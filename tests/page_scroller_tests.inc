#define PAGER_CHECK(E)                                                                                                                               \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
		{                                                                                                                                            \
			std::fprintf(stderr, "PAGE_SCROLLER_OPERAND line=%d expression=%s\n", __LINE__, #E);                                                     \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)

struct TPageScrollerFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TPageScroller& Pager = Root.Create<TPageScroller>();
	TPanel& Content = Root.Create<TPanel>();
	TButton& Far = Root.Create<TButton>();

	TPageScrollerFixture()
	{
		Pager.Parent = &Root;
		Pager.Name = "Pager";
		Pager.SetGeometry(TChildGeometry{ { 5, 5 }, 150, 45 });
		Content.Parent = &Pager;
		Content.Name = "Content";
		Content.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 30 });
		Far.Parent = &Content;
		Far.Name = "Far";
		Far.SetGeometry(TChildGeometry{ { 340, 4 }, 50, 20 });
		Pager.SetControl(TComponentRef<TWinControl>(Content));
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	int Pixels(int Logical) const
	{
		return LogicalToPixels(TLogicalSize{ Logical, 0 }, *Pager.GetWindowDpi()).Width;
	}

	NMPGSCROLL Scroll(int Direction, int Delta, WORD Keys = 0)
	{
		NMPGSCROLL N{};
		N.hdr.hwndFrom = Pager.GetHandle();
		N.hdr.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID(Pager.GetHandle()));
		N.hdr.code = PGN_SCROLL;
		N.fwKeys = Keys;
		N.iDir = Direction;
		N.iXpos = static_cast<int>(NativeSendMessage(Pager.GetHandle(), PGM_GETPOS, 0, 0));
		N.iScroll = Delta;
		PAGER_CHECK(NativeSendMessage(Root.GetHandle(), WM_NOTIFY, N.hdr.idFrom, reinterpret_cast<LPARAM>(&N)) == 0);
		return N;
	}

	NMPGCALCSIZE CalcSize(DWORD Flag)
	{
		NMPGCALCSIZE N{};
		N.hdr.hwndFrom = Pager.GetHandle();
		N.hdr.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID(Pager.GetHandle()));
		N.hdr.code = PGN_CALCSIZE;
		N.dwFlag = Flag;
		N.iWidth = 7;
		N.iHeight = 7;
		NativeSendMessage(Root.GetHandle(), WM_NOTIFY, N.hdr.idFrom, reinterpret_cast<LPARAM>(&N));
		return N;
	}

	DWORD Style() const
	{
		return static_cast<DWORD>(GetWindowLongPtrW(Pager.GetHandle(), GWL_STYLE));
	}

	// The native pager recalculates from its queue: dispatch the messages already queued, without waiting.
	static void Drain()
	{
		MSG Message{};
		while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&Message);
			DispatchMessageW(&Message);
		}
	}

	void Clean()
	{
		PAGER_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void PageScrollerModel()
{
	TUiContext Ui;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Pager = Root->Create<TPageScroller>();
	Pager.Parent = Root.get();
	auto& Content = Root->Create<TPanel>();
	auto& Outside = Root->Create<TPanel>();
	Outside.Parent = Root.get();
	auto& Windowless = Root->Create<TPaintBox>();
	Windowless.Parent = &Pager;
	unsigned Calls = 0;
	Pager.GetOnScroll().BindRuntime(*Root,
		[&](TComponent&, TPageScrollArgs&)
		{
			++Calls;
		});
	PAGER_CHECK(
		!Pager.GetControl() && Pager.GetOrientation() == TRangeOrientation::Horizontal && Pager.GetButtonSize() == 12 && Pager.GetMargin() == 0);
	PAGER_CHECK(!Pager.GetAutoScroll() && Pager.GetDragScroll() && Pager.GetPosition() == 0);
	PAGER_CHECK(Pager.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 150, 45 }));
	const auto& Type = TPageScroller::StaticClass();
	const auto* Control = Type.FindProperty("Control");
	PAGER_CHECK(Control && Control->GetRole() == TPropertyRole::PersistentValue && Detail::IsChildAdoption(*Control) &&
		Control->GetReferenceType() == &TWinControl::StaticIdentity());
	PAGER_CHECK(!Type.FindProperty("Position") && !Type.FindProperty("Position") && Type.FindEvent("OnScroll") &&
		Type.GetVisualCapabilities().AcceptsChildren);
	const auto Refused = [&](const TComponentRef<TWinControl>& Ref)
	{
		return Throws<std::invalid_argument>(
				   [&]
				   {
					   Pager.SetControl(Ref);
				   }) &&
			!Pager.GetControl();
	};
	PAGER_CHECK(Refused(TComponentRef<TWinControl>(Content)) && Refused(TComponentRef<TWinControl>(Outside)));
	PAGER_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PrepareEdit(Pager, std::array{ TPropertyAssignment{ "Control", TComponentRef<TComponent>(Windowless) } });
		}));
	Content.Parent = &Pager;
	Content.Align = TAlign::Top;
	PAGER_CHECK(Refused(TComponentRef<TWinControl>(Content)));
	Content.Align = TAlign::None;
	Pager.SetControl(TComponentRef<TWinControl>(Content));
	PAGER_CHECK(Pager.GetControl().Get() == &Content);
	PAGER_CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Content.Align = TAlign::Client;
					}) &&
		Content.GetAlign() == TAlign::None && Pager.GetControl().Get() == &Content);
	PAGER_CHECK(Throws<std::out_of_range>(
					[&]
					{
						Pager.SetButtonSize(11);
					}) &&
		Throws<std::out_of_range>(
			[&]
			{
				Pager.SetMargin(-1);
			}));
	PAGER_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PrepareEdit(Pager, std::array{ TPropertyAssignment{ "Orientation", std::int64_t{ 2 } } });
		}));
	PAGER_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Pager.SetPosition(-1);
		}));
	Pager.SetPosition(30);
	PAGER_CHECK(Pager.GetPosition() == 30);
	Pager.SetButtonSize(20);
	Pager.SetMargin(3);
	Pager.SetOrientation(TRangeOrientation::Vertical);
	Pager.SetAutoScroll(true);
	Pager.SetDragScroll(false);
	PAGER_CHECK(Pager.GetButtonSize() == 20 && Pager.GetMargin() == 3 && Pager.GetOrientation() == TRangeOrientation::Vertical &&
		Pager.GetAutoScroll() && !Pager.GetDragScroll());
	Content.Parent = Root.get();
	PAGER_CHECK(!Pager.GetControl());
	Content.Parent = &Pager;
	Pager.SetControl(TComponentRef<TWinControl>(Content));
	(void)Root->Extract(Content);
	PAGER_CHECK(!Pager.GetControl());
	PAGER_CHECK(Calls == 0);
	std::puts(
		"PAGE_SCROLLER_MODEL defaults=exact receiver=direct_native_align_none align_edit=refused minimum_button=12 position=view_state reparent=cleared destroy=cleared setters=quiet");
}

void PageScrollerRuntime()
{
	TPageScrollerFixture F;
	F.Realize();
	PAGER_CHECK((F.Style() & WS_VISIBLE) != 0 && (F.Style() & (PGS_HORZ | PGS_AUTOSCROLL | PGS_DRAGNDROP)) == (PGS_HORZ | PGS_DRAGNDROP) &&
		!(F.Style() & WS_TABSTOP));
	PAGER_CHECK((GetWindowLongPtrW(F.Pager.GetHandle(), GWL_EXSTYLE) & WS_EX_CONTROLPARENT) != 0);
	PAGER_CHECK(::GetParent(F.Content.GetHandle()) == F.Pager.GetHandle());
	PAGER_CHECK(static_cast<int>(NativeSendMessage(F.Pager.GetHandle(), PGM_GETBUTTONSIZE, 0, 0)) == F.Pixels(12) &&
		NativeSendMessage(F.Pager.GetHandle(), PGM_GETBORDER, 0, 0) == 0);
	RECT Client{};
	PAGER_CHECK(GetClientRect(F.Pager.GetHandle(), &Client));
	const auto Bounds = *F.Content.GetNativeBounds();
	PAGER_CHECK(Bounds.Width == F.Pixels(400) && Bounds.Height == Client.bottom - Client.top);
	PAGER_CHECK(F.Content.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 400, 30 }));
	const auto Width = F.CalcSize(PGF_CALCWIDTH), Height = F.CalcSize(PGF_CALCHEIGHT);
	PAGER_CHECK(Width.iWidth == F.Pixels(400) && Width.iHeight == 7 && Height.iWidth == 7 && Height.iHeight == F.Pixels(30));
	F.Content.SetGeometry(TChildGeometry{ { 0, 0 }, 500, 30 });
	F.Drain();
	PAGER_CHECK(F.Content.GetNativeBounds()->Width == F.Pixels(500));
	std::vector<std::tuple<TShiftState, TPageScrollDirection, int, int>> Seen;
	std::function<void(TPageScrollArgs&)> Adjust;
	F.Pager.GetOnScroll().BindRuntime(F.Root,
		[&](TComponent& Sender, TPageScrollArgs& A)
		{
			PAGER_CHECK(&Sender == &F.Pager);
			Seen.emplace_back(A.Shift, A.Direction, A.Previous, A.Delta);
			if (Adjust)
				Adjust(A);
		});
	auto N = F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8), PGK_SHIFT | PGK_CONTROL);
	PAGER_CHECK(Seen.size() == 1 && Seen.back() == std::tuple(TShiftState::Shift | TShiftState::Control, TPageScrollDirection::Forward, 0, 8) &&
		N.iScroll == F.Pixels(8));
	NativeSendMessage(F.Pager.GetHandle(), PGM_SETPOS, 0, F.Pixels(40));
	N = F.Scroll(PGF_SCROLLLEFT, F.Pixels(8));
	PAGER_CHECK(Seen.back() == std::tuple(TShiftState::None, TPageScrollDirection::Backward, 40, 8) && N.iScroll == F.Pixels(8));
	Adjust = [](TPageScrollArgs& A)
	{
		A.Delta = 20;
	};
	N = F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8));
	PAGER_CHECK(N.iScroll == F.Pixels(20));
	Adjust = [](TPageScrollArgs& A)
	{
		A.Delta = 0;
	};
	N = F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8));
	PAGER_CHECK(N.iScroll == 0);
	Adjust = [](TPageScrollArgs& A)
	{
		A.Delta = -5;
	};
	N = F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8));
	PAGER_CHECK(N.iScroll == 0);
	Adjust = [](TPageScrollArgs&)
	{
		throw std::runtime_error("page scroll handler failure");
	};
	PAGER_CHECK(Throws<std::runtime_error>(
		[&]
		{
			Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
			PAGER_CHECK(F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8)).iScroll == 0);
			Detail::TCallbackFailureScope::Check();
		}));
	Adjust = nullptr;
	const auto Count = Seen.size();
	F.Pager.SetEnabled(false);
	PAGER_CHECK(F.Scroll(PGF_SCROLLRIGHT, F.Pixels(8)).iScroll == 0 && Seen.size() == Count);
	F.Pager.SetEnabled(true);
	F.Pager.SetPosition(100000);
	const auto Last = F.Pager.GetPosition();
	PAGER_CHECK(Last > 0 && Last < 500 && F.Pixels(Last) == static_cast<int>(NativeSendMessage(F.Pager.GetHandle(), PGM_GETPOS, 0, 0)));
	F.Pager.SetPosition(25);
	PAGER_CHECK(F.Pager.GetPosition() == 25);
	F.Pager.SetButtonSize(20);
	F.Pager.SetMargin(4);
	PAGER_CHECK(static_cast<int>(NativeSendMessage(F.Pager.GetHandle(), PGM_GETBUTTONSIZE, 0, 0)) == F.Pixels(20));
	PAGER_CHECK(static_cast<int>(NativeSendMessage(F.Pager.GetHandle(), PGM_GETBORDER, 0, 0)) == F.Pixels(4));
	const auto Recreated = [&](auto&& Change, DWORD Bits, DWORD Expected)
	{
		const auto Old = F.Pager.GetHandle();
		Change();
		return F.Pager.GetHandle() != Old && (F.Style() & Bits) == Expected && ::GetParent(F.Content.GetHandle()) == F.Pager.GetHandle() &&
			F.Content.GetNativeBounds()->Width == F.Pixels(500);
	};
	PAGER_CHECK(Recreated(
					[&]
					{
						F.Pager.SetAutoScroll(true);
					},
					PGS_AUTOSCROLL, PGS_AUTOSCROLL) &&
		F.Pager.GetPosition() == 25);
	PAGER_CHECK(Recreated(
					[&]
					{
						F.Pager.SetDragScroll(false);
					},
					PGS_DRAGNDROP, 0) &&
		F.Pager.GetPosition() == 25);
	PAGER_CHECK(static_cast<int>(NativeSendMessage(F.Pager.GetHandle(), PGM_GETBUTTONSIZE, 0, 0)) == F.Pixels(20));
	const auto Old = F.Pager.GetHandle();
	F.Pager.SetOrientation(TRangeOrientation::Vertical);
	PAGER_CHECK(F.Pager.GetHandle() != Old && (F.Style() & PGS_HORZ) == 0 && ::GetParent(F.Content.GetHandle()) == F.Pager.GetHandle());
	RECT Vertical{};
	PAGER_CHECK(GetClientRect(F.Pager.GetHandle(), &Vertical));
	// Native pager geometry: the child main axis is max(authored extent, view) and the cross axis is the client minus twice Margin.
	PAGER_CHECK(F.Content.GetNativeBounds()->Height == std::max<int>(F.Pixels(30), Vertical.bottom - Vertical.top) &&
		F.Content.GetNativeBounds()->Width == Vertical.right - Vertical.left - 2 * F.Pixels(4));
	F.Pager.SetOrientation(TRangeOrientation::Horizontal);
	F.Pager.SetControl({});
	PAGER_CHECK(F.Content.GetNativeBounds()->Width == F.Pixels(500) && F.Content.GetNativeBounds()->Height == F.Pixels(30));
	F.Pager.SetControl(TComponentRef<TWinControl>(F.Content));
	PAGER_CHECK(F.Content.GetNativeBounds()->Height == Client.bottom - Client.top - 2 * F.Pixels(4));
	PAGER_CHECK(Seen.size() == Count);
	F.Clean();
	std::puts(
		"PAGE_SCROLLER_RUNTIME setchild=control calcsize=authored_main_axis cross_axis=client scroll_args=shift,direction,previous delta=adjust,veto,clamp handler=throw disabled=inert position=native_clamp style_recreate=3 release=authored");
}

void PageScrollerAccessibility()
{
	TPageScrollerFixture F;
	F.Realize();
	auto Raw = NativeAccessibleRaw(F.Pager);
	ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_PaneControlTypeId);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL Horizontal = FALSE, Vertical = TRUE;
	double Percent = -2;
	PAGER_CHECK(
		Scroll->get_HorizontallyScrollable(&Horizontal) == S_OK && Horizontal && Scroll->get_VerticallyScrollable(&Vertical) == S_OK && !Vertical);
	PAGER_CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == S_OK && Percent == 0);
	PAGER_CHECK(Scroll->SetScrollPercent(100, -1) == S_OK && F.Pager.GetPosition() == 0);
	DrainAccessibleSourceCommands();
	const auto Last = F.Pager.GetPosition();
	PAGER_CHECK(Last > 0 && Scroll->get_HorizontalScrollPercent(&Percent) == S_OK && Percent == 100);
	PAGER_CHECK(Scroll->SetScrollPercent(-1, 50) == UIA_E_INVALIDOPERATION && Scroll->SetScrollPercent(101, -1) == E_INVALIDARG);
	PAGER_CHECK(Scroll->Scroll(ScrollAmount_SmallDecrement, ScrollAmount_NoAmount) == S_OK);
	DrainAccessibleSourceCommands();
	PAGER_CHECK(F.Pager.GetPosition() == Last - 8);
	PAGER_CHECK(Scroll->Scroll(ScrollAmount_LargeDecrement, ScrollAmount_NoAmount) == S_OK);
	DrainAccessibleSourceCommands();
	PAGER_CHECK(F.Pager.GetPosition() < Last - 8);
	F.Pager.SetPosition(0);
	auto FarRaw = NativeAccessibleRaw(F.Far);
	auto Item = NativeAccessiblePattern<IScrollItemProvider>(*FarRaw.Get(), UIA_ScrollItemPatternId);
	PAGER_CHECK(Item->ScrollIntoView() == S_OK && F.Pager.GetPosition() == 0);
	DrainAccessibleSourceCommands();
	RECT Pane{}, Button{};
	PAGER_CHECK(GetWindowRect(F.Pager.GetHandle(), &Pane) && GetWindowRect(F.Far.GetHandle(), &Button));
	PAGER_CHECK(F.Pager.GetPosition() > 0 && Button.left >= Pane.left && Button.right <= Pane.right);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	auto ContentRaw = NativeAccessibleRaw(F.Content);
	PAGER_CHECK(ContentRaw->GetPatternProvider(UIA_ScrollItemPatternId, &Pattern) == S_OK && !Pattern);
	F.Pager.SetEnabled(false);
	PAGER_CHECK(Scroll->SetScrollPercent(0, -1) != S_OK);
	F.Pager.SetEnabled(true);
	F.Pager.SetOrientation(TRangeOrientation::Vertical);
	PAGER_CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == UIA_E_ELEMENTNOTAVAILABLE);
	auto Replacement = NativeAccessibleRaw(F.Pager);
	auto NewScroll = NativeAccessiblePattern<IScrollProvider>(*Replacement.Get(), UIA_ScrollPatternId);
	PAGER_CHECK(NewScroll->get_HorizontallyScrollable(&Horizontal) == S_OK && !Horizontal && NewScroll->get_VerticallyScrollable(&Vertical) == S_OK &&
		!Vertical);
	F.Clean();
	std::puts(
		"PAGE_SCROLLER_UIA role=pane scroll=orientation_axis queued=1 cross_axis=refused small=8 large=view descendant_scroll_item=reveal control_scroll_item=0 disabled=refused replacement=distinct");
}

void PageScrollerDesign()
{
	struct TPageScrollerDesignTag
	{
	};

	TNativeFixtureLease<TPageScrollerDesignTag> L;
	auto Root = MakeComponent<TForm>(TConstructionContext(L.Ui(), TConstructionMode::Design()));
	auto& Pager = Root->Create<TPageScroller>();
	Pager.Parent = Root.get();
	Pager.SetGeometry(TChildGeometry{ { 5, 5 }, 150, 45 });
	auto& Content = Root->Create<TPanel>();
	Content.Parent = &Pager;
	Content.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 30 });
	Pager.SetControl(TComponentRef<TWinControl>(Content));
	unsigned Calls = 0;
	Pager.GetOnScroll().BindRuntime(*Root,
		[&](TComponent&, TPageScrollArgs&)
		{
			++Calls;
		});
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	const auto Dpi = *Pager.GetWindowDpi();
	const auto Bounds = *Content.GetNativeBounds();
	PAGER_CHECK(::GetParent(Content.GetHandle()) == Pager.GetHandle() && Bounds.Width == LogicalToPixels(TLogicalSize{ 400, 0 }, Dpi).Width);
	PAGER_CHECK(Bounds.Height == LogicalToPixels(TLogicalSize{ 0, 30 }, Dpi).Height && Bounds.Left == 0 && Bounds.Top == 0);
	NativeSendMessage(Pager.GetHandle(), PGM_SETCHILD, 0, reinterpret_cast<LPARAM>(Content.GetHandle()));
	NativeSendMessage(Pager.GetHandle(), PGM_SETPOS, 0, 50);
	PAGER_CHECK(NativeSendMessage(Pager.GetHandle(), PGM_GETPOS, 0, 0) == 0 && *Content.GetNativeBounds() == Bounds);
	NMPGSCROLL N{};
	N.hdr.hwndFrom = Pager.GetHandle();
	N.hdr.code = PGN_SCROLL;
	N.iDir = PGF_SCROLLRIGHT;
	N.iScroll = 8;
	NativeSendMessage(Root->GetHandle(), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&N));
	PAGER_CHECK(N.iScroll == 0 && Calls == 0);
	auto Raw = NativeAccessibleRaw(Pager);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	PAGER_CHECK(Raw->GetPatternProvider(UIA_ScrollPatternId, &Pattern) == S_OK && !Pattern);
	Root->ReleaseHandle();
	PAGER_CHECK(!L.App().GetLastException());
	std::puts("PAGE_SCROLLER_DESIGN setchild=skipped child=authored native_writes=blocked scroll=inert app_calls=0 scroll_pattern=0");
}

void PageScrollerForms()
{
	constexpr char RootId[] = "00000000000000000000000000000001", PagerId[] = "00000000000000000000000000000002";
	constexpr char ContentId[] = "00000000000000000000000000000003", OtherId[] = "00000000000000000000000000000004";
	const auto Components = GetBuiltinFormComponents();
	const auto Make = [&](bool Adopted)
	{
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = RootId;
		TFormNode Root;
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "Pages";
		Root.HasParent = true;
		Root.Components = { PagerId, ContentId, OtherId };
		Data.Nodes.push_back(Root);
		TFormNode Pager;
		Pager.Id = PagerId;
		Pager.Class = "TPageScroller";
		Pager.Name = "Pager";
		Pager.HasParent = true;
		Pager.Parent = TDocumentReference(RootId);
		Pager.Properties = { { "ButtonSize", std::int64_t{ 16 } }, { "Margin", std::int64_t{ 2 } }, { "Orientation", std::int64_t{ 1 } },
			{ "AutoScroll", true }, { "DragScroll", false } };
		if (Adopted)
			Pager.Properties.emplace_back("Control", TDocumentReference(ContentId));
		Data.Nodes.push_back(Pager);
		TFormNode Content;
		Content.Id = ContentId;
		Content.Class = "TPanel";
		Content.Name = "Content";
		Content.HasParent = true;
		Content.Parent = TDocumentReference(PagerId);
		Data.Nodes.push_back(Content);
		TFormNode Other;
		Other.Id = OtherId;
		Other.Class = "TPanel";
		Other.Name = "Other";
		Other.HasParent = true;
		Other.Parent = TDocumentReference(RootId);
		Data.Nodes.push_back(Other);
		Data.ZOrder.emplace_back(RootId);
		Data.ZOrder.back().Children = { PagerId, OtherId };
		Data.ZOrder.emplace_back(PagerId);
		Data.ZOrder.back().Children = { ContentId };
		Data.ZOrder.emplace_back(ContentId);
		Data.ZOrder.emplace_back(OtherId);
		return NormalizeForm(D, Components->GetCatalog());
	};
	const auto D = Make(true), Empty = Make(false);
	const auto Json = WriteForm(D, Components->GetCatalog());
	PAGER_CHECK(ReadForm(Json, Components->GetCatalog()) == D);
	PAGER_CHECK(Json.find("\"Control\"") != Json.npos && Json.find("Position") == Json.npos);
	TUiContext Ui;
	TFormLoadOptions O;
	O.Components = Components;
	auto Loaded = LoadForm(Ui, D, O);
	auto Pager = Loaded.GetReference<TPageScroller>(PagerId);
	PAGER_CHECK(Pager.Get()->GetControl().Get() == Loaded.GetReference<TPanel>(ContentId).Get() && Pager.Get()->GetButtonSize() == 16);
	PAGER_CHECK(Pager.Get()->GetMargin() == 2 && Pager.Get()->GetOrientation() == TRangeOrientation::Vertical && Pager.Get()->GetAutoScroll() &&
		!Pager.Get()->GetDragScroll());
	Pager.Get()->SetPosition(30);
	PAGER_CHECK(CaptureForm(Loaded).GetDocument() == D);
	auto Unadopted = LoadForm(Ui, Empty, O);
	PAGER_CHECK(!Unadopted.GetReference<TPageScroller>(PagerId).Get()->GetControl());
	PAGER_CHECK(CaptureForm(Unadopted).GetDocument() == Empty);
	const auto Refused = [&](auto&& Change)
	{
		auto Bad = Empty;
		for (auto& N : Bad.GetData().Nodes)
			Change(N);
		return Throws<TFormError>(
			[&]
			{
				NormalizeForm(Bad, Components->GetCatalog());
			});
	};
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				N.Properties.emplace_back("Control", TDocumentReference(OtherId));
		}));
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				N.Properties.emplace_back("Control", TDocumentReference(RootId));
		}));
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				N.Properties.emplace_back("Control", TDocumentReference(ContentId));
			if (N.Id == ContentId)
				N.Properties.emplace_back("Align", std::int64_t{ 1 });
		}));
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				for (auto& P : N.Properties)
					if (P.Name == "ButtonSize")
						P.Value = std::int64_t{ 11 };
		}));
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				for (auto& P : N.Properties)
					if (P.Name == "Margin")
						P.Value = std::int64_t{ -1 };
		}));
	PAGER_CHECK(Refused(
		[&](TFormNode& N)
		{
			if (N.Id == PagerId)
				N.Properties.emplace_back("Position", std::int64_t{ 4 });
		}));
	std::puts(
		"PAGE_SCROLLER_FORMS round_trip=exact control=reference load_adoption=0 position=not_persisted refused=non_child,root,aligned,button,margin,position");
}

void PageScrollers()
{
	PageScrollerModel();
	PageScrollerForms();
	PageScrollerRuntime();
	PageScrollerAccessibility();
	PageScrollerDesign();
}

#undef PAGER_CHECK
