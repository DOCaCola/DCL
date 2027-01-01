void SplitterNoopRegression()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 600, 400 } });
	auto& Host = Root->Create<TPanel>();
	Host.Parent = Root.get();
	Host.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
	auto& Edge = Root->Create<TPanel>();
	Edge.Parent = &Host;
	Edge.Align = TAlign::Left;
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
		Geometry.Width = 240;
		Edge.SetGeometry(Geometry);
	}
	Edge.MinWidth = 120;
	auto& Client = Root->Create<TPanel>();
	Client.Parent = &Host;
	Client.Align = TAlign::Client;
	Client.MinWidth = 100;
	auto& Split = Root->Create<TSplitter>();
	Split.Parent = &Host;
	Split.LayoutOrder = 1;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	unsigned Moved = 0;
	Split.GetOnMoved().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Moved;
		});
	Root->Realize();
	CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready && std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value() == 240 &&
		Edge.GetNativeBounds().value().Width < NativeLength(Edge, 240));
	const auto Assigned = Edge.GetNativeBounds().value().Width;
	NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_END, 0);
	std::printf("7M_NOOP_RECEIPT requested_before=240 assigned_before=%d requested_after=%d assigned_after=%d moved=%u\n", Assigned,
		std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value(), Edge.GetNativeBounds().value().Width, Moved);
	const bool Preserved = std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value() == 240;
	CHECK(Preserved);
	if (!Preserved)
		throw TScenarioFailure{};
	CHECK(Edge.GetNativeBounds().value().Width == Assigned && !Moved && !Split.GetIsResizing() && !App.GetLastException());
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Host.GetGeometry());
		Geometry.Width = 500;
		Host.SetGeometry(Geometry);
	}
	CHECK(Edge.GetNativeBounds().value().Width == NativeLength(Edge, 240));
	const auto Active = GetActiveWindow(), Focus = GetFocus();
	CHECK(Active != Root->GetHandle());
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Split, { 2, 2 }));
	CHECK(Split.GetIsResizing() && GetActiveWindow() == Active && GetFocus() == Focus);
	NativeSendMessage(Split.GetHandle(), WM_CANCELMODE, 0, 0);
	CHECK(!Split.GetIsResizing() && !GetCapture() && GetActiveWindow() == Active && GetFocus() == Focus);
}

class TSplitterOracleForm final : public TForm
{
public:
	explicit TSplitterOracleForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_SplitterOracle::Fields FormFields;
	unsigned Moved = 0;

	void Handle_Moved(TComponent& Sender)
	{
		++Moved;
		CHECK(dynamic_cast<TSplitter*>(&Sender));
	}
};

TFormClassCatalog SplitterCatalog()
{
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	std::vector<const TClassDescriptor*> Types;
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
		if (Registry.GetClass(I).CanConstruct())
			Types.push_back(&Registry.GetClass(I));
	return TFormClassCatalog(Types);
}

struct TSplitterGeometry
{
	std::string Id;
	Dcl::TControlGeometry Configured;
	std::optional<TPixelBounds> AssignedChild;
	TPixelSize ClientSize;
	bool operator==(const TSplitterGeometry&) const = default;
};

std::vector<TSplitterGeometry> SplitterGeometry(TLoadedForm& Loaded)
{
	std::vector<TSplitterGeometry> Result;
	for (const auto& N : Loaded.GetSource().GetData().Nodes)
	{
		auto* C = Loaded.GetReference<TWinControl>(N.Id).Get();
		CHECK(C && C->HandleAllocated());
		if (N.Parent.Id)
		{
			RECT R{};
			CHECK(GetWindowRect(C->GetHandle(), &R));
			MapWindowPoints(nullptr, C->GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2);
			CHECK(C->GetNativeBounds().value() == (TPixelBounds{ R.left, R.top, R.right - R.left, R.bottom - R.top }));
			CHECK(GetParent(C->GetHandle()) == C->GetParent()->GetHandle());
		}
		RECT Client{};
		CHECK(GetClientRect(C->GetHandle(), &Client));
		const TPixelSize ClientSize{ static_cast<int>(Client.right), static_cast<int>(Client.bottom) };
		if (!N.Parent.Id)
			CHECK(ClientSize == LogicalToPixels(std::get<TFormGeometry>(C->GetGeometry()).ClientSize, *C->GetWindowDpi()));
		Result.push_back({ N.Id, C->GetGeometry(), N.Parent.Id ? C->GetNativeBounds() : std::nullopt, ClientSize });
	}
	auto* S = Dcl::GetFormComponent<TSplitter>(Loaded.GetRoot(), "Host.Divider").Get();
	const auto E = S->GetEdgePane().Get()->GetNativeBounds().value(), C = S->GetClientPane().Get()->GetNativeBounds().value(),
			   B = S->GetNativeBounds().value();
	CHECK(E.Left + E.Width == B.Left && B.Left + B.Width == C.Left);
	CHECK(GetWindowTextLengthW(S->GetHandle()) == 0);
	return Result;
}

