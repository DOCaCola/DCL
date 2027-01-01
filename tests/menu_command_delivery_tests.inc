struct TMenuRetrievedProbe
{
	inline static TMenuRetrievedProbe* Active = nullptr;
	HWND Window;
	std::function<void()> Work;
	unsigned Calls = 0;

	TMenuRetrievedProbe(HWND H, std::function<void()> F)
		: Window(H)
		, Work(std::move(F))
	{
		Active = this;
		Detail::TBarTestAccess::Retrieved(Observe);
	}

	~TMenuRetrievedProbe()
	{
		Detail::TBarTestAccess::Retrieved(nullptr);
		Active = nullptr;
	}

	static void Observe(HWND H, UINT Message)
	{
		if (Active && H == Active->Window && Message == WM_COMMAND && Active->Work)
		{
			++Active->Calls;
			auto Call = std::move(Active->Work);
			Call();
		}
	}
};

void MenuPresentationInput()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	using P = Detail::TFormTestAccess;
	for (bool Nested : { false, true })
		for (unsigned Mode = 0; Mode < 6; ++Mode)
		{
			TFixture F;
			if (!Nested)
				F.Menu.MoveItem(F.Item, 1);
			auto& Images = F.Form->Create<TImageList>();
			Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba)));
			F.List.SetImages(TComponentRef<TImageList>(Images));
			F.Action.SetImageIndex(0);
			F.List.Update();
			F.Calls = 0;
			F.Updates = 0;
			F.List.Attempts = 0;
			const auto Window = F.Form->GetHandle();
			const auto Root = F.Menu.GetHandle();
			const auto Id = F.Item.GetNativeCommandId();
			const auto Epoch = A::ObservePending(*F.Form).Epoch;
			const auto Native = P::NativeWindowGeneration(*F.Form), Input = P::NativeInputGeneration(*F.Form);
			bool Finished = false;
			F.Actor = [&](UINT Message)
			{
				if (Message == TFixture::Finish)
					Finished = true;
			};
			TMenuRetrievedProbe Probe(Window,
				[&]
				{
					CHECK(!F.Calls && !F.Updates && !F.List.Attempts);
					if (Mode == 0)
						NativeSendMessage(F.Form->GetHandle(), WM_FONTCHANGE, 0, 0);
					else if (Mode == 1)
						P::QueueProjectionAtCurrentDpi(*F.Form);
					else if (Mode == 2)
						Images.SetDisplaySize({ 20, 20 });
					else if (Mode == 3)
					{
						F.Action.SetEnabled(false);
						F.Action.SetEnabled(true);
					}
					else if (Mode == 4)
						F.Menu.Rebuild();
					else
					{
						F.Form->ReleaseHandle();
						F.Form->Realize();
						CHECK(SetWindowSubclass(F.Form->GetHandle(), TFixture::Hook, 191, reinterpret_cast<DWORD_PTR>(&F)));
						CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
					}
				});
			CHECK(PostMessageW(Window, WM_COMMAND, Id, 0));
			CHECK(PostMessageW(Window, TFixture::Finish, 0, 0));
			P::WithPump(
				*F.Form,
				+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Finished = *static_cast<bool*>(Data);
					int Quit = 0;
					unsigned Steps = 0;
					while (!Finished && Steps < 128)
					{
						CHECK(P::PumpStep(Form, Pump, Quit));
						++Steps;
					}
					CHECK(Finished && Steps < 128);
				},
				&Finished);
			const auto Error = Detail::TBarTestAccess::TakeRetrievedFailure();
			const unsigned Expected = Mode < 3 ? 1u : 0u;
			std::printf(
				"MENU_PRESENTATION_INPUT_BOUNDARY nested=%d mode=%u hooks=%u error=%d calls=%u/%u attempts=%u updates=%u id=%u/%u root=%p/%p hwnd=%p/%p native=%llu/%llu input=%llu/%llu epoch=%llu/%llu\n",
				Nested, Mode, Probe.Calls, static_cast<bool>(Error), F.Calls, Expected, F.List.Attempts, F.Updates, Id, F.Item.GetNativeCommandId(),
				Root, F.Menu.GetHandle(), Window, F.Form->GetHandle(), Native, P::NativeWindowGeneration(*F.Form), Input,
				P::NativeInputGeneration(*F.Form), Epoch, A::ObservePending(*F.Form).Epoch);
			CHECK(!Error && Probe.Calls == 1 && F.Calls == Expected && F.List.Attempts == Expected && F.Updates == Expected);
			if (Mode != 5)
				CHECK(F.Item.GetNativeCommandId() == Id && F.Form->GetHandle() == Window && P::NativeWindowGeneration(*F.Form) == Native);
			else
				CHECK(P::NativeWindowGeneration(*F.Form) != Native);
			if (Mode < 3)
				CHECK(A::ObservePending(*F.Form).Epoch == Epoch && P::NativeInputGeneration(*F.Form) == Input && F.Menu.GetHandle() != Root);
			const auto CurrentId = F.Item.GetNativeCommandId();
			CHECK(CurrentId);
			NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, CurrentId, 0);
			CHECK(F.Calls == Expected + 1 && F.List.Attempts == Expected + 1 && F.Updates == Expected + 1);
			CHECK(!F.Openings && !F.App.GetLastException());
			const auto History = F.App.GetLastDeferredFailure();
			CHECK(History.has_value() == F.IncomingDeferred.has_value() && (!History || History->Exception == F.IncomingDeferred->Exception));
			if (!Failures)
				std::printf("MENU_PRESENTATION_INPUT nested=%d mode=%u retrieved_contract=1 fresh_execution=1 callbacks_exact=1\n", Nested, Mode);
		}
