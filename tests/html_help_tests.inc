#include "html_help_opener.inc"

void HtmlHelpRuntime()
{
	THtmlHelpReceipt Shell;
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->Visible = false;
	auto& Settings = Form->Create<TApplicationProperties>();
	auto& Database = Form->Create<THTMLHelpDatabase>();
	auto& Viewer = Form->Create<THTMLBrowserHelpViewer>();
	CHECK(Database.BaseURL.empty() && Database.KeywordPrefix.empty() && !Database.GetViewer() && !Settings.GetHelpDatabase());
	for (const auto Base : { L"relative", L"C:docs", L"\\\\server\\help", L"http://other/", L"file:///C:/Help", L"https:///",
			 L"https://docs.test/?next=", L"C:\\Help:stream" })
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Database.SetBaseURL(Base);
			}));
	CHECK(!App.RequestHelp(L"") && Shell.Destinations.empty());
	unsigned Offers = 0, Older = 0, Idles = 0;
	auto& Hooks = Form->Create<TApplicationEvents>();
	Settings.GetOnHelp().BindRuntime(Settings,
		[&](TComponent&, const std::wstring&, bool&)
		{
			++Older;
		});
	Hooks.GetOnHelp().BindRuntime(Hooks,
		[&](TComponent& Sender, const std::wstring& Key, bool& Handled)
		{
			CHECK(&Sender == &Hooks && !Handled);
			++Offers;
			if (Key == L"consume")
				Handled = true;
			if (Key == L"close")
				Form->Close();
		});
	Settings.GetOnIdle().BindRuntime(Settings,
		[&](TComponent&, bool&)
		{
			++Idles;
			CHECK(App.RequestHelp(L"consume") && Offers == 1 && Older == 0);
			CHECK(!App.RequestHelp(L"") && Older == 1);
			Settings.SetHelpDatabase(TComponentRef<THTMLHelpDatabase>(Database));
			CHECK(!App.RequestHelp(L""));
			Database.SetViewer(TComponentRef<THTMLBrowserHelpViewer>(Viewer));
			CHECK(!App.RequestHelp(L""));
			Database.SetBaseURL(L"https://docs.example.test/manual");
			Database.SetKeywordPrefix(L"DCL:");
			for (const auto Key : { L"ignored", L"DCL:", L"dcl:Topic", L"DCL:../Topic", L"DCL:a/b", L"DCL:a\\b", L"DCL:https://host", L"DCL:%2e",
					 L"DCL:a?b", L"DCL:\u00e9" })
				CHECK(!App.RequestHelp(Key));
			CHECK(Shell.Destinations.empty());
			CHECK(App.RequestHelp(L"DCL:Topic_1-A"));
			HELPINFO Info{ sizeof(HELPINFO) };
			Info.iContextType = HELPINFO_WINDOW;
			Info.hItemHandle = Form->GetHandle();
			const auto Before = Offers;
			CHECK(SendMessageW(Form->GetHandle(), WM_HELP, 0, reinterpret_cast<LPARAM>(&Info)) == TRUE && Offers == Before + 1);
			Database.SetBaseURL(L"C:\\Help files\\");
			CHECK(App.RequestHelp(L"DCL:Topic_1-A") && App.RequestHelp(L""));
			CHECK((Shell.Destinations ==
				std::vector<std::wstring>{ L"https://docs.example.test/manual/Topic_1-A.html", L"https://docs.example.test/manual/index.html",
					L"C:\\Help files\\Topic_1-A.html", L"C:\\Help files\\index.html" }));
			CHECK(Shell.Valid && Shell.Owner == Form->GetHandle());
			Shell.Fail = true;
			try
			{
				App.RequestHelp(L"");
				CHECK(false);
			}
			catch (const std::system_error& E)
			{
				CHECK(E.code().value() == ERROR_NO_ASSOCIATION);
			}
			Shell.Fail = false;
			CHECK(!App.RequestHelp(L"close") && Shell.Destinations.size() == 5);
		});
	CHECK(App.Run(*Form) == 0 && Idles == 1 && !App.GetLastException());
	CHECK(!App.RequestHelp(L"") && Shell.Destinations.size() == 5);
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Form);
	auto& Options = Dialog->Create<TApplicationProperties>();
	auto& ModalDB = Dialog->Create<THTMLHelpDatabase>();
	ModalDB.BaseURL = L"https://modal.example.test/";
	Options.SetHelpDatabase(TComponentRef<THTMLHelpDatabase>(ModalDB));
	ModalDB.SetViewer(TComponentRef<THTMLBrowserHelpViewer>(Viewer));
	Options.GetOnIdle().BindRuntime(Options,
		[&](TComponent&, bool&)
		{
			HELPINFO Info{ sizeof(HELPINFO) };
			CHECK(!SendMessageW(Form->GetHandle(), WM_HELP, 0, reinterpret_cast<LPARAM>(&Info)));
			CHECK(
				App.RequestHelp(L"") && Shell.Owner == Dialog->GetHandle() && Shell.Destinations.back() == L"https://modal.example.test/index.html");
			Dialog->FinishModal(TModalResult::Accepted);
		});
	Settings.GetOnIdle().Clear();
	CHECK(Dialog->ShowModal(*Form, SW_HIDE) == TModalResult::Accepted && Shell.Destinations.size() == 6);
	Options.GetOnIdle().Clear();
	Settings.GetOnIdle().BindRuntime(Settings,
		[&](TComponent&, bool&)
		{
			Shell.Fail = true;
			HELPINFO Info{ sizeof(HELPINFO) };
			SendMessageW(Form->GetHandle(), WM_HELP, 0, reinterpret_cast<LPARAM>(&Info));
			Form->Close();
		});
	CHECK(App.Run(*Form) == 1 && App.GetLastException() && Shell.Destinations.size() == 7);
	if (App.GetLastException())
		try
		{
			std::rethrow_exception(App.GetLastException());
		}
		catch (const std::system_error& E)
		{
			CHECK(E.code().value() == ERROR_NO_ASSOCIATION);
		}
}

