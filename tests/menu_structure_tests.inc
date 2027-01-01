void MenuInstalledBranches()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	const auto ResourcesBefore = A::Counts();
	{
		TFixture F;
		auto& Separator = F.File.AddItem(TMenuItemKind::Separator);
		auto& Nested = F.File.AddItem(TMenuItemKind::Submenu);
		Nested.Caption = L"Nested";
		auto& Leaf = Nested.AddItem(TMenuItemKind::Command);
		Leaf.Caption = L"Local";
		auto& Empty = F.File.AddItem(TMenuItemKind::Submenu);
		Empty.Caption = L"Empty";
		F.Menu.Rebuild();
		const auto ItemId = F.Item.GetNativeCommandId(), LeafId = Leaf.GetNativeCommandId();
		const auto Calls = F.Calls, Updates = F.Updates, Openings = F.Openings;
		unsigned Queries = 0;
		const auto Verify = [&]
		{
			const auto Root = F.Menu.GetHandle();
			const auto Branches = A::NativeMenuBranches(*F.Form, Root);
			CHECK(Root && Branches.size() == 4 && Branches.front().Source == F.Menu.GetIdentity());
			const std::array<TComponent*, 4> Sources{ &F.Menu, &F.File, &Nested, &Empty };
			for (auto* Source : Sources)
			{
				const auto At = std::find_if(Branches.begin(), Branches.end(),
					[&](const auto& B)
					{
						return B.Source == Source->GetIdentity();
					});
				CHECK(At != Branches.end());
				if (At == Branches.end())
					continue;
				CHECK(IsMenu(At->Handle) && GetMenuItemCount(At->Handle) == static_cast<int>(At->Members.size()));
				CHECK(At->Members.size() == Source->GetComponentCount());
				if (Source == &F.Menu)
					CHECK(At->Handle == Root && !At->Parent);
				else
				{
					bool Parent = false;
					for (const auto& B : Branches)
						for (const auto& M : B.Members)
							if (M.Submenu == At->Handle)
							{
								CHECK(B.Handle == At->Parent && M.Item == Source->GetIdentity());
								Parent = true;
							}
					CHECK(Parent);
				}
				for (std::size_t I = 0; I < At->Members.size(); ++I)
				{
					const auto& M = At->Members[I];
					auto& Item = static_cast<TMenuItem&>(Source->GetComponent(I));
					CHECK(M.Item == Item.GetIdentity() && M.Kind == Item.GetKind());
					MENUITEMINFOW Info{};
					Info.cbSize = sizeof(Info);
					Info.fMask = MIIM_FTYPE | MIIM_ID | MIIM_SUBMENU;
					CHECK(GetMenuItemInfoW(At->Handle, static_cast<UINT>(I), TRUE, &Info));
					++Queries;
					CHECK(((Info.fType & MFT_SEPARATOR) != 0) == (M.Kind == TMenuItemKind::Separator));
					CHECK(Info.hSubMenu == M.Submenu);
					if (M.Kind == TMenuItemKind::Command)
						CHECK(M.Id && Info.wID == M.Id && Item.GetNativeCommandId() == M.Id);
					else
						CHECK(M.Id == 0);
				}
			}
			CHECK(F.Calls == Calls && F.Updates == Updates && F.Openings == Openings);
			CHECK(F.Item.GetNativeCommandId() == ItemId && Leaf.GetNativeCommandId() == LeafId && ItemId != LeafId);
			CHECK(Separator.GetNativeCommandId() == 0 && Empty.GetItemCount() == 0);
		};
		Verify();
		F.Menu.Rebuild();
		Verify();
		F.Form->ReleaseHandle();
		CHECK(!F.Menu.GetHandle() && A::NativeMenuBranches(*F.Form, nullptr).empty());
		F.Form->Realize();
		Verify();
		const auto Outgoing = F.App.GetLastDeferredFailure();
		const bool SameHistory = F.IncomingDeferred.has_value() == Outgoing.has_value() &&
			(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source));
		CHECK(Queries == 18 && !F.App.GetLastException() && SameHistory);
	}
	const auto ResourcesAfter = A::Counts();
	CHECK(ResourcesAfter.MenusCreated - ResourcesBefore.MenusCreated == ResourcesAfter.MenusDestroyed - ResourcesBefore.MenusDestroyed);
	if (!Failures)
		std::puts(
			"MENU_INSTALLED_BRANCHES roots=1 branches=4 rows=6 empty_submenu=1 separator=1 explicit_rebuild=1 native_recreation=1 stable_ids=1 queries=18 callbacks=0 resources_balanced=1 same_deferred_history=1");
#endif
}

void MenuSubtreeStorage()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	const auto R = Detail::TCommandTestAccess::ExerciseMenuStorage();
	CHECK(R.Attached && R.Detached && R.Reattached);
	CHECK(R.OldParentDestroyed && R.NewParentDestroyed && R.DetachedSurvives);
	CHECK(R.Created == 4 && R.Destroyed == 4);
	if (!Failures)
		std::puts(
			"MENU_SUBTREE_STORAGE detach_live=1 reattach_same_handles=1 old_parent_independent=1 detached_survives=1 descendants_destroyed=1 created=4 destroyed=4");
#endif
}

void MenuAnnotationPositions()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Second = F.File.AddItem(TMenuItemKind::Command);
	Second.Caption = L"Second";
	Second.AccessibleDescription = TExplicitAccessibleText{ L"Second detail" };
	auto& Third = F.File.AddItem(TMenuItemKind::Command);
	Third.Caption = L"Third";
	Third.AccessibleDescription = TExplicitAccessibleText{ L"Third detail" };
	auto& Nested = F.File.AddItem(TMenuItemKind::Submenu);
	Nested.Caption = L"Nested";
	auto& Other = Nested.AddItem(TMenuItemKind::Command);
	Other.Caption = L"Other";
	Other.AccessibleDescription = TExplicitAccessibleText{ L"Other detail" };
	F.Menu.Rebuild();
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0), Child = GetSubMenu(Parent, 3);
	const auto Id = F.Item.GetNativeCommandId();
	const auto R = A::ExerciseMenuAnnotationRange(*F.Form, Parent, 2, 3);
	CHECK(R.StaleQuiet && R.Completed && R.OutsideUnchanged && R.Cleared && R.RetainedEmpty && R.Restored);
	CHECK(R.Retained == 2 && R.RetainedProperties == 10 && R.ClearCalls == 2 && R.SetCalls == 2);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && GetSubMenu(Parent, 3) == Child);
	CHECK(GetMenuItemCount(Parent) == 4 && GetMenuItemCount(Child) == 1 && F.Item.GetNativeCommandId() == Id);
	const auto SecondView = A::MenuAnnotationView(*F.Form, Parent, 2);
	const auto ThirdView = A::MenuAnnotationView(*F.Form, Parent, 3);
	const auto OtherView = A::MenuAnnotationView(*F.Form, Child, 1);
	CHECK(SecondView.Answers[1].Code == S_OK && SecondView.Answers[1].Has && SecondView.Answers[1].Text == L"Second detail");
	CHECK(ThirdView.Answers[1].Code == S_OK && ThirdView.Answers[1].Has && ThirdView.Answers[1].Text == L"Third detail");
	CHECK(OtherView.Answers[1].Code == S_OK && OtherView.Answers[1].Has && OtherView.Answers[1].Text == L"Other detail");
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	const auto Outgoing = F.App.GetLastDeferredFailure();
	CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
		(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
	if (!Failures)
		std::puts(
			"MENU_ANNOTATION_POSITIONS range=2..3 cleared=2 reapplied=2 retained_properties_empty=10 stale_quiet=1 prefix_and_other_parent_unchanged=1 native_shape_unchanged=1 callbacks=0");
#endif
}

