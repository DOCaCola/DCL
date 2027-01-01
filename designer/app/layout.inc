namespace
{
	// The message font at 96 DPI in bold, used for the property name above its description.
	TFontValue BoldMessageFont()
	{
		NONCLIENTMETRICSW Metrics{};
		Metrics.cbSize = sizeof(Metrics);
		if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, 96))
		{
			throw std::system_error(GetLastError(), std::system_category(), "Designer message font");
		}
		TExplicitFont Font;
		Font.Family = Metrics.lfMessageFont.lfFaceName;
		Font.PointSize64 = MulDiv(std::abs(Metrics.lfMessageFont.lfHeight), 72 * 64, 96);
		Font.Weight = FW_BOLD;
		return Font;
	}
}

class TDesignerPane final : public TPanel
{
public:
	TDesignerPane(TConstructionKey Key, TDesignerShell& Shell)
		: TPanel(Key)
		, Shell_(Shell)
	{
		InitializeShowCaption(false);
	}

protected:
	void Resize(TPixelSize) override
	{
		Detail::FrameworkCallback(
			[&]
			{
				if (auto* Shell = Shell_.Get())
					Shell->RequestLayoutRebind();
			});
	}

private:
	TComponentRef<TDesignerShell> Shell_;
};

class TDesignerSplitter final : public TSplitter
{
public:
	TDesignerSplitter(TConstructionKey Key, TDesignerShell& Shell)
		: TSplitter(Key)
		, Shell_(Shell)
	{
	}

protected:
	void BeginResize() override
	{
		if (auto* Shell = Shell_.Get())
		{
			Shell->Attempt();
			Shell->DrainAdornment();
		}
	}

	void ApplyExtent(int Value) override
	{
		if (auto* Shell = Shell_.Get())
		{
			Shell->Attempt();
			Shell->CoordinateLayout(
				[&]
				{
					TSplitter::ApplyExtent(Value);
				});
		}
	}

	bool Input(const TCustomInput& Value) override
	{
		const TComponentRef<TDesignerSplitter> Self(*this);
		const auto Shell = Shell_;
		const auto Result = TSplitter::Input(Value);
		if (Self && Shell && !GetIsResizing())
			Shell.Get()->SignalProbeReady();
		return Result;
	}

private:
	TComponentRef<TDesignerShell> Shell_;
};

