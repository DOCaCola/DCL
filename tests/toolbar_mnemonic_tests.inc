void ToolbarMnemonics()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TBarTestAccess;
	TFixture F(TDesktopPolicy::Hidden);
	F.Form->SetMainMenu({});
	auto& Bar = F.Form->Create<TToolBar>();
	Bar.Parent = F.Form.get();
	Bar.SetShowCaptions(true);
	auto& First = Bar.AddItem(TToolBarButtonStyle::Push);
	First.SetLocalCaption(L"&Run");
	auto& Second = Bar.AddItem(TToolBarButtonStyle::Push);
	Second.SetLocalCaption(L"&Run");
	Bar.AddItem(TToolBarButtonStyle::Separator);
	auto& Check = Bar.AddItem(TToolBarButtonStyle::Check);
	Check.SetLocalCaption(L"&Check");
	auto& Group = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	Group.SetLocalCaption(L"&Group");
	auto& Drop = Bar.AddItem(TToolBarButtonStyle::DropDown);
	Drop.SetLocalCaption(L"&Drop");
	auto& Popup = F.Form->Create<TContextMenu>();
	Popup.AddItem(TMenuItemKind::Command).Caption = L"Popup";
	Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	auto& Button = F.Form->Create<TButton>();
	Button.Parent = F.Form.get();
	Button.Caption = L"&Run";
	unsigned FirstCalls = 0, SecondCalls = 0, CheckCalls = 0, GroupCalls = 0, DropCalls = 0, ButtonCalls = 0, Tracks = 0;
	bool Mutate = false;
	First.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++FirstCalls;
		});
	Second.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++SecondCalls;
		});
	Check.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++CheckCalls;
			if (Mutate)
				Check.SetLocalChecked(!Check.GetChecked());
		});
	Group.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++GroupCalls;
			if (Mutate)
				Group.SetLocalChecked(true);
		});
	Drop.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++DropCalls;
		});
	Button.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++ButtonCalls;
		});
	Popup.GetOnOpening().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Tracks;
		});
	Bar.Realize();
	Button.Realize();
	const auto Dispatch = [&](wchar_t Key)
	{
		return DispatchToolbarMnemonic(*F.Form, Bar, Key);
	};
	const auto Set = [&](const char* Name, auto&& Apply)
	{
		TToolbarMnemonicBoundary Boundary(Bar, false, Name);
		Apply();
	};
	Set("toolbar-first-order",
		[&]
		{
			F.Form->ReorderControls(std::array{ TComponentRef<TControl>(Button), TComponentRef<TControl>(Bar) });
		});
	CHECK(Dispatch(L'r') && FirstCalls == 1 && !SecondCalls && !ButtonCalls);
	Set("button-first-order",
		[&]
		{
			F.Form->ReorderControls(std::array{ TComponentRef<TControl>(Bar), TComponentRef<TControl>(Button) });
		});
	CHECK(DispatchToolbarMnemonic(*F.Form, Bar, L'R', false) && FirstCalls == 1 && ButtonCalls == 1);
	Set("button-disable",
		[&]
		{
			Button.Enabled = false;
		});
	CHECK(Dispatch(L'r') && FirstCalls == 2 && !SecondCalls);
	Set("first-disable",
		[&]
		{
			First.SetLocalEnabled(false);
		});
	CHECK(Dispatch(L'r') && FirstCalls == 2 && SecondCalls == 1);
	Set("first-enable",
		[&]
		{
			First.SetLocalEnabled(true);
		});
	Set("escaped-caption",
		[&]
		{
			First.SetLocalCaption(L"&& literal");
		});
	Set("duplicate-disable",
		[&]
		{
			Second.SetLocalEnabled(false);
		});
	CHECK(!Dispatch(L'l') && !Dispatch(L'&'));
	Set("trailing-caption",
		[&]
		{
			First.SetLocalCaption(L"trailing&");
		});
	CHECK(!Dispatch(L't') && !Dispatch(0));
	First.SetLocalCaption(L"&& &\u03c9 and &Other");
	CHECK(Dispatch(L'\u03a9') && FirstCalls == 3);
	CHECK(!Dispatch(L'o'));
	Set("restore-caption",
		[&]
		{
			First.SetLocalCaption(L"&Run");
		});
	CHECK(Dispatch(L'c') && CheckCalls == 1 && !Check.GetChecked());
	CHECK(Dispatch(L'g') && GroupCalls == 1 && !Group.GetChecked());
	Mutate = true;
	CHECK(Dispatch(L'c') && CheckCalls == 2 && Check.GetChecked());
	CHECK(Dispatch(L'g') && GroupCalls == 2 && Group.GetChecked());
	CHECK(Dispatch(L'd') && DropCalls == 1 && !Tracks && !F.Form->GetNativePopupActive());
	for (const bool Prepared : { false, true })
	{
		const auto Write = [&](bool Value)
		{
			TToolbarMnemonicBoundary Boundary(Bar, false, Prepared ? "show-captions-prepared" : "show-captions-direct");
			if (Prepared)
			{
				auto Edit = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "ShowCaptions", Value } });
				Edit.Apply();
			}
			else
				Bar.SetShowCaptions(Value);
		};
		const auto Before = A::Counters(Bar);
		Write(false);
		const auto After = A::Counters(Bar);
		CHECK(After.Meaning > Before.Meaning && After.CommandMeaning > Before.CommandMeaning && !Dispatch(L'r'));
		Write(true);
		const auto Same = A::Counters(Bar);
		Write(true);
		CHECK(A::Counters(Bar).Meaning == Same.Meaning && A::Counters(Bar).CommandMeaning == Same.CommandMeaning);
	}
	Set("bar-hide",
		[&]
		{
			Bar.Visible = false;
		});
	CHECK(!Dispatch(L'r'));
	Set("bar-show",
		[&]
		{
			Bar.Visible = true;
		});
	Set("bar-disable",
		[&]
		{
			Bar.Enabled = false;
		});
	CHECK(!Dispatch(L'r'));
	Set("bar-enable",
		[&]
		{
			Bar.Enabled = true;
		});
	CHECK(Detail::TFormMnemonicAccess::Dispatch(*F.Form, L'r'));
	CHECK(FirstCalls == 3 && SecondCalls == 1 && ButtonCalls == 1);
	CHECK(!F.App.GetLastException() && F.DeferredHistoryUnchanged());
	if (!Failures)
		std::puts(
			"TOOLBAR_MNEMONICS_OWNER lower_owner=1 shared_form_sequence=1 stored_orders=2 duplicate_first=1 escapes=1 kinds=4 dropdown_primary=1 tracks=0 checked_callback_owned=1 shown_caption_writes=2 pending_refused=1 hidden_form_inert=1 focus_capture_preserved=1");
