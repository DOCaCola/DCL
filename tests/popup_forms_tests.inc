void PopupLoadingAndModel()
{
	const auto C = PopupFixture::Catalog();
	const auto Source = NormalizeForm(PopupFixture::Document(), C);
	TUiContext Ui;
	TApplication App(Ui);
	auto Loaded = LoadForm(Ui, Source);
	const auto P = Loaded.GetReference<TContextMenu>(PopupFixture::Menu);
	const auto B = Loaded.GetReference<TButton>(ToolbarFixture::Button);
	const auto I = Loaded.GetReference<TToolBarButton>(ToolbarFixture::Local);
	CHECK(Loaded.GetRoot().GetContextMenu().GetIdentity() == P.GetIdentity() && B.Get()->GetContextMenu().GetIdentity() == P.GetIdentity() &&
		I.Get()->GetDropDownMenu().GetIdentity() == P.GetIdentity());
	CHECK(I.Get()->GetStyle() == TToolBarButtonStyle::DropDown && P.Get()->GetItemCount() == 3 && !P.Get()->GetHandle());
	CHECK(CaptureForm(Loaded).GetDocument() == Source);
	TFormLoadOptions O;
	O.Components = Dcl::GetBuiltinFormComponents();
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, PopupFixture::Document(true), O);
	CHECK(!Design.GetReference<TContextMenu>(PopupFixture::Menu).Get()->GetHandle() &&
		Design.GetSource() == NormalizeForm(PopupFixture::Document(true), C) &&
		Throws<TFormCaptureError>(
			[&]
			{
				CaptureForm(Design);
			}));
	const auto DPopup = Design.GetReference<TContextMenu>(PopupFixture::Menu);
	auto Other = LoadForm(Ui, Source, O);
	const auto DButton = Design.GetReference<TButton>(ToolbarFixture::Button);
	const auto DTool = Design.GetReference<TToolBarButton>(ToolbarFixture::Bound);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			DButton.Get()->SetContextMenu(Other.GetReference<TContextMenu>(PopupFixture::Menu));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			DButton.Get()->SetAction(Other.GetReference<TAction>(ActionFixture::First));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			DTool.Get()->SetAction(Other.GetReference<TAction>(ActionFixture::First));
		}));
	CHECK(DButton.Get()->GetContextMenu().GetIdentity() == DPopup.GetIdentity() &&
		DTool.Get()->GetAction().GetIdentity() == Design.GetReference<TAction>(ActionFixture::First).GetIdentity());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Design.GetRoot().SetActionList({});
		}));
	CHECK(Design.GetRoot().GetActionList().GetIdentity() == Design.GetReference<TActionList>(ActionFixture::List).GetIdentity());
	const auto Identity = P.GetIdentity();
	Loaded.GetRoot().Erase(*P.Get());
	CHECK(!P && B.Get()->GetContextMenu().GetIdentity() == Identity && I.Get()->GetDropDownMenu().GetIdentity() == Identity);
	const auto Deleted = CaptureForm(Loaded).GetDocument();
	B.Get()->SetContextMenu({});
	I.Get()->SetDropDownMenu({});
	Loaded.GetRoot().SetContextMenu({});
	CHECK(Deleted.GetData().Nodes.size() == Source.GetData().Nodes.size() - 5);
	CHECK(Deleted == CaptureForm(Loaded).GetDocument());
	TEditingSessionOptions Options;
	Options.InitiallySaved = true;
	TEditingSession S(Source, C, Options);
	const std::array<std::string_view, 2> Selected{ ToolbarFixture::Button, ToolbarFixture::Local };
	S.Select(Selected);
	const auto Saved = S.GetSnapshot();
	CHECK(Throws<TFormError>(
		[&]
		{
			auto E = S.BeginEdit("Refuse popup deletion");
			E.Delete(std::array<std::string_view, 1>{ PopupFixture::Menu });
			S.Commit(std::move(E));
		}));
	CHECK(&S.GetSnapshot().GetDocument() == &Saved.GetDocument() && !S.GetUndoCount() && !S.IsContentModified() &&
		std::equal(S.GetSelection().begin(), S.GetSelection().end(), Selected.begin(), Selected.end()));
	CHECK(!CopyComponents(S).ExternalReferences.empty());
	auto Clear = S.BeginEdit("Explicit popup clear and delete");
	for (const auto Id : { ActionFixture::Root, ToolbarFixture::Button })
		Clear.SetProperties(Id, std::array{ TFormProperty("ContextMenu", TDocumentReference{}) });
	Clear.SetProperties(ToolbarFixture::Local, std::array{ TFormProperty("DropDownMenu", TDocumentReference{}) });
	Clear.Delete(std::array<std::string_view, 1>{ PopupFixture::Menu });
	CHECK(S.Commit(std::move(Clear)));
	CHECK(S.Undo() && S.GetSnapshot().GetDocument() == Saved.GetDocument() && !S.IsContentModified() && S.Redo());
	CHECK(S.Undo());
	std::vector<std::string_view> Roots(0);
	for (const auto& Id : Source.GetData().Nodes.front().Components)
		Roots.push_back(Id);
	S.Select(Roots);
	const auto Bundle = CopyComponents(S);
	CHECK(ReadFragment(WriteFragment(Bundle, C), C).Nodes.size() == Source.GetData().Nodes.size() - 1);
	const auto ClosedBefore = S.GetSnapshot();
	const auto ClosedUndo = S.GetUndoCount();
	const auto ClosedSelection = std::vector<std::string>(S.GetSelection().begin(), S.GetSelection().end());
	const auto ClientSize = std::get<TFormGeometry>(Loaded.GetRoot().GetGeometry()).ClientSize;
	CHECK(!Loaded.GetRoot().GetNativeBounds());
	CHECK(Throws<TFormError>(
		[&]
		{
			PasteComponents(S, Bundle, ActionFixture::Root, ClientSize.Width, ClientSize.Height, ActionFixture::Root);
		}));
	CHECK(&S.GetSnapshot().GetDocument() == &ClosedBefore.GetDocument() && S.GetUndoCount() == ClosedUndo &&
		std::equal(S.GetSelection().begin(), S.GetSelection().end(), ClosedSelection.begin(), ClosedSelection.end()));
	auto Locals = Source;
	for (auto& N : Locals.GetData().Nodes)
		for (auto& V : N.Properties)
			if (V.Name == "Action")
				V.Value = TDocumentReference{};
	TEditingSession LocalSession(Locals, C, Options);
	LocalSession.Select(std::array<std::string_view, 4>{ ToolbarFixture::Bar, ToolbarFixture::Button, PopupFixture::Menu, ToolbarFixture::Images });
	const auto LocalBefore = LocalSession.GetSnapshot();
	const auto LocalSelection = std::vector<std::string>(LocalSession.GetSelection().begin(), LocalSession.GetSelection().end());
	const auto Fragment = ReadFragment(WriteFragment(CopyComponents(LocalSession), C), C);
	CHECK(PasteComponents(LocalSession, Fragment, ActionFixture::Root, ClientSize.Width, ClientSize.Height, ActionFixture::Root));
	std::string PopupId, BarId, PastedButtonId;
	const auto& Pasted = LocalSession.GetSnapshot().GetDocument();
	const auto Find = [&](std::string_view Id) -> const TFormNode&
	{
		for (const auto& N : Pasted.GetData().Nodes)
			if (N.Id == Id)
				return N;
		throw std::logic_error("Missing pasted popup bundle node.");
	};
	for (const auto& Id : LocalSession.GetSelection())
	{
		const auto& N = Find(Id);
		if (N.Class == "TContextMenu")
			PopupId = Id;
		else if (N.Class == "TToolBar")
			BarId = Id;
		else if (N.Class == "TButton")
			PastedButtonId = Id;
	}
	CHECK(!PopupId.empty() && PopupId != PopupFixture::Menu && !BarId.empty() && !PastedButtonId.empty());
	const auto Reference = [&](const TFormNode& N, std::string_view Name) -> std::optional<std::string>
	{
		for (const auto& P : N.Properties)
			if (P.Name == Name)
				return std::get<TDocumentReference>(P.Value).Id;
		throw std::logic_error("Missing pasted reference.");
	};
	CHECK(Reference(Find(PastedButtonId), "ContextMenu") == PopupId && Reference(Find(Find(BarId).Components[0]), "DropDownMenu") == PopupId &&
		Find(PopupId).Components.size() == 3);
	CHECK(LocalSession.Undo() && &LocalSession.GetSnapshot().GetDocument() == &LocalBefore.GetDocument() && !LocalSession.IsContentModified() &&
		std::equal(LocalSession.GetSelection().begin(), LocalSession.GetSelection().end(), LocalSelection.begin(), LocalSelection.end()) &&
		LocalSession.Redo());
	CHECK(!App.GetLastException());
}
