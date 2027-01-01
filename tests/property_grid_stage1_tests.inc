TFormClassCatalog GridCatalog()
{
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	std::vector<const TClassDescriptor*> Types(0);
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
		if (Registry.GetClass(I).CanConstruct())
			Types.push_back(&Registry.GetClass(I));
	return TFormClassCatalog(Types);
}

std::vector<TPropertyGridRow> GridRows(unsigned Count = 24)
{
	std::vector<TPropertyGridRow> Rows(0);
	for (unsigned I = 0; I < Count; ++I)
	{
		TPropertyGridRow Row;
		Row.Key = "row" + std::to_string(I);
		Row.Name = L"Name";
		Row.Value = L"Value";
		Rows.push_back(Row);
	}
	return Rows;
}

class TGridSizeProbe final : public TPropertyGrid
{
public:
	explicit TGridSizeProbe(TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

	unsigned Resizes = 0;

protected:
	void Resize(Dcl::TPixelSize Size) override
	{
		++Resizes;
		SCROLLINFO Info{ sizeof(Info), SIF_ALL };
		CHECK(GetScrollInfo(GetHandle(), SB_VERT, &Info));
		CHECK(Info.nMax == static_cast<int>(GetRowCount()) * GetRowHeightPixels().value() - 1);
		CHECK(Info.nPage == static_cast<UINT>(Size.Height));
	}
};

struct TGridTrackingObservation
{
	HWND Window;
	unsigned Count = 0;
	MINMAXINFO Incoming{}, Applied{};

	explicit TGridTrackingObservation(HWND Value)
		: Window(Value)
	{
		CHECK(SetWindowSubclass(Window, Procedure, 0x7A61, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TGridTrackingObservation()
	{
		if (Window)
			RemoveWindowSubclass(Window, Procedure, 0x7A61);
	}

	void Reset()
	{
		Count = 0;
		Incoming = {};
		Applied = {};
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Observation = *reinterpret_cast<TGridTrackingObservation*>(Data);
		MINMAXINFO Before{};
		if (Message == WM_GETMINMAXINFO)
			Before = *reinterpret_cast<MINMAXINFO*>(L);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_GETMINMAXINFO)
		{
			++Observation.Count;
			Observation.Incoming = Before;
			Observation.Applied = *reinterpret_cast<MINMAXINFO*>(L);
		}
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, Procedure, Id);
			Observation.Window = nullptr;
		}
		return Result;
	}
};

void GridIntrinsicModes()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 560, 390 } });
		auto& Grid = Root->Create<TGridSizeProbe>();
		Grid.SetPropertySort(TPropertySort::Unsorted);
		Grid.Parent = Root.get();
		Grid.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 24 });
		Grid.Align = TAlign::Client;
		Grid.SetRows(GridRows());
		CHECK(Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 0 && !Grid.HandleAllocated());
		TComponentPtr<TForm> Host;
		TDesignSurface* Surface = nullptr;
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
		}
		else
			Root->Realize();
		std::optional<TGridTrackingObservation> Tracking;
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			Tracking.emplace(Root->GetHandle());
		for (const auto Width : { 560, 720, 1, 300 })
		{
			if (Tracking)
				Tracking->Reset();
			const auto Revision = Detail::TLayoutTestAccess::GeometryRevision(*Root);
			const TControlGeometry Geometry(TFormGeometry{ { 0, 0 }, { Width, 390 } });
			const bool Changed = Root->GetGeometry() != Geometry;
			Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { Width, 390 } });
			CHECK(Root->GetGeometry() == Geometry);
			CHECK(Detail::TLayoutTestAccess::GeometryRevision(*Root) == Revision + Changed);
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
			{
				RECT Client{};
				CHECK(GetClientRect(Root->GetHandle(), &Client));
				const auto Outer = Root->GetNativeBounds().value();
				if (Width == 1)
				{
					CHECK(Tracking->Count > 0);
					if (!Tracking->Count)
						throw TScenarioFailure{};
					const auto& Limits = Tracking->Applied;
					CHECK(Outer.Width == Limits.ptMinTrackSize.x);
					const auto FrameWidth = Detail::FormOuterPixelSize({ 0, 0 }, Root->GetWindowDpi().value(),
						static_cast<DWORD>(GetWindowLongPtrW(Root->GetHandle(), GWL_STYLE)),
						static_cast<DWORD>(GetWindowLongPtrW(Root->GetHandle(), GWL_EXSTYLE)), false)
												.Width;
					CHECK(Client.right == static_cast<int>(Limits.ptMinTrackSize.x) - FrameWidth);
					CHECK(std::get<TFormGeometry>(Root->GetGeometry()).ClientSize.Width == 1);
					std::printf(
						"FORM_MINIMUM_CLIENT canonical_width=1 actual_width_pixels=%ld actual_outer_pixels=%d "
						"native_queries=%u incoming_minimum=%ld,%ld applied_minimum=%ld,%ld frame_width=%d dpi=%u style=%lx geometry_revision=%llu\n",
						Client.right, Outer.Width, Tracking->Count, Tracking->Incoming.ptMinTrackSize.x, Tracking->Incoming.ptMinTrackSize.y,
						Limits.ptMinTrackSize.x, Limits.ptMinTrackSize.y, FrameWidth, GetDpiForWindow(Root->GetHandle()),
						static_cast<unsigned long>(GetWindowLongPtrW(Root->GetHandle(), GWL_STYLE)),
						Detail::TLayoutTestAccess::GeometryRevision(*Root));
				}
				else
					CHECK(Client.right == LogicalToPixels(TLogicalSize{ Width, 390 }, Root->GetWindowDpi().value()).Width);
			}
			RECT Client{};
			CHECK(GetClientRect(Grid.GetHandle(), &Client));
			SCROLLINFO Info{ sizeof(Info), SIF_ALL };
			CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Info));
			CHECK(Info.nMax == static_cast<int>(Grid.GetRowCount()) * Grid.GetRowHeightPixels().value() - 1 &&
				Info.nPage == static_cast<UINT>(Client.bottom));
			CHECK(Grid.GetRowRect("row0").value().Width == Client.right);
		}
		CHECK(Grid.SelectRow("row20") && Grid.GetSelectedKey() == "row20" && Grid.GetScrollOffset() > 0);
		const auto MaximumDivider =
			static_cast<int>(std::min<std::int64_t>(INT_MAX, static_cast<std::int64_t>(INT_MAX) * 96 / Grid.GetWindowDpi()->Value));
		Grid.SetDivider(MaximumDivider);
		CHECK(Grid.GetDivider() == MaximumDivider);
		CHECK(NativeSendMessage(Grid.GetHandle(), WM_SETCURSOR, reinterpret_cast<WPARAM>(Grid.GetHandle()), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE)) >= 0);
		CHECK(Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 0);
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			CHECK(!Grid.BeginEdit() && !Grid.AcceptEdit());
			Grid.CancelEdit();
			NativeSendMessage(Grid.GetHandle(), WM_KEYDOWN, VK_F2, 0);
			NativeSendMessage(Grid.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(160, 10));
			CHECK(!Grid.HasPendingEdit() && Grid.GetControlCount() == 0 && Grid.Resizes == 0 && GetCapture() != Grid.GetHandle());
		}
		else
			CHECK(Grid.Resizes > 0);
		CHECK(Grid.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 24 }) && !App.GetLastException() &&
			!App.GetLastDeferredFailure());
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
}

class TGridOracleForm final : public TForm
{
public:
	explicit TGridOracleForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_PropertyGridOracle::Fields FormFields;
	unsigned Selections = 0, Acceptances = 0, Errors = 0;

	void Handle_Selection(TComponent& Sender)
	{
		++Selections;
		CHECK(dynamic_cast<TPropertyGrid*>(&Sender));
	}

	void Handle_RowImage(TComponent&, TPropertyGridRowImage& Row)
	{
		if (Row.PropertyName == "Caption")
			Row.ImageIndex = 5;
	}

	unsigned Buttons = 0;

	void Handle_Button(TComponent& Sender, const TPropertyGridButtonClick& Click)
	{
		CHECK(dynamic_cast<TPropertyGrid*>(&Sender) && Click.Key == "row0" && Click.Index == 0);
		++Buttons;
	}

	void Handle_Accepted(TComponent& Sender)
	{
		++Acceptances;
		CHECK(dynamic_cast<TPropertyGrid*>(&Sender));
	}

	void Handle_Error(TComponent& Sender)
	{
		++Errors;
		CHECK(dynamic_cast<TPropertyGrid*>(&Sender));
	}
};

void GridThreeRoots()
{
	const auto Catalog = GridCatalog();
	auto Document = Dcl::ReadForm(DclForm_PropertyGridOracle::GetSource(), DclForm_PropertyGridOracle::MakeComponentSet()->GetCatalog());
	auto& TargetProperty = *std::find_if(Document.GetData().Nodes[1].Properties.begin(), Document.GetData().Nodes[1].Properties.end(),
		[](const auto& P)
		{
			return P.Name == "Target";
		});
	TargetProperty.Value = TDocumentReference(Document.GetData().Root);
	const auto SetDocumentTarget = [](TFormNode& N, std::string_view Id)
	{
		auto& P = *std::find_if(N.Properties.begin(), N.Properties.end(),
			[](const auto& V)
			{
				return V.Name == "Target";
			});
		P.Value = TDocumentReference(Id);
	};
	const auto NoClientLayout = [](TFormNode& N)
	{
		auto& P = *std::find_if(N.Properties.begin(), N.Properties.end(),
			[](const auto& V)
			{
				return V.Name == "Align";
			});
		P.Value = std::int64_t{ 0 };
	};
	auto ChainDocument = Document;
	for (unsigned I = 1; I < 32; ++I)
	{
		auto N = Document.GetData().Nodes[1];
		const auto Suffix = std::to_string(I + 2);
		NoClientLayout(N);
		N.Id = std::string(32 - Suffix.size(), '0') + Suffix;
		N.Name = "Chain" + std::to_string(I);
		ChainDocument.GetData().Nodes[0].Components.push_back(N.Id);
		ChainDocument.GetData().ZOrder[0].Children.push_back(N.Id);
		ChainDocument.GetData().Nodes.push_back(std::move(N));
	}
	for (std::size_t I = 1; I < ChainDocument.GetData().Nodes.size() - 1; ++I)
		SetDocumentTarget(ChainDocument.GetData().Nodes[I], ChainDocument.GetData().Nodes[I + 1].Id);
	CHECK(NormalizeForm(ChainDocument, Catalog).GetData().Nodes.size() == 33);
	auto TooLong = ChainDocument;
	auto Last = Document.GetData().Nodes[1];
	Last.Id = std::string(30, '0') + "34";
	Last.Name = "Chain32";
	NoClientLayout(Last);
	SetDocumentTarget(TooLong.GetData().Nodes.back(), Last.Id);
	TooLong.GetData().Nodes[0].Components.push_back(Last.Id);
	TooLong.GetData().ZOrder[0].Children.push_back(Last.Id);
	TooLong.GetData().Nodes.push_back(Last);
	CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(TooLong, Catalog);
		}));
	const TTypedFormRuntimeAdapter<TGridOracleForm> Ordinary(+[](TGridOracleForm&, THandlerTable<TGridOracleForm>& H)
		{
			H.Register<&TGridOracleForm::Handle_Selection>("Selection");
			H.Register<&TGridOracleForm::Handle_Accepted>("Accepted");
			H.Register<&TGridOracleForm::Handle_Button>("Button");
			H.Register<&TGridOracleForm::Handle_RowImage>("RowImage");
			H.Register<&TGridOracleForm::Handle_Error>("Error");
		});
	const auto Emitted = DclForm_PropertyGridOracle::MakeAdapter<TGridOracleForm>();
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.Mode = Kind == 2 ? TConstructionMode::Design() : TConstructionMode::Runtime();
		Options.RuntimeAdapter = Kind == 1 ? &Emitted : &Ordinary;
		auto SelfCycle = Document;
		SetDocumentTarget(SelfCycle.GetData().Nodes[1], SelfCycle.GetData().Nodes[1].Id);
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)LoadForm(Ui, SelfCycle, Options);
			}));
		auto Mutual = Document;
		auto PeerNode = Document.GetData().Nodes[1];
		PeerNode.Id = std::string(31, '0') + "3";
		PeerNode.Name = "Peer";
		NoClientLayout(PeerNode);
		SetDocumentTarget(PeerNode, Mutual.GetData().Nodes[1].Id);
		SetDocumentTarget(Mutual.GetData().Nodes[1], PeerNode.Id);
		Mutual.GetData().Nodes[0].Components.push_back(PeerNode.Id);
		Mutual.GetData().ZOrder[0].Children.push_back(PeerNode.Id);
		Mutual.GetData().Nodes.push_back(PeerNode);
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)LoadForm(Ui, Mutual, Options);
			}));
		auto Loaded = LoadForm(Ui, Document, Options);
		auto& Root = Loaded.GetRoot();
		auto& Grid = *Loaded.GetReference<TPropertyGrid>("00000000000000000000000000000002").Get();
		Grid.SetPropertySort(TPropertySort::Unsorted);
		CHECK(Grid.GetDivider() == 145 && Grid.GetRowCount() == 0 && Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 0);
		CHECK(Grid.GetTarget().Get() == &Root && !Grid.HandleAllocated());
		auto OtherTarget = MakeComponent<TComponent>(TConstructionContext(Ui, Options.Mode));
		Grid.SetTarget(TComponentRef<TComponent>(*OtherTarget));
		CHECK(Grid.GetTarget().Get() == OtherTarget.get() && Grid.GetRowCount() == 0 && Grid.GetControlCount() == 0);
		Grid.SetTarget(TComponentRef<TComponent>(Root));
		Grid.SetTarget({});
		CHECK(!Grid.GetTarget() && Grid.GetRowCount() == 0 && Grid.GetControlCount() == 0);
		Grid.SetRows(GridRows(2));
		Grid.SetTarget({});
		CHECK(Grid.GetRowCount() == 2 && Grid.GetControlCount() == 0);
		Grid.Clear();
		auto* Typed = dynamic_cast<TGridOracleForm*>(&Root);
		if (Kind == 1)
			CHECK(Typed && Typed->FormFields.Field_Grid.Get() == &Grid);
		if (Kind == 2)
		{
			Grid.SetRows(GridRows(2));
			CHECK(Grid.SelectRow("row1") && !Grid.BeginEdit() && !Grid.AcceptEdit());
			Grid.CancelEdit();
			CHECK(Grid.GetRowCount() == 2 && !Grid.HandleAllocated() && Grid.GetControlCount() == 0);
		}
		else
		{
			Root.Realize();
			Grid.SetRows(GridRows(2));
			CHECK(Grid.BeginEdit() && Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 3);
			CHECK(Grid.GetEditControl()->GetOwner() == nullptr && Grid.GetEditControl()->GetParent() == &Grid);
			auto* Editor = Grid.GetEditControl();
			const auto EditorWindow = Editor->GetHandle();
			const auto Bounds = Editor->GetNativeBounds().value();
			for (auto* Target : std::array<TWinControl*, 3>{ &Root, &Grid, nullptr })
			{
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Editor->SetParent(Target);
					}));
				CHECK(Editor->GetParent() == &Grid && Editor->GetHandle() == EditorWindow && Editor->GetNativeBounds().value() == Bounds);
				CHECK(Grid.HasPendingEdit() && Grid.GetEditControl() == Editor && Grid.GetControlCount() == 3 && Grid.GetComponentCount() == 0);
			}
			const auto Pending = Grid.GetEditControl()->GetHandle();
			auto DividerWrite = Grid.StaticClass().PrepareEdit(Grid, std::array{ TPropertyAssignment{ "Divider", std::int64_t{ 177 } } });
			CHECK(Grid.GetDivider() == 145);
			DividerWrite.Apply();
			const auto TextLeft = LogicalToPixels(TLogicalPoint{ 177, 0 }, Grid.GetWindowDpi().value()).X +
				LogicalToPixels(TLogicalPoint{ 2, 0 }, Grid.GetWindowDpi().value()).X;
			CHECK(DividerWrite.WasPublished() && Grid.GetDivider() == 177 && Grid.GetEditControl()->GetHandle() == Pending &&
				Grid.GetEditControl()->GetNativeBounds().value().Left == TextLeft);
			auto StaleDivider = Grid.StaticClass().PrepareEdit(Grid, std::array{ TPropertyAssignment{ "Divider", std::int64_t{ 188 } } });
			Grid.SetRows(GridRows(2));
			CHECK(!StaleDivider.IsCurrent() &&
				Throws<std::logic_error>(
					[&]
					{
						StaleDivider.Apply();
					}) &&
				Grid.GetDivider() == 177);
			bool Complete = false;
			{
				auto Write = Grid.StaticClass().PrepareEdit(Grid, std::array{ TPropertyAssignment{ "Divider", std::int64_t{ 197 } } });
				Write.Apply();
				Complete = true;
			}
			CHECK(Complete && Grid.GetDivider() == 197 && Grid.GetEditControl()->GetHandle() == Pending);
			Grid.SetDivider(177);

			const auto Capture = CaptureForm(Loaded);
			CHECK(Capture.GetDocument().GetData().Nodes.size() == 2);
			CHECK(Grid.HasPendingEdit() && Grid.GetEditControl()->GetHandle() == Pending);
			const auto Roundtrip = ReadForm(WriteForm(Capture.GetDocument(), Catalog), Catalog);
			CHECK(Roundtrip == Capture.GetDocument());
			auto Reload = LoadForm(Ui, Roundtrip, Options);
			auto& Other = *Reload.GetReference<TPropertyGrid>("00000000000000000000000000000002").Get();
			CHECK(Other.GetDivider() == 177 && Other.GetRowCount() == 0 && Other.GetControlCount() == 0);
			Other.SetRows(GridRows(2));
			CHECK(Other.GetRowCount() == 2);
			Grid.CancelEdit();
			CHECK(Typed && Typed->Selections > 0 && Typed->Acceptances == 0 && Typed->Errors == 0);
			auto Actions = GridRows(1);
			Actions.front().Presentation = TPropertyGridPresentation::Buttons;
			Actions.front().Buttons.push_back({ L"Reset" });
			Grid.SetRows(Actions);
			SendMessageW(Grid.GetHandle(), WM_KEYDOWN, VK_SPACE, 1);
			CHECK(Typed->Buttons == 1 && Typed->Acceptances == 0);
			Grid.SetTarget(TComponentRef<TComponent>(Root));
			CHECK(Grid.GetTarget().Get() == &Root && Grid.FindRow("property:Caption") && !Grid.HasPendingEdit());
			CHECK(Grid.SelectRow("property:Caption") && Grid.BeginEdit());
			const auto BoundEditor = Grid.GetEditControl()->GetHandle();
			Grid.SetTarget(TComponentRef<TComponent>(*OtherTarget));
			CHECK(Grid.GetTarget().Get() == OtherTarget.get() && !Grid.HasPendingEdit() && Grid.GetControlCount() == 3);
			Grid.SetTarget(TComponentRef<TComponent>(Root));
			Grid.SetTarget({});
			CHECK(!Grid.GetTarget() && Grid.GetRowCount() == 0 && Grid.GetControlCount() == 3);
			Grid.SetRows(GridRows(2));
			CHECK(Grid.BeginEdit());
			CHECK(Grid.GetEditControl()->GetHandle() == BoundEditor);
			Grid.SetTarget({});
			CHECK(Grid.HasPendingEdit() && Grid.GetRowCount() == 2);
			Grid.CancelEdit();
			Grid.SetTarget(TComponentRef<TComponent>(Root));
			CHECK(Grid.FindRow("property:Caption") && Grid.FindRow("property:Caption")->ImageIndex == 5);
			const auto BoundCapture = CaptureForm(Loaded);
			const auto& CapturedGrid = BoundCapture.GetDocument().GetData().Nodes[1];
			const auto CapturedTarget = std::find_if(CapturedGrid.Properties.begin(), CapturedGrid.Properties.end(),
				[](const auto& P)
				{
					return P.Name == "Target";
				});
			CHECK(CapturedTarget != CapturedGrid.Properties.end() &&
				std::get<TDocumentReference>(CapturedTarget->Value).Id == BoundCapture.GetDocument().GetData().Root);
			CHECK(ReadForm(WriteForm(BoundCapture.GetDocument(), Catalog), Catalog) == BoundCapture.GetDocument());
			Grid.SetTarget(TComponentRef<TComponent>(*OtherTarget));
			bool OutsideRefused = false;
			try
			{
				(void)CaptureForm(Loaded);
			}
			catch (const TFormCaptureError& Error)
			{
				OutsideRefused = Error.GetDiagnostic().Code == TFormCaptureCode::InvalidRelationship;
			}
			CHECK(OutsideRefused && Grid.GetTarget().Get() == OtherTarget.get());
			Grid.SetTarget(TComponentRef<TComponent>(Root));
			CHECK(CaptureForm(Loaded).GetDocument() == BoundCapture.GetDocument());
			Root.ReleaseHandle();
		}
		CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
		std::printf(
			"BOUND_GRID_LOAD kind=%u authored_target=1 deferred_rows=1 before_editors=1 after_editors=%d unchanged_none=1\n", Kind, Kind != 2);
	}
}

