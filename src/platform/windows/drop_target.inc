namespace Detail
{
	// Position and feedback belong to the receiving control. All drag sources
	// use the same enter, move, leave and drop sequence.
	struct TDropFeedback
	{
		int Direction = 0;
		virtual ~TDropFeedback() = default;
		virtual TDropPosition Propose(POINT Client) = 0;
		virtual bool Accept(const TDropPosition& Position, std::optional<RECT>& Line) const = 0;
		virtual void Mark(std::optional<RECT> Line, TDragImage& Image) = 0;
	};

	struct TDropTracking
	{
		static constexpr auto All = TDragEffect::Copy | TDragEffect::Move | TDragEffect::Link;
		std::shared_ptr<TNativeSession> Session;
		TComponentRef<TControl> Source, Target;
		std::vector<std::string> Keys;
		TDragData Data;
		TDragImage Image;
		HCURSOR AcceptCursor = nullptr, RefuseCursor = nullptr;
		POINT Pointer{};
		TPixelPoint Client{};
		TShiftState Shift{};
		TDragEffect Allowed = All, Effect = TDragEffect::None;
		// A temporary gap between insertion positions does not revoke the handler's answer.
		TDragEffect LastEffect = TDragEffect::None;
		TDropPosition Position{};
		std::shared_ptr<TDropFeedback> Feedback;
		HWND ScrollWindowHandle = nullptr;
		UINT_PTR Timer = 0;
		bool Failed = false, Cancelled = false;

		static void Install(TUiContext& Context);

		void Cursor() const
		{
			const bool Refuse = Effect == TDragEffect::None;
			const auto Custom = Refuse ? RefuseCursor : AcceptCursor;
			SetCursor(Custom ? Custom : LoadCursorW(nullptr, Refuse ? IDC_NO : (Keys.empty() ? IDC_SIZEALL : IDC_ARROW)));
		}

		static void Sync(TWinControl& Host, bool Destroy = false)
		{
			if (auto Update = Host.GetContext().SyncDropHost_)
				Update(Host, Destroy);
		}

		static void ApplyAllowDrop(TComponent& Component)
		{
			auto& C = static_cast<TControl&>(Component);
			if (C.GetAllowDrop())
				Install(C.GetContext());
			if (auto* Host = HostOf(C))
			{
				// Rich Edit chooses its OLE registration only at window creation.
				const auto W = Host->GetHandle();
				if (W && TControlAccess::IsRichEdit(C) && bool(GetWindowLongPtrW(W, GWL_STYLE) & ES_NOOLEDRAGDROP) != C.GetAllowDrop())
				{
					const bool Focused = GetFocus() == W;
					const auto Modified = SendMessageW(W, EM_GETMODIFY, 0, 0);
					POINT Scroll{};
					SendMessageW(W, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&Scroll));
					const TComponentRef<TWinControl> Self(*Host);
					Host->RecreateHandle();
					if (Self && Host->GetHandle())
					{
						const auto NewWindow = Host->GetHandle();
						SendMessageW(NewWindow, EM_SETMODIFY, Modified, 0);
						SendMessageW(NewWindow, EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&Scroll));
						if (Focused)
							SetFocus(NewWindow);
					}
					return;
				}
				Sync(*Host);
			}
			if (!C.GetAllowDrop())
				Changed(C, true);
		}

		static TWinControl* HostOf(TControl& C)
		{
			auto* W = TControlAccess::Window(C);
			return W ? W : C.GetParent();
		}

		static std::shared_ptr<TDropTracking> Start(TUiContext& Ui, TControl* From = nullptr, std::vector<std::string> Selection = {})
		{
			auto D = std::make_shared<TDropTracking>();
			D->Session = ExistingSession(Ui);
			if (From)
				D->Source = TComponentRef<TControl>(*From);
			D->Keys = std::move(Selection);
			D->Data.Keys_ = D->Keys;
			if (auto Old = D->Session->ActiveDrop.lock())
				Old->Cancel();
			D->Session->ActiveDrop = D;
			Ui.BeforeDragDisposal_ = [](TComponent& C) noexcept
			{
				if (const auto S = ExistingSession(C.GetContext()))
					if (auto Drag = S->ActiveDrop.lock())
						Drag->Retire(C, true);
			};
			return D;
		}

		~TDropTracking()
		{
			if (Session && Session->ActiveDrop.expired())
				Session->Context.BeforeDragDisposal_ = nullptr;
			if (Data.Object_)
				Data.Object_->Release();
		}

		void SetData(IDataObject* Object)
		{
			Object->AddRef();
			if (auto* Old = std::exchange(Data.Object_, Object))
				Old->Release();
		}

		static void Changed(TControl& C, bool TargetOnly = false)
		{
			if (C.GetContext().BeforeDragDisposal_)
				if (const auto S = ExistingSession(C.GetContext()))
					if (auto Drag = S->ActiveDrop.lock())
					{
						if (!TargetOnly)
							Drag->Retire(C, false);
						else if (Drag->Target.Get() == &C)
							Drag->Leave();
					}
		}

		void Retire(TComponent& C, bool Disposal) noexcept
		{
			const auto Within = [&](TControl* Item)
			{
				for (; Item; Item = Item->GetParent())
				{
					if (Item == &C)
						return true;
					if (Disposal)
						for (auto* Owner = Item->GetOwner(); Owner; Owner = Owner->GetOwner())
							if (Owner == &C)
								return true;
				}
				return false;
			};
			if (Within(Source.Get()))
				Cancel();
			else if (Within(Target.Get()))
				Leave();
		}

		static TControl* Receiver(TControl* Hit)
		{
			for (; Hit; Hit = Hit->GetParent())
			{
				if (Hit->GetMode() == TCreationMode::Runtime && Hit->IsApplicationReady() && Hit->GetAllowDrop() && Hit->GetVisible() &&
					Hit->GetEnabled())
					return Hit;
				if (TControlAccess::IsRichEdit(*Hit) && !Hit->GetAllowDrop())
					break;
			}
			return nullptr;
		}

		static TControl* At(POINT P)
		{
			HWND W = WindowFromPoint(P);
			if (!W || GetWindowThreadProcessId(W, nullptr) != GetCurrentThreadId())
				return nullptr;
			auto* Control = TFormAccess::InputControl(W);
			if (!Control)
				return nullptr;
			W = Control->GetHandle();
			RECT R{};
			GetClientRect(W, &R);
			ScreenToClient(W, &P);
			if (!PtInRect(&R, P))
				return nullptr;
			if (auto Graphic = TGraphicAccess::HitTest(*Control, { P.x, P.y }, false))
				return Receiver(Graphic.Get());
			return Receiver(Control);
		}

		void Scroll(HWND W)
		{
			if (ScrollWindowHandle == W)
				return;
			if (Timer)
			{
				KillTimer(ScrollWindowHandle, Timer);
				Timer = 0;
			}
			ScrollWindowHandle = W;
			if (W)
			{
				Timer = SetTimer(W, reinterpret_cast<UINT_PTR>(this), GetDoubleClickTime() / 5, nullptr);
				if (!Timer)
					NativeError("SetTimer");
			}
		}

		TDragArgs Args() const
		{
			return { Source.Get(), Data, { Pointer.x, Pointer.y }, Client, Shift, Allowed, Effect, Position };
		}

		TDragEffect Accepted(TDragEffect Requested) const
		{
			if (Requested != TDragEffect::Copy && Requested != TDragEffect::Move && Requested != TDragEffect::Link)
				return TDragEffect::None;
			return Allowed & Requested;
		}

		void StopFeedback()
		{
			Scroll(nullptr);
			if (auto F = std::move(Feedback))
				F->Mark({}, Image);
		}

		void Leave() noexcept
		{
			const auto Old = std::exchange(Target, {});
			auto E = Args();
			const auto Keep = Feedback;
			Position = {};
			Effect = LastEffect = TDragEffect::None;
			Failed = false;
			try
			{
				StopFeedback();
				if (Old)
					Old.Get()->GetOnDragLeave().Invoke(E);
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
		}

		void Cancel() noexcept
		{
			Cancelled = true;
			Image.End();
			Leave();
		}

		enum class TPhase
		{
			Enter,
			Over,
			Drop
		};

		TDragEffect Track(TControl* Hit, POINT P, TShiftState Modifiers, TDragEffect Effects = All, TPhase Phase = TPhase::Over)
		{
			if (Cancelled)
				return TDragEffect::None;
			TDispatchScope Scope(Session->Context);
			Pointer = P;
			Shift = Modifiers;
			const auto Next = Hit ? TComponentRef<TControl>(*Hit) : TComponentRef<TControl>{};
			const bool Enter = Target.Get() != Hit;
			if (Enter)
			{
				Leave();
				if (!Next || Cancelled || Receiver(Next.Get()) != Hit)
					return TDragEffect::None;
				Target = Next;
			}
			if (!Target || Failed)
				return TDragEffect::None;
			try
			{
				const HWND W = HostOf(*Hit)->GetHandle();
				ScreenToClient(W, &P);
				if (!TControlAccess::IsWindowed(*Hit))
				{
					const auto B = *Hit->GetNativeBounds();
					P.x -= B.Left;
					P.y -= B.Top;
				}
				Client = { P.x, P.y };
				Allowed = Effects & All;
				if (!Enter && Phase == TPhase::Drop)
					return Effect = Accepted(Effect);
				if (Enter)
					if (auto Create = TDockingState::PropertiesOf(*Hit).Feedback)
						Feedback = Create(*Hit);
				const auto F = Feedback;
				Position = F ? F->Propose(P) : TDropPosition{};
				auto E = Args();
				E.Effect = Accepted(LastEffect);
				if (Enter)
				{
					Hit->GetOnDragEnter().Invoke(E);
					if (Target.Get() != Hit)
						return TDragEffect::None;
					E.Effect = Accepted(E.Effect);
				}
				if (Phase == TPhase::Over)
					Hit->GetOnDragOver().Invoke(E);
				if (Target.Get() != Hit)
					return TDragEffect::None;
				Position.Mode = E.DropPosition.Mode;
				Position.Index = E.DropPosition.Index;
				Effect = LastEffect = Accepted(E.Effect);
				if (F)
				{
					std::optional<RECT> Line;
					if (Effect != TDragEffect::None && !F->Accept(Position, Line))
						Effect = TDragEffect::None;
					Scroll(F->Direction ? W : nullptr);
					F->Mark(Line, Image);
				}
				return Effect;
			}
			catch (...)
			{
				Effect = LastEffect = TDragEffect::None;
				Failed = Target.Get() == Hit;
				Position = {};
				Session->Report(std::current_exception());
				StopFeedback();
				return Effect;
			}
		}

		TDragEffect Drop()
		{
			TDispatchScope Scope(Session->Context);
			if (!Target || Effect == TDragEffect::None)
			{
				Cancel();
				return TDragEffect::None;
			}
			const auto Old = std::exchange(Target, {});
			const auto Keep = Feedback;
			auto E = Args();
			Effect = TDragEffect::None;
			Cancelled = true;
			Image.End();
			StopFeedback();
			if (Old)
			{
				try
				{
					Old.Get()->GetOnDragDrop().Invoke(E);
					Effect = Accepted(E.Effect);
				}
				catch (...)
				{
					Failed = true;
					Session->Report(std::current_exception());
				}
			}
			return Effect;
		}

		static bool Tick(TWinControl& Host, WPARAM Id)
		{
			auto S = ExistingSession(Host.GetContext());
			auto D = S->ActiveDrop.lock();
			if (!D || !D->Timer || D->Timer != Id || D->Target.Get() != &Host)
				return false;
			{
				TDragImage::TPaint Paint(D->Image);
				const auto F = D->Feedback;
				F->Mark({}, D->Image);
				if (D->Target.Get() == &Host)
					CallbackSendMessage(Host.GetHandle(), WM_VSCROLL, F->Direction < 0 ? SB_LINEUP : SB_LINEDOWN, 0);
			}
			if (D->Target.Get() == &Host)
				D->Track(&Host, D->Pointer, D->Shift, D->Allowed);
			return true;
		}
	};

	namespace
	{
		bool DragModifier(TNativeSession& Session, UINT Message, WPARAM Key)
		{
			if (Key != VK_CONTROL && Key != VK_SHIFT && Key != VK_MENU)
				return false;
			const bool Down = Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN;
			if (!Down && Message != WM_KEYUP && Message != WM_SYSKEYUP)
				return false;
			const auto D = Session.ActiveDrop.lock();
			if (!D || !D->Source || D->Cancelled)
				return false;
			const auto Flag = Key == VK_CONTROL ? TShiftState::Control : Key == VK_SHIFT ? TShiftState::Shift : TShiftState::Alt;
			if (HasShiftState(D->Shift, Flag) != Down)
			{
				const auto NewShift =
					Down ? D->Shift | Flag : static_cast<TShiftState>(static_cast<unsigned>(D->Shift) & ~static_cast<unsigned>(Flag));
				D->Track(D->Target.Get(), D->Pointer, NewShift, D->Allowed);
				if (!D->Cancelled)
					D->Cursor();
			}
			return true;
		}
	}
}

bool TControl::GetAllowDrop() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).AllowDrop;
}

void TControl::SetAllowDrop(bool Value)
{
	CheckMutable();
	auto& Flag = Detail::TDockingState::PropertiesOf(*this).AllowDrop;
	if (Flag == Value)
		return;
	TDispatchScope Scope(GetContext());
	Flag = Value;
	try
	{
		Detail::TDropTracking::ApplyAllowDrop(*this);
	}
	catch (...)
	{
		Flag = !Value;
		throw;
	}
}
