class TRibbonPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Ribbon::Fields FormFields;

	void ConfigureExample() override
	{
		using G = Dcl::Detail::TCommandGlyph;
		window = MakeComponent<TForm>(TConstructionContext(GetContext()));
		window->Caption = L"Morning edition - Publishing desk";
		window->SetGeometry(TFormGeometry{ { 120, 120 }, { WideDesk, 480 } });
		manager = &window->Create<TActionManager>();
		const std::array glyphs{ G::Save, G::New, G::Check, G::Copy, G::Browse, G::MoveUp };
		manager->Images = TComponentRef<TImageList>(Dcl::Detail::CreateCommandImages(*window, "Commands", glyphs));
		manager->ColorMap = TComponentRef<TActionBarColorMap>(window->Create<TFlatLightColorMap>());
		ribbon = &window->Create<TRibbon>();
		ribbon->ActionManager = TComponentRef<TActionManager>(*manager);
		ribbon->Align = TAlign::Top;
		ribbon->Parent = window.get();
		auto& home = ribbon->AddPage(L"Home");
		home.KeyTip = L"H";
		auto& review = ribbon->AddPage(L"Review");
		review.KeyTip = L"R";
		auto& view = ribbon->AddPage(L"View");
		view.KeyTip = L"V";
		auto& file = Header<TRibbonApplicationMenuBar>().AddItem();
		file.Caption = L"File";
		file.KeyTip = L"F";
		auto& quick = Header<TRibbonQuickAccessToolbar>();
		save = &Action(L"Save draft", L"Draft saved", 0);
		Link(file, *save, L"S");
		Link(quick, *save, L"1").ShowCaption = false;
		auto& newDraft = Action(L"New draft", L"New draft started", 1);
		Link(file, newDraft, L"N");
		Link(quick, newDraft, L"2").ShowCaption = false;
		auto& publish = *Group(home, L"Edition", L"E", 1, 150).GetActionBar().Get();
		auto& publishNow = Action(L"Publish", L"Edition published", 2);
		auto& split = Link(publish, publishNow, L"P");
		Link(split, Action(L"Publish proof", L"Proof published", 4), L"P");
		Link(split, Action(L"Publish final", L"Final edition published", 2), L"F");
		auto& draft = *Group(home, L"Draft", L"D", 3, 150).GetActionBar().Get();
		Link(draft, newDraft, L"N");
		Link(draft, *save, L"S");
		Link(draft, Action(L"Duplicate draft", L"Working copy created", 3), L"C");
		auto& proofs = *Group(review, L"Proofing", L"P", 2, 220).GetActionBar().Get();
		Link(proofs, Action(L"Approve proof", L"Proof approved", 2), L"A");
		auto& send = proofs.AddItem();
		send.Caption = L"Send for review";
		send.KeyTip = L"S";
		Link(send, Action(L"Copy desk", L"Sent to the copy desk", 3), L"C");
		Link(send, Action(L"Art desk", L"Sent to the art desk", 4), L"A");
		auto& layoutGroup = Group(home, L"Page setup", L"L", 2, 210);
		auto& layout = *layoutGroup.GetActionBar().Get();
		auto& choice = window->Create<TRibbonComboBox>();
		choice.SetItems(std::array<std::wstring_view, 3>{ L"Morning", L"Afternoon", L"Weekend" }, 0);
		choice.Parent = &layoutGroup;
		auto& edition = layout.AddItem();
		edition.Caption = L"Edition";
		edition.KeyTip = L"E";
		edition.Control = TComponentRef<TWinControl>(choice);
		choice.GetOnSelectionChange().BindRuntime(*this,
			[this, &choice](TComponent& sender)
			{
				window->Caption = std::wstring(choice.GetCaption()) + L" edition - Publishing desk";
				Log(sender, L"OnSelectionChange", choice.GetCaption());
			});
		auto& tools = *Group(view, L"Workspace", L"W", 2, 200).GetActionBar().Get();
		auto& fold = manager->Add();
		fold.Caption = L"Minimize ribbon";
		fold.ImageIndex = 5;
		// Ctrl+F1 toggles Minimized as well.
		fold.GetOnExecute().BindRuntime(*this,
			[this](TComponent& sender)
			{
				ribbon->Minimized = !ribbon->Minimized;
				Log(sender, L"OnExecute", RibbonState());
			});
		Link(tools, fold, L"M");
		Link(quick, fold, L"3").ShowCaption = false;
		document = &window->Create<TTextEdit>();
		document->Multiline = true;
		document->VerticalScroll = true;
		document->Border = false;
		document->Text = L"MORNING EDITION\r\n\r\nCity desk: the harbour bridge reopens on Monday after six weeks of repairs.\r\n\r\n"
						 L"Use the ribbon to publish, proof or send the draft. Press F10 to show the key tips.";
		document->Parent = window.get();
		document->Align = TAlign::Client;
		status = &window->Create<TStatusBar>();
		status->SimplePanel = true;
		status->SimpleText = L"Draft ready";
		status->Parent = window.get();
		status->Align = TAlign::Bottom;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		ribbon->Minimized = OptionChecked();
		Log(sender, L"OnClick", RibbonState());
	}

	// A page collapses its last groups first when the ribbon gets too narrow for them. Each collapsed group becomes one button.
	void Handle_NarrowDeskClick(TComponent& sender)
	{
		const bool narrow = static_cast<TCheckBox&>(sender).Checked;
		auto geometry = std::get<TFormGeometry>(window->GetGeometry());
		geometry.ClientSize.Width = narrow ? NarrowDesk : WideDesk;
		window->SetGeometry(geometry);
		Log(sender, L"OnClick", narrow ? L"The desk is narrow, its last groups collapse" : L"The desk is wide, every group is expanded");
	}

	void Handle_OpenDeskClick(TComponent&)
	{
		window->ShowModal(HostForm());
		Control<TCheckBox>("Views.Example.Options.Option").Checked = ribbon->Minimized;
	}