class TBoundWriteProbe final : public TComponent
{
public:
	explicit TBoundWriteProbe(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	std::int64_t Value = 0;
	bool ThrowGetter = false, ThrowPrepare = false, ThrowComplete = false, RebindAtFinalRead = false;
	mutable bool Armed = false;
	mutable std::function<void()> GetterAction;
	unsigned Publications = 0, Completions = 0;

	std::int64_t Read() const
	{
		if (ThrowGetter)
			throw std::invalid_argument("bound getter");
		if (Armed)
		{
			Armed = false;
			auto Action = std::move(GetterAction);
			if (Action)
				Action();
		}
		return Value;
	}

	void Write(std::int64_t V)
	{
		CheckMutable();
		Value = V;
	}

	struct TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TBoundWriteProbe> Self;
		std::int64_t Before, After;
		mutable unsigned CurrentCalls = 0;

		TWrite(TBoundWriteProbe& C, std::int64_t A)
			: Self(C)
			, Before(C.Value)
			, After(A)
		{
		}

		bool IsCurrent() const override
		{
			if (!Self || Self.Get()->Value != Before)
				return false;
			if (++CurrentCalls == 2 && Self.Get()->RebindAtFinalRead)
				Self.Get()->Armed = true;
			return true;
		}

		void Publish() noexcept override
		{
			Self.Get()->Value = After;
			++Self.Get()->Publications;
		}

		void Complete() override
		{
			++Self.Get()->Completions;
			if (Self.Get()->ThrowComplete)
				throw std::invalid_argument("bound complete");
		}
	};

	using TIdentityClass = TBoundWriteProbe;

	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TBoundWriteProbe", &TComponent::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			const std::array Properties{ MakeProperty<TBoundWriteProbe, std::int64_t, &TBoundWriteProbe::Read, &TBoundWriteProbe::Write>(
				"Value", nullptr, TPropertyRole::PersistentValue,
				+[](const TPropertyValue& V)
				{
					if (std::get<std::int64_t>(V) < 0)
						throw std::invalid_argument("negative bound value");
				},
				{}, {},
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Probe = dynamic_cast<TBoundWriteProbe&>(C);
					if (Probe.ThrowPrepare)
						throw std::invalid_argument("bound preparer");
					return std::make_unique<TWrite>(Probe, std::get<std::int64_t>(V[0]));
				}) };
			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				Dcl::TClassConstruction::Abstract, std::vector<TPropertyAssignment>{ { "Value", std::int64_t{ 0 } } });
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void GridAccessibleMemberIdentities(TPropertyGrid& Grid, TComponent& Target)
{
	using A = Detail::TPropertyGridAccessibilityAccess;
	auto Rows = GridRows(2);
	Grid.SetRows(Rows);
	const auto Initial = A::Members(Grid);
	Rows[0].Value = L"Changed";
	Grid.SetRows(Rows);
	CHECK(A::Members(Grid)->Rows == Initial->Rows);
	Grid.SetRows(std::span<const TPropertyGridRow>(Rows.data(), 1));
	Grid.SetRows(Rows);
	const auto Readded = A::Members(Grid);
	CHECK(Readded->Rows[0] == Initial->Rows[0] && Readded->Rows[1] != Initial->Rows[1]);
	Rows[0].Editor = TPropertyEditorKind::Parent;
	Rows[1].Parent = Rows[0].Key;
	Grid.SetRows(Rows);
	const auto Categorized = A::Members(Grid);
	CHECK(Categorized->Rows[0] != Readded->Rows[0] && Categorized->Rows[1] == Readded->Rows[1]);
	CHECK(Grid.SetExpanded(Rows[0].Key, false) && !A::VisibleIndex(Grid, Categorized->Rows[1]));
	CHECK(A::Members(Grid) == Categorized && Grid.SetExpanded(Rows[0].Key, true));
	CHECK(A::VisibleIndex(Grid, Categorized->Rows[1]) == 1);
	Grid.Clear();
	CHECK(A::Members(Grid)->Rows.empty());
	Grid.SetTarget(TComponentRef<TComponent>(Target));
	const auto Bound = A::Members(Grid);
	CHECK(!Bound->Rows.empty());
	const auto Serial = A::Binding(Grid);
	Grid.RefreshView();
	CHECK(A::Binding(Grid) > Serial && A::Members(Grid)->Rows == Bound->Rows);
	Grid.SetTarget({});
	Grid.SetTarget(TComponentRef<TComponent>(Target));
	const auto Rebound = A::Members(Grid);
	for (const auto Id : Rebound->Rows)
		CHECK(!Bound->Parts.contains(Id));
	Grid.SetTarget({});
	CHECK(A::Members(Grid)->Rows.empty());
	CHECK(Grid.GetControlCount() == 0);
	std::puts("PROPERTY_GRID_ACCESSIBLE_IDENTITIES refresh=1 serial_distinct=1 rebind=1 remove_readd=1 kind_change=1 collapse_kept=1 no_editors=1");
}

