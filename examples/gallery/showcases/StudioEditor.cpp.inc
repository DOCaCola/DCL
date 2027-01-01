class TStudioEditor final : public TShowcaseWindow
{
public:
	using TShowcaseWindow::TShowcaseWindow;
	DclForm_StudioEditor::Fields FormFields;

	void Configure(TStudioSession&) override
	{
		auto& f = FormFields;
		auto& list = Create<TActionList>();
		SetActionList(TComponentRef<TActionList>(list));
		auto& manager = Create<TActionManager>();
		manager.ActionList = TComponentRef<TActionList>(list);
		manager.ColorMap = TComponentRef<TActionBarColorMap>(Create<TFlatLightColorMap>());
		auto& menu = manager.AddActionBar();
		f.Field_Menu.Get()->SetActionBar(TComponentRef<TActionBarItem>(menu));
		auto& file = menu.AddItem();
		file.Caption = L"&File";
		auto& edit = menu.AddItem();
		edit.Caption = L"&Edit";
		using G = Dcl::Detail::TCommandGlyph;
		const std::array glyphs{ G::Open, G::Save, G::Browse, G::Replace };
		auto& images = Dcl::Detail::CreateCommandImages(*this, "EditorIcons", glyphs);
		f.Field_Tools.Get()->SetImages(TComponentRef<TImageList>(images));
		list.SetImages(TComponentRef<TImageList>(images));
		auto command = [&](TActionClients& group, const wchar_t* label, int image, std::optional<TShortcut> shortcut, auto run)
		{
			auto& a = list.Add();
			a.Caption = label;
			a.ImageIndex = image;
			a.SetShortcut(shortcut);
			a.GetOnExecute().BindRuntime(*this,
				[run](TComponent&)
				{
					run();
				});
			group.AddItem().Action = TComponentRef<TAction>(a);
			if (image >= 0)
				f.Field_Tools.Get()->AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(a));
		};
		command(file, L"&Open…", 0, TShortcut{ 'O', true },
			[this]
			{
				OpenDocument();
			});
		command(file, L"&Save", 1, TShortcut{ 'S', true },
			[this]
			{
				SaveDocument(false);
			});
		command(file, L"Save &as…", -1, TShortcut{ 'S', true, true },
			[this]
			{
				SaveDocument(true);
			});
		command(edit, L"&Find…", 2, TShortcut{ 'F', true },
			[this]
			{
				FormFields.Field_Find.Get()->Execute(*this);
			});
		command(edit, L"&Replace…", 3, TShortcut{ 'H', true },
			[this]
			{
				FormFields.Field_Replace.Get()->Execute(*this);
			});
		command(edit, L"&Font…", -1, {},
			[this]
			{
				auto& dialog = *FormFields.Field_Typeface.Get();
				if (dialog.Execute(*this))
					FormFields.Field_Document.Get()->SetFont(dialog.Font);
			});
		for (auto* dlg : { f.Field_Find.Get(), static_cast<TFindDialog*>(f.Field_Replace.Get()) })
			dlg->GetOnFind().BindRuntime(*this,
				[this, dlg](TComponent&)
				{
					Search(*dlg, false);
				});
		f.Field_Replace.Get()->GetOnReplace().BindRuntime(*this,
			[this](TComponent&)
			{
				Search(*FormFields.Field_Replace.Get(), true);
			});
		f.Field_Document.Get()->GetOnChange().BindRuntime(*this,
			[this](TComponent&)
			{
				dirty = true;
				Status();
			});
		Status();
	}

	void VerifyExample() override
	{
		auto& dlg = *FormFields.Field_Find.Get();
		dlg.FindText = L"cover";
		Search(dlg, false);
		auto sel = FormFields.Field_Document.Get()->GetSelection();
		Require(sel.End - sel.Start == 5, "Editor find selection");
		auto& replace = *FormFields.Field_Replace.Get();
		replace.FindText = L"cover";
		replace.ReplaceText = L"jacket";
		Search(replace, true);
		Require(FormFields.Field_Document.Get()->FindText(L"jacket", 0, 260, FR_DOWN) >= 0, "Editor replacement");
	}

private:
	fs::path path;
	bool dirty = false;

	void Status()
	{
		auto title = path.empty() ? std::wstring(L"Studio notes") : path.filename().wstring();
		Caption = title + L" — Studio editor";
		FormFields.Field_Status.Get()->SimpleText =
			std::format(L"{}   ·   {} lines", dirty ? L"Modified" : L"Ready", FormFields.Field_Document.Get()->GetLines().GetCount());
	}

	void Search(TFindDialog& dlg, bool replace)
	{
		const auto count = MatchDocument(*FormFields.Field_Document.Get(), dlg, replace);
		FormFields.Field_Status.Get()->SimpleText = count ? std::format(L"{} match{}", count, count == 1 ? L"" : L"es") : L"No match";
	}

	void OpenDocument()
	{
		auto& f = FormFields;
		auto next = f.Field_OpenFile.Get()->Execute(*this);
		if (!next)
			return;
		if (dirty)
		{
			auto& confirm = Create<TTaskDialog>();
			confirm.Caption = L"Studio editor";
			confirm.Title = L"Discard unsaved changes?";
			confirm.CommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
			confirm.DefaultButton = IDNO;
			confirm.Execute(*this);
			const auto choice = confirm.GetModalResult();
			Erase(confirm);
			if (choice != IDYES)
				return;
		}
		try
		{
			f.Field_Document.Get()->LoadFromFile(*next);
			path = *next;
			dirty = false;
			Status();
		}
		catch (const std::exception&)
		{
			f.Field_Status.Get()->SimpleText = L"Could not open " + next->wstring();
		}
	}

	void SaveDocument(bool choose)
	{
		auto destination = path;
		if (choose || destination.empty())
		{
			auto result = FormFields.Field_SaveFile.Get()->Execute(*this);
			if (!result)
				return;
			destination = *result;
		}
		try
		{
			FormFields.Field_Document.Get()->SaveToFile(destination);
			path = destination;
			dirty = false;
			Status();
		}
		catch (const std::exception&)
		{
			FormFields.Field_Status.Get()->SimpleText = L"Could not save " + destination.wstring();
		}
	}
};