void MenuSynchronousOwnership()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto OriginalId = F.Item.GetNativeCommandId();
	const auto Before = A::Counts();
	auto& Inserted = F.File.InsertItem(0, TMenuItemKind::Command);
	const auto NewId = Inserted.GetNativeCommandId();
	CHECK(NewId && NewId != OriginalId && F.Item.GetNativeCommandId() == OriginalId);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && GetMenuItemCount(Parent) == 2);
	CHECK(GetMenuItemID(Parent, 0) == NewId && GetMenuItemID(Parent, 1) == OriginalId);
	F.File.MoveItem(F.Item, 0);
	CHECK(F.File.GetItem(0).GetIdentity() == F.Item.GetIdentity() && GetMenuItemID(Parent, 0) == OriginalId && GetMenuItemID(Parent, 1) == NewId);
	auto& Nested = F.File.InsertItem(1, TMenuItemKind::Submenu);
	const auto NestedHandle = GetSubMenu(Parent, 1);
	CHECK(NestedHandle && GetMenuItemCount(NestedHandle) == 0);
	Nested.MoveItem(Inserted, 0);
	CHECK(Inserted.GetOwner() == &Nested && Inserted.GetNativeCommandId() == NewId && GetMenuItemID(NestedHandle, 0) == NewId);
	CHECK(GetMenuItemCount(Parent) == 2 && GetMenuItemID(Parent, 0) == OriginalId && GetSubMenu(Parent, 1) == NestedHandle);
	F.File.MoveItem(Inserted, 0);
	CHECK(GetMenuItemID(Parent, 0) == NewId && GetMenuItemID(Parent, 1) == OriginalId && GetMenuItemCount(NestedHandle) == 0);
	CHECK(GetSubMenu(Parent, 2) == NestedHandle && Inserted.GetNativeCommandId() == NewId);
	F.File.Erase(Inserted);
	CHECK(GetMenuItemCount(Parent) == 2 && GetMenuItemID(Parent, 0) == OriginalId && GetSubMenu(Parent, 1) == NestedHandle);
	F.File.Erase(Nested);
	CHECK(!IsMenu(NestedHandle) && GetMenuItemCount(Parent) == 1 && GetMenuItemID(Parent, 0) == OriginalId);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == OriginalId);
	const auto After = A::Counts();
	CHECK(After.MenusCreated - Before.MenusCreated == 1 && After.MenusDestroyed - Before.MenusDestroyed == 1);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	const auto Outgoing = F.App.GetLastDeferredFailure();
	CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
		(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
	if (!Failures)
		std::puts(
			"MENU_SYNCHRONOUS_OWNERSHIP insert=1 reorder=1 reparent=1 erase=1 stable_root=1 stable_submenu=1 stable_ids=1 added_native=1 destroyed_native=1 callbacks=0");
#endif
}

void MenuSynchronousRoots()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Popup = F.Form->Create<TContextMenu>();
	A::ReserveNativeIdentityTree(*F.Form, Popup);
	Popup.Rebuild();
	const auto MainHandle = F.Menu.GetHandle(), PopupHandle = Popup.GetHandle(), Submenu = GetSubMenu(MainHandle, 0);
	const auto Id = F.Item.GetNativeCommandId();
	const auto Counts = A::NativeIdentityCounts(*F.Form);
	const auto Resources = A::Counts();
	Popup.MoveItem(F.File, 0);
	CHECK(F.File.GetOwner() == &Popup && Popup.GetItemCount() == 1 && F.Menu.GetItemCount() == 0);
	CHECK(F.Menu.GetHandle() == MainHandle && Popup.GetHandle() == PopupHandle && GetMenuItemCount(MainHandle) == 0);
	CHECK(GetSubMenu(PopupHandle, 0) == Submenu && GetMenuItemID(Submenu, 0) == Id && F.Item.GetNativeCommandId() == Id);
	CHECK(A::NativeIdentityCounts(*F.Form)[0] == Counts[0]);
	F.Menu.MoveItem(F.File, 0);
	CHECK(F.File.GetOwner() == &F.Menu && GetSubMenu(MainHandle, 0) == Submenu && GetMenuItemCount(PopupHandle) == 0);
	CHECK(F.Item.GetNativeCommandId() == Id && GetMenuItemID(Submenu, 0) == Id);
	const auto After = A::Counts();
	CHECK(After.MenusCreated == Resources.MenusCreated && After.MenusDestroyed == Resources.MenusDestroyed);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	const auto Outgoing = F.App.GetLastDeferredFailure();
	CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
		(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
	if (!Failures)
		std::puts(
			"MENU_SYNCHRONOUS_ROOTS main_to_popup=1 popup_to_main=1 native_subtree_preserved=1 binding_id_preserved=1 native_allocations=0 callbacks=0");
#endif
}

struct TMenuStructuralReentry
{
	using A = Detail::TCommandTestAccess;
	TComponentId Item;
	std::function<void()> Work;
	std::exception_ptr Error;
	unsigned Calls = 0;
	A::TAnnotationObserver Previous;
	inline static TMenuStructuralReentry* Active = nullptr;

	TMenuStructuralReentry(TComponentId Target, std::function<void()> Value)
		: Item(Target)
		, Work(std::move(Value))
		, Previous(A::ObserveAnnotations(Observe))
	{
		Active = this;
	}

	~TMenuStructuralReentry()
	{
		A::ObserveAnnotations(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TAnnotationObservation& E) noexcept
	{
		auto& S = *Active;
		if (S.Previous)
			S.Previous(E);
		if (S.Calls || E.Item != S.Item || std::string_view(E.Event) != "cleanup-clear-after")
			return;
		++S.Calls;
		try
		{
			S.Work();
		}
		catch (...)
		{
			S.Error = std::current_exception();
		}
	}
};

void MenuSynchronousReentry()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId();
	const auto Resources = A::Counts();
	TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
		[&]
		{
			F.File.InsertItem(0, TMenuItemKind::Separator);
		});
	auto& New = F.File.InsertItem(0, TMenuItemKind::Command);
	CHECK(Reentry.Calls == 1 && !Reentry.Error);
	if (Reentry.Error)
		std::rethrow_exception(Reentry.Error);
	CHECK(F.File.GetItemCount() == 3 && F.File.GetItem(0).GetKind() == TMenuItemKind::Separator && &F.File.GetItem(1) == &New &&
		&F.File.GetItem(2) == &F.Item);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && GetMenuItemCount(Parent) == 3);
	CHECK(GetMenuItemID(Parent, 1) == New.GetNativeCommandId() && GetMenuItemID(Parent, 2) == Id && F.Item.GetNativeCommandId() == Id);
	MENUITEMINFOW Info{};
	Info.cbSize = sizeof(Info);
	Info.fMask = MIIM_FTYPE;
	CHECK(GetMenuItemInfoW(Parent, 0, TRUE, &Info) && (Info.fType & MFT_SEPARATOR));
	const auto View = A::MenuAnnotationView(*F.Form, Parent, 3);
	CHECK(View.Answers[0].Code == S_OK && View.Answers[0].Has && View.Answers[0].Text == L"Invoke");
	const auto After = A::Counts();
	CHECK(After.MenusCreated == Resources.MenusCreated && After.MenusDestroyed == Resources.MenusDestroyed);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	const auto Outgoing = F.App.GetLastDeferredFailure();
	CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
		(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
	if (!Failures)
		std::puts(
			"MENU_SYNCHRONOUS_REENTRY newest_order=1 outer_item_alive=1 stable_root=1 stable_ids=1 annotation_position=3 native_allocations=0 callbacks=0");
#endif
}

void MenuSynchronousValues()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Root = F.Menu.GetHandle(), InitialParent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId();
	const auto BeforeIds = A::NativeIdentityCounts(*F.Form)[0];
	F.Item.Visible = false;
	CHECK(!F.Item.GetVisible() && F.Item.GetNativeCommandId() == 0 && GetMenuItemCount(InitialParent) == 0);
	CHECK(F.Item.GetOwner() == &F.File && F.Menu.GetHandle() == Root && A::NativeIdentityCounts(*F.Form)[0] == BeforeIds);
	F.Item.Visible = true;
	CHECK(F.Item.GetNativeCommandId() == Id && GetMenuItemID(InitialParent, 0) == Id && GetSubMenu(Root, 0) == InitialParent);
	F.File.Visible = false;
	CHECK(GetMenuItemCount(Root) == 0 && !IsMenu(InitialParent) && F.File.GetItemCount() == 1 && F.Item.GetNativeCommandId() == 0);
	CHECK(A::NativeIdentityCounts(*F.Form)[0] == BeforeIds);
	F.File.Visible = true;
	const auto Parent = GetSubMenu(Root, 0);
	CHECK(Parent && GetMenuItemCount(Parent) == 1 && GetMenuItemID(Parent, 0) == Id && F.Item.GetNativeCommandId() == Id);
	auto& Local = F.File.InsertItem(1, TMenuItemKind::Command);
	const auto LocalId = Local.GetNativeCommandId();
	Local.Caption = L"Local";
	Local.Checked = true;
	Local.Enabled = false;
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && Local.GetNativeCommandId() == LocalId);
	MENUITEMINFOW Info{};
	Info.cbSize = sizeof(Info);
	Info.fMask = MIIM_STATE;
	CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Info) && (Info.fState & MFS_CHECKED) && (Info.fState & MFS_DISABLED));
	Local.SetLocalPresentation(TMenuItemKind::Submenu, L"Submenu", true, false);
	const auto Child = GetSubMenu(Parent, 1);
	CHECK(Child && GetMenuItemCount(Child) == 0 && Local.GetNativeCommandId() == 0 && F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent);
	Local.SetLocalPresentation(TMenuItemKind::Command, L"Command", true, false);
	const auto ReplacementId = Local.GetNativeCommandId();
	CHECK(!IsMenu(Child) && ReplacementId && ReplacementId != LocalId && GetMenuItemID(Parent, 1) == ReplacementId);
	Local.SetLocalPresentation(TMenuItemKind::Separator, L"", true, false);
	Info.fMask = MIIM_FTYPE;
	CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Info) && (Info.fType & MFT_SEPARATOR) && !Local.GetNativeCommandId());
	Local.SetLocalPresentation(TMenuItemKind::Command, L"Again", true, false);
	const auto HeldId = Local.GetNativeCommandId();
	const std::array Hide{ TPropertyAssignment{ "Visible", false } };
	auto Hidden = Local.StaticClass().PrepareEdit(Local, Hide);
	CHECK(Hidden.IsCurrent() && Local.GetVisible() && GetMenuItemCount(Parent) == 2);
	Hidden.Apply();
	CHECK(Hidden.WasPublished() && !Local.GetVisible() && GetMenuItemCount(Parent) == 1 && !Local.GetNativeCommandId());
	const std::array Show{ TPropertyAssignment{ "Visible", true }, TPropertyAssignment{ "Caption", std::wstring(L"Prepared") },
		TPropertyAssignment{ "Enabled", false }, TPropertyAssignment{ "Checked", true } };
	auto Shown = Local.StaticClass().PrepareEdit(Local, Show);
	CHECK(Shown.IsCurrent() && !Local.GetVisible() && GetMenuItemCount(Parent) == 1);
	Shown.Apply();
	CHECK(Shown.WasPublished() && Local.GetVisible() && Local.GetNativeCommandId() == HeldId && GetMenuItemID(Parent, 1) == HeldId);
	std::array<wchar_t, 32> Text{};
	Info = {};
	Info.cbSize = sizeof(Info);
	Info.fMask = MIIM_STRING | MIIM_STATE;
	Info.dwTypeData = Text.data();
	Info.cch = static_cast<UINT>(Text.size());
	CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Info) && std::wstring_view(Text.data()) == L"Prepared" && (Info.fState & MFS_DISABLED) &&
		(Info.fState & MFS_CHECKED));
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	const auto Outgoing = F.App.GetLastDeferredFailure();
	CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
		(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
	if (!Failures)
		std::puts(
			"MENU_SYNCHRONOUS_VALUES hide_show=1 ancestor_hide=1 reserved_ids=1 stable_root=1 scalar_rows=1 kind_changes=1 retired_id_quarantined=1 prepared_visible_group=1 callbacks=0");
#endif
}

