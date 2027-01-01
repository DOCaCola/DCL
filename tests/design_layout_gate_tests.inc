void KCheck(bool Value, const char* Expression, int Line)
{
	Check(Value, Expression, Line);
	if (!Value)
		throw TScenarioFailure{};
}

#define K_CHECK(X) KCheck(static_cast<bool>(X), #X, __LINE__)

TPixelBounds KNative(TWinControl& C)
{
	RECT R{};
	K_CHECK(GetWindowRect(C.GetHandle(), &R));
	if (C.GetParent())
	{
		SetLastError(0);
		K_CHECK(MapWindowPoints(HWND_DESKTOP, C.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2) || !GetLastError());
	}
	return { R.left, R.top, R.right - R.left, R.bottom - R.top };
}

bool KGeometryEquals(TWinControl& Control, TPixelBounds Expected)
{
	const auto Actual = Control.GetNativeBounds().value();
	if (Actual == Expected)
		return true;
	RECT Client{};
	const auto Parent = Control.GetParent();
	const bool Read = Parent && GetClientRect(Parent->GetHandle(), &Client);
	std::printf("7K_GEOMETRY_FAILURE mode=%u name=%.*s actual=%d,%d,%d,%d expected=%d,%d,%d,%d parent_client_read=%d parent_client=%ld,%ld,%ld,%ld\n",
		static_cast<unsigned>(Control.GetMode()), static_cast<int>(Control.GetName().size()), Control.GetName().data(), Actual.Left, Actual.Top,
		Actual.Width, Actual.Height, Expected.Left, Expected.Top, Expected.Width, Expected.Height, Read, Client.left, Client.top, Client.right,
		Client.bottom);
	return false;
}

void KInventory()
{
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
	{
		const auto& Type = Registry.GetClass(I);
		const auto L = Type.GetLayoutCapabilities();
		const auto* Align = Type.FindProperty("Align");
		unsigned Mask = 0;
		if (Align)
		{
			for (const auto& Choice : Align->GetChoices())
			{
				const auto Value = std::get<std::int64_t>(Choice.Value);
				K_CHECK(Value >= 0 && Value <= static_cast<int>(TAlign::Client));
				Mask |= 1u << static_cast<unsigned>(Value);
			}
		}
		K_CHECK(Mask == L.AlignMask);
		K_CHECK(L.SupportsOrder == (Type.FindProperty("LayoutOrder") != nullptr));
		if (!Type.GetVisualCapabilities().Visual)
			continue;
		K_CHECK(L.SupportsMinWidth == (Type.FindProperty("MinWidth") != nullptr));
		K_CHECK(L.SupportsMinHeight == (Type.FindProperty("MinHeight") != nullptr));
	}
	const auto& Panel = TPanel::StaticClass();
	K_CHECK(std::get<std::int64_t>(Panel.PreparePersistentValues().Get("MinWidth")) == 0);
	K_CHECK(Throws<std::out_of_range>(
		[&]
		{
			Panel.PreparePersistentValues(std::array{ TPropertyAssignment{ "MinWidth", std::int64_t{ -1 } } });
		}));
	const std::array<std::string_view, 1> Withhold{ "MinWidth" };
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Invalid_Identity("WithheldLayout", &TPanel::StaticIdentity());
			TClassDescriptor Invalid(
				Invalid_Identity, &TPanel::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Withhold);
		}));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Invalid_Identity("NoLayoutProperties", &TControl::StaticIdentity());
			TClassDescriptor Invalid(Invalid_Identity, &TControl::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr,
				nullptr, nullptr, {}, TLayoutCapabilities{ 63, true, true, true });
		}));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Invalid_Identity("InvalidMask", &TPanel::StaticIdentity());
			TClassDescriptor Invalid(Invalid_Identity, &TPanel::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr,
				nullptr, nullptr, {}, TLayoutCapabilities{ 64, true, true, true });
		}));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Invalid_Identity("NonvisualMin", &TComponent::StaticIdentity());
			TClassDescriptor Invalid(Invalid_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr,
				nullptr, nullptr, {}, TLayoutCapabilities{ 0, false, true, true });
		}));
}

