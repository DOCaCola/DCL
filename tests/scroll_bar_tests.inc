#define SCROLLBAR_CHECK(E)                                                                                                                           \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TScrollBarFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TScrollBar& Bar = Root.Create<TScrollBar>();

	TScrollBarFixture()
	{
		Bar.Parent = &Root;
		Bar.Name = "Bar";
		Bar.SetGeometry(TChildGeometry{ { 5, 5 }, 200, 17 });
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	LRESULT Send(HWND Parent, WORD Code)
	{
		return NativeSendMessage(Parent, Bar.GetKind() == TScrollBarKind::Horizontal ? WM_HSCROLL : WM_VSCROLL, MAKEWPARAM(Code, 0),
			reinterpret_cast<LPARAM>(Bar.GetHandle()));
	}

	LRESULT Send(WORD Code)
	{
		return Send(Root.GetHandle(), Code);
	}

	SCROLLINFO Native()
	{
		SCROLLINFO Info{ sizeof(Info), SIF_ALL };
		SCROLLBAR_CHECK(GetScrollInfo(Bar.GetHandle(), SB_CTL, &Info));
		return Info;
	}

	void Clean()
	{
		SCROLLBAR_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void ScrollBarModel()
{
	TUiContext Ui;
	auto Bar = MakeComponent<TScrollBar>(TConstructionContext(Ui));
	unsigned Calls = 0;
	Bar->GetOnChange().BindRuntime(*Bar,
		[&](TComponent&)
		{
			++Calls;
		});
	Bar->GetOnScroll().BindRuntime(*Bar,
		[&](TComponent&, TScrollBarScrollArgs&)
		{
			++Calls;
		});
	SCROLLBAR_CHECK(Bar->GetKind() == TScrollBarKind::Horizontal && Bar->GetMin() == 0 && Bar->GetMax() == 100 && Bar->GetPageSize() == 0);
	SCROLLBAR_CHECK(Bar->GetPosition() == 0 && Bar->GetSmallChange() == 1 && Bar->GetLargeChange() == 1 && Bar->GetPositionLimit() == 100);
	SCROLLBAR_CHECK(Bar->GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 121, 17 }));
	const auto& Type = TScrollBar::StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	SCROLLBAR_CHECK(
		Type.FindProperty("Position")->GetRole() == TPropertyRole::PersistentValue && Type.FindEvent("OnScroll") && Type.FindEvent("OnChange"));
	Bar->SetPosition(100);
	SCROLLBAR_CHECK(Bar->GetPosition() == 100 && Bar->GetPositionLimit() == 100);
	Bar->SetPageSize(10);
	SCROLLBAR_CHECK(Bar->GetPosition() == 91 && Bar->GetConfiguredPosition() == 91 && Bar->GetPositionLimit() == 91);
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
						[&]
						{
							Bar->SetPageSize(102);
						}) &&
		Throws<std::invalid_argument>(
			[&]
			{
				Bar->SetPageSize(-1);
			}));
	SCROLLBAR_CHECK(Bar->GetPageSize() == 10 && Bar->GetPosition() == 91);
	Bar->SetPageSize(101);
	SCROLLBAR_CHECK(Bar->GetPositionLimit() == 0 && Bar->GetPosition() == 0);
	Bar->SetPageSize(1);
	SCROLLBAR_CHECK(Bar->GetPositionLimit() == 100 && Bar->GetPosition() == 0);
	Bar->SetPageSize(10);
	Bar->SetPosition(INT_MAX);
	SCROLLBAR_CHECK(Bar->GetPosition() == 91);
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
						[&]
						{
							Bar->SetMax(5);
						}) &&
		Bar->GetMax() == 100 && Bar->GetPosition() == 91);
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
						[&]
						{
							Bar->SetRange(0, 3, 0);
						}) &&
		Bar->GetMin() == 0 && Bar->GetMax() == 100);
	Bar->SetRange(-50, 50, 45);
	SCROLLBAR_CHECK(Bar->GetPosition() == 41 && Bar->GetPositionLimit() == 41);
	for (const auto N : { 0, -1, 32768 })
	{
		SCROLLBAR_CHECK(Throws<std::out_of_range>(
			[&]
			{
				Bar->SetSmallChange(N);
			}));
		SCROLLBAR_CHECK(Throws<std::out_of_range>(
			[&]
			{
				Bar->SetLargeChange(N);
			}));
	}
	Bar->SetSmallChange(32767);
	Bar->SetLargeChange(32767);
	SCROLLBAR_CHECK(Bar->GetSmallChange() == 32767 && Bar->GetLargeChange() == 32767);
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PrepareEdit(*Bar, std::array{ TPropertyAssignment{ "Kind", std::int64_t{ 2 } } });
		}));
	SCROLLBAR_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Type.PrepareEdit(*Bar, std::array{ TPropertyAssignment{ "PageSize", std::int64_t{ -1 } } });
		}));
	SCROLLBAR_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Type.PrepareEdit(*Bar, std::array{ TPropertyAssignment{ "Min", std::int64_t{ INT64_MAX } } });
		}));
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentPatch(Defaults.GetValues(),
				std::array{ TPropertyAssignment{ "PageSize", std::int64_t{ 10 } }, TPropertyAssignment{ "Position", std::int64_t{ 95 } } });
		}));
	SCROLLBAR_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentPatch(Defaults.GetValues(), std::array{ TPropertyAssignment{ "PageSize", std::int64_t{ 200 } } });
		}));
	auto Group = Type.PrepareEdit(*Bar,
		std::array{ TPropertyAssignment{ "Max", std::int64_t{ 200 } }, TPropertyAssignment{ "PageSize", std::int64_t{ 50 } },
			TPropertyAssignment{ "Position", std::int64_t{ 150 } } });
	Group.Apply();
	SCROLLBAR_CHECK(Bar->GetMax() == 200 && Bar->GetPageSize() == 50 && Bar->GetPosition() == 150 && Bar->GetPositionLimit() == 151);
	Bar->SetKind(TScrollBarKind::Vertical);
	SCROLLBAR_CHECK(Bar->GetKind() == TScrollBarKind::Vertical && Bar->GetPosition() == 150);
	SCROLLBAR_CHECK(Calls == 0);
	std::puts(
		"SCROLL_BAR_MODEL defaults=exact page_limit=max-page+1 page_refused=span,negative steps=1..32767 tuple=strict group=atomic setters=quiet");
}

