void AccessibilityToolbarCounterPolicy()
{
	using C = Detail::TBarCounterCapacity;
	const auto Max = std::numeric_limits<std::uint64_t>::max();
	for (const bool ReleaseFirst : { false, true })
	{
		C S{ 100, Max - 3, true, true, false };
		S.EnterTrack();
		++S.Meaning;
		S.Track = true;
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				S.Ordinary(1);
			}));
		if (ReleaseFirst)
		{
			S.Release();
			++S.Generation;
			++S.Meaning;
			S.Native = false;
			S.ExitTrack();
			++S.Meaning;
			S.Track = false;
		}
		else
		{
			S.ExitTrack();
			++S.Meaning;
			S.Track = false;
			S.Release();
			++S.Generation;
			++S.Meaning;
			S.Native = false;
		}
		CHECK(S.Generation == 101 && S.Meaning == Max && !S.Native && !S.Track);
	}
	C Refused{ 100, Max - 2, true, true, false };
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			Refused.EnterTrack();
		}));
	C Active{ 100, Max - 5, true, true, true };
	Active.Ordinary(3);
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			Active.Ordinary(4);
		}));
	C Unborn{ Max, Max, true, false, false };
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			Unborn.Creation(1);
		}));
	std::puts(
		"ACCESSIBILITY_TOOLBAR_COUNTER_POLICY enter_exit_reserve=1 release_exit_orders=2 active_content_margin=1 monotonic_to_max=1 no_native_track=1");
}