void KUnpaintedGhost()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 320 } });
	auto& Edge = Root->Create<TPanel>();
	Edge.Parent = Root.get();
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
		Geometry.Width = 120;
		Edge.SetGeometry(Geometry);
	}
	Edge.Align = TAlign::Left;
	Edge.MinWidth = 40;
	auto& Split = Root->Create<TSplitter>();
	Split.Parent = Root.get();
	auto& Client = Root->Create<TPanel>();
	Client.Parent = Root.get();
	Client.Align = TAlign::Client;
	Client.MinWidth = 80;
	Root->Realize();
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 5 }));
	NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, NativePointMessage(Split, { 22, 5 }));
	const auto Before = Detail::TLayoutTestAccess::Observe(Split);
	K_CHECK(Before.Ghost && Split.GetIsResizing() && Before.GhostPaints == 0);
	K_CHECK(!IsWindowVisible(Root->GetHandle()));
	RECT R{};
	K_CHECK(GetClientRect(Before.Ghost, &R) && R.right > 2 && R.bottom > 2);
	TImageBitmap Image(R.right, R.bottom);
	K_CHECK(FillRect(Image.Dc, &R, GetSysColorBrush(COLOR_APPWORKSPACE)));
	NativeSendMessage(Before.Ghost, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
	K_CHECK(GdiFlush());
	for (const auto P :
		std::array<POINT, 4>{ { { 0, R.bottom / 2 }, { R.right - 1, R.bottom / 2 }, { R.right / 2, 0 }, { R.right / 2, R.bottom - 1 } } })
		K_CHECK(GetPixel(Image.Dc, P.x, P.y) == GetSysColor(COLOR_HIGHLIGHT));
	K_CHECK(Detail::TLayoutTestAccess::Observe(Split).GhostPaints == 0 && !App.GetLastException());
	Split.CancelResize();
	Root->ReleaseHandle();
	std::printf("7K_GHOST_PRINT hidden=1 prior_paints=0 after_paints=0 direct_print_edges=4 no_pump=1\n");
}

void KRuntimePreviewHosting()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Host = MakeComponent<TForm>(TConstructionContext(Ui));
	Host->Visible = false;
	auto& RuntimePanel = Host->Create<TPanel>();
	RuntimePanel.Parent = Host.get();
	RuntimePanel.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 120 });
	Host->Realize();
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
	auto& Actions = Root->Create<TActionList>();
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Document action";
	auto& Popup = Root->Create<TContextMenu>();
	Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
	auto& Bar = Root->Create<TToolBar>();
	Bar.Parent = Root.get();
	Bar.Align = TAlign::None;
	auto& Item = Bar.AddItem(TToolBarButtonStyle::DropDown);
	Item.SetAction(TComponentRef<TAction>(Action));
	Item.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	Bar.Parent = &RuntimePanel;
	Bar.Realize();
	K_CHECK(Bar.HandleAllocated() && Bar.GetParent() == &RuntimePanel && Bar.GetOwner() == Root.get());
	K_CHECK(Item.GetAction().Get() == &Action && Item.GetDropDownMenu().Get() == &Popup);
	Action.SetCaption(L"Changed document action");
	Actions.Update();
	Item.SetDropDownMenu({});
	Item.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	K_CHECK(Item.GetCaption() == L"Changed document action" && Item.GetDropDownMenu().Get() == &Popup && Bar.HandleAllocated());
	auto Foreign = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
	auto& ForeignActions = Foreign->Create<TActionList>();
	Foreign->SetActionList(TComponentRef<TActionList>(ForeignActions));
	auto& ForeignAction = ForeignActions.Add();
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Item.SetAction(TComponentRef<TAction>(ForeignAction));
		}));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Bar.Parent = Foreign.get();
		}));
	K_CHECK(Bar.GetParent() == &RuntimePanel && Item.GetAction().Get() == &Action && !App.GetLastException());
	Bar.ReleaseHandle();
	Item.SetDropDownMenu({});
	Bar.Parent = nullptr;
	Host->ReleaseHandle();
	std::printf("7K_RUNTIME_HOST design_toolbar=1 document_action_popup_meaning=1 cross_design_parent_refused=1 foreign_action_refused=1 hidden=1\n");
}