#endif
}

void MenuRawDelivery()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	using P = Detail::TFormTestAccess;
	for (unsigned Mode = 0; Mode < 13; ++Mode)
	{
		TFixture F;
		auto& Other = F.List.Add();
		Other.Caption = L"Other";
		unsigned OtherCalls = 0, UnrelatedCalls = 0;
		Other.GetOnExecute().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++OtherCalls;
			});
		auto& Unrelated = F.File.AddItem(TMenuItemKind::Command);
		Unrelated.Caption = L"Unrelated";
		Unrelated.GetOnClick().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++UnrelatedCalls;
			});
		auto& Popup = F.Form->Create<TContextMenu>();
		A::ReserveNativeIdentityTree(*F.Form, Popup);
		Popup.Rebuild();
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0), PopupRoot = Popup.GetHandle();
		const auto Id = F.Item.GetNativeCommandId(), UnrelatedId = Unrelated.GetNativeCommandId();
		const auto Epoch = A::ObservePending(*F.Form).Epoch;
		unsigned Replacements = 0;
		std::uint16_t ReplacementId = 0;
		const auto Claims = A::NativeIdentityCounts(*F.Form)[0];
		HMENU RestoredParent = Parent;
		const auto Change = [&]
		{
			if (Mode == 0)
				F.File.MoveItem(F.Item, 1);
			else if (Mode == 1)
				Popup.MoveItem(F.Item, 0);
			else if (Mode == 2 || Mode == 11)
			{
				F.File.Erase(F.Item);
				auto& Replacement = F.File.AddItem(TMenuItemKind::Command);
				Replacement.Caption = L"Replacement";
				Replacement.GetOnClick().BindRuntime(*F.Form,
					[&](TComponent&)
					{
						++Replacements;
					});
				ReplacementId = Replacement.GetNativeCommandId();
				CHECK(ReplacementId && ReplacementId != Id);
			}
			else if (Mode == 3)
			{
				F.Item.SetAction(TComponentRef<TAction>(Other));
				F.Item.SetAction(TComponentRef<TAction>(F.Action));
			}
			else if (Mode == 4)
			{
				F.File.Visible = false;
				std::printf("MENU_RAW_HIDDEN_PARENT phase=hidden root=%p/%p old_parent=%p old_live=%d rows=%d children=%zu claims=%llu/%llu%c", Root,
					F.Menu.GetHandle(), Parent, IsMenu(Parent), GetMenuItemCount(Root), F.File.GetItemCount(),
					static_cast<unsigned long long>(Claims), static_cast<unsigned long long>(A::NativeIdentityCounts(*F.Form)[0]), 10);
				CHECK(F.Menu.GetHandle() == Root && GetMenuItemCount(Root) == 0 && !IsMenu(Parent));
				CHECK(F.File.GetItemCount() == 2 && A::NativeIdentityCounts(*F.Form)[0] == Claims);
				F.File.Visible = true;
				RestoredParent = GetSubMenu(Root, 0);
				std::printf("MENU_RAW_HIDDEN_PARENT phase=shown root=%p/%p old_parent=%p current_parent=%p current_live=%d rows=%d ids=%u/%u,%u/%u%c",
					Root, F.Menu.GetHandle(), Parent, RestoredParent, IsMenu(RestoredParent), GetMenuItemCount(RestoredParent), Id,
					F.Item.GetNativeCommandId(), UnrelatedId, Unrelated.GetNativeCommandId(), 10);
				CHECK(RestoredParent && IsMenu(RestoredParent) && GetMenuItemCount(RestoredParent) == 2);
				CHECK(GetMenuItemID(RestoredParent, 0) == Id && GetMenuItemID(RestoredParent, 1) == UnrelatedId);
			}
			else if (Mode == 5)
			{
				F.Action.Enabled = false;
				F.Action.Enabled = true;
			}
			else if (Mode == 6)
				F.Menu.Rebuild();
			else if (Mode == 12)
			{
				auto& Spare = F.List.Add();
				Spare.SetShortcut(TShortcut{ 'J', true });
				F.List.Erase(Spare);
			}
		};
		if (Mode == 7)
			F.List.Before = [&](TActionId)
			{
				Popup.MoveItem(F.Item, 0);
				return true;
			};
		if (Mode == 8)
			F.List.Before = [&](TActionId)
			{
				F.File.Erase(F.Item);
				return true;
			};
		if (Mode == 9)
			F.Action.GetOnUpdate().BindRuntime(*F.Form,
				[&](TComponent&)
				{
					++F.Updates;
					F.Item.SetAction(TComponentRef<TAction>(Other));
				});
		if (Mode == 10)
			F.List.Before = [&](TActionId)
			{
				Other.SetShortcut(TShortcut{ 'J', true });
				return true;
			};
		bool Finished = false;
		F.Actor = [&](UINT Message)
		{
			if (Message == TFixture::Finish)
				Finished = true;
		};
		CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0));
		CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, UnrelatedId, 0));
		CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
		if (Mode == 0 || Mode == 11 || Mode == 12)
			Change();
		const bool Retrieved = Mode >= 1 && Mode <= 6;
		TMenuRetrievedProbe Probe(F.Form->GetHandle(), Retrieved ? std::function<void()>(Change) : std::function<void()>{});

		struct TRun
		{
			bool* Finished;
		} Run{ &Finished };

		P::WithPump(
			*F.Form,
			+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& Run = *static_cast<TRun*>(Data);
				int Quit = 0;
				unsigned Steps = 0;
				while (!*Run.Finished && Steps < 128)
				{
					CHECK(P::PumpStep(Form, Pump, Quit));
					++Steps;
				}
				CHECK(*Run.Finished && Steps < 128);
			},
			&Run);
		const auto HookFailure = Detail::TBarTestAccess::TakeRetrievedFailure();
		const unsigned Expected = (Mode == 0 || Mode == 1 || Mode == 7 || Mode == 10 || Mode == 12) ? 1u : 0u;
		const unsigned Attempts = Expected || Mode == 8 || Mode == 9 ? 1u : 0u;
		const unsigned Updates = Expected || Mode == 9 ? 1u : 0u;
		std::printf(
			"MENU_RAW_BOUNDARY mode=%u calls=%u/%u attempts=%u/%u updates=%u/%u unrelated=%u replacements=%u replacement_id=%u retired_id=%u epoch=%llu/%llu root=%p/%p popup=%p/%p hooks=%u/%u error=%u%c",
			Mode, F.Calls, Expected, F.List.Attempts, Attempts, F.Updates, Updates, UnrelatedCalls, Replacements, ReplacementId, Id, Epoch,
			A::ObservePending(*F.Form).Epoch, Root, F.Menu.GetHandle(), PopupRoot, Popup.GetHandle(), Probe.Calls, Retrieved ? 1u : 0u,
			static_cast<unsigned>(static_cast<bool>(HookFailure)), 10);
		CHECK(F.Calls == Expected && F.List.Attempts == Attempts && F.Updates == Updates && UnrelatedCalls == 1 && !OtherCalls && !Replacements);
		CHECK(Probe.Calls == (Retrieved ? 1u : 0u) && !HookFailure && !F.Openings && !F.App.GetLastException());
		CHECK(Popup.GetHandle() == PopupRoot && Unrelated.GetNativeCommandId() == UnrelatedId);
		if (Mode != 6)
			CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == RestoredParent && A::ObservePending(*F.Form).Epoch == Epoch);
		if (Mode == 4)
		{
			std::printf("MENU_RAW_HIDDEN_PARENT phase=completed old_parent=%p current_parent=%p current_live=%d rows=%d%c", Parent,
				GetSubMenu(Root, 0), IsMenu(RestoredParent), GetMenuItemCount(RestoredParent), 10);
			CHECK(IsMenu(RestoredParent) && GetMenuItemCount(RestoredParent) == 2 && GetMenuItemID(RestoredParent, 0) == Id &&
				GetMenuItemID(RestoredParent, 1) == UnrelatedId);
		}
		const auto After = F.App.GetLastDeferredFailure();
		CHECK(After.has_value() == F.IncomingDeferred.has_value() && (!After || After->Exception == F.IncomingDeferred->Exception));
		if (!Failures)
			std::printf(
				"MENU_RAW_DELIVERY mode=%u expected_item_only=1 unrelated_preserved=1 held_validation=1 callbacks_exact=1 quarantine=1%c", Mode, 10);
	}
