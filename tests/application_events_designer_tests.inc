void ApplicationEventsDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	auto& Tray = F.Control<TListView>("ComponentTray");
	DesignerToolboxInput(Shell, "TApplicationEvents");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	const auto Placed = F.Snapshot();
	const auto& NodeBefore = Node(Placed.GetDocument(), Id);
	CHECK(NodeBefore.Class == "TApplicationEvents" && !NodeBefore.HasParent && NodeBefore.Events.empty() && Tray.GetSelectedKey() == Id);
	const std::array Names{ "OnActionExecute", "OnActionUpdate", "OnActivate", "OnDeactivate", "OnException", "OnHelp", "OnHint", "OnIdle",
		"OnMessage", "OnMinimize", "OnModalBegin", "OnModalEnd", "OnRestore", "OnSettingChange", "OnShortCut", "OnShowHint", "OnTitleChange" };
	for (const auto Name : Names)
		CHECK(!F.Row(Name).ReadOnly && F.Row(Name).Value.empty());
	F.Type("Name", L"AppEvents");
	F.Commit();
	Access::Settle(Shell);
	for (const auto Name : Names)
	{
		F.Type(Name, Wide(std::string("AppEvents_") + Name));
		F.Commit();
		Access::Settle(Shell);
	}
	const auto Authored = F.Snapshot();
	const auto& Source = Node(Authored.GetDocument(), Id);
	auto Preview = Access::Preview(Shell).GetReference<TApplicationEvents>(Id);
	CHECK(Source.Events.size() == Names.size() && Preview);
	for (const auto Name : Names)
	{
		const auto Found = std::ranges::find_if(Source.Events,
			[&](const auto& E)
			{
				return E.Name == Name;
			});
		CHECK(Found != Source.Events.end() && Found->Symbol == std::string("AppEvents_") + Name);
		CHECK(TApplicationEvents::StaticClass().FindEvent(Name)->Get(*Preview.Get()).GetBindingKind() == TEventBindingKind::Empty);
	}
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	const auto Pasted = F.Snapshot();
	CHECK(Copy != Id && Tray.FindItem(Copy) && Node(Pasted.GetDocument(), Copy).Events == Source.Events);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Copy));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Authored.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	const auto Path = Directory / L"application-events-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(SameFile(F.Snapshot().GetDocument(), Pasted.GetDocument(), Access::Catalog(*F.Shell).GetFormCatalog()) && !F.App.GetLastException());
}
