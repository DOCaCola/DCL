#include <cstdio>
#include "shell.hpp"
#include "about.hpp"
#include <dcl/windows_common_dialogs.hpp>
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_text_controls.hpp>
#include "../../src/platform/windows/command_glyphs.hpp"
#include "../../src/platform/windows/utf_conversion.hpp"
#include <algorithm>
#include <array>
#include <format>

namespace Gallery
{
	void TGallery::BuildCommands()
	{
		auto& actions = Create<TActionList>();
		actions.Name = "Commands";
		SetActionList(TComponentRef<TActionList>(actions));
		auto& manager = Create<TActionManager>();
		manager.ActionList = TComponentRef<TActionList>(actions);
		manager.ColorMap = TComponentRef<TActionBarColorMap>(Create<TFlatLightColorMap>());
		auto& menu = manager.AddActionBar();
		FormFields.Field_MenuBar.Get()->ActionBar = TComponentRef<TActionBarItem>(menu);
		auto& file = menu.AddItem();
		file.Caption = L"&File";
		auto& view = menu.AddItem();
		view.Caption = L"&View";
		auto& help = menu.AddItem();
		help.Caption = L"&Help";
		auto add = [&](TActionClients& group, std::string_view id, std::wstring_view caption, std::wstring_view hint,
					   std::function<void()> run) -> TAction&
		{
			auto& action = actions.Add();
			action.Name = id;
			action.Caption = caption;
			action.Hint = hint;
			action.GetOnExecute().BindRuntime(*this,
				[run = std::move(run)](TComponent&)
				{
					run();
				});
			group.AddItem().Action = TComponentRef<TAction>(action);
			Commands.emplace(id, &action);
			return action;
		};
		add(file, "Exit", L"E&xit", L"Exit|Close the Gallery",
			[this]
			{
				Close();
			});
		add(view, "Previous", L"Previous", L"Previous page|Open the preceding page",
			[this]
			{
				ShowPage(Current - 1);
			});
		add(view, "Next", L"Next", L"Next page|Open the following page",
			[this]
			{
				ShowPage(Current + 1);
			});
		add(view, "Search", L"Search", L"Search pages|Find a page by component, keyword or tag",
			[this]
			{
				FormFields.Field_NavigationPane.Get()->Visible = true;
				SetFocus(FormFields.Field_Search.Get()->GetHandle());
			});
		view.AddItem().Caption = L"-";
		auto& colors = view.AddItem();
		colors.Caption = L"Color &Mode";
		auto mode = [&](const char* id, const wchar_t* caption, TColorMode value)
		{
			auto& action = add(colors, id, caption, L"Change the Gallery color mode",
				[this, value]
				{
					TApplication(GetContext()).SetColorMode(value);
				});
			action.GroupIndex = 1;
		};
		mode("System", L"System", TColorMode::System);
		mode("Light", L"Light", TColorMode::Light);
		mode("Dark", L"Dark", TColorMode::Dark);
		auto toggle = [&](const char* id, TPanel& pane)
		{
			add(view, id, pane.GetCaption(), L"Show or hide this docked pane",
				[this, &pane]
				{
					pane.Visible = !pane.Visible;
					UpdateCommands();
				});
		};
		toggle("NavigationTool", *FormFields.Field_NavigationPane.Get());
		toggle("EventLog", *FormFields.Field_LogPane.Get());
		add(view, "ResetLayout", L"Reset Layout", L"Restore the default pane layout",
			[this]
			{
				RestoreLayout(DefaultLayout);
			});
		auto& log = view.AddItem();
		log.Caption = L"Log commands";
		add(log, "Clear", L"Clear log", L"Clear log|Remove all recorded events",
			[this]
			{
				ClearLog();
			});
		add(log, "Pause", L"Pause log", L"Pause log|Pause or resume event recording",
			[this]
			{
				PauseLog();
			});
		add(help, "About", L"&About DCL Gallery", L"About|About this component gallery",
			[this]
			{
				ShowAbout();
			});
		using Glyph = Dcl::Detail::TCommandGlyph;
		const std::array glyphs{ Glyph::MoveLeft, Glyph::MoveRight, Glyph::Browse, Glyph::Delete };
		auto& images = Dcl::Detail::CreateCommandImages(*this, "CommandIcons", glyphs);
		actions.SetImages(TComponentRef<TImageList>(images));
		auto button = [&](TToolBar& bar, const char* id, int image, TToolBarButtonStyle kind = TToolBarButtonStyle::Push)
		{
			auto& action = *Commands.at(id);
			action.SetImageIndex(image);
			bar.AddItem(kind).SetAction(TComponentRef<TAction>(action));
		};
		auto& toolbar = *FormFields.Field_Toolbar.Get();
		toolbar.SetImages(TComponentRef<TImageList>(images));
		button(toolbar, "Previous", 0);
		button(toolbar, "Next", 1);
		button(toolbar, "Search", 2);
		toolbar.AddItem(TToolBarButtonStyle::Separator);
		// The color mode menu runs the same actions as View > Color Mode, so both show the current mode as their radio check.
		auto& modes = Create<TContextMenu>();
		modes.Name = "ColorModes";
		for (const char* id : { "System", "Light", "Dark" })
		{
			auto& item = modes.AddItem(TMenuItemKind::Command);
			item.SetAction(TComponentRef<TAction>(*Commands.at(id)));
			item.RadioItem = true;
		}
		ColorModeButton = &toolbar.AddItem(TToolBarButtonStyle::DropDown);
		ColorModeButton->SetLocalHint(L"Color mode|Choose the Gallery color mode");
		ColorModeButton->SetDropDownMenu(TComponentRef<TContextMenu>(modes));
		// The arrow opens the menu natively. A click on the caption opens it below the button as well.
		ColorModeButton->GetOnClick().BindRuntime(*this,
			[this, &toolbar, &modes](TComponent&)
			{
				RECT bounds{};
				SendMessageW(toolbar.GetHandle(), TB_GETRECT, ColorModeButton->GetNativeCommandId(), reinterpret_cast<LPARAM>(&bounds));
				MapWindowPoints(toolbar.GetHandle(), nullptr, reinterpret_cast<POINT*>(&bounds), 2);
				modes.Popup(*this, { bounds.left, bounds.bottom });
			});
		toolbar.AddItem(TToolBarButtonStyle::Separator);
		button(toolbar, "Clear", 3);
		button(toolbar, "Pause", -1, TToolBarButtonStyle::Check);
		FormFields.Field_MenuBar.Get()->GetOnPopup().BindRuntime(*this,
			[this](TComponent&, TActionClientItem&)
			{
				UpdateCommands();
			});
		// The radio checks and the toolbar caption follow every color mode change, including the Windows setting in System mode.
		TApplication(GetContext())
			.GetOnColorModeChanged()
			.BindRuntime(*this,
				[this](TComponent&)
				{
					UpdateCommands();
				});
	}
} // namespace Gallery