void MenuSynchronousActionReentry()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		TFixture F;
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
		const auto Id = F.Item.GetNativeCommandId();
		TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
			[&]
			{
				if (!Mode)
					F.Action.Checked = true;
				else
					F.List.Invalidate();
			});
		auto& Added = F.File.InsertItem(0, TMenuItemKind::Command);
		CHECK(Reentry.Calls == 1 && !Reentry.Error);
		if (Reentry.Error)
			std::rethrow_exception(Reentry.Error);
		CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && GetMenuItemCount(Parent) == 2);
		CHECK(GetMenuItemID(Parent, 0) == Added.GetNativeCommandId() && GetMenuItemID(Parent, 1) == Id && F.Item.GetNativeCommandId() == Id);
		MENUITEMINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.fMask = MIIM_STATE;
		CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Info) && ((Info.fState & MFS_CHECKED) != 0) == (Mode == 0));
		CHECK(F.Action.GetChecked() == (Mode == 0) && !F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
		const auto Outgoing = F.App.GetLastDeferredFailure();
		CHECK(F.IncomingDeferred.has_value() == Outgoing.has_value() &&
			(!Outgoing || (F.IncomingDeferred->Exception == Outgoing->Exception && F.IncomingDeferred->Source == Outgoing->Source)));
		if (!Failures)
			std::printf("MENU_SYNCHRONOUS_ACTION_REENTRY mode=%u latest_checked=%u stable_root=1 stable_id=1 completed_membership=1 callbacks=0\n",
				Mode, static_cast<unsigned>(Mode == 0));
	}
#endif
}

void MenuSynchronousFailures()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 3; ++Mode)
	{
		TFixture F;
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
		const auto Id = F.Item.GetNativeCommandId();
		const auto Count = F.File.GetItemCount();
		unsigned Reports = 0;
		HMENU Recovered = nullptr;
		F.App.GetOnDeferredFailure().BindRuntime(*F.Form,
			[&](std::exception_ptr Error, TDeferredFailureSource Source)
			{
				CHECK(Error && Source == TDeferredFailureSource::Menus);
				++Reports;
				if (Mode == 2)
				{
					F.Menu.Rebuild();
					Recovered = F.Menu.GetHandle();
				}
			});
		if (Mode == 0)
		{
			A::Fail(Detail::TCommandFault::MenuCreate);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.File.InsertItem(0, TMenuItemKind::Submenu);
				}));
			A::Fail(Detail::TCommandFault::None);
			CHECK(F.File.GetItemCount() == Count && F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent &&
				F.Item.GetNativeCommandId() == Id && Reports == 0);
		}
		else
		{
			A::Fail(Mode == 1 ? Detail::TCommandFault::MenuInsert : Detail::TCommandFault::MenuDraw);
			auto& Added = F.File.InsertItem(0, TMenuItemKind::Command);
			A::Fail(Detail::TCommandFault::None);
			CHECK(Added.GetOwner() == &F.File && F.File.GetItemCount() == Count + 1 && Reports == 1);
			if (Mode == 1)
			{
				CHECK(!F.Menu.GetHandle() && !Added.GetNativeCommandId() && !F.Item.GetNativeCommandId());
				auto& Next = F.File.InsertItem(1, TMenuItemKind::Command);
				CHECK(Next.GetOwner() == &F.File && F.Menu.GetHandle() && Reports == 1);
				const auto LiveParent = GetSubMenu(F.Menu.GetHandle(), 0);
				CHECK(GetMenuItemCount(LiveParent) == static_cast<int>(Count + 2));
				CHECK(GetMenuItemID(LiveParent, 0) == Added.GetNativeCommandId() && GetMenuItemID(LiveParent, 1) == Next.GetNativeCommandId() &&
					GetMenuItemID(LiveParent, 2) == Id);
			}
			else
			{
				CHECK(Recovered && Recovered != Root && F.Menu.GetHandle() == Recovered && !IsMenu(Root));
				const auto LiveParent = GetSubMenu(Recovered, 0);
				CHECK(GetMenuItemCount(LiveParent) == static_cast<int>(Count + 1) && GetMenuItemID(LiveParent, 0) == Added.GetNativeCommandId() &&
					GetMenuItemID(LiveParent, 1) == Id);
			}
			CHECK(F.Item.GetNativeCommandId() == Id);
		}
		F.App.GetOnDeferredFailure().Clear();
		CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
		if (!Failures)
			std::printf("MENU_SYNCHRONOUS_FAILURE mode=%u canonical_contract=1 recovery_current=1 reports=%u callbacks=0\n", Mode, Reports);
	}
#endif
}

void MenuSynchronousRecovery()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		TFixture F;
		auto& Popup = F.Form->Create<TContextMenu>();
		auto& PopupItem = Popup.AddItem(TMenuItemKind::Command);
		PopupItem.Caption = L"Popup";
		A::ReserveNativeIdentityTree(*F.Form, Popup);
		Popup.Rebuild();
		const auto MainHandle = F.Menu.GetHandle(), PopupHandle = Popup.GetHandle();
		const auto Id = F.Item.GetNativeCommandId(), PopupId = PopupItem.GetNativeCommandId();
		unsigned Reports = 0;
		F.App.GetOnDeferredFailure().BindRuntime(*F.Form,
			[&](std::exception_ptr Error, TDeferredFailureSource Source)
			{
				CHECK(Error && Source == TDeferredFailureSource::Menus);
				++Reports;
			});
		A::Fail(Detail::TCommandFault::MenuInsert);
		auto& Added = Mode ? Popup.InsertItem(0, TMenuItemKind::Command) : F.File.InsertItem(0, TMenuItemKind::Command);
		A::Fail(Detail::TCommandFault::None);
		CHECK(Reports == 1 && !A::ObservePending(*F.Form).Failed);
		CHECK(Mode ? (!Popup.GetHandle() && F.Menu.GetHandle() == MainHandle) : (!F.Menu.GetHandle() && Popup.GetHandle() == PopupHandle));
		const auto Error = F.App.GetLastDeferredFailure()->Exception;
		const auto Before = F.SetupReceipts;
		F.Actor = [&](UINT Message)
		{
			if (Message != TFixture::Setup)
				return;
			CHECK(F.Menu.GetHandle() && Popup.GetHandle() && Reports == 1);
			CHECK(Mode ? F.Menu.GetHandle() == MainHandle : Popup.GetHandle() == PopupHandle);
			CHECK(F.Item.GetNativeCommandId() == Id && PopupItem.GetNativeCommandId() == PopupId && Added.GetNativeCommandId());
			const auto Parent = Mode ? Popup.GetHandle() : GetSubMenu(F.Menu.GetHandle(), 0);
			CHECK(GetMenuItemCount(Parent) == 2 && GetMenuItemID(Parent, 0) == Added.GetNativeCommandId() &&
				GetMenuItemID(Parent, 1) == (Mode ? PopupId : Id));
			CHECK(!A::ObservePending(*F.Form).Failed && !F.App.GetLastException() && F.App.GetLastDeferredFailure()->Exception == Error);
			CHECK(!F.Calls && !F.Updates && !F.Openings);
			PostQuitMessage(0);
		};
		CHECK(PostMessageW(F.Form->GetHandle(), TFixture::Setup, 0, 0));
		CHECK(F.App.Run(*F.Form) == 0 && F.SetupReceipts == Before + 1);
		F.App.GetOnDeferredFailure().Clear();
		if (!Failures)
			std::printf(
				"MENU_SYNCHRONOUS_RECOVERY mode=%u natural_trigger=1 unrelated_root_preserved=1 canonical_retained=1 reports=1 callbacks=0 no_replay=1\n",
				Mode);
	}