void TDesignerShell::CreateLayout()
{
	const auto Panel = [&](const char* Name, TWinControl& Parent, TAlign Align, int Extent = 0, int Min = 0) -> TPanel&
	{
		auto& P = Create<TDesignerPane>(*this);
		P.Name = Name;
		P.Parent = &Parent;
		P.SetGeometry(TChildGeometry{ { 0, 0 }, Extent, Extent });
		P.Align = Align;
		if (Align == TAlign::Left || Align == TAlign::Right)
			P.MinWidth = Min;
		else if (Align == TAlign::Top || Align == TAlign::Bottom)
			P.MinHeight = Min;
		return P;
	};
	// Every tool uses the same content inset below its caption bar.
	const TInsets PaneInsets{ 8, 4, 8, 8 };
	// A tool docks into the body, which draws its caption bar, pin and close button.
	const auto Tool = [&](const char* Name, std::wstring_view Caption, int Width, int Height) -> TPanel&
	{
		auto& Result = Panel(Name, *Body_, TAlign::None);
		Result.Caption = Caption;
		Result.DragKind = TDragKind::Dock;
		Result.LRDockWidth = Width;
		Result.TBDockHeight = Height;
		return Result;
	};
	Body_ = &Panel("Body", *this, TAlign::Client);
	Body_->DockSite = true;
	Body_->UseDockManager = true;
	// The design surface is the body's document area; the tools dock around it.
	Centre_ = &Panel("CentrePane", *Body_, TAlign::Client);
	Centre_->MinWidth = 360;
	Tools_[0] = &Tool("ToolboxPane", L"Toolbox", 240, 0);
	ToolboxDetails_ = &Panel("ToolboxDetails", *Tools_[0], TAlign::Bottom, 96);
	ToolboxDetails_->SetPadding(TInsets{ 4, 4, 4, 0 });
	ToolboxDetails_->Visible = false;
	ToolboxName_ = &Label("ToolboxName", L"", *ToolboxDetails_, 17);
	ToolboxType_ = &Label("ToolboxType", L"", *ToolboxDetails_, 17);
	ToolboxType_->SetTextColor(TSystemColor::GrayText);
	ToolboxType_->LayoutOrder = 1;
	ToolboxTags_ = &Create<TLinkLabel>();
	ToolboxTags_->Name = "ToolboxTags";
	ToolboxTags_->Parent = ToolboxDetails_;
	ToolboxTags_->SetGeometry(TChildGeometry{ { 0, 0 }, 0, 25 });
	ToolboxTags_->Align = TAlign::Top;
	ToolboxTags_->LayoutOrder = 2;
	ToolboxTags_->GetOnLinkClick().BindRuntime(*this,
		[this](TComponent&, const std::wstring& Id, TSysLinkType)
		{
			const auto& Tags = ComponentCatalog_.Find(ArmedClass_).Tags;
			ToolboxFilter_->SetText(L"#" + Tags.at(std::stoul(Id)));
		});
	ToolboxKeywords_ = &Label("ToolboxKeywords", L"", *ToolboxDetails_, 32);
	ToolboxKeywords_->Align = TAlign::Client;
	ToolboxKeywords_->SetTextColor(TSystemColor::GrayText);
	Tools_[1] = &Tool("ComponentsPane", L"Components", 0, 240);
	Tools_[2] = &Tool("InspectorPane", L"Inspector", 300, 0);
	Tools_[3] = &Tool("TrayPane", L"Component tray", 0, 112);
	for (auto* Pane : { Tools_[0], Tools_[1], Tools_[3] })
		Pane->SetPadding(PaneInsets);
	// A panel drawn as a one-pixel frame line around its single client child.
	const auto Frame = [&](const char* Name, TWinControl& Parent) -> TPanel&
	{
		auto& Result = Panel(Name, Parent, TAlign::Client);
		Result.SetBackgroundColor(TSystemColor::Shadow);
		Result.SetPadding(TInsets{ 1, 1, 1, 1 });
		return Result;
	};
	DescriptionPane_ = &Panel("DescriptionPane", *Tools_[2], TAlign::Bottom, 96, 64);
	DescriptionPane_->SetPadding(TInsets{ 8, 0, 8, 8 });
	auto& DescriptionBody = Panel("DescriptionBody", Frame("DescriptionFrame", *DescriptionPane_), TAlign::Client);
	DescriptionBody.SetPadding(TInsets{ 4, 3, 4, 2 });
	DescriptionLabel_ = &Label("DescriptionLabel", L"", DescriptionBody);
	Description_ = &Create<TTextEdit>();
	Description_->Name = "DescriptionText";
	Description_->Parent = &DescriptionBody;
	Description_->Multiline = true;
	Description_->ReadOnly = true;
	Description_->VerticalScroll = true;
	Description_->AutoHideVerticalScroll = true;
	Description_->Border = false;
	Description_->SetBackgroundColor(TSystemColor::ControlFace);
	Description_->SetText(L"Select a property to see its description.");
	Description_->Align = TAlign::Client;
	Inspector_ = &Panel("InspectorHost", *Tools_[2], TAlign::Client);
	Inspector_->SetPadding(TInsets{ 8, 4, 8, 0 });
	InspectorContent_ = &Panel("InspectorContent", *Inspector_, TAlign::Client);
	InspectorToolbar_ = &Create<TToolBar>();
	InspectorToolbar_->SetTabStop(true);
	InspectorToolbar_->Name = "InspectorToolbar";
	InspectorToolbar_->Parent = InspectorContent_;
	InspectorToolbar_->Align = TAlign::Top;
	// No authored height: the toolbar is as tall as its buttons.
	InspectorToolbar_->SetGeometry(TChildGeometry{ { 0, 0 }, 200, 0 });
	// The view switches use the system toolbar look with two pixels of space
	// around them, apart from the component selector and the grid.
	InspectorToolbar_->Margins = TInsets{ 2, 2, 0, 2 };
	InspectorToolbar_->AlignWithMargins = true;
	using G = Detail::TCommandGlyph;

	struct TInspectorTool
	{
		G Glyph;
		const wchar_t* Caption;
		const wchar_t* Hint;
	};

	const std::array InspectorTools{ TInspectorTool{ G::Categorized, L"Categorized", L"Group the properties by category" },
		TInspectorTool{ G::Alphabetical, L"Alphabetical", L"Sort the properties alphabetically" },
		TInspectorTool{ G::PropertiesPage, L"Properties", L"Show the properties" }, TInspectorTool{ G::EventsPage, L"Events", L"Show the events" } };
	for (std::size_t I = 0; I < InspectorTools.size(); ++I)
	{
		if (I == 2)
			InspectorToolbar_->AddItem(TToolBarButtonStyle::Separator);
		auto& Item = InspectorToolbar_->AddItem(TToolBarButtonStyle::CheckGroup);
		const auto& Entry = InspectorTools[I];
		Item.SetLocalPresentation(TToolBarButtonStyle::CheckGroup, Entry.Caption, Entry.Hint, static_cast<int>(Entry.Glyph), true, false);
		InspectorTools_[I] = &Item;
	}
	InspectorTools_[0]->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			SetInspectorSort(TPropertySort::Categorized);
		});
	InspectorTools_[1]->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			SetInspectorSort(TPropertySort::Alphabetical);
		});
	InspectorTools_[2]->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ShowInspectorPage(false);
		});
	InspectorTools_[3]->GetOnClick().BindRuntime(*this,
		[this](TComponent&)
		{
			ShowInspectorPage(true);
		});
	auto& GridFrame = Frame("InspectorFrame", *InspectorContent_);
	PropertiesGrid_ = &Create<TDesignerPropertyGrid>(*this);
	PropertiesGrid_->Name = "PropertiesGrid";
	PropertiesGrid_->Parent = &GridFrame;
	PropertiesGrid_->Align = TAlign::Client;
	PropertiesGrid_->MinHeight = 48;
	EventsGrid_ = &Create<TDesignerPropertyGrid>(*this);
	EventsGrid_->Name = "EventsGrid";
	// The frame shows one grid at a time as its client.
	EventsGrid_->Visible = false;
	EventsGrid_->Parent = &GridFrame;
	EventsGrid_->Align = TAlign::Client;
	EventsGrid_->MinHeight = 48;
	SyncInspectorToolbar();
	Viewport_ = &Panel("CanvasViewport", *Centre_, TAlign::Client);
	Viewport_->MinHeight = 240;
	DescriptionSplitter_ = &Create<TDesignerSplitter>(*this);
	DescriptionSplitter_->Name = "DescriptionSplitter";
	DescriptionSplitter_->Caption = L"DescriptionSplitter";
	DescriptionSplitter_->Parent = Tools_[2];
	DescriptionSplitter_->Align = TAlign::Bottom;
	DescriptionSplitter_->LayoutOrder = 1;
	DescriptionSplitter_->ControlId = 0x0700;
}

