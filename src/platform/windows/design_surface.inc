// Included in the native implementation after its private session definition.
namespace Detail
{
#include "design_grid.inc"

	namespace
	{
		bool ListSelectionInput(UINT Message)
		{
			switch (Message)
			{
				case LB_SETCURSEL:
				case LB_SELECTSTRING:
				case LB_SETSEL:
				case LB_SELITEMRANGE:
				case LB_SELITEMRANGEEX:
				case LB_SETCARETINDEX:
				case LB_SETANCHORINDEX:
					return true;
				default:
					return false;
			}
		}
	}
	struct TDesignPresentation;
	std::shared_ptr<TDesignPresentation> PrepareDesignPresentation(const std::shared_ptr<TDesignAttachment>&);
	void InstallDesignPresentation(const std::shared_ptr<TDesignPresentation>&) noexcept;

	struct TDesignEpoch
	{
		std::vector<HWND> Windows;
		std::vector<HWND> ListWindows;
		std::vector<std::shared_ptr<const std::vector<HWND>>> NestedWindows;
		HWND Canvas = nullptr;
		std::uint64_t Generation = 0;

		TDesignEpoch(std::size_t Count, HWND CanvasValue, std::uint64_t Value)
			: Windows(Count * 3 + 2, nullptr)
			, ListWindows(Count, nullptr)
			, NestedWindows(Count)
			, Canvas(CanvasValue)
			, Generation(Value)
		{
			Windows.front() = Canvas;
		}

		bool Contains(HWND Window) const
		{
			if (!Window)
				return false;
			if (Window == Canvas || std::find(Windows.begin(), Windows.end(), Window) != Windows.end())
				return true;
			for (const auto& Group : NestedWindows)
				if (Group && std::find(Group->begin(), Group->end(), Window) != Group->end())
					return true;
			return false;
		}

		template<class F>
		void ForEachWindow(F&& Visit) const
		{
			for (const auto W : Windows)
				if (W)
					Visit(W);
			for (const auto Group : NestedWindows)
				if (Group)
					for (const auto W : *Group)
						if (W)
							Visit(W);
		}

		bool ListInput(HWND Window, UINT Message) const
		{
			return Window && ListSelectionInput(Message) && std::find(ListWindows.begin(), ListWindows.end(), Window) != ListWindows.end();
		}
	};

	struct TAdornmentData
	{
		std::shared_ptr<const std::vector<TProjectedAdornmentCell>> Cells;
		std::size_t Count = 0;
		bool HasBinding = false;
		RECT Viewport{};
		POINT Position{};
	};

	struct TDesignPlane
	{
		std::shared_ptr<TNativePaintLifetime> PaintLifetime = std::make_shared<TNativePaintLifetime>();
		std::weak_ptr<TDesignAttachment> State;
		HWND Window = nullptr;
		bool Published = false;
		TAdornmentData Data;
		std::exception_ptr CreationError;
		void Close() noexcept;

		~TDesignPlane() noexcept
		{
			Close();
		}
	};

	struct TDesignMessageFrame
	{
		TNativeSession& Session;
		const std::shared_ptr<TDesignEpoch>* Previous;
		const MSG* PreviousMessage;

		TDesignMessageFrame(TNativeSession& Value, const std::shared_ptr<TDesignEpoch>& Epoch, const MSG& Message)
			: Session(Value)
			, Previous(Value.PendingDesign)
			, PreviousMessage(Value.PendingDesignMessage)
		{
			Session.PendingDesign = &Epoch;
			Session.PendingDesignMessage = &Message;
		}

		~TDesignMessageFrame()
		{
			Session.PendingDesign = Previous;
			Session.PendingDesignMessage = PreviousMessage;
		}
	};

	struct TDesignProjection;

	struct TProjectionRealization
	{
		virtual ~TProjectionRealization() = default;
		virtual void Finish() = 0;
	};

	struct TDesignAttachment
	{
		const TDesignProjection& Projection;

		explicit TDesignAttachment(const TDesignProjection& Projection)
			: Projection(Projection)
		{
		}

		TComponentRef<TDesignSurface> Surface;
		TComponentRef<TForm> Root;
		TComponentRef<TForm> Shell;
		std::weak_ptr<TNativeSession> Session;
		std::vector<TComponentRef<TWinControl>> Controls = std::vector<TComponentRef<TWinControl>>(0);
		std::vector<TComponentRef<TWinControl>> GridParents;
		std::shared_ptr<TDesignEpoch> Epoch;
		std::exception_ptr CreationError;
		std::shared_ptr<TDesignPlane> Plane;
		std::shared_ptr<TDesignMenu> Menu, Popup;
		std::shared_ptr<TPreparedNativeFontViews> PreparedFonts;
		std::shared_ptr<TPreparedNativeContent> PreparedContent;

		std::shared_ptr<TDesignMenu> ActiveMenu() const
		{
			return Popup ? Popup : Menu;
		}

		bool MenuSource(const std::shared_ptr<TDesignMenu>& Candidate) const
		{
			if (!Candidate || !Candidate->Source || !Root)
				return false;
			if (!Candidate->PopupRoot)
				return Menu == Candidate && Root.Get()->GetMainMenu().GetIdentity() == Candidate->Source.GetIdentity();
			auto* Owner = Candidate->Source.Get();
			while (Owner && Owner != Root.Get())
				Owner = Owner->GetOwner();
			return Owner == Root.Get();
		}

		std::uint64_t UpdateSerial = 0;
		unsigned AdornmentWork = 0;
		std::uint64_t Generation = 0;
		bool Active = false;
		bool AdornmentFailed = false;
		bool Building = false;
		bool Retiring = false;
		bool Detached = false;
		bool Captured = false;
		bool ReadsHeld = false;
		std::weak_ptr<TDesignUpdateStorage> RetainedUpdate;
	};

	struct TDesignUpdateStorage
	{
		std::shared_ptr<TDesignAttachment> State;
		std::unique_ptr<TAccessiblePublicationBatch> Publication;
		TComponentRef<TDesignSurface> Surface;
		HWND SurfaceWindow = nullptr;
		std::uint64_t NativeGeneration = 0;
		TDpi Dpi{ 96 };

		struct TWindow
		{
			TComponentRef<TWinControl> Source;
			HWND Window;
			std::uint64_t Generation;
		};

		std::vector<TWindow> Windows;
		TComponentRef<TWinControl> NativeRoot;
		std::size_t RecreationCount = 0;
		bool Ready = false, Published = false;
	};

	struct TDesignNativeOrigin
	{
		struct TWindow
		{
			TComponentRef<TWinControl> Source;
			HWND Window;
			std::uint64_t Generation;
		};

		std::weak_ptr<TDesignAttachment> State;
		TComponentRef<TDesignSurface> Surface;
		HWND Window = nullptr;
		std::uint64_t Generation = 0;
		TDpi Dpi{ 96 };
		std::vector<TWindow> Windows;
	};

	bool DesignReadsHeld(const std::shared_ptr<TDesignAttachment>& State)
	{
		return State && State->ReadsHeld;
	}

	struct TQueuedDesignSource
	{
		std::shared_ptr<TDesignAttachment> State;
		TComponentRef<TWinControl> Control;
		HWND Window = nullptr, PhysicalWindow = nullptr, Focus = nullptr;
		std::uint64_t NativeGeneration = 0;
	};

	// An attached design surface provides these operations to its projected controls and the message loop.
	struct TDesignProjection
	{
		virtual bool BeginRealization(TWinControl& Control, std::unique_ptr<TProjectionRealization>& Work) const = 0;
		virtual bool ReleaseRetained(TWinControl&) const = 0;
		virtual void Release(TWinControl& Control, bool Disposal) const = 0;
		virtual TPixelBounds Bounds(const TWinControl& Control, TPixelBounds Value, std::optional<TDpi> Dpi) const = 0;
		virtual void Created(TWinControl& Control) const = 0;
		virtual void CreatedChildren(TWinControl& Control, HWND Field, HWND List) const = 0;
		virtual void CreatedNested(TWinControl& Control, std::shared_ptr<const std::vector<HWND>> Windows) const = 0;
		virtual void Destroyed(const std::shared_ptr<TDesignAttachment>& State) const = 0;
		virtual bool IsValid(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation) const = 0;
		virtual void RequireValid(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation) const = 0;
		virtual void Basis(TWinControl& Control, bool Force) const = 0;
		virtual void ViewChanged(TWinControl& Control) const = 0;
		virtual void Restack(TWinControl& Parent) const = 0;
		virtual bool Message(TWinControl& Control, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) const = 0;
		virtual void PaintGrid(TWinControl& Control, HDC Dc, TNativePaintLease Paint) const = 0;
		virtual bool DispatchStale(
			const std::shared_ptr<TDesignAttachment>& State, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) const = 0;
		virtual bool IsCurrent(const std::shared_ptr<TDesignAttachment>& State) const = 0;
		virtual TQueuedDesignSource CaptureQueuedSource(const std::shared_ptr<TDesignAttachment>& State, HWND Window) const = 0;
		virtual bool QueuedSourceCurrent(const TQueuedDesignSource& Source) const = 0;
		virtual bool StaleRetrievedInput(
			const std::shared_ptr<TDesignAttachment>& State, const std::shared_ptr<TDesignEpoch>& Retrieved, const MSG& Message) const = 0;
		virtual bool DeliverPreviewKey(const std::shared_ptr<TDesignAttachment>& State, MSG& Message) const = 0;
		virtual void Deactivate(const std::shared_ptr<TDesignAttachment>& State, HWND Window) const = 0;
		virtual std::function<void()> PrepareDecorations(const std::shared_ptr<TDesignAttachment>& State, TDpi Dpi) const = 0;
#ifdef DCL_RUNTIME_INSTRUMENTED
		virtual void Retrieved(const TDesignEpoch&, const MSG&) const = 0;
#endif
	};

	namespace
	{
		thread_local TDesignFault DesignFault = TDesignFault::None;
		thread_local int FaultAfter = 0;
		thread_local void (*QueueHook)() = nullptr;
		thread_local void (*RetrieveHook)() = nullptr;
		thread_local std::exception_ptr DesignRetrieveFailure;
		thread_local void (*RegionHook)() = nullptr;
		thread_local std::array<void (*)(), 2> ProjectionHooks{};

		bool Keyboard(UINT Message)
		{
			return Message >= WM_KEYFIRST && Message <= WM_KEYLAST;
		}

		bool Pointer(UINT Message)
		{
			return (Message >= WM_MOUSEFIRST && Message <= WM_MOUSELAST) || (Message >= WM_NCMOUSEMOVE && Message <= WM_NCXBUTTONDBLCLK);
		}

