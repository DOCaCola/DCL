class TDockWorkspace final : public TShowcaseWindow
{
public:
	using TShowcaseWindow::TShowcaseWindow;
	DclForm_DockWorkspace::Fields FormFields;

	void Configure(TStudioSession& session) override
	{
		state = &session;
		auto& f = FormFields;
		auto& details = *f.Field_Details.Get();
		details.SetOptions(details.GetOptions() & ~static_cast<TGridOptions>(TGridOption::Editing));
		auto& site = *f.Field_Site.Get();
		Require(f.Field_Outline.Get()->ManualDock(site, TAlign::Left) && f.Field_Inspector.Get()->ManualDock(site, TAlign::Right),
			"Workspace tools could not dock");
		initial = SaveDockLayout();
		auto add = [&](const wchar_t* title, auto run)
		{
			auto& item = f.Field_Commands.Get()->AddItem(TToolBarButtonStyle::Push);
			item.SetLocalCaption(title);
			item.GetOnClick().BindRuntime(*this,
				[run](TComponent&)
				{
					run();
				});
		};
		add(L"Save layout",
			[this]
			{
				Save();
			});
		add(L"Restore layout",
			[this]
			{
				Restore();
			});
		add(L"Reset layout",
			[this]
			{
				RestoreDockLayout(initial);
				Status(L"Default layout");
			});
		f.Field_Sections.Get()->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				SelectSection();
			});
		f.Field_Sections.Get()->SetSelectedIndex(0);
		SelectSection();
		Status(L"Drag a caption to rearrange the workspace.");
		if (!state->LayoutFile.empty() && fs::exists(state->LayoutFile))
			Restore();
	}

	void VerifyExample() override
	{
		auto& f = FormFields;
		const auto Bar = f.Field_Commands.Get()->GetHandle();
		Require(IsChild(f.Field_Site.Get()->GetHandle(), GetFocus()) && SendMessageW(Bar, TB_GETHOTITEM, 0, 0) == -1,
			"A workspace command was highlighted on opening");
		Save();
		Require(!state->SavedLayout.empty(), "Workspace save produced no layout");
		f.Field_Inspector.Get()->Visible = false;
		Restore();
		Require(f.Field_Inspector.Get()->Visible, "Workspace restore did not restore the inspector");
		f.Field_Sections.Get()->SetSelectedIndex(1);
		SelectSection();
		Require(f.Field_Canvas.Get()->GetLines().GetValues()[0] == L"Editorial", "Section selection did not update proof");
	}

private:
	TStudioSession* state{};
	std::string initial;

	void SelectSection()
	{
		auto& f = FormFields;
		const std::size_t i = f.Field_Sections.Get()->GetSelectedIndex().value_or(0);
		constexpr std::array titles{ L"Cover", L"Editorial", L"Colophon" };
		constexpr std::array copy{ L"A field guide to printmaking", L"Notes from the composing room", L"Typeset and printed in the studio" };
		f.Field_Canvas.Get()->SetLines(TStringList(std::array<std::wstring_view, 3>{ titles.at(i), L"", copy.at(i) }));
		const auto section = std::wstring(L"Section=") + titles.at(i);
		const auto page = std::format(L"Page={}", i + 1);
		f.Field_Details.Get()->SetStrings(TStringList(std::array<std::wstring_view, 3>{ section, page, L"Edition=Morning" }));
	}

	void Status(const std::wstring& value)
	{
		FormFields.Field_Status.Get()->SimpleText = value;
	}

	void Save()
	{
		const auto layout = SaveDockLayout();
		if (!state->LayoutFile.empty())
		{
			try
			{
				fs::create_directories(state->LayoutFile.parent_path());
				std::ofstream out;
				out.exceptions(std::ios::failbit | std::ios::badbit);
				out.open(state->LayoutFile, std::ios::binary);
				out << layout;
				out.close();
			}
			catch (const std::exception&)
			{
				Status(L"Could not save this layout.");
				return;
			}
		}
		state->SavedLayout = layout;
		Status(L"Layout saved");
	}

	void Restore()
	{
		try
		{
			auto layout = state->SavedLayout;
			if (layout.empty() && !state->LayoutFile.empty() && fs::exists(state->LayoutFile))
			{
				std::ifstream in(state->LayoutFile, std::ios::binary);
				if (!in)
					throw std::runtime_error("Cannot read saved layout");
				layout.assign(std::istreambuf_iterator<char>(in), {});
			}
			if (layout.empty())
			{
				Status(L"Save a layout first.");
				return;
			}
			RestoreDockLayout(layout);
			Status(L"Layout restored");
		}
		catch (const std::exception&)
		{
			RestoreDockLayout(initial);
			Status(L"Could not restore the saved layout. Using the default.");
		}
	}
};
