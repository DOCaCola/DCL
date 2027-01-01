void AsyncProcessDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TAsyncProcess");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Id).Class == "TAsyncProcess" && F.Control<TListView>("ComponentTray").FindItem(Id));
	const auto Args = TStringList(std::array<std::wstring_view, 4>{ L"one two", L"repeat", L"repeat", L"" });
	const auto Set = [&](std::string_view Name, std::wstring_view Text)
	{
		F.Type(Name, Text);
		F.Commit();
		Access::Settle(Shell);
	};
	Set("Executable", LR"(C:\Workbench\Sample.exe)");
	Set("WorkingDirectory", L".");
	F.Items(Args, "Arguments");
	Set("OnTerminate", L"ChildFinished");
	const auto CheckPreview = [&](const std::string& Key)
	{
		const auto Ref = Access::Preview(Shell).GetReference<TAsyncProcess>(Key);
		CHECK(Ref);
		auto& P = *Ref.Get();
		CHECK(P.Executable == LR"(C:\Workbench\Sample.exe)" && P.WorkingDirectory == L"." && P.Arguments == Args);
		CHECK(!P.Running && !P.ExitCode && P.GetOnTerminate().GetBindingKind() == TEventBindingKind::Empty);
		CHECK(Throws<std::logic_error>(
			[&]
			{
				P.Execute();
			}));
	};
	CheckPreview(Id);
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), Id).Events.empty());
	F.Click(K::Redo);
	const auto Authored = F.Snapshot();
	F.Select(Id);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	CHECK(Copy != Id);
	CheckPreview(Copy);
	CHECK(Node(F.Snapshot().GetDocument(), Copy).Events == Node(Authored.GetDocument(), Id).Events);
	const auto Both = F.Snapshot();
	const auto Path = Directory / L"async-process.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument());
	CheckPreview(Id);
	CheckPreview(Copy);
	CHECK(!F.App.GetLastException());
}

void AsyncProcessPipeDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	F.Select(F.Root());
	DesignerToolboxInput(Shell, "TAsyncProcess");
	DesignerTrayBackgroundInput(Shell);
	Access::Settle(Shell);
	const auto Id = Access::Selected(Shell);
	const auto Check = [&](const std::string& Key, TProcessOutputCapture Capture)
	{
		const auto Ref = Access::Preview(Shell).GetReference<TAsyncProcess>(Key);
		CHECK(Ref && Ref.Get()->OutputCapture == Capture && !Ref.Get()->Running);
		CHECK(Ref.Get()->GetOnReadData().GetBindingKind() == TEventBindingKind::Empty);
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Ref.Get()->Execute();
			}));
	};
	Check(Id, TProcessOutputCapture::None);
	const auto Choices = F.Grid("OutputCapture").ResolveChoices(F.RowKey("OutputCapture"));
	const std::array Labels{ L"None", L"StandardOutput", L"StandardError", L"Separate", L"Merged" };
	CHECK(Choices.size() == Labels.size());
	for (std::size_t I = 0; I < Labels.size(); ++I)
	{
		CHECK(Choices.at(I).Label == Labels[I]);
		if (I)
			CustomChoose(F, "OutputCapture", std::to_wstring(I));
		Check(Id, static_cast<TProcessOutputCapture>(I));
		const auto Path = Directory / (L"process-capture-" + std::to_wstring(I) + L".dclForm");
		F.Path(Path);
		F.Click(K::SaveAs);
		F.Click(K::New);
		Open(F, Path);
		F.Select(Id);
		Check(Id, static_cast<TProcessOutputCapture>(I));
	}
	F.Type("OnReadData", L"CaptureReady");
	F.Commit();
	Access::Settle(Shell);
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), Id).Events.empty());
	F.Click(K::Redo);
	F.Select(Id);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	CHECK(Copy != Id && Node(F.Snapshot().GetDocument(), Copy).Events == Node(F.Snapshot().GetDocument(), Id).Events);
	const auto Both = F.Snapshot();
	const auto Path = Directory / L"async-process-pipes.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Both.GetDocument());
	Check(Copy, TProcessOutputCapture::Merged);
	const auto* Capture = TAsyncProcess::StaticClass().FindProperty("OutputCapture");
	CHECK(Capture &&
		Throws<std::invalid_argument>(
			[&]
			{
				Capture->Validate(std::int64_t{ 5 });
			}));
	CHECK(!F.App.GetLastException());
}