		bool InputMessage(UINT Message)
		{
			return Keyboard(Message) || Pointer(Message) || Message == BM_CLICK || Message == WM_CONTEXTMENU || Message == WM_SYSCOMMAND ||
				Message == WM_CLOSE || Message == WM_CAPTURECHANGED || Message == WM_CANCELMODE || Message == WM_KILLFOCUS ||
				(Message >= WM_IME_STARTCOMPOSITION && Message <= WM_IME_KEYLAST) || (Message >= WM_CUT && Message <= WM_UNDO) ||
				Message == EM_REPLACESEL;
		}

		void Fault(TDesignFault Kind)
		{
			if (DesignFault != Kind)
			{
				return;
			}
			if (FaultAfter-- > 0)
			{
				return;
			}
			DesignFault = TDesignFault::None;
			throw std::system_error(ERROR_NOT_ENOUGH_MEMORY, std::system_category(), "injected native Design operation");
		}

		void Hook(void (*&Function)())
		{
			auto Once = Function;
			Function = nullptr;
			if (Once)
			{
				Once();
			}
		}

		void RetrievedDesignHook() noexcept
		{
			try
			{
				Hook(RetrieveHook);
			}
			catch (...)
			{
				if (!DesignRetrieveFailure)
					DesignRetrieveFailure = std::current_exception();
			}
		}

	}

	struct TDesignAccess final : TDesignProjection
	{
		static std::shared_ptr<const TDesignNativeOrigin> CaptureOrigin(TDesignSurface&);
		static bool OriginCurrent(const std::shared_ptr<const TDesignNativeOrigin>&, TDesignSurface&);
		static std::shared_ptr<TDesignUpdateStorage> BeginRetained(TDesignSurface& Surface, TForm& Root);
		static bool RetainedCurrent(const TDesignUpdateStorage&);
		static bool Within(const TWinControl&, const TWinControl&);
		bool ReleaseRetained(TWinControl&) const override;

		struct TRetainedNativeWork final : TProjectionRealization
		{
			std::shared_ptr<TDesignUpdateStorage> Update;
			bool Owner = false, Complete = false, Realization = false;
			explicit TRetainedNativeWork(TWinControl&, bool Realize = false);
			~TRetainedNativeWork() noexcept override;
			void Finish() override;
		};

		bool BeginRealization(TWinControl& Control, std::unique_ptr<TProjectionRealization>& Work) const override
		{
			const auto State = Control.Design_;
			if (!State->RetainedUpdate.expired())
				Work = std::make_unique<TRetainedNativeWork>(Control, true);
			else if (!State->Building)
			{
				if (!Current(State))
					throw std::logic_error("Design host unavailable.");
				State->Surface.Get()->RefreshView();
				return true;
			}
			return false;
		}

		std::function<void()> PrepareDecorations(const std::shared_ptr<TDesignAttachment>& State, TDpi Dpi) const override
		{
			auto& Surface = *State->Surface.Get();
			const auto Source = State->Root.Get()->GetMainMenu();
			auto Menu = Source ? TDesignMenu::Prepare(*Source.Get(), Surface.GetHandle(), Dpi) : nullptr;
			auto Grid = PrepareGrid(Surface, Surface.Grid_, Dpi);
			return [State, Menu = std::move(Menu), Grid = std::move(Grid)]() mutable
			{
				State->Popup.reset();
				State->Menu = std::move(Menu);
				State->Surface.Get()->GridView_ = std::move(Grid);
			};
		}

		bool IsValid(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation) const override
		{
			return Valid(State, Generation);
		}

		void RequireValid(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation) const override
		{
			Require(State, Generation);
		}

		bool IsCurrent(const std::shared_ptr<TDesignAttachment>& State) const override
		{
			return Current(State);
		}

#ifdef DCL_RUNTIME_INSTRUMENTED
		void Retrieved(const TDesignEpoch& Epoch, const MSG& Message) const override
		{
			if (Epoch.Contains(Message.hwnd) && (InputMessage(Message.message) || Epoch.ListInput(Message.hwnd, Message.message)))
				RetrievedDesignHook();
		}
#endif

		static void RealizeRetained(TDesignUpdateStorage&);

		static std::shared_ptr<const TDesignGridData> PrepareGrid(TDesignSurface& Surface, const TDesignGrid& Grid, TDpi Dpi)
		{
			return Grid.Visible_ ? PrepareDesignGrid(Grid.Spacing_, Dpi, Surface.Handle_, Surface.NativeGeneration_) : nullptr;
		}

		static bool GridCurrent(TDesignSurface& Surface, HWND Window, std::uint64_t NativeGeneration, std::optional<TDpi> Dpi, std::uint64_t Revision)
		{
			return Surface.Handle_ == Window && Surface.NativeGeneration_ == NativeGeneration && Surface.GetWindowDpi() == Dpi &&
				Surface.GridRevision_ == Revision;
		}

		static std::uint64_t NativeGeneration(const TDesignSurface& Surface)
		{
			return Surface.NativeGeneration_;
		}

		static bool HasNativePresentationWork(const TWinControl& C)
		{
			return C.HasNativePresentationWork();
		}

		static std::shared_ptr<TPreparedControlPresentation> PrepareNativePresentation(TWinControl& C, TDpi Dpi)
		{
			return C.PrepareNativePresentation(Dpi);
		}

		TQueuedDesignSource CaptureQueuedSource(const std::shared_ptr<TDesignAttachment>& State, HWND Window) const override
		{
			if (!State || !Current(State) || !State->Active || !State->Epoch->Contains(Window))
				return {};
			TWinControl* Control = nullptr;
			if (State->Surface.Get()->GetHandle() == Window)
				Control = State->Surface.Get();
			else
				for (const auto& Ref : State->Controls)
					if (Ref && Ref.Get()->GetHandle() == Window)
					{
						Control = Ref.Get();
						break;
					}
			if (!Control)
				return {};
			return { State, TComponentRef<TWinControl>(*Control), Window, GetAncestor(Window, GA_ROOT), GetFocus(), Control->NativeGeneration_ };
		}

		bool QueuedSourceCurrent(const TQueuedDesignSource& Source) const override
		{
			return Source.Control && Current(Source.State) && Source.State->Active && Source.Control.Get()->GetHandle() == Source.Window &&
				Source.Control.Get()->NativeGeneration_ == Source.NativeGeneration && Source.State->Epoch->Contains(Source.Window) &&
				GetFocus() == Source.Focus && GetAncestor(Source.Window, GA_ROOT) == Source.PhysicalWindow;
		}

		void PaintGrid(TWinControl& Control, HDC Dc, TNativePaintLease Paint = {}) const override
		{
			if (Paint && !Paint->Current)
				return;
			const auto State = Control.Design_;
			if (!State || !Current(State))
				return;
			const auto& Surface = *State->Surface.Get();
			const auto Grid = Surface.GridView_;
			if (!Grid ||
				std::find_if(State->GridParents.begin(), State->GridParents.end(),
					[&](const auto& Ref)
					{
						return Ref.Get() == &Control;
					}) == State->GridParents.end())
				return;
			if (Grid->SurfaceWindow != Surface.Handle_ || Grid->NativeGeneration != Surface.NativeGeneration_ ||
				Surface.GetWindowDpi() != Grid->Pixels.Dpi || Control.GetWindowDpi() != Grid->Pixels.Dpi)
				return;
			RECT Client{};
			if (!GetClientRect(Control.GetHandle(), &Client))
				NativeError("Design grid client");
			if (Client.right <= 0 || Client.bottom <= 0)
				return;
			PaintDesignGrid(*Grid, Dc, Client, false, std::move(Paint));
		}

		static bool InvalidateBackdrop(const std::shared_ptr<TDesignAttachment>& State) noexcept;
		static void DropAdornment(const std::shared_ptr<TDesignAttachment>& State) noexcept;
		static void SetAdornment(
			const std::shared_ptr<TDesignAttachment>& State, std::span<const TDesignAdornmentCell> Cells, TDesignAdornmentUpdate Update);
		void Basis(TWinControl& Control, bool Force = false) const override;

		void ViewChanged(TWinControl& Control) const override
		{
			const auto State = Control.Design_;
			if (State && !State->Building && State->Active && Current(State))
				Deliver(State, Record(State, TDesignInputKind::ViewChanged));
		}

		static bool MenuInput(const std::shared_ptr<TDesignAttachment>& State, TDesignInput& Input);
		static void ValidatePlaneUpdate(const std::shared_ptr<TDesignAttachment>& State, TDesignAdornmentUpdate Update);
		static void PublishPlane(const std::shared_ptr<TDesignAttachment>& State, TAdornmentData Data, TDesignAdornmentUpdate Update,
			const std::shared_ptr<TDesignMenu>& Menu = {}, bool ReplacePopup = false);
		static void PublishMenuPanels(
			const std::shared_ptr<TDesignAttachment>& State, const std::shared_ptr<TDesignMenu>& Menu, const std::shared_ptr<TDesignEpoch>& Epoch);
		void Restack(TWinControl& Parent) const override;
		static LRESULT CALLBACK PlaneProcedure(HWND, UINT, WPARAM, LPARAM);

		bool DispatchStale(const std::shared_ptr<TDesignAttachment>& State, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) const override
		{
			const auto Session = State->Session.lock();
			const auto* Pending = Session->PendingDesignMessage;
			const auto* Epoch = Session->PendingDesign;
			return Pending && Epoch && *Epoch && (*Epoch)->Contains(Window) && (InputMessage(Message) || (*Epoch)->ListInput(Window, Message)) &&
				Pending->hwnd == Window && Pending->message == Message && Pending->wParam == WParam && Pending->lParam == LParam &&
				(State->Epoch != *Epoch || State->Generation != (*Epoch)->Generation || !Current(State) || !State->Active);
		}

		static bool Current(const std::shared_ptr<TDesignAttachment>& State)
		{
			auto* Surface = State->Surface.Get();
			return !State->Detached && Surface && State->Root && Surface->Attachment_ == State && Surface->Handle_;
		}

		static bool Valid(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation)
		{
			return Current(State) && State->Generation == Generation;
		}

		static bool ProjectionLive(const std::shared_ptr<TDesignAttachment>& State)
		{
			for (std::size_t Index = 0; Index < State->Controls.size(); ++Index)
			{
				auto* Control = State->Controls[Index].Get();
				if (!Control || !Control->Handle_ || Control->Handle_ != State->Epoch->Windows[Index + 1])
				{
					return false;
				}
			}
			return true;
		}

		static void Require(const std::shared_ptr<TDesignAttachment>& State, std::uint64_t Generation)
		{
			if (!Valid(State, Generation))
			{
				throw std::logic_error("Design attachment changed during native work.");
			}
			if (State->Building && State->CreationError)
			{
				std::rethrow_exception(State->CreationError);
			}
		}