void ScrollBarInput()
{
	TNativeRangeKeys Keys;
	TScrollBarFixture F;
	F.Bar.SetRange(0, 100, 10);
	F.Bar.SetPageSize(10);
	F.Bar.SetSmallChange(2);
	F.Bar.SetLargeChange(15);
	F.Realize();
	auto Info = F.Native();
	SCROLLBAR_CHECK(Info.nMin == 0 && Info.nMax == 100 && Info.nPage == 10 && Info.nPos == 10 &&
		(GetWindowLongPtrW(F.Bar.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0);
	SCROLLBAR_CHECK((GetWindowLongPtrW(F.Bar.GetHandle(), GWL_STYLE) & (WS_TABSTOP | SBS_VERT)) == WS_TABSTOP);
	std::vector<std::tuple<TScrollCode, int, int>> Scrolls;
	unsigned Changes = 0;
	std::function<void(TScrollBarScrollArgs&)> Adjust;
	F.Bar.GetOnScroll().BindRuntime(F.Root,
		[&](TComponent& Sender, TScrollBarScrollArgs& A)
		{
			SCROLLBAR_CHECK(&Sender == &F.Bar && A.Previous == F.Bar.GetPosition());
			Scrolls.emplace_back(A.Code, A.Previous, A.Position);
			if (Adjust)
				Adjust(A);
		});
	F.Bar.GetOnChange().BindRuntime(F.Root,
		[&](TComponent& Sender)
		{
			SCROLLBAR_CHECK(&Sender == &F.Bar && F.Native().nPos == F.Bar.GetPosition());
			++Changes;
		});
	const auto Expect = [&](TScrollCode Code, int Previous, int Proposed, int Current, unsigned Changed)
	{
		SCROLLBAR_CHECK(!Scrolls.empty() && Scrolls.back() == std::tuple(Code, Previous, Proposed));
		SCROLLBAR_CHECK(F.Bar.GetPosition() == Current && F.Native().nPos == Current && Changes == Changed);
	};
	F.Send(SB_LINEDOWN);
	Expect(TScrollCode::LineDown, 10, 12, 12, 1);
	F.Send(SB_LINEUP);
	Expect(TScrollCode::LineUp, 12, 10, 10, 2);
	F.Send(SB_PAGEDOWN);
	Expect(TScrollCode::PageDown, 10, 25, 25, 3);
	F.Send(SB_PAGEUP);
	Expect(TScrollCode::PageUp, 25, 10, 10, 4);
	F.Send(SB_BOTTOM);
	Expect(TScrollCode::Bottom, 10, 91, 91, 5);
	F.Send(SB_LINEDOWN);
	Expect(TScrollCode::LineDown, 91, 91, 91, 5);
	F.Send(SB_TOP);
	Expect(TScrollCode::Top, 91, 0, 0, 6);
	F.Send(SB_ENDSCROLL);
	Expect(TScrollCode::EndScroll, 0, 0, 0, 6);
	SCROLLBAR_CHECK(F.Bar.GetConfiguredPosition() == 10 && Scrolls.size() == 8);
	F.Bar.SetRange(0, 100000, 0);
	SCROLLBAR_CHECK(Changes == 6 && F.Native().nPos == 0);
	// The notification word truncates the thumb position; the handler reads the 32-bit value from the control.
	NativeSendMessage(F.Bar.GetHandle(), SBM_SETPOS, 70000, TRUE);
	F.Send(SB_THUMBTRACK);
	Expect(TScrollCode::Track, 0, 70000, 70000, 7);
	NativeSendMessage(F.Bar.GetHandle(), SBM_SETPOS, 80000, TRUE);
	F.Send(SB_THUMBPOSITION);
	Expect(TScrollCode::Position, 70000, 80000, 80000, 8);
	Adjust = [](TScrollBarScrollArgs& A)
	{
		A.Position = INT_MAX;
	};
	F.Send(SB_LINEUP);
	Expect(TScrollCode::LineUp, 80000, 79998, 99991, 9);
	Adjust = [](TScrollBarScrollArgs& A)
	{
		A.Position = A.Previous;
	};
	F.Send(SB_PAGEUP);
	Expect(TScrollCode::PageUp, 99991, 99976, 99991, 9);
	Adjust = [&](TScrollBarScrollArgs&)
	{
		F.Bar.SetPosition(5);
	};
	F.Send(SB_LINEDOWN);
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 5 && F.Bar.GetConfiguredPosition() == 5 && F.Native().nPos == 5 && Changes == 9);
	Adjust = [](TScrollBarScrollArgs&)
	{
		throw std::runtime_error("scroll handler failure");
	};
	SCROLLBAR_CHECK(Throws<std::runtime_error>(
		[&]
		{
			Detail::TCallbackFailureScope Callbacks(Detail::TProjectionContext::Throwing);
			SCROLLBAR_CHECK(F.Send(SB_LINEDOWN) == 0);
			Detail::TCallbackFailureScope::Check();
		}));
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 5 && F.Native().nPos == 5 && Changes == 9);
	Adjust = nullptr;
	const auto Seen = Scrolls.size();
	F.Bar.SetEnabled(false);
	F.Send(SB_LINEDOWN);
	SCROLLBAR_CHECK(Scrolls.size() == Seen && F.Bar.GetPosition() == 5);
	F.Bar.SetEnabled(true);
	NativeSendMessage(F.Bar.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 7 && Changes == 10);
	NativeSendMessage(F.Bar.GetHandle(), WM_KEYDOWN, VK_END, 0);
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 99991 && Changes == 11);
	NativeSendMessage(F.Bar.GetHandle(), WM_KEYDOWN, VK_HOME, 0);
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 0 && Changes == 12);
	const auto Old = F.Bar.GetHandle();
	const auto Geometry = F.Bar.GetGeometry();
	F.Bar.SetKind(TScrollBarKind::Vertical);
	SCROLLBAR_CHECK(F.Bar.GetHandle() != Old && (GetWindowLongPtrW(F.Bar.GetHandle(), GWL_STYLE) & SBS_VERT) != 0 && F.Bar.GetGeometry() == Geometry);
	SCROLLBAR_CHECK(
		F.Bar.GetPosition() == 0 && F.Bar.GetConfiguredPosition() == 5 && F.Native().nPos == 0 && F.Native().nPage == 10 && Changes == 12);
	F.Send(SB_LINEDOWN);
	Expect(TScrollCode::LineDown, 0, 2, 2, 13);
	F.Bar.RecreateHandle();
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 2 && F.Native().nPos == 2 && Changes == 13);
	F.Clean();
	std::puts(
		"SCROLL_BAR_INPUT codes=9 clamp=limit endscroll=quiet track32=query handler=clamp,veto,superseded,throw disabled=inert keyboard=line,end,home kind=recreate");
}

