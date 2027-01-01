void CustomLayoutModes()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Name = "LayoutRoot";
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 520, 320 } });
		auto& Base = Root->Create<TCustomControl>();
		Base.Name = "Base";
		Base.Parent = Root.get();
		Base.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 200, 120 });
		auto& Probe = Root->Create<THookProbe>();
		Probe.Name = "Probe";
		Probe.Parent = Root.get();
		Probe.SetGeometry(Dcl::TChildGeometry{ { 0, 180 }, 100, 60 });
		auto& Container = Root->Create<TCompositeMeter>();
		Container.Name = "Container";
		Container.Parent = Root.get();
		Container.SetGeometry(Dcl::TChildGeometry{ { 240, 0 }, 200, 120 });
		auto& Child = Root->Create<TButton>();
		Child.Name = "Child";
		Child.Parent = Root.get();
		Child.SetGeometry(Dcl::TChildGeometry{ { 10, 130 }, 80, 24 });
		CHECK(!Base.GetClassIdentity().GetTraits().Layout.HasMinima() && Base.GetControlCount() == 0);
		TComponentPtr<TForm> Host;
		TDesignSurface* Surface = nullptr;
		const auto Batches = Detail::TLayoutTestAccess::ResizeBatches();
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 800, 600 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
			CHECK(!Detail::TLayoutTestAccess::Workspaces(Base).first.expired());
			CHECK(!Detail::TLayoutTestAccess::Workspaces(Probe).first.expired());
			const auto Generation = Surface->GetViewGeneration();
			Surface->RefreshView();
			CHECK(Surface->GetViewGeneration() > Generation && Base.HandleAllocated() && Probe.HandleAllocated());
		}
		else
			Root->Realize();
		CHECK(Base.GetControlCount() == 0 && Container.GetControlCount() == 0);
		Child.Parent = &Base;
		Child.Align = TAlign::Client;
		const auto CheckClient = [&](TWinControl& Parent)
		{
			RECT Client{};
			CHECK(GetClientRect(Parent.GetHandle(), &Client));
			CHECK(Child.GetNativeBounds().value() == (TPixelBounds{ 0, 0, Client.right, Client.bottom }));
			CHECK(GetParent(Child.GetHandle()) == Parent.GetHandle());
		};
		CheckClient(Base);
		Base.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 220, 150 });
		CheckClient(Base);
		Child.Parent = &Container;
		CheckClient(Container);
		CHECK(Base.GetControlCount() == 0 && Container.GetControlCount() == 1);
		CHECK(Child.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 10, 130 }, 80, 24 }));
		const auto BeforeDpi = Probe.ChildDpi;
		NativeSendMessage(Probe.GetHandle(), WM_DPICHANGED_AFTERPARENT, 0, 0);
		CHECK(Probe.ChildDpi == BeforeDpi + 1);
		const auto Resizes = Probe.Resizes;
		Probe.SetGeometry(Dcl::TChildGeometry{ { 0, 180 }, 120, 70 });
		CHECK(Mode.GetCreationMode() == TCreationMode::Runtime ? Probe.Resizes > Resizes : Probe.Resizes == 0);
		if (Surface)
		{
			Surface->RefreshView();
			CheckClient(Container);
			CHECK(!Detail::TLayoutTestAccess::Workspaces(Base).first.expired());
			CHECK(Detail::TLayoutTestAccess::ResizeBatches().BuildingAllocations == Batches.BuildingAllocations);
		}
		CHECK(Detail::TLayoutTestAccess::FailureState(Base).Quiescent && Detail::TLayoutTestAccess::FailureState(Container).Quiescent);
		CHECK(!App.GetLastException() && !App.GetLastDeferredFailure() && !IsWindowVisible(Root->GetHandle()));
		if (Surface)
			Surface->Detach();
		else
			Root->ReleaseHandle();
		CHECK(!Base.HandleAllocated() && !Probe.HandleAllocated() && !Child.HandleAllocated());
	}
}
