void ApplicationPropertiesDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	auto& Tray = F.Control<TListView>("ComponentTray");
	DesignerToolboxInput(Shell, "TApplicationProperties");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	CHECK(Tray.FindItem(Id));
	const auto Default = F.Snapshot();
	const auto& Placed = Node(Default.GetDocument(), Id);
	CHECK(Placed.Class == "TApplicationProperties" && !Placed.HasParent && std::get<bool>(Value(Placed, "ShowMainForm")));
	CHECK(!F.Row("ShowMainForm").ReadOnly && !F.Row("OnActionExecute").ReadOnly && !F.Row("OnException").ReadOnly);
	F.Type("Name", L"AppOptions");
	F.Commit();
	Access::Settle(Shell);
	CustomChoose(F, "ShowMainForm", L"false");
	const std::array Names{ "OnActionExecute", "OnActionUpdate", "OnActivate", "OnDeactivate", "OnException", "OnHelp", "OnHint", "OnIdle",
		"OnMessage", "OnMinimize", "OnModalBegin", "OnModalEnd", "OnRestore", "OnSettingChange", "OnShortCut", "OnShowHint", "OnTitleChange" };
	for (const auto* Name : Names)
	{
		F.Type(Name, Wide(std::string("Options_") + Name));
		F.Commit();
		Access::Settle(Shell);
	}
	const auto Authored = F.Snapshot();
	const auto& Source = Node(Authored.GetDocument(), Id);
	const auto Preview = Access::Preview(Shell).GetReference<TApplicationProperties>(Id);
	CHECK(Preview && !Preview.Get()->ShowMainForm && Source.Events.size() == Names.size());
	for (const auto& Event : Source.Events)
		CHECK(TApplicationProperties::StaticClass().FindEvent(Event.Name)->Get(*Preview.Get()).GetBindingKind() == TEventBindingKind::Empty);
	F.Click(K::Copy);
	F.Select(F.Root());
	const auto History = F.Session().GetUndoCount();
	F.Click(K::Paste);
	CHECK(F.Snapshot().GetDocument() == Authored.GetDocument() && F.Session().GetUndoCount() == History && Tray.FindItem(Id));
	F.Select(Id);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Id));
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Replacement = Access::Selected(Shell);
	const auto Pasted = F.Snapshot();
	const auto& Copy = Node(Pasted.GetDocument(), Replacement);
	CHECK(Replacement != Id && Tray.FindItem(Replacement) && Copy.Events == Source.Events && Copy.Properties == Source.Properties);
	F.Click(K::Undo);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Authored.GetDocument());
	F.Click(K::Redo);
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	const auto Path = Directory / L"application-properties-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(SameFile(F.Snapshot().GetDocument(), Pasted.GetDocument(), Access::Catalog(*F.Shell).GetFormCatalog()) && !F.App.GetLastException());
}