void AccessibilityToolbarCounters()
{
	using A = Detail::TBarTestAccess;
	using P = Detail::TToolbarAccessibilityAccess;
	const auto Max = std::numeric_limits<std::uint64_t>::max();
	AccessibilityToolbarCounterPolicy();
	for (const bool MeaningOnly : { false, true })
	{
		struct TToolbarCounterTag
		{
		};

		TNativeFixtureLease<TToolbarCounterTag> F;
		auto& Form = *F.Host();
		auto& Bar = Form.Create<TToolBar>();
		Bar.Parent = &Form;
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetLocalCaption(L"old");
		RealizeHost(Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Bar), Held = ToolbarChild(*Raw.Get(), 0);
		const auto Initial = A::Counters(Bar);
		A::AdvanceCountersForTesting(
			Bar, MeaningOnly ? Initial.Generation : Max - 4, MeaningOnly ? Max - 1 : Initial.Meaning, MeaningOnly ? Max - 1 : Initial.CommandMeaning);
		const auto Before = A::Counters(Bar);
		const auto Members = P::Capture(Bar).Members;
		Item.SetLocalCaption(L"new");
		const auto After = A::Counters(Bar);
		CHECK(After.Generation - Before.Generation == 3 && After.Meaning == Before.Meaning && After.CommandMeaning == Before.CommandMeaning);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Item.SetLocalCaption(L"&refused");
			}));
		if (MeaningOnly)
		{
			Bar.Rebuild();
			CHECK(A::Counters(Bar).Meaning == After.Meaning && A::Counters(Bar).CommandMeaning == After.CommandMeaning);
		}
		else
		{
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Item.SetLocalCaption(L"refused");
				}));
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Bar.Rebuild();
				}));
		}
		CHECK(Item.GetCaption() == L"new" && P::Capture(Bar).Members == Members && P::Current(P::Capture(Bar)));
		ToolbarText(*Held.Get(), UIA_NamePropertyId, L"new");
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				A::AdvanceCountersForTesting(Bar, Before.Generation, Before.Meaning);
			}));
		const auto Last = A::Counters(Bar);
		Bar.ReleaseHandle();
		const auto Released = A::Counters(Bar);
		CHECK(!Released.Native && Released.Meaning == Last.Meaning + 1 && Released.CommandMeaning == Last.CommandMeaning + 1 &&
			Released.Generation == Last.Generation + 1);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Bar.Realize();
			}));
		CHECK(!Bar.HandleAllocated() && A::Counters(Bar).Meaning == Released.Meaning && Item.GetCaption() == L"new");
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		if (Failures)
			throw TScenarioFailure{};
	}
	{
		struct TToolbarTrackCapacityTag
		{
		};

		TNativeFixtureLease<TToolbarTrackCapacityTag> F;
		auto& Form = *F.Host();
		auto& Bar = Form.Create<TToolBar>();
		Bar.Parent = &Form;
		auto& Drop = Bar.AddItem(TToolBarButtonStyle::DropDown);
		Drop.SetLocalCaption(L"Drop");
		auto& Popup = Form.Create<TContextMenu>();
		Popup.AddItem(TMenuItemKind::Command).Caption = L"Item";
		Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
		unsigned Opening = 0, Calls = 0;
		Popup.GetOnOpening().BindRuntime(Form,
			[&](TComponent&)
			{
				++Opening;
			});
		Drop.GetOnClick().BindRuntime(Form,
			[&](TComponent&)
			{
				++Calls;
			});
		RealizeHost(Form, TDesktopPolicy::Hidden);
		const auto Before = A::Counters(Bar);
		A::AdvanceCountersForTesting(Bar, Before.Generation, Max - 1);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				P::Execute(Bar, Drop, TAccessibleOperation::Expand);
			}));
		CHECK(!Opening && !Calls && !Form.GetNativePopupActive());
		auto Peer = Detail::TAccessibilityAccess::Create(Drop);
		CHECK(Peer->Read(0).Expand == TAccessibleExpandState::Collapsed);
		const TComponentRef<TToolBar> Weak(Bar);
		const auto Window = Bar.GetHandle();
		Form.Erase(Bar);
		CHECK(!Weak && !IsWindow(Window));
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	{
		struct TStatusCounterCapacityTag
		{
		};

		TNativeFixtureLease<TStatusCounterCapacityTag> F;
		auto& Form = *F.Host();
		auto& Bar = Form.Create<TStatusBar>();
		Bar.Parent = &Form;
		RealizeHost(Form, TDesktopPolicy::Hidden);
		const auto Before = A::Counters(Bar);
		A::AdvanceCountersForTesting(Bar, Max - 2, Before.Meaning);
		Bar.SetPanelText(0, L"last");
		CHECK(A::Counters(Bar).Generation == Max - 1);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Bar.SetPanelText(0, L"refused");
			}));
		CHECK(Bar.GetPanel(0).Text == L"last" && Bar.HandleAllocated());
		Bar.ReleaseHandle();
		CHECK(A::Counters(Bar).Generation == Max);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	{
		struct TStatusMeaningCapacityTag
		{
		};

		TNativeFixtureLease<TStatusMeaningCapacityTag> F;
		auto& Form = *F.Host();
		auto& Bar = Form.Create<TStatusBar>();
		Bar.Parent = &Form;
		RealizeHost(Form, TDesktopPolicy::Hidden);
		const auto Window = Bar.GetHandle();
		const auto Initial = A::Counters(Bar);
		A::AdvanceCountersForTesting(Bar, Initial.Generation, Max - 1, Max - 1);
		Bar.SetPanelText(0, L"display at meaning limit");
		const auto Display = A::Counters(Bar);
		CHECK(Display.Meaning == Max - 1 && Display.CommandMeaning == Max - 1 && Display.Generation > Initial.Generation);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Bar.SetPanels(std::array{ TStatusBarPanel{ L"first", 100 }, TStatusBarPanel{ L"second", -1 } });
			}));
		CHECK(Bar.GetHandle() == Window && Bar.GetPanelCount() == 1 && Bar.GetPanel(0).Text == L"display at meaning limit");
		Bar.ReleaseHandle();
		CHECK(A::Counters(Bar).Meaning == Max && A::Counters(Bar).CommandMeaning == Max);
		CHECK(Throws<std::overflow_error>(
				  [&]
				  {
					  Bar.Realize();
				  }) &&
			!Bar.HandleAllocated());
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	std::puts(
		"ACCESSIBILITY_TOOLBAR_COUNTERS local_composite=3 refusal_before_mutation=1 release_margin=1 track_refusal_quiet=1 creation_refusal_clean=1 status_shared_owner=1");
}
