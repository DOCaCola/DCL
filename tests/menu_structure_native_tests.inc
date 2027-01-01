void MenuStructureNativeTrack(unsigned Origin, unsigned Mutation)
{
	using A = Detail::TCommandTestAccess;
	// Each track starts with its own command pool so the retired ID is the only one available for reuse.
	TFixtureRunScope IsolatedPool;
	TFixture F(TDesktopPolicy::Visible);
	F.Menu.GetOnOpening().Clear();
	auto& Popup = F.Form->Create<TContextMenu>();
	auto& Nested = Popup.AddItem(TMenuItemKind::Submenu);
	Nested.Caption = L"Nested";
	Nested.AddItem(TMenuItemKind::Command).Caption = L"Nested leaf";
	auto& PopupOther = Popup.AddItem(TMenuItemKind::Submenu);
	PopupOther.Caption = L"Other branch";
	Popup.AddItem(TMenuItemKind::Command).Caption = L"Popup leaf";
	auto& MainOther = F.Menu.AddItem(TMenuItemKind::Submenu);
	MainOther.Caption = L"Other main branch";
	auto& Control = F.Form->Create<TButton>();
	Control.Parent = F.Form.get();
	Control.SetContextMenu(TComponentRef<TContextMenu>(Popup));
	Control.Realize();
	auto& Toolbar = F.Form->Create<TToolBar>();
	Toolbar.Parent = F.Form.get();
	auto& Drop = Toolbar.AddItem(TToolBarButtonStyle::DropDown);
	Drop.SetLocalCaption(L"Open");
	Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	Toolbar.Realize();
	TComponent& Route = Origin == 0 ? static_cast<TComponent&>(F.File)
		: Origin == 2               ? static_cast<TComponent&>(Nested)
									: static_cast<TComponent&>(Popup);
	const auto Add = [](TComponent& Owner) -> TMenuItem&
	{
		if (auto* Item = dynamic_cast<TMenuItem*>(&Owner))
			return Item->AddItem(TMenuItemKind::Command);
		return static_cast<TContextMenu&>(Owner).AddItem(TMenuItemKind::Command);
	};
	auto DrainHost = MakeComponent<TForm>(TConstructionContext(F.Ui));
	DrainHost->Visible = false;
	auto& DrainList = DrainHost->Create<TActionList>();
	auto& Pulse = DrainList.Add();
	DrainHost->SetActionList(TComponentRef<TActionList>(DrainList));
	bool DrainObserved = false;
	Pulse.GetOnUpdate().BindRuntime(*DrainHost,
		[&](TComponent&)
		{
			DrainObserved = true;
			CHECK(PostMessageW(DrainHost->GetHandle(), WM_NULL, 0, 0));
		});
	DrainHost->Realize();
	const auto ObserveDrain = [&]
	{
		DrainObserved = false;
		Detail::TFormTestAccess::WithPump(
			*DrainHost,
			+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& Done = *static_cast<bool*>(Data);
				unsigned Steps = 0;
				int Quit = 0;
				while (!Done && Steps < 256)
				{
					CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
					++Steps;
				}
				CHECK(Done && Steps < 256);
			},
			&DrainObserved);
		CHECK(DrainObserved);
	};
	unsigned Openings = 0, Inspections = 0;
	std::uint16_t RemovedId = 0, DuringId = 0;
	const TComponentRef<TMenuItem> Active(Origin == 0 ? F.File : Nested);
	// A pending font change replaces the form's menus and temporarily blocks context input.
	// Let the form reach idle before retaining handles or entering the native tracking loop.
	if (Origin == 0 && !Mutation)
		NativeSendMessage(F.Form->GetHandle(), WM_FONTCHANGE, 0, 0);
	ObserveDrain();
	const auto MainHandle = F.Menu.GetHandle();
	HMENU CurrentMain = MainHandle, Tracked = nullptr;
	const auto Populate = [&](TComponent&)
	{
		++Openings;
		Add(Route).Caption = L"Opening population";
	};
	if (Origin == 0)
		F.Menu.GetOnOpening().BindRuntime(*F.Form, Populate);
	else
		Popup.GetOnOpening().BindRuntime(*F.Form, Populate);
	TNativeMenuInput Native(
		F.Form->GetHandle(),
		[&]
		{
			return Origin == 0 ? GetSubMenu(F.Menu.GetHandle(), 0) : Popup.GetHandle();
		},
		[&](std::size_t Index) -> TMenuItem&
		{
			return Origin == 0 ? F.File.GetItem(Index) : Popup.GetItem(Index);
		});
	const auto Inspect = [&](HMENU Handle)
	{
		++Inspections;
		Tracked = Handle;
		CHECK(Openings == 1 && Handle && IsMenu(Handle) && Native.PopupWindow && IsWindowVisible(Native.PopupWindow));
		GUITHREADINFO Before{ sizeof(Before) };
		CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Before) && (Before.flags & GUI_INMENUMODE));
		if (Mutation)
		{
			Native.CloseFromInspection = true;
			if (Mutation == 1)
				Active.Get()->Visible = false;
			else if (Mutation == 2)
				Active.Get()->GetOwner()->Erase(*Active.Get());
			else if (Origin == 0)
				MainOther.MoveItem(*Active.Get(), 0);
			else
				PopupOther.MoveItem(*Active.Get(), 0);
			return;
		}
		const auto Counts = A::Counts();
		auto& Unbound = F.List.Add();
		Unbound.Caption = L"Unbound during track";
		F.List.Erase(Unbound);
		CHECK(A::Counts().MenusCreated == Counts.MenusCreated && A::Counts().MenusDestroyed == Counts.MenusDestroyed);
		auto& Transient = Add(Route);
		Transient.Caption = L"Removed during track";
		RemovedId = Transient.GetNativeCommandId();
		CHECK(RemovedId);
		Route.Erase(Transient);
		ObserveDrain();
		auto& Replacement = Add(Route);
		Replacement.Caption = L"Inserted during track";
		DuringId = Replacement.GetNativeCommandId();
		CHECK(DuringId && DuringId != RemovedId);
		if (Origin)
		{
			F.Menu.Rebuild();
			CurrentMain = F.Menu.GetHandle();
			CHECK(CurrentMain && IsMenu(CurrentMain));
		}
		else
			MainOther.AddItem(TMenuItemKind::Command).Caption = L"Unrelated branch";
		GUITHREADINFO After{ sizeof(After) };
		CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &After));
		CHECK((After.flags & GUI_INMENUMODE) && After.hwndMenuOwner == Before.hwndMenuOwner && IsMenu(Handle) && IsWindowVisible(Native.PopupWindow));
		CHECK(F.Menu.GetHandle() == CurrentMain && !F.Calls && !F.List.Attempts);
		std::printf("MENU_NATIVE_STRUCTURE_INSPECT origin=%u active=%p owner=%p/%p removed_id=%u during_id=%u callbacks=%u%c", Origin, Handle,
			Before.hwndMenuOwner, After.hwndMenuOwner, RemovedId, DuringId, F.Calls, 10);
	};
	if (Origin == 2)
	{
		Native.OpenSubmenu = L"Nested";
		Native.InspectNested = Inspect;
		Native.Resumed = [&](HMENU)
		{
			Native.DismissWithEscape = true;
		};
	}
	else
		Native.Inspect = Inspect;
	if (Origin == 0)
	{
		Detail::TCallbackLoopBarrier Barrier;
		CHECK(TrackPopupMenuEx(
			GetSubMenu(F.Menu.GetHandle(), 0), TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, 50, 80, F.Form->GetHandle(), nullptr));
	}
	else if (Origin == 1 || Origin == 2)
		CHECK(!Popup.Popup(*F.Form, { 50, 80 }));
	else if (Origin == 3)
	{
		SetFocus(Control.GetHandle());
		CHECK(GetFocus() == Control.GetHandle());
		NativeSendMessage(Control.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Control.GetHandle()), MAKELPARAM(-1, -1));
	}
	else
	{
		const auto Rect = Toolbar.GetItemRect(0).value();
		const auto Point = MAKELPARAM(Rect.Left + Rect.Width - 2, Rect.Top + Rect.Height / 2);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONUP, 0, Point);
	}
	Native.Check();
	CHECK(Inspections == 1 && Openings == 1 && Native.Opened == 1 && Native.Entered == (Origin == 2 ? 2u : 1u) && Native.Destroyed == Native.Entered);
	CHECK(!Native.PopupWindow && !F.Form->GetNativePopupActive() && F.Menu.GetHandle() == CurrentMain && !F.Calls && !F.List.Attempts &&
		!F.App.GetLastException());
	if (!Mutation)
	{
		CHECK(IsMenu(Tracked));
		ObserveDrain();
		auto& Reused = Add(Route);
		Reused.Caption = L"After native loop";
		CHECK(Reused.GetNativeCommandId() == RemovedId && DuringId != RemovedId);
	}
	else if (Mutation == 1)
		CHECK(Active && !Active.Get()->GetVisible() && !IsMenu(Tracked));
	else if (Mutation == 2)
		CHECK(!Active && !IsMenu(Tracked));
	else
		CHECK(Active && Active.Get()->GetOwner() == (Origin == 0 ? &MainOther : &PopupOther) && IsMenu(Tracked));
	std::printf(
		"MENU_NATIVE_STRUCTURE origin=%u mutation=%u openings=%u inspections=%u windows=%u destroyed=%u safe_track_preserved=%d active_ancestor_cancelled=%d native_hold=%d callbacks=%u%c",
		Origin, Mutation, Openings, Inspections, Native.Entered, Native.Destroyed, Mutation == 0, Mutation != 0, Mutation == 0, F.Calls, 10);
}