void KGeometry(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
	Shell->Visible = false;
	auto& Canvas = Shell->Create<TDesignSurface>();
	Canvas.Parent = Shell.get();
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 700, 520 });
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Form->Visible = false;
	Form->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } });
	Form->SetMinWidth(500);
	Form->SetMinHeight(360);
	auto& Host = Form->Create<TPanel>();
	Host.Parent = Form.get();
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 480, 320 });
	auto& Destination = Form->Create<TPanel>();
	Destination.Parent = Form.get();
	Destination.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 320, 260 });
	auto& DestinationClient = Form->Create<TPanel>();
	DestinationClient.Parent = &Destination;
	DestinationClient.Align = TAlign::Client;
	auto& A = Form->Create<TPanel>();
	A.Parent = &Host;
	A.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 45, 30 });
	A.Align = TAlign::Top;
	A.MinHeight = 20;
	auto& B = Form->Create<TPanel>();
	B.Parent = &Host;
	B.SetGeometry(Dcl::TChildGeometry{ { 10, 12 }, 49, 40 });
	B.Align = TAlign::Top;
	B.MinHeight = 25;
	auto& Left = Form->Create<TPanel>();
	Left.Parent = &Host;
	Left.SetGeometry(Dcl::TChildGeometry{ { 2, 3 }, 70, 100 });
	Left.Align = TAlign::Left;
	Left.MinWidth = 40;
	auto& Client = Form->Create<TPanel>();
	Client.Parent = &Host;
	Client.Align = TAlign::Client;
	Client.MinWidth = 100;
	Client.MinHeight = 50;
	auto& Nested = Form->Create<TLabel>();
	Nested.Parent = &Client;
	Nested.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 30, 15 });
	Nested.Align = TAlign::Top;
	Nested.MinHeight = 10;
	auto& Other = Form->Create<TPanel>();
	Other.Parent = &Host;
	Other.Visible = false;
	Other.Align = TAlign::Client;
	if (Mode.GetCreationMode() == TCreationMode::Design)
	{
		Shell->Realize();
		Canvas.Attach(*Form);
		Canvas.RefreshView();
	}
	else
		Form->Realize();
	K_CHECK(Form->HandleAllocated() && Host.HandleAllocated() && A.HandleAllocated() && B.HandleAllocated() && Client.HandleAllocated());
	K_CHECK(KGeometryEquals(A, NativeBounds(A, { 0, 0, 480, 30 })));
	K_CHECK(KGeometryEquals(B, NativeBounds(B, { 0, 30, 480, 40 })));
	K_CHECK(Left.GetNativeBounds().value() == NativeBounds(Left, { 0, 70, 70, 250 }) &&
		Client.GetNativeBounds().value() == NativeBounds(Client, { 70, 70, 410, 250 }));
	K_CHECK(KGeometryEquals(Nested, NativeBounds(Nested, { 0, 0, 410, 15 })));
	const auto Configured = A.GetGeometry();
	K_CHECK(Configured == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 7, 9 }, 45, 30 }));
	K_CHECK(KNative(A) == A.GetNativeBounds().value() && KNative(Client) == Client.GetNativeBounds().value());
	const std::array Order{ TComponentRef<TControl>(B), TComponentRef<TControl>(A), TComponentRef<TControl>(Left), TComponentRef<TControl>(Client),
		TComponentRef<TControl>(Other) };
	Host.ReorderControls(Order);
	K_CHECK(
		B.GetNativeBounds().value().Top == 0 && A.GetNativeBounds().value().Top == NativeLength(A, 40) && A.LayoutOrder == 0 && B.LayoutOrder == 0);
	A.LayoutOrder = -1;
	K_CHECK(A.GetNativeBounds().value().Top == 0 && B.GetNativeBounds().value().Top == NativeLength(B, 30));
	A.MinHeight = 45;
	K_CHECK(A.GetNativeBounds().value().Height == NativeLength(A, 45) && A.GetGeometry() == Configured &&
		B.GetNativeBounds().value().Top == NativeLength(B, 45));
	const auto Minimum = Host.GetMinimumClientPixelSize().value();
	K_CHECK(Minimum.Width == NativeLength(Host, 140) && Minimum.Height == NativeLength(Host, 120));
	const auto Assigned = A.GetNativeBounds().value();
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 100, 70 });
	K_CHECK(Host.GetLayoutStatus() == TLayoutStatus::Overflow && A.GetNativeBounds().value() == Assigned);
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 480, 320 });
	K_CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready && Client.GetNativeBounds().value().Width == NativeLength(Client, 410));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other.Visible = true;
		}));
	K_CHECK(!Other.GetVisible());
	Host.BeginLayoutUpdate();
	Client.Visible = false;
	Other.Visible = true;
	Host.EndLayoutUpdate();
	K_CHECK(Other.GetNativeBounds().value() == Client.GetNativeBounds().value());
	Host.BeginLayoutUpdate();
	Other.Visible = false;
	Client.Visible = true;
	Host.EndLayoutUpdate();
	const auto BeforeSuspend = A.GetNativeBounds().value();
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 0, 0 });
	K_CHECK(Host.GetLayoutStatus() == TLayoutStatus::Suspended && A.GetNativeBounds().value() == BeforeSuspend);
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 480, 320 });
	K_CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready && A.GetNativeBounds().value() == BeforeSuspend);
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Host.Parent = &Client;
		}));
	K_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Client.Parent = &Destination;
		}));
	K_CHECK(Client.GetParent() == &Host && Host.GetParent() == Form.get());
	const auto SameRevision = Detail::TLayoutTestAccess::Observe(Host).Revision;
	Host.SetParent(Form.get());
	Host.SetVisible(Host.GetVisible());
	K_CHECK(Detail::TLayoutTestAccess::Observe(Host).Revision == SameRevision);
	A.Parent = &Destination;
	K_CHECK(A.GetParent() == &Destination && A.GetGeometry() == Configured && A.GetNativeBounds().value() == NativeBounds(A, { 0, 0, 320, 45 }));
	K_CHECK(KNative(A) == A.GetNativeBounds().value() && Host.GetMinimumClientPixelSize().value().Height == NativeLength(Host, 75) &&
		Destination.GetMinimumClientPixelSize().value().Height == NativeLength(Destination, 45));
	A.Parent = &Host;
	K_CHECK(A.GetGeometry() == Configured && A.GetNativeBounds().value() == BeforeSuspend && KNative(A) == A.GetNativeBounds().value());
	if (Mode.GetCreationMode() == TCreationMode::Design)
	{
		auto Foreign = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		K_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				A.Parent = Foreign.get();
			}));
		K_CHECK(A.GetParent() == &Host);
	}
	if (Mode.GetCreationMode() == TCreationMode::Design)
		Canvas.Detach();
	else
		Form->ReleaseHandle();
	K_CHECK(!Form->HandleAllocated() && !App.GetLastException());
	std::printf(
		"7K_GEOMETRY mode=%u exact_nested=1 minima=1 configured=1 visual_ties=1 distinct_order=1 overflow_recovery=1 client_swap=1 suspended_ready=1 reparent=1 no_work=1\n",
		static_cast<unsigned>(Mode.GetCreationMode()));
}