		static void Advance(TDesignAttachment& State)
		{
			if (State.Generation != std::numeric_limits<std::uint64_t>::max())
			{
				++State.Generation;
			}
			if (auto* Surface = State.Surface.Get())
			{
				Surface->Generation_ = State.Generation;
			}
		}

		static void Deliver(const std::shared_ptr<TDesignAttachment>& State, TDesignInput Input)
		{
			if (State->ReadsHeld && Input.Kind != TDesignInputKind::Cancel)
				return;
			auto* Surface = State->Surface.Get();
			if (!Surface || Surface->Attachment_ != State || (State->Detached && Input.Kind != TDesignInputKind::Cancel))
			{
				return;
			}
			const auto Session = State->Session.lock();
			// This scope also protects calls made synchronously by public surface methods.
			try
			{
				TDispatchScope Dispatch(Surface->GetContext());
				ApplicationCallback(
					[&]
					{
						Surface->DesignInput(Input);
					});
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
			// No raw component access after the application boundary.
		}

		static TDesignInput Record(const std::shared_ptr<TDesignAttachment>& State, TDesignInputKind Kind)
		{
			TDesignInput Result;
			Result.Kind = Kind;
			Result.Generation = State->Generation;
			Result.Shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
			Result.Control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
			Result.Alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
			return Result;
		}

		static void Cancel(const std::shared_ptr<TDesignAttachment>& State, bool Notify = true)
		{
			if (!State->Captured)
			{
				return;
			}
			State->Captured = false;
			auto* Surface = State->Surface.Get();
			if (Surface && GetCapture() == Surface->Handle_)
			{
				if (!ReleaseCapture())
				{
					NativeError("ReleaseCapture");
				}
			}
			if (Notify && !State->Retiring)
			{
				Deliver(State, Record(State, TDesignInputKind::Cancel));
			}
		}

		static void Unlink(const std::shared_ptr<TDesignAttachment>& State)
		{
			for (const auto& Ref : State->Controls)
			{
				if (auto* Control = Ref.Get(); Control && Control->Design_ == State)
				{
					Control->Design_.reset();
				}
			}
			if (auto* Surface = State->Surface.Get(); Surface && Surface->Attachment_ == State)
			{
				Surface->Attachment_.reset();
			}
			if (auto Session = State->Session.lock(); Session && Session->Design.lock() == State)
			{
				Session->Design.reset();
			}
			State->Detached = true;
		}

		static void Retire(const std::shared_ptr<TDesignAttachment>& State, TWinControl* Root = nullptr, bool Detach = false, bool KeepView = false)
		{
			if (Detach)
			{
				State->Detached = true;
			}
			if (State->Retiring)
			{
				return;
			}
			State->Retiring = true;
			const bool WasActive = State->Active;
			State->Active = false;
			State->Building = false;
			if (State->Plane)
			{
				State->Plane->Published = false;
			}

			struct TQuitRestoration
			{
				bool Pending = false;
				int Code = 0;

				~TQuitRestoration()
				{
					if (Pending)
					{
						PostQuitMessage(Code);
					}
				}
			} Quit;

			const bool Notify = State->Captured;

			struct TFailedRetirement
			{
				const std::shared_ptr<TDesignAttachment>& State;
				bool KeepView, WasActive, Notify, Complete = false;

				~TFailedRetirement() noexcept
				{
					if (Complete)
					{
						return;
					}
					DropAdornment(State);
					State->Retiring = false;
					State->Active = KeepView && WasActive && Current(State) && ProjectionLive(State);
					if (Notify)
					{
						Deliver(State, Record(State, TDesignInputKind::Cancel));
					}
					if (State->Detached)
					{
						Unlink(State);
					}
				}
			} Cleanup{ State, KeepView, WasActive, Notify };

			// Exhaustion still permits teardown, but prevents any later realization.
			Advance(*State);
			Cancel(State, false);
			const auto Epoch = State->Epoch;
			if (Epoch)
			{
				const HWND Focus = GetFocus();
				if (Epoch->Contains(Focus) && Focus != Epoch->Canvas)
				{
					if (auto* Surface = State->Surface.Get())
						TFormAccess::Focus(*Surface, Surface->Handle_);
				}
				Epoch->ForEachWindow(
					[&](HWND Window)
					{
						// PeekMessage can execute sent callbacks: never borrow object storage across it.
						MSG Message{};
						const auto Drain = [&](UINT First, UINT Last)
						{
							Hook(QueueHook);
							while (PeekMessageW(&Message, Window, First, Last, PM_REMOVE))
							{
								// WM_QUIT bypasses HWND/range filtering. Restore it once after all
								// retirement work, rather than re-reading it in the next drain.
								if (Message.message == WM_QUIT)
								{
									if (!Quit.Pending)
									{
										Quit.Pending = true;
										Quit.Code = static_cast<int>(Message.wParam);
									}
									continue;
								}
								if (State->Epoch != Epoch)
								{
									break;
								}
							}
						};
						Drain(WM_KEYFIRST, WM_KEYLAST);
						Drain(WM_MOUSEFIRST, WM_MOUSELAST);
						Drain(WM_NCMOUSEMOVE, WM_NCXBUTTONDBLCLK);
						Drain(BM_CLICK, BM_CLICK);
						Drain(WM_CONTEXTMENU, WM_CONTEXTMENU);
						Drain(WM_SYSCOMMAND, WM_SYSCOMMAND);
						Drain(WM_CLOSE, WM_CLOSE);
						Drain(WM_CAPTURECHANGED, WM_CAPTURECHANGED);
						Drain(WM_CANCELMODE, WM_CANCELMODE);
						Drain(WM_KILLFOCUS, WM_KILLFOCUS);
						Drain(WM_IME_STARTCOMPOSITION, WM_IME_KEYLAST);
						Drain(WM_CUT, WM_UNDO);
						Drain(EM_REPLACESEL, EM_REPLACESEL);
						if (Epoch->ListInput(Window, LB_SETCURSEL))
						{
							for (const UINT Code :
								{ LB_SETCURSEL, LB_SELECTSTRING, LB_SETSEL, LB_SELITEMRANGE, LB_SELITEMRANGEEX, LB_SETCARETINDEX, LB_SETANCHORINDEX })
								Drain(Code, Code);
						}
					});
			}
			DropAdornment(State);
			if (!Root)
			{
				Root = State->Root.Get();
			}
			if (!KeepView && Root && Root->Design_ == State)
			{
				Root->MarkNativeSuppressed(1);
				try
				{
					Root->ReleaseNative();
				}
				catch (...)
				{
					Root->MarkNativeSuppressed(-1);
					State->Retiring = false;
					throw;
				}
				Root->MarkNativeSuppressed(-1);
			}
			State->Retiring = false;
			if (KeepView && WasActive && Current(State) && ProjectionLive(State))
			{
				State->Active = true;
			}
			if (!KeepView)
			{
				State->Menu.reset();
				State->Popup.reset();
			}
			Cleanup.Complete = true;
			if (Notify)
			{
				Deliver(State, Record(State, TDesignInputKind::Cancel));
			}
			if (State->Detached)
			{
				Unlink(State);
			}
		}

		static TDesignSurface* SurfaceOf(TWinControl& Control)
		{
			return Control.GetClassIdentity().IsA(TDesignSurface::StaticIdentity()) ? static_cast<TDesignSurface*>(&Control) : nullptr;
		}

		void Release(TWinControl& Control, bool Disposal) const override
		{
			auto State = Control.Design_;
			if (State)
			{
				// Disposal may have expired weak references already; this component is still complete.
				Retire(State, TControlAccess::Form(Control), Disposal);
				if (Disposal)
				{
					Control.Design_.reset();
				}
				return;
			}
			if (auto* Surface = SurfaceOf(Control); Surface && Surface->Attachment_)
			{
				State = Surface->Attachment_;
				Retire(State, nullptr, Disposal);
				if (Disposal)
				{
					Surface->Attachment_.reset();
				}
			}
			if (Disposal)
			{
				State = Control.Session_->Design.lock();
				if (State && State->Shell.GetIdentity() == Control.GetIdentity())
				{
					Retire(State, nullptr, true);
				}
			}
		}

		TPixelBounds Bounds(const TWinControl& Control, TPixelBounds Value, std::optional<TDpi> Dpi) const override
		{
			const auto State = Control.Design_;
			if (State && Control.Kind_ == TWinControl::TNativeKind::Form)
			{
				auto* Surface = State->Surface.Get();
				if (!Surface)
				{
					throw std::logic_error("Design surface unavailable.");
				}
				const auto Position = LogicalToPixels(Surface->Origin_, Dpi ? *Dpi : *Surface->GetWindowDpi());
				Value.Left = Position.X;
				Value.Top = Position.Y;
				Detail::ValidatePixelBounds(Value);
			}
			return Value;
		}

		void Created(TWinControl& Control) const override
		{
			const auto State = Control.Design_;
			if (!State)
			{
				return;
			}
			const auto Generation = State->Generation;
			Require(State, Generation);
			for (std::size_t Index = 0; Index < State->Controls.size(); ++Index)
			{
				if (State->Controls[Index].Get() == &Control)
				{
					State->Epoch->Windows[Index + 1] = Control.Handle_;
					State->Epoch->ListWindows[Index] = Control.Kind_ == TWinControl::TNativeKind::ListBox ? Control.Handle_ : nullptr;
					break;
				}
			}
		}

		void CreatedChildren(TWinControl& Control, HWND Field, HWND List) const override
		{
			const auto State = Control.Design_;
			if (!State)
				return;
			Require(State, State->Generation);
			for (std::size_t I = 0; I < State->Controls.size(); ++I)
				if (State->Controls[I].Get() == &Control)
				{
					State->Epoch->Windows[State->Controls.size() + 1 + 2 * I] = Field != Control.Handle_ ? Field : nullptr;
					State->Epoch->Windows[State->Controls.size() + 2 + 2 * I] = List != Control.Handle_ && List != Field ? List : nullptr;
					break;
				}
		}

		void CreatedNested(TWinControl& Control, std::shared_ptr<const std::vector<HWND>> Windows) const override
		{
			const auto State = Control.Design_;
			if (!State)
				return;
			Require(State, State->Generation);
			for (std::size_t I = 0; I < State->Controls.size(); ++I)
				if (State->Controls[I].Get() == &Control)
				{
					State->Epoch->NestedWindows[I] = std::move(Windows);
					break;
				}
		}

		bool Message(TWinControl& Control, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) const override
		{
			auto State = Control.Design_;
			if (!State)
			{
				if (auto* Surface = SurfaceOf(Control))
					State = Surface->Attachment_;
			}
			if (!State)
			{
				return false;
			}
			if (State->ReadsHeld && InputMessage(Message))
			{
				Result = 0;
				return true;
			}
			if (DispatchStale(State, Window, Message, WParam, LParam))
			{
				Result = 0;
				return true;
			}
			if (Message == WM_WINDOWPOSCHANGING)
			{
				const auto* Position = reinterpret_cast<WINDOWPOS*>(LParam);
				if ((!(Position->flags & SWP_NOMOVE) || !(Position->flags & SWP_NOSIZE)) && !State->Building && !Control.ApplyingBounds_ &&
					!Control.Creating_)
				{
					Basis(Control);
				}
			}
			const bool Projection = Control.Design_ != nullptr;
			// This frame is document-sized, not interactively track-sized. Default handling
			// imposes a native frame minimum even for programmatic zero/small bounds.
			if (Projection && Control.Kind_ == TWinControl::TNativeKind::Form && Message == WM_WINDOWPOSCHANGING)
			{
				Result = 0;
				return true;
			}
			if (Projection && Control.Kind_ == TWinControl::TNativeKind::Form && State->Menu)
			{
				const auto Menu = State->Menu;
				const auto Generation = State->Generation;
				if (Message == WM_NCCALCSIZE)
				{
					auto& Rect = WParam ? reinterpret_cast<NCCALCSIZE_PARAMS*>(LParam)->rgrc[0] : *reinterpret_cast<RECT*>(LParam);
					const auto Outer = Rect;
					Result = DefWindowProcW(Window, Message, WParam, LParam);
					if (Valid(State, Generation) && Control.GetHandle() == Window && State->Menu == Menu)
						Menu->Calculate(Rect, Outer);
					return true;
				}
				if (Message == WM_NCPAINT)
				{
					Result = DefWindowProcW(Window, Message, WParam, LParam);
					if (Valid(State, Generation) && Control.GetHandle() == Window && State->Menu == Menu && Menu->Source &&
						State->Root.Get()->GetMainMenu().GetIdentity() == Menu->Source.GetIdentity())
					{
						TWindowDc Dc(Window, true);
						Menu->Paint(Dc.Value, false);
					}
					return true;
				}
			}
			if (Message == WM_SETCURSOR && LOWORD(LParam) == HTCLIENT && Current(State))
			{
				const auto Generation = State->Generation;
				auto* Surface = State->Surface.Get();
				const auto Cursor = Surface->GetDesignCursor();
				if (!Valid(State, Generation))
				{
					Result = 0;
					return true;
				}
				if (Cursor)
				{
					SetCursor(Cursor);
					Result = TRUE;
					return true;
				}
			}
			if (Message == WM_GETDLGCODE)
			{
				Result = DLGC_WANTALLKEYS | DLGC_WANTTAB;
				return true;
			}
			if (Projection && Message == WM_NCHITTEST && Control.Kind_ == TWinControl::TNativeKind::Form)
			{
				Result = HTCLIENT;
				return true;
			}
			if (Projection && Message == WM_SETFOCUS)
			{
				if (auto* Surface = State->Surface.Get(); Current(State))
				{
					TFormAccess::Focus(*Surface, Surface->Handle_);
				}
				Result = 0;
				return true;
			}
			if (!Projection && (Message == WM_CAPTURECHANGED || Message == WM_CANCELMODE || Message == WM_KILLFOCUS))
			{
				Cancel(State);
				Result = 0;
				return Message != WM_KILLFOCUS;
			}
			if (Message == WM_CONTEXTMENU)
			{
				Result = 0;
				if (Current(State) && State->Active && !State->Retiring)
				{
					auto Input = Record(State, TDesignInputKind::ContextMenu);
					Input.Target = Projection ? TComponentRef<TWinControl>(Control) : TComponentRef<TWinControl>{};
					const POINT ScreenPixels{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };
					Input.ScreenPosition = { ScreenPixels.x, ScreenPixels.y };
					if ((ScreenPixels.x != -1 || ScreenPixels.y != -1) && !PointerPositions(State, Input, ScreenPixels))
						return true;
					Deliver(State, Input);
				}
				return true;
			}
			if (Projection &&
				(Message == WM_COMMAND || Message == WM_NOTIFY || Message == WM_SYSCOMMAND || Message == WM_CLOSE || Message == BM_CLICK))
			{
				Result = 0;
				return true;
			}
			return Input(
				State, Projection ? TComponentRef<TWinControl>(Control) : TComponentRef<TWinControl>{}, Window, Message, WParam, LParam, Result);
		}

		static std::optional<POINT> PointerPositions(const std::shared_ptr<TDesignAttachment>& State, TDesignInput& Input, POINT ScreenPixels)
		{
			const auto Generation = State->Generation;
			auto* Surface = State->Surface.Get();
			auto* Root = State->Root.Get();
			POINT SurfacePixels = ScreenPixels;
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, Surface->Handle_, &SurfacePixels, 1) && GetLastError())
				NativeError("Design surface pointer MapWindowPoints");
			if (!Valid(State, Generation))
				return {};
			Input.ScreenPosition = { ScreenPixels.x, ScreenPixels.y };
			Input.SurfacePosition = Surface->SurfacePixelsToLogical({ SurfacePixels.x, SurfacePixels.y });
			POINT FormPixels = SurfacePixels;
			SetLastError(0);
			if (!MapWindowPoints(Surface->Handle_, Root->Handle_, &FormPixels, 1) && GetLastError())
				NativeError("Design form pointer MapWindowPoints");
			if (!Valid(State, Generation))
				return {};
			Input.FormPosition = PixelsToLogical(TPixelPoint{ FormPixels.x, FormPixels.y }, Root->GetWindowDpi().value());
			return SurfacePixels;
		}

