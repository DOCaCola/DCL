int ButtonGroupGeometry()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Group = Root.Create<TButtonGroup>();
	Group.Parent = &Root;
	Group.SetGeometry(TChildGeometry{ { 0, 0 }, 176, 100 });
	Group.Options = TButtonGroupOption::GroupStyle | TButtonGroupOption::ShowCaptions;
	Group.ButtonWidth = 48;
	for (int I = 0; I < 257; ++I)
		Group.AddItem();
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto Window = Group.GetHandle();
	UpdateWindow(Window);
	CHECK(NativeSendMessage(Window, WM_GETDLGCODE, VK_RETURN, 0) & DLGC_WANTMESSAGE);
	NativeSendMessage(Window, WM_KEYDOWN, VK_END, 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	auto& Last = Group.GetItem(256);
	CHECK(Group.GetSelectedItem().Get() == &Last);
	using Detail::TWidgetTestAccess;
	TWidgetTestAccess::TakeButtonCellCount();
	const auto Bounds = Group.GetEntryRect(Last);
	RECT Client{};
	GetClientRect(Window, &Client);
	CHECK(Bounds.left > 0 && Bounds.bottom == Client.bottom);
	const auto Move = [&](int X, int Y)
	{
		NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(X, Y));
	};
	Move(Bounds.left + 1, Bounds.top + 1);
	CHECK(Group.GetHotItem().Get() == &Last);
	Move(Bounds.right + 1, Bounds.top + 1);
	CHECK(!Group.GetHotItem());
	CHECK(TWidgetTestAccess::TakeButtonCellCount() < 10);
	InvalidateRect(Window, nullptr, FALSE);
	UpdateWindow(Window);
	const auto Painted = TWidgetTestAccess::TakeButtonCellCount();
	CHECK(Painted > 0 && Painted < 40);
	auto Raw = NativeAccessibleRaw(Group);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Parent, Item;
	CHECK(Raw.As(&Parent) == S_OK);
	CHECK(Parent->Navigate(NavigateDirection_LastChild, &Item) == S_OK && Item);
	const auto CheckBounds = [&]
	{
		TWidgetTestAccess::TakeButtonCellCount();
		auto Expected = Group.GetEntryRect(Last);
		MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&Expected), 2);
		UiaRect Actual{};
		CHECK(Item && Item->get_BoundingRectangle(&Actual) == S_OK && Actual.left == Expected.left && Actual.top == Expected.top &&
			Actual.width == Expected.right - Expected.left && Actual.height == Expected.bottom - Expected.top);
		CHECK(TWidgetTestAccess::TakeButtonCellCount() < 10);
	};
	CheckBounds();
	NativeSendMessage(Window, WM_KEYDOWN, VK_HOME, 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_NEXT, 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Group.GetSelectedItem().Get() != &Group.GetItem(0) && Group.GetSelectedItem().Get() != &Last);
	NativeSendMessage(Window, WM_KEYDOWN, VK_PRIOR, 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Group.GetSelectedItem().Get() == &Group.GetItem(0));
	Group.MoveItem(256, 0);
	NativeSendMessage(Window, WM_KEYDOWN, VK_HOME, 1);
	Group.SetGeometry(TChildGeometry{ { 0, 0 }, 115, 110 });
	NativeSendMessage(Window, WM_DPICHANGED_AFTERPARENT, 0, 0);
	UpdateWindow(Window);
	CheckBounds();
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 1);
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Group.GetSelectedItem().Get() == &Group.GetItem(1));
	return 0;
}

