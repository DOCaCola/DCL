struct TAccessibleMenuFields
{
	std::wstring Name, Description, Accelerator, AccessKey, LegacyName, LegacyDescription;
	int Type = 0;
	DWORD Role = 0, State = 0;
	bool Enabled = false;
	std::vector<int> Runtime;
};

struct TAccessibleMenuValue : TAccessibleMenuFields
{
	TAccessibleMenuFields Contract;
	bool PlatformMiss = false;
};

#include "accessibility_menu_contract_readback.inc"

std::vector<TAccessibleMenuValue> ReadAccessibleMenu(TForm& Form, bool SeparatorOperands = false)
{
	const auto Window = Form.GetHandle();
	const auto Identities = MenuPlatformIdentities(Form);
	const auto Done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (!Done)
		throw std::runtime_error("Menu client event creation failed.");
	std::vector<TAccessibleMenuValue> Values;
	std::exception_ptr Error;
	std::thread Worker(
		[&]
		{
			const auto Initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			const auto Require = [&](HRESULT Code, const char* Operation, PROPERTYID Property = 0)
			{
				std::printf("MENU_CLIENT_OPERATION operation=%s index=%zu property=%ld hr=%08lx decimal=%ld\n", Operation, Values.size(), Property,
					static_cast<unsigned long>(Code), Code);
				std::fflush(stdout);
				if (FAILED(Code))
					throw std::system_error(static_cast<int>(Code), std::system_category(), "Menu client query");
			};
			try
			{
				Require(Initialized, "CoInitializeEx");
				using Microsoft::WRL::ComPtr;
				ComPtr<IAccessible> Bar;
				Require(AccessibleObjectFromWindow(Window, static_cast<DWORD>(OBJID_MENU), IID_PPV_ARGS(&Bar)), "AccessibleObjectFromWindow");
				VARIANT Self{}, RootRole{};
				Self.vt = VT_I4;
				Self.lVal = CHILDID_SELF;
				long RootCount = -1;
				const auto RoleCode = Bar->get_accRole(Self, &RootRole), CountCode = Bar->get_accChildCount(&RootCount);
				std::printf(
					"MENU_CLIENT_MSAA_ROOT window=%p object=%ld child=%ld accessible=%p role_hr=%08lx role_type=%u role=%ld count_hr=%08lx count=%ld\n",
					Window, OBJID_MENU, static_cast<long>(CHILDID_SELF), Bar.Get(), static_cast<unsigned long>(RoleCode), RootRole.vt, RootRole.lVal,
					static_cast<unsigned long>(CountCode), RootCount);
				VariantClear(&RootRole);
				ComPtr<IUIAutomation> Ui;
				Require(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Ui)), "CoCreateInstance");
				ComPtr<IUIAutomationCacheRequest> Cache;
				Require(Ui->CreateCacheRequest(&Cache), "CreateCacheRequest");
				for (const auto Id : { UIA_NamePropertyId, UIA_FullDescriptionPropertyId, UIA_AcceleratorKeyPropertyId, UIA_AccessKeyPropertyId,
						 UIA_ControlTypePropertyId, UIA_IsEnabledPropertyId })
					Require(Cache->AddProperty(Id), "AddProperty", Id);
				TreeScope Scope{};
				AutomationElementMode Mode{};
				const auto ScopeCode = Cache->get_TreeScope(&Scope), ModeCode = Cache->get_AutomationElementMode(&Mode);
				std::printf("MENU_CLIENT_CACHE window=%p cache=%p scope_hr=%08lx scope=%d mode_hr=%08lx mode=%d child=%ld\n", Window, Cache.Get(),
					static_cast<unsigned long>(ScopeCode), Scope, static_cast<unsigned long>(ModeCode), Mode, static_cast<long>(CHILDID_SELF));
				ComPtr<IUIAutomationElement> FormRoot;
				Require(Ui->ElementFromHandleBuildCache(Window, Cache.Get(), &FormRoot), "ElementFromHandleBuildCache");
				ComPtr<IUIAutomationTreeWalker> Walker;
				Require(Ui->get_ControlViewWalker(&Walker), "get_ControlViewWalker");
				ComPtr<IUIAutomationElement> Root, Candidate;
				Require(Walker->GetFirstChildElementBuildCache(FormRoot.Get(), Cache.Get(), &Candidate), "MenuBarFirstChildBuildCache");
				unsigned Visited = 0, Matches = 0;
				while (Candidate)
				{
					if (++Visited > 128)
						throw std::runtime_error("Menu bar navigation bound exceeded.");
					CONTROLTYPEID Type = 0;
					Require(Candidate->get_CurrentControlType(&Type), "MenuBarCandidateType", UIA_ControlTypePropertyId);
					std::printf("MENU_CLIENT_MENUBAR_CANDIDATE index=%u type=%d\n", Visited - 1, Type);
					if (Type == UIA_MenuBarControlTypeId)
					{
						Root = Candidate;
						++Matches;
					}
					ComPtr<IUIAutomationElement> Next;
					Require(Walker->GetNextSiblingElementBuildCache(Candidate.Get(), Cache.Get(), &Next), "MenuBarNextSiblingBuildCache");
					Candidate = std::move(Next);
				}
				std::printf("MENU_CLIENT_MENUBAR_ROUTE direct_children=%u matches=%u window=%p\n", Visited, Matches, Window);
				if (Matches != 1)
					throw std::runtime_error("The application menu bar is not unique under its Form.");
				ComPtr<IUIAutomationElement> Child;
				Require(Walker->GetFirstChildElementBuildCache(Root.Get(), Cache.Get(), &Child), "GetFirstChildElementBuildCache");
				while (Child)
				{
					if (Values.size() >= 128)
						throw std::runtime_error("Menu client child bound exceeded.");
					TAccessibleMenuValue V;
					const bool Observe = SeparatorOperands && Values.size() == 5;
					MENUITEMINFOW Before{ sizeof(Before) };
					Before.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID;
					const auto Native = Observe ? GetMenu(Window) : nullptr;
					const auto NativeCount = Observe ? GetMenuItemCount(Native) : 0;
					const auto NativeCode = Observe ? GetMenuItemInfoW(Native, 5, TRUE, &Before) : FALSE;
					const auto Text = [&](PROPERTYID Id)
					{
						VARIANT A{}, B{};
						Require(Child->GetCurrentPropertyValue(Id, &A), "GetCurrentPropertyValue", Id);
						Require(Child->GetCachedPropertyValue(Id, &B), "GetCachedPropertyValue", Id);
						std::printf("MENU_CLIENT_VARIANT index=%zu property=%ld current_type=%u cache_type=%u\n", Values.size(), Id, A.vt, B.vt);
						if (A.vt != VT_BSTR || B.vt != VT_BSTR)
							throw std::runtime_error("Menu client text type mismatch.");
						std::wstring Result(A.bstrVal ? A.bstrVal : L"", SysStringLen(A.bstrVal));
						const bool Same = Result == std::wstring_view(B.bstrVal ? B.bstrVal : L"", SysStringLen(B.bstrVal));
						VariantClear(&A);
						VariantClear(&B);
						if (!Same)
							throw std::runtime_error("Menu client cache mismatch.");
						return Result;
					};
					V.Name = Text(UIA_NamePropertyId);
					V.Description = Text(UIA_FullDescriptionPropertyId);
					V.Accelerator = Text(UIA_AcceleratorKeyPropertyId);
					V.AccessKey = Text(UIA_AccessKeyPropertyId);
					Require(Child->get_CurrentControlType(&V.Type), "get_CurrentControlType");
					BOOL Enabled = FALSE;
					Require(Child->get_CurrentIsEnabled(&Enabled), "get_CurrentIsEnabled");
					V.Enabled = Enabled != FALSE;
					SAFEARRAY* Runtime = nullptr;
					Require(Child->GetRuntimeId(&Runtime), "GetRuntimeId");
					V.Runtime = AccessibleClientRuntime(Runtime);
					SafeArrayDestroy(Runtime);
					ComPtr<IUIAutomationLegacyIAccessiblePattern> Legacy;
					Require(Child->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_PPV_ARGS(&Legacy)), "GetCurrentPatternAs");
					BSTR TextValue = nullptr;
					Require(Legacy->get_CurrentName(&TextValue), "get_CurrentName");
					V.LegacyName.assign(TextValue ? TextValue : L"", SysStringLen(TextValue));
					SysFreeString(TextValue);
					TextValue = nullptr;
					Require(Legacy->get_CurrentDescription(&TextValue), "get_CurrentDescription");
					V.LegacyDescription.assign(TextValue ? TextValue : L"", SysStringLen(TextValue));
					SysFreeString(TextValue);
					Require(Legacy->get_CurrentRole(&V.Role), "get_CurrentRole");
					Require(Legacy->get_CurrentState(&V.State), "get_CurrentState");
					if (Observe)
					{
						MENUITEMINFOW After{ sizeof(After) };
						After.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID;
						const auto AfterCode = GetMenuItemInfoW(Native, 5, TRUE, &After);
						VARIANT ChildId{}, Role{};
						ChildId.vt = VT_I4;
						ChildId.lVal = 6;
						BSTR Name = nullptr;
						const auto ProxyRoleCode = Bar->get_accRole(ChildId, &Role), NameCode = Bar->get_accName(ChildId, &Name);
						std::printf(
							"MENU_SEPARATOR_PROXY menu=%p child=6 count=%d native_before_ok=%d type=%x state=%x id=%u native_after_ok=%d after_type=%x after_state=%x after_id=%u msaa_role_hr=%08lx role_type=%u role=%ld name_hr=%08lx name=[%ls] uia_role=%lu uia_type=%d\n",
							Native, NativeCount, NativeCode, Before.fType, Before.fState, Before.wID, AfterCode, After.fType, After.fState, After.wID,
							static_cast<unsigned long>(ProxyRoleCode), Role.vt, Role.vt == VT_I4 ? Role.lVal : 0,
							static_cast<unsigned long>(NameCode), Name ? Name : L"", V.Role, V.Type);
						VariantClear(&Role);
						SysFreeString(Name);
					}
					Values.push_back(std::move(V));
					ComPtr<IUIAutomationElement> Next;
					Require(Walker->GetNextSiblingElementBuildCache(Child.Get(), Cache.Get(), &Next), "GetNextSiblingElementBuildCache");
					Child = std::move(Next);
				}
			}
			catch (...)
			{
				Error = std::current_exception();
			}
			if (SUCCEEDED(Initialized))
				CoUninitialize();
			SetEvent(Done);
		});
	const auto Start = GetTickCount64();
	while (WaitForSingleObject(Done, 0) != WAIT_OBJECT_0)
	{
		if (GetTickCount64() - Start > 10000)
		{
			std::fputs("MENU_CLIENT_TIMEOUT\n", stderr);
			ExitProcess(3);
		}
		WaitWithTestMessages(Done, 50);
	}
	Worker.join();
	CloseHandle(Done);
	if (Error)
		std::rethrow_exception(Error);
	ClassifyMenuReadback(Form, Values, Identities);
	return Values;
}