#endif
}

void MenuSynchronousBindings()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId();
	const auto BeforeSetup = A::Counts();
	const auto Observe = [&](const char* Phase)
	{
		const auto Current = F.Menu.GetHandle(), CurrentParent = Current ? GetSubMenu(Current, 0) : nullptr;
		const auto Counts = A::Counts();
		std::array<wchar_t, 128> Text{};
		MENUITEMINFOW Row{};
		Row.cbSize = sizeof(Row);
		Row.fMask = MIIM_STATE;
		const auto Read = CurrentParent ? GetMenuItemInfoW(CurrentParent, 0, TRUE, &Row) : FALSE;
		if (CurrentParent)
			GetMenuStringW(CurrentParent, 0, Text.data(), static_cast<int>(Text.size()), MF_BYPOSITION);
		std::printf(
			"MENU_BINDING_BOUNDARY phase=%s root=%p/%p parent=%p/%p root_live=%d parent_live=%d id=%u/%u caption=%ls checked=%u read=%d created=%llu destroyed=%llu%c",
			Phase, Root, Current, Parent, CurrentParent, IsMenu(Root), IsMenu(Parent), Id, F.Item.GetNativeCommandId(), Text.data(),
			static_cast<unsigned>((Row.fState & MFS_CHECKED) != 0), Read, Counts.MenusCreated, Counts.MenusDestroyed, 10);
	};
	Observe("before-setup");
	auto& Other = F.List.Add();
	Other.Caption = L"Other";
	Other.Checked = true;
	Observe("after-setup");
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
	CHECK(A::Counts().MenusCreated == BeforeSetup.MenusCreated && A::Counts().MenusDestroyed == BeforeSetup.MenusDestroyed);
	const auto Resources = A::Counts();
	F.Item.SetAction(TComponentRef<TAction>(Other));
	Observe("direct-binding");
	MENUITEMINFOW Info{};
	Info.cbSize = sizeof(Info);
	Info.fMask = MIIM_STATE;
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
	CHECK(F.NativeText() == L"Other" && GetMenuItemInfoW(Parent, 0, TRUE, &Info) && (Info.fState & MFS_CHECKED));
	const std::array Bind{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(F.Action) } };
	auto Edit = F.Item.StaticClass().PrepareEdit(F.Item, Bind);
	CHECK(Edit.IsCurrent());
	Edit.Apply();
	Observe("prepared-binding");
	CHECK(Edit.WasPublished() && F.Item.GetAction().Get() == &F.Action && F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent &&
		F.Item.GetNativeCommandId() == Id);
	CHECK(F.NativeText() == L"&Invoke\tCtrl+Q");
	F.Item.SetAction({});
	Observe("clear-binding");
	CHECK(F.Item.GetNativeCommandId() == Id && F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetCaption().empty());
	std::array<wchar_t, 4> Empty{};
	CHECK(GetMenuStringW(Parent, 0, Empty.data(), static_cast<int>(Empty.size()), MF_BYPOSITION) == 0 && Empty[0] == 0);
	const auto After = A::Counts();
	CHECK(After.MenusCreated == Resources.MenusCreated && After.MenusDestroyed == Resources.MenusDestroyed);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	if (!Failures)
		std::puts(
			"MENU_SYNCHRONOUS_BINDINGS direct=1 prepared=1 clear=1 stable_root=1 stable_submenu=1 stable_id=1 native_allocations=0 callbacks=0");
#endif
}

void MenuHiddenMoves()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Popup = F.Form->Create<TContextMenu>();
	A::ReserveNativeIdentityTree(*F.Form, Popup);
	Popup.Rebuild();
	const auto Root = F.Menu.GetHandle(), PopupRoot = Popup.GetHandle();
	const auto Id = F.Item.GetNativeCommandId();
	F.File.Visible = false;
	const auto Claims = A::NativeIdentityCounts(*F.Form)[0];
	Popup.MoveItem(F.File, 0);
	CHECK(!F.Item.GetNativeCommandId() && A::NativeIdentityCounts(*F.Form)[0] == Claims && GetMenuItemCount(PopupRoot) == 0);
	F.File.Visible = true;
	CHECK(F.Item.GetNativeCommandId() == Id && GetMenuItemID(GetSubMenu(PopupRoot, 0), 0) == Id);
	F.Item.Visible = false;
	F.Menu.MoveItem(F.File, 0);
	CHECK(!F.Item.GetNativeCommandId() && A::NativeIdentityCounts(*F.Form)[0] == Claims);
	F.Item.Visible = true;
	CHECK(F.Item.GetNativeCommandId() == Id && GetMenuItemID(GetSubMenu(Root, 0), 0) == Id && GetMenuItemCount(PopupRoot) == 0);
	CHECK(F.Menu.GetHandle() == Root && Popup.GetHandle() == PopupRoot && !F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	if (!Failures)
		std::puts("MENU_HIDDEN_MOVES ancestor=1 leaf=1 same_binding_claim=1 stable_ids=1 stable_roots=1 callbacks=0");
#endif
}

class TStructuralBatchMenu final : public TMainMenu
{
public:
	using TMainMenu::TMainMenu;

	void Batch(std::span<const TComponentRef<TComponent>> Items)
	{
		EraseOwnedComponents(Items);
	}
};

void MenuOwnershipPaths()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto Other = MakeComponent<TForm>(TConstructionContext(F.Ui));
	Other->Visible = false;
	auto& Destination = Other->Create<TStructuralBatchMenu>();
	Other->SetMainMenu(TComponentRef<TMainMenu>(Destination));
	auto& Existing = Destination.AddItem(TMenuItemKind::Command);
	Existing.Caption = L"Existing";
	RealizeHost(*Other, TDesktopPolicy::Hidden);
	const auto Root = F.Menu.GetHandle(), OtherRoot = Destination.GetHandle();
	const auto ExistingId = Existing.GetNativeCommandId();
	auto& Local = F.File.Create<TMenuItem>(TMenuItemKind::Command);
	Local.Caption = L"Local";
	const auto OldId = Local.GetNativeCommandId();
	const auto Before = A::NativeIdentityCounts(*F.Form)[0];
	Destination.MoveItem(Local, 0);
	CHECK(Local.GetOwner() == &Destination && Local.GetNativeCommandId() && Local.GetNativeCommandId() != ExistingId);
	CHECK(A::NativeIdentityCounts(*F.Form)[0] == Before - 1 && GetMenuItemID(OtherRoot, 0) == Local.GetNativeCommandId() &&
		GetMenuItemID(OtherRoot, 1) == ExistingId);
	CHECK(F.Menu.GetHandle() == Root && Destination.GetHandle() == OtherRoot && F.File.GetItemCount() == 1);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Destination.MoveItem(F.File, 0);
		}));
	CHECK(F.File.GetOwner() == &F.Menu && Destination.GetItemCount() == 2 && F.Menu.GetHandle() == Root && Destination.GetHandle() == OtherRoot);
	auto Detached = Destination.Extract(Local);
	CHECK(!Local.GetOwner() && !Local.GetNativeCommandId() && GetMenuItemCount(OtherRoot) == 1);
	F.File.Adopt(std::move(Detached));
	CHECK(!Detached && Local.GetOwner() == &F.File && Local.GetNativeCommandId() != OldId && GetMenuItemCount(GetSubMenu(Root, 0)) == 2);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			F.File.MoveItem(Local, 3);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.File.MoveItem(F.File, 0);
		}));
	auto& Added = Destination.Create<TMenuItem>(TMenuItemKind::Separator);
	const TComponentRef<TMenuItem> ExistingRef(Existing), AddedRef(Added);
	const std::array Items{ TComponentRef<TComponent>(Existing), TComponentRef<TComponent>(Added) };
	Destination.Batch(Items);
	CHECK(!ExistingRef && !AddedRef && Destination.GetItemCount() == 0 && GetMenuItemCount(OtherRoot) == 0 && Destination.GetHandle() == OtherRoot);
	CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
	if (!Failures)
		std::puts(
			"MENU_OWNERSHIP_PATHS create=1 cross_binding=1 extract_adopt=1 bulk=1 invalid_scope=1 invalid_position=1 cycle=1 stable_roots=1 callbacks=0");
#endif
}

