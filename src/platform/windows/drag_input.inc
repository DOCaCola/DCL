namespace Detail
{
	namespace
	{
		bool IsDragListBox(TControl& C)
		{
			const auto& Type = C.GetClassIdentity();
			return Type.IsA(TListBox::StaticIdentity()) || Type.IsA(TColorListBox::StaticIdentity());
		}

		bool ModifiedListPress(HWND W, WPARAM Keys)
		{
			return (Keys & (MK_SHIFT | MK_CONTROL)) && (GetWindowLongPtrW(W, GWL_STYLE) & (LBS_MULTIPLESEL | LBS_EXTENDEDSEL));
		}

		HWND DragWindow(TControl& C)
		{
			const auto* Native = TControlAccess::Window(C);
			return Native ? Native->GetHandle() : C.GetParent() ? C.GetParent()->GetHandle() : nullptr;
		}

		// A rectangle of a window's client area in screen coordinates.
		RECT ScreenRectOf(HWND Window, RECT Client)
		{
			MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&Client), 2);
			return Client;
		}

		// The screen rectangle of a control: the grip of a drag that starts on the control itself.
		RECT DragGrip(TControl& C)
		{
			if (auto* Native = TControlAccess::Window(C))
			{
				RECT R{};
				GetWindowRect(Native->GetHandle(), &R);
				return R;
			}
			const auto B = *C.GetNativeBounds();
			return ScreenRectOf(C.GetParent()->GetHandle(), { B.Left, B.Top, B.Left + B.Width, B.Top + B.Height });
		}

		TForm* DragOwner(TForm* F)
		{
			while (F && F->GetWindowOwnerReference())
				F = F->GetWindowOwnerReference().Get();
			return F;
		}

		TControl* DragHit(TWinControl& Parent, POINT P, TControl* Exclude)
		{
			RECT R{};
			if (&Parent == Exclude || !Parent.GetHandle() || !GetWindowRect(Parent.GetHandle(), &R) || !PtInRect(&R, P))
				return nullptr;
			for (std::size_t I = Parent.GetControlCount(); I > 0; --I)
			{
				auto& Child = Parent.GetControl(I - 1);
				if (&Child == Exclude || !Child.GetVisible() || !Child.GetEnabled() || !TDockingAccess::ShowsControl(Child))
					continue;
				if (auto* Native = TControlAccess::Window(Child))
				{
					if (auto* Hit = DragHit(*Native, P, Exclude))
						return Hit;
				}
				else if (const auto Bounds = Child.GetNativeBounds())
				{
					POINT Local = P;
					ScreenToClient(Parent.GetHandle(), &Local);
					RECT Area{ Bounds->Left, Bounds->Top, Bounds->Left + Bounds->Width, Bounds->Top + Bounds->Height };
					if (PtInRect(&Area, Local))
						return &Child;
				}
			}
			return &Parent;
		}

		void DragOver(TDragSession& Drag, TControl& Target, TDragState State)
		{
			auto& Obj = Drag.Object;
			Obj.Target = &Target;
			auto P = POINT{ Obj.ScreenPosition.X, Obj.ScreenPosition.Y };
			const HWND Window = DragWindow(Target);
			ScreenToClient(Window, &P);
			if (!TControlAccess::IsWindowed(Target))
			{
				const auto B = *Target.GetNativeBounds();
				P.x -= B.Left;
				P.y -= B.Top;
			}
			Obj.Position = PixelsToLogical(TPixelPoint{ P.x, P.y }, TDpi(GetDpiForWindow(Window)));
			TDragOverArgs Args{ Obj, State, Drag.Dock };
			if (Drag.ItemDrag)
			{
				Drag.Accepted = State != TDragState::Leave && Drag.ItemDrag->Over(Target, P);
				return;
			}
			if (Drag.Dock)
			{
				auto& Site = static_cast<TWinControl&>(Target);
				RECT R{};
				GetWindowRect(Window, &R);
				TDockSiteInfo Info{ Obj.Source, R, Obj.ScreenPosition, true };
				const auto Ref = TComponentRef<TWinControl>(Site);
				ApplicationCallback(
					[&]
					{
						Site.GetOnGetSiteInfo().Invoke(Info);
					});
				if (!Ref || !Drag.Source)
					return;
				Args.Accept = Info.CanDock && PtInRect(&Info.InfluenceRect, POINT{ Obj.ScreenPosition.X, Obj.ScreenPosition.Y });
				if (!Drag.Guided)
				{
					// Without guides the side nearest to the pointer within the neighbour, or the site, is chosen.
					if (auto* Neighbour = Drag.Beside.Get(); Neighbour && Neighbour->GetHostDockSite() == &Site)
					{
						if (const auto B = Neighbour->GetNativeBounds())
						{
							R = { B->Left, B->Top, B->Left + B->Width, B->Top + B->Height };
							MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&R), 2);
						}
					}
					const auto X = Obj.ScreenPosition.X, Y = Obj.ScreenPosition.Y;
					const auto Distance = std::min({ X - R.left, R.right - X, Y - R.top, R.bottom - Y });
					Obj.DockSide = Distance == X - R.left ? TAlign::Left
						: Distance == R.right - X         ? TAlign::Right
						: Distance == Y - R.top           ? TAlign::Top
														  : TAlign::Bottom;
				}
				Obj.DockRect = TDockingAccess::ManagesSite(Site) ? TDockingAccess::DropRect(Site, Obj.Source, Obj.DockSide, Drag.Beside.Get()) : R;
				ApplicationCallback(
					[&]
					{
						Site.GetOnDockOver().Invoke(Args);
					});
			}
			Drag.Accepted = Args.Accept && State != TDragState::Leave;
		}

		// The outline shows where the dragged tool goes: the accepted dock rectangle,
		// or the floating window when the drop is outside every site.
		void OutlineDrag(TNativeSession& Session, TDragSession& Drag, TControl* Target)
		{
			const auto Root = GetAncestor(Drag.Capture, GA_ROOT);
			if (!Drag.Dock || (Target && !Drag.Accepted))
			{
				Drag.Guides.Outline(Session, Root, nullptr);
				return;
			}
			if (Target)
			{
				Drag.Guides.Outline(Session, Root, &Drag.Object.DockRect);
				return;
			}
			auto& Tool = Drag.Object.Source;
			Drag.Object.DockRect = TDockingAccess::FloatRect(Tool, TDockingAccess::FloatBounds(Drag));
			Drag.Guides.Outline(Session, Root, &Drag.Object.DockRect);
		}

		void TrackDrag(TNativeSession& Session, const std::shared_ptr<TDragSession>& Drag, TPixelPoint Point, WPARAM Keys = 0)
		{
			struct TDragFailure
			{
				TNativeSession& Session;
				const std::shared_ptr<TDragSession>& Drag;
				int Uncaught = std::uncaught_exceptions();

				~TDragFailure()
				{
					if (std::uncaught_exceptions() == Uncaught || Session.Drag != Drag)
						return;
					Session.Drag.reset();
					if (GetCapture() == Drag->Capture)
						ReleaseCapture();
				}
			} Failure{ Session, Drag };

			Drag->Object.ScreenPosition = Point;
			if (!Drag->Started)
			{
				if (std::abs(std::int64_t{ Point.X } - Drag->Origin.X) < Drag->Threshold.Width &&
					std::abs(std::int64_t{ Point.Y } - Drag->Origin.Y) < Drag->Threshold.Height)
					return;
				Drag->Started = true;
				auto& C = *Drag->Source.Get();
				if (!Drag->ItemDrag)
					ApplicationCallback(
						[&]
						{
							(Drag->Dock ? C.GetOnStartDock() : C.GetOnStartDrag()).Invoke(Drag->Object);
						});
				if (Session.Drag != Drag || !Drag->Source)
					return;
			}
			TControl* Hit = nullptr;
			const POINT P{ Point.X, Point.Y };
			const auto At = GetAncestor(WindowFromPoint(P), GA_ROOT);
			const auto Own = GetAncestor(Drag->Capture, GA_ROOT);
			auto* Source = Drag->Source.Get();
			auto* SourceWindow = TControlAccess::Window(*Source);
			if (!SourceWindow)
				SourceWindow = Source->GetParent();
			auto* HiddenRoot = IsWindowVisible(Own) ? nullptr : DragOwner(TFormAccess::Physical(*SourceWindow));
			for (auto It = Session.Forms.rbegin(); It != Session.Forms.rend(); ++It)
			{
				const auto F = It->lock();
				if (!F || !F->Self || !F->Window)
					continue;
				const bool HiddenFamily = HiddenRoot && !IsWindowVisible(F->Window) && DragOwner(F->Self.Get()) == HiddenRoot;
				if (!HiddenFamily && F->Window != At && (F->Window != Own || IsWindowVisible(Own)))
					continue;
				if ((Hit = DragHit(*F->Self.Get(), P, Drag->Dock ? Drag->Source.Get() : nullptr)))
					break;
			}
			Drag->Beside = {};
			Drag->Guided = false;
			if (Drag->Dock)
			{
				TWinControl* Site = nullptr;
				while (Hit)
				{
					if (auto* Candidate = TControlAccess::Window(*Hit); Candidate && TDockingAccess::Accepts(*Candidate))
					{
						Site = Candidate;
						break;
					}
					if (Hit->GetHostDockSite())
						Drag->Beside = TComponentRef<TControl>(*Hit);
					Hit = Hit->GetParent();
				}
				if (Site && TDockingAccess::Guided(*Site))
				{
					// Over a managed site the guides choose the side; elsewhere on the site the tool floats.
					const auto Choice = Drag->Guides.Track(*Site, *Source, P);
					Drag->Guides.Present(Session, Own);
					Drag->Beside = {};
					Hit = nullptr;
					if (Choice)
					{
						Hit = Site;
						Drag->Guided = true;
						Drag->Object.DockSide = Choice->Side;
						if (Choice->Beside)
							Drag->Beside = TComponentRef<TControl>(*Choice->Beside);
					}
				}
				else
					Drag->Guides.Withdraw();
			}
			if (!Drag->Dock && !Drag->ItemDrag)
			{
				if (!Drag->Tracking)
					Drag->Tracking = TDropTracking::Start(Session.Context, Source);
				const auto& D = Drag->Tracking;
				Drag->Accepted =
					D->Track(HiddenRoot ? TDropTracking::Receiver(Hit) : TDropTracking::At(P), P, MouseShift(Keys, false)) != TDragEffect::None;
				if (Session.Drag != Drag || !Drag->Source)
					return;
				Drag->Target = D->Target;
				Drag->Object.Target = D->Target.Get();
				if (Drag->Target)
					Drag->Object.Position = PixelsToLogical(D->Client, TDpi(GetDpiForWindow(DragWindow(*Drag->Target.Get()))));
				D->AcceptCursor = Drag->Object.DragCursor;
				D->RefuseCursor = Drag->Object.RejectCursor;
				D->Cursor();
				return;
			}
			const auto Next = Hit ? TComponentRef<TControl>(*Hit) : TComponentRef<TControl>{};
			const bool Changed = Next.Get() != Drag->Target.Get();
			if (Changed && Drag->Target)
				DragOver(*Drag, *Drag->Target.Get(), TDragState::Leave);
			if (Session.Drag != Drag || !Drag->Source)
				return;
			Drag->Target = Next;
			Drag->Object.Target = Next.Get();
			Drag->Accepted = false;
			if (Next)
				DragOver(*Drag, *Next.Get(), Changed ? TDragState::Enter : TDragState::Move);
			if (Session.Drag != Drag || !Drag->Source)
				return;
			OutlineDrag(Session, *Drag, Next.Get());
			auto Cursor = Drag->Accepted || (Drag->Dock && !Next) ? Drag->Object.DragCursor : Drag->Object.RejectCursor;
			SetCursor(Cursor ? Cursor : LoadCursorW(nullptr, Drag->Accepted || (Drag->Dock && !Next) ? IDC_SIZEALL : IDC_NO));
		}
	} // namespace

	void TDockingAccess::Begin(TControl& C, TPixelPoint P, bool Immediate, int Threshold, bool Dock, std::optional<RECT> Grip)
	{
		Projection().Install(C.GetContext());
		if (!C.IsApplicationReady() || (Dock && C.GetClassIdentity().IsA(TForm::StaticIdentity())))
			return;
		if (Threshold < -1)
			throw std::invalid_argument("Invalid drag threshold.");
		auto Session = ExistingSession(C.GetContext());
		const auto W = DragWindow(C);
		if (!W)
			throw std::logic_error("BeginDrag requires a realized control.");
		const TComponentRef<TControl> Source(C);
		if (Session->Drag)
			End(*Session->Drag->Source.Get(), false);
		if (!Source || Session->Drag)
			return;
		// Native selection tracking must finish before the drag owns capture.
		// A button or other pressed widget cancels instead of activating.
		if (!Dock && GetCapture() == W)
		{
			if (IsDragListBox(C))
			{
				POINT At{ P.X, P.Y };
				ScreenToClient(W, &At);
				C.Input_->DragRelease = true;
				SendMessageW(W, WM_LBUTTONUP, 0, MAKELPARAM(At.x, At.y));
			}
			else
				SendMessageW(W, WM_CANCELMODE, 0, 0);
			if (!Source || Session->Drag || DragWindow(C) != W || !C.IsApplicationReady() || !C.GetEnabled() || !C.GetVisible())
				return;
		}
		TPixelSize Distance{ Threshold, Threshold };
		if (Immediate)
			Distance = {};
		else if (Threshold < 0)
		{
			const auto Dpi = GetDpiForWindow(W);
			Distance = { GetSystemMetricsForDpi(SM_CXDRAG, Dpi), GetSystemMetricsForDpi(SM_CYDRAG, Dpi) };
		}
		const RECT Grabbed = Grip ? *Grip : DragGrip(C);
		const auto D = std::make_shared<TDragSession>(C, W, P, Grabbed, Distance, Dock);
		D->Object.DragCursor = C.GetDragCursor();
		Session->Drag = D;
		Detail::CaptureGesture(W);
		if (Immediate)
			TrackDrag(*Session, D, P);
	}

	void TDockingAccess::End(TControl& C, bool Drop)
	{
		auto Session = ExistingSession(C.GetContext());
		if (!Session || !Session->Drag || Session->Drag->Source.Get() != &C)
			return;
		auto D = std::move(Session->Drag);
		D->Guides.Clear();
		if (GetCapture() == D->Capture)
			ReleaseCapture();
		if (!D->Started || !D->Source)
			return;
		if (D->ItemDrag)
		{
			if (Drop)
				D->ItemDrag->Drop(*D);
			return;
		}
		if (D->Tracking)
		{
			if (Drop)
				D->Object.Effect = D->Tracking->Drop();
			else
				D->Tracking->Cancel();
			Drop = D->Object.Effect != TDragEffect::None;
		}
		else if (Drop && D->Accepted && D->Target)
		{
			if (D->Dock)
			{
				Drop = Dock(C, static_cast<TWinControl&>(*D->Target.Get()), D->Object.DockSide, D->Beside.Get(), false, &D->Object);
				if (Drop && D->Source && C.GetParent() == D->Target.Get())
				{
					if (auto* Bar = TBandAccess::PositioningBar(C.GetParent()))
						Bar->SetBandPosition(C, D->Object.Position);
				}
			}
		}
		else if (Drop && D->Dock && !D->Target)
		{
			Drop = C.ManualFloat(FloatBounds(*D));
		}
		else
			Drop = false;
		D->Object.Target = Drop ? D->Target.Get() : nullptr;
		if (D->Source)
			ApplicationCallback(
				[&]
				{
					(D->Dock ? C.GetOnEndDock() : C.GetOnEndDrag()).Invoke(D->Object);
				});
	}

	std::optional<LRESULT> TDockingAccess::Message(TWinControl& Host, HWND Window, UINT Msg, WPARAM W, LPARAM L) const
	{
		if (!Host.IsApplicationReady())
			return {};
		const auto& Local = State(std::as_const(Host));
		// A press anywhere in a docked tool activates it. A tab stop takes the focus
		// itself; any other window passes it to the tool.
		const bool Press = Msg == WM_LBUTTONDOWN || Msg == WM_RBUTTONDOWN || Msg == WM_MBUTTONDOWN;
		if (Press && Host.GetMode() == TCreationMode::Runtime && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_TABSTOP))
		{
			if (auto* Tool = DockedTool(Host))
			{
				const TComponentRef<TWinControl> Self(Host);
				FocusTool(*Tool);
				if (!Self || Host.GetHandle() != Window)
					return 0;
			}
		}
		if (Msg == WM_NCLBUTTONDOWN && W == HTCAPTION && Local.FloatingClient)
		{
			// The grip is the title bar: the caption-high band above the client area.
			RECT Title{};
			GetWindowRect(Window, &Title);
			POINT ClientTop{};
			ClientToScreen(Window, &ClientTop);
			Title.bottom = ClientTop.y;
			Title.top = ClientTop.y - GetSystemMetricsForDpi(SM_CYSMCAPTION, GetDpiForWindow(Window));
			Begin(*Local.FloatingClient.Get(), { GET_X_LPARAM(L), GET_Y_LPARAM(L) }, false, -1, true, Title);
			return 0;
		}
		if (Msg == WM_CLOSE && Local.FloatingClient)
		{
			Local.FloatingClient.Get()->SetVisible(false);
			return 0;
		}
		auto& Session = *Host.Session_;
		const auto D = Session.Drag;
		if (D && D->Source && D->Capture == Window)
		{
			if (Msg == WM_MOUSEMOVE || Msg == WM_LBUTTONUP)
			{
				const auto P = MouseScreen(Window, L);
				TrackDrag(Session, D, P, W);
				const bool Started = D->Started;
				if (Msg == WM_LBUTTONUP && Session.Drag == D && D->Source)
					End(*D->Source.Get(), Started);
				if (Started || (!D->Dock && !D->ItemDrag))
					return 0;
			}
			else if (Msg == WM_CANCELMODE || (Msg == WM_CAPTURECHANGED && reinterpret_cast<HWND>(L) != Window))
				End(*D->Source.Get(), false);
			else if (Msg == WM_SETCURSOR && D->Started)
				return TRUE;
		}
		if (auto Result = SizerMessage(Host, Window, Msg, W, L))
			return Result;
		if (auto Result = AutoHideMessage(Host, Window, Msg, L))
			return Result;
		if (auto Result = ChromeMessage(Host, Window, Msg, L))
			return Result;
		if (Msg != WM_LBUTTONDOWN || !Host.GetEnabled())
			return {};
		const POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		if (Host.BeginItemDrag({ P.x, P.y }))
			return 0;
		for (const auto& View : Local.Panes)
		{
			if (!PtInRect(&View.Bounds, P))
				continue;
			// Activating a tool rebuilds the panes, so the view is copied first.
			const auto Tools = View.Tools;
			const auto Active = View.Active;
			const auto Tabs = View.Tabs;
			const auto Caption = View.Caption;
			if (PtInRect(&Caption, P))
			{
				auto& Tool = *Tools[Active].Get();
				FocusTool(Tool);
				Begin(Tool, MouseScreen(Window, L), false, -1, true, ScreenRectOf(Window, Caption));
				return 0;
			}
			for (std::size_t I = 0; I < Tabs.size(); ++I)
			{
				if (!PtInRect(&Tabs[I], P))
					continue;
				auto& Tool = *Tools[I].Get();
				Activate(Tool);
				FocusTool(Tool);
				Begin(Tool, MouseScreen(Window, L), false, -1, true, ScreenRectOf(Window, Tabs[I]));
				return 0;
			}
		}
		auto Graphic = TGraphicAccess::HitTest(Host, { P.x, P.y }, true);
		auto* Source = Graphic ? static_cast<TControl*>(Graphic.Get()) : &Host;
		if (Source->GetDragMode() != TDragMode::Automatic || Session.Drag)
			return {};
		if (Source->GetDragKind() == TDragKind::Dock)
		{
			Begin(*Source, MouseScreen(Window, L), false, -1, true);
			return {};
		}
		const TComponentRef<TControl> Before(*Source);
		if (IsDragListBox(*Source))
		{
			// A normal press chooses the item before dragging. Preserve an
			// already selected group and let modified presses extend it.
			if (ModifiedListPress(Window, W) || !(GetWindowLongPtrW(Window, GWL_STYLE) & (LBS_MULTIPLESEL | LBS_EXTENDEDSEL)))
				return {};
			const auto Row = SendMessageW(Window, LB_ITEMFROMPOINT, 0, L);
			if (HIWORD(Row) || SendMessageW(Window, LB_GETSEL, LOWORD(Row), 0) <= 0)
				return {};
			SetFocus(Window);
		}
		else if (Source->GetClassIdentity().IsA(TTreeView::StaticIdentity()))
		{
			// Trees run without native drag detection. Select through the tree
			// before starting our threshold tracking. Leave glyphs to the tree.
			TVHITTESTINFO Test{};
			Test.pt = P;
			const auto Item = TreeView_HitTest(Window, &Test);
			if (!Item || !(Test.flags & (TVHT_ONITEMLABEL | TVHT_ONITEMICON)))
				return {};
			SetFocus(Window);
			if (!Before || DragWindow(*Source) != Window || !TreeView_SelectItem(Window, Item))
				return 0;
		}
		else if (Source->GetClassIdentity().IsA(TListView::StaticIdentity()))
			return {};
		if (Before && DragWindow(*Source) == Window && Source->IsApplicationReady() && Source->GetEnabled() && !Session.Drag)
			Begin(*Source, MouseScreen(Window, L), false, -1, false);
		return 0;
	}

	void TDockingAccess::AfterPress(TWinControl& Host, WPARAM Keys, LPARAM Where, bool NativeDrag) const
	{
		auto W = Host.GetHandle();
		if (NativeDrag || (IsDragListBox(Host) && GetCapture() == W && !ModifiedListPress(W, Keys)))
			Begin(Host, MouseScreen(W, Where), NativeDrag, -1, false);
	}

	std::uint64_t TDockTestAccess::GuideUpdates(const TControl& Source)
	{
		const auto Session = ExistingSession(Source.GetContext());
		if (!Session || !Session->Drag)
			return 0;
		return Session->Drag->Guides.Updates;
	}
} // namespace Detail