int KRawComboHeight(TComboBox& Combo)
{
	const auto Source = Combo.GetHandle();
	const auto Parent = GetParent(Source);
	const auto Style = static_cast<DWORD>(GetWindowLongPtrW(Source, GWL_STYLE)) & ~WS_VISIBLE;
	const auto ExStyle = static_cast<DWORD>(GetWindowLongPtrW(Source, GWL_EXSTYLE));
	const auto Raw =
		CreateWindowExW(ExStyle, L"COMBOBOX", L"", Style, 0, 0, 160, Combo.GetDropDownHeight(), Parent, nullptr, GetModuleHandleW(nullptr), nullptr);
	K_CHECK(Raw);

	struct TRelease
	{
		HWND W;

		~TRelease()
		{
			DestroyWindow(W);
		}
	} Release{ Raw };

	SendMessageW(Raw, WM_SETFONT, SendMessageW(Source, WM_GETFONT, 0, 0), FALSE);
	RECT Bounds{};
	K_CHECK(GetWindowRect(Raw, &Bounds));
	return Bounds.bottom - Bounds.top;
}

void KClassMatrix(TConstructionMode Mode)
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
	Shell->Visible = false;
	auto& Canvas = Shell->Create<TDesignSurface>();
	Canvas.Parent = Shell.get();
	Canvas.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 800, 600 });
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
	Root->Name = "MatrixForm";
	Root->Visible = false;
	Root->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 740, 540 } });
	auto& Host = Root->Create<TPanel>();
	Host.Name = "Host";
	Host.Parent = Root.get();
	Host.SetGeometry(Dcl::TChildGeometry{ { 20, 30 }, 600, 340 });
	const std::array Types{ &TPanel::StaticClass(), &TButton::StaticClass(), &TLabel::StaticClass(), &TTextEdit::StaticClass(),
		&TComboBox::StaticClass(), &TListBox::StaticClass(), &TToolBar::StaticClass(), &TStatusBar::StaticClass() };
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	std::vector<TWinControl*> Controls;
	for (const auto* Type : Types)
	{
		auto Item = Registry.Create(Type->GetName(), TConstructionContext(Ui, Mode));
		auto* C = dynamic_cast<TWinControl*>(Item.get());
		K_CHECK(C);
		Root->Adopt(std::move(Item));
		C->Name = "Leaf" + std::to_string(Controls.size());
		C->Visible = false;
		C->SetAlign(TAlign::None);
		C->Parent = &Host;
		auto Geometry = std::get<TChildGeometry>(C->GetGeometry());
		Geometry.Position = { 7, 9 };
		Geometry.Width = 160;
		if (Geometry.Height)
			Geometry.Height = 80;
		C->SetGeometry(Geometry);
		Controls.push_back(C);
	}
	if (Mode.GetCreationMode() == TCreationMode::Design)
	{
		Shell->Realize();
		Canvas.Attach(*Root);
		Canvas.RefreshView();
	}
	else
		Root->Realize();
	unsigned Cases = 0;
	for (auto* C : Controls)
	{
		C->Visible = true;
		const auto Mask = C->GetClassIdentity().GetTraits().Layout.AlignMask;
		for (unsigned Value = 0; Value < 6; ++Value)
		{
			if (!(Mask & (1U << Value)))
			{
				K_CHECK(Throws<std::invalid_argument>(
					[&]
					{
						C->SetAlign(static_cast<TAlign>(Value));
					}));
				continue;
			}
			auto Geometry = std::get<TChildGeometry>(C->GetGeometry());
			Geometry.Position = { 7, 9 };
			Geometry.Width = 160;
			if (Geometry.Height)
				Geometry.Height = 80;
			C->SetAlign(static_cast<TAlign>(Value));
			C->SetGeometry(Geometry);
			C->SetMinWidth(20);
			if (!dynamic_cast<TComboBox*>(C))
				C->SetMinHeight(20);
			TPixelBounds Expected{ 7, 9, 160, 80 };
			if (Value == 1)
				Expected = { 0, 0, 600, 80 };
			if (Value == 2)
				Expected = { 0, 260, 600, 80 };
			if (Value == 3)
				Expected = { 0, 0, 160, 340 };
			if (Value == 4)
				Expected = { 440, 0, 160, 340 };
			if (Value == 5)
				Expected = { 0, 0, 600, 340 };
			Expected = NativeBounds(*C, { Expected.Left, Expected.Top, Expected.Width, Expected.Height });
			if (auto* Combo = dynamic_cast<TComboBox*>(C))
			{
				Expected.Height = KRawComboHeight(*Combo);
				if (Value == 2)
					Expected.Top = NativeLength(Host, 340) - Expected.Height;
			}
			if (dynamic_cast<TComboBox*>(C) && Value == 1)
			{
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
				{
					C->SetMinHeight(500);
					K_CHECK(C->GetMinHeight() == 500 && Host.GetMinimumClientPixelSize().value().Height == Expected.Height);
				}
				else
					K_CHECK(Throws<std::invalid_argument>(
						[&]
						{
							C->SetMinHeight(500);
						}));
			}
			K_CHECK(KGeometryEquals(*C, Expected) && KNative(*C) == Expected);
			K_CHECK(C->GetGeometry() == TControlGeometry(Geometry));
			const auto& Type = GetBuiltinFormComponents()->Describe(*C);
			K_CHECK(std::get<TChildGeometry>(std::get<TControlGeometry>(Type.FindProperty("Geometry")->Get(*C))).Width == 160);
			++Cases;
		}
		C->SetAlign(TAlign::None);
		C->Visible = false;
	}
	if (Mode.GetCreationMode() == TCreationMode::Runtime)
	{
		const auto Captured = CaptureForm(*Root);
		TFormClassCatalog Catalog(std::array{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
			&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TToolBar::StaticClass(),
			&TStatusBar::StaticClass() });
		const auto Roundtrip = ReadForm(WriteForm(Captured.GetDocument(), Catalog), Catalog);
		K_CHECK(Roundtrip == Captured.GetDocument());
		auto Restored = LoadForm(Ui, Roundtrip);
		Restored.GetRoot().Realize();
		for (std::size_t I = 0; I < Root->GetComponentCount(); ++I)
		{
			auto& Original = static_cast<TControl&>(Root->GetComponent(I));
			auto& Copy = static_cast<TControl&>(Restored.GetRoot().GetComponent(I));
			const auto Expected = Original.GetGeometry();
			K_CHECK(Expected == Copy.GetGeometry() && Original.GetAlign() == Copy.GetAlign() && Original.GetMinWidth() == Copy.GetMinWidth() &&
				(!GetBuiltinFormComponents()->Describe(Original).FindProperty("MinHeight") || Original.GetMinHeight() == Copy.GetMinHeight()));
		}
	}
	if (Mode.GetCreationMode() == TCreationMode::Design)
		Canvas.Detach();
	else
		Root->ReleaseHandle();
	K_CHECK(!App.GetLastException());
	std::printf("7K_CLASS_MATRIX mode=%u classes=%zu enum_cases=%u metadata_configured=1 raw_exact=1 capture_roundtrip=%u\n",
		static_cast<unsigned>(Mode.GetCreationMode()), Controls.size(), Cases, Mode.GetCreationMode() == TCreationMode::Runtime);
}

