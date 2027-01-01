void MenuWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	auto& Canvas = Access::Canvas(S);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	auto& Clip = *TTestClipboardScope::Current;
	Clip.Clear();
	auto Seed = F.Session().BeginEdit("Menu fixture");
	const auto List = Seed.Insert("TActionList", F.Root(), {}, "Actions");
	const auto Action = Seed.Insert("TAction", List, {}, "Apply", false,
		std::array{ TFormProperty("Caption", std::string("Apply")), TFormProperty("Shortcut", std::string("Ctrl+A")) });
	const auto Main = Seed.Insert("TMainMenu", F.Root(), {}, "MainMenu");
	const auto File = Seed.Insert(
		"TMenuItem", Main, {}, "File", false, std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("&File")) });
	const auto Bound = Seed.Insert("TMenuItem", File, {}, "ApplyItem", false,
		std::array{ TFormProperty("Caption", std::string("Local Apply")), TFormProperty("Action", TDocumentReference(Action)) });
	const auto Sep = Seed.Insert("TMenuItem", File, {}, "Separator", false, std::array{ TFormProperty("Kind", std::int64_t{ 1 }) });
	const auto Sub = Seed.Insert("TMenuItem", File, {}, "Tools", false,
		std::array{ TFormProperty("Kind", std::int64_t{ 2 }), TFormProperty("Caption", std::string("Tools")) });
	const auto Local = Seed.Insert("TMenuItem", Sub, {}, "Local", false,
		std::array{ TFormProperty("Caption", std::string("Local")), TFormProperty("Enabled", false), TFormProperty("Checked", true) });
	Seed.SetEventSymbol(Bound, "OnClick", "LatentClick");
	Seed.SetEventSymbol(Local, "OnClick", "LocalClick");
	Seed.SetEventSymbol(Main, "OnOpening", "Opening");
	Seed.SetProperties(
		F.Root(), std::array{ TFormProperty("ActionList", TDocumentReference(List)), TFormProperty("MainMenu", TDocumentReference(Main)) });
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto NativeRoot = [&]
	{
		return Access::Preview(S).GetRoot().GetHandle();
	};
	const auto Click = [&](const std::string& Id)
	{
		auto Item = Access::Preview(S).GetReference<TMenuItem>(Id);
		auto R = Detail::TDesignTestAccess::MenuCell(Canvas, *Item.Get());
		POINT P{ R.left + 1, R.top + 1 };
		CHECK(R.right > R.left && R.bottom > R.top);
		SetLastError(0);
		const auto Map = MapWindowPoints(Canvas.GetHandle(), NativeRoot(), &P, 1);
		CHECK(Map || !GetLastError());
		NativeSendMessage(NativeRoot(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
		Access::Settle(S);
	};
	const auto Choose = [&](std::string_view Id, std::string_view Name, std::wstring_view Token)
	{
		F.Select(Id);
		CHECK(Grid.SelectRow("property:" + std::string(Name)) && Grid.BeginEdit());
		const auto Choices = Grid.ResolveChoices(Grid.GetSelectedKey());
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& C)
			{
				return C.Token == Token;
			});
		CHECK(At != Choices.end());
		auto* Editor = dynamic_cast<Dcl::Detail::TGridPickEdit*>(Grid.GetEditControl());
		CHECK(Editor);
		Editor->SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
		NativeSendMessage(Editor->GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		Access::Settle(S);
	};
	auto& Toolbox = F.Control<TListView>("Toolbox");
	auto& Tray = F.Control<TListView>("ComponentTray");
	CHECK(Toolbox.FindItem("TMainMenu") && !Toolbox.FindItem("TMenuItem") && Tray.FindItem(Main) && !Tray.FindItem(File));
	CHECK(Access::BrowserNode(S, File).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, Main).GetIdentity() &&
		Access::BrowserNode(S, Bound).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, File).GetIdentity());
	CHECK(Access::BrowserNode(S, Bound).Get()->GetImageIndex() != Access::BrowserNode(S, Sep).Get()->GetImageIndex() &&
		Access::BrowserNode(S, Sub).Get()->GetImageIndex() != Access::BrowserNode(S, Sep).Get()->GetImageIndex());
	auto& Projection = F.Control<TComboBox>("BrowserProjection");
	NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, 1, 0);
	NativeSendMessage(
		S.GetHandle(), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Projection.GetHandle()));
	CHECK(Access::BrowserNode(S, Local).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, Sub).GetIdentity());
	F.Select(Sub);
	CHECK(F.Row("Action").ReadOnly);
	Access::InspectorPage(S, true);
	CHECK(F.Row("OnClick").ReadOnly);
	Access::InspectorPage(S, false);
	F.Select(Bound);
	CHECK(!F.Row("Action").ReadOnly);
	Access::InspectorPage(S, true);
	CHECK(!F.Row("OnClick").ReadOnly);
	Access::InspectorPage(S, false);
	F.Select(Bound);
	CHECK(F.Row("Caption").Value == L"Local Apply" && F.Row("Owner").Value == L"File : Menu Item");
	const auto Saved = F.Snapshot();
	F.Session().PrepareSavedMarker(Saved).Publish();
	const auto History = F.Session().GetUndoCount();
	Click(File);
	CHECK(Access::Selected(S) == File && Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels == 1 &&
		&F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History && !F.Session().IsContentModified());
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	Access::Settle(S);
	CHECK(Access::Selected(S) == Bound);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	Access::Settle(S);
	CHECK(Access::Selected(S) == Sep);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	Access::Settle(S);
	CHECK(Access::Selected(S) == Sub);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	Access::Settle(S);
	CHECK(Access::Selected(S) == Local && Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels == 2);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(S);
	CHECK(Access::Selected(S) == Local && &F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	Access::Settle(S);
	CHECK(!Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels && !GetMenu(NativeRoot()));
	unsigned Forbidden = 0;
	auto PreviewMenu = Access::Preview(S).GetReference<TMainMenu>(Main);
	auto PreviewItem = Access::Preview(S).GetReference<TMenuItem>(Bound);
	auto PreviewAction = Access::Preview(S).GetReference<TAction>(Action);
	PreviewMenu.Get()->GetOnOpening().BindRuntime(Access::Preview(S).GetRoot(),
		[&](TComponent&)
		{
			++Forbidden;
		});
	PreviewItem.Get()->GetOnClick().BindRuntime(Access::Preview(S).GetRoot(),
		[&](TComponent&)
		{
			++Forbidden;
		});
	PreviewAction.Get()->GetOnExecute().BindRuntime(Access::Preview(S).GetRoot(),
		[&](TComponent&)
		{
			++Forbidden;
		});
	PreviewMenu.Get()->GetOnOpening().Invoke();
	PreviewItem.Get()->GetOnClick().Invoke();
	CHECK(!PreviewAction.Get()->Execute());
	Click(File);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(S);
	CHECK(!Forbidden && !PreviewMenu.Get()->GetHandle() && !PreviewItem.Get()->GetNativeCommandId());
	NativeSendMessage(Canvas.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	F.Select(Bound);
	F.Type("Name", L"bad-name");
	const auto Refused = F.Snapshot();
	const auto RH = F.Session().GetUndoCount();
	Click(File);
	CHECK(Grid.HasPendingEdit() && Access::Selected(S) == Bound && &F.Snapshot().GetDocument() == &Refused.GetDocument() &&
		F.Session().GetUndoCount() == RH && !Detail::TDesignTestAccess::MenuGeometry(Canvas).Panels);
	F.Cancel();
	F.Type("Name", L"RenamedItem");
	const auto BeforeAccept = F.Session().GetUndoCount();
	Click(File);
	CHECK(!Grid.HasPendingEdit() && Node(F.Snapshot().GetDocument(), Bound).Name == "RenamedItem" && F.Session().GetUndoCount() == BeforeAccept + 1 &&
		Access::Selected(S) == Bound);
	Click(File);
	CHECK(Access::Selected(S) == File);
	F.Select(Bound);
	const auto KindBefore = F.Snapshot();
	Choose(Bound, "Kind", L"2");
	CHECK(Grid.HasPendingEdit() && Grid.GetError().find(L"Action") != std::wstring_view::npos &&
		&F.Snapshot().GetDocument() == &KindBefore.GetDocument());
	F.Cancel();
	Choose(Sub, "Kind", L"0");
	CHECK(Grid.HasPendingEdit() && &F.Snapshot().GetDocument() == &KindBefore.GetDocument());
	F.Cancel();
	Choose(F.Root(), "MainMenu", L"");
	CHECK(!Grid.HasPendingEdit() && !GetMenu(NativeRoot()) && !Detail::TDesignTestAccess::MenuGeometry(Canvas).StripHeight);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Bound), "Action")).Id == Action);
	F.Click(K::Undo);
	CHECK(Detail::TDesignTestAccess::MenuGeometry(Canvas).StripHeight > 0);
	F.Select(Main);
	const auto BeforeAdd = F.Session().GetUndoCount();
	F.Click(K::AddItem);
	const auto Added = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), Added).Class == "TMenuItem" && F.Session().GetUndoCount() == BeforeAdd + 1);
	const auto Order = F.Snapshot();
	F.Click(K::MoveUp);
	CHECK(Node(F.Snapshot().GetDocument(), Main).Components.front() == Added &&
		F.Snapshot().GetDocument().GetData().ZOrder == Order.GetDocument().GetData().ZOrder);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Order.GetDocument());
	F.Click(K::Redo);
	F.Click(K::AddSeparator);
	const auto AddedSeparator = Access::Selected(S);
	CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), AddedSeparator), "Kind")) == 1);
	F.Click(K::AddSubmenu);
	const auto AddedSubmenu = Access::Selected(S);
	F.Click(K::AddItem);
	const auto Child = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), AddedSubmenu).Components == std::vector<std::string>{ Child });
	F.Select(AddedSubmenu);
	F.Click(K::Copy);
	F.Select(File);
	F.Click(K::Paste);
	const auto Copy = Access::Selected(S);
	CHECK(Copy != AddedSubmenu && Access::BrowserNode(S, Copy).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, File).GetIdentity());
	F.Select(Main);
	const auto Bytes = Clip.Bytes();
	const auto CopyBefore = F.Snapshot();
	F.Click(K::Copy);
	CHECK(Clip.Bytes() != Bytes && Clip.Bytes().find("\"externalReferences\"") != std::string::npos);
	CHECK(&F.Snapshot().GetDocument() == &CopyBefore.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ Main, List });
	Access::Settle(S);
	const auto CutBefore = F.Snapshot();
	const auto CutHistory = F.Session().GetUndoCount();
	F.Click(K::Cut);
	CHECK(!Clip.Bytes().empty() && &F.Snapshot().GetDocument() == &CutBefore.GetDocument() && F.Session().GetUndoCount() == CutHistory &&
		F.Status().find(L"copied but not cut") != std::wstring::npos);
	const auto FormBytes = WriteForm(F.Snapshot().GetDocument(), Catalog());
	CHECK(WriteForm(ReadForm(FormBytes, Catalog()), Catalog()) == FormBytes);
	Clip.Clear();
	CHECK(!F.App.GetLastException());
}