void ActionMembershipIsolation()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId();
	const auto Table = F.List.GetAcceleratorHandle();
	const auto Counts = A::Counts();
	const auto Epoch = A::ObservePending(*F.Form).Epoch;
	auto& Spare = F.List.Add();
	Spare.Caption = L"Spare";
	F.List.Erase(Spare);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
	CHECK(F.List.GetAcceleratorHandle() == Table && A::ObservePending(*F.Form).Epoch == Epoch);
	CHECK(A::Counts().MenusCreated == Counts.MenusCreated && A::Counts().MenusDestroyed == Counts.MenusDestroyed &&
		A::Counts().TablesCreated == Counts.TablesCreated);
	auto Shortcut = MakeComponent<TAction>(TConstructionContext(F.Ui));
	Shortcut->Caption = L"Shortcut";
	Shortcut->SetShortcut(TShortcut{ 'J', true });
	auto& Added = F.List.Adopt(std::move(Shortcut));
	const auto NewTable = F.List.GetAcceleratorHandle();
	std::array<ACCEL, 3> Keys{};
	CHECK(NewTable && NewTable != Table && CopyAcceleratorTableW(NewTable, Keys.data(), static_cast<int>(Keys.size())) == 2);
	CHECK(std::any_of(Keys.begin(), Keys.end(),
		[&](const auto& Key)
		{
			return Key.key == 'J' && Key.cmd == Added.GetActionId();
		}));
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id &&
		A::Counts().MenusCreated == Counts.MenusCreated);
	F.List.Erase(Added);
	CHECK(CopyAcceleratorTableW(F.List.GetAcceleratorHandle(), Keys.data(), static_cast<int>(Keys.size())) == 1);
	CHECK(F.Menu.GetHandle() == Root && A::ObservePending(*F.Form).Epoch == Epoch && !F.Calls && !F.Updates && !F.Openings &&
		!F.App.GetLastException());
	if (!Failures)
		std::puts(
			"ACTION_MEMBERSHIP_ISOLATION unbound_add_remove=1 shortcut_add_remove=1 accelerators_only=1 roots_preserved=1 ids_preserved=1 epoch_preserved=1 callbacks=0");
#endif
}

void ActionMembershipConsumers()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Other = F.List.Add();
	Other.Caption = L"Other action";
	auto& OtherItem = F.File.AddItem(TMenuItemKind::Command);
	OtherItem.SetAction(TComponentRef<TAction>(Other));
	auto& Button = F.Form->Create<TButton>();
	Button.Parent = F.Form.get();
	Button.SetAction(TComponentRef<TAction>(F.Action));
	Button.Realize();
	auto& Bar = F.Form->Create<TToolBar>();
	Bar.Parent = F.Form.get();
	auto& Tool = Bar.AddItem(TToolBarButtonStyle::Push);
	Tool.SetAction(TComponentRef<TAction>(F.Action));
	auto& OtherTool = Bar.AddItem(TToolBarButtonStyle::Push);
	OtherTool.SetAction(TComponentRef<TAction>(Other));
	Bar.Realize();
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId(), OtherId = OtherItem.GetNativeCommandId();
	const auto ToolId = Tool.GetNativeCommandId(), OtherToolId = OtherTool.GetNativeCommandId();
	const auto BarWindow = Bar.GetHandle(), ButtonWindow = Button.GetHandle();
	const auto Counts = A::Counts();
	const auto BeforeAttempts = F.List.Attempts;
	unsigned Local = 0;
	F.Item.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Local;
		});
	Button.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Local;
		});
	Tool.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Local;
		});
	F.List.Erase(F.Action);
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id &&
		OtherItem.GetNativeCommandId() == OtherId);
	CHECK(Bar.GetHandle() == BarWindow && Button.GetHandle() == ButtonWindow && Tool.GetNativeCommandId() == ToolId &&
		OtherTool.GetNativeCommandId() == OtherToolId);
	MENUITEMINFOW Row{};
	Row.cbSize = sizeof(Row);
	Row.fMask = MIIM_STATE;
	CHECK(GetMenuItemInfoW(Parent, 0, TRUE, &Row) && (Row.fState & MFS_DISABLED));
	CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Row) && !(Row.fState & MFS_DISABLED));
	CHECK(!IsWindowEnabled(ButtonWindow) && !(SendMessageW(BarWindow, TB_GETSTATE, ToolId, 0) & TBSTATE_ENABLED));
	CHECK(!F.Item.GetAction() && F.Item.GetAction().GetIdentity() && !Button.GetAction() && Button.GetAction().GetIdentity());
	CHECK(A::Counts().MenusCreated == Counts.MenusCreated && A::Counts().MenusDestroyed == Counts.MenusDestroyed);
	SendMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0);
	SendMessageW(ButtonWindow, BM_CLICK, 0, 0);
	CHECK(!Local && !F.Calls && !F.Updates && !F.Openings && F.List.Attempts == BeforeAttempts && !F.App.GetLastException());
	CHECK(Throws<std::logic_error>(
		[&]
		{
			F.Item.GetCaption();
		}));
	const auto Deferred = F.App.GetLastDeferredFailure();
	CHECK(Deferred.has_value() == F.IncomingDeferred.has_value() && (!Deferred || Deferred->Exception == F.IncomingDeferred->Exception));
	if (!Failures)
		std::puts(
			"ACTION_MEMBERSHIP_CONSUMERS menu_row=1 toolbar_item=1 button=1 unrelated_rows_preserved=1 native_handles_preserved=1 ids_preserved=1 expired_binding_retained=1 callbacks=0");
#endif
}

void ObserveMenuRetirementBoundary(TFixture& F, unsigned Mode, const char* Phase, HMENU Root, HMENU Parent, std::uint16_t Id, UINT Position)
{
	using A = Detail::TCommandTestAccess;
	const auto CurrentRoot = F.Menu.GetHandle();
	const auto CurrentParent = CurrentRoot ? GetSubMenu(CurrentRoot, 0) : nullptr;
	std::array<wchar_t, 128> Text{};
	MENUITEMINFOW Row{};
	Row.cbSize = sizeof(Row);
	Row.fMask = MIIM_STATE;
	const auto Read = CurrentParent ? GetMenuItemInfoW(CurrentParent, Position, TRUE, &Row) : FALSE;
	if (CurrentParent)
		GetMenuStringW(CurrentParent, Position, Text.data(), static_cast<int>(Text.size()), MF_BYPOSITION);
	const auto Counts = A::Counts();
	std::printf(
		"MENU_RETIREMENT_BOUNDARY mode=%u phase=%s root=%p/%p parent=%p/%p original_live=%d/%d current_live=%d/%d id=%u/%u position=%u read=%d state=%u caption=%ls created=%llu destroyed=%llu%c",
		Mode, Phase, Root, CurrentRoot, Parent, CurrentParent, IsMenu(Root), IsMenu(Parent), IsMenu(CurrentRoot), IsMenu(CurrentParent), Id,
		F.Item.GetNativeCommandId(), Position, Read, Row.fState, Text.data(), Counts.MenusCreated, Counts.MenusDestroyed, 10);
}