void AccessibilityMenus()
{
	using A = Detail::TCommandTestAccess;

	struct TAccessibleMenusTag
	{
	};

	TNativeFixtureLease<TAccessibleMenusTag> F;
	auto& Form = *F.Host();
	Form.SetAccessibleName(TExplicitAccessibleText{ L"Command window" });
	auto& Content = Form.Create<TButton>();
	Content.Parent = &Form;
	const auto Initial = A::AnnotationCounts();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Shortcut &item";
	Action.SetShortcut(TShortcut{ 'K', true });
	unsigned Updates = 0, Calls = 0;
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++Updates;
		});
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Calls;
		});
	auto& Menu = Form.Create<TMainMenu>();
	Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
	auto& Normal = Menu.AddItem(TMenuItemKind::Command);
	Normal.Caption = L"Normal &one";
	Normal.SetAccessibleName(TExplicitAccessibleText{ L"Authored name" });
	Normal.SetAccessibleDescription(TExplicitAccessibleText{ L"Authored description" });
	Normal.SetAccessibleRole(TAccessibleRole::Button);
	auto& Shortcut = Menu.AddItem(TMenuItemKind::Command);
	Shortcut.SetAction(TComponentRef<TAction>(Action));
	auto& Checked = Menu.AddItem(TMenuItemKind::Command);
	Checked.Caption = L"Checked";
	Checked.Checked = true;
	auto& Disabled = Menu.AddItem(TMenuItemKind::Command);
	Disabled.Caption = L"Disabled";
	Disabled.Enabled = false;
	auto& Submenu = Menu.AddItem(TMenuItemKind::Submenu);
	Submenu.Caption = L"Submenu";
	auto& Child = Submenu.AddItem(TMenuItemKind::Command);
	Child.Caption = L"Child";
	Child.SetAccessibleName(TExplicitAccessibleText{ L"Authored child" });
	auto& Separator = Menu.AddItem(TMenuItemKind::Separator);
	CHECK(A::AnnotationCounts().ServicesCreated == Initial.ServicesCreated);
	auto BeforePresentation = A::MenuPresentations();
	{
		TToolbarAccessibleBoundary Boundary("menu-hidden-creation");
		Form.Realize();
	}
	const auto AnnotationCounts = A::AnnotationCounts();
	std::printf("MENU_OWNER_ANNOTATIONS services=%llu sets=%llu lifetime_clears=%llu\n",
		static_cast<unsigned long long>(AnnotationCounts.ServicesCreated), static_cast<unsigned long long>(AnnotationCounts.Sets),
		static_cast<unsigned long long>(AnnotationCounts.LifetimeClears));
	const auto Native = Menu.GetHandle();
	const auto Id = Normal.GetNativeCommandId();
	const auto Read = [&](const char* Phase)
	{
		TToolbarAccessibleBoundary Boundary(Phase);
		const auto BeforeUpdates = Updates;
		const auto Pending = Detail::TNativeAccessibilityTestAccess::PendingCommands(Form);
		const bool Observe =
			std::string_view(Phase) == "initial" || std::string_view(Phase) == "separator-authored" || std::string_view(Phase) == "separator-auto";
		if (Observe)
		{
			const auto View = A::MenuAnnotationView(Form, Native, 6);
			for (const auto& Slot : View.Slots)
			{
				std::printf(
					"MENU_SEPARATOR_SLOT phase=%s menu=%p index=%zu child=%lu item=%llu kind=%u registered=%d registering=%d role_has=%d role=%ld name_has=%d name=[%ls]\n",
					Phase, Slot.Menu, Slot.Index, Slot.Child, static_cast<unsigned long long>(Slot.Item), static_cast<unsigned>(Slot.Kind),
					Slot.Registered, Slot.Registering, Slot.Role.has_value(), Slot.Role.value_or(0), Slot.Name.has_value(),
					Slot.Name ? Slot.Name->c_str() : L"");
			}
			std::printf(
				"MENU_SEPARATOR_SERVER phase=%s menu=%p child=6 compose_hr=%08lx role_hr=%08lx role_has=%d role_type=%u role=%ld name_hr=%08lx name_has=%d name_type=%u name=[%ls]\n",
				Phase, Native, static_cast<unsigned long>(View.Compose), static_cast<unsigned long>(View.RoleCode), View.HasRole, View.RoleType,
				View.Role, static_cast<unsigned long>(View.NameCode), View.HasName, View.NameType, View.Name.c_str());
			const auto Present = A::MenuPresentations();
			std::printf(
				"MENU_SEPARATOR_PRESENT phase=%s equal=%llu annotation_only=%llu changed=%llu superseded=%llu writes=%llu frames=%llu draws=%llu since_previous_read=1 install_work_not_counted=1\n",
				Phase, static_cast<unsigned long long>(Present.Equal - BeforePresentation.Equal),
				static_cast<unsigned long long>(Present.AnnotationOnly - BeforePresentation.AnnotationOnly),
				static_cast<unsigned long long>(Present.Changed - BeforePresentation.Changed),
				static_cast<unsigned long long>(Present.Superseded - BeforePresentation.Superseded),
				static_cast<unsigned long long>(Present.Writes - BeforePresentation.Writes),
				static_cast<unsigned long long>(Present.Frames - BeforePresentation.Frames),
				static_cast<unsigned long long>(Present.Draws - BeforePresentation.Draws));
		}
		auto V = ReadAccessibleMenu(Form, Observe);
		BeforePresentation = A::MenuPresentations();
		CHECK(V.size() == 6 && Updates == BeforeUpdates && Calls == 0 && Detail::TNativeAccessibilityTestAccess::PendingCommands(Form) == Pending);
		for (std::size_t I = 0; I < V.size(); ++I)
			std::printf("ACCESSIBILITY_MENU_VALUE phase=%s index=%zu name=[%ls] description=[%ls] accelerator=[%ls] role=%lu type=%d enabled=%d\n",
				Phase, I, V[I].Name.c_str(), V[I].Description.c_str(), V[I].Accelerator.c_str(), V[I].Role, V[I].Type, V[I].Enabled);
		if (V.size() != 6)
			throw TScenarioFailure{};
		return V;
	};
	auto V = Read("initial");
	CHECK(MenuAnnotationReadback(V, 0,
		[&](const auto& Observed)
		{
			return Observed.Name == L"Authored name" && Observed.LegacyName == Observed.Name;
		}));
	CHECK(MenuAnnotationReadback(V, 0,
		[&](const auto& Observed)
		{
			return Observed.Description == L"Authored description" && Observed.LegacyDescription == Observed.Description &&
				Observed.Role == ROLE_SYSTEM_PUSHBUTTON && Observed.Type == UIA_ButtonControlTypeId;
		}));
	CHECK(MenuAnnotationReadback(V, 1,
		[&](const auto& Observed)
		{
			return Observed.Name == L"Shortcut item" && Observed.Accelerator == L"Ctrl+K" && Observed.AccessKey == L"Alt+i";
		}));
	CHECK((V[2].State & STATE_SYSTEM_CHECKED) && !V[3].Enabled && (V[3].State & STATE_SYSTEM_UNAVAILABLE));
	CHECK(MenuAnnotationReadback(V, 4,
		[&](const auto& Observed)
		{
			return Observed.Role == ROLE_SYSTEM_MENUITEM;
		}));
	CHECK(MenuAnnotationReadback(V, 5,
		[&](const auto& Observed)
		{
			return Observed.Role == ROLE_SYSTEM_SEPARATOR && Observed.Type == UIA_SeparatorControlTypeId;
		}));
	MENUITEMINFOW SeparatorInfo{ sizeof(SeparatorInfo) };
	SeparatorInfo.fMask = MIIM_FTYPE;
	CHECK(GetMenuItemInfoW(Native, 5, TRUE, &SeparatorInfo) && (SeparatorInfo.fType & MFT_SEPARATOR));
	Separator.SetAccessibleRole(TAccessibleRole::Button);
	V = Read("separator-authored");
	CHECK(MenuAnnotationReadback(V, 5,
		[&](const auto& Observed)
		{
			return Observed.Role == ROLE_SYSTEM_PUSHBUTTON && Observed.Type == UIA_ButtonControlTypeId;
		}));
	Separator.SetAccessibleRole(TAccessibleRole::Auto);
	V = Read("separator-auto");
	CHECK(MenuAnnotationReadback(V, 5,
		[&](const auto& Observed)
		{
			return Observed.Role == ROLE_SYSTEM_SEPARATOR && Observed.Type == UIA_SeparatorControlTypeId;
		}));
	CHECK(GetMenuItemInfoW(Native, 5, TRUE, &SeparatorInfo) && (SeparatorInfo.fType & MFT_SEPARATOR));
	const auto Runtime = V[0].Runtime;
	CHECK(A::AnnotationCounts().ServicesCreated == Initial.ServicesCreated + 1);
	CHECK(!Detail::TNativeAccessibilityTestAccess::DomainCount(Normal) && !Detail::TNativeAccessibilityTestAccess::DomainCount(Shortcut));
	Normal.SetAccessibleName(TExplicitAccessibleText{ L"" });
	V = Read("empty");
	CHECK(MenuAnnotationReadback(V, 0,
		[&](const auto& Observed)
		{
			return Observed.Name.empty() && Observed.LegacyName.empty() && Observed.Runtime == Runtime;
		}));
	Normal.SetAccessibleName(TAutomaticAccessibleText{});
	Normal.SetAccessibleDescription(TAutomaticAccessibleText{});
	Normal.SetAccessibleRole(TAccessibleRole::Auto);
	V = Read("auto");
	CHECK(MenuAnnotationReadback(V, 0,
		[&](const auto& Observed)
		{
			return Observed.Name == L"Normal one" && Observed.Description.empty() && Observed.LegacyDescription.empty() &&
				Observed.Role == ROLE_SYSTEM_MENUITEM;
		}));
	CHECK(Menu.GetHandle() == Native && Normal.GetNativeCommandId() == Id);
	const auto UpdateOperands = [&](const char* Phase)
	{
		MENUBARINFO Bar{ sizeof(Bar) };
		SetLastError(0);
		const auto BarRead = GetMenuBarInfo(Form.GetHandle(), OBJID_MENU, 0, &Bar);
		const auto BarError = GetLastError();
		RECT ItemRect{ -101, -102, -103, -104 };
		SetLastError(0);
		const auto ItemRead = GetMenuItemRect(Form.GetHandle(), Menu.GetHandle(), 0, &ItemRect);
		const auto ItemError = GetLastError();
		const auto Pending = A::ObservePending(Form);
		const auto Deferred = F.App().GetLastDeferredFailure();
		std::printf(
			"MENU_UPDATE_OPERANDS phase=%s window=%p menu=%p attached=%p native_id=%u bar_ok=%d bar_error=%lu bar_menu=%p bar_rect=%ld,%ld,%ld,%ld item_ok=%d item_error=%lu item_rect=%ld,%ld,%ld,%ld revision=%llu epoch=%llu pending=%d failed=%d application_error=%d deferred_error=%d\n",
			Phase, Form.GetHandle(), Menu.GetHandle(), GetMenu(Form.GetHandle()), Normal.GetNativeCommandId(), BarRead, BarError, Bar.hMenu,
			Bar.rcBar.left, Bar.rcBar.top, Bar.rcBar.right, Bar.rcBar.bottom, ItemRead, ItemError, ItemRect.left, ItemRect.top, ItemRect.right,
			ItemRect.bottom, static_cast<unsigned long long>(Pending.Revision), static_cast<unsigned long long>(Pending.Epoch), Pending.Pending,
			Pending.Failed, bool(F.App().GetLastException()), bool(Deferred));
		std::fflush(stdout);
		if (const auto Error = F.App().GetLastException())
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::exception& E)
			{
				std::printf("MENU_UPDATE_APPLICATION_ERROR phase=%s what=[%s]\n", Phase, E.what());
			}
	};
	const auto Geometry = Form.GetGeometry();
	UpdateOperands("before-setters");
	Action.SetCaption(L"&Updated");
	Action.SetShortcut(TShortcut{ 'R', true, true });
	UpdateOperands("before-update");
	Actions.Update();
	const auto AfterUpdate = A::ObservePending(Form);
	std::printf("MENU_UPDATE_STAMP revision=%llu epoch=%llu pending=%d failed=%d\n", static_cast<unsigned long long>(AfterUpdate.Revision),
		static_cast<unsigned long long>(AfterUpdate.Epoch), AfterUpdate.Pending, AfterUpdate.Failed);
	try
	{
		V = Read("updated");
	}
	catch (...)
	{
		UpdateOperands("after-failed-query");
		throw;
	}
	UpdateOperands("after-query");
	CHECK(Form.GetGeometry() == Geometry);
	CHECK(MenuAnnotationReadback(V, 1,
		[&](const auto& Observed)
		{
			return Observed.Name == L"Updated" && Observed.Accelerator == L"Ctrl+Shift+R";
		}));
	CHECK(Menu.GetHandle() == Native && A::AnnotationCounts().ServicesCreated == Initial.ServicesCreated + 1 && !F.App().GetLastException() &&
		!F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_MENUS_PROXY authored=1 dual_description=1 shortcut_name=1 accelerator=1 explicit_empty=1 auto_clear=1 same_native=1 no_dcl_menu_peer=1 query_quiet=1");
}
