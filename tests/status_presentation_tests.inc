#define FOOTER_CHECK(E)                                                                                                                              \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void ShellFooterGeometry()
{
	TFixture F;
	auto& S = *F.Shell;
	auto Edit = F.Session().BeginEdit("Footer geometry fixture");
	const auto Button = Edit.Insert("TButton", F.Root(), F.Root(), "SizedButton", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TButton::StaticClass().FindDefault("Geometry")));
				Geometry.Width = 140;
				Geometry.Height = 46;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Combo = Edit.Insert("TComboBox", F.Root(), F.Root(), "IntrinsicCombo", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TComboBox::StaticClass().FindDefault("Geometry")));
				Geometry.Width = 140;
				Geometry.Position.Y = 70;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Splitter = Edit.Insert("TSplitter", F.Root(), F.Root(), "SizedSplitter", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TSplitter::StaticClass().FindDefault("Geometry")));
				Geometry.Width = 12;
				Geometry.Height = 90;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Data = Edit.Insert("TComponent", F.Root(), {}, "FooterData", false);
	FOOTER_CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	auto& Bar = F.Control<TStatusBar>("StatusBar");
	FOOTER_CHECK(Bar.GetPanelCount() == 4);
	const auto Check = [&](const std::string& Id, bool Intrinsic = false)
	{
		F.Select(Id);
		Access::Settle(S);
		const auto Object = Access::Preview(S).GetReference<TWinControl>(Id);
		FOOTER_CHECK(Object && Object.Get()->GetNativeBounds());
		const auto Assigned = *Object.Get()->GetNativeBounds();
		const auto Dpi = Access::Canvas(S).GetWindowDpi().value();
		const auto Position = PixelsToLogical(TPixelPoint{ Assigned.Left, Assigned.Top }, Dpi);
		const auto Extent = PixelsToLogical(TPixelSize{ Assigned.Width, Assigned.Height }, Dpi);
		const auto& Component = Node(F.Snapshot().GetDocument(), Id);
		const auto Configured = std::get<TControlGeometry>(Value(Component, "Geometry"));
		FOOTER_CHECK(std::get<TChildGeometry>(Configured).Height.has_value() != Intrinsic);
		const auto Expected = std::to_wstring(Position.X) + L", " + std::to_wstring(Position.Y) + L"  " + std::to_wstring(Extent.Width) +
			L" \u00d7 " + std::to_wstring(Extent.Height);
		if (Bar.GetPanel(2).Text != Expected)
			std::printf("FOOTER_GEOMETRY id=%s expected=[%ls] actual=[%ls]\n", Id.c_str(), Expected.c_str(), Bar.GetPanel(2).Text.c_str());
		FOOTER_CHECK(Bar.GetPanel(2).Text == Expected && Bar.GetPanel(1).Text.find(L"×") == std::wstring::npos);
		const auto Dc = GetDC(Bar.GetHandle());
		FOOTER_CHECK(Dc);
		const auto Old = SelectObject(Dc, reinterpret_cast<HFONT>(NativeSendMessage(Bar.GetHandle(), WM_GETFONT, 0, 0)));
		SIZE Text{};
		const bool Measured = GetTextExtentPoint32W(Dc, Expected.data(), static_cast<int>(Expected.size()), &Text) != FALSE;
		SelectObject(Dc, Old);
		ReleaseDC(Bar.GetHandle(), Dc);
		FOOTER_CHECK(Measured);
		const auto Geometry = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(2).value());
		FOOTER_CHECK(Geometry.right - Geometry.left >= Text.cx + 2);
		RECT Client{};
		FOOTER_CHECK(GetClientRect(Bar.GetHandle(), &Client));
		RECT Previous{};
		for (std::size_t I = 0; I < 4; ++I)
		{
			const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(I).value());
			FOOTER_CHECK(R.left >= Previous.right && R.right >= R.left && R.right <= Client.right && R.bottom <= Client.bottom);
			Previous = R;
		}
		const auto Hint = Dcl::Detail::PixelBoundsToRect(Bar.GetPanelRect(3).value());
		FOOTER_CHECK(Hint.right - Hint.left >= 100);
	};
	Check(Button);
	Check(Combo, true);
	Check(Splitter);
	for (const auto Align : { TAlign::Top, TAlign::Client })
	{
		auto E = F.Session().BeginEdit("Assigned footer size");
		E.SetProperties(Button, std::array{ TFormProperty("Align", static_cast<std::int64_t>(Align)) });
		FOOTER_CHECK(F.Session().Commit(std::move(E)));
		Access::Settle(S);
		Check(Button);
		F.Click(K::Undo);
		Access::Settle(S);
		Check(Button);
		F.Click(K::Redo);
		Access::Settle(S);
		Check(Button);
	}
	for (const POINT Dimensions : std::array<POINT, 2>{ { { 960, 600 }, { 1280, 800 } } })
	{
		auto Geometry = std::get<TFormGeometry>(S.GetGeometry());
		Geometry.ClientSize = PixelsToLogical(TPixelSize{ static_cast<int>(Dimensions.x), static_cast<int>(Dimensions.y) }, *S.GetWindowDpi());
		S.SetGeometry(Geometry);
		Access::Settle(S);
		Check(Button);
		Check(Combo, true);
	}
	F.Select(Data);
	Access::Settle(S);
	FOOTER_CHECK(Bar.GetPanel(2).Text == L"Nonvisual");
	F.Session().Select(std::array<std::string_view, 2>{ Button, Data });
	Access::Settle(S);
	FOOTER_CHECK(Bar.GetPanel(1).Text == L"2 components selected" && Bar.GetPanel(2).Text.empty());
	F.Select(Button);
	Access::FailPreview(S);
	F.Click(K::RetryPreview);
	Access::Settle(S);
	FOOTER_CHECK(!Access::Preview(S) && Bar.GetPanel(2).Text == L"Unavailable");
	F.Click(K::RetryPreview);
	Access::Settle(S);
	Check(Button);
	FOOTER_CHECK(!F.App.GetLastException());
	std::puts(
		"7S_FOOTER panels=4 none_top_client_combo_splitter=1 assigned=native intrinsic_config_axes_only=1 resize_undo=1 measured_constrained=1 multi_count_only=1 unavailable=1");
}