		static bool Input(const std::shared_ptr<TDesignAttachment>& State, TComponentRef<TWinControl> Target, HWND Window, UINT Message,
			WPARAM WParam, LPARAM LParam, LRESULT& Result)
		{
			if (!Keyboard(Message) && !Pointer(Message))
			{
				return false;
			}
			Result = 0;
			if (State->Projection.DispatchStale(State, Window, Message, WParam, LParam))
			{
				return true;
			}
			if (!Current(State) || !State->Active || State->Retiring)
			{
				return true;
			}
			const auto Generation = State->Generation;
			if (!Target && Message == WM_SYSCHAR)
			{
				return false;
			}
			// Let the native procedure generate WM_CONTEXTMENU from these inputs.
			if (Message == WM_RBUTTONUP || Message == WM_NCRBUTTONUP || (Keyboard(Message) && (WParam == VK_APPS || WParam == VK_F10)))
				return false;
			if (Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN)
			{
				auto Input = Record(State, TDesignInputKind::KeyDown);
				Input.Key = static_cast<UINT>(WParam);
				if (!MenuInput(State, Input))
					Deliver(State, Input);
				return true;
			}
			if (Keyboard(Message))
			{
				return true;
			}
			TDesignInputKind Kind;
			switch (Message)
			{
				case WM_LBUTTONDOWN:
				case WM_RBUTTONDOWN:
				case WM_MBUTTONDOWN:
				case WM_XBUTTONDOWN:
				case WM_NCLBUTTONDOWN:
				case WM_NCRBUTTONDOWN:
				case WM_NCMBUTTONDOWN:
				case WM_NCXBUTTONDOWN:
				case WM_LBUTTONDBLCLK:
				case WM_RBUTTONDBLCLK:
				case WM_MBUTTONDBLCLK:
				case WM_XBUTTONDBLCLK:
				case WM_NCLBUTTONDBLCLK:
				case WM_NCRBUTTONDBLCLK:
				case WM_NCMBUTTONDBLCLK:
				case WM_NCXBUTTONDBLCLK:
					Kind = TDesignInputKind::PointerDown;
					break;
				case WM_LBUTTONUP:
				case WM_RBUTTONUP:
				case WM_MBUTTONUP:
				case WM_XBUTTONUP:
				case WM_NCLBUTTONUP:
				case WM_NCRBUTTONUP:
				case WM_NCMBUTTONUP:
				case WM_NCXBUTTONUP:
					Kind = TDesignInputKind::PointerUp;
					break;
				case WM_MOUSEMOVE:
				case WM_NCMOUSEMOVE:
					Kind = TDesignInputKind::PointerMove;
					break;
				case WM_MOUSEWHEEL:
				case WM_MOUSEHWHEEL:
					Kind = TDesignInputKind::PointerWheel;
					break;
				default:
					return true;
			}
			auto Input = Record(State, Kind);
			Input.Target = Target;
			Input.Button = Message;
			Input.WheelDelta = Kind == TDesignInputKind::PointerWheel ? GET_WHEEL_DELTA_WPARAM(WParam) : 0;
			POINT ScreenPixels{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) };
			HWND From = Window;
			if ((Message >= WM_NCMOUSEMOVE && Message <= WM_NCXBUTTONDBLCLK) || Kind == TDesignInputKind::PointerWheel)
				From = HWND_DESKTOP;
			SetLastError(0);
			if (!MapWindowPoints(From, HWND_DESKTOP, &ScreenPixels, 1) && GetLastError())
				NativeError("Design screen pointer MapWindowPoints");
			const auto SurfacePixels = PointerPositions(State, Input, ScreenPixels);
			if (!SurfacePixels)
				return true;
			auto* Surface = State->Surface.Get();
			const auto Canvas = Surface->Handle_;
			if (Kind == TDesignInputKind::PointerDown)
			{
				TFormAccess::Focus(*State->Surface.Get(), Canvas);
				if (!Valid(State, Generation))
				{
					return true;
				}
			}
			if (Kind == TDesignInputKind::PointerDown && Target && Target.Get()->GetClassIdentity().IsA(TToolBar::StaticIdentity()))
			{
				auto* Bar = static_cast<TToolBar*>(Target.Get());
				POINT Point = *SurfacePixels;
				SetLastError(0);
				if (!MapWindowPoints(Canvas, Window, &Point, 1) && GetLastError())
					NativeError("Design toolbar hit mapping");
				for (std::size_t I = 0; I < Bar->GetItemCount(); ++I)
				{
					const auto Bounds = PixelBoundsToRect(Bar->GetItemRect(I).value());
					if (!Valid(State, Generation))
						return true;
					if (PtInRect(&Bounds, Point))
					{
						Input.HitPart = TComponentRef<TComponent>(Bar->GetItem(I));
						break;
					}
				}
			}
			if (MenuInput(State, Input))
				return true;
			Deliver(State, Input);
			return true;
		}

		bool StaleRetrievedInput(
			const std::shared_ptr<TDesignAttachment>& State, const std::shared_ptr<TDesignEpoch>& Retrieved, const MSG& Message) const override
		{
			if (!State)
			{
				return false;
			}
			if (Retrieved && Retrieved->Contains(Message.hwnd) &&
				(State->Epoch != Retrieved || State->Generation != Retrieved->Generation || !State->Active || !Current(State)) &&
				(InputMessage(Message.message) || Retrieved->ListInput(Message.hwnd, Message.message)))
			{
				return true;
			}
			return false;
		}

		bool DeliverPreviewKey(const std::shared_ptr<TDesignAttachment>& State, MSG& Message) const override
		{
			if (!State)
			{
				return false;
			}
			if (!Keyboard(Message.message) || !State->Epoch || !State->Epoch->Contains(Message.hwnd))
			{
				return false;
			}
			if (Message.wParam == VK_APPS || Message.wParam == VK_F10)
				return false;
			if (Message.message == WM_SYSCHAR && State->Active && Current(State))
			{
				// Mnemonics belong to the physical Form, never its Design projection.
				Message.hwnd = State->Epoch->Canvas;
				return false;
			}
			if (State->Active && Current(State) && (Message.message == WM_KEYDOWN || Message.message == WM_SYSKEYDOWN))
			{
				auto Input = Record(State, TDesignInputKind::KeyDown);
				Input.Key = static_cast<UINT>(Message.wParam);
				Deliver(State, Input);
			}
			return true;
		}

		void Deactivate(const std::shared_ptr<TDesignAttachment>& State, HWND Window) const override
		{
			if (State && State->Shell && State->Shell.Get()->Handle_ == Window)
			{
				Cancel(State);
			}
		}

		void Destroyed(const std::shared_ptr<TDesignAttachment>& State) const override
		{
			if (!State || State->Retiring)
			{
				return;
			}
			State->Active = false;
			DropAdornment(State);
			Advance(*State);
			Cancel(State);
		}
	};

	namespace
	{
		std::shared_ptr<TDesignEpoch> PrepareEpoch(const std::shared_ptr<TDesignAttachment>&);
	}

	std::shared_ptr<const TDesignNativeOrigin> TDesignAccess::CaptureOrigin(TDesignSurface& Surface)
	{
		const auto State = Surface.Attachment_;
		if (!State || !Current(State) || !ProjectionLive(State))
			throw std::logic_error("Native Design origin is unavailable.");
		auto Origin = std::make_shared<TDesignNativeOrigin>();
		Origin->State = State;
		Origin->Surface = TComponentRef<TDesignSurface>(Surface);
		Origin->Window = Surface.Handle_;
		Origin->Generation = Surface.NativeGeneration_;
		Origin->Dpi = *Surface.GetWindowDpi();
		Origin->Windows.reserve(State->Controls.size());
		for (const auto& Ref : State->Controls)
		{
			auto* C = Ref.Get();
			if (!C)
				throw std::logic_error("Native Design origin member expired.");
			Origin->Windows.push_back({ Ref, C->Handle_, C->NativeGeneration_ });
		}
		return Origin;
	}

	bool TDesignAccess::OriginCurrent(const std::shared_ptr<const TDesignNativeOrigin>& Origin, TDesignSurface& Surface)
	{
		if (!Origin || Origin->Surface.Get() != &Surface || Surface.Handle_ != Origin->Window || Surface.NativeGeneration_ != Origin->Generation ||
			Surface.GetWindowDpi() != Origin->Dpi)
			return false;
		const auto State = Origin->State.lock();
		if (!State || !Current(State) || Surface.Attachment_ != State || Origin->Windows.size() != State->Controls.size())
			return false;
		for (std::size_t I = 0; I < Origin->Windows.size(); ++I)
		{
			const auto& W = Origin->Windows[I];
			auto* C = W.Source.Get();
			if (!C || State->Controls[I].Get() != C || C->Handle_ != W.Window || C->NativeGeneration_ != W.Generation)
				return false;
		}
		return true;
	}

	std::shared_ptr<const TDesignNativeOrigin> CaptureDesignNativeOrigin(TDesignSurface& Surface)
	{
		return TDesignAccess::CaptureOrigin(Surface);
	}

	bool DesignNativeOriginCurrent(const std::shared_ptr<const TDesignNativeOrigin>& Origin, TDesignSurface& Surface)
	{
		return TDesignAccess::OriginCurrent(Origin, Surface);
	}

	std::shared_ptr<TDesignUpdateStorage> TDesignAccess::BeginRetained(TDesignSurface& Surface, TForm& Root)
	{
		auto State = Surface.Attachment_;
		if (!State || !Current(State) || !State->Active || State->ReadsHeld || State->Root.Get() != &Root || !ProjectionLive(State))
			throw std::logic_error("Retained Design update requires the live published attachment.");
		auto Result = std::make_shared<TDesignUpdateStorage>();
		Result->State = State;
		Result->Surface = TComponentRef<TDesignSurface>(Surface);
		Result->SurfaceWindow = Surface.Handle_;
		Result->NativeGeneration = Surface.NativeGeneration_;
		Result->Dpi = *Surface.GetWindowDpi();
		Result->Publication = std::make_unique<TAccessiblePublicationBatch>(Root.GetContext());
		Result->Windows.reserve(State->Controls.size());
		for (const auto& Ref : State->Controls)
			Result->Windows.push_back({ Ref, Ref.Get()->Handle_, Ref.Get()->NativeGeneration_ });
		auto Epoch = PrepareEpoch(State);
		State->ReadsHeld = true;
		Retire(State, nullptr, false, true);
		Require(State, Epoch->Generation);
		State->Epoch = std::move(Epoch);
		State->Active = true;
		State->RetainedUpdate = Result;
		return Result;
	}

	bool TDesignAccess::RetainedCurrent(const TDesignUpdateStorage& Update)
	{
		const auto& State = Update.State;
		auto* Surface = Update.Surface.Get();
		return Surface && Current(State) && State->Active && State->ReadsHeld && State->RetainedUpdate.lock().get() == &Update &&
			Surface->Handle_ == Update.SurfaceWindow && Surface->NativeGeneration_ == Update.NativeGeneration &&
			Surface->GetWindowDpi() == Update.Dpi &&
			std::all_of(Update.Windows.begin(), Update.Windows.end(),
				[&](const auto& W)
				{
					auto* C = W.Source.Get();
					return C &&
						((Update.NativeRoot && Within(*C, *Update.NativeRoot.Get())) ||
							(C->Handle_ == W.Window && C->NativeGeneration_ == W.Generation));
				});
	}

	bool TDesignAccess::Within(const TWinControl& Child, const TWinControl& Parent)
	{
		for (auto* C = &Child; C; C = C->GetParent())
			if (C == &Parent)
				return true;
		return false;
	}

	TDesignAccess::TRetainedNativeWork::TRetainedNativeWork(TWinControl& Control, bool Realize)
		: Realization(Realize)
	{
		const auto State = Control.Design_;
		Update = State ? State->RetainedUpdate.lock() : nullptr;
		if (!Update)
			return;
		if (!RetainedCurrent(*Update))
			throw std::logic_error("Retained native source changed.");
		if (std::none_of(State->Controls.begin(), State->Controls.end(),
				[&](const auto& Ref)
				{
					return Ref.Get() == &Control;
				}))
			throw std::logic_error("Retained native target is outside its published map.");
		if (Update->NativeRoot)
		{
			if (!Within(Control, *Update->NativeRoot.Get()))
				throw std::logic_error("Retained native work escaped its receiver subtree.");
		}
		else
		{
			Update->NativeRoot = TComponentRef<TWinControl>(Control);
			Owner = true;
		}
	}

	void TDesignAccess::TRetainedNativeWork::Finish()
	{
		if (!Update)
			return;
		if (!RetainedCurrent(*Update))
			throw std::logic_error("Retained native work was superseded.");
		if (Owner)
		{
			if (Realization)
				for (const auto& W : Update->Windows)
					if (Within(*W.Source.Get(), *Update->NativeRoot.Get()))
					{
						const auto* Type = &W.Source.Get()->GetClassIdentity();
						if (!RetainedCurrent(*Update))
							throw std::logic_error("Retained visibility source changed.");
						auto& C = *W.Source.Get();
						ShowWindow(C.Handle_, DesignProjectionVisible(*Type, C.GetVisible()) && C.PresentedByParent() ? SW_SHOW : SW_HIDE);
						if (!RetainedCurrent(*Update))
							throw std::logic_error("Retained visibility publication was superseded.");
					}
			for (auto& W : Update->Windows)
				if (Within(*W.Source.Get(), *Update->NativeRoot.Get()))
				{
					W.Window = W.Source.Get()->Handle_;
					W.Generation = W.Source.Get()->NativeGeneration_;
				}
			Update->NativeRoot = {};
		}
		Complete = true;
	}

	TDesignAccess::TRetainedNativeWork::~TRetainedNativeWork() noexcept
	{
		if (Owner && Update)
		{
			Update->NativeRoot = {};
			if (!Complete)
				Update->State->Active = false;
		}
	}

	bool TDesignAccess::ReleaseRetained(TWinControl& Control) const
	{
		TRetainedNativeWork Work(Control);
		if (!Work.Update)
			return false;
		const auto State = Work.Update->State;
		const bool PreviousRetiring = State->Retiring;
		State->Retiring = true;
		Control.MarkNativeSuppressed(1);

		struct TReset
		{
			TComponentRef<TWinControl> Control;
			std::shared_ptr<TDesignAttachment> State;
			bool Previous;

			~TReset()
			{
				if (Control)
					Control.Get()->MarkNativeSuppressed(-1);
				State->Retiring = Previous;
			}
		} Reset{ TComponentRef<TWinControl>(Control), State, PreviousRetiring };

		Control.ReleaseNative();
		Work.Finish();
		++Work.Update->RecreationCount;
		return true;
	}

	void TDesignAccess::RealizeRetained(TDesignUpdateStorage& Update)
	{
		if (!RetainedCurrent(Update) || Update.NativeRoot || !ProjectionLive(Update.State))
			throw std::logic_error("Retained native projection is incomplete.");
		// Bound inspector rows depend on values elsewhere in the retained graph.
		// Refresh their existing view after every authored group has completed.
		for (const auto& Ref : Update.State->Controls)
		{
			if (Ref && Ref.Get()->GetClassIdentity().IsA(TPropertyGrid::StaticIdentity()))
			{
				auto* Grid = static_cast<TPropertyGrid*>(Ref.Get());
				if (!Grid->GetTarget())
					continue;
				Grid->RefreshView();
				if (!RetainedCurrent(Update))
					throw std::logic_error("Retained bound grid refresh was superseded.");
			}
		}
		auto& Root = *Update.State->Root.Get();
		const auto Source = Root.GetMainMenu();
		const auto Menu = Source ? TDesignMenu::Prepare(*Source.Get(), Update.SurfaceWindow, Update.Dpi) : std::shared_ptr<TDesignMenu>{};
		if (!RetainedCurrent(Update))
			throw std::logic_error("Retained menu preparation was superseded.");
		if (Menu || Update.State->Menu)
		{
			TFormAccess::TClientFrameUpdate Frame(Root);
			Update.State->Menu = Menu;
			if (!CallbackNative(
					[&]
					{
						return SetWindowPos(
							Root.Handle_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
					}))
				NativeError("Retained menu frame");
			Frame.Complete();
			if (!RetainedCurrent(Update))
				throw std::logic_error("Retained menu frame was superseded.");
		}
		Update.Ready = true;
	}

	TDesignViewUpdate::TDesignViewUpdate(TDesignSurface& Surface, TForm& Root)
		: Storage_(TDesignAccess::BeginRetained(Surface, Root))
	{
	}

	TDesignViewUpdate::~TDesignViewUpdate() noexcept
	{
		if (Storage_ && !Storage_->Published)
			Storage_->State->Active = false;
	}

	bool TDesignViewUpdate::IsCurrent() const
	{
		return Storage_ && TDesignAccess::RetainedCurrent(*Storage_);
	}

	void TDesignViewUpdate::Realize()
	{
		TDesignAccess::RealizeRetained(*Storage_);
	}

	void TDesignViewUpdate::Publish()
	{
		if (!IsCurrent() || !Storage_->Ready)
			throw std::logic_error("Retained update is not ready for publication.");
		Storage_->Published = true;
		Storage_->State->ReadsHeld = false;
		Storage_->State->RetainedUpdate.reset();
		Storage_->Publication.reset();
	}

	std::size_t TDesignViewUpdate::GetRecreationCount() const
	{
		return Storage_->RecreationCount;
	}

#include "design_adornment.inc"

	void TDesignTestAccess::Fail(TDesignFault Fault, int After)
	{
		DesignFault = Fault;
		FaultAfter = After;
	}

	void TDesignTestAccess::BeforeQueue(void (*HookValue)())
	{
		QueueHook = HookValue;
	}

	std::exception_ptr TDesignTestAccess::TakeRetrievedFailure() noexcept
	{
		return std::exchange(DesignRetrieveFailure, {});
	}

	void TDesignTestAccess::AfterRetrieve(void (*HookValue)())
	{
		RetrieveHook = HookValue;
	}

	std::pair<MSG, std::uint64_t> TDesignTestAccess::RetrievedMessage(TDesignSurface& Surface)
	{
		const auto Session = Surface.Attachment_->Session.lock();
		return { *Session->PendingDesignMessage, (*Session->PendingDesign)->Generation };
	}

	bool TDesignTestAccess::StaleRetrieved(TDesignSurface& Surface)
	{
		const auto Session = Surface.Attachment_->Session.lock();
		return Surface.Attachment_->Projection.StaleRetrievedInput(Surface.Attachment_, *Session->PendingDesign, *Session->PendingDesignMessage);
	}

	void TDesignTestAccess::AfterRegion(void (*HookValue)())
	{
		RegionHook = HookValue;
	}

	HWND TDesignTestAccess::Plane(TDesignSurface& Surface)
	{
		Surface.GetContext().CheckThread();
		return Surface.Attachment_ && Surface.Attachment_->Plane ? Surface.Attachment_->Plane->Window : nullptr;
	}

	void TDesignTestAccess::BeforeProjection(TDesignProjectionPhase Phase, void (*Function)())
	{
		ProjectionHooks[static_cast<std::size_t>(Phase)] = Function;
	}

	void TDesignTestAccess::Generation(TDesignSurface& Surface, std::uint64_t Value)
	{
		Surface.GetContext().CheckThread();
		Surface.Attachment_->Generation = Value;
		Surface.Generation_ = Value;
	}

	bool TDesignAccess::MenuInput(const std::shared_ptr<TDesignAttachment>& State, TDesignInput& Input)
	{
		const auto Menu = State->ActiveMenu();
		if (!Menu)
			return false;
		const auto Epoch = State->Epoch;
		auto* Surface = State->Surface.Get();
		auto* Root = State->Root.Get();
		const auto Generation = State->Generation;
		POINT SurfacePixels{};
		if (Input.Kind == TDesignInputKind::PointerWheel || Input.Kind == TDesignInputKind::PointerDown)
		{
			SurfacePixels = { Input.ScreenPosition.X, Input.ScreenPosition.Y };
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, Surface->GetHandle(), &SurfacePixels, 1) && GetLastError())
				NativeError("Design menu input MapWindowPoints");
		}
		if (Input.Kind == TDesignInputKind::PointerWheel)
		{
			for (auto& Panel : Menu->Panels)
				if (PtInRect(&Panel.Bounds, SurfacePixels))
				{
					Menu->ArrangePanel(
						Panel, static_cast<std::int64_t>(Panel.Scroll) - static_cast<std::int64_t>(Input.WheelDelta) * Menu->RowHeight / WHEEL_DELTA);
					PublishMenuPanels(State, Menu, Epoch);
					return true;
				}
		}
		if (Input.Kind == TDesignInputKind::KeyDown && Input.Key == VK_ESCAPE && Menu->Request.Source)
		{
			if (Menu->PopupRoot)
				Surface->CloseContextMenu();
			else
			{
				Menu->Panels.clear();
				Menu->Selected = MenuNoParent;
				Menu->Request = {};
				PublishMenuPanels(State, Menu, Epoch);
			}
			return true;
		}
		if (Input.Kind == TDesignInputKind::KeyDown && Menu->Selected != MenuNoParent)
		{
			const auto Navigation = Menu->Navigate(Input.Key);
			if (!Navigation)
				return false;
			const auto Item = Menu->Items[Navigation->Item].Item;
			if (!Menu->Source || !State->MenuSource(Menu) || !Item || !Surface->CanSelectMenu(Item))
				return true;
			if (!Valid(State, Generation) || State->ActiveMenu() != Menu || !Item)
				return true;
			if (Navigation->OpenParent)
				Menu->Open(*Navigation->OpenParent, Root->GetHandle(), Surface->GetHandle());
			Menu->Reveal(Navigation->Item);
			Menu->Open(Navigation->Item, Root->GetHandle(), Surface->GetHandle(), Navigation->Expand);
			Menu->RememberPreview();
			PublishMenuPanels(State, Menu, Epoch);
			if (Current(State) && State->ActiveMenu() == Menu && Item)
			{
				auto Selection = Record(State, TDesignInputKind::MenuSelect);
				Selection.Target = TComponentRef<TWinControl>(*State->Root.Get());
				Selection.MenuItem = Item;
				Deliver(State, Selection);
			}
			return true;
		}
		if (Input.Kind != TDesignInputKind::PointerDown)
			return false;
		const auto Hit = Menu->Hit(SurfacePixels, Root->GetHandle(), Surface->GetHandle());
		if (!Hit)
		{
			for (const auto& Panel : Menu->Panels)
				if (PtInRect(&Panel.Bounds, SurfacePixels))
					return true;
			if (Menu->Request.Source)
			{
				if (Menu->PopupRoot)
					Surface->CloseContextMenu();
				else
				{
					Menu->Panels.clear();
					Menu->Selected = MenuNoParent;
					Menu->Request = {};
					PublishMenuPanels(State, Menu, Epoch);
				}
				Input.Generation = State->Generation;
			}
			return false;
		}
		const auto Item = Menu->Items[*Hit].Item;
		if (!Menu->Source || !State->MenuSource(Menu) || !Item)
			return true;
		if (!Surface->CanSelectMenu(Item))
			return true;
		if (!Valid(State, Generation) || State->ActiveMenu() != Menu || !Item)
			return true;
		Menu->Open(*Hit, Root->GetHandle(), Surface->GetHandle());
		Menu->RememberPreview();
		PublishMenuPanels(State, Menu, Epoch);
		if (!Current(State) || State->ActiveMenu() != Menu || !Item)
			return true;
		auto Selection = Record(State, TDesignInputKind::MenuSelect);
		Selection.Target = TComponentRef<TWinControl>(*State->Root.Get());
		Selection.MenuItem = Item;
		Selection.SurfacePosition = Input.SurfacePosition;
		Selection.FormPosition = Input.FormPosition;
		Selection.ScreenPosition = Input.ScreenPosition;
		Deliver(State, Selection);
		return true;
	}

	TDesignPopupGeometry TDesignTestAccess::PreparePopupGeometry(TContextMenu& Popup, TDesignSurface& Surface, POINT Point)
	{
		Surface.GetContext().CheckThread();
		if (Popup.GetMode() != TCreationMode::Design)
			throw std::invalid_argument("Popup geometry requires Design mode.");
		const auto Menu = TDesignMenu::Prepare(Popup, Surface.GetHandle(), *Surface.GetWindowDpi());
		Menu->Open(MenuNoParent, nullptr, Surface.GetHandle(), true, Point);
		TDesignPopupGeometry Result;
		Result.RowHeight = Menu->RowHeight;
		Result.Panels = Menu->Panels.size();
		if (!Menu->Panels.empty())
		{
			const auto& Panel = Menu->Panels.front();
			Result.Bounds = Panel.Bounds;
			Result.Content = Panel.Content;
			for (const auto& Cell : Panel.Cells)
			{
				RECT R{};
				if (!IntersectRect(&R, &Panel.Content, &Cell.Bounds))
					continue;
				++Result.Cells;
				const auto Hit = Menu->Hit({ R.left, R.top }, nullptr, Surface.GetHandle());
				Result.ExactSources = Result.ExactSources && Hit && *Hit == Cell.Item && Menu->Items[*Hit].Item.Get() != nullptr;
			}
		}
		return Result;
	}

	TDesignMenuCounts TDesignTestAccess::MenuCounts()
	{
		return DesignMenuCounts;
	}

	TDesignMenuGeometry TDesignTestAccess::MenuGeometry(TDesignSurface& Surface)
	{
		Surface.GetContext().CheckThread();
		const auto State = Surface.Attachment_;
		if (!State || !State->ActiveMenu())
			return {};
		const auto& Menu = *State->ActiveMenu();
		return { Menu.RowHeight, Menu.StripHeight, Menu.Strip, Menu.Bar.size(), Menu.Panels.size(), Menu.Theme != nullptr };
	}

	RECT TDesignTestAccess::MenuCell(TDesignSurface& Surface, TMenuItem& Item)
	{
		const auto State = Surface.Attachment_;
		const auto Menu = State->ActiveMenu();
		for (const auto& Panel : Menu->Panels)
			for (const auto& Cell : Panel.Cells)
				if (Menu->Items[Cell.Item].Item.Get() == &Item)
				{
					RECT R{};
					if (IntersectRect(&R, &Panel.Content, &Cell.Bounds))
						return R;
				}
		for (const auto& Cell : Menu->Bar)
			if (Menu->Items[Cell.Item].Item.Get() == &Item)
				return Menu->SurfaceBar(State->Root.Get()->GetHandle(), Surface.GetHandle(), Cell.Bounds);
		throw std::logic_error("Design menu cell is not visible.");
	}

	TDesignMenuPanelGeometry TDesignTestAccess::MenuPanel(TDesignSurface& Surface, std::size_t Level)
	{
		Surface.GetContext().CheckThread();
		const auto& Panel = Surface.Attachment_->ActiveMenu()->Panels.at(Level);
		TDesignMenuPanelGeometry Result{ Panel.Bounds, Panel.Content, 0, true };
		for (const auto& Cell : Panel.Cells)
		{
			RECT Hit{};
			if (!IntersectRect(&Hit, &Panel.Content, &Cell.Bounds))
				continue;
			++Result.HitCells;
			Result.HitsInside = Result.HitsInside && Hit.left >= Panel.Content.left && Hit.top >= Panel.Content.top &&
				Hit.right <= Panel.Content.right && Hit.bottom <= Panel.Content.bottom;
		}
		return Result;
	}

	int TDesignTestAccess::MenuScroll(TDesignSurface& Surface)
	{
		return Surface.Attachment_->ActiveMenu()->Panels.back().Scroll;
	}

	std::shared_ptr<const TDesignGridData> TDesignTestAccess::PrepareGridPixels(int Spacing, TDpi Dpi)
	{
		return PrepareDesignGrid(Spacing, Dpi, nullptr, 0);
	}

	void TDesignTestAccess::PaintGridPixels(const std::shared_ptr<const TDesignGridData>& Grid, HDC Dc, TPixelBounds Clip, bool Sparse)
	{
		PaintDesignGrid(*Grid, Dc, PixelBoundsToRect(Clip), Sparse);
	}

	TDesignGridObservation TDesignTestAccess::GridPresentation(TDesignSurface& Surface)
	{
		Surface.GetContext().CheckThread();
		const auto Grid = Surface.GridView_;
		if (!Grid)
			return {};
		return { Grid->Pixels.Dpi, Grid->SurfaceWindow, Grid->NativeGeneration, Grid->Pixels.Spacing, Grid->Pixels.PeriodPixels,
			Grid->Pattern != nullptr };
	}
} // namespace Detail