int ButtonCollectionEvents()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Group = Root.Create<TButtonGroup>();
	Group.Parent = &Root;
	Group.Options = TButtonGroupOption::GroupStyle | TButtonGroupOption::AllowReorder;
	auto& First = Group.AddItem();
	auto& Second = Group.AddItem();
	auto& List = Root.Create<TCategoryButtons>();
	List.SetGeometry(TChildGeometry{ { 112, 0 }, 160, 156 });
	List.Parent = &Root;
	List.ButtonOptions = TCategoryButtonOption::AllowReorder | TCategoryButtonOption::ShowCaptions;
	auto& Source = List.AddCategory();
	auto& Target = List.AddCategory();
	auto& Tool = Source.AddItem();
	const TComponentRef<TButtonItem> Saved(Tool);
	RealizeHost(Root, TDesktopPolicy::VisibleNoActivate);
	const auto Point = [](TCustomButtonList& Control, TComponent& Entry)
	{
		const auto R = Control.GetEntryRect(Entry);
		CHECK(!IsRectEmpty(&R));
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	const auto Drag = [&](TCustomButtonList& Control, TComponent& A, TComponent& B, bool Cancel = false)
	{
		const auto W = Control.GetHandle();
		const auto From = Point(Control, A), To = Point(Control, B);
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, From);
		NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, To);
		if (Cancel)
			NativeSendMessage(W, WM_CANCELMODE, 0, 0);
		NativeSendMessage(W, WM_LBUTTONUP, 0, To);
	};
	int GroupMoves = 0;
	std::vector<int> Hot;
	Group.GetOnHotButton().BindRuntime(Root,
		[&](TComponent&, int I)
		{
			Hot.push_back(I);
		});
	Group.GetOnReorderButton().BindRuntime(Root,
		[&](TComponent&, int From, int To)
		{
			++GroupMoves;
			CHECK(From == 0 && To == 1 && &Group.GetItem(To) == &First);
		});
	Drag(Group, First, First);
	Drag(Group, First, Second, true);
	CHECK(GroupMoves == 0 && &Group.GetItem(0) == &First);
	Drag(Group, First, Second);
	Group.MoveItem(1, 1);
	NativeSendMessage(Group.GetHandle(), WM_MOUSELEAVE, 0, 0);
	CHECK(GroupMoves == 1 && Group.GetSelectedItem().Get() == &First);
	CHECK((Hot == std::vector<int>{ 0, 1, -1 }));
	int Headers = 0, Changes = 0, Moves = 0, Reordered = 0, Hover = 0;
	List.GetOnCategoryClicked().BindRuntime(Root,
		[&](TComponent&, TButtonCategory& Category)
		{
			++Headers;
			CHECK(&Category == &Source && Category.Collapsed);
		});
	List.GetOnCategoryCollapse().BindRuntime(Root,
		[&](TComponent&, TButtonCategory& Category, bool Closed)
		{
			++Changes;
			CHECK(Closed == Category.GetCollapsed());
		});
	List.GetOnHotButton().BindRuntime(Root,
		[&](TComponent&, const TButtonHotArgs& Args)
		{
			++Hover;
			CHECK(Hover == 1 ? Args.Current.Get() == Saved.Get() && !Args.Previous : Args.Previous.Get() == Saved.Get() && !Args.Current);
		});
	List.GetOnReorderButton().BindRuntime(Root,
		[&](TComponent&, TButtonItem& Item, TButtonCategory& From, TButtonCategory& To)
		{
			++Moves;
			CHECK(&Item == Saved.Get() && &From == &Source && &To == &Target && Item.GetOwner() == &To);
			List.MoveCategory(1, 0);
		});
	List.GetOnReorderCategory().BindRuntime(Root,
		[&](TComponent&, TButtonCategory& Moved, TButtonCategory& Prior)
		{
			++Reordered;
			CHECK(&Moved == &Target && &Prior == &Source && &List.GetCategory(0) == &Target);
		});
	Drag(List, Tool, Tool);
	Drag(List, Source, Source, true);
	CHECK(Headers == 0 && Changes == 0);
	Drag(List, Source, Source);
	Source.Collapsed = true;
	CHECK(Headers == 1 && Changes == 1 && Hover == 2);
	Source.Collapsed = false;
	CHECK(Changes == 2 && Headers == 1);
	Drag(List, Tool, Target, true);
	CHECK(!Moves && !Reordered);
	Drag(List, Tool, Target);
	List.MoveCategory(0, 0);
	CHECK(Moves == 1 && Reordered == 1 && &Target.GetItem(0) == Saved.Get() && List.GetSelectedItem().Get() == Saved.Get());
	List.GetOnCategoryCollapse().BindRuntime(Root,
		[&](TComponent&, TButtonCategory& Category, bool)
		{
			List.Erase(Category);
		});
	Drag(List, Target, Target);
	CHECK(Headers == 1 && List.GetCategoryCount() == 1 && !Saved && !List.GetSelectedItem());
	return 0;
}

