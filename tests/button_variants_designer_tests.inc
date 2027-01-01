void DesignerButtonVariants()
{
	TFixture F;
	auto& Shell = *F.Shell;
	const auto Place = [&](const char* Class, int X)
	{
		F.Select(F.Root());
		DesignerToolboxInput(Shell, Class);
		F.Pointer(F.Root(), X, 48);
		Access::Settle(Shell);
		return Access::Selected(Shell);
	};
	const auto Bitmap = Place("TBitBtn", 32);
	CustomChoose(F, "Kind", L"Yes");
	const auto Bit = Access::Preview(Shell).GetReference<TBitBtn>(Bitmap);
	CHECK(Bit && Bit.Get()->GetModalResult() == TButtonModalResult::Yes && !Bit.Get()->GetCaption().empty());
	CustomChoose(F, "ModalResult", L"Retry");
	CHECK(Bit.Get()->GetModalResult() == TButtonModalResult::Retry);
	const auto A = Place("TSpeedButton", 152);
	const auto B = Place("TSpeedButton", 210);
	const auto Toggle = Place("TToggleBox", 262);
	auto Live = [&](const auto& Id)
	{
		return Access::Preview(Shell).GetReference<TSpeedButton>(Id);
	};
	for (const auto& Id : { A, B })
	{
		F.Select(Id);
		F.Type("GroupIndex", L"7");
		F.Commit();
		Access::Settle(Shell);
	}
	F.Select(A);
	CustomChoose(F, "AllowAllUp", L"true");
	CHECK(Live(A).Get()->GetAllowAllUp() && Live(B).Get()->GetAllowAllUp());
	CustomChoose(F, "Down", L"true");
	const auto FirstSelected = F.Snapshot();
	F.Select(B);
	const auto Undo = F.Session().GetUndoCount();
	CustomChoose(F, "Down", L"true");
	CHECK(!Live(A).Get()->GetDown() && Live(B).Get()->GetDown() && F.Session().GetUndoCount() == Undo + 1);
	const auto Both = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == FirstSelected.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument());
	F.Select(B);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument());
	F.Select(Toggle);
	const auto T = Access::Preview(Shell).GetReference<TToggleBox>(Toggle);
	NativeSendMessage(T.Get()->GetHandle(), BM_CLICK, 0, 0);
	CHECK(T.Get()->GetState() == TCheckBoxState::Unchecked && F.Snapshot().GetDocument() == Both.GetDocument());
	const auto Path = Directory / L"button-variants.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument() && !F.App.GetLastException());
}
