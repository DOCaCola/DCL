class TActionMenusPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_ActionMenus::Fields FormFields;

	void ConfigureExample() override
	{
		auto& m = Demo<TActionManager>("Manager");
		m.ColorMap = TComponentRef<TActionBarColorMap>(Demo<TFlatLightColorMap>("Flat"));
		auto& bar = m.AddActionBar();
		Fill(bar, m);
		Demo<TActionToolBar>("Bar").ActionBar = TComponentRef<TActionBarItem>(bar);
		auto& pop = m.AddActionBar();
		for (size_t i = 0; i < bar.GetComponentCount(); ++i)
			pop.AddItem().Action = bar.GetItem(i).Action;
		Demo<TPopupActionBar>("Popup").ActionBar = TComponentRef<TActionBarItem>(pop);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TActionManager>("Manager").ColorMap = TComponentRef<TActionBarColorMap>(
			enabled ? static_cast<TActionBarColorMap&>(Demo<TTwilightColorMap>("Twilight")) : Demo<TFlatLightColorMap>("Flat"));
		Log(sender, L"OnClick", enabled ? L"Use twilight colors on" : L"Use twilight colors off");
	}

	// HintShortCuts is an application setting. While it is on, the short hint of a command adds its shortcut, as in "Publish (Ctrl+Shift+P)".
	void Handle_HintShortCutsClick(TComponent& sender)
	{
		const bool shown = static_cast<TCheckBox&>(sender).Checked;
		TApplication(GetContext()).HintShortCuts = shown;
		Log(sender, L"OnClick", shown ? L"Hints show shortcuts" : L"Hints without shortcuts");
	}

	void Fill(TActionClients& clients, TActionManager& manager)
	{
		struct TCommand
		{
			const wchar_t* Caption;
			const wchar_t* Help;
			int ImageIndex;
			TShortcut Shortcut;
		};

		// The hint holds a short part for the tooltip and a long part for the status line, separated by a vertical bar.
		for (const auto [cap, help, image, shortcut] : { TCommand{ L"Save draft", L"Keep the article as a draft", 0, TShortcut{ 'S', true, true } },
				 TCommand{ L"Publish", L"Send the article to the web desk", 1, TShortcut{ 'P', true, true } } })
		{
			auto& a = manager.Add();
			a.Caption = cap;
			a.ImageIndex = image;
			a.Hint = std::format(L"{}|{}", cap, help);
			a.SetShortcut(shortcut);
			a.GetOnExecute().BindRuntime(*this,
				[this, cap](TComponent& s)
				{
					Demo<TLabel>("Result").Caption = cap;
					Log(s, L"OnExecute", cap);
				});
			clients.AddItem().Action = TComponentRef<TAction>(a);
		}
	}

	void Handle_ShowPopupClick(TComponent&)
	{
		Demo<TPopupActionBar>("Popup").Popup(HostForm(), Below(Demo<TButton>("Context")));
	}

	TComponentPtr<TForm> BuildWindow()
	{
		auto w = MakeComponent<TForm>(TConstructionContext(GetContext()));
		w->Caption = L"Action menu bar";
		w->SetGeometry(TFormGeometry{ { 100, 100 }, { 420, 180 } });
		w->SetWindowOwner(TComponentRef<TForm>(HostForm()));
		w->SetPlacement(TFormPlacement::CenterOwner);
		auto& images = w->Create<TImageList>();
		images.SetImages(Demo<TImageList>("Icons").GetImages());
		auto& m = w->Create<TActionManager>();
		m.Images = TComponentRef<TImageList>(images);
		if (OptionChecked())
			m.ColorMap = TComponentRef<TActionBarColorMap>(w->Create<TTwilightColorMap>());
		else
			m.ColorMap = TComponentRef<TActionBarColorMap>(w->Create<TFlatLightColorMap>());
		auto& bar = m.AddActionBar();
		auto& file = bar.AddItem();
		file.Caption = L"&Document";
		Fill(file, m);
		auto& menu = w->Create<TActionMainMenuBar>();
		menu.ActionBar = TComponentRef<TActionBarItem>(bar);
		menu.Parent = w.get();
		menu.Align = TAlign::Top;
		return w;
	}

	void Handle_OpenWindowClick(TComponent&)
	{
		auto window = BuildWindow();
		window->ShowModal(HostForm());
	}
};