void MenuActionRetirement()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 3; ++Mode)
	{
		TFixture F;
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
		const auto Id = F.Item.GetNativeCommandId();
		const auto ActionId = F.Action.GetActionId();
		const auto BeforeAttempts = F.List.Attempts;
		TComponentPtr<TComponent> Detached;
		unsigned Local = 0;
		F.Item.GetOnClick().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Local;
			});
		ObserveMenuRetirementBoundary(F, Mode, "before-insert", Root, Parent, Id, 0);
		TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
			[&]
			{
				F.Action.Caption = L"Pending caption";
				F.Action.Checked = true;
				ObserveMenuRetirementBoundary(F, Mode, "pending-values", Root, Parent, Id, 0);
				CHECK(F.Action.GetCaption() == L"Pending caption" && F.Action.GetChecked());
				CHECK(F.NativeText() == L"&Invoke\tCtrl+Q");
				Detached = F.List.Extract(F.Action);
				ObserveMenuRetirementBoundary(F, Mode, "pending-extraction", Root, Parent, Id, 0);
			});
		auto& Inserted = F.File.InsertItem(0, TMenuItemKind::Command);
		ObserveMenuRetirementBoundary(F, Mode, "completed-extraction", Root, Parent, Id, 1);
		CHECK(Reentry.Calls == 1 && !Reentry.Error);
		if (Reentry.Error)
			std::rethrow_exception(Reentry.Error);
		MENUITEMINFOW Row{};
		Row.cbSize = sizeof(Row);
		Row.fMask = MIIM_STATE;
		std::array<wchar_t, 128> Text{};
		CHECK(
			GetMenuStringW(Parent, 1, Text.data(), static_cast<int>(Text.size()), MF_BYPOSITION) > 0 && std::wstring_view(Text.data()) == L"&Invoke");
		CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Row) && (Row.fState & MFS_DISABLED) && !(Row.fState & MFS_CHECKED));
		CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
		CHECK(GetMenuItemID(Parent, 0) == Inserted.GetNativeCommandId() && F.Item.GetAction().Get() == &F.Action && !F.Action.GetActionList());
		SendMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0);
		CHECK(F.List.Attempts == BeforeAttempts && !Local && !F.Calls);
		if (!Mode)
		{
			Detached.reset();
			ObserveMenuRetirementBoundary(F, Mode, "destroyed", Root, Parent, Id, 1);
			CHECK(!F.Item.GetAction() && F.Item.GetAction().GetIdentity());
		}
		else
		{
			auto& Destination = Mode == 1 ? static_cast<TActionList&>(F.List) : F.Form->Create<TActionList>();
			const auto Counts = A::Counts();
			Destination.Adopt(std::move(Detached));
			ObserveMenuRetirementBoundary(F, Mode, "readopted", Root, Parent, Id, 1);
			CHECK(F.Action.GetActionList().Get() == &Destination && (Mode != 1 || F.Action.GetActionId() != ActionId));
			CHECK(A::Counts().MenusCreated == Counts.MenusCreated && A::Counts().MenusDestroyed == Counts.MenusDestroyed);
			CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Row) && (Row.fState & MFS_DISABLED));
			SendMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0);
			CHECK(F.List.Attempts == BeforeAttempts && !Local && !F.Calls);
			if (Mode == 1)
			{
				F.Item.SetAction(TComponentRef<TAction>(F.Action));
				ObserveMenuRetirementBoundary(F, Mode, "explicit-rebound", Root, Parent, Id, 1);
				CHECK(GetMenuStringW(Parent, 1, Text.data(), static_cast<int>(Text.size()), MF_BYPOSITION) > 0 &&
					std::wstring_view(Text.data()) == L"Pending caption\tCtrl+Q");
				CHECK(GetMenuItemInfoW(Parent, 1, TRUE, &Row) && !(Row.fState & MFS_DISABLED) && (Row.fState & MFS_CHECKED));
			}
			else
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						F.Item.SetAction(TComponentRef<TAction>(F.Action));
					}));
		}
		CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
		CHECK(!Local && !F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
		const auto After = F.App.GetLastDeferredFailure();
		CHECK(After.has_value() == F.IncomingDeferred.has_value() && (!After || After->Exception == F.IncomingDeferred->Exception));
		if (!Failures)
			std::printf(
				"MENU_ACTION_RETIREMENT mode=%u pending_values=1 installed_caption_retained=1 installed_checked_retained=1 dormant_local_quiet=1 readoption_quiet=1 explicit_binding=1 stable_root_and_id=1 callbacks=0\n",
				Mode);
	}
#endif
}

void MenuCompletionDependencies()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		TFixture F;
		auto Other = MakeComponent<TForm>(TConstructionContext(F.Ui));
		Other->Visible = false;
		auto& List = Other->Create<TActionList>();
		auto& Action = List.Add();
		Action.Caption = L"Destination";
		auto& Menu = Other->Create<TMainMenu>();
		auto& Parent = Menu.AddItem(TMenuItemKind::Submenu);
		Parent.Caption = L"Other";
		auto& Row = Parent.AddItem(TMenuItemKind::Command);
		Row.SetAction(TComponentRef<TAction>(Action));
		Other->SetActionList(TComponentRef<TActionList>(List));
		Other->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		RealizeHost(*Other, TDesktopPolicy::Hidden);
		auto& Moving = F.File.AddItem(TMenuItemKind::Command);
		Moving.Caption = L"Moved";
		const auto Root = F.Menu.GetHandle(), Submenu = GetSubMenu(Root, 0), OtherRoot = Menu.GetHandle(), OtherParent = GetSubMenu(OtherRoot, 0);
		const auto Id = F.Item.GetNativeCommandId(), OtherId = Row.GetNativeCommandId();
		const auto Counts = A::Counts();
		TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
			[&]
			{
				if (!Mode)
				{
					F.Action.Caption = L"Consecutive";
					F.Action.Checked = true;
				}
				else
				{
					Action.Checked = true;
					Parent.MoveItem(Moving, 0);
				}
			});
		auto& Inserted = F.File.InsertItem(0, TMenuItemKind::Command);
		CHECK(Reentry.Calls == 1 && !Reentry.Error);
		if (Reentry.Error)
			std::rethrow_exception(Reentry.Error);
		const auto CurrentRoot = F.Menu.GetHandle(), CurrentOther = Menu.GetHandle();
		std::printf(
			"MENU_COMPLETION_DEPENDENCY_BOUNDARY mode=%u source=%p/%p destination=%p/%p source_submenu=%p/%p destination_submenu=%p/%p ids=%u/%u,%u/%u created=%llu/%llu destroyed=%llu/%llu%c",
			Mode, Root, CurrentRoot, OtherRoot, CurrentOther, Submenu, CurrentRoot ? GetSubMenu(CurrentRoot, 0) : nullptr, OtherParent,
			CurrentOther ? GetSubMenu(CurrentOther, 0) : nullptr, Id, F.Item.GetNativeCommandId(), OtherId, Row.GetNativeCommandId(),
			Counts.MenusCreated, A::Counts().MenusCreated, Counts.MenusDestroyed, A::Counts().MenusDestroyed, 10);
		CHECK(CurrentRoot == Root && CurrentOther == OtherRoot && GetSubMenu(Root, 0) == Submenu && GetSubMenu(OtherRoot, 0) == OtherParent);
		CHECK(F.Item.GetNativeCommandId() == Id && Row.GetNativeCommandId() == OtherId && GetMenuItemID(Submenu, 0) == Inserted.GetNativeCommandId());
		CHECK(A::Counts().MenusCreated == Counts.MenusCreated && A::Counts().MenusDestroyed == Counts.MenusDestroyed);
		MENUITEMINFOW State{};
		State.cbSize = sizeof(State);
		State.fMask = MIIM_STATE;
		if (!Mode)
		{
			std::array<wchar_t, 128> Text{};
			CHECK(GetMenuStringW(Submenu, 1, Text.data(), static_cast<int>(Text.size()), MF_BYPOSITION) > 0 &&
				std::wstring_view(Text.data()) == L"Consecutive\tCtrl+Q");
			CHECK(GetMenuItemInfoW(Submenu, 1, TRUE, &State) && (State.fState & MFS_CHECKED));
		}
		else
		{
			CHECK(Moving.GetOwner() == &Parent && GetMenuItemCount(Submenu) == 2 && GetMenuItemCount(OtherParent) == 2);
			CHECK(GetMenuItemID(OtherParent, 0) == Moving.GetNativeCommandId() && GetMenuItemID(OtherParent, 1) == OtherId);
			CHECK(GetMenuItemInfoW(OtherParent, 1, TRUE, &State) && (State.fState & MFS_CHECKED));
		}
		CHECK(!F.Calls && !F.Updates && !F.Openings && !F.App.GetLastException());
		const auto After = F.App.GetLastDeferredFailure();
		CHECK(After.has_value() == F.IncomingDeferred.has_value() && (!After || After->Exception == F.IncomingDeferred->Exception));
		if (!Failures)
			std::printf(
				"MENU_COMPLETION_DEPENDENCIES mode=%u newest_structure_first=1 original_roots=1 original_submenus=1 latest_values=1 callbacks=0%c",
				Mode, 10);
	}
#endif
}