#endif
}

void ToolbarMnemonicBindings()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TBarTestAccess;
	for (unsigned Operation = 0; Operation < 6; ++Operation)
	{
		TFixture F(TDesktopPolicy::Hidden);
		F.Form->SetMainMenu({});
		F.Action.Caption = L"&Bound";
		auto& Other = F.List.Add();
		Other.Caption = L"&Bound";
		unsigned OtherCalls = 0, LocalCalls = 0, Predicates = 0;
		Other.GetOnExecute().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++OtherCalls;
			});
		auto& Bar = F.Form->Create<TToolBar>();
		Bar.Parent = F.Form.get();
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetLocalCaption(L"&Local");
		Item.SetAction(TComponentRef<TAction>(F.Action));
		Item.GetOnClick().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++LocalCalls;
			});
		std::function<void()> Reenter;
		Bar.SetActionAvailability(
			[&](const TAction&)
			{
				++Predicates;
				auto Call = std::move(Reenter);
				if (Call)
					Call();
				return true;
			});
		Bar.Realize();
		CHECK(!DispatchToolbarMnemonic(*F.Form, Bar, L'l'));
		CHECK(DispatchToolbarMnemonic(*F.Form, Bar, L'b') && F.Calls == 1 && !OtherCalls && !LocalCalls);
		const TComponentRef<TToolBar> WeakBar(Bar);
		const TComponentRef<TToolBarButton> WeakItem(Item);
		Reenter = [&]
		{
			if (Operation == 0)
				Item.SetAction(TComponentRef<TAction>(Other));
			if (Operation == 1)
				Bar.Erase(Item);
			if (Operation == 2)
				F.Form->Erase(Bar);
			if (Operation == 3)
				Bar.Rebuild();
			if (Operation == 4)
				Bar.SetShowCaptions(false);
			if (Operation == 5)
				throw std::runtime_error("mnemonic callback failure");
		};
		const auto Before = Predicates, BeforeUpdates = F.Updates;
		const auto BeforeView = A::InstalledView(Bar);
		const auto BeforeCounters = A::Counters(Bar);
		if (Operation == 5)
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					DispatchToolbarMnemonic(*F.Form, Bar, L'b');
				}));
		else
			CHECK(DispatchToolbarMnemonic(*F.Form, Bar, L'b'));
		const auto Expected = Operation == 3 ? 2u : 1u;
		const auto ExpectedUpdates = BeforeUpdates + (Operation == 3 ? 1u : 0u);
		const auto AfterView = WeakBar ? A::InstalledView(*WeakBar.Get()) : Detail::TToolbarInstalledObservation{};
		const auto AfterCounters = WeakBar ? A::Counters(*WeakBar.Get()) : BeforeCounters;
		std::printf(
			"TOOLBAR_MNEMONIC_REENTRY operation=%u predicates=%u/%u updates=%u/%u expected_updates=%u calls=%u expected_calls=%u other=%u local=%u pending=%d native=%llu/%llu meaning=%llu/%llu window=%p/%p%c",
			Operation, Before, Predicates, BeforeUpdates, F.Updates, ExpectedUpdates, F.Calls, Expected, OtherCalls, LocalCalls,
			static_cast<bool>(Reenter), BeforeView.NativeGeneration, AfterView.NativeGeneration, BeforeCounters.CommandMeaning,
			AfterCounters.CommandMeaning, BeforeView.Window, AfterView.Window, 10);
		CHECK(Predicates > Before && F.Updates == ExpectedUpdates && F.Calls == Expected && !OtherCalls && !LocalCalls && !Reenter);
		if (Operation == 3)
			CHECK(WeakItem && AfterView.Window == BeforeView.Window && AfterView.NativeGeneration == BeforeView.NativeGeneration &&
				AfterCounters.CommandMeaning == BeforeCounters.CommandMeaning);
		if (Operation == 1)
			CHECK(!WeakItem && WeakBar);
		if (Operation == 2)
			CHECK(!WeakItem && !WeakBar);
		CHECK(!F.App.GetLastException() && F.DeferredHistoryUnchanged());
	}
	{
		TFixture F(TDesktopPolicy::Hidden);
		F.Form->SetMainMenu({});
		F.Action.Caption = L"&Bound";
		auto& Bar = F.Form->Create<TToolBar>();
		Bar.Parent = F.Form.get();
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetAction(TComponentRef<TAction>(F.Action));
		unsigned Local = 0;
		Item.GetOnClick().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Local;
			});
		Bar.Realize();
		F.List.Before = [&](TActionId)
		{
			Bar.SetShowCaptions(false);
			return true;
		};
		CHECK(DispatchToolbarMnemonic(*F.Form, Bar, L'b') && F.List.Attempts == 1 && !F.Calls && !Local);
		F.List.Before = {};
		Bar.SetShowCaptions(true);
		F.List.Erase(F.Action);
		F.List.Update();
		CHECK(Throws<std::logic_error>(
			[&]
			{
				(void)Item.GetCaption();
			}));
		CHECK(!DispatchToolbarMnemonic(*F.Form, Bar, L'b') && !Local && !F.Calls);
	}
	for (const bool Prepared : { false, true })
		for (const bool DuringUpdate : { false, true })
		{
			TFixture F(TDesktopPolicy::Hidden);
			F.Form->SetMainMenu({});
			F.Action.Caption = L"&Bound";
			auto& Bar = F.Form->Create<TToolBar>();
			Bar.Parent = F.Form.get();
			Bar.SetShowCaptions(true);
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
			Item.SetAction(TComponentRef<TAction>(F.Action));
			auto& Duplicate = Bar.AddItem(TToolBarButtonStyle::Push);
			Duplicate.SetLocalCaption(L"&Bound");
			unsigned Redirects = 0;
			Duplicate.GetOnClick().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++Redirects;
				});
			const auto Write = [&]
			{
				if (Prepared)
				{
					auto Edit = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "ShowCaptions", false } });
					Edit.Apply();
				}
				else
					Bar.SetShowCaptions(false);
			};
			bool Pending = false;
			Bar.SetActionAvailability(
				[&](const TAction&)
				{
					if (Pending && !DuringUpdate)
					{
						Pending = false;
						Write();
					}
					return true;
				});
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++F.Updates;
					if (Pending && DuringUpdate)
					{
						Pending = false;
						Write();
					}
				});
			Bar.Realize();
			const auto Before = A::Counters(Bar);
			const auto Updates = F.Updates;
			Pending = true;
			CHECK(DispatchToolbarMnemonic(*F.Form, Bar, L'b') && !Pending && !Bar.GetShowCaptions());
			CHECK(A::Counters(Bar).Meaning > Before.Meaning && A::Counters(Bar).CommandMeaning > Before.CommandMeaning);
			CHECK(F.List.Attempts == 1 && F.Updates == Updates + (DuringUpdate ? 1u : 0u) && !F.Calls && !Redirects);
			std::printf("TOOLBAR_MNEMONIC_PENDING prepared=%d action_update=%d attempts=%u update_delta=%u execute=0 redirect=0%c", Prepared,
				DuringUpdate, F.List.Attempts, F.Updates - Updates, 10);
		}
	if (!Failures)
		std::puts(
			"TOOLBAR_MNEMONICS_BINDINGS installed_action_caption=1 local_fallback=0 rebind_remove_dispose_refused=1 unchanged_rebuild_executes_once=1 availability_reentry=1 exception_propagated=1 request_rejection_consumed=1 expired_inert=1");