void GridValidationAndDispatch()
{
	TFixture F;
	{
		auto Grid = MakeComponent<TPropertyGrid>(TConstructionContext(F.Form->GetContext()));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Grid->SetTarget(TComponentRef<TComponent>(*F.Form));
			}));
		CHECK(!Grid->GetTarget());
	}

	const auto Components =
		CreateFullFormComponentSet(std::array{ MakeFormComponentRegistration<TBoundWriteProbe>("TBoundWriteProbe", "test.hpp", nullptr) });
	auto& Grid = F.Form->Adopt(MakeComponent<TGrid>(TConstructionContext(F.Form->GetContext(), {}, Components)));
	Grid.SetParent(F.Form.get());
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 240 });
	Grid.SetPropertySort(TPropertySort::Unsorted);
	F.Realize();
	CHECK(Grid.GetDivider() == 120 && Grid.GetComponentCount() == 0 && Grid.GetControlCount() == 0);
	GridAccessibleMemberIdentities(Grid, *F.Form);
	const auto& Type = TPropertyGrid::StaticClass();
	CHECK(Type.CanConstruct() && !Type.GetVisualCapabilities().AcceptsChildren);
	std::printf("PROPERTY_GRID_DECLARED_EVENTS own=%zu\n", Type.GetDeclaredEvents().size());
	CHECK(Type.FindEvent("OnKeyDown") == TCustomControl::StaticClass().FindEvent("OnKeyDown"));
	CHECK(Type.GetDeclaredEvents().size() == 7 && Type.FindEvent("OnButtonClick") && Type.FindEvent("OnGetRowImage") && Type.FindProperty("Images"));
	for (const auto Value : { std::int64_t{ -1 }, std::int64_t{ INT_MAX } + 1 })
	{
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				Type.PreparePersistentValues(std::array{ TPropertyAssignment{ "Divider", Value } });
			}));
		CHECK(Grid.GetDivider() == 120);
	}
	Grid.SetRows(GridRows(2));
	const auto Key = std::string(Grid.GetSelectedKey());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			auto Bad = GridRows(2);
			Bad[1].Key = Bad[0].Key;
			Grid.SetRows(Bad);
		}));
	CHECK(Grid.GetRowCount() == 2 && Grid.GetSelectedKey() == Key && Grid.GetControlCount() == 0);

	const auto ActiveBefore = GetActiveWindow(), FocusBefore = GetFocus();
	CHECK(!IsWindowVisible(F.Form->GetHandle()));
	const auto Unfocused = [&]
	{
		CHECK(!IsWindowVisible(F.Form->GetHandle()) && GetActiveWindow() == ActiveBefore && GetFocus() == FocusBefore);
	};
	for (const auto Kind : { TPropertyEditorKind::Text, TPropertyEditorKind::Choice })
	{
		TPropertyGridRow Row;
		Row.Key = "unfocused";
		Row.Name = L"Unfocused";
		Row.Value = L"Before";
		Row.Editor = Kind;
		if (Kind == TPropertyEditorKind::Choice)
			Row.Choices = { { L"Before", L"Before" }, { L"After", L"After" } };
		Grid.SetRows(std::array{ Row });
		CHECK(Grid.BeginEdit() && Grid.HasPendingEdit());
		Unfocused();
		if (Kind == TPropertyEditorKind::Choice)
			dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl()).SetSelectedIndex(1);
		else
			dynamic_cast<TTextEdit&>(*Grid.GetEditControl()).SetText(L"After");
		CHECK(Grid.AcceptEdit() && !Grid.HasPendingEdit() && Grid.FindRow("unfocused")->Value == L"After");
		Unfocused();
		CHECK(Grid.BeginEdit());
		Grid.CancelEdit();
		CHECK(!Grid.HasPendingEdit());
		Unfocused();
		NativeSendMessage(Grid.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON,
			MAKELPARAM(LogicalToPixels(TLogicalPoint{ Grid.GetDivider() + 20, 2 }, Grid.GetWindowDpi().value()).X, 2));
		CHECK(Grid.HasPendingEdit());
		Unfocused();
		NativeSendMessage(Grid.GetEditControl()->GetHandle(), WM_KEYDOWN, VK_TAB, 0);
		CHECK(!Grid.HasPendingEdit());
		Unfocused();
	}
	Grid.SetRows(GridRows(2));
	std::puts("7T_GRID_HIDDEN_EDIT text_choice=1 accept_cancel=1 root_hidden=1 foreground_active_focus_preserved=1");
	auto& Outsider = F.Add<TTextEdit>();
	const auto OutsiderParent = Outsider.GetParent();
	const auto BeforeCount = Grid.GetControlCount();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Outsider.Parent = &Grid;
		}));
	CHECK(Outsider.GetParent() == OutsiderParent && Grid.GetControlCount() == BeforeCount);
	auto Invalid = Dcl::ReadForm(DclForm_PropertyGridOracle::GetSource(), DclForm_PropertyGridOracle::MakeComponentSet()->GetCatalog());
	TFormNode Child;
	Child.Id = "00000000000000000000000000000003";
	Child.Class = "TButton";
	Child.Name = "Forbidden";
	Child.HasParent = true;
	Child.Parent = TDocumentReference("00000000000000000000000000000002");
	Invalid.GetData().Nodes[0].Components.push_back(Child.Id);
	Invalid.GetData().Nodes.push_back(Child);
	CHECK(Throws<TFormError>(
		[&]
		{
			WriteForm(Invalid, GridCatalog());
		}));
	TPropertyGridRow Dialog;
	Dialog.Key = "dialog";
	Dialog.Name = L"Dialog";
	Dialog.Editor = TPropertyEditorKind::Dialog;
	for (const auto Value : { TPropertyDialogValue(TImageListEditValue({ 16, 16 }, { 16, 16 }, TImageColorDepth::Color32)),
			 TPropertyDialogValue(std::int64_t{ -1 }), TPropertyDialogValue(TListDataEditValue{}) })
	{
		Dialog.DialogValue = Value;
		Grid.SetRows(std::array{ Dialog });
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Grid.BeginEdit();
			}));
		CHECK(!Grid.HasPendingEdit() && Grid.FindRow("dialog")->DialogValue == Value && !F.Form->GetDialogActive());
		CHECK(Grid.GetComponentCount() == 0 && !F.App.GetLastException());
	}
	std::vector<TPropertyGridRow> Deep(0);
	Deep.reserve(4096);
	for (unsigned I = 0; I < 4096; ++I)
	{
		TPropertyGridRow Row;
		Row.Key = "level" + std::to_string(I);
		Row.Parent = I ? "level" + std::to_string(I - 1) : "";
		Row.Editor = TPropertyEditorKind::Parent;
		Row.Name = L"Category";
		Deep.push_back(Row);
	}
	Grid.SetRows(Deep);
	CHECK(Grid.GetRowCount() == 4096 && Grid.SelectRow("level4095"));
	CHECK(Grid.SetExpanded("level0", false));
	const auto Hidden = Grid.GetRowRect("level4095");
	CHECK(!Hidden);
	Grid.SetTarget(TComponentRef<TComponent>(Outsider));
	CHECK(Grid.GetTarget().Get() == &Outsider && Grid.FindRow("property:Caption") && Grid.GetRowCount() > 0);
	unsigned BoundAccepted = 0, BoundErrors = 0;
	const auto ApplicationAcceptances = Grid.Accepted;
	Grid.GetOnAccepted().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++BoundAccepted;
		});
	Grid.GetOnError().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++BoundErrors;
		});
	const auto Draft = [&](std::string_view Property, std::wstring_view Text)
	{
		CHECK(Grid.SelectRow(std::string("property:") + std::string(Property)) && Grid.BeginEdit());
		auto& Field = dynamic_cast<TTextEdit&>(*Grid.GetEditControl());
		Field.SetText(Text);
	};
	Draft("Caption", L"Bound value");
	Unfocused();
	CHECK(Grid.AcceptEdit());
	Unfocused();
	CHECK(Outsider.GetCaption() == L"Bound value" && Grid.FindRow("property:Caption")->Value == L"Bound value" && BoundAccepted == 1);
	Draft("Caption", L"Bound value");
	CHECK(Grid.AcceptEdit() && BoundAccepted == 1);
	Draft("Geometry.width", L"invalid");
	const auto BeforeWidth = std::get<TChildGeometry>(Outsider.GetGeometry()).Width;
	CHECK(!Outsider.GetNativeBounds() && !Outsider.HandleAllocated());
	CHECK(!Grid.AcceptEdit());
	CHECK(Grid.HasPendingEdit() && std::get<TChildGeometry>(Outsider.GetGeometry()).Width == BeforeWidth && BoundErrors == 1 &&
		!Grid.GetError().empty());
	dynamic_cast<TTextEdit&>(*Grid.GetEditControl()).SetText(L"180");
	CHECK(Grid.AcceptEdit());
	CHECK(std::get<TChildGeometry>(Outsider.GetGeometry()).Width == 180 && BoundAccepted == 2 && BoundErrors == 1);
	Draft("Geometry.width", L"190");
	Outsider.SetCaption(L"Unrelated caption");
	CHECK(Grid.AcceptEdit() && std::get<TChildGeometry>(Outsider.GetGeometry()).Width == 190 && Outsider.GetCaption() == L"Unrelated caption" &&
		BoundAccepted == 3);
	Draft("Geometry.width", L"200");
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(Outsider.GetGeometry());
		Geometry.Width = 195;
		Outsider.SetGeometry(Geometry);
	}
	CHECK(!Grid.AcceptEdit() && !Grid.HasPendingEdit() && std::get<TChildGeometry>(Outsider.GetGeometry()).Width == 195 && BoundAccepted == 3 &&
		BoundErrors == 2);
	CHECK(Grid.GetError().find(L"changed") != std::wstring_view::npos);
	Grid.RefreshView();
	CHECK(Grid.FindRow("property:Geometry.width")->Value == L"195");
	Draft("Caption", L"Superseded draft");
	const auto ErrorsBeforeRefresh = BoundErrors;
	Grid.RefreshView();
	CHECK(!Grid.HasPendingEdit() && BoundErrors == ErrorsBeforeRefresh + 1 && BoundAccepted == 3);
	CHECK(Grid.Accepted == ApplicationAcceptances);
	std::printf(
		"BOUND_GRID_ACCEPT scalar=1 grouped=1 refusal_draft=1 noop=1 unrelated_change=valid relevant_change=stale refresh_discard=1 virtual_acceptance=0\n");
	auto& Probe = F.Form->Create<TBoundWriteProbe>();
	Grid.SetTarget(TComponentRef<TComponent>(Probe));
	const auto PureErrors = BoundErrors;
	Draft("Value", L"-1");
	CHECK(!Grid.AcceptEdit());
	CHECK(Grid.HasPendingEdit() && Probe.Value == 0 && BoundErrors == PureErrors + 1 && Grid.GetError() == L"negative bound value");
	Grid.CancelEdit();
	const auto ProbeErrors = BoundErrors, ProbeAccepted = BoundAccepted;
	const auto ThrowsOriginal = [&](std::string_view Message)
	{
		bool Original = false;
		try
		{
			(void)Grid.AcceptEdit();
		}
		catch (const std::invalid_argument& Error)
		{
			Original = Error.what() == Message;
		}
		CHECK(Original && BoundErrors == ProbeErrors && BoundAccepted == ProbeAccepted);
	};
	Draft("Value", L"1");
	Probe.ThrowGetter = true;
	ThrowsOriginal("bound getter");
	Probe.ThrowGetter = false;
	CHECK(Grid.HasPendingEdit() && Probe.Value == 0 && Probe.Publications == 0);
	Grid.CancelEdit();
	Draft("Value", L"2");
	Probe.ThrowPrepare = true;
	ThrowsOriginal("bound preparer");
	Probe.ThrowPrepare = false;
	CHECK(Grid.HasPendingEdit() && Probe.Value == 0 && Probe.Publications == 0);
	Grid.CancelEdit();
	Draft("Value", L"3");
	Probe.ThrowComplete = true;
	ThrowsOriginal("bound complete");
	Probe.ThrowComplete = false;
	CHECK(!Grid.HasPendingEdit() && Grid.GetRowCount() == 0 && Grid.GetTarget().Get() == &Probe && Probe.Value == 3 && Probe.Publications == 1 &&
		Probe.Completions == 1);
	Grid.RefreshView();
	CHECK(Grid.FindRow("property:Value")->Value == L"3");
	Draft("Value", L"4");
	Probe.RebindAtFinalRead = true;
	unsigned CancelReads = 0;
	const auto ErrorsBeforeCancel = BoundErrors;
	Probe.GetterAction = [&]
	{
		++CancelReads;
		Grid.CancelEdit();
	};
	CHECK(!Grid.AcceptEdit() && CancelReads == 1 && !Grid.HasPendingEdit() && Grid.GetError().empty());
	CHECK(Probe.Value == 3 && Probe.Publications == 1 && Probe.Completions == 1 && BoundErrors == ErrorsBeforeCancel);
	Draft("Value", L"4");
	Probe.RebindAtFinalRead = true;
	unsigned FinalReads = 0;
	Probe.GetterAction = [&]
	{
		++FinalReads;
		Grid.SetTarget(TComponentRef<TComponent>(Outsider));
	};
	CHECK(!Grid.AcceptEdit() && FinalReads == 1 && Grid.GetTarget().Get() == &Outsider);
	CHECK(Probe.Value == 3 && Probe.Publications == 1 && Probe.Completions == 1 && BoundAccepted == ProbeAccepted);
	Probe.RebindAtFinalRead = false;
	std::printf(
		"BOUND_GRID_FAILURE getter=original preparer=original published_complete=original model_preserved=1 rows_retired=1 explicit_recovery=1 final_getter_rebind=not_published\n");
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Grid.Clear();
			  }) &&
		Throws<std::logic_error>(
			[&]
			{
				Grid.SetRows(GridRows(2));
			}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Grid.SetTarget(TComponentRef<TComponent>(Grid));
		}));
	CHECK(Grid.GetTarget().Get() == &Outsider);
	auto& Peer = F.Form->Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(F.Form->GetContext(), {}, GetBuiltinFormComponents())));
	Peer.SetPropertySort(TPropertySort::Unsorted);
	Peer.SetTarget(TComponentRef<TComponent>(Grid));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Grid.SetTarget(TComponentRef<TComponent>(Peer));
		}));
	Peer.SetTarget({});
	Grid.SetTarget(TComponentRef<TComponent>(*F.Form));
	CHECK(Grid.GetTarget().Get() == F.Form.get() && Grid.FindRow("property:DefaultButton"));
	std::vector<TComponentPtr<TPropertyGrid>> Chain;
	TComponentRef<TComponent> Tail(*F.Form);
	for (unsigned I = 0; I < 32; ++I)
	{
		auto Next = MakeComponent<TPropertyGrid>(TConstructionContext(F.Form->GetContext(), {}, GetBuiltinFormComponents()));
		Next->SetPropertySort(TPropertySort::Unsorted);
		Next->SetTarget(Tail);
		CHECK(!Next->HandleAllocated() && Next->GetRowCount() == 0);
		Tail = TComponentRef<TComponent>(*Next);
		Chain.push_back(std::move(Next));
	}
	Grid.SetTarget(TComponentRef<TComponent>(*Chain[30]));
	CHECK(Grid.GetTarget().Get() == Chain[30].get());
	CHECK(Throws<std::out_of_range>(
			  [&]
			  {
				  Grid.SetTarget(Tail);
			  }) &&
		Grid.GetTarget().Get() == Chain[30].get());
	TUiContext OtherUi;
	auto OtherContext = MakeComponent<TComponent>(TConstructionContext(OtherUi));
	auto OtherMode = MakeComponent<TComponent>(TConstructionContext(F.Form->GetContext(), TConstructionMode::Design()));
	TLoadCoordinator Loading(F.Form->GetContext());
	auto Pending = MakeComponent<TComponent>(Loading.GetConstructionContext());
	for (auto Ref : { TComponentRef<TComponent>(*OtherContext), TComponentRef<TComponent>(*OtherMode), TComponentRef<TComponent>(*Pending) })
		CHECK(Throws<std::invalid_argument>(
				  [&]
				  {
					  Grid.SetTarget(Ref);
				  }) &&
			Grid.GetTarget().Get() == Chain[30].get());
	auto Expiring = MakeComponent<TTextEdit>(TConstructionContext(F.Form->GetContext()));
	Peer.SetTarget(TComponentRef<TComponent>(*Expiring));
	Grid.SetTarget(TComponentRef<TComponent>(*Expiring));
	Draft("Caption", L"Expired draft");
	const auto ExpiryErrors = BoundErrors;
	const auto Expired = Grid.GetTarget();
	Expiring.reset();
	CHECK(!Grid.SelectRow("property:Geometry.width") && Grid.GetRowCount() == 0 && !Grid.HasPendingEdit() && BoundErrors == ExpiryErrors + 1);
	CHECK(
		Grid.GetTarget().GetIdentity() == Expired.GetIdentity() && !Grid.GetTarget() && Grid.GetError().find(L"expired") != std::wstring_view::npos);
	Grid.SetTarget(TComponentRef<TComponent>(Peer));
	const auto* ExpiredRow = Grid.FindRow("property:Target");
	CHECK(ExpiredRow && ExpiredRow->Value == L"(expired)" && ExpiredRow->UnlistedReference);
	const auto ReferenceChoices = Grid.ResolveChoices("property:Target");
	CHECK(Grid.SelectRow("property:Target") && Grid.BeginEdit());
	const auto None = std::find_if(ReferenceChoices.begin(), ReferenceChoices.end(),
		[](const auto& C)
		{
			return C.Token.empty();
		});
	CHECK(None != ReferenceChoices.end());
	auto& ReferenceEditor = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	ReferenceEditor.SetSelectedIndex(static_cast<std::size_t>(None - ReferenceChoices.begin()));
	CHECK(Grid.AcceptEdit() && !Peer.GetTarget().GetIdentity());
	Grid.SetTarget({});
	CHECK(!Grid.GetTarget() && Grid.GetRowCount() == 0);
	Grid.SetRows(GridRows(2));
	CHECK(!F.App.GetLastException());
	std::printf(
		"BOUND_GRID_TARGET leaf=1 own_form=1 cross_root_peer=1 self_cycle=refused mutual_cycle=refused links32=accepted links33=refused context_mode_loading=refused app_rows=separate\n");
	Grid.SetTarget(TComponentRef<TComponent>(Probe));
	Draft("Value", L"9");
	Probe.ThrowPrepare = true;
	SendMessageW(Grid.GetEditControl()->GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	const auto NativeError = F.App.GetLastException();
	bool OriginalNative = false;
	try
	{
		if (NativeError)
			std::rethrow_exception(NativeError);
	}
	catch (const std::invalid_argument& Error)
	{
		OriginalNative = std::string_view(Error.what()) == "bound preparer";
	}
	CHECK(OriginalNative && Probe.Value == 3 && Grid.HasPendingEdit());
	F.Lease.ExpectReported(NativeError);
	Probe.ThrowPrepare = false;
	Grid.CancelEdit();
	std::puts("BOUND_GRID_NATIVE_FAILURE original_application_exception=1 published=0");
}

void GridFoundation()
{
	GridIntrinsicModes();
	GridThreeRoots();
	GridValidationAndDispatch();
}

class TApplicationPropertyGrid final : public TPropertyGrid
{
public:
	explicit TApplicationPropertyGrid(TConstructionKey Key)
		: TPropertyGrid(Key)
	{
		ImageOptions.SourceSize = { 16, 16 };
	}

	TImageListDialogOptions ImageOptions;
	unsigned Requests = 0, Commits = 0;
	bool Refuse = false, ThrowAcceptance = false;
	std::function<TPropertyDialogResult(const TPropertyDialogRequest&)> DialogEditor;
	std::function<std::optional<std::wstring>(TPropertyGridPath, std::wstring_view)> PathEditor;

	std::optional<std::wstring> EditPath(TPropertyGridPath Kind, std::wstring_view, std::wstring_view Draft) override
	{
		return PathEditor(Kind, Draft);
	}

protected:
	TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit) override
	{
		if (ThrowAcceptance)
			throw std::runtime_error("Application validation failed");
		if (Refuse)
			return { false, L"Application refused candidate" };
		const auto Result = TPropertyGrid::AcceptValue(Edit);
		if (Result.Accepted)
			++Commits;
		return Result;
	}

	TPropertyDialogResult EditDialog(const TPropertyDialogRequest& Request) override
	{
		++Requests;
		const auto& Value = FindRow(Request.Key)->DialogValue;
		if (DialogEditor)
			return DialogEditor(Request);
		if (GetTarget().GetIdentity())
			return TPropertyGrid::EditDialog(Request);
		auto Pinned = Request;
		if (std::holds_alternative<TImageListEditValue>(Value) || std::holds_alternative<std::int64_t>(Value))
		{
			Pinned.ImageOptions = ImageOptions;
			Pinned.ImageOptions->Mode = std::holds_alternative<std::int64_t>(Value) ? TImageListDialogMode::Choose : TImageListDialogMode::Edit;
			if (Request.DialogValue && std::holds_alternative<std::int64_t>(Value))
				Pinned.ImageOptions->SelectedIndex = std::get<std::int64_t>(Value);
		}
		return TPropertyGrid::EditDialog(Pinned);
	}
};

unsigned GridDialogOpened = 0;

class TLockedImagePresentation final : public TMetadataPropertyProvider
{
	TMetadataEditorContext DoPrepare(const TMetadataPresentationSource& Source, const TPropertyDescriptor& Property) const override
	{
		TMetadataEditorContext Context;
		Context.Editor = TPropertyEditorKind::Dialog;
		TImageListDialogOptions Options;
		Options.SourceSize = { 16, 16 };
		Options.DisplaySize = { 16, 16 };
		Options.Depth = TImageColorDepth::Color32;
		Options.ProfileEditable = false;
		Options.Images = std::get<TImageCollection>(Source.Read(Property.GetName()));
		Context.DialogValue = TImageListEditValue(Options.SourceSize, Options.DisplaySize, Options.Depth, Options.Images);
		Context.ImageOptions = std::move(Options);
		return Context;
	}

	TMetadataPatchResult DoConvert(const TPropertyDescriptor& Property, const TPropertyDialogValue& Value) const override
	{
		return { { { std::string(Property.GetName()), std::get<TImageListEditValue>(Value).Images } }, {} };
	}
};

class TLockedPictures final : public TComponent
{
public:
	explicit TLockedPictures(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	TImageCollection Pictures;
	unsigned Publications = 0;

	TImageCollection Read() const
	{
		return Pictures;
	}

	void Write(TImageCollection Value)
	{
		CheckMutable();
		Pictures = std::move(Value);
	}

	struct TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TLockedPictures> Self;
		TImageCollection Before, After;

		TWrite(TLockedPictures& C, TImageCollection Value)
			: Self(C)
			, Before(C.Pictures)
			, After(std::move(Value))
		{
		}

		bool IsCurrent() const override
		{
			return Self && Self.Get()->Pictures == Before;
		}

		void Publish() noexcept override
		{
			Self.Get()->Pictures = After;
			++Self.Get()->Publications;
		}

		void Complete() override
		{
		}
	};