#endif
}

void PreparedActionMenuClaims()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	using P = Detail::TFormTestAccess;
	for (unsigned Mode = 0; Mode < 4; ++Mode)
	{
		TFixture F;
		auto& Other = F.List.Add();
		Other.Caption = L"Other";
		auto& Popup = F.Form->Create<TContextMenu>();
		A::ReserveNativeIdentityTree(*F.Form, Popup);
		Popup.Rebuild();
		const auto Root = F.Menu.GetHandle(), PopupRoot = Popup.GetHandle();
		const auto Id = F.Item.GetNativeCommandId();
		const auto Caption = std::wstring(F.Action.GetCaption());
		auto Prepared = F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Prepared claim") } });
		CHECK(Prepared.IsCurrent());
		if (Mode == 0)
		{
			auto& Added = F.File.AddItem(TMenuItemKind::Command);
			CHECK(Prepared.IsCurrent());
			Added.SetAction(TComponentRef<TAction>(F.Action));
		}
		else if (Mode == 1)
			F.Item.SetAction({});
		else if (Mode == 2)
		{
			F.Item.SetAction(TComponentRef<TAction>(Other));
			F.Item.SetAction(TComponentRef<TAction>(F.Action));
		}
		else
			Popup.MoveItem(F.Item, 0);
		const bool Current = Prepared.IsCurrent();
		std::printf("PREPARED_MENU_LINK_CLAIM mode=%u current=%d expected=%d item=%llu owner=%llu action=%llu id=%u/%u root=%p/%p popup=%p/%p%c",
			Mode, Current, Mode == 3, F.Item.GetIdentity(), F.Item.GetOwner()->GetIdentity(), F.Item.GetAction().GetIdentity(), Id,
			F.Item.GetNativeCommandId(), Root, F.Menu.GetHandle(), PopupRoot, Popup.GetHandle(), 10);
		CHECK(Current == (Mode == 3));
		if (Mode == 3)
		{
			Prepared.Apply();
			CHECK(Prepared.WasPublished() && F.Action.GetCaption() == L"Prepared claim" && F.Item.GetOwner() == &Popup);
		}
		else
		{
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Prepared.Apply();
				}));
			CHECK(!Prepared.WasPublished() && F.Action.GetCaption() == Caption);
		}
		CHECK(F.Item.GetNativeCommandId() == Id && F.Menu.GetHandle() == Root && Popup.GetHandle() == PopupRoot);
		CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
		const auto History = F.App.GetLastDeferredFailure();
		CHECK(History.has_value() == F.IncomingDeferred.has_value() && (!History || History->Exception == F.IncomingDeferred->Exception));
	}
	{
		TFixture F;
		F.Action.Enabled = false;
		auto Prepared =
			F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Retire held input") } });
		F.Action.Enabled = true;
		CHECK(Prepared.IsCurrent());
		const auto Root = F.Menu.GetHandle();
		const auto Id = F.Item.GetNativeCommandId();
		bool Finished = false;
		F.Actor = [&](UINT Message)
		{
			if (Message == TFixture::Finish)
				Finished = true;
		};
		TMenuRetrievedProbe Probe(F.Form->GetHandle(),
			[&]
			{
				CHECK(F.Action.GetEnabled() && F.Item.GetNativeCommandId() == Id && Prepared.IsCurrent());
				Prepared.Apply();
				CHECK(Prepared.WasPublished());
			});
		CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0));
		CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
		P::WithPump(
			*F.Form,
			+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& Done = *static_cast<bool*>(Data);
				unsigned Steps = 0;
				int Quit = 0;
				while (!Done && Steps < 128)
				{
					CHECK(P::PumpStep(Form, Pump, Quit));
					++Steps;
				}
				CHECK(Done && Steps < 128);
			},
			&Finished);
		const auto Failure = Detail::TBarTestAccess::TakeRetrievedFailure();
		std::printf("PREPARED_MENU_HELD_INPUT hooks=%u error=%d published=%d calls=%u updates=%u attempts=%u id=%u/%u root=%p/%p%c", Probe.Calls,
			static_cast<bool>(Failure), Prepared.WasPublished(), F.Calls, F.Updates, F.List.Attempts, Id, F.Item.GetNativeCommandId(), Root,
			F.Menu.GetHandle(), 10);
		CHECK(Probe.Calls == 1 && !Failure && Prepared.WasPublished() && !F.Calls && !F.Updates && !F.List.Attempts);
		CHECK(F.Menu.GetHandle() == Root && F.Item.GetNativeCommandId() == Id && F.Action.GetEnabled());
		SendMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0);
		CHECK(F.Calls == 1 && F.Updates == 1 && F.List.Attempts == 1);
		CHECK(F.Action.GetCaption() == L"Retire held input" && !F.Openings && !F.App.GetLastException());
	}
	{
		TFixture F;
		A::AdvanceCommandRevision(*F.Form, UINT64_MAX - 3);
		const auto Caption = std::wstring(F.Action.GetCaption());
		auto Prepared =
			F.Action.StaticClass().PrepareEdit(F.Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"Refused capacity") } });
		CHECK(Prepared.IsCurrent());
		F.Action.Enabled = false;
		const auto Revision = A::ObservePending(*F.Form).Revision;
		std::printf("PREPARED_MENU_CAPACITY current=%d revision=%llu expected=%llu caption=[%ls] enabled=%d%c", Prepared.IsCurrent(), Revision,
			UINT64_MAX - 2, std::wstring(F.Action.GetCaption()).c_str(), F.Action.GetEnabled(), 10);
		CHECK(!Prepared.IsCurrent() && Revision == UINT64_MAX - 2 &&
			Throws<std::logic_error>(
				[&]
				{
					Prepared.Apply();
				}));
		CHECK(!Prepared.WasPublished() && F.Action.GetCaption() == Caption && !F.Action.GetEnabled() &&
			A::ObservePending(*F.Form).Revision == Revision);
		F.Form->Erase(F.Menu);
		F.Form->Erase(F.List);
		CHECK(A::ObservePending(*F.Form).Revision == UINT64_MAX);
		F.Form.reset();
	}
	if (!Failures)
		std::puts(
			"PREPARED_MENU_ACTION_CLAIMS independent_values=1 addition_stale=1 removal_stale=1 binding_aba_stale=1 same_binding_move_current=1 held_input_retired=1 fresh_input=1 capacity_rechecked=1 terminal_cleanup=1");
