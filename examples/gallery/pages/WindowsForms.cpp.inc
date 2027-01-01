class TWindowsFormsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_WindowsForms::Fields FormFields;

	// The issue desk is an MDI frame. Its menu and toolbar run frame actions, and each story merges its Story menu into the frame menu.
	void Handle_OpenDesk(TComponent& sender)
	{
		if (Desk && Desk->HandleAllocated())
		{
			// Closing asks about unsaved stories, and a story the user keeps also keeps the desk open.
			Desk->Close();
			if (Desk->HandleAllocated())
				return;
		}
		const bool actionBar = Demo<TRadioButton>("Samples.Desk.ActionMenu").Checked;
		Untitled = 0;
		Desk = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& desk = *Desk;
		desk.FormStyle = TFormStyle::MDIForm;
		desk.Caption = L"Issue desk";
		desk.SetWindowOwner(TComponentRef<TForm>(HostForm()));
		desk.SetGeometry(TFormGeometry{ { 0, 0 }, { 860, 560 } });
		desk.SetPlacement(TFormPlacement::CenterOwner);
		auto& images = desk.Create<TImageList>();
		images.SetImages(Demo<TImageList>("Icons").GetImages());
		auto& commands = desk.Create<TActionManager>();
		commands.Images = TComponentRef<TImageList>(images);
		desk.SetActionList(TComponentRef<TActionList>(commands));
		auto command = [&commands, &desk](const wchar_t* caption, const wchar_t* hint, int image, std::function<void(TForm&)> run) -> TAction&
		{
			auto& action = commands.Add();
			action.Caption = caption;
			action.Hint = hint;
			action.ImageIndex = image;
			action.GetOnExecute().BindRuntime(desk,
				[&desk, run = std::move(run)](TComponent&)
				{
					run(desk);
				});
			return action;
		};
		auto& newStory = command(L"&New story", L"New story|Start an empty story", 0,
			[this, actionBar](TForm&)
			{
				AddStory(std::format(L"Untitled {}", ++Untitled), L"Headline\r\n\r\n", actionBar).Show();
			});
		newStory.SetShortcut(TShortcut{ 'N', true });
		auto& closeStory = command(L"&Close story", L"Close story|Close the active story", 6,
			[](TForm& frame)
			{
				frame.ActiveMDIChild.Get()->Close();
			});
		auto& closeDesk = command(L"Close &desk", L"Close desk|Close the desk and every story", -1,
			[](TForm& frame)
			{
				frame.Close();
			});
		auto& cascade = command(L"&Cascade", L"Cascade|Overlap the stories", 2,
			[](TForm& frame)
			{
				frame.Cascade();
			});
		auto& tileAcross = command(L"Tile &horizontally", L"Tile horizontally|Stack the stories from top to bottom", 3,
			[](TForm& frame)
			{
				frame.TileMode = TTileMode::Horizontal;
				frame.Tile();
			});
		auto& tileDown = command(L"Tile &vertically", L"Tile vertically|Place the stories side by side", 4,
			[](TForm& frame)
			{
				frame.TileMode = TTileMode::Vertical;
				frame.Tile();
			});
		auto& arrange = command(L"&Arrange icons", L"Arrange icons|Line up the minimized stories", 5,
			[](TForm& frame)
			{
				frame.ArrangeIcons();
			});
		auto& next = command(L"Ne&xt story", L"Next story|Activate the next story", -1,
			[](TForm& frame)
			{
				frame.Next();
			});
		auto& previous = command(L"&Previous story", L"Previous story|Activate the previous story", -1,
			[](TForm& frame)
			{
				frame.Previous();
			});
		BuildMenu(desk, commands, actionBar,
			{ THeading{ L"&File", 0, { &newStory, &closeStory, nullptr, &closeDesk } },
				THeading{ L"&Window", 9, { &cascade, &tileAcross, &tileDown, &arrange, nullptr, &next, &previous }, true } });
		auto& tools = desk.Create<TToolBar>();
		tools.Parent = &desk;
		tools.Align = TAlign::Top;
		tools.SetImages(TComponentRef<TImageList>(images));
		for (TAction* action : std::array{ &newStory, &closeStory, static_cast<TAction*>(nullptr), &cascade, &tileAcross, &tileDown, &arrange })
			if (action)
				tools.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(*action));
			else
				tools.AddItem(TToolBarButtonStyle::Separator);
		auto& status = desk.Create<TStatusBar>();
		status.Parent = &desk;
		status.Align = TAlign::Bottom;
		status.SetPanels(std::array{ TStatusBarPanel{ .Width = 150 }, TStatusBarPanel{} });
		// Command updates run when the application is idle, so the status bar and Close story follow the active story.
		closeStory.GetOnUpdate().BindRuntime(desk,
			[&desk, &closeStory, &status](TComponent&)
			{
				const auto active = desk.ActiveMDIChild;
				closeStory.Enabled = static_cast<bool>(active);
				status.SetPanelText(0, std::format(L"{} stories open", desk.MDIChildCount));
				status.SetPanelText(1, active ? std::format(L"Editing {}", active.Get()->Caption) : std::wstring(L"No story open"));
			});
		desk.Show();
		auto& lead = AddStory(L"City desk", Stories[0], actionBar);
		lead.Show();
		for (const auto [title, text] : { std::pair{ L"Culture", Stories[1] }, std::pair{ L"Sports", Stories[2] } })
			AddStory(title, text, actionBar).Show();
		desk.Cascade();
		if (Demo<TCheckBox>("Samples.Desk.OpenMaximized").Checked)
		{
			lead.Show();
			lead.WindowState = TWindowState::Maximized;
		}
		Log(sender, L"OnClick", actionBar ? L"Opened the issue desk with an action main menu bar" : L"Opened the issue desk with a native main menu");
	}

	// A story is an MDI document with its own Story menu. Edits mark it unsaved, and closing an unsaved story asks first.
	TForm& AddStory(std::wstring title, std::wstring_view text, bool actionBar)
	{
		auto& story = Desk->Create<TForm>();
		story.FormStyle = TFormStyle::MDIChild;
		story.Caption = title;
		story.SetWindowOwner(TComponentRef<TForm>(*Desk));
		story.SetGeometry(TFormGeometry{ { 0, 0 }, { 460, 300 } });
		auto& body = story.Create<TTextEdit>();
		body.Multiline = true;
		body.VerticalScroll = true;
		body.AutoHideVerticalScroll = true;
		body.Border = false;
		body.Align = TAlign::Client;
		body.SetFont(TExplicitFont{ L"Georgia", 11 * 64, 400 });
		body.Text = text;
		body.Parent = &story;
		auto unsaved = std::make_shared<bool>(false);
		auto touch = [&story, title, unsaved]
		{
			if (*unsaved)
				return;
			*unsaved = true;
			story.Caption = title + L" *";
		};
		body.GetOnEditChange().BindRuntime(story,
			[touch](TComponent&)
			{
				touch();
			});
		story.GetOnCloseQuery().BindRuntime(story,
			[this, title, unsaved](TComponent& sender, bool& allow)
			{
				if (!*unsaved)
					return;
				const int answer =
					TApplication(GetContext())
						.MessageBox(std::format(L"Save the changes to {} before closing it?", title), L"Issue desk", MB_YESNOCANCEL | MB_ICONWARNING);
				allow = answer != IDCANCEL;
				Log(sender, L"OnCloseQuery",
					title +
						(answer == IDCANCEL       ? L" stays open"
								: answer == IDYES ? L" saved and closed"
												  : L" closed without saving"));
			});
		auto& commands = story.Create<TActionManager>();
		story.SetActionList(TComponentRef<TActionList>(commands));
		auto& dateline = commands.Add();
		dateline.Caption = L"Insert &dateline";
		dateline.Hint = L"Insert dateline|Start the story with its place and date";
		dateline.GetOnExecute().BindRuntime(story,
			[&body, touch](TComponent&)
			{
				body.Text = L"HARBOUR CITY, 10 December 2026 \u2014 " + std::wstring(body.Text);
				touch();
			});
		auto& count = commands.Add();
		count.Caption = L"Word &count";
		count.Hint = L"Word count|Count the words in the story";
		count.GetOnExecute().BindRuntime(story,
			[this, &body, title](TComponent&)
			{
				std::size_t words = 0;
				bool inWord = false;
				for (const wchar_t c : body.Text)
				{
					const bool letter = !iswspace(c);
					words += letter && !inWord;
					inWord = letter;
				}
				TApplication(GetContext()).MessageBox(std::format(L"{} has {} words.", title, words), L"Word count", MB_OK | MB_ICONINFORMATION);
			});
		BuildMenu(story, commands, actionBar, { THeading{ L"&Story", 2, { &dateline, nullptr, &count } } });
		return story;
	}

	struct THeading
	{
		const wchar_t* Caption;
		int Group;
		std::vector<TAction*> Commands; // A null command is a separator.
		bool WindowList = false;
	};

	// Fills a native main menu or an action main menu bar from the same actions. Frame and documents must use the same kind.
	static void BuildMenu(TForm& form, TActionManager& commands, bool actionBar, std::initializer_list<THeading> headings)
	{
		if (actionBar)
		{
			auto& source = commands.AddActionBar();
			auto& bar = form.Create<TActionMainMenuBar>();
			bar.ActionBar = TComponentRef<TActionBarItem>(source);
			bar.Align = TAlign::Top;
			bar.Parent = &form;
			for (const auto& heading : headings)
			{
				auto& item = source.AddItem();
				item.Caption = heading.Caption;
				item.GroupIndex = heading.Group;
				for (auto* command : heading.Commands)
					if (command)
						item.AddItem().Action = TComponentRef<TAction>(*command);
					else
						item.AddItem().Caption = L"-";
				if (heading.WindowList)
					bar.WindowMenu = TComponentRef<TActionClientItem>(item);
			}
			return;
		}
		auto& menu = form.Create<TMainMenu>();
		menu.Images = commands.Images;
		for (const auto& heading : headings)
		{
			auto& item = menu.AddItem(TMenuItemKind::Submenu);
			item.Caption = heading.Caption;
			item.GroupIndex = heading.Group;
			for (auto* command : heading.Commands)
				if (command)
					item.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(*command));
				else
					item.AddItem(TMenuItemKind::Separator);
			if (heading.WindowList)
				form.SetWindowMenu(TComponentRef<TMenuItem>(item));
		}
		form.SetMainMenu(TComponentRef<TMainMenu>(menu));
	}

	// A sizable tool window: a small caption, no taskbar button, and it stays above the Gallery that owns it.
	void Handle_OpenPalette(TComponent& sender)
	{
		Palette = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& palette = *Palette;
		palette.Caption = L"Layers";
		palette.SetBorderStyle(TFormBorderStyle::SizeToolWindow);
		palette.SetWindowOwner(TComponentRef<TForm>(HostForm()));
		palette.SetPlacement(TFormPlacement::CenterOwner);
		palette.SetGeometry(TFormGeometry{ { 0, 0 }, { 230, 270 } });
		auto& status = palette.Create<TStatusBar>();
		status.Parent = &palette;
		status.Align = TAlign::Bottom;
		status.SimplePanel = true;
		auto& layers = palette.Create<TCheckListBox>();
		layers.Align = TAlign::Client;
		layers.Parent = &palette;
		static constexpr std::array<std::wstring_view, 6> names{ L"Masthead", L"Headline", L"Lead photo", L"Photo caption", L"Body text",
			L"Advertisement" };
		layers.SetItems(names, TIndexSet{}, TIndexSet(std::array<std::size_t, 5>{ 0, 1, 2, 3, 4 }), TIndexSet{}, TIndexSet{});
		auto summary = [&layers, &status]
		{
			status.SimpleText = std::format(L"{} of {} layers shown", layers.CheckedIndices.GetCount(), names.size());
		};
		summary();
		layers.GetOnClickCheck().BindRuntime(palette,
			[this, &layers, summary](TComponent& source, int index)
			{
				summary();
				Log(source, L"OnClickCheck", std::format(L"{} {}", names[index], layers.CheckedIndices.Contains(index) ? L"shown" : L"hidden"));
			});
		palette.Show();
		Log(sender, L"OnClick", L"Opened the Layers tool window");
	}

	// A borderless splash screen in the middle of the screen. Its opacity fades in, holds and fades out, then it closes itself.
	void Handle_ShowSplash(TComponent& sender)
	{
		Splash = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& splash = *Splash;
		splash.SetBorderStyle(TFormBorderStyle::None);
		splash.SetPlacement(TFormPlacement::CenterScreen);
		splash.SetWindowOwner(TComponentRef<TForm>(HostForm()));
		splash.SetGeometry(TFormGeometry{ { 0, 0 }, { 440, 250 } });
		splash.BackgroundColor = TColorValue(TRgbColor{ 0x0B, 0x4F, 0x8A });
		splash.AlphaBlend = true;
		splash.AlphaBlendValue = 0;
		auto text = [&splash](const wchar_t* caption, int y, TExplicitFont font, TRgbColor color)
		{
			auto& label = splash.Create<TLabel>();
			label.Caption = caption;
			label.SetFont(font);
			label.TextColor = TColorValue(color);
			label.AutoSize = true;
			label.SetGeometry(TChildGeometry{ { 36, y }, 368, 20 });
			label.Parent = &splash;
		};
		const TRgbColor pale{ 0xC7, 0xDF, 0xF5 };
		text(L"Harbour Notes", 58, TExplicitFont{ L"Segoe UI", 26 * 64, 600 }, TRgbColor{ 0xFF, 0xFF, 0xFF });
		text(L"Issue desk \u00b7 Winter edition 2026", 110, TExplicitFont{ L"Segoe UI", 11 * 64, 400 }, pale);
		text(L"Opening today's stories\u2026", 186, TExplicitFont{ L"Segoe UI", 9 * 64, 400 }, pale);
		auto& progress = splash.Create<TProgressBar>();
		progress.SetGeometry(TChildGeometry{ { 36, 212 }, 368, 6 });
		progress.Parent = &splash;
		auto& fade = splash.Create<TTimer>();
		fade.Interval = 30;
		fade.GetOnTimer().BindRuntime(splash,
			[&splash, &progress, step = 0](TComponent&) mutable
			{
				// 10 steps fade in, 60 hold while the bar fills, 10 fade out.
				++step;
				splash.AlphaBlendValue = std::clamp(std::min(step, 80 - step) * 26, 0, 255);
				progress.Position = std::clamp((step - 10) * 100 / 60, 0, 100);
				if (step == 80)
					splash.Close();
			});
		// Closing early, by a click or from code, also ends the fade.
		splash.GetOnCloseQuery().BindRuntime(splash,
			[&fade](TComponent&, bool&)
			{
				fade.Enabled = false;
			});
		splash.GetOnClick().BindRuntime(splash,
			[&splash](TComponent&)
			{
				splash.Close();
			});
		splash.Show();
		Log(sender, L"OnClick", L"Showed the splash screen");
	}

	// A fixed dialog frame with the context help button. Help needs a caption without minimize and maximize buttons.
	void Handle_OpenPageSetup(TComponent& sender)
	{
		Setup = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& setup = *Setup;
		setup.Caption = L"Page setup";
		setup.SetBorderStyle(TFormBorderStyle::Dialog);
		setup.BorderIcons = TBorderIcons::SystemMenu | TBorderIcons::Help;
		setup.SetPlacement(TFormPlacement::CenterOwner);
		setup.SetGeometry(TFormGeometry{ { 0, 0 }, { 364, 190 } });
		auto caption = [&setup](const wchar_t* text, int y)
		{
			auto& label = setup.Create<TLabel>();
			label.Caption = text;
			label.AutoSize = true;
			label.SetGeometry(TChildGeometry{ { 20, y + 3 }, 90, 20 });
			label.Parent = &setup;
		};
		auto choice = [&setup](int y, std::span<const std::wstring_view> items, std::size_t selected) -> TComboBox&
		{
			auto& combo = setup.Create<TComboBox>();
			combo.Style = TComboBoxStyle::DropDownList;
			combo.SetGeometry(TChildGeometry{ { 116, y }, 228 });
			combo.Parent = &setup;
			combo.SetItems(items, selected);
			return combo;
		};
		caption(L"Paper", 20);
		static constexpr std::array<std::wstring_view, 4> papers{ L"A4 (210 \u00d7 297 mm)", L"Letter (8.5 \u00d7 11 in)", L"A3 (297 \u00d7 420 mm)",
			L"Tabloid (11 \u00d7 17 in)" };
		auto& paper = choice(20, papers, 0);
		caption(L"Orientation", 56);
		auto& portrait = setup.Create<TRadioButton>();
		portrait.Caption = L"Portrait";
		portrait.Checked = true;
		portrait.SetGeometry(TChildGeometry{ { 116, 56 }, 100, 24 });
		portrait.Parent = &setup;
		auto& landscape = setup.Create<TRadioButton>();
		landscape.Caption = L"Landscape";
		landscape.SetGeometry(TChildGeometry{ { 224, 56 }, 120, 24 });
		landscape.Parent = &setup;
		caption(L"Margins", 90);
		static constexpr std::array<std::wstring_view, 3> margins{ L"Narrow (12 mm)", L"Normal (20 mm)", L"Wide (30 mm)" };
		auto& margin = choice(90, margins, 1);
		auto button = [&setup](const wchar_t* text, int x, TButtonModalResult result) -> TButton&
		{
			auto& b = setup.Create<TButton>();
			b.Caption = text;
			b.ModalResult = result;
			b.SetGeometry(TChildGeometry{ { x, 142 }, 80, 28 });
			b.Parent = &setup;
			return b;
		};
		auto& ok = button(L"OK", 174, TButtonModalResult::Accepted);
		ok.Name = "Ok";
		setup.SetDefaultButton(TComponentRef<TButton>(ok));
		setup.SetCancelButton(TComponentRef<TButton>(button(L"Cancel", 264, TButtonModalResult::Cancelled)));
		if (setup.ShowModal(HostForm()) == TModalResult::Accepted)
			PageSetup = std::format(L"{}, {}, {}", paper.GetText(), portrait.Checked ? L"portrait" : L"landscape", margin.GetText());
		else
			PageSetup = L"Cancelled";
		Log(sender, L"ShowModal", PageSetup);
	}

	// An unowned window with every frame option on its own controls, so each change applies to the window that shows it.
	void Handle_OpenLab(TComponent& sender)
	{
		Lab = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& lab = *Lab;
		lab.Caption = L"Window lab";
		lab.SetPlacement(TFormPlacement::CenterScreen);
		lab.SetGeometry(TFormGeometry{ { 0, 0 }, { 440, 330 } });
		lab.FormStyle = OptionChecked() ? TFormStyle::StayOnTop : TFormStyle::Normal;
		lab.TransparentColorValue = TColorValue(Glass);
		auto place = [&lab](auto& control, int x, int y, int width, std::optional<int> height = 24) -> auto&
		{
			control.SetGeometry(TChildGeometry{ { x, y }, width, height });
			control.Parent = &lab;
			return control;
		};
		auto caption = [&](const wchar_t* text, int y)
		{
			auto& label = place(lab.Create<TLabel>(), 20, y + 3, 108, 20);
			label.AutoSize = true;
			label.Caption = text;
		};
		auto check = [&](const wchar_t* text, int x, int y, int width, bool checked) -> TCheckBox&
		{
			auto& box = place(lab.Create<TCheckBox>(), x, y, width);
			box.Caption = text;
			box.Checked = checked;
			return box;
		};

		caption(L"Border style", 16);
		auto& border = place(lab.Create<TComboBox>(), 136, 16, 284, std::nullopt);
		border.Name = "Border";
		border.Style = TComboBoxStyle::DropDownList;
		static constexpr std::array<std::wstring_view, 6> borders{ L"Sizable window", L"Dialog", L"Tool window", L"None", L"Single",
			L"Sizable tool window" };
		border.SetItems(borders, 0);
		border.GetOnSelectionChange().BindRuntime(lab,
			[this, &lab, &border](TComponent& source)
			{
				const auto index = *border.GetCurrentIndex();
				lab.BorderStyle = static_cast<TFormBorderStyle>(index);
				Log(source, L"OnSelectionChange", std::format(L"Border style {}", borders[index]));
			});

		caption(L"Caption buttons", 54);
		const std::array buttons{ std::pair{ &check(L"System menu", 136, 54, 140, true), TBorderIcons::SystemMenu },
			std::pair{ &check(L"Minimize", 280, 54, 140, true), TBorderIcons::Minimize },
			std::pair{ &check(L"Maximize", 136, 80, 140, true), TBorderIcons::Maximize },
			std::pair{ &check(L"Help", 280, 80, 140, false), TBorderIcons::Help } };
		for (const auto& [box, icon] : buttons)
			box->GetOnClick().BindRuntime(lab,
				[this, &lab, buttons](TComponent& source)
				{
					auto icons = TBorderIcons::None;
					for (const auto& [option, flag] : buttons)
						if (option->Checked)
							icons = icons | flag;
					lab.BorderIcons = icons;
					auto& box = static_cast<TCheckBox&>(source);
					Log(source, L"OnClick", std::format(L"{} {}", box.Caption, box.Checked ? L"on" : L"off"));
				});

		caption(L"Opacity", 120);
		auto& opacity = place(lab.Create<TTrackBar>(), 130, 114, 236, 32);
		opacity.Name = "Opacity";
		opacity.TickStyle = TTrackBarTickStyle::None;
		opacity.SetRange(30, 100, 100);
		opacity.LineSize = 5;
		opacity.PageSize = 10;
		auto& percent = place(lab.Create<TLabel>(), 372, 123, 48, 20);
		percent.AutoSize = true;
		percent.Caption = L"100%";
		opacity.GetOnChange().BindRuntime(lab,
			[&lab, &opacity, &percent](TComponent&)
			{
				lab.AlphaBlendValue = opacity.Position * 255 / 100;
				lab.AlphaBlend = opacity.Position < 100;
				percent.Caption = std::format(L"{}%", opacity.Position);
			});

		caption(L"See-through", 158);
		auto& cutout = check(L"Cut out the blue panel", 136, 158, 284, false);
		cutout.Name = "Cutout";
		auto& glass = place(lab.Create<TPanel>(), 136, 186, 284, 40);
		glass.ShowCaption = false;
		glass.BackgroundColor = TColorValue(Glass);
		cutout.GetOnClick().BindRuntime(lab,
			[this, &lab, &cutout](TComponent& source)
			{
				lab.TransparentColor = cutout.Checked;
				Log(source, L"OnClick", cutout.Checked ? L"Transparent color on" : L"Transparent color off");
			});

		caption(L"Taskbar", 238);
		auto& taskbar = check(L"Show in the taskbar", 136, 238, 284, true);
		taskbar.GetOnClick().BindRuntime(lab,
			[&lab, &taskbar](TComponent&)
			{
				lab.ShowInTaskbar = taskbar.Checked;
			});

		int x = 20;
		for (const auto [text, state] : { std::pair{ L"Minimize", TWindowState::Minimized }, std::pair{ L"Maximize", TWindowState::Maximized },
				 std::pair{ L"Restore", TWindowState::Normal } })
		{
			auto& b = place(lab.Create<TButton>(), x, 286, 84, 28);
			b.Caption = text;
			b.GetOnClick().BindRuntime(lab,
				[&lab, state](TComponent&)
				{
					lab.WindowState = state;
				});
			x += 92;
		}
		auto& close = place(lab.Create<TButton>(), 336, 286, 84, 28);
		close.Caption = L"Close";
		close.GetOnClick().BindRuntime(lab,
			[&lab](TComponent&)
			{
				lab.Close();
			});
		lab.Show();
		Log(sender, L"OnClick", L"Opened the window lab");
	}

	// The proof window reports its lifecycle. OnShow and OnHide run each time it appears or disappears, and OnShown only at its first
	// presentation. OnActivate and OnDeactivate follow the active window. OnCloseQuery can refuse a close, and OnClose runs once a close
	// is accepted.
	void Handle_OpenProofClick(TComponent& sender)
	{
		if (!Proof || !Proof->HandleAllocated())
			Proof = MakeProofWindow();
		Proof->Show();
		Log(sender, L"OnClick", L"Showed the proof window");
	}

	void Handle_HideProofClick(TComponent& sender)
	{
		if (Proof && Proof->HandleAllocated())
			Proof->Visible = false;
		Log(sender, L"OnClick", L"Hid the proof window");
	}

	void Handle_VetoCloseClick(TComponent& sender)
	{
		Log(sender, L"OnClick", VetoClose() ? L"The proof window refuses to close" : L"The proof window may close");
	}

	TComponentPtr<TForm> MakeProofWindow()
	{
		auto proof = MakeComponent<TForm>(TConstructionContext(GetContext()));
		auto& form = *proof;
		form.Name = "Proof";
		form.Caption = L"Proof \u00b7 page 12";
		form.SetWindowOwner(TComponentRef<TForm>(HostForm()));
		form.SetPlacement(TFormPlacement::CenterOwner);
		form.SetGeometry(TFormGeometry{ { 0, 0 }, { 380, 196 } });
		auto& text = form.Create<TLabel>();
		text.Caption = L"Harbour bridge reopens after two years. Check the headline, the photo credit and the page number, then close the "
					   L"proof. Switch to the Gallery and back to see the window deactivate and activate.";
		text.WordWrap = true;
		text.AutoSize = true;
		text.SetGeometry(TChildGeometry{ { 20, 18 }, 340, 80 });
		text.Parent = &form;
		auto& close = form.Create<TButton>();
		close.Name = "Close";
		close.Caption = L"Close";
		close.SetGeometry(TChildGeometry{ { 280, 148 }, 80, 28 });
		close.Parent = &form;
		close.GetOnClick().BindRuntime(form,
			[&form](TComponent&)
			{
				form.Close();
			});

		ProofEvents.clear();
		const auto report = [this](const wchar_t* event, const wchar_t* details)
		{
			return [this, event, details](TComponent& source)
			{
				Record(source, event, details, std::wstring_view(event).substr(2));
			};
		};
		form.GetOnShow().BindRuntime(form, report(L"OnShow", L"The proof window becomes visible"));
		form.GetOnShown().BindRuntime(form, report(L"OnShown", L"The proof window appears for the first time"));
		form.GetOnHide().BindRuntime(form, report(L"OnHide", L"The proof window is hidden"));
		form.GetOnActivate().BindRuntime(form, report(L"OnActivate", L"The proof window is the active window"));
		form.GetOnDeactivate().BindRuntime(form, report(L"OnDeactivate", L"Another window is active"));
		form.GetOnClose().BindRuntime(form, report(L"OnClose", L"The proof window closes"));
		form.GetOnCloseQuery().BindRuntime(form,
			[this](TComponent& source, bool& allow)
			{
				allow = !VetoClose();
				Record(source, L"OnCloseQuery", allow ? L"Close allowed" : L"Close refused", allow ? L"CloseQuery" : L"CloseQuery refused");
			});
		return proof;
	}

	// Logs the event and shows the latest steps under the buttons.
	void Record(TComponent& source, std::wstring_view event, std::wstring_view details, std::wstring_view step)
	{
		ProofEvents.emplace_back(step);
		std::wstring timeline;
		for (const auto& recent : std::span(ProofEvents).last(std::min<std::size_t>(ProofEvents.size(), 6)))
			timeline += (timeline.empty() ? L"" : L" \u2192 ") + recent;
		Demo<TLabel>("Samples.Events.Timeline").Caption = timeline;
		Log(source, event, details);
	}

	bool VetoClose()
	{
		return Control<TCheckBox>("Views.Example.Options.VetoClose").Checked;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		if (Lab)
			Lab->FormStyle = OptionChecked() ? TFormStyle::StayOnTop : TFormStyle::Normal;
		Log(sender, L"OnClick", OptionChecked() ? L"The window lab stays on top" : L"The window lab stacks normally");
	}

protected:
	static constexpr std::array<std::wstring_view, 3> Stories{
		L"Harbour bridge reopens after two years\r\n\r\nThe swing bridge over the inner harbour opens to traffic again on Monday morning. "
		L"Engineers replaced the deck, the counterweights and the control room, and the bridge now opens in four minutes instead of eleven.",
		L"Winter light festival returns to the old town\r\n\r\nForty installations light the lanes between the market hall and the "
		L"cathedral from Friday. The organisers expect more visitors than last year and ask guests to arrive by tram.",
		L"Rowing club takes the regional final\r\n\r\nThe Harbour City eight won the regional final by a length, ending a run of three "
		L"second places. The crew now trains for the national championship in March."
	};
	static constexpr TRgbColor Glass{ 0x9C, 0xC9, 0xF0 };
	TComponentPtr<TForm> Desk, Palette, Splash, Setup, Lab, Proof;
	std::vector<std::wstring> ProofEvents;
	int Untitled = 0;
	std::wstring PageSetup;
};