	using TIdentityClass = TLockedPictures;

	static const Dcl::TClassIdentity& StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TLockedPictures", &TComponent::StaticIdentity());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			const std::array Properties{ MakeProperty<TLockedPictures, TImageCollection, &TLockedPictures::Read, &TLockedPictures::Write>(
				"Pictures", nullptr, TPropertyRole::PersistentValue, nullptr, {}, {},
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite>(dynamic_cast<TLockedPictures&>(C), std::get<TImageCollection>(V[0]));
				}).WithPresentation(std::make_shared<TLockedImagePresentation>()) };
			return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				Dcl::TClassConstruction::Abstract, std::vector<TPropertyAssignment>{ { "Pictures", TImageCollection{} } });
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

void GridChoiceTextFits(TColorMode Mode)
{
	TFixture F;
	const auto Previous = F.App.GetColorMode();
	F.App.SetColorMode(Mode);
	F.Form->SetGeometry(TFormGeometry{ { 30, 30 }, { 580, 400 } });
	auto& Grid = F.Add<TPropertyGrid>();
	auto& Outside = F.Add<TButton>();
	Outside.SetGeometry(TChildGeometry{ { 15, 285 }, 120, 25 });
	TPropertyGridRow Row;
	Row.Key = "choice";
	Row.Name = L"Choice";
	Row.Editor = TPropertyEditorKind::Choice;
	Row.Value = L"\u00C5ngstr\u00F6m gy";
	Row.Choices = { { Row.Value, Row.Value }, { L"Other", L"Other" } };
	Grid.SetRows(std::array{ Row });
	F.Realize();
	CHECK(Grid.SelectRow(Row.Key));
	const auto OriginalHeight = Grid.GetRowHeightPixels();
	CHECK(Grid.BeginEdit() && Grid.GetRowHeightPixels() == OriginalHeight);
	auto& Choice = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	const auto Editor = Choice.GetHandle();
	const auto CheckEditor = [&]
	{
		RECT Bounds{};
		CHECK(GetWindowRect(Editor, &Bounds));
		MapWindowPoints(nullptr, Grid.GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
		const auto Cell = Grid.GetRowRect(Row.Key).value();
		CHECK(Bounds.top == Cell.Top + 1 && Bounds.bottom == Cell.Top + Cell.Height);
		const auto Dpi = GetDpiForWindow(Editor);
		RECT Field{};
		CHECK(GetClientRect(Editor, &Field) && !GetWindow(Editor, GW_CHILD));
		CHECK(Field.right == Bounds.right - Bounds.left - GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi));
		TImageBitmap Image(Field.right, Field.bottom), Expected(Field.right, Field.bottom + 16);
		NativeSendMessage(Editor, EM_SETSEL, 0, 0);
		NativeSendMessage(Editor, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
		SelectObject(Expected.Dc, reinterpret_cast<HFONT>(NativeSendMessage(Editor, WM_GETFONT, 0, 0)));
		TEXTMETRICW Metrics{};
		CHECK(GetTextMetricsW(Expected.Dc, &Metrics));
		CHECK(Cell.Height == Metrics.tmHeight + MulDiv(4, Dpi, 96));
		RECT Text{ 0, 0, Expected.Width, Expected.Height };
		FillRect(Expected.Dc, &Text, GetSysColorBrush(COLOR_WINDOW));
		SetTextColor(Expected.Dc, GetSysColor(COLOR_WINDOWTEXT));
		SetBkMode(Expected.Dc, TRANSPARENT);
		DrawTextW(Expected.Dc, Row.Value.c_str(), -1, &Text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
		GdiFlush();
		const auto InkSize = [](const TImageBitmap& Bitmap)
		{
			RECT Ink{ Bitmap.Width, Bitmap.Height, 0, 0 };
			for (int Y = 0; Y < Bitmap.Height; ++Y)
			{
				const auto* Line = Bitmap.Pixels + Bitmap.Width * Y;
				for (int X = 0; X < Bitmap.Width; ++X)
				{
					if ((Line[X] ^ Line[Bitmap.Width - 1]) & 0xFFFFFF)
					{
						Ink.left = std::min<LONG>(Ink.left, X);
						Ink.right = std::max<LONG>(Ink.right, X + 1);
						Ink.top = std::min<LONG>(Ink.top, Y);
						Ink.bottom = std::max<LONG>(Ink.bottom, Y + 1);
					}
				}
			}
			return std::pair{ Ink.right - Ink.left, Ink.bottom - Ink.top };
		};
		const auto Ink = InkSize(Image);
		CHECK(Ink.first > 0 && Ink.second > 0 && Ink == InkSize(Expected));
	};
	CheckEditor();
	Grid.SetFont(TExplicitFont{ L"Segoe UI", 14 * 64, 400 });
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 240 });
	CheckEditor();
	F.Form->Show();
	SetActiveWindow(F.Form->GetHandle());
	SetFocus(Editor);
	RECT FieldBounds{};
	CHECK(GetWindowRect(Editor, &FieldBounds));
	POINT Arrow{ FieldBounds.right - 4, (FieldBounds.top + FieldBounds.bottom) / 2 };
	const auto ButtonPoint = MAKELPARAM(Arrow.x, Arrow.y);
	CHECK(NativeSendMessage(Editor, WM_NCHITTEST, 0, ButtonPoint) == HTBORDER);
	CHECK(ScreenToClient(Editor, &Arrow));
	const auto CapturedPoint = MAKELPARAM(Arrow.x, Arrow.y);
	NativeSendMessage(Editor, WM_NCLBUTTONDOWN, HTBORDER, ButtonPoint);
	CHECK(Choice.GetDroppedDown() && GetCapture() == Editor);
	NativeSendMessage(Editor, WM_LBUTTONUP, 0, CapturedPoint);
	CHECK(Choice.GetDroppedDown() && GetCapture() == Editor && Choice.GetCurrentIndex() == 0);
	NativeSendMessage(Editor, WM_LBUTTONDOWN, MK_LBUTTON, CapturedPoint);
	CHECK(!Choice.GetDroppedDown() && !GetCapture() && Grid.HasPendingEdit());
	NativeSendMessage(Editor, WM_KEYDOWN, VK_F4, 0);
	CHECK(Choice.GetDroppedDown());
	NativeSendMessage(Editor, WM_KEYDOWN, VK_DOWN, 0);
	CHECK(Grid.HasPendingEdit() && Choice.GetCurrentIndex() == 1 && Grid.FindRow(Row.Key)->Value == Row.Value);
	NativeSendMessage(Editor, WM_KEYDOWN, VK_RETURN, 0);
	CHECK(!Grid.HasPendingEdit() && Grid.FindRow(Row.Key)->Value == L"Other");
	CHECK(Grid.BeginEdit());
	const auto Reopened = Grid.GetEditControl()->GetHandle();
	TScopedKeyboardState Alt;
	auto Keys = ReadKeyboardTable();
	Keys[VK_MENU] = Keys[VK_LMENU] = 0x80;
	Alt.Set(Keys);
	NativeSendMessage(Reopened, WM_SYSKEYDOWN, VK_DOWN, 1u << 29);
	Alt.Restore();
	CHECK(Choice.GetDroppedDown());
	NativeSendMessage(Reopened, WM_KEYDOWN, VK_UP, 0);
	NativeSendMessage(Reopened, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Grid.HasPendingEdit() && Grid.FindRow(Row.Key)->Value == L"Other");
	CHECK(Grid.BeginEdit());
	NativeSendMessage(Editor, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(2, 2));
	CHECK(Choice.GetCurrentIndex() == 0);
	NativeSendMessage(Editor, WM_CHAR, L'o', 0);
	CHECK(Choice.GetCurrentIndex() == 1);
	const auto OwnerWindow = F.Form->GetHandle();
	const auto Open = [&]
	{
		NativeSendMessage(Editor, WM_KEYDOWN, VK_F4, 0);
		CHECK(Choice.GetDroppedDown() && GetFocus() == Editor && GetCapture() == Editor);
		CHECK(NativeSendMessage(Editor, WM_GETDLGCODE, VK_RETURN, 0) & DLGC_WANTALLKEYS);
	};
	Open();
	NativeSendMessage(Editor, WM_KEYDOWN, VK_F4, 0);
	CHECK(!Choice.GetDroppedDown() && !GetCapture());
	Open();
	NativeSendMessage(Editor, WM_CANCELMODE, 0, 0);
	CHECK(!Choice.GetDroppedDown());
	Open();
	SetFocus(Outside.GetHandle());
	CHECK(!Choice.GetDroppedDown() && GetFocus() == Outside.GetHandle());
	SetFocus(Editor);
	Open();
	RECT Window{};
	GetWindowRect(OwnerWindow, &Window);
	SetWindowPos(OwnerWindow, nullptr, Window.left + 1, Window.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	CHECK(Choice.GetDroppedDown() && GetCapture() == Editor);
	NativeSendMessage(Editor, WM_KEYDOWN, VK_PRIOR, 0);
	CHECK(Choice.GetCurrentIndex() == 0);
	POINT OtherButton{ 4, 4 };
	MapWindowPoints(Outside.GetHandle(), Editor, &OtherButton, 1);
	NativeSendMessage(GetCapture(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(OtherButton.x, OtherButton.y));
	CHECK(!Choice.GetDroppedDown() && !GetCapture() && Choice.GetCurrentIndex() == 1 && Grid.FindRow(Row.Key)->Value == L"Other");
	Open();
	NativeSendMessage(Editor, WM_KEYDOWN, VK_HOME, 0);
	NativeSendMessage(Editor, WM_KEYDOWN, VK_NEXT, 0);
	CHECK(Choice.GetCurrentIndex() == 1);
	NativeSendMessage(Editor, WM_KEYDOWN, VK_UP, 0);
	CHECK(Choice.GetCurrentIndex() == 0);
	auto OtherForm = MakeComponent<TForm>(TConstructionContext(F.Form->GetContext()));
	OtherForm->Show();
	SetActiveWindow(OtherForm->GetHandle());
	MSG FocusCheck{};
	while (PeekMessageW(&FocusCheck, Grid.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE))
		DispatchMessageW(&FocusCheck);
	CHECK(GetActiveWindow() == OtherForm->GetHandle() && !Choice.GetDroppedDown() && !GetCapture() && Grid.FindRow(Row.Key)->Value == L"Other");
	SetActiveWindow(OwnerWindow);
	if (!Grid.HasPendingEdit())
		CHECK(Grid.BeginEdit());
	Open();
	const HWND List = Choice.GetPopupList()->GetHandle();
	RECT First{};
	CHECK(NativeSendMessage(List, LB_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&First)) != LB_ERR);
	POINT Item{ First.left + 2, (First.top + First.bottom) / 2 };
	MapWindowPoints(List, Editor, &Item, 1);
	NativeSendMessage(GetCapture(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Item.x, Item.y));
	CHECK(!Choice.GetDroppedDown() && !Grid.HasPendingEdit() && Grid.FindRow(Row.Key)->Value == Row.Value);
	F.App.SetColorMode(Previous);
}

void PropertyNameFilter()
{
	TFixture F;
	auto& Grid = F.Form->Adopt(MakeComponent<TApplicationPropertyGrid>(TConstructionContext(F.Form->GetContext(), {}, GetBuiltinFormComponents())));
	Grid.SetParent(F.Form.get());
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 240 });
	Grid.SetPropertySort(TPropertySort::Unsorted);
	auto Rows = GridRows(4);
	Rows[0].Name = L"Geometry";
	Rows[0].Editor = TPropertyEditorKind::Parent;
	Rows[1].Name = L"Width";
	Rows[1].Parent = Rows[0].Key;
	Rows[2].Name = L"Maximum width";
	Rows[2].Parent = Rows[0].Key;
	Rows[3].Name = L"Caption";
	Grid.SetRows(Rows);
	F.Realize();
	using A = Detail::TPropertyGridAccessibilityAccess;
	const auto Members = A::Members(Grid);
	CHECK(Grid.SetExpanded("row0", false) && Grid.SelectRow("row3"));
	CHECK(Grid.SetPropertyNameFilter(L"WID !max, caption"));
	CHECK(Grid.GetRowCount() == 4 && Grid.GetRowRect("row0") && Grid.GetRowRect("row1") && !Grid.GetRowRect("row2") && Grid.GetRowRect("row3"));
	CHECK(!Grid.SelectRow("row2") && Grid.GetSelectedKey() == "row3" && A::Members(Grid) == Members);
	CHECK(Grid.SetPropertyNameFilter(L"MAX width") && Grid.GetSelectedKey() == "row2");
	CHECK(Grid.SetPropertyNameFilter(L"nothing") && A::Visible(Grid).empty() && Grid.GetSelectedKey().empty());
	CHECK(Grid.SetPropertyNameFilter(L"") && !Grid.FindRow("row0")->Expanded && !Grid.GetRowRect("row1") && Grid.GetSelectedKey() == "row3");
	CHECK(Grid.BeginEdit());
	auto* Editor = Grid.GetEditControl();
	NativeSendMessage(Editor->GetHandle(), WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"draft"));
	CHECK(Grid.SetPropertyNameFilter(L"capt") && Grid.GetEditControl() == Editor);
	Grid.Refuse = true;
	CHECK(!Grid.SetPropertyNameFilter(L"width") && Grid.GetPropertyNameFilter() == L"capt" && Grid.GetEditControl() == Editor);
	Grid.Refuse = false;
	CHECK(Grid.SetPropertyNameFilter(L"width") && Grid.Commits == 1 && Grid.FindRow("row3")->Value == L"draft");
	Grid.SetRows(Rows);
	CHECK(!Grid.GetRowRect("row3") && Grid.GetRowRect("row1"));
	CHECK(Grid.SetPropertyNameFilter(L"") && Grid.GetSelectedKey() == "row3" && !Grid.FindRow("row0")->Expanded);
	Grid.Clear();
	auto& Button = F.Form->Create<TButton>();
	Grid.SetTarget(TComponentRef<TComponent>(Button));
	CHECK(Grid.SetPropertyNameFilter(L"caption") && Grid.GetRowRect("property:Caption") && !Grid.GetRowRect("property:Name"));
	Grid.RefreshView();
	CHECK(Grid.GetRowRect("property:Caption") && !Grid.GetRowRect("property:Name"));
	CHECK(Grid.SetPropertyNameFilter(L"") && Grid.GetRowRect("property:Name"));
}

void GridRowChevrons()
{
	TFixture F;
	const auto Previous = F.App.GetColorMode();
	auto& Grid = F.Add<TApplicationPropertyGrid>();
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 240 });
	auto Rows = GridRows(2);
	Rows[0].Editor = TPropertyEditorKind::Parent;
	Rows[1].Parent = "row0";
	Grid.SetRows(Rows);
	F.Realize();
	const auto W = Grid.GetHandle();
	RECT Client{};
	CHECK(GetClientRect(W, &Client));
	const int Gutter = MulDiv(21, Grid.GetWindowDpi()->GetValue(), 96);
	TImageBitmap Shot(Client.right, Client.bottom);
	for (const auto Mode : { TColorMode::Light, TColorMode::Dark, TColorMode::Light })
	{
		F.App.SetColorMode(Mode);
		const auto Paint = [&](std::string_view Key)
		{
			NativeSendMessage(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT);
			const auto R = Grid.GetRowRect(Key).value();
			const int Background = GetGValue(GetPixel(Shot.Dc, 0, R.Top + R.Height / 2));
			std::vector<COLORREF> Pixels;
			int Ink = 0;
			for (int Y = R.Top + 1; Y < R.Top + R.Height; ++Y)
				for (int X = 1; X < Gutter - 1; ++X)
				{
					const auto Pixel = GetPixel(Shot.Dc, X, Y);
					Pixels.push_back(Pixel);
					const int Contrast = int(GetGValue(Pixel)) - Background;
					if ((Mode == TColorMode::Dark ? Contrast : -Contrast) > 40)
						++Ink;
				}
			CHECK(Ink >= 4);
			return Pixels;
		};
		for (const auto* Key : { "category:Misc", "row0" })
		{
			CHECK(Grid.SetExpanded(Key, false));
			const auto Closed = Paint(Key);
			CHECK(Grid.SetExpanded(Key, true));
			const auto Open = Paint(Key);
			CHECK(Closed != Open);
			const auto R = Grid.GetRowRect(Key).value();
			NativeSendMessage(W, WM_MOUSEMOVE, 0, MAKELPARAM(Gutter / 2, R.Top + R.Height / 2));
			Paint(Key);
			NativeSendMessage(W, WM_MOUSELEAVE, 0, 0);
			CHECK(Paint(Key) == Open);
		}
	}
	F.App.SetColorMode(Previous);
}