void HtmlHelpDocument()
{
	THtmlHelpReceipt Shell;
	TUiContext Ui;
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	TFormDocument Document;
	auto& Data = Document.GetData();
	TFormNode Form, Settings, Database, Viewer;
	Form.Id = "00000000000000000000000000000001";
	Form.Class = "TForm";
	Form.Name = "HelpForm";
	Form.HasParent = true;
	Settings.Id = "00000000000000000000000000000002";
	Settings.Class = "TApplicationProperties";
	Settings.Name = "Settings";
	Database.Id = "00000000000000000000000000000003";
	Database.Class = "THTMLHelpDatabase";
	Database.Name = "Manual";
	Viewer.Id = "00000000000000000000000000000004";
	Viewer.Class = "THTMLBrowserHelpViewer";
	Viewer.Name = "Browser";
	Form.Components = { Settings.Id, Database.Id, Viewer.Id };
	Form.Properties.emplace_back("Visible", false);
	Settings.Properties.emplace_back("HelpDatabase", TDocumentReference(Database.Id));
	Database.Properties.emplace_back("BaseURL", std::string("https://manual.example.test/"));
	Database.Properties.emplace_back("KeywordPrefix", std::string("docs:"));
	Database.Properties.emplace_back("Viewer", TDocumentReference(Viewer.Id));
	Data.Root = Form.Id;
	Data.ZOrder.emplace_back(Form.Id);
	Data.Nodes = { Form, Settings, Database, Viewer };
	const auto Bytes = WriteForm(Document, Catalog);
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TFormLoadOptions Options;
		Options.Components = Components;
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Bytes, Options);
		auto Config = Loaded.GetReference<TApplicationProperties>(Settings.Id);
		auto DB = Loaded.GetReference<THTMLHelpDatabase>(Database.Id);
		CHECK(Config.Get()->GetHelpDatabase().Get() == DB.Get() &&
			DB.Get()->GetViewer().Get() == Loaded.GetReference<THTMLBrowserHelpViewer>(Viewer.Id).Get());
		Loaded.GetRoot().Realize();
		CHECK(Shell.Destinations.empty() && !IsWindowVisible(Loaded.GetRoot().GetHandle()));
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
	}
	Data.Nodes[2].Properties.clear();
	Data.Nodes[2].Properties.emplace_back("BaseURL", std::string("other.exe"));
	CHECK(Throws<TFormError>(
			  [&]
			  {
				  (void)NormalizeForm(Document, Catalog);
			  }) &&
		Shell.Destinations.empty());
}