namespace Gallery
{
	void TGallery::Initialize(const std::filesystem::path& studioLayout, std::size_t first)
	{
		Studio.LayoutFile = studioLayout;
		Showcases = ShowcaseCatalog();
		Windows.resize(Showcases.size());
		Catalog = PageCatalog();
		// The App samples page is found by the title and the tags of each sample it launches.
		auto& samples = *std::ranges::find(Catalog, "AppSamples", &TPageEntry::Name);
		for (const auto& sample : Showcases)
		{
			samples.Terms.push_back(sample.Title);
			samples.Tags.insert(samples.Tags.end(), sample.Tags.begin(), sample.Tags.end());
		}
		Loaded.resize(Catalog.size());
		Nodes.resize(Catalog.size());
		for (const auto& page : Catalog)
			FormFields.Field_Pages.Get()->AddPage(page.Title);
		FormFields.Field_Pages.Get()->GetOnPageChange().BindRuntime(*this,
			[this](TComponent& pages)
			{
				Log(pages, L"OnPageChange", Catalog[Current].Title);
			});
		BuildCommands();
		FormFields.Field_Search.Get()->GetOnChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Selecting)
					RebuildTree();
			});
		auto& tree = *FormFields.Field_Navigation.Get();
		tree.GetOnSelectionChange().BindRuntime(*this,
			[this, &tree](TComponent&)
			{
				if (Selecting)
					return;
				const auto node = tree.GetSelectedNode();
				if (!node)
					return;
				const auto at = std::ranges::find_if(Nodes,
					[&](const auto& n)
					{
						return n.Get() == node.Get();
					});
				if (at != Nodes.end())
					ShowPage(static_cast<std::size_t>(at - Nodes.begin()));
			});
		TApplication(GetContext())
			.GetOnHint()
			.BindRuntime(*this,
				[this](TComponent&)
				{
					const auto hint = TApplication(GetContext()).GetHint();
					FormFields.Field_Status.Get()->SetPanelText(0, hint.empty() ? Catalog[Current].Title : hint);
				});
		RebuildTree();
		auto& site = *FormFields.Field_Workspace.Get();
		FormFields.Field_LogPane.Get()->ManualDock(site, TAlign::Bottom);
		FormFields.Field_NavigationPane.Get()->ManualDock(site, TAlign::Left);
		site.GetOnGetSiteInfo().BindRuntime(*this,
			[this](TComponent&, TDockSiteInfo& info)
			{
				info.CanDock = &info.Client == FormFields.Field_LogPane.Get() || &info.Client == FormFields.Field_NavigationPane.Get();
			});
		DefaultLayout = SaveDockLayout();
		ShowPage(first);
	}

	void TGallery::OpenShowcase(std::size_t index, const std::function<void(TShowcaseWindow&)>& exercise)
	{
		auto& loaded = Windows.at(index);
		if (!loaded)
		{
			auto candidate = Showcases[index].Load(GetContext());
			auto& window = static_cast<TShowcaseWindow&>(candidate.GetRoot());
			window.SetWindowOwner(TComponentRef<TForm>(*this));
			window.Configure(Studio);
			loaded = std::move(candidate);
		}
		auto& window = static_cast<TShowcaseWindow&>(loaded.GetRoot());
		if (window.Modal())
		{
			window.Opened();
			std::exception_ptr failure;
			if (exercise)
				GetContext().GetDispatcher().Queue(TComponentRef<TComponent>(window),
					[&]
					{
						try
						{
							exercise(window);
						}
						catch (...)
						{
							failure = std::current_exception();
							window.FinishModal(TModalResult::Cancelled);
						}
					});
			window.ShowModal(*this);
			if (failure)
				std::rethrow_exception(failure);
		}
		else
		{
			window.Show(SW_SHOWNORMAL);
			SetActiveWindow(window.GetHandle());
			window.Opened();
			if (exercise)
				exercise(window);
		}
	}

	void TGallery::ShowAbout()
	{
		if (!AboutBox)
		{
			AboutBox = LoadAboutBox(GetContext());
			static_cast<TForm&>(AboutBox.GetRoot()).SetWindowOwner(TComponentRef<TForm>(*this));
		}
		static_cast<TForm&>(AboutBox.GetRoot()).ShowModal(*this);
	}

	void TGallery::CaptureAbout(const std::filesystem::path& capture)
	{
		TApplication app(GetContext());
		std::exception_ptr failure;
		GetContext().GetDispatcher().Queue(TComponentRef<TComponent>(*this),
			[&]
			{
				auto& box = static_cast<TForm&>(AboutBox.GetRoot());
				try
				{
					for (auto mode : { TColorMode::Light, TColorMode::Dark })
					{
						app.ColorMode = mode;
						Pump(app);
						Capture(box.GetHandle(), capture / (mode == TColorMode::Dark ? "About-Dark.png" : "About-Light.png"));
					}
				}
				catch (...)
				{
					failure = std::current_exception();
				}
				box.FinishModal(TModalResult::Cancelled);
			});
		ShowAbout();
		if (failure)
			std::rethrow_exception(failure);
	}

	void TGallery::ExerciseShowcases(const std::filesystem::path& capture)
	{
		TApplication app(GetContext());
		for (size_t i = 0; i < Showcases.size(); ++i)
		{
			std::puts(Showcases[i].Name.c_str());
			std::fflush(stdout);
			OpenShowcase(i,
				[&](TShowcaseWindow& window)
				{
					if (capture.empty())
					{
						window.VerifyExample();
					}
					else
					{
						for (auto mode : { TColorMode::Light, TColorMode::Dark })
						{
							app.ColorMode = mode;
							Pump(app);
							Capture(window.GetHandle(), capture / (Showcases[i].Name + (mode == TColorMode::Dark ? "-Dark.png" : "-Light.png")));
						}
						if (window.Modal())
							window.FinishModal(TModalResult::Cancelled);
					}
					if (!window.Modal())
						window.Close();
				});
			if (capture.empty() && static_cast<TShowcaseWindow&>(Windows[i].GetRoot()).Modal())
			{
				auto before = Studio.Settings.DisplayName;
				OpenShowcase(i,
					[&](TShowcaseWindow& window)
					{
						auto& name = *GetFormComponent<TTextEdit>(window, "Pages.General.Profile.UserName").Get();
						name.Text = L"Discard this change";
						SendMessageW(GetFormComponent<TButton>(window, "Dismiss").Get()->GetHandle(), BM_CLICK, 0, 0);
					});
				if (Studio.Settings.DisplayName != before)
					throw std::logic_error("Cancelled settings were saved");
			}
		}
	}

	void TGallery::RestoreLayout(std::string_view saved)
	{
		RestoreDockLayout(saved);
		UpdateCommands();
	}

	void TGallery::UpdateCommands()
	{
		Commands.at("Previous")->Enabled = Current > 0;
		Commands.at("Next")->Enabled = Current + 1 < Catalog.size();
		Commands.at("Pause")->Checked = Paused;
		Commands.at("EventLog")->Checked = FormFields.Field_LogPane.Get()->Visible;
		Commands.at("NavigationTool")->Checked = FormFields.Field_NavigationPane.Get()->Visible;
		const auto mode = TApplication(GetContext()).GetColorMode();
		Commands.at("Light")->Checked = mode == TColorMode::Light;
		Commands.at("Dark")->Checked = mode == TColorMode::Dark;
		Commands.at("System")->Checked = mode == TColorMode::System;
		const auto& current = *Commands.at(mode == TColorMode::Dark ? "Dark" : mode == TColorMode::Light ? "Light" : "System");
		ColorModeButton->SetLocalCaption(std::format(L"Color mode: {}", current.GetCaption()));
	}

	void TGallery::Search(std::wstring text)
	{
		Selecting = true;
		FormFields.Field_Search.Get()->Text = text;
		Selecting = false;
		FormFields.Field_NavigationPane.Get()->Visible = true;
		RebuildTree();
	}

	void TGallery::RebuildTree()
	{
		auto& tree = *FormFields.Field_Navigation.Get();
		const auto query = FormFields.Field_Search.Get()->GetEditText();
		Selecting = true;
		tree.BeginUpdate();
		try
		{
			tree.ClearNodes();
			std::map<std::wstring, TComponentRef<TTreeNode>> categories;
			std::ranges::fill(Nodes, TComponentRef<TTreeNode>{});
			bool found = false;
			for (std::size_t i = 0; i < Catalog.size(); ++i)
			{
				const auto& page = Catalog[i];
				if (!page.Matches(query))
					continue;
				found = true;
				// A page without a category is a top-level item of its own.
				TComponentRef<TTreeNode> parent;
				if (!page.Category.empty())
				{
					auto& category = categories[page.Category];
					if (!category)
						category = TComponentRef<TTreeNode>(tree.AddNode({}, page.Category));
					parent = category;
				}
				Nodes[i] = TComponentRef<TTreeNode>(tree.AddNode(parent, page.Title));
			}
			for (auto& [name, node] : categories)
				node.Get()->SetExpanded(true);
			if (!found)
				tree.AddNode({}, L"No matching pages");
			if (Nodes[Current])
				tree.SetSelectedNode(Nodes[Current]);
		}
		catch (...)
		{
			Selecting = false;
			tree.EndUpdate();
			throw;
		}
		tree.EndUpdate();
		Selecting = false;
	}

	void TGallery::ShowPage(std::size_t index)
	{
		const auto& page = Catalog.at(index);
		auto& host = *FormFields.Field_Pages.Get();
		if (!Loaded[index])
		{
			auto loaded = page.Load(GetContext());
			auto& frame = static_cast<TExamplePage&>(loaded.GetFrameRoot());
			frame.Connect(
				page,
				[this](auto& sender, auto event, auto details)
				{
					Log(sender, event, details);
				},
				[this](std::wstring tag)
				{
					Search(std::move(tag));
				},
				[this](std::string_view name)
				{
					OpenShowcase(std::ranges::find(Showcases, name, &TShowcase::Name) - Showcases.begin());
				});
			frame.Place(host.GetPage(index));
			Loaded[index] = std::move(loaded);
		}
		if (Current != index && Loaded[Current])
			static_cast<TExamplePage&>(Loaded[Current].GetFrameRoot()).SetPageActive(false);
		Current = index;
		host.SetPageIndex(static_cast<int>(index));
		static_cast<TExamplePage&>(Loaded[index].GetFrameRoot()).SetPageActive(true);
		Selecting = true;
		if (Nodes[index])
			FormFields.Field_Navigation.Get()->SetSelectedNode(Nodes[index]);
		Selecting = false;
		FormFields.Field_Status.Get()->SetPanelText(0, page.Title);
		UpdateCommands();
	}

	void TGallery::Log(TComponent& sender, std::wstring_view event, std::wstring_view details)
	{
		if (Paused)
			return;
		SYSTEMTIME time{};
		GetLocalTime(&time);
		TListViewItem row;
		row.Key = std::to_string(++Sequence);
		row.Text = std::format(L"{:02}:{:02}:{:02}", time.wHour, time.wMinute, time.wSecond);
		const TComponent* owner = &sender;
		while (owner->GetOwner())
			owner = owner->GetOwner();
		const auto sourceName = [](const TComponent& component)
		{
			return Dcl::Detail::Wide(component.GetName().empty() ? component.GetClassIdentity().GetName() : component.GetName());
		};
		auto source = sourceName(sender);
		if (owner != this && owner != &sender)
			source = sourceName(*owner) + L"." + source;
		row.SubItems = { std::move(source), std::wstring(event), std::wstring(details) };
		if (Rows.size() == 256)
			Rows.pop_back();
		Rows.insert(Rows.begin(), std::move(row));
		auto& events = *FormFields.Field_Events.Get();
		events.SetItems(TListItemCollection(Rows));
		events.EnsureVisible(0);
	}

	void TGallery::ClearLog()
	{
		Rows.clear();
		FormFields.Field_Events.Get()->SetItems({});
	}

	void TGallery::PauseLog()
	{
		Paused = !Paused;
		UpdateCommands();
	}

	void TGallery::DemonstrateOption()
	{
		auto& frame = static_cast<TExamplePage&>(Loaded[Current].GetFrameRoot());
		if (!frame.HasOptions())
			return;
		frame.ToggleOption();
		frame.ToggleOption();
	}

	namespace
	{
		// The color mode menu as it opened. The posted keys then choose the item at ColorModeChoice.
		struct TOpenedMenu
		{
			std::vector<std::wstring> Captions;
			std::vector<bool> Radio, Checked;
		};

		TOpenedMenu OpenedMenu;
		int ColorModeChoice = 0;

		void CALLBACK ColorModeMenuOpened(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD)
		{
			const auto menu = reinterpret_cast<HMENU>(SendMessageW(window, MN_GETHMENU, 0, 0));
			OpenedMenu = {};
			for (int index = 0; index < GetMenuItemCount(menu); ++index)
			{
				wchar_t caption[40]{};
				MENUITEMINFOW item{ sizeof(item) };
				item.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_STRING;
				item.dwTypeData = caption;
				item.cch = 40;
				GetMenuItemInfoW(menu, index, TRUE, &item);
				OpenedMenu.Captions.emplace_back(caption);
				OpenedMenu.Radio.push_back(item.fType & MFT_RADIOCHECK);
				OpenedMenu.Checked.push_back(item.fState & MFS_CHECKED);
			}
			for (int step = 0; step <= ColorModeChoice; ++step)
				PostMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
			PostMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
		}
	} // namespace

	void TGallery::Verify(std::optional<std::size_t> only)
	{
		const auto firstPage = only.value_or(0);
		const auto pageEnd = only ? firstPage + 1 : Catalog.size();
		const auto verify = [](bool ok, const char* message)
		{
			if (!ok)
				throw std::logic_error(message);
		};
		// The Gallery starts on the navigation tree, and no page link holds the keyboard focus. A single page may take the focus when it opens.
		verify(only || GetFocus() == FormFields.Field_Navigation.Get()->GetHandle(), "The Gallery did not start with focus on the navigation tree");
		bool linkFocused = false;
		EnumChildWindows(
			GetHandle(),
			[](HWND window, LPARAM focused) -> BOOL
			{
				wchar_t name[16]{};
				GetClassNameW(window, name, 16);
				if (std::wstring_view(name) != WC_LINK)
					return TRUE;
				LITEM link{};
				link.mask = LIF_ITEMINDEX | LIF_STATE;
				link.stateMask = LIS_FOCUSED;
				for (link.iLink = 0; SendMessageW(window, LM_GETITEM, 0, reinterpret_cast<LPARAM>(&link)); ++link.iLink)
					*reinterpret_cast<bool*>(focused) |= (link.state & LIS_FOCUSED) != 0;
				return TRUE;
			},
			reinterpret_cast<LPARAM>(&linkFocused));
		verify(!linkFocused, "A page link shows a focus cue after startup");
		verify(std::ranges::count_if(Loaded,
				   [](const auto& page)
				   {
					   return bool(page);
				   }) == 1,
			"Pages must load on first visit");
		for (std::size_t i = firstPage; i < pageEnd; ++i)
		{
			std::puts(Catalog[i].Name.c_str());
			std::fflush(stdout);
			ShowPage(i);
			auto& frame = static_cast<TExamplePage&>(Loaded[i].GetFrameRoot());
			const auto before = Sequence;
			frame.Verify();
			// An option that is linked to an action reports the action's OnExecute.
			verify(!frame.HasOptions() ||
					(Sequence >= before + 2 && (Rows.front().SubItems[1] == L"OnClick" || Rows.front().SubItems[1] == L"OnExecute")),
				"Option events did not reach the log");
			// Each tag link names a tag of its page's index, so opening it finds the page.
			const auto tagLinks = GetFormComponent<TLinkLabel>(frame, "Tags").Get()->GetHandle();
			LITEM link{};
			link.mask = LIF_ITEMINDEX | LIF_ITEMID;
			for (link.iLink = 0; SendMessageW(tagLinks, LM_GETITEM, 0, reinterpret_cast<LPARAM>(&link)); ++link.iLink)
				verify(
					std::ranges::find(Catalog[i].Tags, std::wstring_view(link.szID)) != Catalog[i].Tags.end(), "A tag link names no tag of its page");
			const auto after = Sequence;
			PauseLog();
			frame.Verify();
			PauseLog();
			verify(Sequence == after, "Paused log recorded events");
		}
		// At the smallest window size every page keeps its options in view, and its example controls stay within the
		// scroll range of the example area.
		RECT normal{};
		GetWindowRect(GetHandle(), &normal);
		SetWindowPos(GetHandle(), nullptr, 0, 0, 1, 1, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		TApplication(GetContext()).ProcessMessages();
		RECT smallest{};
		GetWindowRect(GetHandle(), &smallest);
		verify(smallest.right - smallest.left < normal.right - normal.left && smallest.bottom - smallest.top < normal.bottom - normal.top,
			"The Gallery did not shrink to its minimum size");
		const auto inside = [](const TPixelBounds& bounds, int width, int height)
		{
			return bounds.Left >= 0 && bounds.Top >= 0 && bounds.Left + bounds.Width <= width && bounds.Top + bounds.Height <= height;
		};
		const auto childrenInside = [&](TWinControl& parent, const TPixelBounds& area)
		{
			for (std::size_t index = 0; index < parent.GetControlCount(); ++index)
			{
				auto& child = parent.GetControl(index);
				if (child.Visible && !inside(child.GetNativeBounds().value(), area.Width, area.Height))
					return false;
			}
			return true;
		};
		for (std::size_t i = firstPage; i < pageEnd; ++i)
		{
			ShowPage(i);
			TApplication(GetContext()).ProcessMessages();
			auto& frame = static_cast<TExamplePage&>(Loaded[i].GetFrameRoot());
			auto& sheet = *GetFormComponent<TTabSheet>(frame, "Views.Example").Get();
			auto& demo = *GetFormComponent<TPanel>(frame, "Views.Example.Demo").Get();
			RECT page{};
			GetClientRect(sheet.GetHandle(), &page);
			const int dpi = static_cast<int>(GetDpiForWindow(demo.GetHandle()));
			if (frame.HasOptions())
			{
				auto& options = *GetFormComponent<TPanel>(frame, "Views.Example.Options").Get();
				auto& settings = static_cast<TScrollingWinControl&>(*options.GetParent());
				RECT settingsClient{};
				GetClientRect(settings.GetHandle(), &settingsClient);
				const auto optionsArea = options.GetNativeBounds().value();
				verify(IsWindowVisible(options.GetHandle()) && inside(settings.GetNativeBounds().value(), page.right, page.bottom) &&
						settingsClient.right >= optionsArea.Width && settings.GetScrollExtent().Height * dpi / 96 + 1 >= optionsArea.Height &&
						childrenInside(options, optionsArea),
					"The options are out of reach at the smallest window size");
			}
			const auto demoArea = demo.GetNativeBounds().value();
			const auto extent = static_cast<TScrollingWinControl&>(*demo.GetParent()).GetScrollExtent();
			verify(childrenInside(demo, demoArea) && extent.Width * dpi / 96 + 1 >= demoArea.Width && extent.Height * dpi / 96 + 1 >= demoArea.Height,
				"An example control is out of reach at the smallest window size");
		}
		SetWindowPos(GetHandle(), nullptr, 0, 0, normal.right - normal.left, normal.bottom - normal.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		TApplication app(GetContext());
		app.ProcessMessages();
		// At the default size every example control is fully visible without scrolling. On a display too small for the client size
		// stored in the form, only the scroll range counts.
		const auto defaultClient = LogicalToPixels(TLogicalSize{ 1170, 740 }, TDpi(GetDpiForWindow(GetHandle())));
		RECT client{};
		GetClientRect(GetHandle(), &client);
		const bool defaultSize = client.right >= defaultClient.Width && client.bottom >= defaultClient.Height;
		const auto fullyVisible = [&](std::size_t page)
		{
			auto& frame = Loaded.at(page).GetFrameRoot();
			auto& demo = *GetFormComponent<TPanel>(frame, "Views.Example.Demo").Get();
			RECT visible{};
			GetClientRect(demo.GetParent()->GetHandle(), &visible);
			const auto demoArea = demo.GetNativeBounds().value();
			return !defaultSize || (inside(demoArea, visible.right, visible.bottom) && childrenInside(demo, demoArea));
		};
		const TColorMode chosenMode = app.ColorMode;
		for (const auto mode : { TColorMode::Light, TColorMode::Dark })
		{
			app.ColorMode = mode;
			app.ProcessMessages();
			for (std::size_t i = firstPage; i < pageEnd; ++i)
			{
				ShowPage(i);
				app.ProcessMessages();
				if (!fullyVisible(i))
					throw std::logic_error("An example control is cut off at the default window size on the page " + Catalog[i].Name);
			}
		}
		// A page that opens before a color mode switch has been processed has the same layout. The page loads again for this.
		const auto reopened = static_cast<std::size_t>(std::ranges::find(Catalog, "ListViews", &TPageEntry::Name) - Catalog.begin());
		if (!only || *only == reopened)
		{
			for (const auto mode : { TColorMode::Light, TColorMode::Dark })
			{
				if (only)
					FormFields.Field_Pages.Get()->SetPageIndex(0);
				else
					ShowPage(0);
				Loaded.at(reopened) = {};
				app.ColorMode = mode;
				ShowPage(reopened);
				app.ProcessMessages();
				verify(fullyVisible(reopened), "An example control is cut off on a page opened directly after a color mode switch");
			}
		}
		app.ColorMode = chosenMode;
		app.ProcessMessages();
		if (only)
		{
			if (Catalog[*only].Name == "AppSamples")
				VerifySamples(false);
			return;
		}
		// Opens a tag link from the keyboard as a user does: Tab moves from the first link to the tag, Enter opens it.
		const auto openTag = [&](std::string_view name, std::wstring_view tag)
		{
			const auto page = std::ranges::find(Catalog, name, &TPageEntry::Name) - Catalog.begin();
			ShowPage(page);
			const auto links = GetFormComponent<TLinkLabel>(Loaded.at(page).GetFrameRoot(), "Tags").Get()->GetHandle();
			const auto press = [links](WPARAM key)
			{
				SendMessageW(links, WM_KEYDOWN, key, 0);
				SendMessageW(links, WM_KEYUP, key, 0xC0000001);
			};
			LITEM link{};
			link.mask = LIF_ITEMINDEX | LIF_ITEMID;
			link.iLink = -1;
			do
			{
				++link.iLink;
				verify(SendMessageW(links, LM_GETITEM, 0, reinterpret_cast<LPARAM>(&link)), "The page has no link for the tag");
			}
			while (std::wstring_view(link.szID) != tag);
			SetFocus(links);
			LITEM first{};
			first.mask = LIF_ITEMINDEX | LIF_STATE;
			first.state = first.stateMask = LIS_FOCUSED;
			SendMessageW(links, LM_SETITEM, 0, reinterpret_cast<LPARAM>(&first));
			for (int step = 0; step < link.iLink; ++step)
				press(VK_TAB);
			press(VK_RETURN);
			verify(FormFields.Field_Search.Get()->GetEditText() == L"#" + std::wstring(tag) && Nodes.at(page), "Tag link did not find its page");
		};
		openTag("Panels", L"Container");
		openTag("DateTime", L"Date & Time");
		openTag("AppSamples", L"Layout");
		ShowPage(std::ranges::find(Catalog, "FindReplace", &TPageEntry::Name) - Catalog.begin());
		for (auto [command, mode] : { std::pair{ "Dark", TColorMode::Dark }, { "System", TColorMode::System }, { "Light", TColorMode::Light } })
		{
			Commands.at(command)->Execute();
			verify(TApplication(GetContext()).GetColorMode() == mode && Commands.at(command)->Checked, "Color mode action failed");
			if (TApplication(GetContext()).IsDarkModeEnabled())
			{
				auto& proof = *GetFormComponent<TRichEdit>(Loaded[Current].GetFrameRoot(), "Views.Example.Demo.Proof").Get();
				const auto ink = proof.GetSelAttributes();
				verify(!(ink.dwEffects & CFE_AUTOCOLOR) && ink.crTextColor == SystemColor(COLOR_WINDOWTEXT),
					"Plain text did not pick up the dark foreground");
			}
		}
		// The toolbar's color mode drop-down lists the modes as radio items with the current one checked. Choosing one sets the mode,
		// the View menu check and the button caption. The arrow opens the menu, and so does a click on the caption.
		const auto toolbar = FormFields.Field_Toolbar.Get()->GetHandle();
		static constexpr std::array modes{ TColorMode::System, TColorMode::Light, TColorMode::Dark };
		static constexpr std::array actions{ "System", "Light", "Dark" };
		const std::vector<std::wstring> names{ L"System", L"Light", L"Dark" };
		const auto buttonCaption = [&]
		{
			wchar_t caption[64]{};
			SendMessageW(toolbar, TB_GETBUTTONTEXTW, ColorModeButton->GetNativeCommandId(), reinterpret_cast<LPARAM>(caption));
			return std::wstring(caption);
		};
		const auto chooseColorMode = [&](std::size_t choice, bool arrow)
		{
			// The toolbar lays out a changed caption on its next message pass, so the button is measured after it.
			app.ProcessMessages();
			const auto id = ColorModeButton->GetNativeCommandId();
			RECT button{}, dropDown{};
			SendMessageW(toolbar, TB_GETRECT, id, reinterpret_cast<LPARAM>(&button));
			SendMessageW(toolbar, TB_GETITEMDROPDOWNRECT, SendMessageW(toolbar, TB_COMMANDTOINDEX, id, 0), reinterpret_cast<LPARAM>(&dropDown));
			const auto point =
				MAKELPARAM(arrow ? (dropDown.left + dropDown.right) / 2 : (button.left + dropDown.left) / 2, (button.top + button.bottom) / 2);
			const auto current = std::ranges::find(modes, app.GetColorMode()) - modes.begin();
			ColorModeChoice = static_cast<int>(choice);
			OpenedMenu = {};
			const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, ColorModeMenuOpened,
				GetCurrentProcessId(), GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
			// A real click starts with the pointer over the button, so the move comes first.
			PostMessageW(toolbar, WM_MOUSEMOVE, 0, point);
			PostMessageW(toolbar, WM_LBUTTONDOWN, MK_LBUTTON, point);
			PostMessageW(toolbar, WM_LBUTTONUP, 0, point);
			app.ProcessMessages();
			UnhookWinEvent(hook);
			verify(OpenedMenu.Captions == names && std::ranges::count(OpenedMenu.Radio, true) == 3,
				"Color mode drop-down does not list the modes as radio items");
			verify(OpenedMenu.Checked[current] && std::ranges::count(OpenedMenu.Checked, true) == 1,
				"Color mode drop-down does not check the current mode");
			verify(app.GetColorMode() == modes[choice] && Commands.at(actions[choice])->Checked && buttonCaption() == L"Color mode: " + names[choice],
				"Choosing from the color mode drop-down failed");
		};
		const auto original = static_cast<std::size_t>(std::ranges::find(modes, app.GetColorMode()) - modes.begin());
		chooseColorMode(2, true);
		chooseColorMode(original, false);
		// A mode set from code moves the menu check and the caption too.
		const auto other = original == 2 ? 1 : 2;
		app.ColorMode = modes[other];
		verify(Commands.at(actions[other])->Checked && !Commands.at(actions[original])->Checked,
			"The color mode commands did not follow a mode set from code");
		app.ProcessMessages();
		verify(buttonCaption() == L"Color mode: " + names[other], "The color mode button caption did not follow a mode set from code");
		app.ColorMode = modes[original];
		// The About box opens centered with OK focused, closes on Enter and Esc and gives focus back.
		const auto verifyAbout = [&](WPARAM key, HWND focus)
		{
			SetFocus(focus);
			Pump(app);
			std::exception_ptr failure;
			GetContext().GetDispatcher().Queue(TComponentRef<TComponent>(*this),
				[&]
				{
					auto& box = static_cast<TForm&>(AboutBox.GetRoot());
					try
					{
						RECT about{}, gallery{};
						verify(GetWindowRect(box.GetHandle(), &about) && GetWindowRect(GetHandle(), &gallery) &&
								std::abs(about.left + about.right - gallery.left - gallery.right) <= 2 &&
								std::abs(about.top + about.bottom - gallery.top - gallery.bottom) <= 2,
							"About box is not centered on the Gallery");
						verify(GetWindow(box.GetHandle(), GW_OWNER) == GetHandle() &&
								GetFocus() == GetFormComponent<TButton>(box, "Close").Get()->GetHandle(),
							"About box OK button is not focused");
						verify(
							GetFormComponent<TLabel>(box, "Version").Get()->GetCaption().find(DCL_GALLERY_CONFIGURATION) != std::wstring_view::npos,
							"About box does not show the build configuration");
						PostMessageW(GetFocus(), WM_KEYDOWN, key, 0);
					}
					catch (...)
					{
						failure = std::current_exception();
						box.FinishModal(TModalResult::Cancelled);
					}
				});
			Commands.at("About")->Execute();
			if (failure)
				std::rethrow_exception(failure);
			verify(!IsWindowVisible(static_cast<TForm&>(AboutBox.GetRoot()).GetHandle()) && GetFocus() == focus,
				"About box did not close and return focus");
		};
		const auto dateTime = std::ranges::find(Catalog, "DateTime", &TPageEntry::Name) - Catalog.begin();
		ShowPage(dateTime);
		verifyAbout(VK_RETURN, FormFields.Field_Navigation.Get()->GetHandle());
		Commands.at("Dark")->Execute();
		verifyAbout(
			VK_ESCAPE, GetFormComponent<TDateTimePicker>(Loaded[dateTime].GetFrameRoot(), "Views.Example.Demo.SessionDate").Get()->GetHandle());
		Commands.at("Light")->Execute();
		Commands.at("EventLog")->Execute();
		verify(!FormFields.Field_LogPane.Get()->Visible, "Hide event log failed");
		const auto hiddenLayout = SaveDockLayout();
		Commands.at("ResetLayout")->Execute();
		verify(FormFields.Field_LogPane.Get()->Visible, "Reset layout failed");
		RestoreLayout(hiddenLayout);
		verify(!FormFields.Field_LogPane.Get()->Visible, "Dock layout did not restore pane visibility");
		// A class that only a sample's form uses, a sample's title and its tags find the App samples page.
		const auto appSamples = std::ranges::find(Catalog, "AppSamples", &TPageEntry::Name) - Catalog.begin();
		for (const auto query : { L"DirectoryOutline", L"tdirectoryoutline" })
		{
			Search(query);
			verify(Nodes[appSamples] &&
					std::ranges::count_if(Nodes,
						[](const auto& node)
						{
							return bool(node);
						}) == 1,
				"A class used only in an app sample did not list the App samples page alone");
		}
		for (const auto& sample : Showcases)
		{
			Search(sample.Title);
			verify(bool(Nodes[appSamples]), "The title of an app sample did not find the App samples page");
			for (const auto& tag : sample.Tags)
			{
				Search(L"#" + tag);
				verify(bool(Nodes[appSamples]), "A tag of an app sample did not find the App samples page");
			}
		}
		Search(L"#num spin project");
		verify(Nodes[1] &&
				std::ranges::count_if(Nodes,
					[](auto n)
					{
						return bool(n);
					}) == 1,
			"Tag and keyword search differs");
		const auto dragDrop = std::ranges::find(Catalog, "DragDrop", &TPageEntry::Name) - Catalog.begin();
		for (const auto query : { L"files", L"Explorer", L"drop", L"OLE" })
		{
			Search(query);
			verify(bool(Nodes[dragDrop]), "A drag and drop search word did not find the Drag and drop page");
		}
		// Typing a class name, with or without its T, lists exactly the pages whose forms use that class.
		for (const auto& [query, type] : { std::pair{ std::wstring_view(L"ColorBox"), std::string_view("\"TColorBox\"") },
				 { L"TColorGrid", "\"TColorGrid\"" }, { L"tlookupcombobox", "\"TLookupComboBox\"" } })
		{
			Search(L"");
			SetFocus(FormFields.Field_Search.Get()->GetHandle());
			for (const auto character : query)
				PostMessageW(GetFocus(), WM_CHAR, character, 1);
			app.ProcessMessages();
			verify(FormFields.Field_Search.Get()->GetEditText() == query, "Typing did not reach the page search");
			for (std::size_t page = 0; page < Catalog.size(); ++page)
				verify(bool(Nodes[page]) == (Catalog[page].FormSource.find(type) != std::string::npos),
					"A class name search did not list exactly the pages that use the class");
		}
		Search(L"");
		auto& nav = *FormFields.Field_Navigation.Get();
		const auto groups = std::ranges::find(Catalog, "Groups", &TPageEntry::Name) - Catalog.begin();
		nav.SetSelectedNode(Nodes[groups]);
		RECT text{}, bounds{};
		GetClientRect(nav.GetHandle(), &bounds);
		verify(TreeView_GetItemRect(nav.GetHandle(), TreeView_GetSelection(nav.GetHandle()), &text, TRUE) && text.right <= bounds.right &&
				!(GetWindowLongPtrW(nav.GetHandle(), GWL_STYLE) & WS_HSCROLL),
			"Navigation label exceeds the pane");
		ClearLog();
		verify(FormFields.Field_Events.Get()->GetItems().GetCount() == 0, "Clear log failed");
		RestoreLayout(DefaultLayout);
		VerifySamples(true);
		ExerciseShowcases();
	}

	// Selects the App samples page with the mouse, the Down key and Next, then launches every sample from its button.
	void TGallery::VerifySamples(bool navigation)
	{
		const auto verify = [](bool ok, const char* message)
		{
			if (!ok)
				throw std::logic_error(message);
		};
		TApplication app(GetContext());
		// A failure in an event is stored in the application, so it is raised again here.
		const auto pump = [&]
		{
			app.ProcessMessages();
			if (const auto failure = app.GetLastException())
				std::rethrow_exception(failure);
		};
		const auto page = static_cast<std::size_t>(std::ranges::find(Catalog, "AppSamples", &TPageEntry::Name) - Catalog.begin());
		const auto click = [](HWND window, const RECT& area)
		{
			const auto point = MAKELPARAM((area.left + area.right) / 2, (area.top + area.bottom) / 2);
			PostMessageW(window, WM_MOUSEMOVE, 0, point);
			PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
			PostMessageW(window, WM_LBUTTONUP, 0, point);
		};
		if (navigation)
		{
			const auto pageOnly = [&](const char* message)
			{
				pump();
				verify(Current == page &&
						std::ranges::none_of(Windows,
							[](const TLoadedForm& window)
							{
								return bool(window);
							}),
					message);
			};
			const auto tree = FormFields.Field_Navigation.Get()->GetHandle();
			// The page is the last top-level item, also in the results of a search.
			const auto clickPage = [&]
			{
				auto item = TreeView_GetRoot(tree);
				while (const auto next = TreeView_GetNextSibling(tree, item))
					item = next;
				verify(!TreeView_GetChild(tree, item), "App samples is not a single item of the navigation tree");
				TreeView_EnsureVisible(tree, item);
				RECT area{};
				TreeView_GetItemRect(tree, item, &area, TRUE);
				click(tree, area);
			};
			ShowPage(0);
			clickPage();
			pageOnly("Clicking App samples in the tree did not show just the page");
			ShowPage(page - 1);
			SetFocus(tree);
			PostMessageW(tree, WM_KEYDOWN, VK_DOWN, 1);
			PostMessageW(tree, WM_KEYUP, VK_DOWN, 0xC0000001);
			pageOnly("The Down key in the tree did not show just the App samples page");
			ShowPage(page - 1);
			pump();
			const auto toolbar = FormFields.Field_Toolbar.Get()->GetHandle();
			RECT next{};
			SendMessageW(toolbar, TB_GETITEMRECT, 1, reinterpret_cast<LPARAM>(&next));
			click(toolbar, next);
			pageOnly("Next did not show just the App samples page");
			ShowPage(0);
			Search(L"Settings dialog");
			clickPage();
			pageOnly("Choosing the page from a search did not show just the App samples page");
			Search(L"");
		}

		// Space, Enter and the mouse each launch a sample. Launching an open sample brings the same window back to the front.
		const auto shown = [&]
		{
			return std::ranges::count_if(Windows,
				[](const TLoadedForm& window)
				{
					return window && IsWindowVisible(window.GetRoot().GetHandle());
				});
		};
		for (std::size_t i = 0; i < Showcases.size(); ++i)
		{
			auto& launcher = *GetFormComponent<TButton>(Loaded[page].GetFrameRoot(), "Views.Example.Demo." + Showcases[i].Name).Get();
			const auto button = launcher.GetHandle();
			RECT client{};
			GetClientRect(button, &client);
			verify(launcher.GetCaption() == Showcases[i].Title && !launcher.CommandLinkHint.empty(), "A launch button does not describe its sample");
			const auto pressKey = [&](WPARAM key)
			{
				SetActiveWindow(GetHandle());
				SetFocus(button);
				PostMessageW(button, WM_KEYDOWN, key, 1);
				PostMessageW(button, WM_KEYUP, key, 0xC0000001);
			};
			// Other pages may log an event of their own meanwhile, so only the launch rows count.
			auto logged = Sequence;
			const auto loggedOnce = [&]
			{
				const auto first = std::exchange(logged, Sequence);
				return std::ranges::count_if(Rows.begin(), Rows.begin() + static_cast<std::ptrdiff_t>(Sequence - first),
						   [&](const TListViewItem& row)
						   {
							   return row.SubItems[2] == L"Open " + Showcases[i].Title;
						   }) == 1;
			};
			if (Showcases[i].Name == "StudioSettings")
			{
				for (const bool enter : { false, true })
				{
					if (enter)
						pressKey(VK_RETURN);
					else
						click(button, client);
					// The dialog's modal loop delivers the queued check after the posted input has opened the dialog.
					bool opened = false;
					GetContext().GetDispatcher().Queue(TComponentRef<TComponent>(*this),
						[&]
						{
							auto& dialog = Windows[i].GetRoot();
							opened = IsWindowVisible(dialog.GetHandle()) && !IsWindowEnabled(GetHandle()) && shown() == 1;
							SendMessageW(GetFormComponent<TButton>(dialog, "Dismiss").Get()->GetHandle(), BM_CLICK, 0, 0);
						});
					pump();
					verify(opened && shown() == 0 && IsWindowEnabled(GetHandle()), "The settings dialog did not open modally and close");
					verify(loggedOnce(), "Launching the settings dialog was not logged once");
				}
				continue;
			}
			const auto inFront = [&]
			{
				return Windows[i] && shown() == 1 && GetActiveWindow() == Windows[i].GetRoot().GetHandle();
			};
			pressKey(VK_SPACE);
			pump();
			verify(inFront(), "Space on a launch button did not open its sample");
			verify(loggedOnce(), "Launching a sample with Space was not logged once");
			const auto window = Windows[i].GetRoot().GetHandle();
			SetActiveWindow(GetHandle());
			click(button, client);
			pump();
			verify(inFront() && Windows[i].GetRoot().GetHandle() == window, "Clicking a launch button did not bring its open sample to the front");
			verify(loggedOnce(), "Launching a sample with the mouse was not logged once");
			Windows[i].GetRoot().Close();
			verify(shown() == 0, "A sample did not close");
			pressKey(VK_RETURN);
			pump();
			verify(inFront(), "Enter on a launch button did not open its sample");
			verify(loggedOnce(), "Launching a sample with Enter was not logged once");
			Windows[i].GetRoot().Close();
			verify(shown() == 0, "A sample did not close");
		}
	}
} // namespace Gallery