void ScrollBarTabStop()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			TScrollBarFixture F;
			F.Root.Name = "Form1";
			auto& Edit = F.Root.Create<TTextEdit>();
			Edit.Name = "Editor";
			Edit.Parent = &F.Root;
			F.Realize();
			const auto Window = F.Bar.GetHandle();
			const auto Save = [&]
			{
				return WriteForm(CaptureForm(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
			};
			SCROLLBAR_CHECK(F.Bar.TabStop && Edit.TabStop && !F.Root.TabStop);
			SCROLLBAR_CHECK(Save().find("\"TabStop\"") == std::string::npos);
			SCROLLBAR_CHECK(GetNextDlgTabItem(F.Root.GetHandle(), Edit.GetHandle(), FALSE) == Window);
			F.Bar.TabStop = false;
			SCROLLBAR_CHECK(F.Bar.GetHandle() == Window && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP));
			SCROLLBAR_CHECK(GetNextDlgTabItem(F.Root.GetHandle(), Edit.GetHandle(), FALSE) == Edit.GetHandle());
			SetFocus(Edit.GetHandle());
			SCROLLBAR_CHECK(GetFocus() == Edit.GetHandle());
			F.Bar.SetPosition(2);
			const auto Arrow = MAKELPARAM(4, 8);
			SCROLLBAR_CHECK(PostMessageW(Window, WM_LBUTTONUP, 0, Arrow));
			NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Arrow);
			SCROLLBAR_CHECK(F.Bar.GetPosition() == 1 && GetFocus() == Edit.GetHandle());
			const auto Bytes = Save();
			SCROLLBAR_CHECK(Bytes.find("\"TabStop\": false") != Bytes.npos);
			auto Loaded = LoadForm(F.Lease.Ui(), Bytes);
			auto& Restored = dynamic_cast<TScrollBar&>(*Loaded.GetRoot().FindComponent("Bar"));
			SCROLLBAR_CHECK(!Restored.TabStop);
			F.Bar.TabStop = true;
			SCROLLBAR_CHECK(GetNextDlgTabItem(F.Root.GetHandle(), Edit.GetHandle(), FALSE) == Window);
			return 0;
		});
}