void TDesignerShell::DeclareShellOrder()
{
	const auto Order = [](TWinControl& Parent, std::initializer_list<TWinControl*> Children)
	{
		std::vector<TComponentRef<TControl>> Siblings;
		Siblings.reserve(Children.size());
		// The native sibling list is front-to-back; DCL visual order is back-to-front.
		for (auto* Child : Children)
		{
			Child->SetTabOrder(Siblings.size());
			Siblings.emplace_back(*Child);
		}
		std::ranges::reverse(Siblings);
		Parent.ReorderControls(Siblings);
	};
	Order(*this, { MainMenuBar_, ToolbarTray_, Body_, StatusBar_ });
	OrderTools();
	Order(*Tools_[0], { ToolboxFilter_, Toolbox_, ToolboxDetails_ });
	Order(*ToolboxDetails_, { ToolboxName_, ToolboxType_, ToolboxTags_, ToolboxKeywords_ });
	Order(*Tools_[1], { BrowserProjection_, Components_ });
	Order(*Viewport_, { Canvas_, PreviewState_, CanvasScrollBars_[0], CanvasScrollBars_[1] });
	Order(*Tools_[2], { Inspector_, DescriptionSplitter_, DescriptionPane_ });
	Order(*InspectorContent_, { ComponentSelector_, InspectorToolbar_, PropertiesGrid_->GetParent() });
	Order(*DescriptionLabel_->GetParent(), { DescriptionLabel_, Description_ });
	const auto Rank = [](int Value, std::initializer_list<TControl*> Controls)
	{
		for (auto* Control : Controls)
			Control->LayoutOrder = Value;
	};
	Rank(0, { DescriptionLabel_, ComponentSelector_ });
	Rank(1, { ToolboxFilter_, Toolbox_, BrowserProjection_, Components_, InspectorToolbar_, Description_, Tray_, Canvas_ });
}