void MenuExplicitUpdateReentry()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		TFixture F;
		auto& Popup = F.Form->Create<TContextMenu>();
		auto& Peer = Popup.AddItem(TMenuItemKind::Command);
		Peer.Caption = L"Popup peer";
		A::ReserveNativeIdentityTree(*F.Form, Popup);
		Popup.Rebuild();
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0), PopupRoot = Popup.GetHandle();
		const auto Id = F.Item.GetNativeCommandId(), PeerId = Peer.GetNativeCommandId();
		const auto Counts = A::Counts();
		TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
			[&]
			{
				CHECK(F.Item.GetNativeCommandId() == 0);
				SendMessageW(F.Form->GetHandle(), WM_COMMAND, Id, 0);
				CHECK(!F.Calls && !F.Updates && !F.List.Attempts);
				F.Action.Checked = true;
				F.List.Update();
				const auto Annotations = A::AnnotationCounts();
				F.Item.SetAccessibleDescription(TExplicitAccessibleText{ L"Pending structural description" });
				const auto After = A::AnnotationCounts();
				std::printf(
					"MENU_EXPLICIT_UPDATE_PENDING mode=%u id=%u expected=0 updates=%u expected_updates=1 calls=%u attempts=%u annotation_sets=%llu/%llu clears=%llu/%llu%c",
					Mode, F.Item.GetNativeCommandId(), F.Updates, F.Calls, F.List.Attempts, Annotations.Sets, After.Sets, Annotations.LifetimeClears,
					After.LifetimeClears, 10);
				CHECK(F.Item.GetNativeCommandId() == 0 && F.Updates == 1 && !F.Calls && !F.List.Attempts);
				CHECK(Annotations.Sets == After.Sets && Annotations.LifetimeClears == After.LifetimeClears);
			});
		TMenuItem* Added = nullptr;
		if (!Mode)
			Added = &F.File.InsertItem(0, TMenuItemKind::Command);
		else
			Popup.MoveItem(F.Item, 0);
		CHECK(Reentry.Calls == 1 && !Reentry.Error);
		if (Reentry.Error)
			std::rethrow_exception(Reentry.Error);
		const auto After = A::Counts();
		std::printf(
			"MENU_EXPLICIT_UPDATE_COMPLETE mode=%u root=%p/%p parent=%p/%p popup=%p/%p id=%u/%u peer=%u/%u created=%llu/%llu destroyed=%llu/%llu updates=%u calls=%u attempts=%u%c",
			Mode, Root, F.Menu.GetHandle(), Parent, GetSubMenu(F.Menu.GetHandle(), 0), PopupRoot, Popup.GetHandle(), Id, F.Item.GetNativeCommandId(),
			PeerId, Peer.GetNativeCommandId(), Counts.MenusCreated, After.MenusCreated, Counts.MenusDestroyed, After.MenusDestroyed, F.Updates,
			F.Calls, F.List.Attempts, 10);
		CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && Popup.GetHandle() == PopupRoot);
		CHECK(F.Item.GetNativeCommandId() == Id && Peer.GetNativeCommandId() == PeerId);
		CHECK(Counts.MenusCreated == After.MenusCreated && Counts.MenusDestroyed == After.MenusDestroyed);
		const auto Owner = Mode ? PopupRoot : Parent;
		const UINT Position = Mode ? 0u : 1u;
		MENUITEMINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.fMask = MIIM_STATE;
		CHECK(GetMenuItemInfoW(Owner, Position, TRUE, &Info) && (Info.fState & MFS_CHECKED));
		if (!Mode)
			CHECK(GetMenuItemCount(Parent) == 2 && GetMenuItemID(Parent, 0) == Added->GetNativeCommandId() && GetMenuItemID(Parent, 1) == Id &&
				GetMenuItemCount(PopupRoot) == 1);
		else
			CHECK(F.Item.GetOwner() == &Popup && GetMenuItemCount(Parent) == 0 && GetMenuItemCount(PopupRoot) == 2 &&
				GetMenuItemID(PopupRoot, 0) == Id && GetMenuItemID(PopupRoot, 1) == PeerId);
		const auto Annotation = A::MenuAnnotationView(*F.Form, Owner, Position + 1);
		const auto& Description = Annotation.Answers[1];
		unsigned Matches = 0;
		for (const auto& Slot : Annotation.Slots)
			if (Slot.Menu == Owner && Slot.Child == Position + 1)
			{
				++Matches;
				std::printf("MENU_EXPLICIT_UPDATE_ANNOTATION_SLOT mode=%u menu=%p/%p child=%lu/%u item=%llu/%llu registered=%d mask=%u%c", Mode,
					Slot.Menu, Owner, Slot.Child, Position + 1, Slot.Item, F.Item.GetIdentity(), Slot.Registered, Slot.Mask, 10);
				CHECK(Slot.Item == F.Item.GetIdentity() && Slot.Registered);
			}
		std::printf(
			"MENU_EXPLICIT_UPDATE_ANNOTATION_READ mode=%u menu=%p child=%u slots=%zu matches=%u compose=%ld result=%ld has=%d type=%u text=[%ls]%c",
			Mode, Owner, Position + 1, Annotation.Slots.size(), Matches, Annotation.Compose, Description.Code, Description.Has, Description.Type,
			Description.Text.c_str(), 10);
		CHECK(Matches == 1 && Annotation.Compose == S_OK && Description.Code == S_OK && Description.Type == VT_BSTR);
		CHECK(Description.Has && Description.Text == L"Pending structural description");
		CHECK(F.Action.GetChecked() && F.Updates == 1 && !F.Calls && !F.List.Attempts && !F.Openings && !F.App.GetLastException());
		const auto History = F.App.GetLastDeferredFailure();
		CHECK(History.has_value() == F.IncomingDeferred.has_value() &&
			(!History || (History->Source == F.IncomingDeferred->Source && History->Exception == F.IncomingDeferred->Exception)));
		if (!Failures)
			std::printf(
				"MENU_EXPLICIT_UPDATE_REENTRY mode=%u newest_structure_first=1 pending_unavailable=1 original_roots=1 stable_ids=1 native_allocations=0 updates=1 executions=0%c",
				Mode, 10);
	}
#endif
}

void MenuRevisionCapacity()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	for (unsigned Mode = 0; Mode < 3; ++Mode)
	{
		TFixture F;
		const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
		const auto Id = F.Item.GetNativeCommandId();
		const auto Start = UINT64_MAX - (Mode == 0 ? 3u : Mode == 1 ? 5u : 4u);
		A::AdvanceCommandRevision(*F.Form, Start);
		if (!Mode)
			F.Action.Checked = true;
		else
		{
			TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
				[&]
				{
					if (Mode == 2)
					{
						const auto Before = A::ObservePending(*F.Form).Revision;
						CHECK(Throws<std::overflow_error>(
							[&]
							{
								F.Action.Checked = true;
							}));
						CHECK(!F.Action.GetChecked() && A::ObservePending(*F.Form).Revision == Before);
					}
					else
						F.Action.Checked = true;
					const auto BeforeUpdate = A::ObservePending(*F.Form).Revision;
					F.List.Update();
					const auto AfterUpdate = A::ObservePending(*F.Form).Revision;
					std::printf("MENU_REVISION_UPDATE mode=%u before=%llu after=%llu callbacks=%u checked=%d%c", Mode, BeforeUpdate, AfterUpdate,
						F.Updates, F.Action.GetChecked(), 10);
					CHECK(BeforeUpdate == AfterUpdate && F.Updates == 1);
				});
			F.File.InsertItem(0, TMenuItemKind::Command);
			CHECK(Reentry.Calls == 1 && !Reentry.Error);
			if (Reentry.Error)
				std::rethrow_exception(Reentry.Error);
			if (Mode == 2)
				F.Action.Checked = true;
		}
		const auto Boundary = A::ObservePending(*F.Form);
		const auto Members = F.File.GetItemCount();
		const auto Actions = F.List.GetActionCount();
		const auto Claims = A::NativeIdentityCounts(*F.Form);
		const auto OldCaption = std::wstring(F.Action.GetCaption());
		CHECK(Boundary.Revision == UINT64_MAX - 2 && F.Action.GetChecked());
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				F.Action.Caption = L"Refused revision";
			}));
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				F.Item.Visible = false;
			}));
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				F.File.InsertItem(0, TMenuItemKind::Command);
			}));
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				auto Removed = F.List.Extract(F.Action);
			}));
		auto& Unbound = F.List.Add();
		CHECK(A::ObservePending(*F.Form).Revision == Boundary.Revision);
		F.List.Erase(Unbound);
		CHECK(F.Action.GetCaption() == OldCaption && F.Item.GetVisible() && F.File.GetItemCount() == Members && F.List.GetActionCount() == Actions);
		CHECK(A::ObservePending(*F.Form).Revision == Boundary.Revision && A::NativeIdentityCounts(*F.Form) == Claims);
		CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && F.Item.GetNativeCommandId() == Id);
		CHECK(!F.Calls && !F.Openings && F.Updates == (Mode ? 1u : 0u));
		const auto Epoch = A::NativeIdentityCounters(*F.Form);
		A::AdvanceNativeIdentityCounters(*F.Form, Epoch[0], UINT64_MAX - Epoch[2]);
		if (Mode == 1)
			F.Form->Erase(F.List);
		else
			F.Form->Erase(F.Menu);
		const auto First = A::ObservePending(*F.Form).Revision;
		CHECK(First == UINT64_MAX - 1);
		if (Mode == 1)
			F.Form->Erase(F.Menu);
		else
			F.Form->Erase(F.List);
		const auto Last = A::ObservePending(*F.Form).Revision;
		std::printf("MENU_REVISION_TERMINAL mode=%u start=%llu boundary=%llu first=%llu last=%llu epoch=%llu callbacks=%u%c", Mode, Start,
			Boundary.Revision, First, Last, A::NativeIdentityCounters(*F.Form)[1], F.Updates, 10);
		CHECK(Last == UINT64_MAX && !GetMenu(F.Form->GetHandle()) && !F.Form->GetMainMenu() && !F.Form->GetActionList());
		CHECK(!F.App.GetLastException());
		const auto History = F.App.GetLastDeferredFailure();
		CHECK(History.has_value() == F.IncomingDeferred.has_value() &&
			(!History || (History->Source == F.IncomingDeferred->Source && History->Exception == F.IncomingDeferred->Exception)));
		F.Form.reset();
		if (!Failures)
			std::printf(
				"MENU_REVISION_CAPACITY mode=%u terminal_tail=2 refused_before_mutation=1 composite_reserved=1 current_refresh_skipped=1 both_disposal_orders=1 wrap=0%c",
				Mode, 10);
	}
