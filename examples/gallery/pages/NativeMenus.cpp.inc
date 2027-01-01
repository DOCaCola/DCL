class TNativeMenusPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_NativeMenus::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TMenuItem>("Layouts.Compact").Checked = enabled;
		Demo<TMenuItem>("Layouts.Comfortable").Checked = !enabled;
		Demo<TLabel>("Mode").Caption = enabled ? L"Reading layout: Compact" : L"Reading layout: Comfortable";
		Log(sender, L"OnClick", enabled ? L"Use compact layout on" : L"Use compact layout off");
	}

	void Handle_LayoutClick(TComponent& sender)
	{
		ChooseLayout(sender, &sender == &Demo<TMenuItem>("Layouts.Compact"));
	}

	void Handle_CommandExecute(TComponent& sender)
	{
		const std::wstring_view result = &sender == &Demo<TAction>("Commands.PrintProof") ? L"Proof sent to the printer." : L"Page exported as PDF.";
		Demo<TLabel>("Result").Caption = result;
		Log(sender, L"OnExecute", result);
	}

	void ChooseLayout(TComponent& sender, bool compact)
	{
		Control<TCheckBox>("Views.Example.Options.Option").Checked = compact;
		Handle_OptionClick(sender);
	}

	// The menu window mirrors the page commands with its own actions for its menu and toolbar; they run the page actions.
	void Commands(TForm& form, TImageList& images, TMenuItem& parent, TToolBar& tools)
	{
		auto& list = form.Create<TActionList>();
		list.Images = TComponentRef<TImageList>(images);
		form.SetActionList(TComponentRef<TActionList>(list));
		tools.SetImages(TComponentRef<TImageList>(images));
		parent.AddItem(TMenuItemKind::Separator);
		for (const auto name : { "Commands.PrintProof", "Commands.ExportPdf" })
		{
			auto& command = Demo<TAction>(name);
			auto& action = list.Add();
			action.Caption = command.Caption;
			action.Hint = command.Hint;
			action.ImageIndex = command.ImageIndex;
			action.GetOnExecute().BindRuntime(*this,
				[&command](TComponent&)
				{
					command.Execute();
				});
			parent.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(action));
			tools.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(action));
		}
	}

	std::pair<TMenuItem*, TMenuItem*> Choices(auto& parent)
	{
		auto add = [&](const wchar_t* name, bool dense)
		{
			auto& item = parent.AddItem(TMenuItemKind::Command);
			item.Caption = name;
			item.ImageIndex = dense ? 2 : 3;
			item.RadioItem = true;
			item.GroupIndex = 1;
			item.Checked = dense == OptionChecked();
			item.Hint = dense ? L"Compact|Fit more lines on the page" : L"Comfortable|Give each line more space";
			item.GetOnClick().BindRuntime(*this,
				[this, dense](TComponent& s)
				{
					ChooseLayout(s, dense);
				});
			return &item;
		};
		auto* a = add(L"&Compact", true);
		auto* b = add(L"C&omfortable", false);
		b->Default = true;
		return std::pair{ a, b };
	}

	void Handle_ShowContextMenuClick(TComponent&)
	{
		auto& b = Demo<TButton>("Context");
		Demo<TContextMenu>("Layouts").Popup(HostForm(), Below(b));
	}

	TComponentPtr<TForm> BuildWindow()
	{
		auto w = MakeComponent<TForm>(TConstructionContext(GetContext()));
		w->Caption = L"Reading layout";
		w->SetGeometry(TFormGeometry{ { 100, 100 }, { 420, 210 } });
		w->SetWindowOwner(TComponentRef<TForm>(HostForm()));
		w->SetPlacement(TFormPlacement::CenterOwner);
		auto& bands = w->Create<TCoolBar>();
		bands.Parent = w.get();
		auto& tools = w->Create<TToolBar>();
		tools.Align = TAlign::None;
		tools.SetShowCaptions(true);
		auto& band = bands.AddBand();
		band.Text = L"Page";
		band.Control = TComponentRef<TWinControl>(tools);
		// The window shows a copy of the page icons in its menu, its actions and its toolbar.
		auto& images = w->Create<TImageList>();
		images.SetImages(Demo<TImageList>("Icons").GetImages());
		auto& menu = w->Create<TMainMenu>();
		menu.Images = TComponentRef<TImageList>(images);
		auto& layout = menu.AddItem(TMenuItemKind::Submenu);
		layout.Caption = L"&Layout";
		auto [a, b] = Choices(layout);
		Commands(*w, images, layout, tools);
		layout.AddItem(TMenuItemKind::Separator);
		auto& close = layout.AddItem(TMenuItemKind::Command);
		close.Caption = L"&Close";
		close.Hint = L"Close this window";
		close.GetOnClick().BindRuntime(*w,
			[form = w.get()](TComponent&)
			{
				form->Close();
			});
		w->SetMainMenu(TComponentRef<TMainMenu>(menu));
		auto& text = w->Create<TLabel>();
		text.Caption = L"Choose a layout from the Layout menu.";
		text.WordWrap = true;
		text.AutoSize = true;
		text.Parent = w.get();
		text.SetGeometry(TChildGeometry{ { 16, 56 }, 380, 20 });
		auto& help = w->Create<TStatusBar>();
		help.Name = "Help";
		help.Parent = w.get();
		help.Align = TAlign::Bottom;
		// The zoom slider lives in the middle panel, between the menu help and the zoom level.
		auto& zoom = w->Create<TTrackBar>();
		zoom.Name = "Zoom";
		zoom.Parent = &help;
		zoom.TickStyle = TTrackBarTickStyle::None;
		zoom.TickMarks = TTrackBarTickMarks::Both;
		zoom.SetGeometry(TChildGeometry{ { 0, 0 }, 110, 22 });
		zoom.SetRange(80, 160, 100);
		zoom.LineSize = 10;
		zoom.PageSize = 20;
		const std::array panels{ TStatusBarPanel{ .Text = L"Ready", .Width = 220 },
			TStatusBarPanel{ .Width = 110, .Control = TComponentRef<TWinControl>(zoom) }, TStatusBarPanel{ .Text = L"100%" } };
		help.SetPanels(panels);
		zoom.GetOnChange().BindRuntime(*w,
			[&help, &zoom, &text](TComponent&)
			{
				text.SetFont(TExplicitFont{ L"Segoe UI", 9 * 64 * zoom.Position / 100, 400 });
				help.SetPanelText(2, std::format(L"{}%", zoom.Position));
			});
		auto& observer = w->Create<TApplicationEvents>();
		observer.GetOnHint().BindRuntime(*w,
			[this, &help](TComponent&)
			{
				help.SetPanelText(0, TApplication(GetContext()).GetHint());
			});
		menu.GetOnOpening().BindRuntime(*w,
			[this, a, b](TComponent&)
			{
				a->Checked = OptionChecked();
				b->Checked = !OptionChecked();
			});
		return w;
	}

	void Handle_OpenWindowClick(TComponent&)
	{
		auto window = BuildWindow();
		window->ShowModal(HostForm());
	}
};
