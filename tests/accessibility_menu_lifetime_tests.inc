struct TMenuAnnotationTrace
{
	using A = Detail::TCommandTestAccess;
	std::array<A::TAnnotationObservation, 512> Events{};
	std::size_t Count = 0;
	bool Overflow = false;
	A::TAnnotationObserver Previous;
	inline static TMenuAnnotationTrace* Active = nullptr;

	TMenuAnnotationTrace()
		: Previous(A::ObserveAnnotations(Observe))
	{
		Active = this;
	}

	~TMenuAnnotationTrace()
	{
		A::ObserveAnnotations(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TAnnotationObservation& Event) noexcept
	{
		auto& S = *Active;
		if (S.Count == S.Events.size())
		{
			S.Overflow = true;
			return;
		}
		S.Events[S.Count++] = Event;
	}

	void CheckCleanup(HMENU Root, HMENU Child)
	{
		unsigned RootBefore = 0, RootAfter = 0, ChildBefore = 0, ChildAfter = 0;
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto& E = Events[I];
			std::printf("MENU_ANNOTATION_LIFETIME event=%s menu=%p child=%lu mask=%u hr=%08lx live=%d\n", E.Event, E.Menu, E.Child, E.Mask,
				static_cast<unsigned long>(E.Result), E.Live);
			CHECK(E.Live && SUCCEEDED(E.Result));
			if (std::string_view(E.Event) == "cleanup-clear-before")
			{
				if (E.Menu == Root)
					++RootBefore;
				if (E.Menu == Child)
					++ChildBefore;
			}
			if (std::string_view(E.Event) == "cleanup-clear-after")
			{
				if (E.Menu == Root)
					++RootAfter;
				if (E.Menu == Child)
					++ChildAfter;
			}
		}
		CHECK(!Overflow && RootBefore && RootBefore == RootAfter && ChildBefore && ChildBefore == ChildAfter);
	}
};

void AccessibilityMenuLazyServices()
{
	using A = Detail::TCommandTestAccess;

	struct TMenuLazyTag
	{
	};

	TNativeFixtureLease<TMenuLazyTag> F;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Root->Visible = false;
		auto& Menu = Root->Create<TMainMenu>();
		Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		Item.Caption = L"Plain";
		const auto Before = A::AnnotationCounts();
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Unrealized" });
		Item.SetAccessibleName(TAutomaticAccessibleText{});
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated && !Menu.GetHandle());
		{
			TToolbarAccessibleBoundary Boundary("menu-lazy-realize");
			Root->Realize();
		}
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated);
		Item.SetAccessibleDescription(TExplicitAccessibleText{ L"First annotation" });
		const bool Runtime = Mode.GetCreationMode() == TCreationMode::Runtime;
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated + (Runtime ? 1 : 0));
		if (Runtime)
		{
			auto V = ReadAccessibleMenu(*Root);
			CHECK(MenuAnnotationReadback(V, 0,
				[&](const auto& Observed)
				{
					return V.size() == 1 && Observed.Description == L"First annotation";
				}));
			const auto Native = Menu.GetHandle();
			const auto Stamp = A::ObservePending(*Root);
			const auto Counts = A::AnnotationCounts();
			Item.SetAccessibleDescription(TExplicitAccessibleText{ L"First annotation" });
			const auto Same = A::ObservePending(*Root);
			CHECK(Menu.GetHandle() == Native && Stamp.Epoch == Same.Epoch && Stamp.Revision == Same.Revision && Stamp.Pending == Same.Pending);
			CHECK(A::AnnotationCounts().Sets == Counts.Sets);
			Item.SetAccessibleDescription(TAutomaticAccessibleText{});
			V = ReadAccessibleMenu(*Root);
			CHECK(MenuAnnotationReadback(V, 0,
				[&](const auto& Observed)
				{
					return Observed.Description.empty() && Observed.LegacyDescription.empty() && Menu.GetHandle() == Native;
				}));
		}
		else
		{
			Menu.Rebuild();
			CHECK(!Menu.GetHandle() && A::AnnotationCounts().ServicesCreated == Before.ServicesCreated);
		}
	}
	for (unsigned Need = 0; Need < 2; ++Need)
	{
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui()));
		Root->Visible = false;
		auto& Menu = Root->Create<TMainMenu>();
		Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Actions = Root->Create<TActionList>();
		Root->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"Shortcut";
		Action.SetShortcut(TShortcut{ 'L', true });
		auto& Item = Menu.AddItem(Need ? TMenuItemKind::Separator : TMenuItemKind::Command);
		if (!Need)
			Item.SetAction(TComponentRef<TAction>(Action));
		const auto Before = A::AnnotationCounts();
		Root->Realize();
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated + 1);
		const auto V = ReadAccessibleMenu(*Root);
		CHECK(V.size() == 1);
		if (Need)
			CHECK(MenuAnnotationReadback(V, 0,
				[&](const auto& Observed)
				{
					return Observed.Role == ROLE_SYSTEM_SEPARATOR && Observed.Type == UIA_SeparatorControlTypeId;
				}));
		else
			CHECK(MenuAnnotationReadback(V, 0,
				[&](const auto& Observed)
				{
					return Observed.Name == L"Shortcut" && Observed.Accelerator == L"Ctrl+L";
				}));
	}
	{
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui()));
		Root->Visible = false;
		auto& Menu = Root->Create<TMainMenu>();
		Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Heading = Menu.AddItem(TMenuItemKind::Submenu);
		Heading.Caption = L"Heading";
		Heading.SetAccessibleName(TExplicitAccessibleText{ L"Stored heading" });
		Heading.SetAccessibleDescription(TExplicitAccessibleText{ L"Stored description" });
		Heading.SetAccessibleRole(TAccessibleRole::Button);
		Heading.AddItem(TMenuItemKind::Command).Caption = L"Plain descendant";
		const auto Before = A::AnnotationCounts();
		Root->Realize();
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated && A::AnnotationCounts().Sets == Before.Sets);
		const auto V = ReadAccessibleMenu(*Root);
		CHECK(MenuAnnotationReadback(V, 0,
			[&](const auto& Observed)
			{
				return V.size() == 1 && Observed.Name == L"Heading" && Observed.Role == ROLE_SYSTEM_MENUITEM && Observed.Description.empty();
			}));
		Heading.SetAccessibleName(TExplicitAccessibleText{ L"Edited heading" });
		CHECK(A::AnnotationCounts().ServicesCreated == Before.ServicesCreated && A::AnnotationCounts().Sets == Before.Sets);
	}
	std::puts("ACCESSIBILITY_MENUS_LAZY plain=0 unrealized=0 design=0 authored=1 shortcut=1 separator=1 popup_separator=0 unchanged_quiet=1");
}