void GridRowImages(TColorMode Mode)
{
	TFixture F;
	const auto Previous = F.App.GetColorMode();
	F.App.SetColorMode(Mode);
	auto& Grid = F.Form->Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(F.Form->GetContext(), {}, GetBuiltinFormComponents())));
	Grid.SetParent(F.Form.get());
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 240 });
	auto& Images = F.Form->Create<TImageList>();
	Images.SetImages(ImageFixture::NativeCollection());
	auto Rows = GridRows(2);
	Rows[0].Name = L"Alpha";
	Rows[1].Name = L"Beta";
	Rows[0].ImageIndex = 5;
	Rows[1].CategoryImageIndex = 5;
	Rows[0].ReadOnly = Rows[0].Mixed = true;
	Grid.SetRows(Rows);
	F.Realize();
	CHECK(Grid.SelectRow("row1"));
	const auto W = Grid.GetHandle();
	RECT Client{};
	CHECK(GetClientRect(W, &Client));
	TImageBitmap Before(Client.right, Client.bottom), After(Client.right, Client.bottom);
	const auto Paint = [&](TImageBitmap& Bitmap)
	{
		NativeSendMessage(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Bitmap.Dc), PRF_CLIENT);
		GdiFlush();
	};
	Paint(Before);
	Grid.SetImages(TComponentRef<TImageList>(Images));
	Paint(After);
	const auto Dpi = Grid.GetWindowDpi().value();
	const auto Native = Images.AcquireNativeView(Dpi);
	const auto Size = Native.GetPixelSize();
	TImageBitmap Expected(Size.Width, Size.Height);
	CHECK(ImageList_Draw(Native.GetHandle(), 5, Expected.Dc, 0, 0, ILD_TRANSPARENT));
	const auto Left = MulDiv(21, Dpi.GetValue(), 96) + MulDiv(3, Dpi.GetValue(), 96);
	for (const auto* Key : { "category:Misc", "row0" })
	{
		const auto R = Grid.GetRowRect(Key).value();
		const auto Top = (2 * R.Top + 1 + R.Height - Size.Height) / 2;
		CHECK(Grid.FindRow(Key)->ImageIndex == 5);
		CHECK(GetPixel(After.Dc, Left + Size.Width / 2, Top + Size.Height / 2) == GetPixel(Expected.Dc, Size.Width / 2, Size.Height / 2));
		CHECK(GetPixel(Before.Dc, Left + Size.Width / 2, Top + Size.Height / 2) != GetPixel(After.Dc, Left + Size.Width / 2, Top + Size.Height / 2));
	}
	const auto Plain = Grid.GetRowRect("row1").value();
	const int Shift = Size.Width + MulDiv(3, Dpi.GetValue(), 96);
	bool Ink = false;
	for (int Y = Plain.Top + 1; Y < Plain.Top + Plain.Height; ++Y)
	{
		const auto Fill = GetPixel(After.Dc, Left, Y);
		for (int X = 0; X < Shift; ++X)
			CHECK(GetPixel(After.Dc, Left + X, Y) == Fill);
		for (int X = 0; X < Size.Width * 2; ++X)
		{
			const auto Pixel = GetPixel(Before.Dc, Left + X, Y);
			Ink |= Pixel != Fill;
			CHECK(Pixel == GetPixel(After.Dc, Left + Shift + X, Y));
		}
	}
	CHECK(Ink);
	Grid.SetPropertySort(TPropertySort::Alphabetical);
	CHECK(Grid.SetPropertyNameFilter(L"Alpha") && Grid.GetSelectedKey() == "row0" && Grid.FindRow("row0")->ImageIndex == 5);
	Grid.SetPropertySort(TPropertySort::Categorized);
	CHECK(Grid.FindRow("category:Misc")->ImageIndex == 5);
	CHECK(Grid.SetPropertyNameFilter(L""));
	Grid.Clear();
	unsigned Requests = 0, Categories = 0;
	Grid.GetOnGetRowImage().BindRuntime(*F.Form,
		[&](TComponent&, TPropertyGridRowImage& Request)
		{
			++Requests;
			if (Request.Key.starts_with("category:"))
			{
				++Categories;
				CHECK(Request.PropertyName.empty() && !Request.Category.empty());
				Request.ImageIndex = 1;
			}
			else if (Request.PropertyName == "Caption")
				Request.ImageIndex = 5;
		});
	Grid.SetTarget(TComponentRef<TComponent>(*F.Form));
	CHECK(Categories && Requests == Grid.GetRowCount() && Grid.FindRow("property:Caption")->ImageIndex == 5);
	const auto Prepared = Requests;
	Paint(Before);
	Paint(After);
	CHECK(Requests == Prepared);
	Grid.SetTarget({});
	F.App.SetColorMode(Previous);
}

void SuppliedGridRows()
{
	TFixture F;
	auto& Grid = F.Add<TApplicationPropertyGrid>();
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 360, 240 });
	auto Rows = GridRows(5);
	auto& File = Rows[0];
	File.Name = L"Report";
	File.Path = TPropertyGridPath::File;
	auto& Folder = Rows[1];
	Folder.Name = L"Folder";
	Folder.Path = TPropertyGridPath::Folder;
	auto& Date = Rows[2];
	Date.Name = L"Date";
	Date.Editor = TPropertyEditorKind::Dialog;
	Date.DialogValue = TCivilPropertyValue{ TCivilDate{ 2028, 2, 28 } };
	auto& Color = Rows[3];
	Color.Name = L"Color";
	Color.Editor = TPropertyEditorKind::Dialog;
	Color.DialogValue = TColorValue{ TRgbColor{ 2, 3, 4 } };
	Color.Preview = TPropertyPreview::Color;
	Color.PreviewColor = std::get<TColorValue>(Color.DialogValue);
	Color.ChoiceToken = L"old";
	Color.Choices = { { L"Old", L"old" } };
	Color.ChoicePreviews = { { Color.PreviewColor, {} } };
	Rows[4].Editor = TPropertyEditorKind::Parent;
	Folder.Parent = Rows[4].Key;
	Grid.SetRows(Rows);
	F.Realize();
	const auto Copy = Grid.GetRows();
	CHECK(Copy.size() == Rows.size() && Copy.front().Parent.empty() && Copy.front().Category.empty() && Copy[1].Parent == Rows[4].Key);
	Grid.SetRows(Copy);
	Grid.SetPropertySort(TPropertySort::Alphabetical);
	Grid.SetPropertySort(TPropertySort::Categorized);
	CHECK(Grid.SelectRow(File.Key) && Grid.BeginEdit());
	const auto Editor = Grid.GetEditControl()->GetHandle();
	const auto Members = Detail::TPropertyGridAccessibilityAccess::Members(Grid);
	SetWindowTextW(Editor, L"draft.txt");
	Folder.ReadOnly = true;
	Grid.UpdateRow(Folder);
	CHECK(Grid.GetEditControl()->GetHandle() == Editor && Grid.FindRow(Folder.Key)->ReadOnly &&
		Members == Detail::TPropertyGridAccessibilityAccess::Members(Grid));
	CHECK(Grid.AcceptEdit() && Grid.GetRows()[0].Value == L"draft.txt");
	Folder.ReadOnly = false;
	Grid.UpdateRow(Folder);
	Grid.PathEditor = [&](TPropertyGridPath Kind, std::wstring_view Draft) -> std::optional<std::wstring>
	{
		CHECK(Kind == TPropertyGridPath::File && Draft == L"draft.txt");
		return L"chosen.txt";
	};
	NativeSendMessage(Grid.GetHandle(), WM_KEYDOWN, VK_F4, 1);
	CHECK(!Grid.HasPendingEdit() && Grid.FindRow(File.Key)->Value == L"chosen.txt");
	CHECK(Grid.SelectRow(Folder.Key) && Grid.BeginEdit());
	SetWindowTextW(Grid.GetEditControl()->GetHandle(), L"unchanged");
	Grid.PathEditor = [&](TPropertyGridPath Kind, std::wstring_view Draft) -> std::optional<std::wstring>
	{
		CHECK(Kind == TPropertyGridPath::Folder && Draft == L"unchanged");
		return {};
	};
	NativeSendMessage(GetDlgItem(Grid.GetHandle(), 0xF03), BM_CLICK, 0, 0);
	CHECK(Grid.HasPendingEdit() && Grid.AcceptEdit() && Grid.GetRows()[1].Value == L"unchanged");
	using C = Detail::TCivilDialogAccess;
	const auto Visibility = C::Visibility();
	TCivilModalActorScope Guard;
	C::Visibility(SW_HIDE);
	static thread_local TApplication* App;
	App = &F.App;
	C::Opened(+[](TCivilDialog& Dialog)
		{
			TModalCompletion Completion(Dialog);
			CHECK(!C::Time(Dialog).GetVisible());
			const HWND Text = C::Text(Dialog).GetHandle();
			SetFocus(Text);
			CHECK(GetFocus() == Text);
			NativeSendMessage(Text, EM_SETSEL, 0, -1);
			NativeSendMessage(Text, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"2028-02-29"));
			CHECK(C::Text(Dialog).IsEditModified() && C::Ok(Dialog).GetEnabled());
			CHECK(PostMessageW(Text, WM_KEYDOWN, VK_RETURN, 1));
			App->ProcessMessages();
		});
	CHECK(Grid.SelectRow(Date.Key) && Grid.BeginEdit());
	App = nullptr;
	C::Opened(nullptr);
	C::Visibility(Visibility);
	CHECK((std::get<TCivilPropertyValue>(Grid.GetRows()[2].DialogValue) == TCivilPropertyValue{ TCivilDate{ 2028, 2, 29 } }));
	Date.CivilLimits = TCivilEditorLimits{ TCivilEditorRole::Date, { 2028, 2, 1 }, { 2028, 2, 28 } };
	Grid.UpdateRow(Date);
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request)
	{
		CHECK(Request.CivilLimits == Date.CivilLimits);
		return TPropertyDialogResult{};
	};
	CHECK(Grid.BeginEdit());
	const TColorValue New = TRgbColor{ 33, 88, 100 };
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request)
	{
		CHECK(Request.TryAccept(New).Accepted);
		return TPropertyDialogResult{ TModalResult::Accepted, New };
	};
	CHECK(Grid.SelectRow(Color.Key) && Grid.BeginEdit());
	CHECK(Grid.FindRow(Color.Key)->PreviewColor == New && Grid.GetRows()[3].PreviewColor == New && Grid.FindRow(Color.Key)->ChoiceToken.empty());
	CHECK(Grid.SetPropertyNameFilter(L"Report"));
	auto Updated = Grid.GetRows()[1];
	Updated.Value = L"new folder";
	Grid.UpdateRow(Updated);
	CHECK(Grid.GetRows()[1].Value == L"new folder" && !Grid.GetRowRect(Updated.Key));
	CHECK(Grid.SetPropertyNameFilter(L""));
	CHECK(Grid.FindRow(Updated.Key)->Value == L"new folder");
}

