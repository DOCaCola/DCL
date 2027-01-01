namespace Detail
{
	void TFormAccess::NativePresentationCreated(TForm& Form)
	{
		Form.Presentation_->NativeGeneration = Form.NativeGeneration_;
		Form.Presentation_->AppliedDpi = Form.GetWindowDpi();
	}

	bool TFormAccess::PresentationReady(const TForm& Form)
	{
		return Form.GetMode() == TCreationMode::Runtime ? Form.IsApplicationReady() : Form.IsReady() && !Form.IsLoading();
	}

	struct TFormAccess::TDpiTransition
	{
		struct TNode
		{
			TResizeReceipt Basis;
			std::shared_ptr<TLayoutWorkspace> Previous, Prepared;
			bool Held = false, Delivered = false;
		};

		TComponentRef<TForm> Root;
		std::shared_ptr<TNativeSession> Session;
		std::vector<TNode> Nodes;
		std::unordered_map<TComponentId, std::size_t> Positions;

		TNode* Find(const TWinControl& C)
		{
			const auto At = Positions.find(C.GetIdentity());
			return At == Positions.end() ? nullptr : &Nodes[At->second];
		}

		struct TGraphic
		{
			TComponentRef<TControl> Control;
			size_t Parent;
		};

		std::vector<TGraphic> Graphics;
		std::vector<TCommandAccess::TMenuPublication> NativeMenus;
		TNativePresentationBuckets Images;
		std::optional<TDpi> TargetDpi, AnnouncedDpi;
		bool ProjectClient = false;
		std::uint64_t Generation = 0, NativeGeneration = 0;
		std::uint64_t FontEpoch = 0, ColorEpoch = 0, ThemeEpoch = 0;
		TPresentationChangeFlags Flags = TPresentationChangeFlags::Dpi;
		HWND Focus;
		TComponentRef<TWinControl> FocusControl;
		HWND FocusOwner = nullptr;
		std::uint64_t FocusGeneration = 0;
		bool LayoutHeld = false, CompletionRequested = false, CompletionPosted = false, MenusAtCompletion = false;
		bool Completing = false, InputSeen = false, ModeChangeOnly = false;

		static bool Hidden(const TWinControl& C)
		{
			// Suspending redraw can temporarily remove WS_VISIBLE.
			return !(GetWindowLongPtrW(C.Handle_, GWL_STYLE) & WS_VISIBLE) && !TCollectionAccess::RedrawSuspended(C) &&
				!GetPropW(C.Handle_, L"SysSetRedraw");
		}

		TDpiTransition(TForm& Form, TWinControl& Branch)
			: Root(Form)
			, Session(Form.Session_)
			, Generation(Form.Presentation_->Generation)
			, NativeGeneration(Form.NativeGeneration_)
			, Flags(TPresentationChangeFlags::None)
			, Focus(nullptr)
		{
			const auto Collect = [&](auto&& Visit, TWinControl& C) -> void
			{
				if (C.NativeState_->ThemeDeferred)
					Nodes.push_back({ TLayoutAccess::Basis(C) });
				for (auto* Child : C.Controls_)
					if (auto* W = TControlAccess::Window(*Child); W && W->Handle_ && !Hidden(*W))
						Visit(Visit, *W);
			};
			Collect(Collect, Branch);
		}

		explicit TDpiTransition(TForm& Form)
			: Root(Form)
			, Session(Form.Session_)
			, Focus(GetFocus())
		{
			const auto Preview = Session->Design.lock();
			const auto Collect = [&](auto&& Visit, TWinControl& C) -> void
			{
				if (!Positions.emplace(C.GetIdentity(), Nodes.size()).second)
					return;
				Nodes.push_back(
					{ TLayoutAccess::Basis(C), C.NativeState_->PreparedLayout, C.Handle_ ? TLayoutAccess::PrepareDesignLayout(C) : nullptr });
				const auto Parent = Nodes.size() - 1;
				for (auto* Child : C.Controls_)
				{
					if (auto* W = TControlAccess::Window(*Child))
						Visit(Visit, *W);
					else if (Child->GetOnDpiChanged().GetBindingKind() != TEventBindingKind::Empty)
						Graphics.push_back({ TComponentRef<TControl>(*Child), Parent });
				}
				if (Preview && Preview->Active && Preview->Surface.Get() == &C)
					if (auto* DesignRoot = Preview->Root.Get())
						Visit(Visit, *DesignRoot);
			};
			Collect(Collect, Form);
			ReserveAppendCapacity(Session->Layouts, Nodes.size());
		}

		~TDpiTransition() noexcept
		{
			Release();
		}

		void Hold() noexcept
		{
			LayoutHeld = true;
			for (auto& N : Nodes)
			{
				if (!N.Basis.Window)
					continue;
				auto* C = N.Basis.Control.Get();
				N.Held = true;
				C->NativeState_->PreparedLayout = N.Prepared;
			}
		}

		void Release() noexcept
		{
			for (auto& N : Nodes)
				if (std::exchange(N.Held, false))
					if (auto* C = N.Basis.Control.Get())
					{
						if (C->NativeState_->PreparedLayout == N.Prepared)
							C->NativeState_->PreparedLayout = N.Previous;
					}
			LayoutHeld = false;
		}

		bool ScopeCurrent() const
		{
			const auto* C = Root.Get();
			return C && C->Handle_ && C->NativeGeneration_ == NativeGeneration && C->Presentation_->Generation == Generation &&
				C->Presentation_->NativeGeneration == NativeGeneration;
		}

		bool CurrentRoot() const
		{
			return ScopeCurrent() && Root.Get()->Presentation_->Transition.get() == this;
		}

		void RetargetEnvironment() noexcept
		{
			FontEpoch = Session->Fonts.GetEpoch();
			ColorEpoch = Session->Colors.GetEpoch();
			ThemeEpoch = Session->Themes.GetEpoch();
		}

		bool EnvironmentCurrent() const
		{
			return FontEpoch == Session->Fonts.GetEpoch() && ColorEpoch == Session->Colors.GetEpoch() && ThemeEpoch == Session->Themes.GetEpoch();
		}

		void PostCompletion()
		{
			CompletionRequested = true;
			if (CompletionPosted || Completing || Root.Get()->Presentation_->NotificationDepth)
				return;
			if (!PostMessageW(Root.Get()->Handle_, DpiCompletionMessage, static_cast<WPARAM>(Generation), static_cast<LPARAM>(NativeGeneration)))
				NativeError("Post DPI presentation completion");
			CompletionPosted = true;
		}

		void PrepareMenus(TDpi Dpi)
		{
			NativeMenus = TCommandAccess::PrepareMenuCohort(*Root.Get(), Dpi);
			const auto Preview = Session->Design.lock();
			if (Preview && Preview->Active &&
				std::ranges::any_of(Nodes,
					[&](const auto& N)
					{
						return N.Basis.Control.GetIdentity() == Preview->Surface.GetIdentity() && TLayoutAccess::Current(N.Basis);
					}))
			{
				auto Install = Preview->Projection.PrepareDecorations(Preview, Dpi);
				if (CurrentRoot())
					Install();
			}
		}

		void Abandon(const std::shared_ptr<TPreparedControlPresentation>& View)
		{
			View->Superseded = true;
			View->Abandon();
		}

		void PrepareImages(TDpi Dpi)
		{
			for (auto& Phase : Images)
				Phase.clear();
			for (const auto& N : Nodes)
				if (auto* C = N.Basis.Control.Get(); TLayoutAccess::Current(N.Basis) && C->HasNativePresentationWork())
					if (auto View = C->PrepareNativePresentation(Dpi))
					{
						AddNativePresentation(Images, std::move(View));
					}
			for (const auto& Phase : Images)
				for (const auto& View : Phase)
					if (!View->IsCurrent())
						Abandon(View);
		}

		void NotifyDpi(TDpi Old, TDpi Dpi)
		{
			// A DPI handler can replace an image or font, advancing the general
			// presentation generation without changing the window's DPI.
			const auto Current = [&]
			{
				const auto* Form = Root.Get();
				return Form && Form->Presentation_->NativeGeneration == NativeGeneration && !Form->Presentation_->Transition &&
					Form->Presentation_->AppliedDpi == Dpi;
			};
			const auto Notify = [&](TControl& C)
			{
				auto& Event = C.GetOnDpiChanged();
				if (Event.GetBindingKind() != TEventBindingKind::Empty)
					ApplicationCallback(
						[&]
						{
							Event.Invoke(Old, Dpi);
						});
			};
			for (const auto& Graphic : Graphics)
			{
				if (!Current())
					return;
				const auto& Parent = Nodes[Graphic.Parent].Basis;
				auto* C = Graphic.Control.Get();
				if (C && TLayoutAccess::Current(Parent) && C->GetParent() == Parent.Control.Get() && DpiRoot(*C->GetParent()) == Root.Get())
					Notify(*C);
			}
			// Children finish before their parents. A handler can retire the next window.
			for (auto I = Nodes.rbegin(); I != Nodes.rend(); ++I)
			{
				if (!Current())
					return;
				const auto& B = I->Basis;
				if (TLayoutAccess::Current(B) && DpiRoot(*B.Control.Get()) == Root.Get())
					Notify(*B.Control.Get());
			}
		}

		void NotifyControls(TDpi Dpi)
		{
			// A handler's local writes have already reached the native controls.
			// Include their flags for later recipients without reentering earlier ones.
			const auto Presentation = Root.Get()->Presentation_;

			struct TDelivery
			{
				TFormPresentation& Presentation;
				TDpiTransition* Previous;

				~TDelivery()
				{
					Presentation.Delivering = Previous;
				}
			} Delivery{ *Presentation, std::exchange(Presentation->Delivering, this) };

			for (auto& N : Nodes)
			{
				if (!ScopeCurrent())
					return;
				if (N.Delivered)
					continue;
				auto* C = N.Basis.Control.Get();
				if (!C || !TLayoutAccess::Ready(*C) || C->Parent_ != N.Basis.Parent.Get() || DpiRoot(*C) != Root.Get())
					continue;
				if (C->NativeFont_)
					C->NativeFont_->PresentationGeneration = Generation;
				auto& Pending = C->NativeState_->DeferredAppearance;
				if (C->NativeState_->ThemeDeferred && C->Handle_)
				{
					Pending = Pending | Flags;
					continue;
				}
				auto Changes = Flags | std::exchange(Pending, TPresentationChangeFlags::None);
				if (auto* Outer = Delivery.Previous; Outer && Outer->ScopeCurrent())
				{
					// A handler may reveal another page during the same delivery.
					if (auto* Node = Outer->Find(*C); Node && !Node->Delivered)
					{
						Node->Delivered = true;
						Changes = Changes | Outer->Flags;
					}
				}
				if (Changes == TPresentationChangeFlags::None)
					continue;
				N.Delivered = true;
				ApplicationCallback(
					[&]
					{
						C->PresentationChanged({ Changes, Dpi, Generation });
					});
			}
		}

		// A display change may overtake a notification or a queued settings update.
		// Keep the pending settings and the layout hold while retargeting the cohort.
		bool SelectWindowDpi()
		{
			while (CurrentRoot())
			{
				auto& Form = *Root.Get();
				const auto Dpi = *Form.GetWindowDpi();
				const auto Previous = Form.Presentation_->AppliedDpi;
				if (TargetDpi == Dpi && (Previous == Dpi || (Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None))
					return true;
				TargetDpi = Dpi;
				Flags = Flags | TPresentationChangeFlags::Dpi;
				MenusAtCompletion = true;
				ProjectClient = Previous != Dpi;
				if (!Previous || !ProjectClient || AnnouncedDpi == Dpi || !Form.IsApplicationReady() ||
					Form.GetOnBeforeDpiChange().GetBindingKind() == TEventBindingKind::Empty)
					return true;
				AnnouncedDpi = Dpi;
				ApplicationCallback(
					[&]
					{
						Form.GetOnBeforeDpiChange().Invoke(*Previous, Dpi);
					});
				// The handler may have moved or replaced the form.
			}
			return false;
		}

		bool AtTarget() const
		{
			return CurrentRoot() && Root.Get()->GetWindowDpi() == TargetDpi;
		}

		void Complete()
		{
			struct TEnd
			{
				TDpiTransition& State;

				~TEnd() noexcept
				{
					State.Release();
					for (const auto& Phase : State.Images)
						for (const auto& View : Phase)
							View->Abandon();
					if (State.Root && State.Root.Get()->Presentation_->Transition.get() == &State)
						State.Root.Get()->Presentation_->Transition.reset();
				}
			} End{ *this };

			while (EnvironmentCurrent() && SelectWindowDpi())
			{
				const auto Dpi = *TargetDpi;
				if (MenusAtCompletion)
				{
					MenusAtCompletion = false;
					PrepareMenus(Dpi);
					if (!AtTarget())
						continue;
				}
				if (ProjectClient)
				{
					auto& Form = *Root.Get();
					if (HasRuntimeWindow(Form))
						ApplyIcon(Form, Dpi.Value);
					if (!AtTarget())
						continue;
					// Keep the monitor position. Minimized and maximized forms
					// already project their logical client size on restore.
					TClientFrameUpdate Frame(Form);
					Frame.Complete();
					if (!AtTarget())
						continue;
				}
				CompleteAt(Dpi);
				if (!CurrentRoot() || AtTarget())
					return;
				LayoutHeld = true;
				for (auto& Phase : Images)
				{
					for (const auto& View : Phase)
						View->Abandon();
					Phase.clear();
				}
			}
		}

		void CompleteAt(TDpi Dpi)
		{
			std::vector<TComponentRef<TWinControl>> FontSources;
			FontSources.reserve(Nodes.size());
			bool DeferredTheme = false;
			for (const auto& N : Nodes)
			{
				if (!TLayoutAccess::Current(N.Basis))
					continue;
				auto* C = N.Basis.Control.Get();
				FontSources.push_back(N.Basis.Control);
				DeferredTheme |= C->NativeState_->ThemeDeferred;
				if (C->GetWindowDpi() != TargetDpi)
				{
					if (!AtTarget())
						return;
					throw std::logic_error("DPI subtree has not acquired the root DPI.");
				}
				// Validate every canonical projection before assigning any child.
				if ((Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
					(void)ProjectControlGeometry(*C, C->GetGeometry(), Dpi);
			}
			const auto FontChanges = TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font;
			// A full delivery can reopen theme handles even for a hidden control.
			// Bring its native children along in the same window walk.
			if (DeferredTheme && (!ModeChangeOnly || (Flags & FontChanges) != TPresentationChangeFlags::None))
			{
				ApplyWindowTreeColorMode(Root.Get()->Handle_);
				if (!AtTarget())
					return;
				for (const auto& Ref : FontSources)
					if (auto* C = Ref.Get(); C && DpiRoot(*C) == Root.Get())
						C->NativeState_->ThemeDeferred = false;
			}
			PrepareImages(Dpi);
			if (!AtTarget())
				return;
			const auto Fonts =
				(Flags & FontChanges) != TPresentationChangeFlags::None ? TNativeFontAccess::PrepareRefresh(FontSources, *Root.Get()) : nullptr;
			if (!AtTarget())
				return;
			const auto Content = TNativeContentAccess::PrepareRefresh(FontSources, Dpi, *Root.Get(), TNativePresentationMode::Live);
			if (!AtTarget() || !EnvironmentCurrent())
				return;
			TNativeContentAccess::Publish(Content);
			for (const auto& Phase : Images)
				for (const auto& View : Phase)
				{
					if (View->Superseded || !View->IsCurrent())
					{
						Abandon(View);
						continue;
					}
					View->Publish();
				}
			for (const auto& Phase : Images)
				for (const auto& View : Phase)
				{
					if (!AtTarget())
						return;
					if (View->Superseded || !View->IsCurrent())
					{
						Abandon(View);
						continue;
					}
					if (!View->Complete(TNativePresentationMode::Live))
						Abandon(View);
				}
			if (!AtTarget())
				return;
			for (auto& P : NativeMenus)
			{
				if (!TCommandAccess::MenuCohortCurrent(P))
					continue;
				TCommandAccess::InstallMenu(std::move(P.Value), P.Main, P.Value.Epoch, TProjectionContext::Throwing);
				if (!AtTarget())
					return;
			}
			NativeMenus.clear();
			if (Fonts)
				TNativeFontAccess::CompleteRefresh(Fonts, TNativePresentationMode::Live);
			if (!AtTarget())
				return;
			TNativeContentAccess::Complete(Content);
			if (!AtTarget())
				return;
			if ((Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
				for (const auto& N : Nodes)
				{
					if (!TLayoutAccess::Current(N.Basis))
						continue;
					auto& C = *N.Basis.Control.Get();
					if (&C != Root.Get() && C.Align_ == TAlign::None && !std::holds_alternative<TManagedGeometry>(C.Geometry_))
					{
						C.ApplyNativePixelBounds(ProjectControlGeometry(C, C.GetGeometry(), Dpi));
						if (!AtTarget())
							return;
						if (!TLayoutAccess::Current(N.Basis))
							continue;
						C.NativeBounds_ = *C.GetNativeBounds();
					}
					C.NativeState_->ResizePending = true;
					TLayoutAccess::RequestProjection(C);
					if (!AtTarget())
						return;
				}
			else
				TLayoutAccess::RequestProjection(*Root.Get());
			for (const auto& N : Nodes)
				if (TLayoutAccess::Current(N.Basis) && !InvalidateRect(N.Basis.Window, nullptr, FALSE))
					NativeError("Completed DPI invalidation");
			LayoutHeld = false;
			if ((Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
				for (const auto& N : Nodes)
				{
					if (!TLayoutAccess::Current(N.Basis))
						continue;
					auto& C = *N.Basis.Control.Get();
					if (C.NativeState_->Pending && !C.NativeState_->Batch)
						TLayoutAccess::Pass(C);
					if (!CurrentRoot())
						return;
				}
			else if (Root.Get()->NativeState_->Pending && !Root.Get()->NativeState_->Batch)
				TLayoutAccess::Pass(*Root.Get());
			if (!AtTarget())
				return;
			Release();
			Root.Get()->Presentation_->Transition.reset();
			for (const auto& Phase : Images)
				for (const auto& View : Phase)
					if (View->Superseded)
					{
						if (!ScopeCurrent())
							return;
						View->FinishSourceChange();
					}
			if (!ScopeCurrent())
				return;
			TCommandAccess::Project(TCommandAccess::State(*Root.Get()), TProjectionContext::Throwing);
			if (!ScopeCurrent())
				return;
			const auto DeliveryFocus = GetFocus();
			NotifyControls(Dpi);
			if (!ScopeCurrent())
				return;
			for (const auto& N : Nodes)
			{
				TLayoutAccess::DeliverSize(N.Basis, true);
				if (!ScopeCurrent())
					return;
			}
			TLayoutAccess::Drain(*Session);
			if (auto* Focused = FocusControl.Get(); !InputSeen && GetFocus() == DeliveryFocus && Root && Focused && Focused->Handle_ == FocusOwner &&
				Focused->NativeGeneration_ == FocusGeneration && (Focus == FocusOwner || IsChild(FocusOwner, Focus)) &&
				GetAncestor(Focus, GA_ROOT) == Root.Get()->Handle_)
				TFormAccess::Focus(*Root.Get(), Focus);
			if (ScopeCurrent() && (Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
			{
				const auto Previous = std::exchange(Root.Get()->Presentation_->AppliedDpi, Dpi);
				if (Previous && *Previous != Dpi && Root.Get()->IsApplicationReady())
				{
					for (auto* Bar : Session->Taskbars)
						Bar->DpiChanged(*Root.Get());
					NotifyDpi(*Previous, Dpi);
				}
			}
		}
	};

	// Native subwindows (such as a report header) follow their control.
	// Keep the form itself current even while hidden, since showing it
	// can also change activation.
	bool TFormAccess::DeferAppearance(HWND Root, HWND Child)
	{
		auto* C = InputControl(Child);
		if (!C || C->Design_)
			return false;
		for (auto* W = C; W && W->Handle_ != Root; W = W->Parent_)
			if (TDpiTransition::Hidden(*W))
			{
				C->NativeState_->ThemeDeferred = true;
				return true;
			}
		return false;
	}

	void TFormAccess::ShowAppearance(TWinControl& C)
	{
		auto* Form = DpiRoot(C);
		if (!Form || !Form->Handle_)
			return;
		// The first show notification precedes nonclient painting. Keep any
		// nested hidden pages pending, and join an outstanding delivery if one
		// already covers these controls.
		for (auto* Parent = C.Parent_; Parent; Parent = Parent->Parent_)
			if (Parent->NativeState_->ThemeDeferred)
				return;
		TDpiTransition Delivery(*Form, C);
		for (const auto& N : Delivery.Nodes)
			N.Basis.Control.Get()->NativeState_->ThemeDeferred = false;
		ApplyWindowTreeColorMode(C.Handle_, false, DeferAppearance);
		if (!Delivery.ScopeCurrent())
			return;
		if (const auto State = Form->Presentation_->Transition)
		{
			if (State->TargetDpi && (State->Flags & TPresentationChangeFlags::Dpi) == TPresentationChangeFlags::None)
				CompletePresentation(*Form, State);
			return;
		}
		Delivery.NotifyControls(*Form->GetWindowDpi());
	}

	bool TFormAccess::PresentationNotificationMessage(UINT M)
	{
		return M == WM_DPICHANGED_BEFOREPARENT || M == WM_DPICHANGED || M == WM_DPICHANGED_AFTERPARENT || M == WM_THEMECHANGED ||
			M == WM_SETTINGCHANGE || M == WM_SYSCOLORCHANGE || M == WM_FONTCHANGE;
	}

	TFormAccess::TPresentationNotification::TPresentationNotification(TWinControl& C, UINT M)
	{
		if (!PresentationNotificationMessage(M))
			return;
		if (auto* Root = DpiRoot(C))
		{
			Presentation_ = Root->Presentation_;
			++Presentation_->NotificationDepth;
			Active_ = true;
			Uncaught_ = std::uncaught_exceptions();
		}
	}

	TFormAccess::TPresentationNotification::~TPresentationNotification() noexcept(false)
	{
		if (!Active_)
			return;
		if (std::uncaught_exceptions() != Uncaught_)
		{
			--Presentation_->NotificationDepth;
			return;
		}
		Complete();
	}

	void TFormAccess::TPresentationNotification::Complete()
	{
		if (!Active_)
			return;
		Active_ = false;
		--Presentation_->NotificationDepth;
		if (!Presentation_->NotificationDepth && Presentation_->Root)
		{
			const auto State = Presentation_->Transition;
			if (State && State->CompletionRequested && !State->Completing)
				State->PostCompletion();
		}
	}

	bool TFormAccess::PresentationInputMessage(UINT M)
	{
		return WidgetUserInput(M) || M == BM_CLICK || M == WM_COMMAND || M == WM_NOTIFY || M == WM_HSCROLL || M == WM_VSCROLL || M == WM_CLOSE ||
			M == WM_SYSCOMMAND || M == WM_APPCOMMAND;
	}

	bool TFormAccess::PresentationInputReady(const TForm& Form)
	{
		const auto& P = *Form.Presentation_;
		return !P.Transition || P.Transition->Completing || P.NotificationDepth || P.FocusDepth;
	}

	bool TFormAccess::PresentationDeliveryHeld(const TWinControl& C)
	{
		auto* Root = DpiRoot(*const_cast<TWinControl*>(&C));
		if (!Root)
			return false;
		const auto& State = Root->Presentation_->Transition;
		if (!State)
			return false;
		const auto* Node = State->Find(C);
		return Node && Node->Held;
	}

	bool TFormAccess::PresentationDeliveryHeld(const TWinControl& C, UINT M)
	{
		if (!PresentationDeliveryHeld(C))
			return false;
		const auto* Root = DpiRoot(*const_cast<TWinControl*>(&C));
		const bool Input = PresentationInputMessage(M) || M == WM_GETDLGCODE || M == WM_SETFOCUS || M == WM_KILLFOCUS || M == WM_SETCURSOR;
		return !Input || !PresentationInputReady(*Root);
	}

	// Windows has already transferred focus. Let both the native control and its
	// synchronous notifications (such as EN_KILLFOCUS) finish without running a
	// queued presentation in the middle or restoring its old focus afterwards.
	std::shared_ptr<TFormPresentation> TFormAccess::BeginFocusDelivery(TWinControl& C)
	{
		auto* Root = DpiRoot(C);
		if (!Root)
			return {};
		const auto& Presentation = Root->Presentation_;
		const auto& State = Presentation->Transition;
		if (!State || State->Completing)
			return {};
		State->InputSeen = true;
		++Presentation->FocusDepth;
		return Presentation;
	}

	void TFormAccess::RevealFocus(TWinControl& C)
	{
		// A newly opened page has no scroll ranges until the pending layout runs.
		if (PresentationLayoutHeld(C))
			DpiRoot(C)->Presentation_->FocusToReveal = TComponentRef<TWinControl>(C);
		else
			TScrollingAccess::RevealAncestors(C);
	}

	void TFormAccess::NotePresentationInput(TWinControl& C)
	{
		if (auto* Root = DpiRoot(C))
			if (const auto& State = Root->Presentation_->Transition)
				State->InputSeen = true;
	}

	TWinControl* TFormAccess::InputControl(HWND Window)
	{
		for (auto W = Window; W; W = GetParent(W))
		{
			if (GetWindowThreadProcessId(W, nullptr) != GetCurrentThreadId())
				return nullptr;
			DWORD_PTR Data = 0;
			if (GetWindowSubclass(W, &TWinControl::SubclassProcedure, SubclassId, &Data))
				return reinterpret_cast<TWinControl*>(Data);
			if (reinterpret_cast<WNDPROC>(GetClassLongPtrW(W, GCLP_WNDPROC)) == &TWinControl::WindowProcedure)
				return reinterpret_cast<TWinControl*>(GetWindowLongPtrW(W, GWLP_USERDATA));
		}
		return nullptr;
	}

	bool HasControlWindowHandler(HWND Window)
	{
		const auto* Control = TFormAccess::InputControl(Window);
		return Control && Control->GetHandle() == Window;
	}

	bool TFormAccess::PrepareInput(TWinControl& C, HWND Window, UINT M, WPARAM, LPARAM L)
	{
		return !PresentationInputMessage(M) || PrepareInputTarget(C, Window, M, L);
	}

	bool TFormAccess::PrepareInputTarget(TWinControl& C, HWND Window, UINT M, LPARAM L)
	{
		auto* Root = DpiRoot(C);
		if (!Root)
			return true;
		const auto State = Root->Presentation_->Transition;
		if (!State || !InputHostEligible(*Root))
			return true;
		auto* Sender = &C;
		const auto SenderWindow = M == WM_COMMAND && L ? reinterpret_cast<HWND>(L)
			: M == WM_NOTIFY && L                      ? reinterpret_cast<const NMHDR*>(L)->hwndFrom
													   : Window;
		if (auto* Found = InputControl(SenderWindow); Found && DpiRoot(*Found) == Root)
			Sender = Found;
		const auto Quiet = [](const TWinControl& Control)
		{
			return Control.Suppressed_ || (Control.Widget_ && Control.Widget_->Suppression) ||
				(Control.NativeOwner_ && Control.NativeOwner_->Working);
		};
		if (Quiet(C) || Quiet(*Sender))
			return true;
		if (!Sender->GetEnabled() || !IsWindowEnabled(Sender->Handle_) || !TCollectionAccess::InputActive(*Sender))
			return true;
		const TComponentRef<TWinControl> Self(C), Source(*Sender);
		const TComponentRef<TForm> Form(*Root);
		const auto Native = C.NativeGeneration_, SourceNative = Sender->NativeGeneration_;
		const auto Parent = C.ParentRevision_, SourceParent = Sender->ParentRevision_;
		const auto RootNative = Root->NativeGeneration_, Input = Root->Endpoint_->InputGeneration;
		const auto Handle = C.Handle_, SourceHandle = Sender->Handle_, RootHandle = Root->Handle_;
		const auto Widget = C.Widget_, SourceWidget = Sender->Widget_;
		const auto Bar = C.NativeOwner_, SourceBar = Sender->NativeOwner_;
		const auto Meaning = C.NativePopupGeneration(), SourceMeaning = Sender->NativePopupGeneration();
		const auto Commands = TCommandAccess::Capture(*Root);
		if (PresentationInputReady(*Root))
		{
			State->InputSeen = true;
			return true;
		}
		if (!CompletePresentation(*Root, State))
			return false;
		return Self && Source && Form && C.Handle_ == Handle && C.NativeGeneration_ == Native && C.ParentRevision_ == Parent &&
			Sender->Handle_ == SourceHandle && Sender->NativeGeneration_ == SourceNative && Sender->ParentRevision_ == SourceParent &&
			Root->Handle_ == RootHandle && Root->NativeGeneration_ == RootNative && C.Widget_ == Widget && Sender->Widget_ == SourceWidget &&
			C.NativeOwner_ == Bar && Sender->NativeOwner_ == SourceBar && C.NativePopupGeneration() == Meaning &&
			Sender->NativePopupGeneration() == SourceMeaning && (M != WM_COMMAND || TCommandAccess::SemanticCurrent(*Root, Commands)) &&
			Root->Endpoint_->InputGeneration == Input && (!Window || IsWindow(Window)) && Eligible(*Root);
	}

	bool TFormAccess::CompletePresentation(TForm& Form, const std::shared_ptr<TDpiTransition>& State)
	{
		const auto Presentation = Form.Presentation_;
		if (Presentation->Transition != State || Presentation->Generation != State->Generation ||
			Presentation->NativeGeneration != State->NativeGeneration)
			return false;
		if (State->Completing || Presentation->NotificationDepth)
			return true;
		TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
		const TComponentRef<TForm> Self(Form);
		State->Completing = true;

		struct TComplete
		{
			std::shared_ptr<TDpiTransition> State;

			~TComplete()
			{
				State->Completing = false;
			}
		} Completion{ State };

		std::exception_ptr Failure;
		{
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			try
			{
				State->Complete();
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				Failure = std::current_exception();
			}
		}
		if (Failure)
		{
			FailDpiTransition(Form, std::move(Failure));
			return false;
		}
		if (State->ScopeCurrent() && !Presentation->Transition)
		{
			const auto Target = std::exchange(Presentation->FocusToReveal, {});
			if (auto* C = Target.Get(); C && DpiRoot(*C) == &Form && InputControl(GetFocus()) == C)
				TScrollingAccess::RevealAncestors(*C);
		}
		return Self && Presentation->Generation == State->Generation && Presentation->NativeGeneration == State->NativeGeneration &&
			!Presentation->Transition;
	}

	std::optional<std::uint64_t> TFormAccess::AdvancePresentation(TForm& Root, TPresentationChangeFlags Change)
	{
		auto& Presentation = *Root.Presentation_;
		if (const auto& Pending = Presentation.Transition)
		{
			Pending->Flags = Pending->Flags | Change;
			if ((Change & TPresentationChangeFlags::Images) != TPresentationChangeFlags::None)
				Pending->MenusAtCompletion = true;
			return {};
		}
		if (auto* Active = Presentation.Delivering; Active && Active->ScopeCurrent())
		{
			Active->Flags = Active->Flags | Change;
			return {};
		}
		if (Presentation.Generation == UINT64_MAX)
			throw std::overflow_error("Presentation generation exhausted.");
		return ++Presentation.Generation;
	}

	void TFormAccess::SettingsChanged(TWinControl& C, UINT Message, WPARAM Action, LPARAM Section)
	{
		auto* Root = DpiRoot(C);
		if (!Root || Root != &C || Root->Creating_ || !PresentationReady(*Root))
			return;
		auto& Session = *C.Session_;
		if (Session.ApplyingColors)
			return;
		// The work area affects window placement. Actual bounds changes arrive through WM_WINDOWPOSCHANGED.
		if (Message == WM_SETTINGCHANGE && Action == SPI_SETWORKAREA)
			return;
		const bool Immersive = Message == WM_SETTINGCHANGE && Action != SPI_SETHIGHCONTRAST && Section &&
			!_wcsicmp(reinterpret_cast<LPCWSTR>(Section), L"ImmersiveColorSet");
		if (Immersive || Message == WM_SYSCOLORCHANGE || (Message == WM_SETTINGCHANGE && (Action == SPI_SETHIGHCONTRAST || !Section)))
		{
			// Repeated preference broadcasts alone do not retire system resources.
			const bool ModeOnly = Immersive && Session.Colors.GetEnvironment() == ReadNativeColorEnvironment();
			RefreshApplicationColorMode(!ModeOnly);
			if (ModeOnly)
			{
				Session.ColorModeChanged();
				return;
			}
			if (Session.ColorRevision != ApplicationColorRevision())
			{
				Session.ColorModeChanged(Message == WM_SETTINGCHANGE ? Message : WM_THEMECHANGED);
				return;
			}
			Session.ApplyColorWindows(true);
		}
		RefreshSettings(Session, Message);
	}

	void TFormAccess::RefreshSettings(TNativeSession& Session, UINT Message)
	{
		std::vector<TViewRetirement> Roots;
		for (const auto& Weak : Session.Presentations)
			if (const auto State = Weak.lock())
			{
				auto* Form = State->Root.Get();
				if (Form && Form->Handle_ && !Form->Design_ && !Form->Creating_ && PresentationReady(*Form))
					Roots.push_back(TDeferredAccess::Capture(*Form, TDeferredFailureSource::Layout));
			}
		auto Flags = TPresentationChangeFlags::None;
		const bool ModeChange = Message == ColorChangeMessage();
		if (Message != WM_SYSCOLORCHANGE && !ModeChange)
		{
			Flags = Flags | TPresentationChangeFlags::Font;
			Session.Fonts.InvalidateSystemSettings();
		}
		if (Message != WM_FONTCHANGE)
		{
			Flags = Flags | TPresentationChangeFlags::Colors;
			Session.Colors.UpdateEnvironment(ReadNativeColorEnvironment());
		}
		if (ModeChange || Message == WM_THEMECHANGED || Message == WM_SETTINGCHANGE)
		{
			Flags = Flags | TPresentationChangeFlags::Theme;
			Session.Themes.UpdateEnvironment(ReadNativeThemeEnvironment());
		}
		try
		{
			for (const auto& Ref : Roots)
			{
				auto* Form = static_cast<TForm*>(Ref.Control.Get());
				if (!Form)
					throw std::logic_error("The settings presentation root was disposed.");
				const auto Previous = Form->Presentation_->Transition;
				const auto State = Previous ? Previous : BeginDpiTransition(*Form);
				State->Flags = Previous ? (State->Flags | Flags) : Flags;
				State->ModeChangeOnly = ModeChange && (!Previous || Previous->ModeChangeOnly);
				// Do not consume a pending parent notification's unset target.
				if (!Previous)
					State->TargetDpi = Form->GetWindowDpi();
				State->MenusAtCompletion = true;
				State->RetargetEnvironment();
				State->PostCompletion();
			}
		}
		catch (...)
		{
			for (const auto& Ref : Roots)
			{
				if (auto* Form = static_cast<TForm*>(Ref.Control.Get()))
					CancelDpiTransition(*Form);
				TDeferredAccess::Retire(Ref);
			}
			throw;
		}
	}

	TForm* TFormAccess::DpiRoot(TWinControl& C)
	{
		if (C.Design_)
			return C.Design_->Shell.Get();
		return Physical(C);
	}

	std::shared_ptr<TFormAccess::TDpiTransition> TFormAccess::BeginDpiTransition(TForm& Root)
	{
		if (const auto& State = Root.Presentation_->Transition; State && !State->TargetDpi)
			return State;
		const auto Flags =
			Root.Presentation_->Transition ? Root.Presentation_->Transition->Flags | TPresentationChangeFlags::Dpi : TPresentationChangeFlags::Dpi;
		const auto Announced = Root.Presentation_->Transition ? Root.Presentation_->Transition->AnnouncedDpi : std::nullopt;
		CancelDpiTransition(Root);
		if (Root.Presentation_->Generation == UINT64_MAX)
			throw std::overflow_error("DPI presentation generation exhausted.");
		if (Root.GetMode() == TCreationMode::Runtime)
			TCommandAccess::EndTracking(Root.Commands_);
		const auto Focus = GetFocus();
		TComponentRef<TWinControl> Focused;
		HWND FocusOwner = nullptr;
		std::uint64_t FocusGeneration = 0;
		const TComponentRef<TForm> Self(Root);
		// Retire active Design input before taking canonical geometry snapshots.
		const auto Preview = Root.Session_->Design.lock();
		bool ContainsSurface = false;
		const auto CollectSurfaces = [&](auto&& Visit, TWinControl& C) -> void
		{
			if (C.Handle_ && (C.Handle_ == Focus || IsChild(C.Handle_, Focus)))
			{
				Focused = TComponentRef<TWinControl>(C);
				FocusOwner = C.Handle_;
				FocusGeneration = C.NativeGeneration_;
			}
			if (Preview && Preview->Surface.Get() == &C)
			{
				ContainsSurface = true;
				if (Preview->Active)
					if (auto* DesignRoot = Preview->Root.Get())
						Visit(Visit, *DesignRoot);
			}
			for (auto* Child : C.Controls_)
				if (auto* W = TControlAccess::Window(*Child))
					Visit(Visit, *W);
		};
		CollectSurfaces(CollectSurfaces, Root);
		if (ContainsSurface)
			Preview->Projection.Basis(*Preview->Surface.Get(), false);
		if (!Self || !Root.Handle_)
			throw std::logic_error("DPI root changed while retiring input.");
		auto State = std::make_shared<TDpiTransition>(Root);
		State->Flags = Flags;
		State->AnnouncedDpi = Announced;
		State->RetargetEnvironment();
		State->Focus = Focus;
		State->FocusControl = Focused;
		State->FocusOwner = FocusOwner;
		State->FocusGeneration = FocusGeneration;
		State->Generation = ++Root.Presentation_->Generation;
		State->NativeGeneration = Root.Presentation_->NativeGeneration;
		State->Hold();
		Root.Presentation_->Transition = State;
		return State;
	}

	bool TFormAccess::DpiBefore(TWinControl& C, UINT Message, WPARAM W, LPARAM)
	{
		if (Message != WM_DPICHANGED_BEFOREPARENT && Message != WM_DPICHANGED)
			return true;
		auto* Root = DpiRoot(C);
		if (!Root || Root->Creating_ || !PresentationReady(*Root))
			return true;
		if (Message == WM_DPICHANGED_BEFOREPARENT)
			return BeginDpiTransition(*Root)->CurrentRoot();
		if (&C != Root)
			throw std::logic_error("DPI root notification came from a child.");
		const auto Actual = *Root->GetWindowDpi();
		const auto& Presentation = *Root->Presentation_;
		if ((LOWORD(W) != Actual.Value || HIWORD(W) != Actual.Value) && Presentation.AppliedDpi == Actual &&
			(!Presentation.Transition || Presentation.Transition->TargetDpi))
			return false;
		const auto State = BeginDpiTransition(*Root);
		if (!State->SelectWindowDpi())
			return false;
		State->MenusAtCompletion = false;
		State->PrepareMenus(*State->TargetDpi);
		return State->CurrentRoot();
	}

	void TFormAccess::DpiAfter(TWinControl& C, UINT Message)
	{
		if (Message != WM_DPICHANGED && Message != WM_DPICHANGED_AFTERPARENT)
			return;
		auto* Root = DpiRoot(C);
		if (!Root)
			return;
		const auto State = Root->Presentation_->Transition;
		if (!State)
			return;
		if (Message == WM_DPICHANGED)
		{
			State->PostCompletion();
		}
		else if (C.Custom_)
		{
			LRESULT Result = 0;
			C.NativeMessage(Message, 0, 0, Result);
		}
	}

	bool TFormAccess::CompleteDpiMessage(TForm& Form, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message != DpiCompletionMessage)
			return false;
		Result = 0;
		const auto State = Form.Presentation_->Transition;
		if (!State || W != State->Generation || static_cast<std::uint64_t>(L) != State->NativeGeneration ||
			Form.Presentation_->NativeGeneration != State->NativeGeneration || Form.Presentation_->Generation != State->Generation)
			return true;
		State->CompletionPosted = false;
		(void)CompletePresentation(Form, State);
		return true;
	}

	bool TFormAccess::PresentationMessage(TForm& Form, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (CompleteDpiMessage(Form, Message, W, L, Result))
			return true;
		if (Message == WM_DPICHANGED && !Form.Creating_)
		{
			Result = 0;
			const auto Actual = *Form.GetWindowDpi();
			if (LOWORD(W) != Actual.Value || HIWORD(W) != Actual.Value)
				return true;
			const auto State = Form.Presentation_->Transition;
			if (State && State->TargetDpi != Actual)
				return true;
			if (HasRuntimeWindow(Form))
				ApplyIcon(Form, Actual.Value);
			if (State && !State->AtTarget())
				return true;
			if (State)
				State->ProjectClient = false;
			const auto& Suggested = *reinterpret_cast<const RECT*>(L);
			const auto Width = static_cast<std::int64_t>(Suggested.right) - Suggested.left;
			const auto Height = static_cast<std::int64_t>(Suggested.bottom) - Suggested.top;
			Form.ApplyNativePixelBounds({ Suggested.left, Suggested.top, TLayoutAccess::Checked(Width), TLayoutAccess::Checked(Height) });
			return true;
		}
		if (Message == WM_GETDPISCALEDSIZE && !IsIconic(Form.Handle_) && !IsZoomed(Form.Handle_))
		{
			const auto Dpi = TDpi(static_cast<unsigned>(W));
			const auto Geometry = std::get<TFormGeometry>(Form.GetGeometry());
			const auto Style = static_cast<DWORD>(GetWindowLongPtrW(Form.Handle_, GWL_STYLE));
			const auto Extended = static_cast<DWORD>(GetWindowLongPtrW(Form.Handle_, GWL_EXSTYLE));
			auto Size = FormOuterPixelSize(
				TLayoutAccess::ConstrainedClient(Form, Geometry.ClientSize), Dpi, Style, Extended, GetMenu(Form.Handle_) != nullptr);
			// Only current-DPI frame measurements are known. A new-DPI menu is
			// measured after native projection, with one client-frame correction.
			if (Dpi == *Form.GetWindowDpi())
			{
				RECT Client{}, Outer{};
				if (!FormClientRect(Form.Handle_, &Client) || !GetWindowRect(Form.Handle_, &Outer))
					NativeError("DPI scaled frame measurement");
				const auto Desired = LogicalToPixels(TLayoutAccess::ConstrainedClient(Form, Geometry.ClientSize), Dpi);
				Size = { TLayoutAccess::Checked(static_cast<std::int64_t>(Outer.right) - Outer.left + Desired.Width - Client.right),
					TLayoutAccess::Checked(static_cast<std::int64_t>(Outer.bottom) - Outer.top + Desired.Height - Client.bottom) };
			}
			auto& Native = *reinterpret_cast<SIZE*>(L);
			Native = { Size.Width, Size.Height };
			Result = TRUE;
			return true;
		}
		return false;
	}

	void TFormAccess::CancelDpiTransition(TForm& Form) noexcept
	{
		if (const auto State = std::exchange(Form.Presentation_->Transition, {}))
			State->Release();
	}

	bool TFormAccess::PresentationPaint(TWinControl& C)
	{
		auto* Root = DpiRoot(C);
		if (!Root || !C.NativePublished_)
			return false;
		const auto& State = Root->Presentation_->Transition;
		const auto* Node = State ? State->Find(C) : nullptr;
		return Node && TLayoutAccess::Current(Node->Basis);
	}

	bool TFormAccess::PresentationLayoutHeld(TWinControl& C)
	{
		auto* Root = DpiRoot(C);
		return Root && Root->Presentation_->Transition && Root->Presentation_->Transition->LayoutHeld;
	}

	void TFormAccess::FailDpiTransition(TWinControl& C, std::exception_ptr Error) noexcept
	{
		const auto Session = C.Session_;
		if (auto* Root = DpiRoot(C))
		{
			CancelDpiTransition(*Root);
			TDeferredAccess::Retire(*Root, TDeferredFailureSource::Layout);
		}
		if (Session->Exceptions)
		{
			// A retired presentation root cannot participate in another turn.
			Session->LastDeferredFailure = TDeferredFailure{ Error, TDeferredFailureSource::Layout };
			Session->ReportFatal(Error);
		}
		else
			Session->ReportDeferred(std::move(Error), TDeferredFailureSource::Layout);
	}

	void TFormTestAccess::SetPreviousDpi(TForm& Form, TDpi Dpi)
	{
		Form.Presentation_->AppliedDpi = Dpi;
	}

	void TFormTestAccess::SetPendingDpi(TForm& Form, TDpi Dpi)
	{
		Form.Presentation_->Transition->TargetDpi = Dpi;
	}

	void TFormTestAccess::QueueProjectionAtCurrentDpi(TForm& Form)
	{
		TDispatchScope Dispatch(Form.GetContext());
		if (!Form.HandleAllocated())
			throw std::logic_error("Current-DPI projection requires a realized form.");
		const auto State = TFormAccess::BeginDpiTransition(Form);
		try
		{
			State->TargetDpi = Form.GetWindowDpi();
			State->PrepareMenus(*State->TargetDpi);
			Form.ApplyNativePixelBounds(ProjectControlGeometry(Form, Form.GetGeometry(), *State->TargetDpi));
			State->PostCompletion();
		}
		catch (...)
		{
			TFormAccess::CancelDpiTransition(Form);
			throw;
		}
	}

	std::uint64_t TFormTestAccess::PresentationGeneration(const TForm& Form)
	{
		return Form.Presentation_->Generation;
	}

	std::uint64_t TFormTestAccess::NativeInputGeneration(const TWinControl& C)
	{
		return C.NativePopupGeneration();
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	std::array<std::uint64_t, 2> TFormTestAccess::WidgetInputCounters(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		const auto State = C.Widget_;
		return { State->Generation, State->InputMeaning };
	}

	void TFormTestAccess::AdvanceWidgetInputCounters(TWinControl& C, std::uint64_t Content, std::uint64_t Meaning)
	{
		C.GetContext().CheckThread();
		const auto State = C.Widget_;
		if (!State || !State->SeparateInputMeaning || State->Mutation || State->Suppression || Content < State->Generation ||
			Meaning < State->InputMeaning)
			throw std::invalid_argument("Widget input counters require a completed owned view and monotonic values.");
		const auto Terminal = C.HandleAllocated() ? 2u : 0u;
		if (Content > UINT64_MAX - Terminal || Meaning > UINT64_MAX - Terminal)
			throw std::overflow_error("Widget input counter release capacity exhausted.");
		State->Generation = Content;
		State->InputMeaning = Meaning;
	}
#endif
	TPresentationSessionObservation TFormTestAccess::PresentationSession(const TForm& Form)
	{
		Form.GetContext().CheckThread();
		TPresentationSessionObservation Result{ Form.Session_->LayoutBatchDepth, {} };
		for (const auto& Weak : Form.Session_->Presentations)
			if (const auto State = Weak.lock())
				if (const auto* Root = State->Root.Get())
				{
					const auto& Pending = State->Transition;
					Result.Roots.push_back({ Root->GetIdentity(), Root->GetHandle(), State->Generation, State->NativeGeneration,
						Root->GetMode() == TCreationMode::Runtime, static_cast<bool>(Pending),
						Pending ? static_cast<std::size_t>(std::count_if(Pending->Nodes.begin(), Pending->Nodes.end(),
									  [](const auto& N)
									  {
										  return N.Held;
									  }))
								: 0 });
				}
		return Result;
	}

	UINT TFormTestAccess::DpiCompletionMessageId()
	{
		return DpiCompletionMessage;
	}
}