#endif
}

void MenuNativePayloadWork()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	const auto Same = [](const auto& Before, const auto& After)
	{
		CHECK(After.NativePayloadCreated == Before.NativePayloadCreated);
		CHECK(After.BranchPreparation == Before.BranchPreparation);
		CHECK(After.EditPreparation == Before.EditPreparation);
	};
	for (const auto Construction : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui, Construction));
		const auto Mode = Form->GetMode();
		Form->Visible = false;
		const auto Before = A::MenuStructureWorkCounts();
		const auto NativeBefore = A::Counts();
		auto& Menu = Form->Create<TMainMenu>();
		auto& Popup = Form->Create<TContextMenu>();
		auto& Parent = Menu.AddItem(TMenuItemKind::Submenu);
		Parent.Caption = L"Root";
		auto& First = Parent.AddItem(TMenuItemKind::Command);
		First.Caption = L"First";
		auto& Second = Parent.AddItem(TMenuItemKind::Command);
		Second.Caption = L"Second";
		Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		const auto Revision = Mode == TCreationMode::Runtime ? A::ObservePending(*Form).Revision : 0;
		const auto Observe = [&](const char* Phase)
		{
			const auto Work = A::MenuStructureWorkCounts();
			const auto Native = A::Counts();
			std::printf(
				"MENU_NATIVE_PAYLOAD_BOUNDARY mode=%u phase=%s observer_applicable=%u form=%p main=%p popup=%p payload=%llu branch=%llu edit=%llu menus=%llu/%llu tables=%llu/%llu revision=%llu%c",
				unsigned(Mode), Phase, unsigned(Mode == TCreationMode::Runtime), Form->GetHandle(), Menu.GetHandle(), Popup.GetHandle(),
				Work.NativePayloadCreated - Before.NativePayloadCreated, Work.BranchPreparation - Before.BranchPreparation,
				Work.EditPreparation - Before.EditPreparation, Native.MenusCreated - NativeBefore.MenusCreated,
				Native.MenusDestroyed - NativeBefore.MenusDestroyed, Native.TablesCreated - NativeBefore.TablesCreated,
				Native.TablesDestroyed - NativeBefore.TablesDestroyed, Mode == TCreationMode::Runtime ? A::ObservePending(*Form).Revision : 0, 10);
		};
		Observe("before-canonical-edits");
		First.SetVisible(false);
		First.SetVisible(true);
		Parent.MoveItem(Second, 0);
		Popup.MoveItem(First, 0);
		CHECK(First.GetOwner() == &Popup && Parent.GetItemCount() == 1);
		Parent.MoveItem(First, 0);
		CHECK(First.GetOwner() == &Parent && Popup.GetItemCount() == 0);
		auto Removed = Parent.Extract(Second);
		Parent.Adopt(std::move(Removed));
		auto& Kind = Parent.AddItem(TMenuItemKind::Command);
		Kind.SetKind(TMenuItemKind::Submenu);
		Kind.AddItem(TMenuItemKind::Command);
		Kind.Erase(Kind.GetItem(0));
		Kind.SetKind(TMenuItemKind::Command);
		CHECK(Parent.GetItemCount() == 3 && Parent.GetItem(0).GetIdentity() == First.GetIdentity());
		CHECK(First.GetVisible() && !Menu.GetHandle() && !Popup.GetHandle() && !Form->GetHandle());
		Observe("after-canonical-edits");
		Same(Before, A::MenuStructureWorkCounts());
		CHECK(A::Counts().MenusCreated == NativeBefore.MenusCreated && A::Counts().MenusDestroyed == NativeBefore.MenusDestroyed &&
			A::Counts().TablesCreated == NativeBefore.TablesCreated && A::Counts().TablesDestroyed == NativeBefore.TablesDestroyed);
		if (Mode == TCreationMode::Runtime)
			CHECK(!A::ObservePending(*Form).Failed && A::ObservePending(*Form).Revision > Revision);
		if (Mode == TCreationMode::Runtime)
		{
			RealizeHost(*Form, TDesktopPolicy::Hidden);
			const auto Handle = Menu.GetHandle(), Submenu = GetSubMenu(Handle, 0);
			const auto Id = First.GetNativeCommandId();
			CHECK(Handle && Submenu && Id && GetMenuItemCount(Submenu) == 3);
			const auto Installed = A::MenuStructureWorkCounts();
			auto& Added = Parent.InsertItem(0, TMenuItemKind::Command);
			const auto After = A::MenuStructureWorkCounts();
			CHECK(After.NativePayloadCreated > Installed.NativePayloadCreated && After.BranchPreparation > Installed.BranchPreparation &&
				After.EditPreparation > Installed.EditPreparation);
			CHECK(Menu.GetHandle() == Handle && GetSubMenu(Handle, 0) == Submenu && First.GetNativeCommandId() == Id);
			CHECK(GetMenuItemID(Submenu, 0) == Added.GetNativeCommandId() && GetMenuItemID(Submenu, 1) == Id);
			A::ReserveNativeIdentityTree(*Form, Popup);
			const auto Unmaterialized = A::MenuStructureWorkCounts();
			const auto Pool = A::NativeIdentityCounts(*Form);
			auto& PopupItem = Popup.AddItem(TMenuItemKind::Command);
			PopupItem.Caption = L"Unmaterialized";
			PopupItem.SetVisible(false);
			PopupItem.SetVisible(true);
			Same(Unmaterialized, A::MenuStructureWorkCounts());
			CHECK(!Popup.GetHandle());
			CHECK(A::NativeIdentityCounts(*Form) == Pool && First.GetNativeCommandId() == Id);
			Observe("unmaterialized-popup-edited");
			Popup.Rebuild();
			const auto PopupHandle = Popup.GetHandle();
			CHECK(PopupHandle && GetMenuItemCount(PopupHandle) == 1);
			const auto Cached = A::MenuStructureWorkCounts();
			Popup.MoveItem(First, 0);
			CHECK(A::MenuStructureWorkCounts().NativePayloadCreated > Cached.NativePayloadCreated);
			CHECK(Popup.GetHandle() == PopupHandle && GetMenuItemID(PopupHandle, 0) == Id && First.GetNativeCommandId() == Id);
			Parent.MoveItem(First, 0);
			CHECK(First.GetNativeCommandId() == Id && GetMenuItemID(Submenu, 0) == Id);
			Observe("cached-cross-root-complete");
		}
		CHECK(!F.App.GetLastException());
		if (!Failures)
			std::printf("MENU_NATIVE_PAYLOAD mode=%u zero_unrealized=1 canonical_changes=1 native_positive=%u cached_cross_root=%u%c", unsigned(Mode),
				unsigned(Mode == TCreationMode::Runtime), unsigned(Mode == TCreationMode::Runtime), 10);
	}
#endif
}

void MenuNativePayloadPending()
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	using A = Detail::TCommandTestAccess;
	TFixture F;
	auto& Popup = F.Form->Create<TContextMenu>();
	A::ReserveNativeIdentityTree(*F.Form, Popup);
	const auto Root = F.Menu.GetHandle(), Parent = GetSubMenu(Root, 0);
	const auto Id = F.Item.GetNativeCommandId();
	TComponentRef<TMenuItem> Nested;
	TMenuStructuralReentry Reentry(F.Item.GetIdentity(),
		[&]
		{
			const auto Before = A::MenuStructureWorkCounts();
			Nested = TComponentRef<TMenuItem>(Popup.AddItem(TMenuItemKind::Command));
			CHECK(A::MenuStructureWorkCounts().NativePayloadCreated > Before.NativePayloadCreated);
		});
	auto& Added = F.File.InsertItem(0, TMenuItemKind::Command);
	CHECK(Reentry.Calls == 1 && !Reentry.Error);
	if (Reentry.Error)
		std::rethrow_exception(Reentry.Error);
	CHECK(Nested && Nested.Get()->GetOwner() == &Popup && !Popup.GetHandle());
	CHECK(F.Menu.GetHandle() == Root && GetSubMenu(Root, 0) == Parent && GetMenuItemCount(Parent) == 2);
	CHECK(GetMenuItemID(Parent, 0) == Added.GetNativeCommandId() && GetMenuItemID(Parent, 1) == Id && F.Item.GetNativeCommandId() == Id);
	const auto Quiet = A::MenuStructureWorkCounts();
	Nested.Get()->SetCaption(L"After completion");
	const auto After = A::MenuStructureWorkCounts();
	CHECK(After.NativePayloadCreated == Quiet.NativePayloadCreated && After.BranchPreparation == Quiet.BranchPreparation &&
		After.EditPreparation == Quiet.EditPreparation);
	CHECK(!A::ObservePending(*F.Form).Failed && !F.App.GetLastException() && !F.Calls && !F.Updates && !F.Openings);
	if (!Failures)
		std::puts("MENU_NATIVE_PAYLOAD_PENDING prior_native_retained=1 unmaterialized_root=1 canonical_after_completion=1 stable_ids=1 callbacks=0");
#endif
}