void GridApplicationEditors()
{
	PropertyNameFilter();
	OnPrivateDesktop(
		[]
		{
			SuppliedGridRows();
			GridRowChevrons();
			GridRowImages(TColorMode::Light);
			GridRowImages(TColorMode::Dark);
			GridChoiceTextFits(TColorMode::Light);
			GridChoiceTextFits(TColorMode::Dark);
			return 0;
		});
	TFixture F;
	const auto Components =
		CreateFullFormComponentSet(std::array{ MakeFormComponentRegistration<TLockedPictures>("TLockedPictures", "test.hpp", nullptr) });
	auto& Grid = F.Form->Adopt(MakeComponent<TApplicationPropertyGrid>(TConstructionContext(F.Form->GetContext(), {}, Components)));
	Grid.SetParent(F.Form.get());
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 240 });
	Grid.SetPropertySort(TPropertySort::Unsorted);
	F.Realize();
	unsigned Accepted = 0, Errors = 0;
	auto TargetOwner = MakeComponent<TForm>(TConstructionContext(F.Form->GetContext()));
	TargetOwner->Visible = false;
	auto& BoundList = TargetOwner->Create<TListView>();
	auto& BoundImages = TargetOwner->Create<TImageList>();
	auto& BoundActions = TargetOwner->Create<TActionList>();
	BoundActions.SetImages(TComponentRef<TImageList>(BoundImages));
	auto& BoundAction = BoundActions.Add();
	auto& BoundStatus = TargetOwner->Create<TStatusBar>();
	auto& BoundFile = TargetOwner->Create<TFileSaveDialog>();
	Grid.GetOnAccepted().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Accepted;
		});
	Grid.GetOnError().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Errors;
		});
	Detail::TStringListDialogAccess::Visibility(SW_HIDE);
	Detail::TImageListDialogAccess::Visibility(SW_HIDE);
	Detail::TStatusBarPanelsDialogAccess::Visibility(SW_HIDE);
	Detail::TFileFiltersDialogAccess::Visibility(SW_HIDE);
	Detail::TListDataDialogAccess::Visibility(SW_HIDE);
	const std::array<TComponent*, 5> Targets{ &BoundList, &BoundImages, &BoundAction, &BoundStatus, &BoundFile };
	const std::array<std::string_view, 5> Properties{ "Columns", "Images", "ImageIndex", "Panels", "Filters" };
	for (unsigned Kind = 0; Kind < 5; ++Kind)
	{
		Grid.SetTarget(TComponentRef<TComponent>(*Targets[Kind]));
		const auto Key = std::string("property:") + std::string(Properties[Kind]);
		CHECK(Grid.SelectRow(Key));
		const auto Original = Grid.FindRow(Key)->DialogValue;
		const auto OpenedBefore = GridDialogOpened;
		// Noncapturing actors exercise each real editor's native Cancel command.
		if (Kind == 0)
			Detail::TListDataDialogAccess::Opened(+[](TListDataDialog& D)
				{
					TModalCompletion Completion(D);
					++GridDialogOpened;
					CHECK(!IsWindowVisible(D.GetHandle()));
					CHECK(D.GetWindowOwnerReference() && !IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
					CHECK(Detail::TListDataDialogAccess::Kind(D) == TListDataEditorKind::Columns &&
						Detail::TListDataDialogAccess::Tools(D).GetItemCount() == 5);
					NativeSendMessage(RequireComponent<TButton>(D, "ListCancel").GetHandle(), BM_CLICK, 0, 0);
				});
		if (Kind == 1 || Kind == 2)
			Detail::TImageListDialogAccess::Opened(+[](TImageListDialog& D)
				{
					++GridDialogOpened;
					CHECK(!IsWindowVisible(D.GetHandle()));
					CHECK(D.GetWindowOwnerReference() && !IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
					NativeSendMessage(Detail::TImageListDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
		if (Kind == 3)
			Detail::TStatusBarPanelsDialogAccess::Opened(+[](TStatusBarPanelsDialog& D)
				{
					++GridDialogOpened;
					CHECK(!IsWindowVisible(D.GetHandle()));
					CHECK(D.GetWindowOwnerReference() && !IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
					NativeSendMessage(Detail::TStatusBarPanelsDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
		if (Kind == 4)
			Detail::TFileFiltersDialogAccess::Opened(+[](TFileFiltersDialog& D)
				{
					++GridDialogOpened;
					CHECK(!IsWindowVisible(D.GetHandle()));
					CHECK(D.GetWindowOwnerReference() && !IsWindowEnabled(D.GetWindowOwnerReference().Get()->GetHandle()));
					NativeSendMessage(Detail::TFileFiltersDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
		CHECK(Grid.BeginEdit() && GridDialogOpened == OpenedBefore + 1 && !Grid.HasPendingEdit());
		CHECK(Grid.FindRow(Key)->DialogValue == Original && !F.Form->GetDialogActive() && !TargetOwner->HandleAllocated());
		Grid.SetTarget({});
	}
	CHECK(Grid.Requests == 5 && Grid.Commits == 0 && Accepted == 0 && Errors == 0);
	for (unsigned Kind = 0; Kind < 7; ++Kind)
	{
		TPropertyGridRow Row;
		Row.Key = "list";
		Row.Name = L"List";
		Row.Editor = TPropertyEditorKind::Dialog;
		Row.DialogValue = TListDataEditValue{};
		const bool BoundCase = Kind == 1 || Kind == 6;
		std::string Key = "list";
		if (BoundCase)
		{
			Grid.SetTarget(TComponentRef<TComponent>(BoundList));
			Key = "property:Columns";
			CHECK(Grid.SelectRow(Key));
		}
		else
			Grid.SetRows(std::array{ Row });
		const auto Original = Grid.FindRow(Key)->DialogValue;
		const auto Before = Grid.Commits, AcceptedBefore = Accepted;
		Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
		{
			CHECK(Request.Current() && Request.DialogValue);
			auto Candidate = std::get<TListDataEditValue>(*Request.DialogValue);
			if (Kind != 0)
				Candidate.ShowColumnHeaders = !Candidate.ShowColumnHeaders;
			if (Kind == 2)
			{
				CHECK(!Request.TryAccept(TPropertyDialogValue(TStringList{})).Accepted);
				return {};
			}
			if (Kind == 3)
			{
				Grid.Refuse = true;
				const auto Result = Request.TryAccept(TPropertyDialogValue(Candidate));
				Grid.Refuse = false;
				CHECK(!Result.Accepted);
				return {};
			}
			if (Kind == 4)
			{
				Grid.SetRows(GridRows(2));
				CHECK(!Request.Current() && !Request.TryAccept(TPropertyDialogValue(Candidate)).Accepted);
				return { TModalResult::Aborted, {} };
			}
			if (Kind == 5)
				return { TModalResult::Accepted, TPropertyDialogValue(Candidate) };
			CHECK(Request.TryAccept(TPropertyDialogValue(Candidate)).Accepted);
			if (Kind == 6)
				CHECK(!Request.TryAccept(TPropertyDialogValue(Candidate)).Accepted);
			return { TModalResult::Accepted, TPropertyDialogValue(Candidate) };
		};
		if (Kind == 5)
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Grid.BeginEdit();
				}));
		else
			CHECK(Grid.BeginEdit());
		CHECK(!Grid.HasPendingEdit() && !F.App.GetLastException() && !F.Form->GetDialogActive());
		const bool Changed = Kind == 1 || Kind == 6;
		CHECK(Grid.Commits == Before + (Changed && !BoundCase ? 1U : 0U) && Accepted == AcceptedBefore + (Changed ? 1U : 0U));
		if (Kind != 4)
			CHECK(std::get<TListDataEditValue>(Grid.FindRow(Key)->DialogValue).ShowColumnHeaders ==
				(Changed ? !std::get<TListDataEditValue>(Original).ShowColumnHeaders : std::get<TListDataEditValue>(Original).ShowColumnHeaders));
		if (Kind == 3)
		{
			const auto Error = std::wstring(Grid.GetError());
			CHECK(!Error.empty() && !Grid.HasPendingEdit());
			Grid.SetRows(std::array{ Row });
			CHECK(Grid.GetError() == Error);
			CHECK(Throws<std::invalid_argument>(
					  [&]
					  {
						  Grid.SetRows(std::array{ Row, Row });
					  }) &&
				Grid.GetError() == Error);
			auto Replacement = Row;
			auto Value = std::get<TListDataEditValue>(Replacement.DialogValue);
			Value.ShowColumnHeaders = !Value.ShowColumnHeaders;
			Replacement.DialogValue = Value;
			Grid.SetRows(std::array{ Replacement });
			CHECK(Grid.GetError().empty());
			Grid.SetRows(std::array{ Row });
			CHECK(Grid.BeginEdit() && !Grid.GetError().empty() && !Grid.HasPendingEdit());
			Grid.Clear();
			CHECK(!Grid.GetRowCount() && Grid.GetError().empty());
			std::puts(
				"7T_GRID_ERROR_LIFETIME refusal_without_pending=1 unchanged_retained=1 failed_prepare_retained=1 changed_row_cleared=1 clear_view_cleared=1");
		}
		if (BoundCase)
		{
			CHECK(BoundList.GetShowColumnHeaders() == !std::get<TListDataEditValue>(Original).ShowColumnHeaders);
			Grid.SetTarget({});
		}
	}
	auto& BoundCombo = TargetOwner->Create<TComboBox>();
	const auto AcceptDialog = [&](TComponent& Target, std::string_view Property, const TPropertyDialogValue& Candidate)
	{
		Grid.SetTarget(TComponentRef<TComponent>(Target));
		CHECK(Grid.SelectRow(std::string("property:") + std::string(Property)));
		const auto BeforeAccepted = Accepted, BeforeCommits = Grid.Commits;
		Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
		{
			CHECK(Request.Current() && Request.DialogValue && *Request.DialogValue != Candidate);
			const auto Result = Request.TryAccept(Candidate);
			if (!Result.Accepted)
				std::fwprintf(stderr, L"BOUND_GRID_DIALOG_REFUSAL key=%hs reason=%ls\n", Request.Key.c_str(), Result.Error.c_str());
			CHECK(Result.Accepted);
			if (!Result.Accepted)
				throw TScenarioFailure{};
			CHECK(!Request.TryAccept(Candidate).Accepted);
			return { TModalResult::Accepted, Candidate };
		};
		CHECK(Grid.BeginEdit() && !Grid.HasPendingEdit() && Accepted == BeforeAccepted + 1 && Grid.Commits == BeforeCommits);
	};
	const TStringList Strings(std::array<std::wstring_view, 2>{ L"First", L"Second" });
	AcceptDialog(BoundCombo, "Items", Strings);
	CHECK(BoundCombo.GetItems() == Strings);
	const TStatusBarPanelCollection Panels(std::array{ TStatusBarPanel{ L"Bound panel", 120, TStatusBarPanelKind::Information } });
	AcceptDialog(BoundStatus, "Panels", Panels);
	CHECK(BoundStatus.GetPanels() == Panels);
	const TFileDialogFilterEditValue Filters{ TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Text", L"*.txt" } }), 0 };
	AcceptDialog(BoundFile, "Filters", Filters);
	CHECK(BoundFile.GetFilters() == Filters.Filters && BoundFile.GetFilterIndex() == 0);
	const auto SourceImages = ImageFixture::NativeCollection();
	BoundImages.SetImages(SourceImages);
	AcceptDialog(BoundAction, "ImageIndex", std::int64_t{ 2 });
	CHECK(BoundAction.GetImageIndex() == 2);
	const auto* ImageRow = Grid.FindRow("property:ImageIndex");
	CHECK(ImageRow && ImageRow->ChoicePreviews.size() == SourceImages.GetCount() + 1 &&
		ImageRow->ChoicePreviews[3].Image == SourceImages.GetAsset(2) && ImageRow->PreviewImage == SourceImages.GetAsset(2));
	std::vector<TImageAsset> Reordered;
	for (std::size_t I = 0; I < SourceImages.GetCount(); ++I)
		Reordered.push_back(SourceImages.GetAsset(I));
	std::swap(Reordered[0], Reordered[2]);
	TImageListEditValue ImageEdit(
		BoundImages.GetSourceSize(), BoundImages.GetDisplaySize(), BoundImages.GetColorDepth(), TImageCollection(Reordered));
	for (std::size_t I = 0; I < Reordered.size(); ++I)
		ImageEdit.OriginalToFinal.push_back(I);
	std::swap(ImageEdit.OriginalToFinal[0], ImageEdit.OriginalToFinal[2]);
	AcceptDialog(BoundImages, "Images", ImageEdit);
	CHECK(BoundImages.GetImages() == ImageEdit.Images && BoundAction.GetImageIndex() == 0);
	// The image source is declared provider context: changes invalidate a chooser,
	// while an unrelated target caption does not invalidate a collection draft.
	Grid.SetTarget(TComponentRef<TComponent>(BoundAction));
	CHECK(Grid.SelectRow("property:ImageIndex"));
	const auto StaleErrors = Errors, StaleAccepted = Accepted;
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
	{
		BoundImages.SetImages(SourceImages);
		CHECK(!Request.Current() && !Request.TryAccept(std::int64_t{ 1 }).Accepted);
		return { TModalResult::Aborted, {} };
	};
	CHECK(Grid.BeginEdit() && Errors == StaleErrors + 1 && Accepted == StaleAccepted && BoundAction.GetImageIndex() == 0);
	Grid.SetTarget(TComponentRef<TComponent>(BoundCombo));
	CHECK(Grid.SelectRow("property:Items"));
	const TStringList Replacement(std::array<std::wstring_view, 1>{ L"Retained context" });
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
	{
		BoundCombo.SetEnabled(false);
		CHECK(Request.Current() && !Request.TryAccept(Panels).Accepted);
		CHECK(Request.TryAccept(Replacement).Accepted);
		return { TModalResult::Accepted, Replacement };
	};
	CHECK(Grid.BeginEdit() && BoundCombo.GetItems() == Replacement && !BoundCombo.GetEnabled());
	Grid.SetTarget(TComponentRef<TComponent>(BoundList));
	auto ListCandidate = std::get<TListDataEditValue>(Grid.FindRow("property:Groups")->DialogValue);
	ListCandidate.Groups = TListGroupCollection(std::array{ TListViewGroup{ "group", L"Group", true, false } });
	AcceptDialog(BoundList, "Groups", ListCandidate);
	CHECK(BoundList.GetGroups() == ListCandidate.Groups);
	ListCandidate.Items =
		TListItemCollection(std::array{ TListViewItem{ "first", L"First", "group", {} }, TListViewItem{ "second", L"Second", "group", {} } });
	AcceptDialog(BoundList, "Items", ListCandidate);
	CHECK(BoundList.GetItems() == ListCandidate.Items);
	std::vector<TListViewColumn> Columns(ListCandidate.Columns.GetValues().begin(), ListCandidate.Columns.GetValues().end());
	Columns[0].Text = L"Bound column";
	ListCandidate.Columns = TListColumnCollection(Columns);
	AcceptDialog(BoundList, "Columns", ListCandidate);
	CHECK(BoundList.GetColumns() == ListCandidate.Columns);
	Grid.SetTarget(TComponentRef<TComponent>(BoundList));
	for (const auto& [Property, Token] :
		std::array<std::pair<std::string_view, std::wstring_view>, 2>{ { { "MultiSelect", L"true" }, { "SelectedKey", L"second" } } })
	{
		const std::string Key = std::string("property:") + std::string(Property);
		CHECK(Grid.SelectRow(Key));
		const auto Choices = Grid.ResolveChoices(Key);
		const auto Choice = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& C)
			{
				return C.Token == Token;
			});
		CHECK(Choice != Choices.end() && Grid.BeginEdit());
		dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl()).SetSelectedIndex(static_cast<std::size_t>(Choice - Choices.begin()));
		CHECK(Grid.AcceptEdit());
	}
	CHECK(BoundList.GetMultiSelect() && BoundList.GetSelectedKey() == "second");
	auto& LockedImages = TargetOwner->Create<TLockedPictures>();
	LockedImages.Write(SourceImages);
	Grid.SetTarget(TComponentRef<TComponent>(LockedImages));
	CHECK(Grid.SelectRow("property:Pictures"));
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
	{
		auto Candidate = std::get<TImageListEditValue>(*Request.DialogValue);
		Candidate.Images = {};
		CHECK(Request.TryAccept(Candidate).Accepted);
		return { TModalResult::Accepted, Candidate };
	};
	CHECK(Grid.BeginEdit() && LockedImages.Pictures.GetCount() == 0 && LockedImages.Publications == 1);
	LockedImages.Write(SourceImages);
	Grid.RefreshView();
	CHECK(Grid.SelectRow("property:Pictures"));
	const auto LockedBefore = LockedImages.Pictures;
	const auto LockedErrors = Errors, LockedAccepted = Accepted;
	Grid.DialogEditor = [&](const TPropertyDialogRequest& Request) -> TPropertyDialogResult
	{
		CHECK(Request.ImageOptions && !Request.ImageOptions->ProfileEditable && Request.DialogValue);
		auto Candidate = std::get<TImageListEditValue>(*Request.DialogValue);
		Candidate.DisplaySize = { 24, 24 };
		const auto Result = Request.TryAccept(Candidate);
		CHECK(!Result.Accepted && Result.Error.find(L"read-only") != std::wstring::npos);
		return { TModalResult::Cancelled, {} };
	};
	CHECK(Grid.BeginEdit() && Errors == LockedErrors + 1 && Accepted == LockedAccepted && LockedImages.Pictures == LockedBefore &&
		LockedImages.Publications == 1);
	std::puts("IMAGE_PROFILE_BOUND_GRID provider_read_only=1 bypassed_ui=1 refused=1 source_unchanged=1");
	Grid.DialogEditor = {};
	Grid.SetTarget({});
	CHECK(!TargetOwner->HandleAllocated() && !BoundCombo.HandleAllocated());
	std::printf(
		"BOUND_GRID_DIALOGS real_list_image_choose_panels_filters=5 cross_root_target=1 target_form_unrealized=1 list_prepared_acceptances=2 once_only=1 app_override_separate=1 typed_kinds=6 image_remap=atomic source_change=stale unrelated_change=valid\n");
	Grid.SetRows(GridRows(2));
	CHECK(Grid.BeginEdit());
	Grid.ThrowAcceptance = true;
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Grid.AcceptEdit();
		}));
	Grid.ThrowAcceptance = false;
	CHECK(Grid.HasPendingEdit() && Grid.FindRow("row0")->Value == L"Value" && !F.App.GetLastException());
	Grid.CancelEdit();
	Grid.SetRows(GridRows(2));
	CHECK(Grid.BeginEdit());
	NativeSendMessage(Grid.GetEditControl()->GetHandle(), WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"committed"));
	Grid.GetOnAccepted().BindRuntime(*F.Form,
		[](TComponent&)
		{
			throw std::runtime_error("Application accepted handler failed");
		});
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Grid.AcceptEdit();
		}));
	CHECK(!Grid.HasPendingEdit() && Grid.FindRow("row0")->Value == L"committed" && !F.App.GetLastException());
}

bool GridAllocationNotification(TFixture& F, bool Published, const char* Phase, long Ordinal)
{
	const auto Deferred = F.App.GetLastDeferredFailure();
	const auto Error = F.App.GetLastException();
	if (!Deferred && !Error)
		return false;
	bool Admitted = false;
	if (Published && Deferred && Deferred->Source == TDeferredFailureSource::ControlViews && Error == Deferred->Exception)
	{
		try
		{
			std::rethrow_exception(Deferred->Exception);
		}
		catch (const std::bad_alloc&)
		{
			Admitted = true;
		}
		catch (...)
		{
		}
	}
	std::printf("GRID_ALLOCATION_REPORT phase=%s ordinal=%ld published=%d application_error=%d deferred=%d deferred_source=%d admitted=%d\n", Phase,
		Ordinal, Published, static_cast<bool>(Error), static_cast<bool>(Deferred), Deferred ? static_cast<int>(Deferred->Source) : -1, Admitted);
	CHECK(Admitted);
	if (!Admitted)
		throw TScenarioFailure{};
	F.Lease.ExpectReported(Error);
	return true;
}

#include "property_grid_choice_query_tests.inc"

class TGridReentrantProbe final : public TPropertyGrid
{
public:
	explicit TGridReentrantProbe(TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

	std::function<void()> OnSize;
	bool Repeat = false;

protected:
	void Resize(Dcl::TPixelSize) override
	{
		if (OnSize)
		{
			auto Call = OnSize;
			if (!Repeat)
				OnSize = {};
			Call();
		}
	}
};

class TSheetReentrantProbe final : public TTabSheet
{
public:
	explicit TSheetReentrantProbe(TConstructionKey Key)
		: TTabSheet(Key)
	{
	}

	std::function<void()> OnSize;

protected:
	void Resize(Dcl::TPixelSize) override
	{
		if (OnSize)
		{
			auto Call = std::move(OnSize);
			OnSize = {};
			Call();
		}
	}
};

class TControlPublicationProbe final : public TCustomControl
{
public:
	explicit TControlPublicationProbe(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	using TIdentityClass = TControlPublicationProbe;

	static const TClassIdentity& StaticIdentity()
	{
		static const TClassIdentity Identity("TControlPublicationProbe", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Layout = { 63, true, true, true, false };
				return Traits;
			}());
		return Identity;
	}

	static const TClassDescriptor& StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			const auto& Layout = GetCustomControlLayoutMetadata();
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::vector(Layout.Properties.begin(), Layout.Properties.end()),
				{}, TClassConstruction::Abstract, std::vector(Layout.Defaults.begin(), Layout.Defaults.end()), {}, std::nullopt, nullptr, nullptr,
				nullptr, {}, Layout.Capabilities);
		}();
		return Type;
	}

	const TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}

	std::function<void()> OnSize, OnNative, OnRelease;
	UINT NativeTrigger = 0;