TDesignGrid::TDesignGrid(bool Visible, int Spacing)
	: Visible_(Visible)
	, Spacing_(Spacing)
{
	if (Spacing < 1 || Spacing > 256)
		throw std::out_of_range("Design grid spacing must be between 1 and 256 logical units.");
}

struct TPreparedDesignGrid::TStorage
{
	TComponentRef<TDesignSurface> Surface;
	TDesignGrid Grid;
	HWND Window;
	std::uint64_t NativeGeneration, Revision;
	std::optional<TDpi> Dpi;
	std::shared_ptr<const Detail::TDesignGridData> View;
	bool Applied = false;
};

TPreparedDesignGrid::TPreparedDesignGrid(std::unique_ptr<TStorage> Storage)
	: Storage_(std::move(Storage))
{
}

TPreparedDesignGrid::~TPreparedDesignGrid() = default;
TPreparedDesignGrid::TPreparedDesignGrid(TPreparedDesignGrid&&) noexcept = default;
TPreparedDesignGrid& TPreparedDesignGrid::operator=(TPreparedDesignGrid&&) noexcept = default;

bool TPreparedDesignGrid::IsCurrent() const
{
	if (!Storage_ || Storage_->Applied || !Storage_->Surface)
		return false;
	auto& Surface = *Storage_->Surface.Get();
	TDispatchScope Dispatch(Surface.GetContext());
	return Detail::TDesignAccess::GridCurrent(Surface, Storage_->Window, Storage_->NativeGeneration, Storage_->Dpi, Storage_->Revision);
}