void ButtonCollections()
{
	OnPrivateDesktop(ButtonGroupGeometry);
	OnPrivateDesktop(ButtonCollectionEvents);
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "ButtonForm";
	auto& Actions = Root.Create<TActionList>();
	Actions.Name = "Actions";
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Run = Actions.Add();
	Run.Name = "Run";
	Run.Caption = L"Run command";
	auto& Group = Root.Create<TButtonGroup>();
	Group.Name = "Buttons";
	Group.Parent = &Root;
	Group.Options = TButtonGroupOption::GroupStyle | TButtonGroupOption::ShowCaptions | TButtonGroupOption::AllowReorder;
	auto& First = Group.AddItem();
	First.Name = "First";
	First.Action = TComponentRef<TAction>(Run);
	auto& Second = Group.AddItem();
	Second.Name = "Second";
	Second.Caption = L"Other";
	auto& List = Root.Create<TCategoryButtons>();
	List.Name = "Categories";
	List.Parent = &Root;
	auto& Heading = List.AddCategory();
	Heading.Name = "Tools";
	Heading.Caption = L"Tools";
	auto& Tool = Heading.AddItem();
	Tool.Name = "Brush";
	Tool.Caption = L"Brush";
	Root.Realize();
	int Executions = 0, Clicked = -1, Collapsed = 0;
	TButtonItem* ClickedTool = nullptr;
	Run.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++Executions;
		});
	Group.GetOnButtonClicked().BindRuntime(Root,
		[&](TComponent&, int Index)
		{
			Clicked = Index;
		});
	List.GetOnButtonClicked().BindRuntime(Root,
		[&](TComponent&, TButtonItem& Item)
		{
			ClickedTool = &Item;
		});
	List.GetOnCategoryCollapse().BindRuntime(Root,
		[&](TComponent&, TButtonCategory& Cat, bool Value)
		{
			if (&Cat == &Heading && Value)
				++Collapsed;
		});
	const auto Key = [&](WPARAM Code)
	{
		NativeSendMessage(Group.GetHandle(), WM_KEYDOWN, Code, 0);
	};
	Key(VK_HOME);
	Key(VK_SPACE);
	Run.Enabled = false;
	Key(VK_RETURN);
	Run.Caption = L"Updated command";
	CHECK(Executions == 1 && Clicked == -1 && First.EffectiveCaption() == L"Updated command");
	Key(VK_RIGHT);
	Key(VK_RETURN);
	CHECK(Clicked == 1 && Group.GetSelectedItem().Get() == &Second);
	const auto Center = [](RECT R)
	{
		return MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	};
	const auto Start = Center(Group.GetEntryRect(First)), End = Center(Group.GetEntryRect(Second));
	NativeSendMessage(Group.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Start);
	NativeSendMessage(Group.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, End);
	NativeSendMessage(Group.GetHandle(), WM_LBUTTONUP, 0, End);
	CHECK(&Group.GetItem(0) == &Second);
	List.ButtonFlow = TButtonFlow::Horizontal;
	const auto ClickEntry = [&](const TComponent& Entry)
	{
		const auto At = Center(List.GetEntryRect(Entry));
		NativeSendMessage(List.GetHandle(), WM_MOUSEMOVE, 0, At);
		NativeSendMessage(List.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, At);
		NativeSendMessage(List.GetHandle(), WM_LBUTTONUP, 0, At);
	};
	ClickEntry(Tool);
	CHECK(ClickedTool == &Tool && List.GetSelectedItem().Get() == &Tool && List.GetHotItem().Get() == &Tool);
	auto Raw = NativeAccessibleRaw(List);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	SAFEARRAY* Selected = nullptr;
	CHECK(Selection && Selection->GetSelection(&Selected) == S_OK && Selected && Selected->rgsabound[0].cElements == 1);
	if (Selected)
		SafeArrayDestroy(Selected);
	ClickEntry(Heading);
	const auto Hidden = List.GetEntryRect(Tool);
	CHECK(Collapsed == 1 && Heading.Collapsed && IsRectEmpty(&Hidden));
	const auto ListKey = [&](WPARAM Code)
	{
		NativeSendMessage(List.GetHandle(), WM_KEYDOWN, Code, 1);
	};
	ListKey(VK_RIGHT);
	CHECK(!Heading.Collapsed);
	ListKey(VK_LEFT);
	CHECK(Heading.Collapsed && Collapsed == 2);
	ListKey(VK_ADD);
	CHECK(!Heading.Collapsed);
	ListKey(VK_SUBTRACT);
	CHECK(Heading.Collapsed && Collapsed == 3);
	ListKey(VK_MULTIPLY);
	CHECK(!Heading.Collapsed);
	ListKey(VK_SUBTRACT);
	auto& Images = Root.Create<TImageList>();
	Images.Name = "ToolImages";
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
	Images.AddPng(std::as_bytes(std::span(PngFixtures::Ancillary)));
	List.Images = TComponentRef<TImageList>(Images);
	Tool.ImageIndex = 1;
	const auto Assets = Images.GetImages();
	const TImageListEditRequest Reorder{ List.GetImages(),
		{ Images.GetSourceSize(), Images.GetDisplaySize(), Images.GetColorDepth(),
			TImageCollection(std::array{ Assets.GetAsset(1), Assets.GetAsset(0) }), { 1, 0 } } };
	PrepareImageListEdit(std::span(&Reorder, 1)).Apply();
	CHECK(Tool.ImageIndex == 0);
	Run.GetOnExecute().Clear();
	Group.GetOnButtonClicked().Clear();
	List.GetOnButtonClicked().Clear();
	List.GetOnCategoryCollapse().Clear();
	const auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	auto& Copy = static_cast<TButtonGroup&>(*Loaded.GetRoot().FindComponent("Buttons"));
	CHECK(Copy.GetItem(1).EffectiveCaption() == L"Updated command" && Copy.GetItem(0).Caption == L"Other");
	CHECK(CaptureForm(Loaded).GetDocument() == Doc);
}
