void DispatchDde()
{
	MSG M{};
	while (PeekMessageW(&M, nullptr, WM_DDE_FIRST, WM_DDE_LAST, PM_REMOVE))
		DispatchMessageW(&M);
}

void CheckDdeServerFormats()
{
	DWORD Instance{};
	const auto Callback = +[](UINT, UINT, HCONV, HSZ, HSZ, HDDEDATA, ULONG_PTR, ULONG_PTR) -> HDDEDATA
	{
		return nullptr;
	};
	if (DdeInitializeW(&Instance, Callback, APPCMD_CLIENTONLY, 0) != DMLERR_NO_ERROR)
		throw std::runtime_error("Could not initialize the DDE test client.");
	const auto Service = DdeCreateStringHandleW(Instance, TDdeServerConv::GetServiceName().c_str(), CP_WINUNICODE);
	const auto Topic = DdeCreateStringHandleW(Instance, L"LocalTopic", CP_WINUNICODE);
	const auto Name = DdeCreateStringHandleW(Instance, L"Status", CP_WINUNICODE);
	const auto H = DdeConnect(Instance, Service, Topic, nullptr);
	CHECK(H && Name);
	if (H)
	{
		CHECK(!DdeClientTransaction(nullptr, 0, H, Name, CF_OEMTEXT, XTYP_REQUEST, 1000, nullptr));
		CHECK(!DdeClientTransaction(nullptr, 0, H, Name, CF_OEMTEXT, XTYP_ADVSTART, 1000, nullptr));
		BYTE Text[] = "incorrect";
		CHECK(!DdeClientTransaction(Text, sizeof(Text), H, Name, CF_OEMTEXT, XTYP_POKE, 1000, nullptr));
		const auto Reply = DdeClientTransaction(nullptr, 0, H, Name, CF_UNICODETEXT, XTYP_REQUEST, 1000, nullptr);
		CHECK(Reply);
		if (Reply)
			DdeFreeDataHandle(Reply);
		DdeDisconnect(H);
		DispatchDde();
	}
	DdeFreeStringHandle(Instance, Name);
	DdeFreeStringHandle(Instance, Topic);
	DdeFreeStringHandle(Instance, Service);
	DdeUninitialize(Instance);
}

void DdeConversationScenario()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "DdeForm";
	auto& Server = Root.Create<TDdeServerConv>();
	Server.Name = "LocalTopic";
	auto& Data = Root.Create<TDdeServerItem>();
	Data.Name = "Status";
	Data.ServerConv = TComponentRef<TDdeServerConv>(Server);
	Data.Text = L"ready";
	auto& Client = Root.Create<TDdeClientConv>();
	Client.Name = "Client";
	Client.ConnectMode = TDdeConnectMode::Manual;
	Client.FormatChars = true;
	auto& Item = Root.Create<TDdeClientItem>();
	Item.Name = "StatusView";
	Item.DdeItem = L"Status";
	Item.DdeConv = TComponentRef<TDdeClientConv>(Client);
	int Opened = 0, Closed = 0, Poked = 0;
	std::wstring Command;
	Server.GetOnOpen().BindRuntime(Root,
		[&](TComponent&)
		{
			++Opened;
		});
	Server.GetOnClose().BindRuntime(Root,
		[&](TComponent&)
		{
			++Closed;
		});
	Data.GetOnPokeData().BindRuntime(Root,
		[&](TComponent&)
		{
			++Poked;
		});
	Server.GetOnExecuteMacro().BindRuntime(Root,
		[&](TComponent&, const TDdeMacro& M)
		{
			Command = std::wstring(M.Lines.GetItem(0));
		});
	CHECK(Client.SetLink(TDdeServerConv::GetServiceName(), L"LocalTopic") && !Client.IsConnected());
	if (!Client.OpenLink())
		throw std::runtime_error("DDE test server did not accept its local client.");
	CHECK(Opened == 1 && Item.Text == L"ready");
	CHECK(Client.ExecuteMacro(L"Refresh") && Command == L"Refresh");
	CHECK(Client.PokeData(L"Status", L"updated") && Poked == 1 && Data.Text == L"updated");
	DispatchDde();
	CHECK(Item.Text == L"updated");
	CHECK(Client.TextFormat == TDdeTextFormat::Ansi);
	const std::wstring Value = L"\u6771\u4eac \U0001f331";
	constexpr UINT Gb18030 = 54936;
	if (GetACP() != CP_UTF8 && GetACP() != Gb18030)
	{
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Client.PokeData(L"Status", Value);
			}));
		CHECK(Poked == 1 && Data.Text == L"updated");
	}
	Client.TextFormat = TDdeTextFormat::Unicode;
	DispatchDde();
	CHECK(!Client.IsConnected() && Closed == 1);
	CHECK(Client.OpenLink() && Item.Text == L"updated");
	CHECK(Client.PokeData(L"Status", Value) && Poked == 2 && Data.Text == Value);
	DispatchDde();
	CHECK(Item.Text == Value);
	CHECK(Client.RequestData(L"Status") == Value + L"\r\n");
	Item.DdeItem = L"";
	Data.Text = L"waiting";
	DispatchDde();
	CHECK(Item.Text == Value);
	Item.DdeItem = L"Status";
	CHECK(Item.Text == L"waiting");
	int Changes = 0;
	Item.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
			Client.CloseLink();
		});
	Data.Text = Value;
	DispatchDde();
	CHECK(Changes == 1 && Item.Text == Value && !Client.IsConnected() && Closed == 2);
	Data.Text = L"offline";
	DispatchDde();
	CHECK(Changes == 1 && Item.Text == Value);
	Item.GetOnChange().Clear();
	Client.ConnectMode = TDdeConnectMode::Automatic;
	CHECK(Client.IsConnected() && Item.Text == L"offline");
	Client.TextFormat = TDdeTextFormat::Ansi;
	CHECK(Client.IsConnected());
	Client.TextFormat = TDdeTextFormat::Unicode;
	Data.Text = Value;
	DispatchDde();
	CHECK(Client.IsConnected() && Item.Text == Value);
	Client.CloseLink();
	Client.ConnectMode = TDdeConnectMode::Manual;
	DispatchDde();
	Server.GetOnOpen().Clear();
	Server.GetOnClose().Clear();
	Data.GetOnPokeData().Clear();
	Server.GetOnExecuteMacro().Clear();
	CheckDdeServerFormats();
	CHECK(Data.Text == Value);
	const auto Text = WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	auto Loaded = LoadForm(Root.GetContext(), Text);
	auto& Reloaded = dynamic_cast<TDdeServerItem&>(*Loaded.GetRoot().FindComponent("Status"));
	CHECK(dynamic_cast<TDdeClientConv&>(*Loaded.GetRoot().FindComponent("Client")).TextFormat == TDdeTextFormat::Unicode);
	CHECK(Reloaded.Text == Value && Reloaded.GetServerConv().Get() == Loaded.GetRoot().FindComponent("LocalTopic"));
}