// The body's children follow the default layout order, so keyboard navigation
// visits the docked tools from left to right whatever their docking order was.
void TDesignerShell::OrderTools()
{
	std::vector<TComponentRef<TControl>> Children;
	for (auto* Child : { Tools_[0], Tools_[1], Centre_, Tools_[3], Tools_[2] })
	{
		if (Child->GetParent() == Body_)
		{
			Child->SetTabOrder(Children.size());
			Children.emplace_back(*Child);
		}
	}
	// The native sibling list is front-to-back; DCL visual order is back-to-front.
	std::ranges::reverse(Children);
	Body_->ReorderControls(Children);
}

void TDesignerShell::DockDefaultLayout()
{
	Tools_[3]->ManualDock(*Body_, TAlign::Bottom, Centre_);
	Tools_[0]->ManualDock(*Body_, TAlign::Left);
	Tools_[2]->ManualDock(*Body_, TAlign::Right);
	Tools_[1]->ManualDock(*Body_, TAlign::Bottom, Tools_[0]);
}

// A saved layout that cannot be read or no longer fits the designer's tools is
// reported in the status bar, and the default layout is used.
void TDesignerShell::RestoreLayout()
{
	try
	{
		const auto Saved = LayoutSettings_->Load();
		if (!Saved.empty())
			RestoreDockLayout(Saved);
	}
	catch (const std::exception&)
	{
		RestoreDockLayout(DefaultLayout_);
		Status(
			L"The saved window layout was not restored, so the default layout is used: " + ErrorText(std::current_exception()), TStatusKind::Error);
	}
	OrderTools();
}

void TDesignerShell::HideModuleTray()
{
	TrayWasVisible_ = Tools_[3]->GetVisible();
	Tools_[3]->Visible = false;
}

void TDesignerShell::ResetLayout()
{
	CoordinateLayout(
		[&]
		{
			RestoreDockLayout(DefaultLayout_);
			if (IsModule())
				HideModuleTray();
			OrderTools();
			DescriptionPane_->SetGeometry(TChildGeometry{ { 0, 0 }, 96, 96 });
			DescriptionPane_->Visible = true;
			DescriptionSplitter_->Visible = true;
		});
}

void TDesignerShell::SaveLayout()
{
	try
	{
		if (IsModule())
			Tools_[3]->Visible = TrayWasVisible_;
		LayoutSettings_->Save(SaveDockLayout());
	}
	catch (const std::exception&)
	{
		MessageDialog_->Caption = L"Direct Component Library Designer";
		MessageDialog_->Title = L"The window layout was not saved";
		MessageDialog_->Text = ErrorText(std::current_exception());
		MessageDialog_->MainIcon = TTaskDialogIcon::Error;
		{
			TModalCommandScope Modal(*this);
			MessageDialog_->Execute(*this);
		}
		CheckLive();
	}
}

// The menu row of the command band, as tall as a compact toolbar button.
constexpr int MenuBarHeight = 24;