void KGraph()
{
	const TFormClassCatalog Catalog(
		std::array{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(), &TComboBox::StaticClass() });
	TFormDocument D;
	auto& Data = D.GetData();
	Data.Root = "00000000000000000000000000000001";
	TFormNode Root;
	Root.Id = Data.Root;
	Root.Class = "TForm";
	Root.Name = "LayoutForm";
	Root.HasParent = true;
	Root.Properties = { { "Visible", false } };
	TFormNode A;
	A.Id = "00000000000000000000000000000002";
	A.Class = "TPanel";
	A.Name = "Pane";
	A.HasParent = true;
	A.Parent = TDocumentReference(Root.Id);
	A.Properties = { { "Align", std::int64_t{ 5 } } };
	TFormNode B;
	B.Id = "00000000000000000000000000000003";
	B.Class = "TButton";
	B.Name = "ClientButton";
	B.HasParent = true;
	B.Parent = TDocumentReference(Root.Id);
	B.Properties = { { "Align", std::int64_t{ 5 } } };
	Root.Components = { A.Id, B.Id };
	Data.Nodes = { Root, A, B };
	Data.ZOrder.emplace_back(Root.Id).Children = { A.Id, B.Id };
	Data.ZOrder.emplace_back(A.Id);
	K_CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(D, Catalog);
		}));
	D.GetData().Nodes[2].Properties.emplace_back("Visible", false);
	const auto Valid = NormalizeForm(D, Catalog);
	K_CHECK(ReadForm(WriteForm(Valid, Catalog), Catalog) == Valid);
	auto Invalid = D;
	Invalid.GetData().Nodes[0].Properties.emplace_back("Align", std::int64_t{ 1 });
	K_CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Invalid, Catalog);
		}));
	Invalid = D;
	Invalid.GetData().Nodes[1].Properties.emplace_back("MinHeight", std::int64_t{ -1 });
	K_CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Invalid, Catalog);
		}));
	TUiContext Ui;
	TApplication App(Ui);
	TFormLoadOptions Options;
	Options.Components = Dcl::GetBuiltinFormComponents();
	Options.Mode = TConstructionMode::Design();
	auto Loaded = LoadForm(Ui, Valid, Options);
	K_CHECK(Loaded.GetSource() == Valid && Loaded.GetRoot().GetMinWidth() == 0);
	try
	{
		LoadForm(Ui, Invalid, Options);
		K_CHECK(false);
	}
	catch (const TFormError& E)
	{
		K_CHECK(E.GetDiagnostic().Code == TFormErrorCode::InvalidValue && E.GetDiagnostic().Path.ends_with("/properties/MinHeight"));
	}
	TFormNode Combo;
	Combo.Id = "00000000000000000000000000000004";
	Combo.Class = "TComboBox";
	Combo.Name = "Combo";
	Combo.HasParent = true;
	Combo.Parent = TDocumentReference(Root.Id);
	Combo.Properties = { { "Geometry", TControlGeometry(TChildGeometry{ { 0, 0 }, 80, std::nullopt }) } };
	D.GetData().Nodes[0].Components.push_back(Combo.Id);
	D.GetData().Nodes.push_back(Combo);
	D.GetData().ZOrder[0].Children.push_back(Combo.Id);
	TEditingSession Session(D, Catalog);
	Session.Select(std::array<std::string_view, 1>{ Combo.Id });
	const auto Fragment = CopyComponents(Session);
	K_CHECK(PasteComponents(Session, Fragment, Root.Id, 200, 13, Root.Id));
	const std::array Placement{ TFormProperty{ "Geometry", TControlGeometry(TChildGeometry{ { 5, 6 }, 90, std::nullopt }) } };
	auto Insert = Session.BeginEdit("Intrinsic combo palette content");
	const auto Inserted = Insert.Insert("TComboBox", Root.Id, Root.Id, "PlacedCombo", true, Placement);
	K_CHECK(Session.Commit(std::move(Insert)));
	auto Gesture = Session.BeginEdit("Intrinsic combo move/width content");
	Gesture.SetProperties(Inserted, std::array{ TFormProperty{ "Geometry", TControlGeometry(TChildGeometry{ { 9, 8 }, 120, std::nullopt }) } });
	K_CHECK(Session.Commit(std::move(Gesture)));
	for (const auto& N : Session.GetSnapshot().GetDocument().GetData().Nodes)
		if (N.Class == "TComboBox")
			K_CHECK(std::none_of(N.Properties.begin(), N.Properties.end(),
				[](const auto& P)
				{
					return P.Name == "Height" || P.Name == "MinHeight";
				}));
	for (const auto Key : { "Height", "MinHeight" })
	{
		auto Bad = Session.BeginEdit("Refused intrinsic axis");
		K_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Bad.SetProperties(Inserted, std::array{ TFormProperty{ Key, std::int64_t{ 24 } } });
			}));
	}
	std::printf("7K_INTRINSIC_CONTENT pure_fit_origin_width=1 native_height_not_certified=1 palette_patch=1 gesture_patch=1 height_absent=1\n");
	std::printf("7K_GRAPH client_refused=1 invisible_allowed=1 root_align_refused=1 negative_min_refused=1 schema5_roundtrip=1 load=1\n");
}

