void BalloonHintDesigner()
{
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
	const auto Images = Place("TImageList"), Id = Place("TBalloonHint");
	const auto SetText = [&](std::string_view Field, std::wstring_view Text)
	{
		F.Type(Field, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	const auto Placed = F.Snapshot();
	const auto& Initial = Node(Placed.GetDocument(), Id);
	CHECK(!Initial.HasParent && Initial.Events.empty() && std::get<std::int64_t>(Value(Initial, "Delay")) == 500);
	SetText("Name", L"HelpHint");
	SetText("Delay", L"0");
	SetText("HideAfter", L"3500");
	CustomChoose(F, "Style", L"0");
	CustomChoose(F, "Images", Wide(Images));
	const auto Authored = F.Snapshot();
	const auto& Source = Node(Authored.GetDocument(), Id);
	auto Preview = Access::Preview(Shell).GetReference<TBalloonHint>(Id);
	CHECK(Preview && Preview.Get()->Delay == 0 && Preview.Get()->HideAfter == 3500 && Preview.Get()->Style == TBalloonHintStyle::Standard &&
		Preview.Get()->Images);
	F.Session().Select(std::array<std::string_view, 2>{ Images, Id });
	Access::Settle(Shell);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Pasted = F.Snapshot();
	std::string Copy, CopiedImages;
	for (const auto& Selected : F.Session().GetSelection())
	{
		const auto& Entry = Node(Pasted.GetDocument(), Selected);
		if (Entry.Class == "TBalloonHint")
			Copy = Selected;
		if (Entry.Class == "TImageList")
			CopiedImages = Selected;
	}
	CHECK(!Copy.empty() && !CopiedImages.empty() && CopiedImages != Images);
	CHECK(std::get<TDocumentReference>(Value(Node(Pasted.GetDocument(), Copy), "Images")).Id == CopiedImages);
	F.Select(Copy);
	CHECK(Copy != Id && Tray.FindItem(Copy) && Node(Pasted.GetDocument(), Copy).Events == Source.Events);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Copy));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Select(Images);
	F.Click(K::Delete);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Id), "Images")).Id);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Redo);
	CHECK(!Tray.FindItem(Images));
	F.Click(K::Undo);
	const auto Path = Directory / L"balloon-hint-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument() && !F.App.GetLastException());
}
