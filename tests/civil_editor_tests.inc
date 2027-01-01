template<class Fixture, class Actor>
void EditCivilField(Fixture& F, std::string_view Field, Actor&& Act)
{
	using C = Detail::TCivilDialogAccess;
	static thread_local std::remove_reference_t<Actor>* Current = nullptr;
	const int Visibility = C::Visibility();

	struct TRestore
	{
		int Previous;

		~TRestore()
		{
			C::Opened(nullptr);
			C::Visibility(Previous);
			Current = nullptr;
		}
	} Restore{ Visibility };

	Current = &Act;
	C::Visibility(SW_HIDE);
	C::Opened(+[](TCivilDialog& Dialog)
		{
			TModalCompletion Completion(Dialog);
			CHECK(!IsWindowVisible(Dialog.GetHandle()));
			(*Current)(Dialog);
		});
	TCivilModalActorScope Guard;
	auto& Grid = F.Grid(Field);
	CHECK(Grid.SelectRow(F.RowKey(Field)) && Grid.BeginEdit());
	Access::Settle(*F.Shell);
}

template<class Fixture>
void AcceptCivilField(Fixture& F, std::string_view Field, std::wstring_view Value)
{
	using C = Detail::TCivilDialogAccess;
	EditCivilField(F, Field,
		[&](TCivilDialog& Dialog)
		{
			C::Mode(Dialog).SetSelectedIndex(C::Mode(Dialog).GetItems().GetCount() == 2 ? 1u : 0u);
			C::Text(Dialog).SetText(Value.substr(0, 10));
			if (Field == "DateTime")
				C::Time(Dialog).SetText(Value.substr(11));
			C::Refresh(Dialog);
			CHECK(C::Ok(Dialog).GetEnabled());
			NativeSendMessage(C::Ok(Dialog).GetHandle(), BM_CLICK, 0, 0);
		});
}

void DesignerDateTimePicker()
{
	using C = Detail::TCivilDialogAccess;
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TDateTimePicker");
	F.Pointer(F.Root(), 72, 54);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	auto Ref = Access::Preview(Shell).GetReference<TDateTimePicker>(Id);
	CHECK((Ref && Ref.Get()->GetDateTime() == TCivilDateTime({ 2000, 1, 1 }, 12)));
	CHECK(F.Row("DateTime").Editor == TPropertyEditorKind::Dialog && F.Row("DateTime").Value == L"Current local date/time");
	const auto Native = Ref.Get()->GetHandle();
	SYSTEMTIME Attempt{};
	Attempt.wYear = 2040;
	Attempt.wMonth = 7;
	Attempt.wDay = 8;
	NativeSendMessage(Native, DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>(&Attempt));
	NativeSendMessage(Native, WM_KEYDOWN, VK_UP, 1);
	NativeSendMessage(Native, WM_KEYUP, VK_UP, 1);
	SYSTEMTIME Actual{};
	CHECK(NativeSendMessage(Native, DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&Actual)) == GDT_VALID);
	CHECK(Actual.wYear == 2000 && Actual.wMonth == 1 && Actual.wDay == 1 && !Ref.Get()->GetDroppedDown());
	const auto Before = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	EditCivilField(F, "DateTime",
		[&](TCivilDialog& D)
		{
			C::Mode(D).SetSelectedIndex(1);
			C::Text(D).SetText(L"2100-02-29");
			C::Time(D).SetText(L"12:00:00.000");
			C::Refresh(D);
			CHECK(!C::Ok(D).GetEnabled() && !C::Status(D).empty());
			NativeSendMessage(C::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(Before.GetDocument() == F.Snapshot().GetDocument() && Count == F.Session().GetUndoCount());
	AcceptCivilField(F, "DateTime", L"2028-02-29T13:04:05.007");
	const auto Explicit = F.Snapshot();
	CHECK(F.Session().GetUndoCount() == Count + 1);
	AcceptCivilField(F, "MinDate", L"2029-01-01");
	CHECK(F.Row("DateTime").Value == L"2029-01-01T13:04:05.007");
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Explicit.GetDocument());
	F.Click(K::Redo);
	F.Select(Id);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	CHECK(Copy != Id && F.Row("MinDate").Value == L"2029-01-01");
	const auto Both = F.Snapshot();
	const auto Path = Directory / L"date-time-picker.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument() && !F.App.GetLastException());
}
