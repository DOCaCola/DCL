void DesignerCalendarPickers()
{
	TFixture F;
	F.Select(F.Root());
	DesignerToolboxInput(*F.Shell, "TTimePicker");
	F.Pointer(F.Root(), 8, 8);
	Access::Settle(*F.Shell);
	const auto Id = Access::Selected(*F.Shell);
	F.Type("MinuteIncrement", L"5");
	F.Commit();
	CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), Id), "MinuteIncrement")) == 5);
	CHECK(!F.Row("TimeFormat").ReadOnly && F.Row("Time").Value == L"Current local time");
	Access::Preview(*F.Shell).GetReference<TTimePicker>(Id).Get()->DropDown();
	CHECK(!Access::Preview(*F.Shell).GetReference<TTimePicker>(Id).Get()->GetDroppedDown());
	F.Click(K::Undo);
	CHECK(Access::Preview(*F.Shell).GetReference<TTimePicker>(Id).Get()->MinuteIncrement == 1);
	EditCivilField(F, "Time",
		[&](TCivilDialog& Box)
		{
			using Dialog = Detail::TCivilDialogAccess;
			CHECK(!Dialog::Text(Box).GetVisible());
			Dialog::Mode(Box).SetSelectedIndex(1);
			Dialog::Time(Box).SetText(L"21:10:00.000");
			Dialog::Refresh(Box);
			CHECK(Dialog::Ok(Box).GetEnabled());
			NativeSendMessage(Dialog::Ok(Box).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Access::Preview(*F.Shell).GetReference<TTimePicker>(Id).Get()->GetTime().GetHour() == 21);
}