void ScrollBarInScrollBox()
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	auto& Root = *Lease.Host();
	auto& View = Root.Create<TScrollBox>();
	View.Parent = &Root;
	View.Align = TAlign::Client;
	auto& Far = Root.Create<TBevel>();
	Far.Parent = &View;
	Far.SetGeometry(TChildGeometry{ { 2000, 1500 }, 50, 50 });
	auto& Bar = Root.Create<TScrollBar>();
	Bar.Parent = &View;
	Bar.SetGeometry(TChildGeometry{ { 5, 5 }, 200, 17 });
	unsigned Changes = 0;
	Bar.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	NativeSendMessage(View.GetHandle(), WM_HSCROLL, MAKEWPARAM(SB_LINEDOWN, 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	SCROLLBAR_CHECK(Bar.GetPosition() == 1 && Changes == 1 && View.GetScrollOffset() == TLogicalPoint{});
	NativeSendMessage(View.GetHandle(), WM_HSCROLL, MAKEWPARAM(SB_LINEDOWN, 0), 0);
	SCROLLBAR_CHECK(View.GetScrollOffset().X > 0 && Bar.GetPosition() == 1 && Changes == 1);
	SCROLLBAR_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	std::puts("SCROLL_BAR_IN_SCROLL_BOX child_notification=bar window_bars=box");
}

void ScrollBarAccessibility()
{
	TScrollBarFixture F;
	F.Bar.SetRange(-5, 50, 2);
	F.Bar.SetPageSize(6);
	F.Bar.SetSmallChange(3);
	F.Bar.SetLargeChange(7);
	F.Realize();
	unsigned Changes = 0, Scrolls = 0;
	F.Bar.GetOnChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Changes;
		});
	F.Bar.GetOnScroll().BindRuntime(F.Root,
		[&](TComponent&, TScrollBarScrollArgs&)
		{
			++Scrolls;
		});
	auto Raw = NativeAccessibleRaw(F.Bar);
	ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_ScrollBarControlTypeId);
	auto R = NativeAccessiblePattern<IRangeValueProvider>(*Raw.Get(), UIA_RangeValuePatternId);
	double Value = 0;
	BOOL ReadOnly = TRUE;
	SCROLLBAR_CHECK(R->get_Value(&Value) == S_OK && Value == 2 && R->get_Minimum(&Value) == S_OK && Value == -5);
	SCROLLBAR_CHECK(R->get_Maximum(&Value) == S_OK && Value == 45 && R->get_SmallChange(&Value) == S_OK && Value == 3);
	SCROLLBAR_CHECK(R->get_LargeChange(&Value) == S_OK && Value == 7 && R->get_IsReadOnly(&ReadOnly) == S_OK && !ReadOnly);
	SCROLLBAR_CHECK(
		R->SetValue(46) == E_INVALIDARG && R->SetValue(.5) == E_INVALIDARG && R->SetValue(std::numeric_limits<double>::quiet_NaN()) == E_INVALIDARG);
	SCROLLBAR_CHECK(R->SetValue(30) == S_OK && F.Bar.GetPosition() == 2);
	DrainAccessibleSourceCommands();
	SCROLLBAR_CHECK(F.Bar.GetPosition() == 30 && F.Bar.GetConfiguredPosition() == 2 && F.Native().nPos == 30 && Changes == 1 && Scrolls == 0);
	F.Bar.SetEnabled(false);
	SCROLLBAR_CHECK(R->SetValue(10) == UIA_E_ELEMENTNOTENABLED);
	F.Bar.SetEnabled(true);
	F.Bar.SetKind(TScrollBarKind::Vertical);
	SCROLLBAR_CHECK(R->get_Value(&Value) == UIA_E_ELEMENTNOTAVAILABLE);
	auto Replacement = NativeAccessibleRaw(F.Bar);
	auto NewRange = NativeAccessiblePattern<IRangeValueProvider>(*Replacement.Get(), UIA_RangeValuePatternId);
	SCROLLBAR_CHECK(NewRange->get_Value(&Value) == S_OK && Value == 30 && Changes == 1);
	F.Clean();
	std::puts("SCROLL_BAR_UIA role=scrollbar maximum=limit steps=small,large queued=onchange scroll_events=0 disabled=refused replacement=distinct");
}

