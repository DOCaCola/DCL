void ContextWorkflow(TFixture& F)
{
	F.Click(K::New);
	CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 1 && !Access::QuestionPending(*F.Shell));
	const auto Root = F.Root();
	auto Edit = F.Session().BeginEdit("Context fixture");
	const auto P = Edit.Insert("TPanel", Root, Root, "Panel", true);
	const auto Q = Edit.Insert("TPanel", Root, Root, "Panel", true,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
				Geometry.Position.X = 220;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto A = Edit.Insert("TButton", Root, P, "Button", true);
	const auto B = Edit.Insert("TButton", Root, P, "Button", true);
	const auto C = Edit.Insert("TButton", Root, P, "Button", true);
	const auto X = Edit.Insert("TButton", Root, Q, "Button", true);
	const auto Y = Edit.Insert("TButton", Root, Q, "Button", true);
	const auto Data = Edit.Insert("TComponent", Root, {}, "Data", true);
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(*F.Shell);
	const auto Select = [&](std::initializer_list<std::string_view> Ids)
	{
		F.Session().Select(std::span(Ids.begin(), Ids.size()));
		Access::Settle(*F.Shell);
	};
	const auto Rows = [&](std::string_view Parent)
	{
		for (const auto& Group : F.Snapshot().GetDocument().GetData().ZOrder)
			if (Group.Container == Parent)
				return Group.Children;
		throw std::logic_error("Missing order.");
	};
	const auto Action = [&](const char* Name) -> TAction&
	{
		return RequireComponent<TAction>(RequireComponent<TActionList>(*F.Shell, "Commands"), Name);
	};
	Select({ C, A, X });
	const auto Original = F.Snapshot();
	F.Session().PrepareSavedMarker(Original).Publish();
	const auto History = F.Session().GetUndoCount();
	CHECK(Action("BringFront").GetEnabled());
	F.Click(K::BringFront);
	CHECK(Rows(P) == std::vector<std::string>({ B, A, C }) && Rows(Q) == std::vector<std::string>({ Y, X }));
	auto& Projection = F.Control<TComboBox>("BrowserProjection");
	NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, 1, 0);
	NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
		reinterpret_cast<LPARAM>(Projection.GetHandle()));
	const auto ParentNode = Access::BrowserNode(*F.Shell, P);
	CHECK(ParentNode.Get()->GetChildCount() == 3 && ParentNode.Get()->GetChild(0).GetIdentity() == Access::BrowserNode(*F.Shell, B).GetIdentity() &&
		ParentNode.Get()->GetChild(1).GetIdentity() == Access::BrowserNode(*F.Shell, A).GetIdentity() &&
		ParentNode.Get()->GetChild(2).GetIdentity() == Access::BrowserNode(*F.Shell, C).GetIdentity());
	CHECK(F.Session().GetUndoCount() == History + 1 &&
		std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end()) == std::vector<std::string>({ C, A, X }));
	CHECK(!Action("BringFront").GetEnabled());
	const auto Front = F.Snapshot();
	F.Click(K::BringFront);
	CHECK(F.Session().GetUndoCount() == History + 1);
	CHECK(Node(Front.GetDocument(), A).Parent == Node(Original.GetDocument(), A).Parent &&
		Front.GetDocument().GetData().Nodes[0].Components == Original.GetDocument().GetData().Nodes[0].Components);
	auto PW = Access::Preview(*F.Shell).GetReference<TWinControl>(P).Get()->GetHandle();
	CHECK(GetTopWindow(PW) == Access::Preview(*F.Shell).GetReference<TWinControl>(C).Get()->GetHandle());
	CHECK(GetWindow(GetTopWindow(PW), GW_HWNDNEXT) == Access::Preview(*F.Shell).GetReference<TWinControl>(A).Get()->GetHandle());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && !F.Session().IsContentModified());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Front.GetDocument());
	F.Click(K::SendBack);
	CHECK(Rows(P) == std::vector<std::string>({ A, C, B }) && Rows(Q) == std::vector<std::string>({ X, Y }));
	CHECK(!Action("SendBack").GetEnabled() && F.Session().GetUndoCount() == History + 2);
	const auto Ordered = F.Snapshot();
	const auto Path = Directory / L"context-order.dclForm";
	Write(Path, Ordered.GetDocument());
	CHECK(ReadFormFile(Path, Catalog()) == Ordered.GetDocument());
	Select({ A, Data });
	CHECK(!Action("BringFront").GetEnabled() && !Action("SendBack").GetEnabled());
	Select({ Root, A });
	CHECK(!Action("Delete").GetEnabled() && !Action("BringFront").GetEnabled());
	Select({ P, A });
	F.Click(K::Delete);
	CHECK(F.Snapshot().GetDocument() == Ordered.GetDocument() && F.Session().GetUndoCount() == History + 2);
	Select({ P, A, B, C });
	F.Click(K::Delete);
	CHECK(F.Snapshot().GetDocument().GetData().Nodes.size() == 5);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Ordered.GetDocument());
	Select({ A, C });
	F.Click(K::Delete);
	CHECK(F.Session().GetUndoCount() == History + 3);
	CHECK(std::none_of(F.Snapshot().GetDocument().GetData().Nodes.begin(), F.Snapshot().GetDocument().GetData().Nodes.end(),
		[&](const auto& N)
		{
			return N.Id == A || N.Id == C;
		}));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Ordered.GetDocument());
	Select({ B, X });
	TDesignerContextInput Menu(*F.Shell);
	Menu.Inspect = [&](TActionClients& Items)
	{
		CHECK(!IsWindowVisible(F.Shell->GetHandle()));
		CHECK(Items.GetComponentCount() == 13);
		CHECK(TDesignerContextInput::Caption(Items, 3) == L"Select 'Panel2'" && TDesignerContextInput::Caption(Items, 4) == L"Select 'Form1'");
		for (std::size_t I : { 6, 7 })
			CHECK(Items.GetItem(I).CanExecute());
		CHECK(!Items.GetItem(8).CanExecute());
	};
	const auto ContextAt = [&](const std::string& Id)
	{
		auto& W = *Access::Preview(*F.Shell).GetReference<TWinControl>(Id).Get();
		POINT Point{ 10, 10 };
		CHECK(ClientToScreen(W.GetHandle(), &Point));
		NativeSendMessage(W.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(W.GetHandle()), MAKELPARAM(Point.x, Point.y));
		Menu.Check();
		if (F.Shell)
			Access::Settle(*F.Shell);
	};
	const auto CancelHistory = F.Session().GetUndoCount();
	const auto CancelDocument = F.Snapshot().GetDocument();
	{
		auto& W = *Access::Preview(*F.Shell).GetReference<TWinControl>(C).Get();
		NativeSendMessage(W.GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(10, 10));
		NativeSendMessage(W.GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(10, 10));
		Menu.Check();
		Access::Settle(*F.Shell);
	}
	CHECK(Menu.Opened == 1 && Access::Selected(*F.Shell) == X && F.Session().GetSelection().size() == 2 && !F.Shell->GetNativePopupActive());
	CHECK(Menu.Cancelled == 1 && Menu.Destroyed == 1 && !Menu.PopupWindow && F.Session().GetUndoCount() == CancelHistory &&
		F.Snapshot().GetDocument() == CancelDocument);
	Menu.Inspect = {};
	Menu.Choose = L"Select 'Panel2'";
	ContextAt(C);
	if (Menu.Opened != 2 || Access::Selected(*F.Shell) != Q || F.Session().GetSelection().size() != 1)
	{
		Access::ContextGateFailure(*F.Shell);
		std::fprintf(stderr, "CONTEXT_OUTCOME primary=%s expected=%s size=%zu nodes=%zu history=%zu document_equal=%d%c",
			Access::Selected(*F.Shell).c_str(), Q.c_str(), F.Session().GetSelection().size(), F.Snapshot().GetDocument().GetData().Nodes.size(),
			F.Session().GetUndoCount(), F.Snapshot().GetDocument() == Ordered.GetDocument(), 10);
		for (const auto& Id : F.Session().GetSelection())
			std::fprintf(stderr, "CONTEXT_SELECTION %s%c", Id.c_str(), 10);
	}
	CHECK(Menu.Opened == 2 && Access::Selected(*F.Shell) == Q && F.Session().GetSelection().size() == 1);
	Menu.Choose = L"";
	Select({ Root });
	ContextAt(C);
	CHECK(Menu.Opened == 3 && Menu.Destroyed == 3 && Menu.Cancelled == 2 && !Menu.PopupWindow && Access::Selected(*F.Shell) == B);
	F.Type("Geometry.width", L"invalid");
	const auto Invalid = F.Snapshot();
	ContextAt(B);
	CHECK(Menu.Opened == 3 && Access::Selected(*F.Shell) == B && F.Snapshot().GetDocument() == Invalid.GetDocument());
	F.Cancel();
	Select({ C });
	NativeSendMessage(Access::Canvas(*F.Shell).GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(Access::Selected(*F.Shell) == P);
	NativeSendMessage(Access::Canvas(*F.Shell).GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(Access::Selected(*F.Shell) == Root);
	const auto RootHistory = F.Session().GetUndoCount();
	NativeSendMessage(Access::Canvas(*F.Shell).GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(F.Session().GetUndoCount() == RootHistory && Access::Selected(*F.Shell) == Root);
	Select({ C });
	DesignerToolboxInput(*F.Shell, "TButton");
	NativeSendMessage(Access::Canvas(*F.Shell).GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(Access::Armed(*F.Shell).empty() && Access::Selected(*F.Shell) == C);
	const auto Active = GetActiveWindow(), Focus = GetFocus();
	CHECK(!IsWindowVisible(F.Shell->GetHandle()));
	F.Click(K::ToggleInspector);
	CHECK(!Access::Tool(*F.Shell, 2).GetVisible());
	F.Click(K::Properties);
	CHECK(Access::Tool(*F.Shell, 2).GetVisible() && GetActiveWindow() == Active && GetFocus() == Focus);
	F.Click(K::ToggleInspector);
	Menu.Choose = L"&Properties";
	ContextAt(B);
	CHECK(Menu.Opened == 4 && Access::Tool(*F.Shell, 2).GetVisible() && GetActiveWindow() == Active && GetFocus() == Focus);
	CHECK(Menu.PassedDisabled);
	std::printf("CONTEXT_DISABLED_NAVIGATION passed=%d%c", Menu.PassedDisabled, 10);
	Menu.Choose = L"";
	Select({ Data });
	const auto DataHistory = F.Session().GetUndoCount();
	NativeSendMessage(Access::Canvas(*F.Shell).GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Access::Canvas(*F.Shell).GetHandle()), -1);
	CHECK(Menu.Opened == 4 && F.Session().GetUndoCount() == DataHistory);
	Select({ B });
	Menu.CloseFromInspection = true;
	Menu.Inspect = [&](TActionClients&)
	{
		auto Change = F.Session().BeginEdit("External while tracking");
		Change.Rename(C, "Changed");
		CHECK(F.Session().Commit(std::move(Change)));
	};
	const auto ExternalHistory = F.Session().GetUndoCount();
	ContextAt(C);
	CHECK(Menu.Opened == 5 && F.Session().GetUndoCount() == ExternalHistory + 1 && Node(F.Snapshot().GetDocument(), C).Name == "Changed" &&
		!F.Shell->GetNativePopupActive());
	Menu.Inspect = [&](TActionClients&)
	{
		Select({ Q });
	};
	const auto BeforeSelection = F.Snapshot();
	const auto SelectionHistory = F.Session().GetUndoCount();
	ContextAt(B);
	CHECK(Menu.Opened == 6 && Access::Selected(*F.Shell) == Q && F.Snapshot().GetDocument() == BeforeSelection.GetDocument() &&
		F.Session().GetUndoCount() == SelectionHistory && !Menu.PopupWindow && !F.Shell->GetNativePopupActive());
	auto Labels = F.Session().BeginEdit("Duplicate visual ancestor names");
	Labels.MoveOwner(P, Q);
	Labels.SetParent(P, Q);
	Labels.Rename(P, "Panel");
	Labels.Rename(Q, "Panel");
	CHECK(F.Session().Commit(std::move(Labels)));
	Access::Settle(*F.Shell);
	Menu.CloseFromInspection = false;
	Menu.Inspect = [&](TActionClients& Items)
	{
		CHECK(TDesignerContextInput::Caption(Items, 3) == L"Select 'Form1/Panel/Panel : Panel'");
		CHECK(TDesignerContextInput::Caption(Items, 4) == L"Select 'Form1/Panel : Panel'");
		CHECK(TDesignerContextInput::Caption(Items, 5) == L"Select 'Form1'");
	};
	ContextAt(B);
	CHECK(Menu.Opened == 7);
	Menu.CloseFromInspection = true;
	TDocumentSnapshot Replacement;
	std::size_t ReplacementHistory = 0;
	Menu.Inspect = [&](TActionClients&)
	{
		F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
		F.Click(K::New);
		Replacement = F.Snapshot();
		ReplacementHistory = F.Session().GetUndoCount();
	};
	ContextAt(B);
	CHECK(Menu.Opened == 8 && Replacement.GetDocument().GetData().Nodes.size() == 1 && F.Snapshot().GetDocument() == Replacement.GetDocument() &&
		F.Session().GetUndoCount() == ReplacementHistory && !Menu.PopupWindow && !F.Shell->GetNativePopupActive());
	CHECK(!IsWindowVisible(F.Shell->GetHandle()));
	Menu.Inspect = [&](TActionClients&)
	{
		CHECK(!IsWindowVisible(F.Shell->GetHandle()));
		F.Shell.reset();
	};
	ContextAt(F.Root());
	CHECK(Menu.Opened == 9 && !F.Shell && !Menu.PopupWindow && !F.App.GetLastException());
}
