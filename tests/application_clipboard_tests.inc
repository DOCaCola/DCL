int ApplicationClipboard()
{
	TTestClipboardScope Native;
	TUiContext Ui;
	TApplication App(Ui);
	auto& Clipboard = App.Clipboard;
	CHECK(!Clipboard.ContainsText() && Clipboard.GetText().empty());
	const UINT Format = Clipboard.RegisterFormat(L"DCL.Tests.Binary");
	CHECK(Format == Clipboard.RegisterFormat(L"DCL.Tests.Binary"));
	CHECK(!Clipboard.GetData(Format));
	Clipboard.SetText(L"\u0394\r\n\U0001f600");
	CHECK(IsWindow(Native.Owner) && Clipboard.ContainsText() && Clipboard.GetText() == L"\u0394\r\n\U0001f600");
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Visible);
	const std::vector<std::byte> Bytes{ std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 } };
	Native.BusyOpens = 2;
	Clipboard.SetData(Format, Bytes);
	CHECK(Native.BusyOpens == 0 && Native.Owner == Form->GetHandle());
	CHECK(!Clipboard.ContainsText() && Clipboard.ContainsFormat(Format) && Clipboard.GetData(Format) == Bytes);
	Native.BusyOpens = 100;
	try
	{
		Clipboard.Clear();
		CHECK(false);
	}
	catch (const std::system_error& E)
	{
		CHECK(E.code() == std::error_code(ERROR_ACCESS_DENIED, std::system_category()));
	}
	Native.BusyOpens = 0;
	CHECK(Clipboard.GetData(Format) == Bytes);
	Clipboard.Text = L"";
	CHECK(Clipboard.ContainsText() && Clipboard.GetText().empty() && !Clipboard.ContainsFormat(Format));
	Clipboard.Clear();
	CHECK(!Clipboard.ContainsText() && !Clipboard.GetData(Format));
	return 0;
}