#endif
}

struct TMenuTargetProbe
{
	TFixture& Fixture;
	HWND Child;
	std::uint16_t Id;
	bool Nested, Entered = false, InnerFinished = false;
	unsigned ChildDeliveries = 0, FormDeliveries = 0;
	std::vector<unsigned> Order;
	static constexpr UINT InnerFinish = WM_APP + 212;

	TMenuTargetProbe(TFixture& F, HWND H, bool N)
		: Fixture(F)
		, Child(H)
		, Id(F.Item.GetNativeCommandId())
		, Nested(N)
	{
		CHECK(SetWindowSubclass(Child, Observe, 0xDCD2, reinterpret_cast<DWORD_PTR>(this)));
		CHECK(SetWindowSubclass(F.Form->GetHandle(), Observe, 0xDCD2, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TMenuTargetProbe()
	{
		CHECK(RemoveWindowSubclass(Child, Observe, 0xDCD2));
		CHECK(RemoveWindowSubclass(Fixture.Form->GetHandle(), Observe, 0xDCD2));
	}

	void Boundary(const char* Stage) const
	{
		std::printf(
			"MENU_NESTED_BOUNDARY stage=%s child=%p form=%p id=%u enabled=%d revision=%llu child_deliveries=%u form_deliveries=%u attempts=%u executions=%u%c",
			Stage, Child, Fixture.Form->GetHandle(), Id, Fixture.Action.GetEnabled(),
			Detail::TCommandTestAccess::ObservePending(*Fixture.Form).Revision, ChildDeliveries, FormDeliveries, Fixture.List.Attempts, Fixture.Calls,
			10);
	}

	static LRESULT CALLBACK Observe(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Probe = *reinterpret_cast<TMenuTargetProbe*>(Data);
		auto& F = Probe.Fixture;
		if (M == InnerFinish)
		{
			Probe.Order.push_back(6);
			Probe.InnerFinished = true;
			return 0;
		}
		if (M == WM_COMMAND && W == Probe.Id && !L)
		{
			if (H == Probe.Child)
			{
				++Probe.ChildDeliveries;
				Probe.Order.push_back(Probe.Nested ? 2u : 1u);
				if (Probe.Nested)
				{
					Probe.Boundary("before-meaning");
					F.Action.Enabled = false;
					F.Action.Enabled = true;
					Probe.Boundary("after-meaning");
					SendMessageW(F.Form->GetHandle(), WM_COMMAND, Probe.Id, 0);
					Probe.Boundary("after-fresh-send");
					Probe.Order.push_back(5);
				}
			}
			else
			{
				++Probe.FormDeliveries;
				if (Probe.Nested && !Probe.Entered)
				{
					Probe.Entered = true;
					Probe.Order.push_back(1);
					Probe.Boundary("outer-entry");
					Detail::TFormTestAccess::WithPump(
						*F.Form,
						+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
						{
							auto& Inner = *static_cast<TMenuTargetProbe*>(Data);
							int Quit = 0;
							unsigned Steps = 0;
							while (!Inner.InnerFinished && Steps < 16)
							{
								CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
								++Steps;
							}
							CHECK(Inner.InnerFinished && Steps < 16);
						},
						&Probe);
					Probe.Boundary("outer-resume");
					Probe.Order.push_back(7);
				}
				else
					Probe.Order.push_back(Probe.Nested ? 3u : 2u);
			}
		}
		return DefSubclassProc(H, M, W, L);
	}
};

void MenuCommandTargets()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		TFixture F;
		auto& Canvas = F.Form->Create<TDesignSurface>();
		Canvas.Parent = F.Form.get();
		Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 100 }, 300, 200 });
		Canvas.Realize();
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
		Canvas.Attach(*Root);
		Canvas.RefreshView();
		TMenuTargetProbe Probe(F, Canvas.GetHandle(), Mode == 1);
		F.Action.GetOnExecute().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++F.Calls;
				Probe.Order.push_back(Mode ? 4u : 3u);
			});
		bool Finished = false;
		F.Actor = [&](UINT Message)
		{
			if (Message == TFixture::Finish)
				Finished = true;
		};
		if (Mode)
			CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, Probe.Id, 0));
		CHECK(PostMessageW(Canvas.GetHandle(), WM_COMMAND, Probe.Id, 0));
		if (!Mode)
			CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, Probe.Id, 0));
		else
			CHECK(PostMessageW(F.Form->GetHandle(), TMenuTargetProbe::InnerFinish, 0, 0));
		CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Finish, 0, 0));
		Detail::TFormTestAccess::WithPump(
			*F.Form,
			+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& Done = *static_cast<bool*>(Data);
				int Quit = 0;
				unsigned Steps = 0;
				while (!Done && Steps < 16)
				{
					CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
					++Steps;
				}
				CHECK(Done && Steps < 16);
			},
			&Finished);
		const auto Expected = Mode ? std::vector<unsigned>{ 1, 2, 3, 4, 5, 6, 7 } : std::vector<unsigned>{ 1, 2, 3 };
		std::printf(
			"MENU_COMMAND_TARGET_OPERANDS mode=%u child=%p form=%p id=%u child_deliveries=%u/1 form_deliveries=%u/%u attempts=%u/1 executions=%u/1 updates=%u/1 order=",
			Mode, Canvas.GetHandle(), F.Form->GetHandle(), Probe.Id, Probe.ChildDeliveries, Probe.FormDeliveries, Mode ? 2u : 1u, F.List.Attempts,
			F.Calls, F.Updates);
		for (const auto Stage : Probe.Order)
			std::printf("%u,", Stage);
		std::putchar(10);
		CHECK(Probe.ChildDeliveries == 1 && Probe.FormDeliveries == (Mode ? 2u : 1u) && Probe.Order == Expected);
		CHECK(F.List.Attempts == 1 && F.Calls == 1 && F.Updates == 1 && !F.Openings && !F.App.GetLastException());
		if (!Failures)
			std::printf(
				"MENU_COMMAND_TARGETS mode=%u child_native_delivery=1 form_execution=1 exact_destination=1 nested_frame_preserved=1 order_exact=1%c",
				Mode, 10);
	}