void ScrollBarDesign()
{
	struct TScrollBarDesignTag
	{
	};

	TNativeFixtureLease<TScrollBarDesignTag> F;
	auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui(), TConstructionMode::Design()));
	auto& Bar = Root->Create<TScrollBar>();
	Bar.Parent = Root.get();
	Bar.SetRange(0, 100, 20);
	Bar.SetPageSize(10);
	unsigned Calls = 0;
	Bar.GetOnChange().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Bar.GetOnScroll().BindRuntime(*Root,
		[&](TComponent&, TScrollBarScrollArgs&)
		{
			++Calls;
		});
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	const auto Position = [&]
	{
		SCROLLINFO Info{ sizeof(Info), SIF_ALL };
		SCROLLBAR_CHECK(GetScrollInfo(Bar.GetHandle(), SB_CTL, &Info));
		return Info.nPos;
	};
	SCROLLBAR_CHECK(Position() == 20 && !(GetWindowLongPtrW(Bar.GetHandle(), GWL_STYLE) & WS_TABSTOP));
	NativeSendMessage(Bar.GetHandle(), SBM_SETPOS, 50, TRUE);
	NativeSendMessage(Bar.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(Root->GetHandle(), WM_HSCROLL, MAKEWPARAM(SB_LINEDOWN, 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	SCROLLBAR_CHECK(Position() == 20 && Bar.GetPosition() == 20 && Calls == 0);
	auto Raw = NativeAccessibleRaw(Bar);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	SCROLLBAR_CHECK(Raw->GetPatternProvider(UIA_RangeValuePatternId, &Pattern) == S_OK && !Pattern);
	Root->ReleaseHandle();
	SCROLLBAR_CHECK(!F.App().GetLastException());
	std::puts("SCROLL_BAR_DESIGN real_control=1 native_writes=blocked input=inert app_calls=0");
}

void ScrollBars()
{
	ScrollBarModel();
	ScrollBarInput();
	ScrollBarTabStop();
	ScrollBarInScrollBox();
	ScrollBarAccessibility();
	ScrollBarDesign();
}

#undef SCROLLBAR_CHECK