#endif
}

void ToolbarMnemonicCapacityAndDesign()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TBarTestAccess;
	const auto Max = std::numeric_limits<std::uint64_t>::max();
	for (const bool Prepared : { false, true })
		for (const bool Meaning : { false, true })
		{
			TFixture F(TDesktopPolicy::Hidden);
			F.Form->SetMainMenu({});
			auto& Bar = F.Form->Create<TToolBar>();
			Bar.Parent = F.Form.get();
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
			Item.SetLocalCaption(L"&Run");
			Bar.Realize();
			const auto Initial = A::Counters(Bar);
			A::AdvanceCountersForTesting(
				Bar, Meaning ? Initial.Generation : Max - 3, Meaning ? Max - 1 : Initial.Meaning, Meaning ? Max - 1 : Initial.CommandMeaning);
			const auto Before = A::Counters(Bar);
			const auto Installed = A::InstalledView(Bar);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					if (Prepared)
					{
						auto Edit = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "ShowCaptions", true } });
						Edit.Apply();
					}
					else
						Bar.SetShowCaptions(true);
				}));
			const auto After = A::Counters(Bar);
			const auto Current = A::InstalledView(Bar);
			CHECK(!Bar.GetShowCaptions() && Before.Generation == After.Generation && Before.Meaning == After.Meaning &&
				Before.CommandMeaning == After.CommandMeaning);
			CHECK(
				Installed.Window == Current.Window && Installed.Entries == Current.Entries && Installed.InstalledMembers == Current.InstalledMembers);
			CHECK(!DispatchToolbarMnemonic(*F.Form, Bar, L'r'));
			Bar.ReleaseHandle();
			CHECK(!F.App.GetLastException() && F.DeferredHistoryUnchanged());
		}
	{
		TFixture F(TDesktopPolicy::Hidden);
		F.Form->SetMainMenu({});
		auto Design = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
		Design->Visible = false;
		auto& Bar = Design->Create<TToolBar>();
		Bar.Parent = Design.get();
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetLocalCaption(L"&Run");
		unsigned Calls = 0;
		Item.GetOnClick().BindRuntime(*Design,
			[&](TComponent&)
			{
				++Calls;
			});
		RealizeHost(*Design, TDesktopPolicy::Hidden);
		const auto Handled = DispatchToolbarMnemonic(*Design, Bar, L'r');
		std::printf("TOOLBAR_MNEMONIC_DESIGN handled=%d calls=%u%c", Handled, Calls, 10);
		CHECK(Handled && !Calls);
	}
	if (!Failures)
		std::puts("TOOLBAR_MNEMONICS_BOUNDARIES shown_capacity_atomic=1 counters=2 writes=2 terminal_release=1 design_inert=1 lower_owner_only=1");
#endif
}
