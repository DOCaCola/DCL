void StatusLoadingAndModel()
{
	{
		auto Document = StatusFixture::Document();
		auto& Data = Document.GetData();
		TFormNode Child;
		Child.Id = "00000000000000000000000000000003";
		Child.Class = "TToolBar";
		Child.Name = "Commands";
		Child.HasParent = true;
		Child.Parent = TDocumentReference(StatusFixture::Bar);
		Data.Nodes.front().Components.push_back(Child.Id);
		Data.Nodes[1].Properties.front().Value = TFormStatusBarPanelCollection(
			std::array{ TFormStatusBarPanel{ "", 120, TStatusBarPanelKind::Normal, TStatusBarPanelBevel::None, Child.Id }, TFormStatusBarPanel{} });
		Data.ZOrder.back().Children = { Child.Id };
		Data.Nodes.push_back(Child);
		const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
		const auto Bytes = WriteForm(Document, Catalog);
		CHECK(Bytes.find("Commands") != Bytes.npos);
		TUiContext Ui;
		TApplication App(Ui);
		auto Loaded = LoadForm(Ui, ReadForm(Bytes, Catalog));
		auto& Form = Loaded.GetRoot();
		auto& Bar = dynamic_cast<TStatusBar&>(Form.GetComponent(0));
		auto& Tool = dynamic_cast<TToolBar&>(Form.GetComponent(1));
		CHECK(Bar.GetPanel(0).Control.Get() == &Tool && !Tool.GetTabStop());
		CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
		Tool.SetTabStop(true);
		const auto WithTab = CaptureForm(Loaded);
		const auto Authored = WriteForm(WithTab.GetDocument(), Catalog);
		CHECK(Authored != Bytes && Authored.find("\"TabStop\"") != Authored.npos);
		auto Reopened = LoadForm(Ui, ReadForm(Authored, Catalog));
		CHECK(Reopened.GetReference<TToolBar>(Child.Id).Get()->GetTabStop());
		auto& Images = Form.Create<TImageList>();
		Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
		Tool.SetImages(TComponentRef<TImageList>(Images));
		Tool.SetShowCaptions(true);
		auto& Button = Tool.AddItem(TToolBarButtonStyle::Push);
		Button.SetLocalCaption(L"Open");
		Button.SetLocalImageIndex(0);
		Form.Realize();
		Bar.AutoSize();
		Microsoft::WRL::ComPtr<IAccessible> Accessible;
		CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Bar, IID_PPV_ARGS(&Accessible)) == S_OK && Accessible);
		const auto Children = Detail::TAccessibilityAccess::Peer(Bar)->Children(0);
		CHECK(Children.size() == 2 && Children.front().Owner.Get() == &Tool && Children.front().Part == 0);
		const auto Before = Tool.GetNativeBounds().value();
		CHECK(Before.Width == Bar.GetPanelRect(0)->Width && Before.Height > 0);
		Bar.SetPanelWidth(0, 170);
		CHECK(Tool.GetNativeBounds()->Width > Before.Width);
		CHECK(Tool.GetTabStop() && !Bar.GetTabStop());
		Bar.SetSimplePanel(true);
		CHECK(Detail::TAccessibilityAccess::Peer(Bar)->Children(0).empty());
		CHECK(Tool.GetVisible() && !(GetWindowLongPtrW(Tool.GetHandle(), GWL_STYLE) & WS_VISIBLE));
		Bar.SetSimplePanel(false);
		CHECK(GetWindowLongPtrW(Tool.GetHandle(), GWL_STYLE) & WS_VISIBLE);
		CHECK(!App.GetLastException());
	}

	const auto Catalog = StatusFixture::Catalog();
	const auto Source = NormalizeForm(StatusFixture::Document(), Catalog);
	TUiContext Ui;
	TApplication App(Ui);
	auto Loaded = LoadForm(Ui, Source);
	const auto Bar = Loaded.GetReference<TStatusBar>(StatusFixture::Bar);
	CHECK(Bar && Bar.Get()->GetPanelCount() == 2);
	Loaded.GetRoot().Realize();
	CHECK(!IsWindowVisible(Loaded.GetRoot().GetHandle()));
	CHECK(CaptureForm(Loaded).GetDocument() == Source);
	Bar.Get()->Caption = L"stored only";
	Bar.Get()->SetPanelText(0, L"Latest message");
	Bar.Get()->SetSizeGrip(false);
	Bar.Get()->SetSimpleText(L"Help");
	Bar.Get()->SetSimpleBevel(TStatusBarPanelBevel::None);
	Bar.Get()->SetSimplePanel(true);
	auto Panel = Bar.Get()->GetPanel(1);
	Panel.Bevel = TStatusBarPanelBevel::Raised;
	Bar.Get()->SetPanel(1, Panel);
	const auto Captured = CaptureForm(Loaded);
	const auto& Node = Captured.GetDocument().GetData().Nodes[1];
	CHECK(std::none_of(Node.Properties.begin(), Node.Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Caption";
		}));
	const auto Panels = std::find_if(Node.Properties.begin(), Node.Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Panels";
		});
	CHECK(Panels != Node.Properties.end() && std::get<TFormStatusBarPanelCollection>(Panels->Value).GetPanel(0).Text == "Latest message");
	CHECK(Captured.GetDocument().GetData().Nodes[1].Class == "TStatusBar");
	auto Restored = LoadForm(Ui, Captured.GetDocument());
	CHECK(Restored.GetReference<TStatusBar>(StatusFixture::Bar).Get()->GetPanel(0).Text == L"Latest message");
	const auto Bytes = WriteForm(Captured.GetDocument(), Catalog);
	auto FromFile = LoadForm(Ui, ReadForm(Bytes, Catalog));
	auto* Saved = FromFile.GetReference<TStatusBar>(StatusFixture::Bar).Get();
	CHECK(!Saved->SizeGrip && Saved->SimplePanel && Saved->SimpleText == L"Help" && Saved->SimpleBevel == TStatusBarPanelBevel::None);
	CHECK(Saved->GetPanel(1).Bevel == TStatusBarPanelBevel::Raised);
	auto Bad = StatusFixture::Document();
	Bad.GetData().Nodes[1].Properties.emplace_back("Caption", std::string("refused"));
	try
	{
		LoadForm(Ui, Bad);
		CHECK(false);
	}
	catch (const TFormError& E)
	{
		CHECK(E.GetDiagnostic().Code == TFormErrorCode::UnknownProperty);
	}
	TFormLoadOptions Options;
	Options.Components = Dcl::GetBuiltinFormComponents();
	Options.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, StatusFixture::Document(true), Options);
	CHECK(Design.GetReference<TStatusBar>(StatusFixture::Bar));
	CHECK(Throws<TFormCaptureError>(
		[&]
		{
			CaptureForm(Design);
		}));
	TEditingSessionOptions EditingOptions;
	EditingOptions.InitiallySaved = true;
	TEditingSession Session(Source, Catalog, EditingOptions);
	Session.Select(std::array<std::string_view, 1>{ StatusFixture::Bar });
	const auto Before = Session.GetSnapshot();
	const auto Fragment = CopyComponents(Session), Roundtrip = ReadFragment(WriteFragment(Fragment, Catalog), Catalog);
	CHECK(Roundtrip.Nodes.size() == 1 && Roundtrip.Nodes[0].Class == "TStatusBar");
	CHECK(std::none_of(Roundtrip.Nodes[0].Properties.begin(), Roundtrip.Nodes[0].Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Caption";
		}));
	CHECK(PasteComponents(Session, Roundtrip, StatusFixture::Root, 640, 480, StatusFixture::Root));
	CHECK(Session.GetSelection().size() == 1 && Session.GetSelection()[0] != StatusFixture::Bar);
	const auto& Pasted = Session.GetSnapshot().GetDocument().GetData().Nodes.back();
	CHECK(Pasted.Class == "TStatusBar" && Pasted.Events.empty());
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Before.GetDocument() && !Session.IsContentModified() && Session.Redo());
	CHECK(!App.GetLastException());
	std::printf("7J_STATUS_MODEL loaded=1 latest_capture=1 caption_absent=1 caption_load_refused=1 fragments=1 paste_remap=1 history=1\n");
}