void TDesignerShell::InitializeLayout()
{
	auto MenuGeometry = std::get<TChildGeometry>(MainMenuBar_->GetGeometry());
	MenuGeometry.Height = MenuBarHeight;
	MainMenuBar_->SetGeometry(MenuGeometry);
	MainMenuBar_->LayoutOrder = 0;
	ToolbarTray_->Align = TAlign::Top;
	StatusBar_->Align = TAlign::Bottom;
	auto ToolGeometry = std::get<TChildGeometry>(Toolbar_->GetGeometry());
	ToolGeometry.Height = 0;
	Toolbar_->SetGeometry(ToolGeometry);
	// One row of the tray holds the toolbar band.
	auto TrayGeometry = std::get<TChildGeometry>(ToolbarTray_->GetGeometry());
	TrayGeometry.Height = ToolbarTray_->GetRowSize();
	ToolbarTray_->SetGeometry(TrayGeometry);
	// The menu row sits above the toolbar tray in the command band.
	ToolbarTray_->LayoutOrder = 1;
	StatusBar_->LayoutOrder = -1;
	SetGeometry(TFormGeometry{ { 30, 30 }, { 1280, 800 } });
	LayoutReady_ = true;
	CoordinateLayout();
	DescriptionSplitter_->SetPanes(TComponentRef<TControl>(*DescriptionPane_), TComponentRef<TControl>(*Inspector_));
	CoordinateLayout(
		[&]
		{
			DockDefaultLayout();
			OrderTools();
			DefaultLayout_ = SaveDockLayout();
			RestoreLayout();
			if (IsModule())
				HideModuleTray();
		});
	LayoutPending_ = false;
	RestoreQueued_ = false;
	RestorePending_ = true;
}

void TDesignerShell::MeasureLayout()
{
	if (!Toolbar_->HandleAllocated())
		return;
	RECT Available{};
	if (!GetClientRect(GetHandle(), &Available))
		throw std::system_error(GetLastError(), std::system_category(), "Designer client size");
	const auto Minimum = GetMinimumClientPixelSize().value();
	if (Available.right < Minimum.Width || Available.bottom < Minimum.Height)
		return;
	Toolbar_->AutoSize();
	CheckLive();
	StatusDirty_ = true;
	Tools_[0]->MinWidth = 180;
	Tools_[1]->MinWidth = 180;
	Tools_[1]->MinHeight = 120;
	Tools_[2]->MinWidth = 240;
	Tools_[3]->MinHeight = 80;
	Centre_->MinWidth = 360;
	DescriptionPane_->MinHeight = 64;
	Viewport_->MinHeight = 240;
	DescriptionSplitter_->MinWidth = 5;
	DescriptionSplitter_->MinHeight = 5;
	auto SplitGeometry = std::get<TChildGeometry>(DescriptionSplitter_->GetGeometry());
	SplitGeometry.Height = 5;
	DescriptionSplitter_->SetGeometry(SplitGeometry);
}

void TDesignerShell::CoordinateLayout(const std::function<void()>& Change)
{
	if (!LayoutReady_ || !HandleAllocated())
		return;
	if (CoordinatingLayout_)
	{
		RequestLayoutRebind();
		return;
	}
	TDispatchScope Dispatch(GetContext());
	CoordinatingLayout_ = true;

	struct TCoordinator
	{
		bool& Flag;

		~TCoordinator()
		{
			Flag = false;
		}
	} Coordinator{ CoordinatingLayout_ };

	{
		TVisualWork Work(Busy_, NativeAdornmentWork_);
		BeginLayoutUpdate();
		std::exception_ptr Failure;
		try
		{
			if (Change)
				Change();
			CheckLive();
			if (IsIconic(GetHandle()))
			{
				Canvas_->SuspendView();
				Scene_ = {};
			}
			else
				MeasureLayout();
		}
		catch (...)
		{
			Failure = std::current_exception();
		}
		try
		{
			EndLayoutUpdate();
		}
		catch (...)
		{
			if (!Failure)
				Failure = std::current_exception();
		}
		if (Failure)
		{
			LayoutFailed_ = true;
			LayoutPending_ = true;
			RestorePending_ = true;
			Scene_ = {};
			std::rethrow_exception(Failure);
		}
		LayoutFailed_ = false;
	}
	RequestLayoutRebind();
}

void TDesignerShell::RequestLayoutRebind()
{
	if (!LayoutReady_ || !Self_ || !HandleAllocated())
		return;
	LayoutPending_ = true;
	RestorePending_ = true;
	if (!Sizing_)
		QueueAdornment();
}