void MenuStructureNativeTracks()
{
	for (unsigned Origin = 0; Origin < 5; ++Origin)
		MenuStructureNativeTrack(Origin, 0);
	for (const unsigned Origin : { 0u, 2u })
		for (unsigned Mutation = 1; Mutation <= 3; ++Mutation)
			MenuStructureNativeTrack(Origin, Mutation);
	if (!Failures)
		std::puts(
			"MENU_NATIVE_STRUCTURE_COMPLETE origins=5 tracks=11 on_opening_population=1 unbound_actions=1 safe_rows=1 unrelated_rebuild=1 active_hide_remove_reparent=1 actual_native_hold=1 synthetic_loops=0");
}

void ContextMenuModal()
{
	OnPrivateDesktop(
		[]
		{
			TFixture F;
			auto& List = F.Form->Create<TListView>();
			List.Parent = F.Form.get();
			List.SetOwnerData(true);
			List.SetItemCount(2);
			auto& Menu = F.Form->Create<TContextMenu>();
			auto& Icons = F.Form->Create<TImageList>();
			Icons.SetImages(TImageCollection(std::array{ TImageAsset(ImageFixture::Entry(ImageFixture::Bytes(PngFixtures::Rgba))) }));
			Menu.Images = TComponentRef<TImageList>(Icons);
			auto& Item = Menu.AddItem(TMenuItemKind::Command);
			Item.Caption = L"Inspect row";
			Item.ImageIndex = 0;
			List.SetContextMenu(TComponentRef<TContextMenu>(Menu));
			List.Realize();
			List.SetFocusedRow(1);

			auto& Toolbar = F.Form->Create<TToolBar>();
			Toolbar.Parent = F.Form.get();
			auto& Drop = Toolbar.AddItem(TToolBarButtonStyle::DropDown);
			Drop.SetLocalCaption(L"Menu");
			Drop.SetLocalHint(L"Menu|Open the menu");
			Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Menu));
			Toolbar.Realize();

			TNativeMenuInput Input(F.Form->GetHandle(),
				[&]() -> TContextMenu&
				{
					return Menu;
				});
			Input.Inspect = [](HMENU Popup)
			{
				MENUITEMINFOW Native{ sizeof(Native) };
				Native.fMask = MIIM_BITMAP;
				CHECK(GetMenuItemInfoW(Popup, 0, TRUE, &Native));
				DIBSECTION Pixels{};
				CHECK(GetObjectW(Native.hbmpItem, sizeof(Pixels), &Pixels) == sizeof(Pixels) && Pixels.dsBm.bmBitsPixel == 32);
			};
			Input.Choose = Item.Caption;
			auto& Status = F.Form->Create<TStatusBar>();
			Status.Parent = F.Form.get();
			Status.SetPanels(std::array{
				TStatusBarPanel{ L"Ready", 120, TStatusBarPanelKind::Normal, TStatusBarPanelBevel::Raised }, TStatusBarPanel{ L"Idle", -1 } });
			Status.Realize();
			const auto VerifyGrip = [&](bool Expected)
			{
				MSG Message{};
				while (PeekMessageW(&Message, Status.GetHandle(), WM_APP, 0xBFFF, PM_REMOVE))
					DispatchMessageW(&Message);
				RECT Bounds{};
				CHECK(GetWindowRect(Status.GetHandle(), &Bounds));
				CHECK(bool(GetWindowLongPtrW(Status.GetHandle(), GWL_STYLE) & SBARS_SIZEGRIP) == Expected);
				const auto Hit = NativeSendMessage(Status.GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(Bounds.right - 2, Bounds.bottom - 2));
				CHECK((Hit == HTBOTTOMRIGHT) == Expected);
			};
			VerifyGrip(true);
			Status.SetAlign(TAlign::Top);
			VerifyGrip(false);
			Status.SetAlign(TAlign::Bottom);
			VerifyGrip(true);
			Status.SimpleBevel = TStatusBarPanelBevel::None;
			unsigned Starts = 0, Completes = 0, Changes = 0, Observed = 0;
			auto& Events = F.Form->Create<TApplicationEvents>();
			Events.GetOnHint().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Observed;
				});
			F.Form->GetOnMenuStart().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Starts;
					Status.SimplePanel = true;
				});
			F.App.GetOnHint().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Changes;
					Status.SimpleText = F.App.Hint;
				});
			F.Form->GetOnMenuComplete().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Completes;
					Status.SimplePanel = false;
				});
			const auto VerifySimple = [&](std::wstring_view Expected)
			{
				wchar_t Text[64]{};
				// Simple mode exposes its one displayed part at index zero for readback.
				const auto Result = SendMessageW(Status.GetHandle(), SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Text));
				CHECK(SendMessageW(Status.GetHandle(), SB_ISSIMPLE, 0, 0));
				CHECK(F.App.Hint == Expected);
				CHECK(Text == Expected);
				CHECK(HIWORD(Result) == SBT_NOBORDERS);
			};
			F.Actor = [&](UINT Message)
			{
				if (Message != TFixture::Setup)
					return;
				F.File.Hint = L"File|File commands";
				F.Action.Hint = L"Invoke|Run this command";
				const auto Root = F.Form->GetHandle();
				NativeSendMessage(Root, WM_ENTERMENULOOP, FALSE, 0);
				NativeSendMessage(Root, WM_MENUSELECT, MAKEWPARAM(0, MF_POPUP), reinterpret_cast<LPARAM>(F.Menu.GetHandle()));
				NativeSendMessage(Toolbar.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(2, 2));
				VerifySimple(L"File commands");
				NativeSendMessage(Root, WM_MENUSELECT, F.Item.GetNativeCommandId(), reinterpret_cast<LPARAM>(GetSubMenu(F.Menu.GetHandle(), 0)));
				VerifySimple(L"Run this command");
				NativeSendMessage(Root, WM_MENUSELECT, MAKEWPARAM(0, MF_SEPARATOR), reinterpret_cast<LPARAM>(GetSubMenu(F.Menu.GetHandle(), 0)));
				VerifySimple(L"");
				NativeSendMessage(Root, WM_EXITMENULOOP, FALSE, 0);
				CHECK(Starts == 1 && Completes == 1 && Changes == 3 && Observed == Changes && !Status.SimplePanel);
				wchar_t Panel[16]{};
				CHECK(HIWORD(SendMessageW(Status.GetHandle(), SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Panel))) == SBT_POPOUT &&
					std::wstring_view(Panel) == L"Ready");
				Item.Hint = L"Inspect|Inspect this row";
				Input.BeforeConfirm = [&](HMENU, int)
				{
					VerifySimple(L"Inspect this row");
				};
				auto Dialog = MakeComponent<TForm>(TConstructionContext(F.Ui));
				Dialog->SetBorderStyle(TFormBorderStyle::Dialog);
				Dialog->Visible = false;
				std::optional<TModalResult> Result;
				Item.GetOnClick().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						CHECK(!F.Form->GetNativePopupActive() && !Input.PopupWindow);
						CHECK(F.Ui.GetDispatcher().Queue(
							[&]
							{
								Dialog->FinishModal(TModalResult::Accepted);
							}));
						Result = Dialog->ShowModal(*F.Form, SW_HIDE);
					});
				SetFocus(List.GetHandle());
				NativeSendMessage(List.GetHandle(), WM_KEYUP, VK_APPS, 0);
				Input.Check();
				CHECK(List.GetContextRow() == 1 && Input.Opened == 1 && Result == TModalResult::Accepted);
				Result.reset();
				const auto Rect = Toolbar.GetItemRect(0).value();
				const auto Arrow = MAKELPARAM(Rect.Left + Rect.Width - 2, Rect.Top + Rect.Height / 2);
				NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Arrow);
				NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONUP, 0, Arrow);
				Input.Check();
				CHECK(Input.Opened == 2 && Result == TModalResult::Accepted && !F.App.GetLastException());
				CHECK(Starts == 3 && Completes == 3 && Observed == Changes && F.App.Hint.empty());
				auto& Fixed = Dialog->Create<TStatusBar>();
				Fixed.Parent = Dialog.get();
				Dialog->Realize();
				Fixed.Realize();
				CHECK(!(GetWindowLongPtrW(Fixed.GetHandle(), GWL_STYLE) & SBARS_SIZEGRIP));
				F.End();
			};
			CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
			CHECK(F.App.Run(*F.Form) == 0 && !F.App.GetLastException());
			return 0;
		});
}
