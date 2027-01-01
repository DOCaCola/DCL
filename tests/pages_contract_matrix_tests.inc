TFormNode& PageNode(TFormDocument& D, std::string_view Id)
{
	for (auto& N : D.GetData().Nodes)
		if (N.Id == Id)
			return N;
	throw std::logic_error("Page matrix node is missing.");
}

int VisiblePageHeaders()
{
	TFixture F;
	auto& Pages = F.Add<TPageControl>();
	Pages.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 200 });
	auto& First = Pages.AddPage(L"First");
	auto& Edit = First.Create<TTextEdit>();
	Edit.Parent = &First;
	auto& Hidden = Pages.AddPage(L"Hidden");
	auto& Child = Hidden.Create<TTextEdit>();
	Child.Parent = &Hidden;
	Child.SetCaption(L"A retained draft");
	Hidden.TabVisible = false;
	auto& Last = Pages.AddPage(L"Last");
	std::string Order;
	First.GetOnShow().BindRuntime(*F.Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &First && Edit.HandleAllocated());
			Order += 'A';
		});
	First.GetOnHide().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			Order += 'a';
		});
	Last.GetOnShow().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			Order += 'B';
			NativeSendMessage(F.Form->GetHandle(), WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
		});
	Last.GetOnHide().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			Order += 'b';
		});
	bool Permit = false;
	unsigned Attempts = 0, Changes = 0;
	Pages.GetOnPageChanging().BindRuntime(*F.Form,
		[&](TComponent& Sender, bool& Allow)
		{
			CHECK(&Sender == &Pages && Allow);
			++Attempts;
			Order += '?';
			Allow = Permit;
		});
	Pages.GetOnPageChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
			Order += '!';
		});
	F.Form->Show(SW_SHOWNORMAL);
	SetActiveWindow(F.Form->GetHandle());
	SetFocus(Edit.GetHandle());
	const auto H = Pages.GetHandle();
	CHECK(GetFocus() == Edit.GetHandle() && TabCtrl_GetItemCount(H) == 2 && Pages.GetPageCount() == 3);
	RECT Area{};
	CHECK(TabCtrl_GetItemRect(H, 1, &Area));
	const auto Click = [&]
	{
		auto Point = MAKELPARAM((Area.left + Area.right) / 2, (Area.top + Area.bottom) / 2);
		NativeSendMessage(H, WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(H, WM_LBUTTONUP, 0, Point);
	};
	Click();
	CHECK(Attempts == 1 && Changes == 0 && GetFocus() == Edit.GetHandle() && Pages.GetActivePage().Get() == &First);
	NativeSendMessage(H, WM_KEYDOWN, VK_RIGHT, 0);
	CHECK(Attempts == 2 && Changes == 0 && GetFocus() == Edit.GetHandle() && TabCtrl_GetCurSel(H) == 0 && !Last.HandleAllocated());
	CHECK(Order == "A??");
	Order.clear();
	Permit = true;
	Click();
	CHECK(Attempts == 3 && Changes == 1 && Pages.GetActivePage().Get() == &Last && TabCtrl_GetCurSel(H) == 1);
	NativeSendMessage(H, WM_KEYDOWN, VK_LEFT, 0);
	CHECK(Attempts == 4 && Changes == 2 && Pages.GetActivePage().Get() == &First && !Hidden.HandleAllocated() && !Child.HandleAllocated());
	CHECK(Order == "?Ba!?Ab!");
	Order.clear();
	Hidden.TabVisible = true;
	CHECK(TabCtrl_GetItemCount(H) == 3 && !Child.HandleAllocated());
	Pages.SetActivePage(TComponentRef<TTabSheet>(Hidden));
	const auto Window = Child.GetHandle();
	CHECK(Window && IsWindowVisible(Window));
	SetFocus(Window);
	Hidden.TabVisible = false;
	CHECK(Pages.GetActivePage().Get() == &Last && TabCtrl_GetCurSel(H) == 1 && Pages.GetConfiguredActivePage().Get() == &Hidden);
	CHECK(GetFocus() != Window && Window == Child.GetHandle() && !IsWindowVisible(Window));
	Last.TabVisible = false;
	CHECK(Pages.GetActivePage().Get() == &First && TabCtrl_GetCurSel(H) == 0);
	First.TabVisible = false;
	CHECK(!TabCtrl_GetItemCount(H) && Pages.GetActivePage().Get() == &First);
	Pages.SetActivePage(TComponentRef<TTabSheet>(Hidden));
	CHECK(IsWindowVisible(Window) && Child.GetCaption() == L"A retained draft");
	Last.TabVisible = true;
	CHECK(TabCtrl_GetCurSel(H) == -1 && Pages.GetActivePage().Get() == &Hidden);
	Hidden.TabVisible = true;
	CHECK(TabCtrl_GetCurSel(H) == 0 && TabCtrl_GetItemCount(H) == 2 && Changes == 2 && Attempts == 4);
	Pages.RecreateHandle();
	CHECK(Order == "aBAba");

	CHECK(TabCtrl_GetItemCount(Pages.GetHandle()) == 2 && TabCtrl_GetCurSel(Pages.GetHandle()) == 0 && Child.GetCaption() == L"A retained draft");
	Order.clear();
	for (const auto Position : { TTabPosition::Bottom, TTabPosition::Right, TTabPosition::Left, TTabPosition::Top })
	{
		SetFocus(Child.GetHandle());
		Pages.TabPosition = Position;
		CHECK(GetFocus() == Child.GetHandle());
		const auto Tabs = Pages.GetHandle();
		const auto Style = GetWindowLongPtrW(Tabs, GWL_STYLE);
		const bool Vertical = Position == TTabPosition::Left || Position == TTabPosition::Right;
		CHECK(((Style & TCS_VERTICAL) != 0) == Vertical && (!Vertical || (Style & TCS_MULTILINE)));
		CHECK(((Style & TCS_BOTTOM) != 0) == (Position == TTabPosition::Right || Position == TTabPosition::Bottom));
		RECT Body{};
		GetClientRect(Tabs, &Body);
		TabCtrl_AdjustRect(Tabs, FALSE, &Body);
		CHECK(Hidden.GetNativeBounds() == (TPixelBounds{ Body.left, Body.top, Body.right - Body.left, Body.bottom - Body.top }));
		CHECK(Pages.GetActivePage().Get() == &Hidden && Order.empty() && Child.GetCaption() == L"A retained draft");
		NativeSendMessage(Tabs, WM_KEYDOWN, Vertical ? VK_DOWN : VK_RIGHT, 0);
		CHECK(Pages.GetActivePage().Get() == &Last && Order == "?B!");
		Pages.SetActivePage(TComponentRef<TTabSheet>(Hidden));
		CHECK(Order == "?B!b");
		Order.clear();
	}
	for (int N = 0; N < 12; ++N)
		Pages.AddPage(L"Overflow page");
	const auto Spin = FindWindowExW(Pages.GetHandle(), nullptr, UPDOWN_CLASSW, nullptr);
	CHECK(Spin && IsWindowVisible(Spin));
	NativeSendMessage(Pages.GetHandle(), WM_KEYDOWN, VK_END, 0);
	CHECK(Pages.GetActivePage().Get() == &Pages.GetPage(Pages.GetPageCount() - 1));
	RECT End{};
	CHECK(TabCtrl_GetItemRect(Pages.GetHandle(), TabCtrl_GetItemCount(Pages.GetHandle()) - 1, &End));
	RECT Bounds{};
	GetClientRect(Pages.GetHandle(), &Bounds);
	CHECK(End.left >= 0 && End.right <= Bounds.right);
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	return 0;
}