void TPreparedDesignGrid::Apply()
{
	if (!Storage_ || Storage_->Applied || !Storage_->Surface)
		throw std::logic_error("Prepared design grid is no longer usable.");
	auto& Surface = *Storage_->Surface.Get();
	TDispatchScope Dispatch(Surface.GetContext());
	Storage_->Applied = true;
	if (!Detail::TDesignAccess::GridCurrent(Surface, Storage_->Window, Storage_->NativeGeneration, Storage_->Dpi, Storage_->Revision))
		throw std::logic_error("Prepared design grid was superseded.");
	Surface.Grid_ = Storage_->Grid;
	Surface.GridView_ = std::move(Storage_->View);
	++Surface.GridRevision_;
	const auto State = Surface.Attachment_;
	if (!State)
		return;
	if (State->Root && State->Root.Get()->HandleAllocated())
		if (!RedrawWindow(State->Root.Get()->GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN))
			NativeError("Design grid invalidation");
}

TPreparedDesignGrid TDesignSurface::PrepareGrid(const TDesignGrid& Grid)
{
	TDispatchScope Dispatch(GetContext());
	if (GridRevision_ == UINT64_MAX)
		throw std::overflow_error("Design grid revision exhausted.");
	const auto Dpi = GetWindowDpi();
	auto View = Dpi ? Detail::TDesignAccess::PrepareGrid(*this, Grid, *Dpi) : nullptr;
	return TPreparedDesignGrid(std::make_unique<TPreparedDesignGrid::TStorage>(TPreparedDesignGrid::TStorage{
		TComponentRef<TDesignSurface>(*this), Grid, Handle_, Detail::TDesignAccess::NativeGeneration(*this), GridRevision_, Dpi, std::move(View) }));
}

