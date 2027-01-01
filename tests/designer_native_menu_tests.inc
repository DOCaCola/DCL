#define MENU_ROUTE_CHECK(E)                                                                                                                          \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TDesignerMenuRoutes
{
	static constexpr UINT StepMessage = WM_APP + 0x6D4;
	static constexpr int Finished = 74113, Failed = 74114;
	TFixture& F;
	TDesignerShell& Shell;
	HWND Window;
	std::string Button;
	TDocumentSnapshot Authored;
	std::size_t History;
	unsigned Step = 0;
	bool Completed = false;
	std::exception_ptr Error;
	HWND ContextFocus = nullptr, ContextActive = nullptr;

	TDesignerMenuRoutes(TFixture& Fixture)
		: F(Fixture)
		, Shell(*F.Shell)
		, Window(Shell.GetHandle())
		, Button(Access::Selected(Shell))
		, Authored(F.Snapshot())
		, History(F.Session().GetUndoCount())
	{
	}

	void Next()
	{
		MENU_ROUTE_CHECK(PostMessageW(Window, StepMessage, 0, 0));
	}

	void MainRoute()
	{
		// F10 enters menu mode, the mnemonic opens Edit from the menu bar and
		// Enter chooses its first command, Undo.
		auto& Bar = Access::MainMenuBar(Shell);
		auto& Undo = Access::MenuItem(Shell, K::Undo);
		auto& Edit = dynamic_cast<TActionClientItem&>(*Undo.GetOwner());
		TActionPopupInput Input(Window,
			[&]() -> TActionClients&
			{
				return Edit;
			});
		Input.Choose = std::wstring(Undo.EffectiveCaption());
		Input.Inspect = [&](TActionClients& Items)
		{
			MENU_ROUTE_CHECK(!IsWindowVisible(Window));
			MENU_ROUTE_CHECK(&Items.GetItem(0) == &Undo && Undo.CanExecute());
			MENU_ROUTE_CHECK(Undo.GetAction().GetIdentity() == Access::CommandAction(Shell, K::Undo).GetIdentity());
			MENU_ROUTE_CHECK(Shell.GetNativePopupActive());
		};
		// The window hides its mnemonic underlines, as after activation by the
		// mouse, unless the system always shows keyboard cues. Entering menu
		// mode from the keyboard shows them.
		BOOL Cues = FALSE;
		MENU_ROUTE_CHECK(SystemParametersInfoW(SPI_GETKEYBOARDCUES, 0, &Cues, 0));
		const auto Hidden = [&]
		{
			return (SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) != 0;
		};
		SendMessageW(Window, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEACCEL), 0);
		MENU_ROUTE_CHECK(Cues || Hidden());
		NativeSendMessage(Window, WM_KEYDOWN, VK_F10, 0);
		MENU_ROUTE_CHECK(Bar.GetHotItem() == &Bar.ActionBar.Get()->GetItem(0) && !Hidden());
		NativeSendMessage(Window, WM_CHAR, L'e', 0);
		Input.Check();
		MENU_ROUTE_CHECK(Input.Opened == 1 && Input.Destroyed == 1 && !Input.PopupWindow && !Bar.GetHotItem());
		std::printf("7T_DESIGNER_MENU route=main_edit action_popups=%u destroyed=%u hidden_owner=1\n", Input.Opened, Input.Destroyed);
	}

	void ContextRoute()
	{
		MENU_ROUTE_CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1 && F.Session().GetUndoCount() == 0);
		F.Click(K::Redo);
		MENU_ROUTE_CHECK(F.Snapshot().GetDocument() == Authored.GetDocument());
		F.Select(Button);
		F.Click(K::ToggleInspector);
		MENU_ROUTE_CHECK(!Access::Tool(Shell, 2).GetVisible());
		TDesignerContextInput Input(Shell);
		Input.Choose = L"&Properties";
		Input.Inspect = [&](TActionClients& Items)
		{
			MENU_ROUTE_CHECK(&Items == Access::ContextMenu(Shell).ActionBar.Get() && !IsWindowVisible(Shell.GetHandle()));
		};
		auto& Preview = *Access::Preview(Shell).GetReference<TWinControl>(Button).Get();
		POINT Point{ 10, 10 };
		MENU_ROUTE_CHECK(ClientToScreen(Preview.GetHandle(), &Point));
		NativeSendMessage(Preview.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Preview.GetHandle()), MAKELPARAM(Point.x, Point.y));
		Input.Check();
		MENU_ROUTE_CHECK(Input.Opened == 1 && Input.Entered == 1 && Input.Destroyed == 1 && !Input.PopupWindow);
		ContextFocus = GetFocus();
		ContextActive = GetActiveWindow();
		std::printf("7T_DESIGNER_MENU route=context action_popups=%u destroyed=%u hidden_owner=1\n", Input.Opened, Input.Destroyed);
	}

	void ToolbarRoute()
	{
		MENU_ROUTE_CHECK(F.Snapshot().GetDocument() == Authored.GetDocument() && F.Session().GetUndoCount() == History);
		MENU_ROUTE_CHECK(Access::Tool(Shell, 2).GetVisible());
		MENU_ROUTE_CHECK(!IsWindowVisible(Shell.GetHandle()) && GetFocus() == ContextFocus && GetActiveWindow() == ContextActive);
		F.Path(Directory / L"designer-menu-save.dclForm");
		auto& Toolbar = F.Control<TToolBar>("Toolbar");
		std::size_t SaveIndex = 0;
		for (; SaveIndex < Toolbar.GetItemCount(); ++SaveIndex)
			if (Toolbar.GetItem(SaveIndex).GetAction().GetIdentity() == Access::CommandAction(Shell, K::Save).GetIdentity())
				break;
		MENU_ROUTE_CHECK(SaveIndex < Toolbar.GetItemCount());
		auto& Save = Toolbar.GetItem(SaveIndex);
		MENU_ROUTE_CHECK(Save.GetStyle() == TToolBarButtonStyle::DropDown);
		auto& Popup = *Save.GetDropDownMenu().Get();
		TNativeMenuInput Input(Shell.GetHandle(),
			[&]() -> TContextMenu&
			{
				return Popup;
			});
		Input.Inspect = [&](HMENU Menu)
		{
			MENU_ROUTE_CHECK(Menu == Popup.GetHandle() && GetMenuItemCount(Menu) == 2 && !IsWindowVisible(Shell.GetHandle()));
			MENU_ROUTE_CHECK(Popup.GetItem(1).GetAction().GetIdentity() == Access::CommandAction(Shell, K::SaveAs).GetIdentity());
			Input.Choose = TNativeMenuInput::Caption(Menu, 1);
		};
		const auto Rectangle = Dcl::Detail::PixelBoundsToRect(Toolbar.GetItemRect(SaveIndex).value());
		const auto Point = MAKELPARAM(Rectangle.right - 2, (Rectangle.top + Rectangle.bottom) / 2);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONUP, 0, Point);
		Input.Check();
		MENU_ROUTE_CHECK(Input.Opened == 1 && Input.Entered == 1 && Input.Destroyed == 1 && !Input.PopupWindow);
		std::printf("7T_DESIGNER_MENU route=toolbar_save native_tracks=%u destroyed=%u hidden_owner=1\n", Input.Opened, Input.Destroyed);
	}

	void Finish()
	{
		const auto Path = Fs::absolute(Directory / L"designer-menu-save.dclForm");
		MENU_ROUTE_CHECK(F.Snapshot().GetDocument() == Authored.GetDocument() && F.Session().GetUndoCount() == History);
		MENU_ROUTE_CHECK(!F.Session().IsContentModified() && Access::Path(Shell) == Path);
		MENU_ROUTE_CHECK(ReadFormFile(Path, Catalog()) == Authored.GetDocument());
		MENU_ROUTE_CHECK(!Shell.GetNativePopupActive() && !Shell.GetDialogActive() && !F.App.GetLastException());
		Completed = true;
		std::puts(
			"7T_DESIGNER_MENU_COMMANDS undo=delivered properties=exposed hidden_focus=preserved save_as=saved document_preserved=1 product_loop=1");
		PostQuitMessage(Finished);
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Proof = *reinterpret_cast<TDesignerMenuRoutes*>(Data);
		if (Message == StepMessage)
		{
			try
			{
				switch (Proof.Step++)
				{
					case 0:
						Proof.MainRoute();
						Proof.Next();
						break;
					case 1:
						Proof.ContextRoute();
						Proof.Next();
						break;
					case 2:
						Proof.ToolbarRoute();
						Proof.Next();
						break;
					case 3:
						Proof.Finish();
						break;
				}
			}
			catch (...)
			{
				Proof.Error = std::current_exception();
				PostQuitMessage(Failed);
			}
			return 0;
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void DesignerNativeMenuRoutes()
{
	TFixture F;
	F.Place();
	TDesignerMenuRoutes Proof(F);
	MENU_ROUTE_CHECK(Node(Proof.Authored.GetDocument(), Proof.Button).Class == "TButton" && Proof.History == 1);
	MENU_ROUTE_CHECK(SetWindowSubclass(Proof.Window, TDesignerMenuRoutes::Procedure, 0x7D4, reinterpret_cast<DWORD_PTR>(&Proof)));
	Proof.Next();
	const auto Result = F.App.Run(*F.Shell);
	if (Proof.Error)
		std::rethrow_exception(Proof.Error);
	MENU_ROUTE_CHECK(Result == TDesignerMenuRoutes::Finished && Proof.Completed && !F.App.GetLastException());
}

#undef MENU_ROUTE_CHECK
