void PopupNotifierDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	auto& Tray = F.Control<TListView>("ComponentTray");
	DesignerToolboxInput(Shell, "TPopupNotifier");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	const auto Placed = F.Snapshot();
	const auto& Initial = Node(Placed.GetDocument(), Id);
	CHECK(Tray.FindItem(Id) && Initial.Class == "TPopupNotifier" && !Initial.HasParent && Initial.Properties.size() == 7 && Initial.Events.empty());
	for (const auto Key : { "Color", "TitleFont", "TextFont", "Icon" })
		CHECK(F.Row(Key).Editor == TPropertyEditorKind::Dialog && !F.Row(Key).ReadOnly);
	const auto Set = [&](std::string_view Key, std::wstring_view Text)
	{
		F.Type(Key, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	Set("Name", L"Notice");
	Set("Title", L"Ready");
	Set("Text", L"Operation finished");
	Set("OnClose", L"Notice_OnClose");
	CustomChoose(F, "Visible", L"true");
	ChooseContentSystemColor(F, "Color", TSystemColor::Window);
	{
		using Fonts = Detail::TFontEditorDialogAccess;
		TFontModalActorScope Guard("designer_popup_notifier");
		const auto Previous = Fonts::Visibility();
		Fonts::Visibility(SW_HIDE);

		struct TRestore
		{
			int Previous;

			~TRestore()
			{
				Fonts::Opened(nullptr);
				Fonts::Visibility(Previous);
			}
		} Restore{ Previous };

		Fonts::Opened(+[](TFontEditorDialog& D)
			{
				TModalCompletion Completion(D);
				LOGFONTW Actual{};
				const auto Sample = Fonts::Preview(D).GetHandle();
				const auto Font = reinterpret_cast<HFONT>(SendMessageW(Sample, WM_GETFONT, 0, 0));
				CHECK(!IsWindowVisible(D.GetHandle()) && Fonts::Mode(D).GetItemIndex() == 1 &&
					GetObjectW(Font, sizeof(Actual), &Actual) == sizeof(Actual) && Actual.lfWeight == FW_BOLD);
				NativeSendMessage(Fonts::Ok(D).GetHandle(), BM_CLICK, 0, 0);
			});
		auto& Grid = F.Grid("TitleFont");
		CHECK(Grid.SelectRow(F.RowKey("TitleFont")) && Grid.BeginEdit());
		CHECK(std::get<TFontValue>(Value(Node(F.Snapshot().GetDocument(), Id), "TitleFont")) == TFontValue{ TSystemMessageFont{} });
	}
	const auto Authored = F.Snapshot();
	const auto& Original = Node(Authored.GetDocument(), Id);
	auto Preview = Access::Preview(Shell).GetReference<TPopupNotifier>(Id);
	CHECK(Preview && Preview.Get()->Visible && Preview.Get()->Title == L"Ready" && Preview.Get()->Text == L"Operation finished" &&
		Preview.Get()->Color == TColorValue{ TSystemColor::Window } && Preview.Get()->GetOnClose().GetBindingKind() == TEventBindingKind::Empty);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	const auto Pasted = F.Snapshot();
	const auto& Duplicate = Node(Pasted.GetDocument(), Copy);
	CHECK(Copy != Id && Tray.FindItem(Copy) && Duplicate.Events == Original.Events && Duplicate.Properties == Original.Properties);
	F.Click(K::Delete);
	CHECK(!Tray.FindItem(Copy));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	F.Click(K::Redo);
	CHECK(!Tray.FindItem(Copy));
	F.Click(K::Undo);
	const auto Path = Directory / L"popup-notifier.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument() && !F.App.GetLastException());
}