void TDesignSurface::SetGrid(const TDesignGrid& Grid)
{
	auto Prepared = PrepareGrid(Grid);
	Prepared.Apply();
}

TDesignSurface::TDesignSurface(TConstructionKey Key)
	: TPanel(Key)
{
	if (GetMode() != TCreationMode::Runtime)
	{
		throw std::invalid_argument("Design surface requires Runtime mode.");
	}
	InitializeShowCaption(false);
}

TDesignSurface::~TDesignSurface() noexcept = default;

const Dcl::TClassIdentity& TDesignSurface::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TDesignSurface", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Construction = TClassConstruction::Abstract;
			Traits.TabStop = true;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TDesignSurface::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, { { "TabStop", true } }, {},
			std::nullopt, nullptr, nullptr, nullptr, PanelFrameProperties);
	}();
	return Type;
}

const TClassIdentity& TDesignSurface::GetClassIdentity() const
{
	return StaticIdentity();
}

void TDesignSurface::DesignInput(const TDesignInput&)
{
}

bool TDesignSurface::CanSelectMenu(TComponentRef<TMenuItem>)
{
	return true;
}

HCURSOR TDesignSurface::GetDesignCursor() const
{
	return nullptr;
}

void TDesignSurface::Attach(TForm& Root)
{
	TDispatchScope Dispatch(GetContext());
	Detail::Hook(Detail::ProjectionHooks[static_cast<std::size_t>(Detail::TDesignProjectionPhase::Attach)]);
	CheckRealizationReady();
	if (!IsApplicationReady() || !HandleAllocated() || Attachment_ || !Session_->Design.expired())
	{
		throw std::logic_error("Design surface is unavailable or occupied.");
	}
	if (GetControlCount() || GetWindow(Handle_, GW_CHILD))
	{
		throw std::invalid_argument("Design surface must be a dedicated canvas without visual/native children.");
	}
	Root.CheckRealizationReady();
	if (&Root.GetContext() != &GetContext() || Root.Session_ != Session_ || Root.GetMode() != TCreationMode::Design || Root.GetOwner() ||
		Root.GetParent() || Root.Design_ || Root.HandleAllocated())
	{
		throw std::invalid_argument("Invalid Design root attachment.");
	}
	TWinControl* Ancestor = this;
	while (Ancestor->GetParent())
	{
		if (!Ancestor->IsApplicationReady())
		{
			throw std::invalid_argument("Unavailable Runtime surface ancestry.");
		}
		Ancestor = Ancestor->GetParent();
	}
	auto* Shell = Detail::TControlAccess::Form(*Ancestor);
	if (!Shell || !Shell->IsApplicationReady())
	{
		throw std::invalid_argument("Surface requires a Runtime shell form.");
	}
	const auto Client = std::get<TFormGeometry>(Root.GetGeometry()).ClientSize;
	TControl::ValidateGeometry(TChildGeometry{ Origin_, Client.Width, Client.Height });
	if (Generation_ >= std::numeric_limits<std::uint64_t>::max() - 1)
	{
		throw std::overflow_error("Design native generation exhausted.");
	}
	// Collect all owned objects first; validate visual membership against that exact closure.
	std::vector<TComponent*> Owned(0);
	Owned.push_back(&Root);
	for (std::size_t Index = 0; Index < Owned.size(); ++Index)
	{
		auto* Item = Owned[Index];
		if (!Item->IsConstructionComplete() || Item->IsLoading() || Item->GetMode() != TCreationMode::Design || &Item->GetContext() != &GetContext())
		{
			throw std::invalid_argument("Projection requires committed compatible Design ownership.");
		}
		for (std::size_t Child = 0; Child < Item->GetComponentCount(); ++Child)
		{
			Owned.push_back(&Item->GetComponent(Child));
		}
	}
	static constexpr Detail::TDesignAccess Projection;
	auto State = std::make_shared<Detail::TDesignAttachment>(Projection);
	State->Controls.reserve(Owned.size());
	State->GridParents.reserve(Owned.size());
	for (auto* Item : Owned)
	{
		if (Item->GetClassIdentity().IsA(TControl::StaticIdentity()))
		{
			auto* Control = static_cast<TControl*>(Item);
			auto* Window = Detail::TControlAccess::Window(*Control);
			if ((Item != &Root && (!Control->GetParent() || std::find(Owned.begin(), Owned.end(), Control->GetParent()) == Owned.end())))
			{
				throw std::invalid_argument("Projection requires owned visual members.");
			}
			for (auto* VisualAncestor = Control->GetParent(); VisualAncestor; VisualAncestor = VisualAncestor->GetParent())
			{
				if (VisualAncestor == &Root)
				{
					break;
				}
				if (!VisualAncestor->GetParent())
				{
					throw std::invalid_argument("Projection visual ancestry must reach root.");
				}
			}
			if (Window)
			{
				if (Window->HandleAllocated() || Window->Design_)
				{
					throw std::invalid_argument("Projection requires unrealized native visual members.");
				}
				for (std::size_t Child = 0; Child < Window->GetControlCount(); ++Child)
				{
					if (std::find(Owned.begin(), Owned.end(), &Window->GetControl(Child)) == Owned.end())
					{
						throw std::invalid_argument("Projection contains an outside visual child.");
					}
				}
				State->Controls.emplace_back(*Window);
				if (Item->GetClassIdentity().GetTraits().Visual.AcceptsChildren)
					State->GridParents.emplace_back(*Window);
			}
			else if (!Control->Windowless_)
			{
				throw std::invalid_argument("Projection requires native or windowless visual members.");
			}
		}
	}
	State->Root = TComponentRef<TForm>(Root);
	State->Surface = TComponentRef<TDesignSurface>(*this);
	State->Shell = TComponentRef<TForm>(*Shell);
	State->Session = Session_;
	State->Generation = Generation_;
	State->Epoch = std::make_shared<Detail::TDesignEpoch>(State->Controls.size(), Handle_, Generation_);
	Detail::Fault(Detail::TDesignFault::Interception);
	for (const auto& Ref : State->Controls)
	{
		Ref.Get()->Design_ = State;
	}
	Attachment_ = State;
	Session_->Design = State;
}