void SplitterThreeRoots()
{
	const auto Catalog = SplitterCatalog();
	const auto Document = Dcl::ReadForm(DclForm_SplitterOracle::GetSource(), DclForm_SplitterOracle::MakeComponentSet()->GetCatalog());
	const TTypedFormRuntimeAdapter<TSplitterOracleForm> Ordinary(+[](TSplitterOracleForm&, THandlerTable<TSplitterOracleForm>& H)
		{
			H.Register<&TSplitterOracleForm::Handle_Moved>("Moved");
		});
	const auto Emitted = DclForm_SplitterOracle::MakeAdapter<TSplitterOracleForm>();
	std::vector<TSplitterGeometry> Baseline;
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.Mode = Kind == 2 ? TConstructionMode::Design() : TConstructionMode::Runtime();
		Options.RuntimeAdapter = Kind == 1 ? &Emitted : &Ordinary;
		auto Loaded = LoadForm(Ui, Document, Options);
		auto& Root = Loaded.GetRoot();
		auto* Behavior = Kind == 2 ? nullptr : dynamic_cast<TSplitterOracleForm*>(&Root);
		if (Kind != 2)
			CHECK(Behavior);
		auto* Split = Dcl::GetFormComponent<TSplitter>(Loaded.GetRoot(), "Host.Divider").Get();
		auto* Edge = Dcl::GetFormComponent<TPanel>(Loaded.GetRoot(), "Host.Edge").Get();
		auto* Client = Dcl::GetFormComponent<TPanel>(Loaded.GetRoot(), "Host.Client").Get();
		CHECK(!Root.HandleAllocated() && !Split->HandleAllocated() && (!Behavior || !Behavior->Moved));
		CHECK(Split->GetEdgePane().Get() == Edge && Split->GetClientPane().Get() == Client);
		Split->Caption = L"Runtime-only stored caption";
		TComponentPtr<TForm> Host;
		TDesignSurface* Surface = nullptr;
		if (Kind == 2)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Host->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 720, 560 } });
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 660, 500 });
			Host->Realize();
			Surface->Attach(Root);
			Surface->RefreshView();
		}
		else
			Root.Realize();
		const auto RootPixels = Root.GetNativeBounds().value();
		const auto ExpectedPosition = Surface ? LogicalToPixels(Surface->GetViewOrigin(), *Surface->GetWindowDpi())
											  : std::get<TFormGeometry>(Root.GetGeometry()).DesktopPosition;
		CHECK(RootPixels.Left == ExpectedPosition.X && RootPixels.Top == ExpectedPosition.Y);
		const auto Receipt = SplitterGeometry(Loaded);
		if (!Kind)
			Baseline = Receipt;
		else
			CHECK(Receipt == Baseline);
		if (Kind == 2)
		{
			const auto Before = Edge->GetGeometry();
			NativeSendMessage(Split->GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
			NativeSendMessage(Split->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
			NativeSendMessage(Split->GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(22, 2));
			NativeSendMessage(Split->GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(22, 2));
			CHECK(Edge->GetGeometry() == Before && !Split->GetIsResizing() && (!Behavior || !Behavior->Moved) &&
				Split->GetOnMoved().GetBindingKind() == TEventBindingKind::Empty && !Detail::TLayoutTestAccess::Observe(*Split).Ghost);
			Surface->RefreshView();
			CHECK(SplitterGeometry(Loaded) == Receipt);
			Split->Visible = false;
			CHECK(!Split->GetVisible() && (GetWindowLongPtrW(Split->GetHandle(), GWL_STYLE) & WS_VISIBLE));
			Surface->Detach();
		}
		else
		{
			CHECK(CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
			NativeSendMessage(Split->GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
			CHECK(std::get<Dcl::TChildGeometry>(Edge->GetGeometry()).Width.value() == 241 &&
				Edge->GetNativeBounds().value().Width == NativeLength(*Edge, 241) && Behavior->Moved == 1);
			auto Expected = Document;
			for (auto& N : Expected.GetData().Nodes)
				if (N.Name == "Edge")
					for (auto& P : N.Properties)
						if (P.Name == "Geometry")
						{
							auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(P.Value));
							Geometry.Width = 241;
							P.Value = TControlGeometry(Geometry);
						}
			CHECK(CaptureForm(Loaded).GetDocument() == NormalizeForm(Expected, Catalog));
			Root.RecreateHandle();
			CHECK(Edge->GetNativeBounds().value().Width == NativeLength(*Edge, 241) && Behavior->Moved == 1);
			CHECK(GetWindowTextLengthW(Split->GetHandle()) == 0);
			if (Kind == 1)
				CHECK(Dcl::GetFormComponent<Dcl::TSplitter>(*Behavior->FormFields.Field_Host.Get(), "Divider").Get() == Split &&
					Dcl::GetFormComponent<Dcl::TPanel>(*Behavior->FormFields.Field_Host.Get(), "Edge").Get() == Edge);
		}
		CHECK(!App.GetLastException());
		Root.ReleaseHandle();
	}
	std::printf(
		"7M_THREE_ROOTS real_factories=1 ordinary_emitted_design=1 native_axis_adjacency=1 ownership_vs_visual_order=1 latest_capture=1 caption_not_projected=1 design_inert=1 hidden=1\n");
}

#include "splitter_matrix_tests.inc"
#include "splitter_reference_tests.inc"
#include "splitter_projection_tests.inc"
#include "splitter_lifetime_tests.inc"

void SplitterGate()
{
	SplitterNoopRegression();
	SplitterThreeRoots();
	SplitterGraphMatrix();
	SplitterRuntimeDesignMatrix();
	SplitterInteractionInvalidation();
	SplitterSheetBoundary();
	SplitterProjectionPreparation();
	SplitterProof::Run();
	SplitterQueuedRetirement();
	SplitterStorageResources();
}