class KFailingLayoutPanel : public TPanel
{
public:
	using TPanel::TPanel;
	unsigned Armed = 0;
	HWND FailedCreationWindow = nullptr;
	bool FailedCreationPublished = false;

protected:
	void ApplyNativePixelBounds(TPixelBounds B) override
	{
		const bool Published = Detail::TLayoutTestAccess::FailureState(*this).Published;
		if (Armed == 3 && !Published)
		{
			FailedCreationWindow = GetHandle();
			FailedCreationPublished = Published;
			throw std::logic_error("Injected Design creation geometry");
		}
		if (Armed == 1 && Published)
			throw std::logic_error("Injected Design layout write");
		TPanel::ApplyNativePixelBounds(B);
	}

	void ApplyVisible(bool V) override
	{
		if (Armed == 2)
			throw std::logic_error("Injected Design visibility write");
		TPanel::ApplyVisible(V);
	}
};

void KProjectionFailure()
{
	for (unsigned Family = 0; Family < 5; ++Family)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
		Shell->Visible = false;
		auto& Surface = Shell->Create<TDesignSurface>();
		Surface.Parent = Shell.get();
		Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 800, 600 });
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
		Root->Visible = false;
		auto& Host = Root->Create<KFailingLayoutPanel>();
		Host.Parent = Root.get();
		Host.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 300 });
		auto& Child = Root->Create<KFailingLayoutPanel>();
		Child.Parent = &Host;
		Child.Align = Family == 1 ? TAlign::None : TAlign::Top;
		Child.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 160, 40 });
		auto& Sibling = Root->Create<TPanel>();
		Sibling.Parent = &Host;
		Sibling.Align = TAlign::Top;
		auto& Destination = Root->Create<TPanel>();
		Destination.Parent = Root.get();
		Destination.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 240 });
		Shell->Realize();
		Surface.Attach(*Root);
		if (Family == 4)
		{
			const auto ShellWindow = Shell->GetHandle(), SurfaceWindow = Surface.GetHandle();
			const auto ShellState = Detail::TLayoutTestAccess::FailureState(*Shell), SurfaceState = Detail::TLayoutTestAccess::FailureState(Surface);
			const std::array Canonical{ Root->GetGeometry(), Host.GetGeometry(), Child.GetGeometry(), Sibling.GetGeometry(),
				Destination.GetGeometry() };
			Child.Armed = 3;
			K_CHECK(Throws<std::logic_error>(
				[&]
				{
					Surface.RefreshView();
				}));
			K_CHECK(Child.FailedCreationWindow && !Child.FailedCreationPublished && !IsWindow(Child.FailedCreationWindow));
			K_CHECK(!Root->HandleAllocated() && !Child.HandleAllocated());
			K_CHECK(!Detail::TLayoutTestAccess::FailureState(*Root).Published && !Detail::TLayoutTestAccess::FailureState(Child).Published);
			const auto ShellAfter = Detail::TLayoutTestAccess::FailureState(*Shell), SurfaceAfter = Detail::TLayoutTestAccess::FailureState(Surface);
			K_CHECK(Shell->GetHandle() == ShellWindow && Surface.GetHandle() == SurfaceWindow);
			K_CHECK(ShellAfter.Published && SurfaceAfter.Published && ShellAfter.NativeGeneration == ShellState.NativeGeneration &&
				SurfaceAfter.NativeGeneration == SurfaceState.NativeGeneration);
			K_CHECK((std::array{ Root->GetGeometry(), Host.GetGeometry(), Child.GetGeometry(), Sibling.GetGeometry(), Destination.GetGeometry() } ==
				Canonical));
			K_CHECK(!App.GetLastException());
			Child.Armed = 0;
			Surface.RefreshView();
			K_CHECK(Root->HandleAllocated() && Child.HandleAllocated() && Detail::TLayoutTestAccess::FailureState(*Root).Published &&
				Detail::TLayoutTestAccess::FailureState(Child).Published);
			std::printf(
				"7K_CREATION_GEOMETRY half_created_unpublished=1 failed_hwnd_destroyed=1 published_host_preserved=1 canonical_preserved=1 explicit_recovery=1\n");
		}
		else
			Surface.RefreshView();
		const auto BeforeRootWindow = Root->GetHandle(), BeforeChildWindow = Child.GetHandle();
		const auto BeforeRootState = Detail::TLayoutTestAccess::FailureState(*Root),
				   BeforeChildState = Detail::TLayoutTestAccess::FailureState(Child);
		const auto BeforePresentationGeneration = Surface.GetViewGeneration();
		Child.Armed = Family == 2 ? 2 : 1;
		if (Family == 0)
			Child.SetMinHeight(55);
		if (Family == 1)
		{
			auto Geometry = std::get<Dcl::TChildGeometry>(Child.GetGeometry());
			Geometry.Height = 60;
			Child.SetGeometry(Geometry);
		}
		if (Family == 2)
			Child.SetVisible(false);
		if (Family == 3)
			Host.ReorderControls(std::array{ TComponentRef<TControl>(Sibling), TComponentRef<TControl>(Child) });
		if (Family == 4)
			Child.SetParent(&Destination);
		const auto Error = App.GetLastException();
		Callbacks.ExpectReported(Error);
		K_CHECK(Error &&
			Throws<std::logic_error>(
				[&]
				{
					std::rethrow_exception(Error);
				}));
		K_CHECK(Family != 0 || Child.GetMinHeight() == 55);
		K_CHECK(Family != 1 || std::get<Dcl::TChildGeometry>(Child.GetGeometry()).Height.value() == 60);
		K_CHECK(Family != 2 || !Child.GetVisible());
		K_CHECK(Family != 3 || &Host.GetControl(0) == &Sibling);
		K_CHECK(Family != 4 || Child.GetParent() == &Destination);
		const bool RootGone = !Root->HandleAllocated(), ChildGone = !Child.HandleAllocated();
		const auto AfterRootState = Detail::TLayoutTestAccess::FailureState(*Root), AfterChildState = Detail::TLayoutTestAccess::FailureState(Child);
		if (Family == 4 ? (RootGone || ChildGone || !AfterRootState.Published || !AfterChildState.Published) : (!RootGone || !ChildGone))
		{
			const auto R = Detail::TLayoutTestAccess::FailureState(*Root), C = Detail::TLayoutTestAccess::FailureState(Child);
			const auto Deferred = App.GetLastDeferredFailure();
			std::fprintf(stderr,
				"7K_RETIRE_OPERANDS family=%u root_gone=%d child_gone=%d root_published=%d child_published=%d presentation_before=%llu presentation_after=%llu child_parent=%p expected_parent=%p\n",
				Family, RootGone, ChildGone, R.Published, C.Published, BeforePresentationGeneration, Surface.GetViewGeneration(),
				Child.GetHandle() ? ::GetParent(Child.GetHandle()) : nullptr, Destination.GetHandle());
			std::fprintf(stderr,
				"7K_RETIRE_STATE family=%u before_root=%p after_root=%p before_child=%p after_child=%p capture_root_generation=%llu root_generation=%llu child_before_generation=%llu child_generation=%llu root_before_published=%d root_published=%d child_before_published=%d child_published=%d refresh_creates_views=%d root_pending=%d root_queued=%d root_active=%d root_retired=%d root_status=%u child_pending=%d child_queued=%d child_active=%d child_retired=%d child_status=%u source=%d",
				Family, BeforeRootWindow, Root->GetHandle(), BeforeChildWindow, Child.GetHandle(), BeforeRootState.NativeGeneration,
				R.NativeGeneration, BeforeChildState.NativeGeneration, C.NativeGeneration, BeforeRootState.Published, R.Published,
				BeforeChildState.Published, C.Published, Family == 4, R.Pending, R.Queued, R.Active, R.Retired, static_cast<unsigned>(R.Status),
				C.Pending, C.Queued, C.Active, C.Retired, static_cast<unsigned>(C.Status), Deferred ? static_cast<int>(Deferred->Source) : -1);
			std::fputc(10, stderr);
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::exception& E)
			{
				std::fprintf(stderr, "7K_RETIRE_EXCEPTION type=%s text=%s", typeid(E).name(), E.what());
				std::fputc(10, stderr);
			}
			catch (...)
			{
				std::fputs("7K_RETIRE_EXCEPTION unknown", stderr);
				std::fputc(10, stderr);
			}
		}
		if (Family == 4)
		{
			const auto R = Detail::TLayoutTestAccess::FailureState(*Root), C = Detail::TLayoutTestAccess::FailureState(Child);
			K_CHECK(!RootGone && !ChildGone && R.Published && C.Published);
			K_CHECK(R.NativeGeneration > BeforeRootState.NativeGeneration && C.NativeGeneration > BeforeChildState.NativeGeneration);
			K_CHECK(Root->GetHandle() != BeforeRootWindow && Child.GetHandle() != BeforeChildWindow &&
				::GetParent(Child.GetHandle()) == Destination.GetHandle());
		}
		else
		{
			K_CHECK(RootGone);
			K_CHECK(ChildGone);
		}
		K_CHECK(Detail::TLayoutTestAccess::FailureState(*Root).Quiescent);
		if (Family == 0)
			K_CHECK(Host.GetLayoutStatus() == TLayoutStatus::Failed);
		std::printf(
			"7K_PROJECTION family=%u logical_committed=1 original_reported=1 root_retired=%d newer_generation_preserved=%d failed_session_no_more_geometry=1\n",
			Family, RootGone, Family == 4);
	}
}

void DesignLayoutGate()
{
	KInventory();
	KUnpaintedGhost();
	KRuntimePreviewHosting();
	KGraph();
	KGeometry(TConstructionMode::Runtime());
	KGeometry(TConstructionMode::Design());
	KClassMatrix(TConstructionMode::Runtime());
	KClassMatrix(TConstructionMode::Design());
	KProjectionFailure();
}

#undef K_CHECK