protected:
	static constexpr int WideDesk = 860;
	static constexpr int NarrowDesk = 340;

	const wchar_t* RibbonState() const
	{
		return ribbon->Minimized ? L"Ribbon minimized" : L"Ribbon expanded";
	}

	template<class T>
	TActionBarItem& Header()
	{
		auto& commands = manager->AddActionBar();
		auto& bar = window->Create<T>();
		bar.ActionBar = TComponentRef<TActionBarItem>(commands);
		bar.Parent = ribbon;
		return commands;
	}

	TRibbonGroup& Group(Dcl::TRibbonPage& page, const wchar_t* title, const wchar_t* tip, int rows, int width)
	{
		auto& g = page.AddGroup(title);
		g.Rows = rows;
		g.KeyTip = tip;
		g.SetGeometry(TChildGeometry{ { 0, 0 }, width, 88 });
		auto& bar = manager->AddActionBar();
		g.ActionBar = TComponentRef<TActionBarItem>(bar);
		return g;
	}

	TAction& Action(const wchar_t* caption, const wchar_t* result, int image)
	{
		auto& a = manager->Add();
		a.Caption = caption;
		a.ImageIndex = image;
		a.Hint = caption;
		a.GetOnExecute().BindRuntime(*this,
			[this, result](TComponent& sender)
			{
				status->SimpleText = result;
				Demo<TLabel>("Spec").Caption = result;
				Log(sender, L"OnExecute", result);
			});
		return a;
	}

	static TActionClientItem& Link(TActionClients& bar, TAction& action, const wchar_t* tip)
	{
		auto& item = bar.AddItem();
		item.Action = TComponentRef<TAction>(action);
		item.KeyTip = tip;
		return item;
	}

	TComponentPtr<TForm> window;
	TActionManager* manager{};
	TRibbon* ribbon{};
	TAction* save{};
	TTextEdit* document{};
	TStatusBar* status{};
};