void TDesignerShell::Resize(TPixelSize)
{
	if (!LayoutReady_)
		return;
	const auto Work = [&]
	{
		Attempt();
		CoordinateLayout();
	};
	if (Detail::TCallbackFailureScope::HasCaller())
		Detail::FrameworkCallback(Work);
	else
		DeferredProjection(TDeferredFailureSource::Layout, Work);
}

void TDesignerShell::ChangeViewOrigin(TLogicalPoint Origin)
{
	Attempt();
	CoordinateLayout(
		[&]
		{
			Canvas_->SetViewOrigin(Origin);
		});
}

void TDesignerShell::SyncCanvasScroll()
{
	// The scroll bars reach from the initial view origin to the far edge of the form frame,
	// plus any offset that Reveal or an earlier scroll applied to the view origin.
	const auto Dpi = *Canvas_->GetWindowDpi();
	RECT Client{};
	if (!GetClientRect(Canvas_->GetHandle(), &Client))
		throw std::system_error(GetLastError(), std::system_category(), "Design canvas client size");
	const auto ViewExtent = PixelsToLogical(TPixelPoint{ Client.right, Client.bottom }, Dpi);
	TLogicalPoint Content{ 0, 0 };
	if (const auto Form = Canvas_->GetAttachedForm(); Form && Canvas_->IsViewActive())
	{
		RECT Frame{};
		if (!GetWindowRect(Form.Get()->GetHandle(), &Frame))
			throw std::system_error(GetLastError(), std::system_category(), "Design form frame");
		const auto Size = PixelsToLogical(TPixelPoint{ Frame.right - Frame.left, Frame.bottom - Frame.top }, Dpi);
		Content = { CanvasOrigin.X + Size.X + CanvasOrigin.X, CanvasOrigin.Y + Size.Y + CanvasOrigin.Y };
	}
	const auto Origin = Canvas_->GetViewOrigin();
	const std::array<int, 2> Offsets{ CanvasOrigin.X - Origin.X, CanvasOrigin.Y - Origin.Y };
	const std::array<int, 2> Extents{ Content.X, Content.Y };
	const std::array<int, 2> Pages{ ViewExtent.X, ViewExtent.Y };
	std::array<bool, 2> Shown{};
	for (std::size_t Axis = 0; Axis < 2; ++Axis)
	{
		auto& Bar = *CanvasScrollBars_[Axis];
		const auto Position = std::max(0, Offsets[Axis]);
		const auto Extent = std::max(Extents[Axis], Pages[Axis] + Position);
		Shown[Axis] = Extent > Pages[Axis];
		if (!Shown[Axis])
			continue;
		Bar.PageSize = 0;
		Bar.SetRange(0, Extent - 1, Position);
		Bar.PageSize = Pages[Axis];
		Bar.SmallChange = 16;
		Bar.LargeChange = std::max(16, Pages[Axis] - 16);
	}
	if (CanvasScrollBars_[0]->GetVisible() == Shown[0] && CanvasScrollBars_[1]->GetVisible() == Shown[1])
		return;
	CoordinateLayout(
		[&]
		{
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
				CanvasScrollBars_[Axis]->Visible = Shown[Axis];
		});
}

void TDesignerShell::ScrollCanvas(std::size_t Axis, int Position)
{
	auto Origin = Canvas_->GetViewOrigin();
	if (Axis == 0)
		Origin.X = CanvasOrigin.X - Position;
	else
		Origin.Y = CanvasOrigin.Y - Position;
	ChangeViewOrigin(Origin);
}

void TDesignerShell::SettleLayout()
{
	if (!LayoutPending_ || LayoutFailed_ || Sizing_ || CoordinatingLayout_ || GetLayoutPending())
		return;
	if (!IsIconic(GetHandle()) && Preview_ && !IsModule() && !Canvas_->IsViewActive())
		Canvas_->RefreshView();
	LayoutPending_ = false;
	RestorePending_ = true;
	SelectionStatusDirty_ = true;
	StatusDirty_ = true;
	++LayoutRestorations_;
}