void AccessibilityMenuLifetimes()
{
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 4; ++Mode)
	{
		const auto Before = A::Counts();
		TMenuAnnotationTrace Trace;
		{
			struct TMenuLifetimeTag
			{
			};

			TNativeFixtureLease<TMenuLifetimeTag> F;
			auto& Form = *F.Host();
			auto& Menu = Form.Create<TMainMenu>();
			Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
			auto& Parent = Menu.AddItem(TMenuItemKind::Submenu);
			Parent.Caption = L"Parent";
			Parent.SetAccessibleName(TExplicitAccessibleText{ L"Root annotation" });
			Parent.SetAccessibleDescription(TExplicitAccessibleText{ L"Heading description" });
			Parent.SetAccessibleRole(TAccessibleRole::Button);
			auto& Item = Parent.AddItem(TMenuItemKind::Command);
			Item.Caption = L"Child";
			Item.SetAccessibleDescription(TExplicitAccessibleText{ L"Descendant annotation" });
			auto& RootCommand = Menu.AddItem(TMenuItemKind::Command);
			RootCommand.Caption = L"Root command";
			RootCommand.SetAccessibleName(TExplicitAccessibleText{ L"Root command annotation" });
			Form.Realize();
			const auto Native = Menu.GetHandle(), Child = GetSubMenu(Native, 0);
			CHECK(Native && Child);
			const auto ObserveHeading = [&](const char* Phase)
			{
				const auto V = ReadAccessibleMenu(Form);
				for (std::size_t I = 0; I < V.size(); ++I)
				{
					const auto& R = V[I];
					std::printf(
						"MENU_HEADING_CLIENT phase=%s mode=%u index=%zu name=[%ls] description=[%ls] accelerator=[%ls] access_key=[%ls] legacy_name=[%ls] legacy_description=[%ls] type=%d role=%lu state=%lu enabled=%d runtime_words=%zu\n",
						Phase, Mode, I, R.Name.c_str(), R.Description.c_str(), R.Accelerator.c_str(), R.AccessKey.c_str(), R.LegacyName.c_str(),
						R.LegacyDescription.c_str(), R.Type, R.Role, R.State, R.Enabled, R.Runtime.size());
					for (std::size_t W = 0; W < R.Runtime.size(); ++W)
						std::printf("MENU_HEADING_RUNTIME phase=%s index=%zu word=%zu value=%d\n", Phase, I, W, R.Runtime[W]);
				}
				std::array<wchar_t, 256> Text{};
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_STRING | MIIM_ID;
				Info.dwTypeData = Text.data();
				Info.cch = static_cast<UINT>(Text.size());
				SetLastError(0);
				const auto Ok = GetMenuItemInfoW(Menu.GetHandle(), 0, TRUE, &Info);
				const auto Error = GetLastError();
				const auto Stamp = A::ObservePending(Form);
				const auto Authored = Parent.GetAccessibleName();
				const auto* Explicit = std::get_if<TExplicitAccessibleText>(&Authored);
				std::printf(
					"MENU_HEADING_OWNER phase=%s mode=%u window=%p menu=%p attached=%p child=%p old_menu=%p old_child=%p native_ok=%d native_error=%lu native_type=%u native_id=%u native_text=[%ls] local_caption=[%ls] explicit_name=%d authored_name=[%ls] revision=%llu epoch=%llu pending=%d failed=%d application_error=%d deferred_error=%d\n",
					Phase, Mode, Form.GetHandle(), Menu.GetHandle(), GetMenu(Form.GetHandle()), Info.hSubMenu, Native, Child, Ok, Error, Info.fType,
					Info.wID, Text.data(), std::wstring(Parent.GetLocalCaption()).c_str(), Explicit != nullptr,
					Explicit ? Explicit->Text.c_str() : L"", static_cast<unsigned long long>(Stamp.Revision),
					static_cast<unsigned long long>(Stamp.Epoch), Stamp.Pending, Stamp.Failed, bool(F.App().GetLastException()),
					bool(F.App().GetLastDeferredFailure()));
				for (std::size_t I = 0; I < Trace.Count; ++I)
				{
					const auto& E = Trace.Events[I];
					std::printf("MENU_HEADING_ANNOTATION phase=%s event=%s menu=%p child=%lu mask=%u hr=%08lx live=%d\n", Phase, E.Event, E.Menu,
						E.Child, E.Mask, static_cast<unsigned long>(E.Result), E.Live);
				}
				unsigned DescendantMask = 0;
				for (std::size_t I = 0; I < Trace.Count; ++I)
				{
					const auto& E = Trace.Events[I];
					if (std::string_view(E.Event) == "cache-published")
					{
						CHECK(E.Item != Parent.GetIdentity() && !(E.Menu == Menu.GetHandle() && E.Child == 1));
						if (E.Item == Item.GetIdentity())
							DescendantMask |= E.Mask;
					}
				}
				CHECK(DescendantMask == 6 && !Trace.Overflow);
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return V.size() == 2 && Observed.Name == L"Parent" && Observed.LegacyName == L"Parent" && Observed.Description.empty() &&
							Observed.LegacyDescription.empty() && Observed.Role == ROLE_SYSTEM_MENUITEM && Observed.Type == UIA_MenuItemControlTypeId;
					}));
				CHECK(MenuAnnotationReadback(V, 1,
					[&](const auto& Observed)
					{
						return V.size() == 2 && Observed.Name == L"Root command annotation";
					}));
				CHECK(Parent.GetAccessibleName() == TAccessibleText{ TExplicitAccessibleText{ L"Root annotation" } } &&
					Parent.GetAccessibleDescription() == TAccessibleText{ TExplicitAccessibleText{ L"Heading description" } } &&
					Parent.GetAccessibleRole() == TAccessibleRole::Button);
				CHECK(Item.GetAccessibleDescription() == TAccessibleText{ TExplicitAccessibleText{ L"Descendant annotation" } });
				std::fflush(stdout);
				return V;
			};
			ObserveHeading("initial");
			Trace.Count = 0;
			{
				TToolbarAccessibleBoundary Boundary("menu-lifetime-release");
				if (Mode == 0)
					Menu.ReleaseHandle();
				else if (Mode == 1)
					Form.ReleaseHandle();
				else if (Mode == 2)
					CHECK(DestroyWindow(Form.GetHandle()));
				else
					Form.SetMainMenu({});
			}
			Trace.CheckCleanup(Native, Child);
			CHECK(!IsMenu(Native) && !IsMenu(Child) && !Menu.GetHandle());
			Trace.Count = 0;
			if (Mode == 0)
				Menu.Rebuild();
			else if (Mode == 3)
				Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
			else
				Form.Realize();
			ObserveHeading("rebuilt");
			Form.ReleaseHandle();
		}
		const auto After = A::Counts();
		CHECK(After.MenusCreated - Before.MenusCreated == After.MenusDestroyed - Before.MenusDestroyed);
		std::printf("ACCESSIBILITY_MENUS_LIFETIME mode=%u descendant_clear_live=1 balanced=1 recreated=1\n", Mode);
		if (Failures)
			throw TScenarioFailure{};
	}
}
