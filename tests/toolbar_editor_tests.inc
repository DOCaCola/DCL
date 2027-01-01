void ToolbarEditorWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto Path = Directory / L"toolbar-editor.dclForm";
	SaveFormFile(Path, ToolbarFixture::Document(true), ToolbarFixture::Catalog());
	Access::LoadFixture(S, Path);
	Access::Settle(S);
	const auto Source = ToolbarFixture::Document(true);
	const auto BarId = ReopenedId(Source, F.Snapshot().GetDocument(), ToolbarFixture::Bar);
	const auto BoundId = ReopenedId(Source, F.Snapshot().GetDocument(), ToolbarFixture::Bound);
	const auto LocalId = ReopenedId(Source, F.Snapshot().GetDocument(), ToolbarFixture::Local);
	const auto ButtonId = ReopenedId(Source, F.Snapshot().GetDocument(), ToolbarFixture::Button);
	const auto FirstId = ReopenedId(Source, F.Snapshot().GetDocument(), ActionFixture::First);
	auto Presentation = F.Session().BeginEdit("Effective Hint and Checked fixture");
	Presentation.SetProperties(
		FirstId, std::array{ TFormProperty{ "Hint", std::string("Effective hint\n") + std::string(600, 'x') }, TFormProperty{ "Checked", true } });
	Presentation.SetProperties(BoundId, std::array{ TFormProperty{ "Checked", false }, TFormProperty{ "Style", std::int64_t{ 2 } } });
	CHECK(F.Session().Commit(std::move(Presentation)));
	Access::Settle(S);
	F.Select(BoundId);
	const auto Saved = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount();
	CHECK(F.Row("Caption").Value == L"Dormant tool" && F.Row("ImageIndex").Editor == TPropertyEditorKind::Dialog);
	const auto NativeItem = Access::Preview(S).GetReference<TToolBarButton>(BoundId);
	CHECK(NativeItem.Get()->GetHint() == L"Effective hint\n" + std::wstring(600, L'x') && NativeItem.Get()->GetLocalHint() == L"Dormant hint" &&
		NativeItem.Get()->GetChecked() && !NativeItem.Get()->GetLocalChecked());
	F.Select(ButtonId);
	const auto NativeButton = Access::Preview(S).GetReference<TButton>(ButtonId);
	const auto Style = GetWindowLongPtrW(NativeButton.Get()->GetHandle(), GWL_STYLE);
	CHECK(NativeButton.Get()->GetHint() == L"Effective hint\n" + std::wstring(600, L'x') &&
		NativeButton.Get()->GetLocalHint() == L"Dormant button hint" && (Style & BS_TYPEMASK) == BS_PUSHBUTTON &&
		NativeSendMessage(NativeButton.Get()->GetHandle(), BM_GETCHECK, 0, 0) == BST_UNCHECKED);
	F.Select(BoundId);
	const auto Scene = Access::PreparedScene(S);
	CHECK(Scene.ToolbarItem && Scene.Fixed && !Scene.Eligible && Scene.Shape.GripCount == 0 && Scene.Shape.Count == 4);
	F.Click(K::ToolbarEditor);
	auto Editor = Access::ToolbarEditor(S, BarId);
	CHECK(Editor && Access::ToolbarEditorCount(S) == 1 && Access::ToolbarReady(*Editor.Get()));
	const auto Window = Editor.Get()->GetHandle();
	CHECK(GetWindow(Window, GW_OWNER) == S.GetHandle() && Editor.Get()->GetUseOwnerCommands() && !IsWindowVisible(Window));
	CommandGlyphOracle::CheckToolbar(Access::ToolbarCommands(*Editor.Get()),
		{ { 0, 7, "menu-add-item.ico" }, { 1, 8, "menu-add-separator.ico" }, { 2, 18, "command-check.ico" }, { 3, 19, "command-check-group.ico" },
			{ 4, 20, "command-dropdown.ico" }, { 5, 21, "command-popup.ico" }, { 7, 10, "menu-move-up.ico" }, { 8, 11, "menu-move-down.ico" },
			{ 10, 6, "delete.ico" } });
	auto& Preview = Access::ToolbarPreview(*Editor.Get());
	CHECK(Preview.GetMode() == TCreationMode::Design && Preview.GetItemCount() == 3 && Preview.GetImages() &&
		Preview.GetImages().Get()->GetCount() == 3);
	const auto R = Dcl::Detail::PixelBoundsToRect(Preview.GetItemRect(0).value());
	NativeSendMessage(Preview.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(R.left + 1, R.top + 1));
	Access::Settle(S);
	CHECK(Access::Selected(S) == LocalId && &F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == Undo);
	F.Type("Name", L"bad name");
	F.Click(K::ToolbarEditor);
	CHECK(Access::ToolbarEditorCount(S) == 1 && F.Grid("Name").HasPendingEdit());
	F.Cancel();
	const auto Click = [&](std::string_view Name)
	{
		auto& Commands = Access::ToolbarCommands(*Editor.Get());
		auto& Item = RequireComponent<TToolBarButton>(Commands, Name);
		std::size_t I = 0;
		while (I < Commands.GetItemCount() && &Commands.GetItem(I) != &Item)
			++I;
		const auto Cell = Dcl::Detail::PixelBoundsToRect(Commands.GetItemRect(I).value());
		const auto P = MAKELPARAM(Cell.left + 1, Cell.top + 1);
		NativeSendMessage(Commands.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, P);
		NativeSendMessage(Commands.GetHandle(), WM_LBUTTONUP, 0, P);
		Access::Settle(S);
	};
	Click("AddCheck");
	const auto Added = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), Added).Class == "TToolBarButton" &&
		std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Added), "Style")) == 2 && F.Session().GetUndoCount() == Undo + 1);
	Click("MoveUp");
	CHECK(Node(F.Snapshot().GetDocument(), BarId).Components[2] == Added);
	F.Click(K::Undo);
	F.Click(K::Redo);
	F.Type("Caption", L"Renamed check");
	F.Commit();
	Access::Settle(S);
	CHECK(Access::ToolbarNode(*Editor.Get(), Added).Get()->GetText().find(L"Renamed check") != std::wstring_view::npos);

	struct TTreeFailure
	{
		static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Armed = *reinterpret_cast<bool*>(Data);
			if (Message == TVM_INSERTITEMW && Armed)
			{
				Armed = false;
				return 0;
			}
			if (Message == WM_NCDESTROY)
				RemoveWindowSubclass(Window, Procedure, Id);
			return DefSubclassProc(Window, Message, W, L);
		}
	};

	auto& EditorTree = Access::ToolbarTree(*Editor.Get());
	auto& EditorTools = Access::ToolbarCommands(*Editor.Get());
	const auto DeferredBefore = Access::DeferredReceipts(S, TDeferredFailureSource::EditorPreview);
	bool Armed = true;
	CHECK(SetWindowSubclass(EditorTree.GetHandle(), TTreeFailure::Procedure, 0xDC7E, reinterpret_cast<DWORD_PTR>(&Armed)));
	const auto FaultUndo = F.Session().GetUndoCount();
	auto Fault = F.Session().BeginEdit("Committed toolbar editor view failure");
	const auto FaultItem = Fault.Insert("TToolBarButton", BarId, {}, "FaultTool");
	Fault.SetResultSelection(std::array<std::string_view, 1>{ FaultItem });
	CHECK(F.Session().Commit(std::move(Fault)));
	Access::Settle(S);
	CHECK(!Armed);
	CHECK(!Access::ToolbarReady(*Editor.Get()));
	CHECK(!EditorTree.HandleAllocated());
	CHECK(!EditorTools.HandleAllocated());
	CHECK(F.Session().GetUndoCount() == FaultUndo + 1);
	CHECK(Node(F.Snapshot().GetDocument(), FaultItem).Class == "TToolBarButton");
	CHECK(!F.App.GetLastException());
	CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::EditorPreview) == DeferredBefore + 1 && Editor.Get()->GetHandle() == Window);
	const auto FailureSource = F.Snapshot();
	DeferredDesignerPump(
		S,
		[&]
		{
			return Access::ToolbarReady(*Editor.Get()) && EditorTree.HandleAllocated() && EditorTools.HandleAllocated();
		},
		false);
	CHECK(Access::ToolbarReady(*Editor.Get()) && Editor.Get()->GetHandle() == Window && &F.Snapshot().GetDocument() == &FailureSource.GetDocument() &&
		F.Session().GetUndoCount() == FaultUndo + 1 && !F.App.GetLastException());
	F.Click(K::ToolbarEditor);
	CHECK(Access::ToolbarReady(*Editor.Get()) && EditorTree.HandleAllocated() && EditorTools.HandleAllocated() &&
		Access::ToolbarNode(*Editor.Get(), FaultItem) &&
		EditorTree.GetRoot(0).GetChildCount() == Node(F.Snapshot().GetDocument(), BarId).Components.size());
	const auto CloseSnapshot = F.Snapshot();
	const auto CloseUndo = F.Session().GetUndoCount();
	NativeSendMessage(Window, WM_CLOSE, 0, 0);
	Access::Settle(S);
	CHECK(!Editor && Access::ToolbarEditorCount(S) == 0 && !IsWindow(Window) && &F.Snapshot().GetDocument() == &CloseSnapshot.GetDocument() &&
		F.Session().GetUndoCount() == CloseUndo);
	F.Select(BarId);
	F.Click(K::ToolbarEditor);
	Editor = Access::ToolbarEditor(S, BarId);
	CHECK(Editor);
	F.Click(K::Delete);
	CHECK(!Editor && Access::ToolbarEditorCount(S) == 0);
	F.Click(K::Undo);
	F.Select(BarId);
	F.Click(K::ToolbarEditor);
	Editor = Access::ToolbarEditor(S, BarId);
	CHECK(Editor);
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	Access::Settle(S);
	CHECK(!Editor && Access::ToolbarEditorCount(S) == 0 && !F.App.GetLastException());
}