HCURSOR TControl::GetDragCursor() const
{
	GetContext().CheckThread();
	return Docking_->DragCursor;
}

void TControl::SetDragCursor(HCURSOR Value)
{
	CheckMutable();
	Docking_->DragCursor = Value;
}

void TControl::BeginDrag(bool Immediate, int Threshold)
{
	TDispatchScope Scope(GetContext());
	if (!IsApplicationReady())
		return;
	auto Session = ExistingSession(GetContext());
	TPixelPoint Start{};
	if (Input_->Pressed)
		Start = Input_->PressPoint;
	else if (Session && Session->MouseScreenPosition)
		Start = *Session->MouseScreenPosition;
	else
	{
		POINT P{};
		GetCursorPos(&P);
		Start = { P.x, P.y };
	}
	Detail::TDockingAccess::Begin(*this, Start, Immediate, Threshold, GetDragKind() == TDragKind::Dock);
	if (!Immediate && Session && Session->MouseScreenPosition && Session->Drag && Session->Drag->Source.Get() == this)
	{
		const auto D = Session->Drag;
		Detail::TrackDrag(*Session, D, *Session->MouseScreenPosition, MK_LBUTTON);
	}
}

void TControl::EndDrag(bool Drop)
{
	Detail::TDockingAccess::End(*this, Drop);
}
