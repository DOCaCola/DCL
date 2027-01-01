std::wstring AccessibleMenuNativeText(HMENU Menu, UINT Position)
{
	std::array<wchar_t, 256> Text{};
	MENUITEMINFOW Info{ sizeof(Info) };
	Info.fMask = MIIM_STRING;
	Info.dwTypeData = Text.data();
	Info.cch = static_cast<UINT>(Text.size());
	CHECK(GetMenuItemInfoW(Menu, Position, TRUE, &Info));
	return { Text.data(), Info.cch };
}

void AccessibilityMenuPreparedEdits()
{
	for (unsigned Family = 0; Family < 3; ++Family)
		for (unsigned Reverse = 0; Reverse < 2; ++Reverse)
		{
			struct TMenuPreparedTag
			{
			};

			TNativeFixtureLease<TMenuPreparedTag> F;
			auto& Form = *F.Host();
			auto& Actions = Form.Create<TActionList>();
			Form.SetActionList(TComponentRef<TActionList>(Actions));
			auto& Action = Actions.Add();
			Action.Caption = L"&Bound caption";
			Action.SetShortcut(TShortcut{ 'P', true });
			auto& Menu = Form.Create<TMainMenu>();
			Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
			auto& Item = Menu.AddItem(TMenuItemKind::Command);
			Item.Caption = L"Initial";
			Item.SetAccessibleName(TExplicitAccessibleText{ L"Initial authored" });
			Form.Realize();
			std::vector<TPropertyAssignment> Patch;
			if (Family == 0)
				Patch.emplace_back("Caption", std::wstring(L"&Prepared caption"));
			if (Family == 1)
				Patch.emplace_back("Kind", std::int64_t{ 2 });
			if (Family == 2)
				Patch.emplace_back("Action", TComponentRef<TComponent>(Action));
			const std::array AuthoredPatch{ TPropertyAssignment{
												"AccessibleName", TAccessibleText{ TExplicitAccessibleText{ L"Prepared authored" } } },
				TPropertyAssignment{ "AccessibleDescription", TAccessibleText{ TExplicitAccessibleText{ L"Prepared description" } } },
				TPropertyAssignment{ "AccessibleRole", TAccessibleRole::Button } };
			const auto Old = Menu.GetHandle();
			auto Edit = Item.StaticClass().PrepareEdit(Item, Patch);
			auto AuthoredEdit = Item.StaticClass().PrepareEdit(Item, AuthoredPatch);
			CHECK(Edit.HasChanges() && AuthoredEdit.HasChanges() && Edit.IsCurrent() && AuthoredEdit.IsCurrent() && Menu.GetHandle() == Old &&
				AccessibleMenuNativeText(Old, 0) == L"Initial");
			CHECK(Item.GetAccessibleName() == TAccessibleText{ TExplicitAccessibleText{ L"Initial authored" } });
			{
				TToolbarAccessibleBoundary Boundary("menu-prepared-apply");
				auto& First = Reverse ? AuthoredEdit : Edit;
				auto& Second = Reverse ? Edit : AuthoredEdit;
				First.Apply();
				const auto Stamp = Detail::TCommandTestAccess::ObservePending(Form);
				const auto Current = Second.IsCurrent();
				std::printf(
					"MENU_PREPARED_SECOND family=%u authored_first=%u current=%d revision=%llu epoch=%llu pending=%d failed=%d native=%p kind=%u explicit_name=[%ls]\n",
					Family, Reverse, Current, static_cast<unsigned long long>(Stamp.Revision), static_cast<unsigned long long>(Stamp.Epoch),
					Stamp.Pending, Stamp.Failed, Menu.GetHandle(), static_cast<unsigned>(Item.GetKind()),
					std::get<TExplicitAccessibleText>(Item.GetAccessibleName()).Text.c_str());
				CHECK(Current);
				if (!Current)
					throw TScenarioFailure{};
				Second.Apply();
			}
			CHECK(Edit.WasPublished() && AuthoredEdit.WasPublished() &&
				Item.GetAccessibleName() == TAccessibleText{ TExplicitAccessibleText{ L"Prepared authored" } });
			auto V = ReadAccessibleMenu(Form);
			CHECK(V.size() == 1);
			if (V.size() != 1)
				throw TScenarioFailure{};
			const auto ExpectedNative = Family == 0 ? L"&Prepared caption" : Family == 1 ? L"Initial" : L"&Bound caption\tCtrl+P";
			CHECK(AccessibleMenuNativeText(Menu.GetHandle(), 0) == ExpectedNative);
			if (Family == 1)
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return Item.GetKind() == TMenuItemKind::Submenu && Observed.Name == L"Initial" && Observed.Role == ROLE_SYSTEM_MENUITEM &&
							Observed.Description.empty();
					}));
			else
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return Observed.Name == L"Prepared authored" && Observed.Description == L"Prepared description" &&
							Observed.LegacyDescription == Observed.Description && Observed.Role == ROLE_SYSTEM_PUSHBUTTON;
					}));
			if (Family == 2)
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return Item.GetAction().Get() == &Action && Observed.Accelerator == L"Ctrl+P";
					}));
			if (Family != 1)
			{
				Item.SetAccessibleName(TAutomaticAccessibleText{});
				V = ReadAccessibleMenu(Form);
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return Observed.Name == (Family == 0 ? L"Prepared caption" : L"Bound caption");
					}));
			}
			else
			{
				Item.SetKind(TMenuItemKind::Command);
				Menu.Rebuild();
				V = ReadAccessibleMenu(Form);
				CHECK(MenuAnnotationReadback(V, 0,
					[&](const auto& Observed)
					{
						return Observed.Name == L"Prepared authored" && Observed.Description == L"Prepared description" &&
							Observed.Role == ROLE_SYSTEM_PUSHBUTTON;
					}));
			}
			CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
			std::printf("ACCESSIBILITY_MENUS_PREPARED family=%u reverse=%u prospective_native=1 published_authored=1 auto_uses_installed_caption=1\n",
				Family, Reverse);
			if (Failures)
				throw TScenarioFailure{};
		}
}