protected:
	void Resize(Dcl::TPixelSize) override
	{
		if (OnSize)
			OnSize();
	}

	void ReleaseInteraction() override
	{
		TCustomControl::ReleaseInteraction();
		if (OnRelease)
		{
			auto Call = std::move(OnRelease);
			OnRelease = {};
			Call();
		}
	}

	bool NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result) override
	{
		if (Message == NativeTrigger && OnNative)
		{
			auto Call = std::move(OnNative);
			OnNative = {};
			Result = DefWindowProcW(GetHandle(), Message, W, L);
			Call();
			return true;
		}
		return TCustomControl::NativeMessage(Message, W, L, Result);
	}
};

struct TLayoutWakeFence
{
	static constexpr UINT LayoutMessage = WM_APP + 0x4D2, FenceMessage = WM_APP + 0x7D7;
	HWND Root, Child;
	unsigned Delivered = 0, Positions = 0, Fences = 0;
	bool Multiple = false;

	TLayoutWakeFence(TForm& Form, TWinControl& Control)
		: Root(Form.GetHandle())
		, Child(Control.GetHandle())
	{
		CHECK(SetWindowSubclass(Root, Observe, 0x7D7, reinterpret_cast<DWORD_PTR>(this)));
		CHECK(SetWindowSubclass(Child, Observe, 0x7D7, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TLayoutWakeFence()
	{
		if (IsWindow(Root))
			CHECK(RemoveWindowSubclass(Root, Observe, 0x7D7));
		if (IsWindow(Child))
			CHECK(RemoveWindowSubclass(Child, Observe, 0x7D7));
	}

	static LRESULT CALLBACK Observe(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TLayoutWakeFence*>(Data);
		if (H == S.Root && M == FenceMessage)
		{
			++S.Fences;
			return 0;
		}
		if (H == S.Child && M == WM_WINDOWPOSCHANGED)
			++S.Positions;
		if (H == S.Root && M == LayoutMessage)
		{
			++S.Delivered;
			MSG Next{};
			S.Multiple |= PeekMessageW(&Next, H, M, M, PM_NOREMOVE) != FALSE && Next.hwnd == H && Next.message == M;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(H, Observe, Id);
		return DefSubclassProc(H, M, W, L);
	}
};

void LayoutWakeBounded()
{
	const auto InitialFailures = Failures;
	DWORD Limit = 0, Bytes = sizeof(Limit);
	const auto Read = RegGetValueW(HKEY_LOCAL_MACHINE, LR"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Windows)", L"USERPostMessageLimit",
		RRF_RT_REG_DWORD, nullptr, &Limit, &Bytes);
	if (Read != ERROR_SUCCESS)
		throw std::system_error(static_cast<int>(Read), std::system_category(), "Read native posted-message limit");
	CHECK(Limit > 0);
	const auto Cycles = static_cast<std::uint64_t>(Limit) + 1;

	struct TLayoutWakeTag
	{
	};

	TNativeFixtureLease<TLayoutWakeTag> F;
	auto& Root = *F.Host();
	auto& Panel = Root.Create<TPanel>();
	Panel.Parent = &Root;
	Panel.Align = TAlign::Client;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	MSG Setup{};
	while (PeekMessageW(&Setup, Root.GetHandle(), TLayoutWakeFence::LayoutMessage, TLayoutWakeFence::LayoutMessage, PM_REMOVE))
		DispatchMessageW(&Setup);
	TLayoutWakeFence Fence(Root, Panel);
	Fence.Positions = 0;
	std::uint64_t Completed = 0;
	std::exception_ptr Error;
	bool Quota = false;
	try
	{
		for (; Completed < Cycles; ++Completed)
		{
			Panel.SetLayoutOrder(static_cast<int>(Completed % 2));
			Root.Realign();
		}
	}
	catch (const std::system_error& E)
	{
		Quota = E.code().value() == ERROR_NOT_ENOUGH_QUOTA;
		Error = std::current_exception();
	}
	const auto Window = Root.GetHandle();
	MSG Pending{};
	const bool Wake = PeekMessageW(&Pending, Window, TLayoutWakeFence::LayoutMessage, TLayoutWakeFence::LayoutMessage, PM_NOREMOVE) != FALSE;
	std::printf("LAYOUT_WAKE_UNPUMPED limit=%lu requested=%llu completed=%llu error=%d quota=%d wake=%d logical_pending=%d queued_work=%zu%c", Limit,
		Cycles, Completed, static_cast<bool>(Error), Quota, Wake, Root.GetLayoutPending(), Detail::TLayoutTestAccess::LayoutQueueLength(Root), 10);
	CHECK(!Error && Completed == Cycles && !Root.GetLayoutPending());
	if (Error)
	{
		unsigned Retired = 0;
		while (PeekMessageW(&Pending, nullptr, TLayoutWakeFence::LayoutMessage, TLayoutWakeFence::LayoutMessage, PM_REMOVE))
			++Retired;
		std::printf("LAYOUT_WAKE_FAILED_CLEANUP posts=%u no_dispatch=1%c", Retired, 10);
		throw TScenarioFailure{};
	}
	const auto Source = Panel.GetGeometry();
	const auto Bounds = Panel.GetNativeBounds();
	const auto Generation = Detail::TFormTestAccess::NativeWindowGeneration(Panel);
	Fence.Positions = 0;
	Detail::TFormTestAccess::WithPump(
		Root,
		+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& F = *static_cast<TLayoutWakeFence*>(Data);
			int Quit = 0;
			CHECK(PostMessageW(Form.GetHandle(), TLayoutWakeFence::FenceMessage, 0, 0));
			while (!F.Fences)
				CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
		},
		&Fence);
	CHECK(Fence.Delivered <= 1 && !Fence.Multiple && !Fence.Positions && !Root.GetLayoutPending());
	CHECK(!PeekMessageW(&Pending, Window, TLayoutWakeFence::LayoutMessage, TLayoutWakeFence::LayoutMessage, PM_NOREMOVE));
	CHECK(Panel.GetGeometry() == Source && Panel.GetNativeBounds() == Bounds && Detail::TFormTestAccess::NativeWindowGeneration(Panel) == Generation);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::printf(
		"LAYOUT_WAKE_BOUNDED cycles=%llu posted_at_most_one=1 delivered=%u stale_native_work=0 next_pump=ordinary%c", Cycles, Fence.Delivered, 10);
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
}

void ControlBoundsPublication()
{
	LayoutWakeBounded();
	for (const unsigned Changes : { 1U, 4U })
	{
		TFixture F;
		auto& C = F.Add<TControlPublicationProbe>();
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
		F.Realize();
		unsigned Calls = 0;
		C.OnSize = [&]
		{
			if (Calls < Changes)
			{
				++Calls;
				C.SetGeometry(Dcl::TChildGeometry{ { 7, 9 }, 500 + static_cast<int>(Calls) * 10, 220 + static_cast<int>(Calls) * 10 });
			}
		};
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 210 });
		const TLogicalBounds Logical{ 7, 9, 500 + static_cast<int>(Changes) * 10, 220 + static_cast<int>(Changes) * 10 };
		const auto Expected = NativeBounds(C, Logical);
		RECT Native{};
		CHECK(GetWindowRect(C.GetHandle(), &Native));
		MapWindowPoints(HWND_DESKTOP, F.Form->GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
		const auto Model = C.GetNativeBounds().value();
		std::printf("7Q_BOUNDS_PUBLICATION calls=%u model=%d,%d,%d,%d native=%ld,%ld,%ld,%ld pending=%d\n", Calls, Model.Left, Model.Top, Model.Width,
			Model.Height, Native.left, Native.top, Native.right - Native.left, Native.bottom - Native.top, C.GetLayoutPending());
		CHECK(Calls == Changes);
		const Dcl::TControlGeometry ExpectedGeometry = Dcl::TChildGeometry{ { Logical.Left, Logical.Top }, Logical.Width, Logical.Height };
		CHECK(C.GetGeometry() == ExpectedGeometry);
		CHECK(Model == Expected);
		CHECK(Native.left == Expected.Left && Native.top == Expected.Top);
		CHECK(Native.right - Native.left == Expected.Width && Native.bottom - Native.top == Expected.Height);
		CHECK(!C.GetLayoutPending() && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
		C.OnSize = {};
		const auto Patch = [](TLogicalBounds B)
		{
			return std::array{ TPropertyAssignment{
				"Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { B.Left, B.Top }, B.Width, B.Height } } } };
		};
		const auto Before = C.GetGeometry();
		const TLogicalBounds PreparedBounds{ 11, 13, 330, 170 };
		auto Prepared = C.StaticClass().PrepareEdit(C, Patch(PreparedBounds));
		CHECK(Prepared.IsCurrent() && C.GetGeometry() == Before);
		Prepared.Apply();
		CHECK(Prepared.WasPublished() &&
			C.GetGeometry() ==
				Dcl::TControlGeometry(
					Dcl::TChildGeometry{ { PreparedBounds.Left, PreparedBounds.Top }, PreparedBounds.Width, PreparedBounds.Height }) &&
			C.GetNativeBounds().value() == NativeBounds(C, PreparedBounds));
		auto Stale = C.StaticClass().PrepareEdit(C, Patch({ 12, 14, 340, 180 }));
		auto FormGeometry = std::get<Dcl::TFormGeometry>(F.Form->GetGeometry());
		++FormGeometry.ClientSize.Width;
		F.Form->SetGeometry(FormGeometry);
		CHECK(!Stale.IsCurrent() &&
			Throws<std::logic_error>(
				[&]
				{
					Stale.Apply();
				}) &&
			!Stale.WasPublished() &&
			C.GetGeometry() ==
				Dcl::TControlGeometry(
					Dcl::TChildGeometry{ { PreparedBounds.Left, PreparedBounds.Top }, PreparedBounds.Width, PreparedBounds.Height }));
		Calls = 0;
		C.OnSize = [&]
		{
			if (!Calls++)
			{
				C.SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 410, 230 });
			}
		};
		auto Nested = C.StaticClass().PrepareEdit(C, Patch({ 15, 16, 350, 190 }));
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  Nested.Apply();
				  }) &&
			Nested.WasPublished() && C.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 17, 19 }, 410, 230 }) &&
			C.GetNativeBounds().value() == LogicalToPixels(Dcl::TLogicalBounds{ 17, 19, 410, 230 }, *C.GetWindowDpi()) && C.HandleAllocated());
		C.OnSize = {};
		auto Order = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "LayoutOrder", std::int64_t{ 7 } } });
		Order.Apply();
		CHECK(Order.WasPublished() && C.GetLayoutOrder() == 7);
		auto Minimum = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "MinWidth", std::int64_t{ 75 } } });
		Minimum.Apply();
		CHECK(Minimum.WasPublished() && C.GetMinWidth() == 75);
		auto HeightMinimum = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "MinHeight", std::int64_t{ 45 } } });
		HeightMinimum.Apply();
		CHECK(HeightMinimum.WasPublished() && C.GetMinHeight() == 45);
		auto Alignment = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Align", std::int64_t{ 1 } } });
		Alignment.Apply();
		RECT Client{};
		CHECK(GetClientRect(F.Form->GetHandle(), &Client));
		CHECK(Alignment.WasPublished() && C.GetAlign() == TAlign::Top && C.GetNativeBounds().value().Width == Client.right);
		C.SetAlign(TAlign::None);
		auto Write = C.StaticClass().PrepareEdit(C, Patch({ 21, 22, 380, 200 }));
		Write.Apply();
		CHECK(C.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 21, 22 }, 380, 200 }));
	}
}

class TButtonPublicationProbe final : public TButton
{
public:
	explicit TButtonPublicationProbe(TConstructionKey Key)
		: TButton(Key)
	{
	}

	std::function<void()> OnCaption, OnEnabled;

protected:
	void ApplyCaption(const std::wstring& Value) override
	{
		TButton::ApplyCaption(Value);
		if (OnCaption)
		{
			auto Call = std::move(OnCaption);
			OnCaption = {};
			Call();
		}
	}

	void ApplyEnabled(bool Value) override
	{
		TButton::ApplyEnabled(Value);
		if (OnEnabled)
		{
			auto Call = std::move(OnEnabled);
			OnEnabled = {};
			Call();
		}
	}
};

void ControlOtherPublication()
{
	{
		TFixture F;
		auto& C = F.Add<TControlPublicationProbe>();
		F.Realize();
		unsigned Calls = 0;
		C.NativeTrigger = WM_SETTEXT;
		C.OnNative = [&]
		{
			++Calls;
			C.SetCaption(L"nested");
		};
		C.SetCaption(L"outer");
		wchar_t Native[32]{};
		CHECK(GetWindowTextW(C.GetHandle(), Native, 32));
		std::printf("7Q_CAPTION_PUBLICATION calls=%u model_nested=%d native_nested=%d\n", Calls, C.GetCaption() == L"nested",
			std::wstring_view(Native) == L"nested");
		CHECK(Calls == 1);
		CHECK(C.GetCaption() == L"nested");
		CHECK(std::wstring_view(Native) == L"nested");
		CHECK(!F.App.GetLastException());
		C.OnNative = [&]
		{
			C.SetCaption(L"newer prepared");
		};
		auto Prepared = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"prepared") } });
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  Prepared.Apply();
				  }) &&
			Prepared.WasPublished() && C.GetLocalCaption() == L"newer prepared");
		CHECK(GetWindowTextW(C.GetHandle(), Native, 32) && std::wstring_view(Native) == L"newer prepared");
		auto Write = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Caption", std::wstring(64, L'c') } });
		Write.Apply();
		CHECK(C.GetLocalCaption() == std::wstring(64, L'c'));
	}
	{
		TFixture F;
		auto& C = F.Add<TControlPublicationProbe>();
		F.Realize();
		unsigned Calls = 0;
		C.NativeTrigger = WM_SHOWWINDOW;
		C.OnNative = [&]
		{
			++Calls;
			C.SetVisible(false);
			C.SetVisible(true);
		};
		C.SetVisible(false);
		const bool Native = (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0;
		std::printf("7Q_VISIBLE_PUBLICATION calls=%u model=%d native=%d\n", Calls, C.GetVisible(), Native);
		CHECK(Calls == 1);
		CHECK(C.GetVisible());
		CHECK(Native);
		CHECK(!F.App.GetLastException());
		C.OnNative = [&]
		{
			C.SetVisible(true);
		};
		auto Prepared = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Visible", false } });
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  Prepared.Apply();
				  }) &&
			Prepared.WasPublished() && C.GetVisible() && (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_VISIBLE));
		std::printf("PREPARED_CONTROL_VISIBLE newer_preserved=1 native_current=1\n");
	}
	{
		TFixture F;
		auto& C = F.Add<TControlPublicationProbe>();
		F.Realize();
		unsigned Calls = 0;
		C.NativeTrigger = WM_ENABLE;
		C.OnNative = [&]
		{
			++Calls;
			C.SetEnabled(true);
		};
		C.SetEnabled(false);
		std::printf("7Q_ENABLED_PUBLICATION calls=%u model=%d native=%d\n", Calls, C.GetEnabled(), IsWindowEnabled(C.GetHandle()) != FALSE);
		CHECK(Calls == 1);
		CHECK(C.GetEnabled());
		CHECK(IsWindowEnabled(C.GetHandle()));
		CHECK(!F.App.GetLastException());
		C.OnNative = [&]
		{
			C.SetEnabled(true);
		};
		auto Prepared = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Enabled", false } });
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  Prepared.Apply();
				  }) &&
			Prepared.WasPublished() && C.GetLocalEnabled() && IsWindowEnabled(C.GetHandle()));
		std::printf("PREPARED_CONTROL_ENABLED newer_preserved=1 native_current=1\n");
	}
	{
		TFixture F;
		auto& A = F.Add<TPanel>();
		auto& B = F.Add<TPanel>();
		auto& C = F.Add<TControlPublicationProbe>();
		F.Realize();
		unsigned Calls = 0;
		C.OnRelease = [&]
		{
			++Calls;
			C.SetParent(&B);
		};
		C.SetParent(&A);
		std::printf("7Q_PARENT_PUBLICATION calls=%u model_nested=%d native_nested=%d pending=%d\n", Calls, C.GetParent() == &B,
			::GetParent(C.GetHandle()) == B.GetHandle(), C.GetLayoutPending());
		CHECK(Calls == 1);
		CHECK(C.GetParent() == &B);
		CHECK(::GetParent(C.GetHandle()) == B.GetHandle());
		CHECK(!C.GetLayoutPending() && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	}
	for (const bool Caption : { true, false })
	{
		TFixture F;
		auto& C = F.Add<TButtonPublicationProbe>();
		auto& List = F.Form->Create<TActionList>();
		auto& Action = List.Add();
		Action.SetCaption(L"linked");
		F.Form->SetActionList(TComponentRef<TActionList>(List));
		F.Realize();
		unsigned Calls = 0;
		if (Caption)
		{
			C.OnCaption = [&]
			{
				++Calls;
				C.SetAction(TComponentRef<TAction>(Action));
				C.SetLocalCaption(L"nested");
			};
			C.SetLocalCaption(L"outer");
			std::printf("7Q_LINKED_CAPTION_PUBLICATION calls=%u local_nested=%d\n", Calls, C.GetLocalCaption() == L"nested");
			CHECK(Calls == 1);
			CHECK(C.GetLocalCaption() == L"nested");
			C.SetAction({});
			CHECK(C.GetCaption() == L"nested");
			wchar_t Native[32]{};
			CHECK(GetWindowTextW(C.GetHandle(), Native, 32));
			CHECK(std::wstring_view(Native) == L"nested");
		}
		else
		{
			C.OnEnabled = [&]
			{
				++Calls;
				C.SetAction(TComponentRef<TAction>(Action));
				C.SetLocalEnabled(true);
			};
			C.SetLocalEnabled(false);
			std::printf("7Q_LINKED_ENABLED_PUBLICATION calls=%u local=%d\n", Calls, C.GetLocalEnabled());
			CHECK(Calls == 1);
			CHECK(C.GetLocalEnabled());
			C.SetAction({});
			CHECK(C.GetEnabled());
			CHECK(IsWindowEnabled(C.GetHandle()));
		}
		CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
		C.SetAction(TComponentRef<TAction>(Action));
		auto Dormant = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"stored prepared") } });
		Dormant.Apply();
		CHECK(Dormant.WasPublished() && C.GetLocalCaption() == L"stored prepared" && C.GetCaption() == L"linked");
		auto DormantEnabled = C.StaticClass().PrepareEdit(C, std::array{ TPropertyAssignment{ "Enabled", false } });
		DormantEnabled.Apply();
		CHECK(DormantEnabled.WasPublished() && !C.GetLocalEnabled() && C.GetEnabled() && IsWindowEnabled(C.GetHandle()));
		C.SetAction({});
		CHECK(C.GetCaption() == L"stored prepared" && !C.GetEnabled() && !IsWindowEnabled(C.GetHandle()));
		std::printf("PREPARED_CONTROL_DORMANT local_only=1 action_presentation_preserved=1 reveal_on_clear=1\n");
	}
}

