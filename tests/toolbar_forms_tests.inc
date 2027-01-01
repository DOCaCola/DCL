void ToolbarLoading()
{
	TUiContext Ui;
	TApplication App(Ui);
	const auto C = ToolbarFixture::Catalog();
	const auto Source = NormalizeForm(ToolbarFixture::Document(), C);
	auto Loaded = LoadForm(Ui, Source);
	auto& Root = Loaded.GetRoot();
	const auto Bar = Loaded.GetReference<TToolBar>(ToolbarFixture::Bar);
	const auto Linked = Loaded.GetReference<TButton>(ToolbarFixture::Button);
	const auto Bound = Loaded.GetReference<TToolBarButton>(ToolbarFixture::Bound);
	const auto Action = Loaded.GetReference<TAction>(ActionFixture::First);
	CHECK(Bar && Bound && Linked && Bar.Get()->GetItemCount() == 3 && Bar.Get()->GetItem(1).GetIdentity() == Bound.GetIdentity());
	CHECK(Bound.Get()->GetCaption() == L"Run" && Bound.Get()->GetLocalCaption() == L"Dormant tool" && Linked.Get()->GetCaption() == L"Run" &&
		Linked.Get()->GetLocalCaption() == L"Dormant button");
	CHECK(!Linked.Get()->GetLocalEnabled() && Linked.Get()->GetEnabled());
	Root.Realize();
	const auto Captured = CaptureForm(Loaded);
	CHECK(Captured.GetDocument() == Source);
	const auto Menu = Root.GetMainMenu();
	Root.SetMainMenu({});
	Root.SetActionList({});
	CHECK(Throws<TFormError>(
		[&]
		{
			CaptureForm(Loaded);
		}));
	Root.SetActionList(Action.Get()->GetActionList());
	Root.SetMainMenu(Menu);
	const auto Again = CaptureForm(Loaded);
	CHECK(Again.GetDocument() == Source);
	Bound.Get()->SetAction({});
	Linked.Get()->SetAction({});
	CHECK(Bound.Get()->GetCaption() == L"Dormant tool" && Linked.Get()->GetCaption() == L"Dormant button" && !Linked.Get()->GetEnabled());
	const auto Cleared = CaptureForm(Loaded);
	auto Restored = LoadForm(Ui, Cleared.GetDocument());
	CHECK(Restored.GetReference<TButton>(ToolbarFixture::Button).Get()->GetLocalHint() == L"Dormant button hint");
	CHECK(!App.GetLastException());
}
