void TrayIconDesigner()
{
	TForbidTrayShell ShellGuard;
	TFixture F;
	auto& Shell = *F.Shell;
	auto& Tray = F.Control<TListView>("ComponentTray");
	const auto Place = [&](std::string_view Class)
	{
		F.Select(F.Root());
		DesignerToolboxInput(Shell, Class);
		DesignerTrayBackgroundInput(Shell);
		Access::Settle(Shell);
		const auto Id = Access::Selected(Shell);
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Class && Tray.FindItem(Id));
		return Id;
	};
	const auto Menu = Place("TContextMenu"), Id = Place("TTrayIcon");
	const auto SetText = [&](std::string_view Field, std::wstring_view Text)
	{
		F.Type(Field, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	const auto Placed = F.Snapshot();
	const auto& Initial = Node(Placed.GetDocument(), Id);
	CHECK(!Initial.HasParent && Initial.Events.empty() && !std::get<bool>(Value(Initial, "Visible")));
	SetText("Name", L"StatusIcon");
	CustomChoose(F, "Visible", L"true");
	SetText("Hint", L"Ready");
	SetText("BalloonTitle", L"Update");
	SetText("BalloonHint", L"Completed");
	CustomChoose(F, "BalloonFlags", L"2");
	CustomChoose(F, "ContextMenu", Wide(Menu));
	for (const auto Name : { "OnAnimate", "OnBalloonClick", "OnClick", "OnDblClick" })
		SetText(Name, Wide(std::string("StatusIcon_") + Name));
	CHECK(F.Row("Icon").Editor == TPropertyEditorKind::Dialog);
	const auto ImagePath = Directory / L"tray-icon.png";
	{
		std::ofstream File(ImagePath, std::ios::binary);
		const auto& Bytes = PngFixtures::Rgba;
		File.write(reinterpret_cast<const char*>(Bytes.data()), Bytes.size());
		CHECK(File.good());
	}
	ImageEdit(F, "Icon",
		[&](TImageListDialog& D)
		{
			CHECK(!IsWindowVisible(D.GetHandle()));
			ImageDialogAccess::Import(D, ImagePath, false);
			const auto Good = ImageDialogAccess::Draft(D);
			CHECK(Good.Images.GetCount() == 1);
			ImageButton(ImageDialogAccess::Ok(D));
		});
	const auto Authored = F.Snapshot();
	const auto& Source = Node(Authored.GetDocument(), Id);
	CHECK(Source.Events.size() == 4 && std::get<TImageCollection>(Value(Source, "Icon")).GetCount() == 1 &&
		std::get<TDocumentReference>(Value(Source, "ContextMenu")).Id == Menu);
	auto Preview = Access::Preview(Shell).GetReference<TTrayIcon>(Id);
	CHECK(Preview && Preview.Get()->Visible && Preview.Get()->Hint == L"Ready" &&
		Preview.Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
	F.Session().Select(std::array<std::string_view, 2>{ Menu, Id });
	Access::Settle(Shell);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Pasted = F.Snapshot();
	std::string Copy, CopiedMenu;
	for (const auto& Selected : F.Session().GetSelection())
	{
		const auto& Entry = Node(Pasted.GetDocument(), Selected);
		if (Entry.Class == "TTrayIcon")
			Copy = Selected;
		if (Entry.Class == "TContextMenu")
			CopiedMenu = Selected;
	}
	CHECK(!Copy.empty() && !CopiedMenu.empty() && CopiedMenu != Menu);
	CHECK(std::get<TDocumentReference>(Value(Node(Pasted.GetDocument(), Copy), "ContextMenu")).Id == CopiedMenu);
	F.Select(Copy);
	CHECK(Copy != Id && Tray.FindItem(Copy) && Node(Pasted.GetDocument(), Copy).Events == Source.Events);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Copy));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Select(Menu);
	F.Click(K::Delete);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Id), "ContextMenu")).Id);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Redo);
	CHECK(!Tray.FindItem(Menu));
	F.Click(K::Undo);
	const auto Path = Directory / L"tray-icon-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument() && !F.App.GetLastException());
}