void AccessibilityMenuMembership()
{
	using A = Detail::TCommandTestAccess;
	TMenuAnnotationTrace Trace;

	struct TMenuMembershipTag
	{
	};

	TNativeFixtureLease<TMenuMembershipTag> F;
	auto& Form = *F.Host();
	auto& Menu = Form.Create<TMainMenu>();
	Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
	auto& First = Menu.AddItem(TMenuItemKind::Command);
	First.Caption = L"First";
	First.SetAccessibleName(TExplicitAccessibleText{ L"First authored" });
	auto& Second = Menu.AddItem(TMenuItemKind::Command);
	Second.Caption = L"Second";
	Second.SetAccessibleName(TExplicitAccessibleText{ L"Second authored" });
	Form.Realize();
	const auto CheckOrder = [&](std::span<TMenuItem* const> Items)
	{
		const auto V = ReadAccessibleMenu(Form);
		CHECK(V.size() == Items.size() && GetMenuItemCount(Menu.GetHandle()) == static_cast<int>(Items.size()));
		if (V.size() != Items.size())
			throw TScenarioFailure{};
		for (std::size_t I = 0; I < Items.size(); ++I)
		{
			const auto Name = Items[I]->GetAccessibleName();
			CHECK(MenuAnnotationReadback(V, I,
				[&](const auto& Observed)
				{
					return Observed.Name == std::get<TExplicitAccessibleText>(Name).Text;
				}));
			unsigned Sets = 0, Published = 0;
			for (std::size_t N = 0; N < Trace.Count; ++N)
			{
				const auto& E = Trace.Events[N];
				const std::string_view Event = E.Event;
				if (E.Item != Items[I]->GetIdentity() || (Event != "set-after" && Event != "cache-published"))
					continue;
				const auto ExpectedMask = Event == "set-after" ? 31u : 1u;
				std::printf(
					"MENU_MEMBERSHIP_WITNESS event=%s index=%zu menu=%p expected_menu=%p child=%lu expected_child=%zu mask=%u expected_mask=%u live=%d hr=%08lx item_matches=%d%c",
					E.Event, I, E.Menu, Menu.GetHandle(), E.Child, I + 1, E.Mask, ExpectedMask, E.Live, static_cast<unsigned long>(E.Result),
					E.Item == Items[I]->GetIdentity(), 10);
				CHECK(E.Menu == Menu.GetHandle() && E.Child == I + 1 && E.Mask == ExpectedMask && E.Live && E.Result == S_OK);
				if (Event == "set-after")
					++Sets;
				else
					++Published;
			}
			CHECK(Sets == 1 && Published == 1);
		}
		CHECK(!Trace.Overflow && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	};
	CheckOrder(std::array{ &First, &Second });
	auto Moved = Menu.Extract(First);
	Menu.Adopt(std::move(Moved));
	Trace.Count = 0;
	Menu.Rebuild();
	CheckOrder(std::array{ &Second, &First });
	const TComponentRef<TMenuItem> Removed(First);
	Menu.Erase(First);
	CHECK(!Removed);
	Trace.Count = 0;
	Menu.Rebuild();
	CheckOrder(std::array{ &Second });
	auto& Third = Menu.AddItem(TMenuItemKind::Command);
	Third.Caption = L"Third";
	Third.SetAccessibleName(TExplicitAccessibleText{ L"Third authored" });
	Trace.Count = 0;
	Menu.Rebuild();
	CheckOrder(std::array{ &Second, &Third });
	std::puts("ACCESSIBILITY_MENUS_MEMBERSHIP reorder=1 remove=1 add=1 installed_position_keys=1 no_orphan_slot=1");
}