void TDesignSurface::RefreshView()
{
	TDispatchScope Dispatch(GetContext());
	Detail::Hook(Detail::ProjectionHooks[static_cast<std::size_t>(Detail::TDesignProjectionPhase::Refresh)]);
	CheckRealizationReady();
	auto State = Attachment_;
	if (!State || State->Retiring || State->Building || !Detail::TDesignAccess::Current(State))
	{
		throw std::logic_error("Refresh requires a live attached surface and root.");
	}
	if (State->Generation >= std::numeric_limits<std::uint64_t>::max() - 1)
	{
		throw std::overflow_error("Design native generation exhausted.");
	}
	const auto Preview = Detail::ReconcileMenuPreview(CaptureMenuPreview(), *State->Root.Get(), false);
	const auto SourceMenu = State->Root.Get()->GetMainMenu();
	if (SourceMenu.GetIdentity() && !SourceMenu)
		throw std::logic_error("Design menu source is unavailable.");
	const auto Menu = SourceMenu ? Detail::TDesignMenu::Prepare(*SourceMenu.Get(), Handle_, *GetWindowDpi()) : std::shared_ptr<Detail::TDesignMenu>{};
	const auto Grid = Detail::TDesignAccess::PrepareGrid(*this, Grid_, *GetWindowDpi());
	const auto Generation = State->Generation + 1;
	auto Epoch = std::make_shared<Detail::TDesignEpoch>(State->Controls.size(), Handle_, Generation);
	auto Presentation = Detail::PrepareDesignPresentation(State);
	Detail::TDesignAccess::Require(State, Generation - 1);
	Detail::TDesignAccess::Retire(State);
	Detail::TDesignAccess::Require(State, Generation);
	Detail::InstallDesignPresentation(Presentation);
	State->Epoch = Epoch;
	State->Menu = Menu;
	GridView_ = Grid;
	State->Building = true;
	State->CreationError = nullptr;
	try
	{
		State->Root.Get()->Realize();
		Detail::TDesignAccess::Require(State, Generation);
		for (const auto& Ref : State->Controls)
		{
			auto* Control = Ref.Get();
			if (!Control || !Control->HandleAllocated())
			{
				throw std::logic_error("Incomplete Design native projection.");
			}
			const bool ProjectedVisible =
				Detail::DesignProjectionVisible(Control->GetClassIdentity(), Control->GetVisible()) && Control->PresentedByParent();
			ShowWindow(Control->Handle_, ProjectedVisible ? SW_SHOW : SW_HIDE);
			Detail::TDesignAccess::Require(State, Generation);
		}
		State->Building = false;
		State->PreparedFonts.reset();
		State->PreparedContent.reset();
		State->Active = true;
		if (Preview.Source)
			RestoreMenuPreview(Preview);
	}
	catch (...)
	{
		const auto Error = State->CreationError ? State->CreationError : std::current_exception();
		State->Building = false;
		State->PreparedFonts.reset();
		State->PreparedContent.reset();
		try
		{
			Detail::TDesignAccess::Retire(State);
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
		std::rethrow_exception(Error);
	}
}

void TDesignSurface::SuspendView()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (auto State = Attachment_)
	{
		Detail::TDesignAccess::Retire(State);
	}
}

void TDesignSurface::Detach()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (auto State = Attachment_)
	{
		Detail::TDesignAccess::Retire(State, nullptr, true);
	}
}

TComponentRef<TForm> TDesignSurface::GetAttachedForm() const
{
	GetContext().CheckThread();
	return Attachment_ ? Attachment_->Root : TComponentRef<TForm>{};
}

bool TDesignSurface::IsViewActive() const
{
	GetContext().CheckThread();
	return Attachment_ && Attachment_->Active && Detail::TDesignAccess::Current(Attachment_);
}

std::uint64_t TDesignSurface::GetViewGeneration() const
{
	GetContext().CheckThread();
	return Generation_;
}

TLogicalPoint TDesignSurface::GetViewOrigin() const
{
	GetContext().CheckThread();
	return Origin_;
}

void TDesignSurface::SetViewOrigin(TLogicalPoint Origin)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	auto State = Attachment_;
	auto* Root = State ? State->Root.Get() : nullptr;
	if (Root)
	{
		const auto Client = std::get<TFormGeometry>(Root->GetGeometry()).ClientSize;
		TControl::ValidateGeometry(TChildGeometry{ Origin, Client.Width, Client.Height });
	}
	if (Attachment_)
		Attachment_->Projection.Basis(*this, false);
	if (Root && Root->HandleAllocated())
	{
		const auto Pixel = SurfaceToPixels(Origin);
		const auto Generation = State->Generation;
		Root->ApplyingBounds_ = true;
		const auto Positioned = SetWindowPos(Root->GetHandle(), nullptr, Pixel.X, Pixel.Y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		if (State->Root)
			State->Root.Get()->ApplyingBounds_ = false;
		if (!Positioned)
			NativeError("Design origin SetWindowPos");
		Detail::TDesignAccess::Require(State, Generation);
	}
	Origin_ = Origin;
}

TLogicalSize TDesignSurface::GetFormClientSize() const
{
	TDispatchScope Dispatch(GetContext());
	auto* Root = Attachment_ ? Attachment_->Root.Get() : nullptr;
	if (!Root)
		throw std::logic_error("No attached Design form.");
	return std::get<TFormGeometry>(Root->GetGeometry()).ClientSize;
}

std::optional<TPixelSize> TDesignSurface::GetFormClientPixelSize() const
{
	TDispatchScope Dispatch(GetContext());
	if (!IsViewActive())
		return {};
	const auto State = Attachment_;
	const auto Generation = State->Generation;
	RECT Client{};
	if (!GetClientRect(State->Root.Get()->GetHandle(), &Client))
		NativeError("GetClientRect");
	Detail::TDesignAccess::Require(State, Generation);
	return TPixelSize{ Client.right, Client.bottom };
}

TLogicalPoint TDesignSurface::SurfacePixelsToLogical(TPixelPoint Point) const
{
	const auto Dpi = GetWindowDpi();
	if (!Dpi)
		throw std::logic_error("Surface conversion requires a realized canvas.");
	return PixelsToLogical(Point, *Dpi);
}

TPixelPoint TDesignSurface::SurfaceToPixels(TLogicalPoint Point) const
{
	const auto Dpi = GetWindowDpi();
	if (!Dpi)
		throw std::logic_error("Surface conversion requires a realized canvas.");
	return LogicalToPixels(Point, *Dpi);
}

TLogicalPoint TDesignSurface::SurfaceToForm(TLogicalPoint Point) const
{
	TDispatchScope Dispatch(GetContext());
	if (!IsViewActive())
		throw std::logic_error("No active Design view.");
	const auto State = Attachment_;
	const auto Generation = State->Generation;
	const auto Pixel = SurfaceToPixels(Point);
	POINT Native{ Pixel.X, Pixel.Y };
	SetLastError(0);
	if (!MapWindowPoints(GetHandle(), State->Root.Get()->GetHandle(), &Native, 1) && GetLastError())
		NativeError("MapWindowPoints");
	Detail::TDesignAccess::Require(State, Generation);
	return PixelsToLogical(TPixelPoint{ Native.x, Native.y }, *State->Root.Get()->GetWindowDpi());
}

TLogicalPoint TDesignSurface::FormToSurface(TLogicalPoint Point) const
{
	TDispatchScope Dispatch(GetContext());
	if (!IsViewActive())
		throw std::logic_error("No active Design view.");
	const auto State = Attachment_;
	const auto Generation = State->Generation;
	const auto Pixel = LogicalToPixels(Point, *State->Root.Get()->GetWindowDpi());
	POINT Native{ Pixel.X, Pixel.Y };
	SetLastError(0);
	if (!MapWindowPoints(State->Root.Get()->GetHandle(), GetHandle(), &Native, 1) && GetLastError())
		NativeError("MapWindowPoints");
	Detail::TDesignAccess::Require(State, Generation);
	return SurfacePixelsToLogical({ Native.x, Native.y });
}

void TDesignSurface::BeginCapture()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	auto State = Attachment_;
	if (!State || !IsViewActive())
	{
		throw std::logic_error("Capture requires active Design view.");
	}
	const auto Generation = State->Generation;
	State->Captured = true;
	Detail::CaptureGesture(GetHandle());
	Detail::TDesignAccess::Require(State, Generation);
	if (GetCapture() != GetHandle())
	{
		State->Captured = false;
		throw std::logic_error("Design capture unavailable.");
	}
}

void TDesignSurface::EndCapture()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (auto State = Attachment_)
	{
		Detail::TDesignAccess::Cancel(State, false);
	}
}

void TDesignSurface::SetAdornment(std::span<const Detail::TDesignAdornmentCell> Cells, TDesignAdornmentUpdate Update)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	const auto State = Attachment_;
	Detail::TDesignAccess::SetAdornment(State, Cells, Update);
}

HWND TDesignSurface::CreateWindowHandle(CREATESTRUCTW Params)
{
	Params.dwExStyle &= ~WS_EX_CONTROLPARENT;
	return TPanel::CreateWindowHandle(Params);
}

bool TDesignSurface::NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
{
	return (Attachment_ && Attachment_->Projection.Message(*this, GetHandle(), Message, W, L, Result)) ||
		TPanel::NativeMessage(Message, W, L, Result);
}

void TDesignSurface::ApplyNativePixelBounds(TPixelBounds Bounds)
{
	if (Attachment_)
		Attachment_->Projection.Basis(*this, false);
	TPanel::ApplyNativePixelBounds(Bounds);
}

void TDesignSurface::ApplyVisible(bool Value)
{
	if (!Value && Attachment_)
		Attachment_->Projection.Basis(*this, false);
	TPanel::ApplyVisible(Value);
}

void TDesignSurface::ApplyEnabled(bool Value)
{
	if (!Value && Attachment_)
		Attachment_->Projection.Basis(*this, false);
	TPanel::ApplyEnabled(Value);
}

void TDesignSurface::NativeWindowDestroying()
{
	if (Attachment_)
		Attachment_->Projection.Release(*this, false);
}
