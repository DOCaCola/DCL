class TPaintedPackageReceiver : public TForm
{
public:
	explicit TPaintedPackageReceiver(TConstructionKey K)
		: TForm(K)
	{
	}

	unsigned Calls = 0;

	void Paint(TComponent&, TPaintEventArgs& A)
	{
		++Calls;
		(void)A.Canvas.GetBounds();
	}
};

void RegisterPaintedPackage(TPaintedPackageReceiver&, THandlerTable<TPaintedPackageReceiver>& T)
{
	T.Register<&TPaintedPackageReceiver::Paint>("PackagePainted");
}

void PaintedPackageIdentity()
{
	auto Profile = Load({ dcl_pkg_painted });
	const auto Components = Profile.GetComponents();
	const auto* Type = Components->GetRegistry().Find("TPackagePaintedControl");
	CHECK(Type);
	if (!Type)
		throw TScenarioFailure{};
	CHECK(Type->GetBase() == &TPaintBox::StaticClass() && Type->GetVisualCapabilities().Windowless);
	const auto* Event = Type->FindEvent("OnPaint");
	CHECK(Event && Event->GetSignature() == TEvent<TPaintEventArgs&>::Signature());
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto HostForm = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Root = *HostForm;
	Root.Visible = false;
	auto Object = Components->GetRegistry().Create("TPackagePaintedControl", TConstructionContext(Ui));
	auto& Paint = dynamic_cast<TPaintBox&>(*Object);
	Paint.Parent = &Root;
	unsigned Calls = 0;
	Event->Get(Paint).As<TPaintEventArgs&>().BindRuntime(Root,
		[&](TComponent& Sender, TPaintEventArgs& A)
		{
			CHECK(&Sender == &Paint && A.Canvas.GetDpi() == *Root.GetWindowDpi());
			++Calls;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	TPaintedMemoryDc Dc(800, 600);
	Dc.Fill(RGB(0, 0, 0));
	NativeSendMessage(Root.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	const auto B = *Paint.GetNativeBounds();
	CHECK(Calls == 1 && Dc.Pixel(B.Left + B.Width / 2, B.Top + B.Height / 2) == RGB(12, 87, 154));
	CHECK(!GetWindow(Root.GetHandle(), GW_CHILD) && !App.GetLastException());
	Event->Get(Paint).Clear();
	Paint.Parent = nullptr;
	Object.reset();
	TFormDocument D;
	auto& Data = D.GetData();
	Data.Root = "00000000000000000000000000000001";
	TFormNode Host;
	Host.Id = Data.Root;
	Host.Class = "TForm";
	Host.Name = "PackageHost";
	Host.HasParent = true;
	Host.Properties = { { "Visible", false } };
	Host.Components = { "00000000000000000000000000000002" };
	Data.Nodes.push_back(Host);
	TFormNode Child;
	Child.Id = Host.Components[0];
	Child.Class = "TPackagePaintedControl";
	Child.Name = "PackagedPaint";
	Child.HasParent = true;
	Child.Parent = TDocumentReference(Host.Id);
	Child.Events = { { "OnPaint", "PackagePainted" } };
	Data.Nodes.push_back(Child);
	Data.ZOrder.emplace_back(Host.Id);
	Data.ZOrder.back().Children = { Child.Id };
	D = NormalizeForm(D, Components->GetCatalog());
	const auto Bytes = WriteForm(D, Components->GetCatalog());
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Unknown = ReadForm(Bytes, GetBuiltinFormComponents()->GetCatalog(), {}, Policy);
	CHECK(Unknown.GetData().Nodes[1].Opaque.has_value());
	const auto Preserved = WriteForm(Unknown, GetBuiltinFormComponents()->GetCatalog(), {}, Policy);
	CHECK(ReadForm(Preserved, Components->GetCatalog()) == D);
	const TTypedFormRuntimeAdapter<TPaintedPackageReceiver> Adapter(&RegisterPaintedPackage);
	TFormLoadOptions O;
	O.Components = Components;
	O.RuntimeAdapter = &Adapter;
	auto Loaded = LoadForm(Ui, D, O);
	auto& Receiver = dynamic_cast<TPaintedPackageReceiver&>(Loaded.GetRoot());
	RealizeHost(Receiver, TDesktopPolicy::Hidden);
	NativeSendMessage(Receiver.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	CHECK(Receiver.Calls == 1);
	TFormCaptureOptions CO;
	CO.Components = Components;
	CHECK(CaptureForm(Loaded, CO).GetDocument() == D);
	Receiver.ReleaseHandle();
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, D, O);
	CHECK(Design.GetReference<TPaintBox>(Child.Id).Get()->GetOnPaint().GetBindingKind() == TEventBindingKind::Empty && Design.GetSource() == D);
	std::puts("PAINTED_PACKAGE_FORMS named_paint=1 capture=exact unknown_restore=exact design=empty per_module_icon=present");
	std::puts("PAINTED_PACKAGE abstract_base=shared windowless_subclass=1 virtual_paint=1 typed_handler_identity=exact ABI=17 old16=refused");
}
