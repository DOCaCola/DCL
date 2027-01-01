void SplitterQueuedRetirement()
{
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		TSplitterFixture F(TConstructionMode::Runtime(), TAlign::Left);
		auto& S = *F.Split;
		const TComponentRef<TObservedSplitter> Ref(S);
		auto& Sibling = F.Root->Create<TTextEdit>();
		Sibling.Parent = F.Root.get();
		Sibling.SetGeometry(Dcl::TChildGeometry{ { 10, 300 }, 100, 24 });
		Sibling.Realize();
		const auto Before = F.Edge->GetGeometry();
		bool Retired = false;
		unsigned SiblingChanges = 0;
		Sibling.GetOnEditChange().BindRuntime(*F.Root,
			[&](TComponent&)
			{
				++SiblingChanges;
			});
		CustomRetrieval = [&]
		{
			if (Retired)
				return;
			Retired = true;
			if (Kind == 0)
				S.SetPanes({}, {});
			if (Kind == 1)
				S.RecreateHandle();
			if (Kind == 2)
			{
				F.Root->Erase(S);
				F.Split = nullptr;
			}
		};
		Detail::TWidgetTestAccess::AfterRetrieve(RetrievedCustom);

		struct TReset
		{
			~TReset()
			{
				Detail::TWidgetTestAccess::AfterRetrieve(nullptr);
				CustomRetrieval = {};
			}
		} Reset;

		CHECK(PostMessageW(S.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0));
		CHECK(PostMessageW(Sibling.GetHandle(), WM_CHAR, L'x', 0));
		CHECK(PostMessageW(F.Root->GetHandle(), WM_CLOSE, 0, 0));
		CHECK(F.App.Run(*F.Root) == 0 && Retired && SiblingChanges == 1 && F.Edge->GetGeometry() == Before && !F.Moved && !F.App.GetLastException());
		CHECK(Kind == 2 ? !Ref : Ref && !Ref.Get()->Begins && !Ref.Get()->Applies && !Ref.Get()->GetIsResizing());
		std::printf("7M_QUEUED_RETIREMENT family=%u retrieved_source_retired=1 sibling_delivered=1 no_stale_hooks_event_commit=1 hidden=1\n", Kind);
	}
}

void SplitterStorageResources()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		std::weak_ptr<const void> State;
		std::vector<HWND> Handles;
		const auto Cycle = [&]
		{
			{
				TSplitterFixture F(Mode, TAlign::Left);
				auto& S = *F.Split;
				State = Detail::TLayoutTestAccess::SplitterStorage(S);
				CHECK(!State.expired());
				for (auto* C : std::array<TWinControl*, 5>{ F.Root.get(), F.Parent, F.Edge, F.Split, F.Client })
					Handles.push_back(C->GetHandle());
				const auto Configured = F.Edge->GetGeometry();
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
				{
					NativeSendMessage(S.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
					NativeSendMessage(S.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(22, 20));
					CHECK(S.GetIsResizing());
					const auto Ghost = Detail::TLayoutTestAccess::Observe(S).Ghost;
					CHECK(Ghost && GetParent(Ghost) == F.Parent->GetHandle());
					Handles.push_back(Ghost);
					{
						RECT Bounds{};
						CHECK(GetClientRect(Ghost, &Bounds));
						TImageBitmap Image(Bounds.right, Bounds.bottom);
						const auto Saved = SaveDC(Image.Dc);
						CHECK(Saved);
						NativeSendMessage(Ghost, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
						CHECK(GetPixel(Image.Dc, 0, Image.Height / 2) == GetSysColor(COLOR_HIGHLIGHT));
						CHECK(RestoreDC(Image.Dc, Saved));
					}
					S.CancelResize();
					CHECK(!S.GetIsResizing() && GetCapture() != S.GetHandle() && !IsWindowVisible(Ghost));
					const bool LocallyHidden = (GetWindowLongPtrW(Ghost, GWL_STYLE) & WS_VISIBLE) == 0;
					std::printf("7M_GHOST_CANCEL_LOCAL root_visible=%u effective_visible=%u local_visible=%u active=%u\n",
						IsWindowVisible(F.Root->GetHandle()) != FALSE, IsWindowVisible(Ghost) != FALSE, !LocallyHidden, S.GetIsResizing());
					CHECK(LocallyHidden);
					if (!LocallyHidden)
						throw TScenarioFailure{};
					NativeSendMessage(S.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
					CHECK(S.GetIsResizing());
					F.Root->RecreateHandle();
					CHECK(!S.GetIsResizing() && !IsWindow(Ghost) && !Detail::TLayoutTestAccess::Observe(S).Ghost);
				}
				else
				{
					F.Surface->RefreshView();
					CHECK(!S.GetIsResizing() && !Detail::TLayoutTestAccess::Observe(S).Ghost);
				}
				CHECK(!State.expired() && F.Edge->GetGeometry() == Configured && !F.Moved && GetParent(S.GetHandle()) == F.Parent->GetHandle());
				for (auto* C : std::array<TWinControl*, 5>{ F.Root.get(), F.Parent, F.Edge, F.Split, F.Client })
					Handles.push_back(C->GetHandle());
				if (F.Surface)
					F.Surface->Detach();
				else
					F.Root->ReleaseHandle();
				CHECK(!State.expired());
				for (const auto W : Handles)
					CHECK(!IsWindow(W));
				Handles.clear();
			}
			CHECK(State.expired() && !GetCapture());
		};
		Cycle();
		const auto Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
		for (unsigned I = 0; I < 4; ++I)
		{
			Cycle();
			CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == Gdi && GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) == User);
		}
	}
	std::printf(
		"7M_SPLITTER_RESOURCES state_retained_recreate_detach=1 state_expires_disposal=1 ghost_hwnd_retired=1 borrowed_print=1 paired_gdi_user_cycles=8 hidden=1\n");
}