#endif
}

void ObserveCommandQueueDrain(TUiContext& Ui);

struct TMenuDialogDrainProbe
{
	TFixture& Fixture;
	std::uint16_t RemovedId, DuringId = 0;
	bool Entered = false;

	explicit TMenuDialogDrainProbe(TFixture& F)
		: Fixture(F)
		, RemovedId(F.Item.GetNativeCommandId())
	{
		CHECK(SetWindowSubclass(F.Form->GetHandle(), Observe, 0xDCD3, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TMenuDialogDrainProbe()
	{
		CHECK(RemoveWindowSubclass(Fixture.Form->GetHandle(), Observe, 0xDCD3));
	}

	static LRESULT CALLBACK Observe(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Probe = *reinterpret_cast<TMenuDialogDrainProbe*>(Data);
		auto& F = Probe.Fixture;
		if (M == WM_COMMAND && W == Probe.RemovedId && !L && !Probe.Entered)
		{
			Probe.Entered = true;
			F.File.Erase(F.Item);
			ObserveCommandQueueDrain(F.Ui);
			auto& Replacement = F.File.AddItem(TMenuItemKind::Command);
			Replacement.Caption = L"Inside dialog dispatch";
			Probe.DuringId = Replacement.GetNativeCommandId();
			std::printf("MENU_DIALOG_DRAIN_BOUNDARY removed_id=%u inside_id=%u calls=%u attempts=%u%c", Probe.RemovedId, Probe.DuringId, F.Calls,
				F.List.Attempts, 10);
			CHECK(Probe.DuringId && Probe.DuringId != Probe.RemovedId);
		}
		return DefSubclassProc(H, M, W, L);
	}
};

void MenuDispatchDrain()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	TFixture F;
	ObserveCommandQueueDrain(F.Ui);
	TMenuDialogDrainProbe Probe(F);
	CHECK(PostMessageW(F.Form->GetHandle(), WM_COMMAND, Probe.RemovedId, 0));
	Detail::TFormTestAccess::WithPump(
		*F.Form,
		+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& Observer = *static_cast<TMenuDialogDrainProbe*>(Data);
			int Quit = 0;
			unsigned Steps = 0;
			while (!Observer.Entered && Steps < 128)
			{
				CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
				++Steps;
			}
			CHECK(Observer.Entered && Steps < 128);
		},
		&Probe);
	CHECK(!F.Calls && !F.List.Attempts && Probe.DuringId != Probe.RemovedId);
	ObserveCommandQueueDrain(F.Ui);
	auto& Reused = F.File.AddItem(TMenuItemKind::Command);
	Reused.Caption = L"After dialog dispatch";
	const auto ReusedId = Reused.GetNativeCommandId();
	std::printf("MENU_DIALOG_DRAIN_RESULT removed_id=%u inside_id=%u after_id=%u calls=%u attempts=%u%c", Probe.RemovedId, Probe.DuringId, ReusedId,
		F.Calls, F.List.Attempts, 10);
	CHECK(ReusedId == Probe.RemovedId && !F.Calls && !F.List.Attempts && !F.Openings && !F.App.GetLastException());
	if (!Failures)
		std::puts("MENU_DIALOG_DRAIN real_nested_empty=1 native_call_holds=1 reuse_after_return=1 no_synthetic_sequence=1 executions=0");
#endif
}

void MenuInstalledMnemonics()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Action = F.List.Add();
	Action.Caption = L"&Retained";
	auto& Item = F.Menu.AddItem(TMenuItemKind::Command);
	Item.Caption = L"&Dormant";
	Item.SetAction(TComponentRef<TAction>(Action));
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = Item.GetNativeCommandId();
	CHECK(A::InstalledMenuMnemonic(*F.Form, L'r') && A::InstalledMenuMnemonic(*F.Form, L'f') && !A::InstalledMenuMnemonic(*F.Form, L'd'));
	auto Removed = F.List.Extract(Action);
	const auto ActionIdentity = Action.GetIdentity();
	std::printf("MENU_MNEMONIC_GETTERS phase=extracted live=%d identity=%llu/%llu list=%llu caption=[%ls] action_caption=[%ls] enabled=%d%c",
		static_cast<bool>(Item.GetAction()), Item.GetAction().GetIdentity(), ActionIdentity, Action.GetActionList().GetIdentity(),
		std::wstring(Item.GetCaption()).c_str(), std::wstring(Action.GetCaption()).c_str(), Item.GetEnabled(), 10);
	CHECK(Item.GetAction().Get() == &Action && Item.GetAction().GetIdentity() == ActionIdentity && !Action.GetActionList() &&
		Item.GetCaption() == Action.GetCaption() && !Item.GetEnabled());
	MENUITEMINFOW Native{ sizeof(Native) };
	Native.fMask = MIIM_STATE;
	CHECK(GetMenuItemInfoW(Root, 1, TRUE, &Native));
	CHECK((Native.fState & MFS_DISABLED) && A::InstalledMenuMnemonic(*F.Form, L'r') && !A::InstalledMenuMnemonic(*F.Form, L'd'));
	const auto Count = A::Counts();
	Item.Visible = false;
	CHECK(!A::InstalledMenuMnemonic(*F.Form, L'r') && A::InstalledMenuMnemonic(*F.Form, L'f') && GetMenuItemCount(Root) == 1);
	Item.Visible = true;
	Action.Caption = L"&New detached";
	CHECK(A::InstalledMenuMnemonic(*F.Form, L'r') && !A::InstalledMenuMnemonic(*F.Form, L'n') && !A::InstalledMenuMnemonic(*F.Form, L'd'));
	Removed.reset();
	const bool CaptionRefused = Throws<std::logic_error>(
		[&]
		{
			Item.GetCaption();
		});
	std::printf("MENU_MNEMONIC_GETTERS phase=destroyed live=%d identity=%llu/%llu caption_refused=%d enabled=%d checked=%d retained=%d%c",
		static_cast<bool>(Item.GetAction()), Item.GetAction().GetIdentity(), ActionIdentity, CaptionRefused, Item.GetEnabled(), Item.GetChecked(),
		A::InstalledMenuMnemonic(*F.Form, L'r'), 10);
	CHECK(!Item.GetAction() && Item.GetAction().GetIdentity() == ActionIdentity && CaptionRefused && !Item.GetEnabled() && !Item.GetChecked());
	CHECK(A::InstalledMenuMnemonic(*F.Form, L'r') && !A::InstalledMenuMnemonic(*F.Form, L'd'));
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && Item.GetNativeCommandId() == Id && GetMenuItemCount(Root) == 2);
	CHECK(A::Counts().MenusCreated == Count.MenusCreated && A::Counts().MenusDestroyed == Count.MenusDestroyed && !F.Calls && !F.List.Attempts &&
		!F.Openings && !F.App.GetLastException());
	std::printf("MENU_MNEMONIC_OPERANDS root=%p/%p parent=%p/%p id=%u/%u retired_disabled=%d retained=%d dormant=%d detached=%d%c", Root,
		F.Menu.GetHandle(), Parent, GetSubMenu(Root, 0), Id, Item.GetNativeCommandId(), (Native.fState & MFS_DISABLED) != 0,
		A::InstalledMenuMnemonic(*F.Form, L'r'), A::InstalledMenuMnemonic(*F.Form, L'd'), A::InstalledMenuMnemonic(*F.Form, L'n'), 10);
	if (!Failures)
		std::puts(
			"MENU_INSTALLED_MNEMONICS visible_rows_only=1 expired_caption_retained=1 dormant_quiet=1 strict_getters_kept=1 native_handles_preserved=1 executions=0");
