void DesignerMonthCalendar()
{
	using Dialog = Detail::TCivilDialogAccess;
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TMonthCalendar");
	F.Pointer(F.Root(), 76, 52);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	const auto Calendar = Access::Preview(Shell).GetReference<TMonthCalendar>(Id);
	CHECK(Calendar && Calendar.Get()->GetDate() == TCivilDate(2000, 1, 1));
	CHECK(F.Row("Date").Editor == TPropertyEditorKind::Dialog && F.Row("Date").Value == L"Today" && F.Row("EndDate").Value == L"Same as start");
	const auto Window = Calendar.Get()->GetHandle();
	SYSTEMTIME D{};
	D.wYear = 2028;
	D.wMonth = 2;
	D.wDay = 29;
	NativeSendMessage(Window, MCM_SETCURSEL, 0, reinterpret_cast<LPARAM>(&D));
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 1);
	CHECK(NativeSendMessage(Window, MCM_GETCURSEL, 0, reinterpret_cast<LPARAM>(&D)) && D.wYear == 2000 && D.wMonth == 1 && D.wDay == 1);
	const auto Before = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount();
	EditCivilField(F, "EndDate",
		[&](TCivilDialog& Box)
		{
			CHECK(Dialog::Mode(Box).GetItemCount() == 1 && !Dialog::Text(Box).GetEnabled());
			NativeSendMessage(Dialog::Cancel(Box).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == Undo);
	CustomChoose(F, "MultiSelect", L"true");
	AcceptCivilField(F, "Date", L"2028-02-29");
	AcceptCivilField(F, "EndDate", L"2028-03-05");
	CustomChoose(F, "FirstDayOfWeek", L"Monday");
	const auto Range = F.Snapshot();
	F.Type("MaxSelectRange", L"2");
	F.Commit();
	Access::Settle(Shell);
	CHECK(F.Row("EndDate").Value == L"2028-03-01");
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Range.GetDocument());
	F.Click(K::Redo);
	AcceptCivilField(F, "MaxDate", L"2028-02-29");
	CHECK(F.Row("EndDate").Value == L"2028-02-29");
	F.Select(Id);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	CHECK(Access::Selected(Shell) != Id && F.Row("FirstDayOfWeek").Value == L"Monday" && F.Row("EndDate").Value == L"2028-02-29");
	const auto Both = F.Snapshot();
	const auto Path = Directory / L"month-calendar.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument() && !F.App.GetLastException());
}
