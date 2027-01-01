struct TPageMutationSnapshot
{
	struct TSheet
	{
		TComponentId Id, Owner, Parent;
		std::wstring Caption;
		bool Visible;
		HWND Window;
		TPixelBounds Bounds;
		bool operator==(const TSheet&) const = default;
	};

	TComponentId Current, Configured;
	HWND Window, RootWindow;
	std::vector<TSheet> Sheets;
	bool operator==(const TPageMutationSnapshot&) const = default;
};

TPageMutationSnapshot PageMutationSnapshot(TPageControl& C, TForm& Root)
{
	TPageMutationSnapshot S{ C.GetActivePage().GetIdentity(), C.GetConfiguredActivePage().GetIdentity(), C.GetHandle(), Root.GetHandle(), {} };
	for (std::size_t I = 0; I < C.GetPageCount(); ++I)
	{
		auto& P = C.GetPage(I);
		S.Sheets.push_back({ P.GetIdentity(), P.GetOwner()->GetIdentity(), P.GetParent()->GetIdentity(), std::wstring(P.GetLocalCaption()),
			P.GetVisible(), P.GetHandle(), P.GetNativeBounds().value() });
	}
	return S;
}

struct TPageMutationFixture
{
	TUiContext Ui;
	TApplication App{ Ui };
	TNativeCallbackScope Callbacks;
	TComponentPtr<TForm> Root, Host;
	TDesignSurface* Surface = nullptr;
	TPageControl* Pages = nullptr;
	TTabSheet* A = nullptr;
	TTabSheet* B = nullptr;

	explicit TPageMutationFixture(TConstructionMode Mode)
	{
		Callbacks.Enter(App);
		Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 500, 400 } });
		Pages = &Root->Create<TPages>();
		Pages->Parent = Root.get();
		Pages->Align = TAlign::Client;
		A = &Pages->AddPage(L"First");
		B = &Pages->AddPage(L"Second");
		auto& Child = A->Create<TButton>();
		Child.Parent = A;
		Child.Align = TAlign::Top;
		{
			auto Geometry = std::get<Dcl::TChildGeometry>(Child.GetGeometry());
			Geometry.Height = 30;
			Child.SetGeometry(Geometry);
		}
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 500 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
		}
		else
			Root->Realize();
	}

	~TPageMutationFixture()
	{
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
};