#endif
}

void MenuDesignRetiredPresentation()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	TFixture F;
	auto& Canvas = F.Form->Create<TDesignSurface>();
	Canvas.Parent = F.Form.get();
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 10, 100 }, 400, 220 });
	Canvas.Realize();
	auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	auto& List = Root->Create<TActionList>();
	auto& Action = List.Add();
	Action.Caption = L"&Displayed menu";
	Action.Checked = true;
	auto& Menu = Root->Create<TMainMenu>();
	auto& Item = Menu.AddItem(TMenuItemKind::Command);
	Item.Caption = L"Dormant caption deliberately much longer";
	Item.SetAction(TComponentRef<TAction>(Action));
	Root->SetActionList(TComponentRef<TActionList>(List));
	Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	unsigned Calls = 0;
	Action.GetOnExecute().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Item.GetOnClick().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Menu.GetOnOpening().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Canvas.Attach(*Root);
	Canvas.RefreshView();
	const auto Before = Detail::TDesignTestAccess::MenuCell(Canvas, Item);
	const auto Identity = Action.GetIdentity();
	auto Removed = List.Extract(Action);
	Action.Caption = L"Detached caption has a different width";
	Removed.reset();
	CHECK(!Item.GetAction() && Item.GetAction().GetIdentity() == Identity &&
		Throws<std::logic_error>(
			[&]
			{
				Item.GetCaption();
			}));
	Canvas.RefreshView();
	const auto After = Detail::TDesignTestAccess::MenuCell(Canvas, Item);
	std::printf("MENU_DESIGN_RETIREMENT before=%ld,%ld,%ld,%ld after=%ld,%ld,%ld,%ld live=%d identity=%llu/%llu active=%d callbacks=%u%c",
		Before.left, Before.top, Before.right, Before.bottom, After.left, After.top, After.right, After.bottom, static_cast<bool>(Item.GetAction()),
		Item.GetAction().GetIdentity(), Identity, Canvas.IsViewActive(), Calls, 10);
	CHECK(EqualRect(&Before, &After) && Canvas.IsViewActive() && !Menu.GetHandle() && !Item.GetNativeCommandId() && !Calls &&
		!F.App.GetLastException());
	Item.Visible = false;
	Canvas.RefreshView();
	CHECK(Detail::TDesignTestAccess::MenuGeometry(Canvas).BarCells == 0);
	Item.Visible = true;
	Canvas.RefreshView();
	const auto Shown = Detail::TDesignTestAccess::MenuCell(Canvas, Item);
	CHECK(EqualRect(&Before, &Shown));
	if (!Failures)
		std::puts(
			"MENU_DESIGN_RETIRED_PRESENTATION shared_owner=1 retained_width=1 expired_action=1 hide_show=1 strict_caption=1 callbacks=0 native_menu=0");
