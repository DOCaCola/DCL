#include "html_help_opener.inc"

void HtmlHelpDesigner()
{
	THtmlHelpReceipt ShellOpen;
	TFixture F;
	auto& Shell = *F.Shell;
	const auto Place = [&](std::string_view Class)
	{
		F.Select(F.Root());
		DesignerToolboxInput(Shell, Class);
		DesignerTrayBackgroundInput(Shell);
		Access::Settle(Shell);
		const auto Id = Access::Selected(Shell);
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Class);
		CHECK(F.Control<TListView>("ComponentTray").FindItem(Id));
		return Id;
	};
	const auto Viewer = Place("THTMLBrowserHelpViewer"), Database = Place("THTMLHelpDatabase");
	const auto SetText = [&](std::string_view Key, std::wstring_view Text)
	{
		F.Type(Key, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	SetText("BaseURL", L"https://example.test/help/");
	SetText("KeywordPrefix", L"docs:");
	CustomChoose(F, "Viewer", Wide(Viewer));
	const auto Settings = Place("TApplicationProperties");
	CustomChoose(F, "HelpDatabase", Wide(Database));
	SetText("OnHelp", L"RequestTopic");
	const auto Authored = F.Snapshot();
	const auto CheckLinks = [&](const std::string& Config, const std::string& DB, const std::string& Browser)
	{
		const auto Snapshot = F.Snapshot();
		CHECK(std::get<TDocumentReference>(Value(Node(Snapshot.GetDocument(), Config), "HelpDatabase")).Id == DB);
		CHECK(std::get<TDocumentReference>(Value(Node(Snapshot.GetDocument(), DB), "Viewer")).Id == Browser);
		const auto Options = Access::Preview(Shell).GetReference<TApplicationProperties>(Config);
		const auto Data = Access::Preview(Shell).GetReference<THTMLHelpDatabase>(DB);
		CHECK(Options && Data && Options.Get()->GetHelpDatabase().Get() == Data.Get());
		CHECK(Data.Get()->GetViewer().Get() == Access::Preview(Shell).GetReference<THTMLBrowserHelpViewer>(Browser).Get());
		CHECK(Data.Get()->BaseURL == L"https://example.test/help/" && Data.Get()->KeywordPrefix == L"docs:");
		CHECK(Options.Get()->GetOnHelp().GetBindingKind() == TEventBindingKind::Empty && ShellOpen.Destinations.empty());
	};
	CheckLinks(Settings, Database, Viewer);
	F.Select(Viewer);
	F.Click(K::Delete);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Database), "Viewer")).Id);
	F.Click(K::Undo);
	F.Select(Database);
	F.Click(K::Delete);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Settings), "HelpDatabase")).Id);
	F.Click(K::Undo);
	CheckLinks(Settings, Database, Viewer);
	F.Session().Select(std::array<std::string_view, 3>{ Viewer, Database, Settings });
	Access::Settle(Shell);
	F.Click(K::Copy);
	F.Click(K::Delete);
	F.Select(F.Root());
	F.Click(K::Paste);
	std::string NewSettings, NewDatabase, NewViewer;
	const auto Pasted = F.Snapshot();
	for (const auto& Id : F.Session().GetSelection())
	{
		const auto& Entry = Node(Pasted.GetDocument(), Id);
		if (Entry.Class == "TApplicationProperties")
			NewSettings = Id;
		if (Entry.Class == "THTMLHelpDatabase")
			NewDatabase = Id;
		if (Entry.Class == "THTMLBrowserHelpViewer")
			NewViewer = Id;
	}
	CHECK(!NewSettings.empty() && !NewDatabase.empty() && !NewViewer.empty() && NewSettings != Settings && NewDatabase != Database &&
		NewViewer != Viewer);
	CheckLinks(NewSettings, NewDatabase, NewViewer);
	CHECK(Node(Pasted.GetDocument(), NewSettings).Events == Node(Authored.GetDocument(), Settings).Events);
	const auto Path = Directory / L"html-help-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(SameFile(F.Snapshot().GetDocument(), Pasted.GetDocument(), Access::Catalog(*F.Shell).GetFormCatalog()));
	const auto Rebind = [&](const std::string& Id)
	{
		return ReopenedId(Pasted.GetDocument(), F.Snapshot().GetDocument(), Id);
	};
	CheckLinks(Rebind(NewSettings), Rebind(NewDatabase), Rebind(NewViewer));
	CHECK(!F.App.GetLastException() && ShellOpen.Destinations.empty());
}