void ShellStatusContexts()
{
	TFixture F;
	auto& S = *F.Shell;
	F.Place();
	Access::Settle(S);
	const auto Button = Access::Selected(S), Root = F.Root();
	auto& Tools = F.Control<TToolBar>("Toolbar");
	const auto Hot = [&](int Index)
	{
		NativeSendMessage(Tools.GetHandle(), TB_SETHOTITEM, static_cast<WPARAM>(Index), 0);
	};
	FOOTER_CHECK(!Tools.GetHotItem() && NativeSendMessage(Tools.GetHandle(), TB_GETHOTITEM, 0, 0) == -1);
	F.Click(K::Pointer);
	if (F.Status() != L"Pointer selected.")
	{
		const auto Actual = F.Status();
		Access::PrintStatusFailure(S, false, true, Actual);
		const auto HotItem = Tools.GetHotItem();
		std::fprintf(stderr, "STATUS_CONTEXT_POINTER native=[%ls] canonical=[%ls] hot=%lld native_hot=%lld toolbox=[%s] armed=[%s]\n", Actual.c_str(),
			F.Control<TStatusBar>("StatusBar").GetPanel(3).Text.c_str(), HotItem ? static_cast<long long>(*HotItem) : -1,
			static_cast<long long>(NativeSendMessage(Tools.GetHandle(), TB_GETHOTITEM, 0, 0)),
			std::string(F.Control<TListView>("Toolbox").GetSelectedKey()).c_str(), std::string(Access::Armed(S)).c_str());
		Access::PrintListGateState(S);
		TToolbarHotReceipt::Print(Tools.GetHandle());
	}
	FOOTER_CHECK(F.Status() == L"Pointer selected.");
	Hot(0);
	FOOTER_CHECK(F.Status() == L"Create a new form");
	Hot(-1);
	FOOTER_CHECK(F.Status() == L"Pointer selected.");
	F.Session().Select(std::array<std::string_view, 1>{ Root });
	Access::Settle(S);
	FOOTER_CHECK(F.Status().find(L"selected.") != std::wstring::npos && F.Status() != L"Pointer selected.");
	F.Click(K::Pointer);
	F.Select(Button);
	Access::Settle(S);
	FOOTER_CHECK(F.Status() != L"Pointer selected.");
	F.Select(Root);
	F.Click(K::Pointer);
	F.Pointer(Button, 10, 10);
	Access::Settle(S);
	FOOTER_CHECK(Access::Selected(S) == Button && F.Status() != L"Pointer selected.");
	F.Click(K::Pointer);
	auto Edit = F.Session().BeginEdit("Expire footer notice");
	Edit.SetProperties(Button, std::array{ TFormProperty("Caption", std::string("Current document context")) });
	FOOTER_CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	FOOTER_CHECK(F.Status() != L"Pointer selected.");
	F.Click(K::Pointer);
	F.Click(K::Undo);
	Access::Settle(S);
	FOOTER_CHECK(F.Status() != L"Pointer selected.");
	DesignerToolboxInput(S, "TButton");
	FOOTER_CHECK(F.Status().find(L"armed.") != std::wstring::npos);
	F.Session().Select(std::array<std::string_view, 1>{ Root });
	Access::Settle(S);
	FOOTER_CHECK(F.Status().find(L"armed.") != std::wstring::npos);
	F.Click(K::Pointer);
	F.Select(Button);
	F.Type("Geometry.width", L"invalid current width");
	F.Commit();
	const auto Error = F.Status();
	FOOTER_CHECK(Error.find(L"Width") != std::wstring::npos && Access::StatusIsError(S));
	Hot(0);
	FOOTER_CHECK(F.Status() == Error);
	F.Cancel();
	FOOTER_CHECK(!Access::StatusIsError(S) && F.Status() == L"Create a new form");
	Hot(-1);
	Access::FailPreview(S);
	F.Click(K::RetryPreview);
	Access::Settle(S);
	FOOTER_CHECK(F.Status().find(L"Preview unavailable") != std::wstring::npos && Access::StatusIsError(S));
	Hot(0);
	F.Session().Select(std::array<std::string_view, 1>{ Root });
	Access::Settle(S);
	FOOTER_CHECK(F.Status().find(L"Preview unavailable") != std::wstring::npos && Access::StatusIsError(S));
	F.Click(K::RetryPreview);
	Access::Settle(S);
	FOOTER_CHECK(!Access::StatusIsError(S) && F.Status() == L"Create a new form");
	Hot(-1);
	F.Select(Button);
	Access::Settle(S);
	const auto Before = Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars);
	const auto Snapshot = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto ObserveActions = [&](const char* Phase)
	{
		for (std::size_t I = 0; I < Tools.GetItemCount(); ++I)
			if (const auto Action = Tools.GetItem(I).GetAction())
				std::printf("STATUS_CONTEXT_ACTION phase=%s item=%zu action=%llu enabled=%d checked=%d caption=[%ls]\n", Phase, I,
					static_cast<unsigned long long>(Action.GetIdentity()), Action.Get()->GetEnabled(), Action.Get()->GetChecked(),
					std::wstring(Action.Get()->GetCaption()).c_str());
	};
	const auto ObserveBoundary = [&](const char* Phase)
	{
		const auto Record = F.App.GetLastDeferredFailure();
		bool Injected = false;
		if (Record && Record->Exception)
			try
			{
				std::rethrow_exception(Record->Exception);
			}
			catch (const std::runtime_error& E)
			{
				Injected = std::string_view(E.what()) == "Injected native bar operation failed.";
			}
			catch (...)
			{
			}
		std::printf(
			"STATUS_CONTEXT_BOUNDARY phase=%s receipts=%llu toolbar=%d hwnd=%p error=%d status=[%ls] source=%d recorded=%d injected=%d fatal=%d document_same=%d history=%zu selected=[%s]\n",
			Phase, static_cast<unsigned long long>(Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars)), Tools.HandleAllocated(),
			Tools.GetHandle(), Access::StatusIsError(S), F.Status().c_str(), Record ? static_cast<int>(Record->Source) : -1,
			Record && Record->Exception, Injected, F.App.GetLastException() != nullptr, &F.Snapshot().GetDocument() == &Snapshot.GetDocument(),
			F.Session().GetUndoCount(), std::string(Access::Selected(S)).c_str());
	};
	const auto BeforeView = Detail::TBarTestAccess::InstalledView(Tools);
	ObserveActions("before");
	ObserveBoundary("before");
	Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
	F.Select(Root);
	ObserveActions("after");
	ObserveBoundary("after");
	const auto Retired = Detail::TBarTestAccess::InstalledView(Tools);
	const auto Failure = F.App.GetLastDeferredFailure();
	bool Injected = false;
	if (Failure && Failure->Exception)
		try
		{
			std::rethrow_exception(Failure->Exception);
		}
		catch (const std::runtime_error& E)
		{
			Injected = std::string_view(E.what()) == "Injected native bar operation failed.";
		}
		catch (...)
		{
		}
	FOOTER_CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars) == Before + 1 && Failure &&
		Failure->Source == TDeferredFailureSource::ToolBars && Injected);
	FOOTER_CHECK(!Tools.HandleAllocated() && !Retired.Window && !Retired.InstalledMembers);
	FOOTER_CHECK(Access::StatusIsError(S) && Access::Selected(S) == Root && !F.App.GetLastException());
	FOOTER_CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History);

	F.Select(Button);
	const auto Recovered = Detail::TBarTestAccess::InstalledView(Tools);
	FOOTER_CHECK(Access::Selected(S) == Button && !Access::StatusIsError(S));
	FOOTER_CHECK(Tools.HandleAllocated() && Recovered.Window == Tools.GetHandle() && Recovered.Window != BeforeView.Window &&
		Recovered.NativeGeneration > BeforeView.NativeGeneration && Recovered.Entries && Recovered.InstalledMembers &&
		Recovered.InstalledMembers == Recovered.CanonicalMembers && !Recovered.Completing);
	F.Select(Root);
	const auto RootView = Detail::TBarTestAccess::InstalledView(Tools);
	FOOTER_CHECK(RootView.Window == Recovered.Window && RootView.NativeGeneration == Recovered.NativeGeneration);
	FOOTER_CHECK(RootView.Entries && RootView.InstalledMembers && RootView.InstalledMembers == RootView.CanonicalMembers && !RootView.Completing);
	FOOTER_CHECK(!Access::StatusIsError(S) && Access::Selected(S) == Root && !F.App.GetLastException());
	const auto Diagnostic = Access::DeferredDetails(S);
	FOOTER_CHECK(!Diagnostic.empty());
	FOOTER_CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History);
	DeferredDesignerPump(S,
		[&]
		{
			return Tools.HandleAllocated() && !Access::StatusIsError(S);
		});
	const auto Quiet = Detail::TBarTestAccess::InstalledView(Tools);
	const auto Retained = F.App.GetLastDeferredFailure();
	FOOTER_CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars) == Before + 1 && Retained && Retained->Source == Failure->Source &&
		Retained->Exception == Failure->Exception);
	FOOTER_CHECK(Quiet.Window == Recovered.Window && Quiet.NativeGeneration == Recovered.NativeGeneration && Quiet.Entries == RootView.Entries &&
		Quiet.InstalledMembers == RootView.InstalledMembers && !Quiet.Completing);
	FOOTER_CHECK(Access::DeferredDetails(S) == Diagnostic && !Access::StatusIsError(S) && !F.App.GetLastException());
	FOOTER_CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History);
	std::puts(
		"STATUS_CONTEXT_SYNCHRONOUS_RECOVERY receipt=1 original=1 fresh_installed=1 error_retired=1 root_selected=1 document_history_unchanged=1 quiet_pump=1 no_replay=1");
	std::puts(
		"7S_STATUS_CONTEXT programmatic_browser_canvas_selection=1 content_undo_tool_context=1 hover_restore=1 grid_preview_errors_survive_hover=1 native_error_retires_on_recovery=1 details_retained=1");
}

#undef FOOTER_CHECK