#endif
}

class TMenuPreviewSurface final : public TDesignSurface
{
public:
	explicit TMenuPreviewSurface(TConstructionKey Key)
		: TDesignSurface(Key)
	{
	}

	using TDesignSurface::CaptureMenuPreview;
	using TDesignSurface::RestoreMenuPreview;
};

void MenuPreviewBookmarks()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	TFixture F;
	auto& Canvas = F.Form->Create<TMenuPreviewSurface>();
	Canvas.Parent = F.Form.get();
	Canvas.SetGeometry(TChildGeometry{ { 10, 100 }, 400, 260 });
	Canvas.Realize();
	const auto NativeWorkBefore = Detail::TCommandTestAccess::MenuStructureWorkCounts();
	auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	auto& Main = Root->Create<TMainMenu>();
	Root->SetMainMenu(TComponentRef<TMainMenu>(Main));
	auto& Top = Main.AddItem(TMenuItemKind::Submenu);
	Top.Caption = L"Top";
	auto& Sub = Top.AddItem(TMenuItemKind::Submenu);
	Sub.Caption = L"Sub";
	auto& Leaf = Sub.AddItem(TMenuItemKind::Command);
	Leaf.Caption = L"Leaf";
	auto& Other = Main.AddItem(TMenuItemKind::Submenu);
	Other.Caption = L"Other";
	Other.AddItem(TMenuItemKind::Command).Caption = L"Other leaf";
	auto& Popup = Root->Create<TContextMenu>();
	auto& PopupSub = Popup.AddItem(TMenuItemKind::Submenu);
	auto& PopupLeaf = PopupSub.AddItem(TMenuItemKind::Command);
	PopupLeaf.Caption = L"Popup leaf";
	unsigned Calls = 0;
	Main.GetOnOpening().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Leaf.GetOnClick().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Popup.GetOnOpening().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Canvas.Attach(*Root);
	Canvas.RefreshView();
	TDesignMenuPreviewState Intent{ TComponentRef<TComponent>(Main),
		{ TComponentRef<TMenuItem>(Top), TComponentRef<TMenuItem>(Sub), TComponentRef<TMenuItem>(Leaf) }, TComponentRef<TMenuItem>(Leaf), false, {} };
	const auto Inspect = [&](const char* Stage, std::size_t Panels, std::size_t Path)
	{
		const auto NativeWorkAfter = Detail::TCommandTestAccess::MenuStructureWorkCounts();
		CHECK(NativeWorkAfter.NativePayloadCreated == NativeWorkBefore.NativePayloadCreated &&
			NativeWorkAfter.BranchPreparation == NativeWorkBefore.BranchPreparation &&
			NativeWorkAfter.EditPreparation == NativeWorkBefore.EditPreparation);
		const auto State = Canvas.CaptureMenuPreview();
		const auto Geometry = Detail::TDesignTestAccess::MenuGeometry(Canvas);
		std::printf("MENU_PREVIEW_BOOKMARK stage=%s panels=%zu/%zu path=%zu/%zu active=%d callbacks=%u\n", Stage, Geometry.Panels, Panels,
			State.Path.size(), Path, Canvas.IsViewActive(), Calls);
		CHECK(Canvas.IsViewActive() && Geometry.Panels == Panels && State.Path.size() == Path && !Calls && !Main.GetHandle() && !Popup.GetHandle() &&
			!F.App.GetLastException());
	};
	Canvas.RestoreMenuPreview(Intent);
	Inspect("restore", 2, 3);
	Canvas.RefreshView();
	Canvas.RefreshView();
	Inspect("repeated-refresh", 2, 3);
	Leaf.Visible = false;
	Canvas.RefreshView();
	Inspect("hidden-leaf", 1, 3);
	Leaf.Visible = true;
	Canvas.RefreshView();
	Inspect("shown-leaf", 2, 3);
	Sub.Visible = false;
	Canvas.RefreshView();
	Inspect("hidden-ancestor", 0, 3);
	Sub.Visible = true;
	Canvas.RefreshView();
	Inspect("shown-ancestor", 2, 3);
	const auto Generation = Canvas.GetViewGeneration();
	auto Malformed = Intent;
	Malformed.Path[1] = TComponentRef<TMenuItem>(Other);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Canvas.RestoreMenuPreview(Malformed);
		}));
	Inspect("wrong-path-refused", 2, 3);
	auto Foreign = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	auto& ForeignPopup = Foreign->Create<TContextMenu>();
	Malformed = {};
	Malformed.Source = TComponentRef<TComponent>(ForeignPopup);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Canvas.RestoreMenuPreview(Malformed);
		}));
	CHECK(Canvas.GetViewGeneration() == Generation);
	Inspect("foreign-source-refused", 2, 3);
	auto& ForeignItem = ForeignPopup.AddItem(TMenuItemKind::Command);
	auto& Retired = Top.AddItem(TMenuItemKind::Submenu);
	const TComponentRef<TMenuItem> Dead(Retired);
	Top.Erase(Retired);
	Malformed = Intent;
	Malformed.Path = { TComponentRef<TMenuItem>(Top), Dead, TComponentRef<TMenuItem>(ForeignItem) };
	Malformed.Selected = TComponentRef<TMenuItem>(ForeignItem);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Canvas.RestoreMenuPreview(Malformed);
		}));
	CHECK(Canvas.GetViewGeneration() == Generation);
	Inspect("foreign-after-expired-refused", 2, 3);
	Top.Visible = false;
	Canvas.RefreshView();
	Inspect("hidden-request", 0, 3);
	RECT View{};
	CHECK(GetClientRect(Canvas.GetHandle(), &View));
	NativeSendMessage(Canvas.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(View.right - 1, View.bottom - 1));
	Top.Visible = true;
	Canvas.RefreshView();
	Inspect("outside-cleared-hidden-request", 0, 0);
	Canvas.RestoreMenuPreview(Intent);
	auto Collapsed = Intent;
	Collapsed.Path.pop_back();
	Collapsed.Selected = TComponentRef<TMenuItem>(Sub);
	Collapsed.ExpandSelected = false;
	Canvas.RestoreMenuPreview(Collapsed);
	Canvas.RefreshView();
	Inspect("collapsed-submenu", 1, 2);
	Collapsed.ExpandSelected = true;
	Canvas.RestoreMenuPreview(Collapsed);
	Canvas.RefreshView();
	Inspect("expanded-submenu", 2, 2);
	Canvas.RestoreMenuPreview(Intent);
	Other.MoveItem(Sub, 0);
	Canvas.RefreshView();
	Inspect("reparented-ancestor", 0, 1);
	CHECK(Canvas.CaptureMenuPreview().Path.front().Get() == &Top);
	Top.MoveItem(Sub, 0);
	Canvas.RefreshView();
	Inspect("reparent-undo-stays-clipped", 1, 1);
	Canvas.RestoreMenuPreview(Intent);
	Sub.Erase(Leaf);
	Sub.SetKind(TMenuItemKind::Command);
	Canvas.RefreshView();
	Inspect("changed-kind", 1, 1);
	Canvas.RestoreMenuPreview({});
	Canvas.RefreshView();
	Inspect("closed", 0, 0);
	Canvas.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 30, 40 }, TComponentRef<TMenuItem>(PopupLeaf));
	Canvas.RefreshView();
	Inspect("popup-refresh", 2, 2);
	CHECK(Canvas.CaptureMenuPreview().PopupPosition.X == 30 && Canvas.CaptureMenuPreview().PopupPosition.Y == 40);
	PopupSub.Visible = false;
	Canvas.RefreshView();
	Inspect("empty-popup", 0, 0);
	CHECK(!Canvas.GetOpenContextMenu());
	PopupSub.Visible = true;
	Canvas.RefreshView();
	Inspect("empty-undo-closed", 0, 0);
	Root->SetMainMenu({});
	Canvas.RefreshView();
	Inspect("source-detached", 0, 0);
	if (!Failures)
		std::puts(
			"MENU_PREVIEW_BOOKMARKS direct_refresh=1 hidden_intent=1 ancestor_reparent=1 kind_change=1 closed=1 malformed_refused=1 popup_position=1 callbacks=0 native_menu=0");
#endif
}