void PageIntrinsicReentrant()
{
	TFixture F;
	auto& C = F.Add<TPageControl>();
	C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 160 });
	auto Sheet = MakeComponent<TSheetReentrantProbe>(C.GetConstructionContext());
	auto* First = Sheet.get();
	C.Adopt(std::move(Sheet));
	auto& Second = C.AddPage(L"Second");
	F.Realize();
	const auto Before = Detail::TLayoutTestAccess::FailureState(C).NativeGeneration;
	unsigned Calls = 0;
	First->OnSize = [&]
	{
		++Calls;
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 540, 250 });
	};
	C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 210 });
	RECT Body{};
	CHECK(GetClientRect(C.GetHandle(), &Body));
	NativeSendMessage(C.GetHandle(), TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Body));
	const TPixelBounds Expected{ Body.left, Body.top, Body.right - Body.left, Body.bottom - Body.top };
	std::printf("7Q_PAGE_REENTRANT calls=%u pages=%zu generation_before=%llu generation_after=%llu pending=%d expected=%d,%d,%d,%d\n", Calls,
		C.GetPageCount(), static_cast<unsigned long long>(Before),
		static_cast<unsigned long long>(Detail::TLayoutTestAccess::FailureState(C).NativeGeneration), C.GetLayoutPending(), Expected.Left,
		Expected.Top, Expected.Width, Expected.Height);
	CHECK(Calls == 1);
	CHECK(C.GetPageCount() == 2);
	CHECK(Detail::TLayoutTestAccess::FailureState(C).NativeGeneration == Before);
	CHECK(C.GetNativeBounds().value().Width == NativeLength(C, 540));
	CHECK(C.GetNativeBounds().value().Height == NativeLength(C, 250));
	CHECK(!Second.HandleAllocated());
	C.SetActivePage(TComponentRef<TTabSheet>(Second));
	for (auto* Page : std::array<TTabSheet*, 2>{ First, &Second })
	{
		RECT Native{};
		CHECK(GetWindowRect(Page->GetHandle(), &Native));
		MapWindowPoints(HWND_DESKTOP, C.GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
		const auto Model = Page->GetNativeBounds().value();
		std::printf("7Q_PAGE_REENTRANT_RECT model=%d,%d,%d,%d native=%ld,%ld,%ld,%ld pending=%d\n", Model.Left, Model.Top, Model.Width, Model.Height,
			Native.left, Native.top, Native.right - Native.left, Native.bottom - Native.top, Page->GetLayoutPending());
		CHECK(Model == Expected);
		CHECK(Native.left == Expected.Left);
		CHECK(Native.top == Expected.Top);
		CHECK(Native.right - Native.left == Expected.Width);
		CHECK(Native.bottom - Native.top == Expected.Height);
		CHECK(!Page->GetLayoutPending());
	}
	CHECK(!C.GetLayoutPending());
	CHECK(!F.App.GetLastException());
	CHECK(!F.App.GetLastDeferredFailure());
}

void GridReentrantArrangement()
{
	TFixture F;
	auto& Grid = F.Add<TGridReentrantProbe>();
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
	Grid.SetRows(GridRows(2));
	F.Realize();
	unsigned Calls = 0;
	Grid.OnSize = [&]
	{
		++Calls;
		Grid.SetRows(GridRows(2));
	};
	Grid.SetRows(GridRows(100));
	SCROLLINFO Info{ sizeof(Info), SIF_ALL };
	CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Info));
	std::printf("7Q_GRID_REENTRANT calls=%u rows=%zu height=%d range=%d expected=%d page=%u layout_pending=%d\n", Calls, Grid.GetRowCount(),
		Grid.GetRowHeightPixels().value(), Info.nMax, static_cast<int>(Grid.GetRowCount()) * Grid.GetRowHeightPixels().value() - 1, Info.nPage,
		Grid.GetLayoutPending());
	CHECK(Calls == 1);
	CHECK(Grid.GetRowCount() == 2);
	CHECK(Info.nMax == static_cast<int>(Grid.GetRowCount()) * Grid.GetRowHeightPixels().value() - 1);
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	{
		TFixture G;
		auto& C = G.Add<TGridReentrantProbe>();
		C.SetPropertySort(TPropertySort::Unsorted);
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
		C.SetRows(GridRows(2));
		G.Realize();
		constexpr std::array<unsigned, 5> Counts{ 2, 100, 2, 100, 2 };
		std::size_t Step = 0;
		C.Repeat = true;
		C.OnSize = [&]
		{
			if (Step < Counts.size())
			{
				const auto Count = Counts[Step++];
				C.SetRows(GridRows(Count));
			}
		};
		C.SetRows(GridRows(100));
		CHECK(Step == Counts.size() && C.GetRowCount() == 2);
		SCROLLINFO Final{ sizeof(Final), SIF_ALL };
		RECT Client{};
		CHECK(GetScrollInfo(C.GetHandle(), SB_VERT, &Final) && GetClientRect(C.GetHandle(), &Client));
		CHECK(Final.nMax == 2 * C.GetRowHeightPixels().value() - 1 && Final.nPos == -C.GetRowRect("row0").value().Top);
		CHECK(Final.nPage == std::min(static_cast<UINT>(Client.bottom), static_cast<UINT>(2 * C.GetRowHeightPixels().value())));
		CHECK(!C.GetLayoutPending() && !G.App.GetLastException());
	}
	{
		TFixture G;
		auto& C = G.Add<TGridReentrantProbe>();
		C.SetPropertySort(TPropertySort::Unsorted);
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
		C.SetRows(GridRows(24));
		G.Realize();
		CHECK(C.BeginEdit());
		auto* Editor = C.GetEditControl();
		const auto Window = Editor->GetHandle();
		NativeSendMessage(Window, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(L"draft"));
		C.OnSize = [&]
		{
			C.SetRows(GridRows(2));
			C.SetDivider(80);
			CHECK(C.SetScrollOffset(0));
		};
		C.SetRows(GridRows(2));
		CHECK(C.HasPendingEdit() && C.GetEditControl() == Editor && Editor->GetHandle() == Window);
		CHECK(dynamic_cast<TTextEdit&>(*Editor).GetEditText() == L"draft" && C.GetDivider() == 80);
		RECT Client{}, Native{};
		CHECK(GetClientRect(C.GetHandle(), &Client));
		CHECK(GetWindowRect(Window, &Native));
		MapWindowPoints(HWND_DESKTOP, C.GetHandle(), reinterpret_cast<POINT*>(&Native), 2);
		std::printf("7Q_GRID_EDITOR_RECT model_left=%d model_width=%d native_left=%ld native_right=%ld client_right=%ld\n",
			Editor->GetNativeBounds().value().Left, Editor->GetNativeBounds().value().Width, Native.left, Native.right, Client.right);
		const auto EditorLeft =
			LogicalToPixels(TLogicalPoint{ 80, 0 }, C.GetWindowDpi().value()).X + LogicalToPixels(TLogicalPoint{ 2, 0 }, C.GetWindowDpi().value()).X;
		CHECK(Editor->GetNativeBounds().value().Left == EditorLeft);
		CHECK(Editor->GetNativeBounds().value().Left + Editor->GetNativeBounds().value().Width == Client.right);
		CHECK(Native.left == EditorLeft);
		CHECK(Native.right == Client.right);
		CHECK(Editor->GetNativeBounds().value().Left == Native.left);
		CHECK(Editor->GetNativeBounds().value().Width == Native.right - Native.left);
		CHECK(!C.GetLayoutPending() && !G.App.GetLastException());
		C.CancelEdit();
	}
	for (const bool Dispose : { false, true })
	{
		TFixture G;
		auto& C = G.Add<TGridReentrantProbe>();
		C.SetPropertySort(TPropertySort::Unsorted);
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
		C.SetRows(GridRows(2));
		G.Realize();
		const TComponentRef<TGridReentrantProbe> Ref(C);
		const auto Generation = Detail::TLayoutTestAccess::FailureState(C).NativeGeneration;
		C.OnSize = [&]
		{
			if (Dispose)
				G.Form->Erase(C);
			else
			{
				C.RecreateHandle();
				C.SetRows(GridRows(2));
			}
		};
		C.SetRows(GridRows(100));
		if (Dispose)
			CHECK(!Ref);
		else
		{
			SCROLLINFO Final{ sizeof(Final), SIF_ALL };
			CHECK(Ref && GetScrollInfo(C.GetHandle(), SB_VERT, &Final));
			CHECK(Final.nMax == 2 * C.GetRowHeightPixels().value() - 1 && Detail::TLayoutTestAccess::FailureState(C).NativeGeneration > Generation &&
				!C.GetLayoutPending());
		}
		CHECK(!G.App.GetLastException() && !G.App.GetLastDeferredFailure());
	}
	{
		TFixture G;
		auto& C = G.Add<TPropertyGrid>();
		C.SetPropertySort(TPropertySort::Unsorted);
		C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
		C.SetRows(GridRows(2));
		G.Realize();
		const auto Start = C.GetDivider();
		const auto Dpi = C.GetWindowDpi().value();
		const auto StartPixels = LogicalToPixels(TLogicalPoint{ Start, 0 }, Dpi).X,
				   EndPixels = LogicalToPixels(TLogicalPoint{ Start + 30, 0 }, Dpi).X;
		NativeSendMessage(C.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(StartPixels, 10));
		CHECK(GetCapture() == C.GetHandle());
		C.SetRows(GridRows(100));
		CHECK(GetCapture() == C.GetHandle());
		NativeSendMessage(C.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(EndPixels, 10));
		NativeSendMessage(C.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(EndPixels, 10));
		CHECK(C.GetDivider() == Start + 30 && GetCapture() != C.GetHandle() && !C.GetLayoutPending());
		NativeSendMessage(C.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(LogicalToPixels(TLogicalPoint{ C.GetDivider(), 0 }, Dpi).X, 10));
		CHECK(GetCapture() == C.GetHandle());
		G.Form->Realign();
		CHECK(GetCapture() != C.GetHandle());
		CHECK(!G.App.GetLastException());
	}
}

class TGridLayoutFailureProbe final : public TPropertyGrid
{
public:
	explicit TGridLayoutFailureProbe(TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

	bool Fail = false;

protected:
	TPixelSize GetContentMinimumPixelSize() const override
	{
		if (Fail)
			throw std::logic_error("grid intrinsic layout failure");
		return TPropertyGrid::GetContentMinimumPixelSize();
	}
};

void GridIntrinsicFailure()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
		for (const bool Handled : { true, false })
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
			Root->Visible = false;
			auto& Grid = Root->Create<TGridLayoutFailureProbe>();
			Grid.SetPropertySort(TPropertySort::Unsorted);
			Grid.Parent = Root.get();
			Grid.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 90 });
			Grid.SetRows(GridRows(2));
			TComponentPtr<TForm> Host;
			TDesignSurface* Surface = nullptr;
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
			}
			else
				Root->Realize();
			unsigned Receipts = 0;
			if (Handled)
				App.GetOnDeferredFailure().BindRuntime(Host ? *Host : *Root,
					[&](std::exception_ptr Error, TDeferredFailureSource Source)
					{
						++Receipts;
						CHECK(Error && Source == TDeferredFailureSource::Layout);
						CHECK(Grid.GetDivider() == 147);
						const bool Present = Grid.HandleAllocated(), Pending = Grid.GetLayoutPending();
						std::printf("7Q_GRID_FAILURE_CALLBACK mode=%u present=%d public_pending=%d\n", static_cast<unsigned>(Mode.GetCreationMode()),
							Present, Pending);
						if (Mode.GetCreationMode() == TCreationMode::Runtime)
						{
							CHECK(Present);
							CHECK(Pending);
						}
						else
						{
							CHECK(!Present);
							CHECK(!Pending);
						}
					});
			const auto Window = Grid.GetHandle();
			Grid.Fail = true;
			Grid.SetDivider(147);
			const auto Failed = Detail::TLayoutTestAccess::FailureState(Grid);
			std::printf("7Q_GRID_INTRINSIC_FAILURE mode=%u handled=%d divider=%d receipts=%u pending=%d queued=%d status=%u fatal=%d\n",
				static_cast<unsigned>(Mode.GetCreationMode()), Handled, Grid.GetDivider(), Receipts, Failed.Pending, Failed.Queued,
				static_cast<unsigned>(Failed.Status), App.GetLastException() != nullptr);
			CHECK(Grid.GetDivider() == 147);
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
				CHECK(Grid.GetHandle() == Window);
			else
				CHECK(!Root->HandleAllocated() && !Grid.HandleAllocated());
			CHECK(Failed.Pending && Failed.Quiescent);
			CHECK(App.GetLastDeferredFailure() && App.GetLastDeferredFailure()->Source == TDeferredFailureSource::Layout);
			Grid.Fail = false;
			if (Handled)
			{
				CHECK(Receipts == 1 && !App.GetLastException());
				Grid.SetDivider(148);
				if (Surface)
					Surface->RefreshView();
				auto& PumpHost = Host ? *Host : *Root;
				Detail::TFormTestAccess::WithPump(
					PumpHost,
					+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
					{
						auto& C = *static_cast<TPropertyGrid*>(Data);
						int Quit = 0;
						while (C.GetLayoutPending())
							CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
					},
					&Grid);
				CHECK(Grid.GetDivider() == 148 && Grid.HandleAllocated() && !Grid.GetLayoutPending());
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
					CHECK(Grid.GetHandle() == Window);
				CHECK(Receipts == 1 && !App.GetLastException());
			}
			else
			{
				CHECK(App.GetLastException() != nullptr);
				Callbacks.ExpectReported(App.GetLastException());
			}
			if (Surface)
				Surface->Detach();
		}
}
