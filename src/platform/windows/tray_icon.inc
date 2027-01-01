namespace Detail
{
	namespace
	{
		thread_local TTrayIconTestAccess::TNotify TrayNotify = Shell_NotifyIconW;
		thread_local TTrayIconTestAccess::TBounds TrayBounds = Shell_NotifyIconGetRect;
		constexpr UINT TrayCallback = WM_APP + 0x37;
		constexpr UINT TrayRegistered = WM_APP + 0x38;

		struct TTrayIconDeleter
		{
			void operator()(HICON Handle) const noexcept
			{
				if (!DestroyIcon(Handle))
					FatalNativeCleanup();
			}
		};

		using TOwnedTrayIcon = std::unique_ptr<std::remove_pointer_t<HICON>, TTrayIconDeleter>;

		using TSharedTrayIcon = std::shared_ptr<std::remove_pointer_t<HICON>>;

		struct TTrayRegistration
		{
			std::atomic<bool> Registered = false;
			UINT PendingFields = 0; // Owned by the shell worker.
		};

		enum class TTrayOperation
		{
			Update,
			Remove,
			Balloon,
			Focus
		};

		struct TTrayRequest
		{
			TTrayOperation Operation;
			std::shared_ptr<TTrayRegistration> Registration;
			NOTIFYICONDATAW Data;
			UINT Fields = 0;
			TSharedTrayIcon Image;
			TTrayIconTestAccess::TNotify Notify = TrayNotify;

			void Submit()
			{
				auto& State = *Registration;
				if (Operation == TTrayOperation::Remove)
				{
					if (State.Registered.exchange(false))
						Notify(NIM_DELETE, &Data);
					State.PendingFields = 0;
					return;
				}
				if (Operation == TTrayOperation::Balloon || Operation == TTrayOperation::Focus)
				{
					if (State.Registered)
						Notify(Operation == TTrayOperation::Balloon ? NIM_MODIFY : NIM_SETFOCUS, &Data);
					return;
				}
				State.PendingFields |= Fields;
				if (!State.Registered)
				{
					Data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
					Data.hIcon = Image.get();
					if (!Notify(NIM_ADD, &Data))
						return;
					Data.uVersion = NOTIFYICON_VERSION_4;
					if (!Notify(NIM_SETVERSION, &Data))
					{
						Notify(NIM_DELETE, &Data);
						return;
					}
					State.PendingFields = 0;
					State.Registered = true;
					PostMessageW(Data.hWnd, TrayRegistered, Data.uID, 0);
				}
				else if (State.PendingFields)
				{
					Data.uFlags = State.PendingFields;
					Data.hIcon = (Data.uFlags & NIF_ICON) ? Image.get() : nullptr;
					if (Notify(NIM_MODIFY, &Data))
						State.PendingFields = 0;
				}
			}
		};

		class TTrayWorker final
		{
		public:
			static std::shared_ptr<TTrayWorker> Acquire(bool Create = true)
			{
				static std::mutex Mutex;
				static std::weak_ptr<TTrayWorker> Instance;
				std::lock_guard Lock(Mutex);
				auto Worker = Instance.lock();
				if (!Worker && Create)
				{
					Worker = std::make_shared<TTrayWorker>();
					Instance = Worker;
				}
				return Worker;
			}

			TTrayWorker()
				: Thread_(
					  [this]
					  {
						  Run();
					  })
			{
			}

			~TTrayWorker()
			{
				{
					std::lock_guard Lock(Mutex_);
					Stopping_ = true;
				}
				Ready_.notify_one();
				Thread_.join();
			}

			void Post(TTrayRequest Request)
			{
				std::lock_guard Lock(Mutex_);
				if (Request.Operation == TTrayOperation::Update)
				{
					const auto Prior = std::find_if(Queue_.rbegin(), Queue_.rend(),
						[&](const TTrayRequest& R)
						{
							return R.Registration == Request.Registration;
						});
					if (Prior != Queue_.rend() && Prior->Operation == TTrayOperation::Update)
					{
						Request.Fields |= Prior->Fields;
						*Prior = std::move(Request);
						return;
					}
				}
				Queue_.push_back(std::move(Request));
				Ready_.notify_one();
			}

			void Drain()
			{
				std::unique_lock Lock(Mutex_);
				Idle_.wait(Lock,
					[this]
					{
						return Queue_.empty() && !Busy_;
					});
			}

		private:
			void Run()
			{
				std::unique_lock Lock(Mutex_);
				for (;;)
				{
					Ready_.wait(Lock,
						[this]
						{
							return Stopping_ || !Queue_.empty();
						});
					if (Queue_.empty())
						return;
					Busy_ = true;
					{
						auto Request = std::move(Queue_.front());
						Queue_.pop_front();
						Lock.unlock();
						Request.Submit();
					}
					Lock.lock();
					Busy_ = false;
					if (Queue_.empty())
						Idle_.notify_all();
				}
			}

			std::mutex Mutex_;
			std::condition_variable Ready_, Idle_;
			std::deque<TTrayRequest> Queue_;
			bool Busy_ = false, Stopping_ = false;
			std::thread Thread_;
		};

		TForm* TrayForm(const TTrayIcon& Tray)
		{
			for (auto* Owner = Tray.GetOwner(); Owner; Owner = Owner->GetOwner())
				if (Owner->GetClassIdentity().IsA(TForm::StaticIdentity()))
					return static_cast<TForm*>(Owner);
			return nullptr;
		}

		struct TTrayResource
		{
			HICON Icon = nullptr;
			bool Found = false;
			DWORD Error = ERROR_SUCCESS;
		};

		BOOL CALLBACK LoadTrayResource(HMODULE Module, LPCWSTR, LPWSTR Name, LONG_PTR Data)
		{
			auto& Resource = *reinterpret_cast<TTrayResource*>(Data);
			Resource.Found = true;
			Resource.Icon = static_cast<HICON>(LoadImageW(Module, Name, IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
			if (!Resource.Icon)
				Resource.Error = GetLastError();
			return FALSE;
		}

		TOwnedTrayIcon ProjectTrayIcon(const TImageCollection& Asset, TDpi Dpi)
		{
			HICON Icon = nullptr;
			if (Asset.GetCount())
			{
				const TPixelSize Size{ GetSystemMetricsForDpi(SM_CXSMICON, Dpi.GetValue()), GetSystemMetricsForDpi(SM_CYSMICON, Dpi.GetValue()) };
				Icon = CreateAssetIcon(Asset.GetAsset(0), Dpi, Size);
			}
			else
			{
				TTrayResource Resource;
				EnumResourceNamesW(GetModuleHandleW(nullptr), RT_GROUP_ICON, LoadTrayResource, reinterpret_cast<LONG_PTR>(&Resource));
				if (Resource.Found)
				{
					if (!Resource.Icon)
						throw std::system_error(Resource.Error, std::system_category(), "Load application icon resource");
					Icon = Resource.Icon;
				}
				else
				{
					const auto Error = GetLastError();
					if (Error != ERROR_RESOURCE_TYPE_NOT_FOUND && Error != ERROR_RESOURCE_DATA_NOT_FOUND)
						throw std::system_error(Error, std::system_category(), "Enumerate application icons");
					const auto Shared = LoadIconW(nullptr, IDI_APPLICATION);
					if (!Shared)
						NativeError("Load Windows application icon");
					Icon = CopyIcon(Shared);
				}
			}
			if (!Icon)
				NativeError("Create notification area icon");
			return TOwnedTrayIcon(Icon);
		}

		void CheckTrayText(std::wstring_view Text)
		{
			if (Text.find(wchar_t{}) != Text.npos)
				throw std::invalid_argument("Invalid notification area text.");
		}

		void CheckTrayFlags(std::int64_t V)
		{
			if (V < 0 || V > 3)
				throw std::invalid_argument("Unknown balloon flags.");
		}
	} // namespace

	void TTrayIconTestAccess::SetShellCalls(TNotify Notify, TBounds Bounds) noexcept
	{
		TrayNotify = Notify ? Notify : Shell_NotifyIconW;
		TrayBounds = Bounds ? Bounds : Shell_NotifyIconGetRect;
	}

	void TTrayIconTestAccess::Drain()
	{
		if (const auto Worker = TTrayWorker::Acquire(false))
			Worker->Drain();
	}

	struct TTrayIconState
	{
		std::shared_ptr<TNativeSession> Session;
		TImageCollection Icon;
		std::wstring Hint, BalloonHint, BalloonTitle;
		TComponentRef<TContextMenu> Menu;
		TBalloonFlags Flags = TBalloonFlags::None;
		bool Visible = false, Ready = false;
		std::shared_ptr<TTrayRegistration> Registration;

		bool Registered() const noexcept
		{
			return Registration && Registration->Registered;
		}

		TComponentRef<TImageList> Icons;
		std::int64_t Index = 0, Interval = 1000, Timeout = 10000;
		bool Animate = false;
		UINT_PTR AnimationTimer = 0;
		UINT Id = 0;

		struct TProjectedIcons
		{
			UINT Dpi = 0;
			TComponentId Source = 0;
			std::uint64_t Revision = 0;
			TImageCollection Asset;
			std::vector<TSharedTrayIcon> Frames;
		} Projected;
	};

	struct TTrayIconService
	{
		explicit TTrayIconService(TNativeSession& Value)
			: Native(Value)
		{
		}

		~TTrayIconService()
		{
			if (Worker)
				Worker->Drain();
			if (Window && !DestroyWindow(Window))
				FatalNativeCleanup();
		}

		TNativeSession& Native;
		std::shared_ptr<TTrayWorker> Worker;
		HWND Window = nullptr;
		bool Ended = false;
		UINT_PTR NextAnimationTimer = 1;
		UINT Restart = 0, NextId = 1;
		std::bitset<UINT16_MAX + 1> HeldIds;
		std::vector<TComponentRef<TTrayIcon>> Icons;

		UINT AcquireId()
		{
			const auto Start = NextId;
			do
			{
				const auto Id = NextId;
				NextId = Id == UINT16_MAX ? 1 : Id + 1;
				if (!HeldIds.test(Id))
				{
					HeldIds.set(Id);
					return Id;
				}
			}
			while (NextId != Start);
			throw std::overflow_error("All notification icon identities are in use.");
		}

		static LRESULT CALLBACK Procedure(HWND W, UINT M, WPARAM WP, LPARAM LP)
		{
			if (M == WM_NCCREATE)
				SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(LP)->lpCreateParams));
			auto* Service = reinterpret_cast<TTrayIconService*>(GetWindowLongPtrW(W, GWLP_USERDATA));
			if (!Service)
				return DefWindowProcW(W, M, WP, LP);
			switch (M)
			{
				case WM_NCCREATE:
					if (!AllowShellNotification(W, Service->Restart))
						return FALSE;
					return DefWindowProcW(W, M, WP, LP);
				case WM_NCDESTROY:
					SetWindowLongPtrW(W, GWLP_USERDATA, 0);
					Service->Window = nullptr;
					return DefWindowProcW(W, M, WP, LP);
				case WM_CLOSE:
					return 0;
				case WM_QUERYENDSESSION:
					return TRUE;
				case WM_ENDSESSION:
					if (!WP)
						return 0;
					break;
				default:
					if (M != WM_TIMER && M != TrayRegistered && M != TrayCallback && (!Service->Restart || M != Service->Restart))
						return DefWindowProcW(W, M, WP, LP);
			}
			const auto Session = ExistingSession(Service->Native.Context);
			try
			{
				TDispatchScope Scope(Session->Context);
				if (M == WM_ENDSESSION)
				{
					// Windows may end the process as soon as the session-end handlers return.
					Service->Ended = true;
					for (const auto& Ref : Service->Icons)
						if (auto* Tray = Ref.Get())
							Service->Remove(*Tray->State_);
					if (Service->Worker)
						Service->Worker->Drain();
				}
				else if (M == WM_TIMER)
					Service->Advance(WP);
				else if (M == TrayRegistered)
				{
					for (const auto& Ref : Service->Icons)
						if (Ref && Ref.Get()->State_->Id == WP && Ref.Get()->State_->Registered())
						{
							Service->Schedule(*Ref.Get()->State_);
							break;
						}
				}
				else if (M == Service->Restart)
					Service->Recover();
				else
					Service->Callback(HIWORD(LP), LOWORD(LP), { GET_X_LPARAM(WP), GET_Y_LPARAM(WP) });
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
			return 0;
		}

		void EnsureWindow()
		{
			if (Window)
				return;
			Restart = RegisterWindowMessageW(L"TaskbarCreated");
			if (!Restart)
				NativeError("Register TaskbarCreated");
			const auto& Class = Native.AuxiliaryWindowClass(Procedure, TWindowClassKind::TrayIcon);
			Window = CreateWindowExW(WS_EX_TOOLWINDOW, Class.Name(), L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, Class.Module(), this);
			if (!Window)
				NativeError("Create notification receiver");
		}

		NOTIFYICONDATAW Data(UINT Id) const
		{
			NOTIFYICONDATAW D{};
			D.cbSize = sizeof(D);
			D.hWnd = Window;
			D.uID = Id;
			return D;
		}

		void Schedule(TTrayIconState& S)
		{
			if (S.AnimationTimer)
			{
				KillTimer(Window, S.AnimationTimer);
				S.AnimationTimer = 0;
			}
			if (!S.Registered() || !S.Animate || !S.Icons || !S.Icons.Get()->GetCount() || !S.Interval)
				return;
			if (!NextAnimationTimer)
				throw std::overflow_error("Tray animation timer identities exhausted.");
			S.AnimationTimer = SetTimer(Window, NextAnimationTimer++, static_cast<UINT>(S.Interval), nullptr);
			if (!S.AnimationTimer)
				NativeError("Start tray animation timer");
		}

		void Advance(UINT_PTR Timer)
		{
			for (const auto& Ref : Icons)
			{
				if (!Ref || !Timer || Ref.Get()->State_->AnimationTimer != Timer)
					continue;
				const auto Self = Ref;
				Self.Get()->OnAnimate_.Invoke();
				if (!Self || Self.Get()->State_->AnimationTimer != Timer)
					return;
				const auto& S = *Self.Get()->State_;
				if (S.Icons && S.Icons.Get()->GetCount())
				{
					const auto Count = static_cast<std::int64_t>(S.Icons.Get()->GetCount());
					Self.Get()->SetIconIndex((S.Index + 1) % Count);
				}
				return;
			}
		}

		TSharedTrayIcon Image(TTrayIconState& S) const
		{
			auto* List = S.Icons.Get();
			if (List && static_cast<std::size_t>(S.Index) >= List->GetCount())
				List = nullptr;
			const auto Source = List ? List->GetIdentity() : 0;
			const auto Revision = List ? ImageRevision(*List) : 0;
			const TDpi Dpi(GetDpiForWindow(Window));
			auto& Cache = S.Projected;
			if (Cache.Source != Source || Cache.Revision != Revision || Cache.Dpi != Dpi.Value || (!List && Cache.Asset != S.Icon))
				Cache = { Dpi.Value, Source, Revision, List ? TImageCollection{} : S.Icon };
			const auto Index = List ? static_cast<std::size_t>(S.Index) : 0;
			if (Index >= Cache.Frames.size())
				Cache.Frames.resize(Index + 1);
			auto& Frame = Cache.Frames[Index];
			if (!Frame && List)
			{
				const auto View = TImageAccess::Acquire(*List, Dpi, static_cast<int>(Index));
				Frame = TOwnedTrayIcon(ImageList_GetIcon(View->Handle, 0, ILD_TRANSPARENT));
				if (!Frame)
					NativeError("Project tray image");
			}
			else if (!Frame)
				Frame = ProjectTrayIcon(S.Icon, Dpi);
			return Frame;
		}

		NOTIFYICONDATAW Presentation(const TTrayIconState& S) const
		{
			auto D = Data(S.Id);
			D.uCallbackMessage = TrayCallback;
			const auto Tip = SplitHint(S.Hint).Short;
			CopyHint(D.szTip, Tip);
			return D;
		}

		void Changed(TTrayIcon& Tray, UINT Fields = NIF_ICON)
		{
			auto& S = *Tray.State_;
			if (Ended || !S.Visible || !Tray.IsApplicationReady())
				return;
			EnsureWindow();
			if (!S.Id)
				S.Id = AcquireId();
			if (!Worker)
				Worker = TTrayWorker::Acquire();
			if (!S.Registration)
				S.Registration = std::make_shared<TTrayRegistration>();
			Worker->Post({ TTrayOperation::Update, S.Registration, Presentation(S), Fields, Image(S) });
		}

		void Remove(TTrayIconState& S)
		{
			if (S.Registration)
			{
				Worker->Post({ TTrayOperation::Remove, S.Registration, Data(S.Id) });
				S.Registration.reset();
				Schedule(S);
			}
			S.Projected = {};
		}

		void Visibility(TTrayIcon& Tray)
		{
			auto& S = *Tray.State_;
			if (S.Visible && Tray.IsApplicationReady())
				Changed(Tray, 0);
			else
				Remove(S);
		}

		static void Retry(TTrayIcon& Tray)
		{
			auto& S = *Tray.State_;
			if (S.Session && S.Visible)
				S.Session->TrayIcons->Changed(Tray, 0);
		}

		void ReadinessChanged() noexcept
		{
			for (const auto& Ref : Icons)
				if (auto* Tray = Ref.Get())
				{
					auto& S = *Tray->State_;
					const bool Ready = Tray->IsApplicationReady();
					if (S.Ready == Ready)
						continue;
					S.Ready = Ready;
					try
					{
						Visibility(*Tray);
					}
					catch (...)
					{
						Native.Report(std::current_exception());
					}
				}
		}

		void Recover()
		{
			for (const auto& Ref : Icons)
				if (auto* Tray = Ref.Get())
				{
					auto& S = *Tray->State_;
					if (!S.Registration)
						continue;
					try
					{
						S.Registration = std::make_shared<TTrayRegistration>();
						Schedule(S);
						Worker->Post({ TTrayOperation::Update, S.Registration, Presentation(S), 0, Image(S) });
					}
					catch (...)
					{
						Native.Report(std::current_exception());
					}
				}
		}

		void Callback(UINT Id, UINT Event, TPixelPoint Point)
		{
			if (!Id)
				return;
			for (const auto& Ref : Icons)
			{
				auto* Tray = Ref.Get();
				if (!Tray || !Tray->State_->Registered() || Tray->State_->Id != Id || !Tray->State_->Visible || !Tray->IsApplicationReady())
					continue;
				if (Event == WM_MOUSEMOVE || MouseDownMessage(Event) || MouseUpMessage(Event) || MouseDoubleMessage(Event))
				{
					const auto Self = Ref;
					WPARAM Keys = 0;
					for (const auto [Key, Mask] : std::array{ std::pair{ VK_SHIFT, MK_SHIFT }, std::pair{ VK_CONTROL, MK_CONTROL },
							 std::pair{ VK_LBUTTON, MK_LBUTTON }, std::pair{ VK_RBUTTON, MK_RBUTTON }, std::pair{ VK_MBUTTON, MK_MBUTTON } })
						if (GetKeyState(Key) < 0)
							Keys |= Mask;
					const TTrayMouseArgs Args{ Point, MouseShift(Keys, MouseDoubleMessage(Event)), MouseButton(Event, 0) };
					if (Event == WM_MOUSEMOVE)
						Tray->MouseMove_.Invoke(Args);
					else if (MouseUpMessage(Event))
						Tray->MouseUp_.Invoke(Args);
					else
						Tray->MouseDown_.Invoke(Args);
					if (!Self || !Self.Get()->State_->Registered())
						return;
				}
				if (Event == NIN_SELECT || Event == NIN_KEYSELECT)
					Tray->OnClick_.Invoke();
				else if (Event == WM_LBUTTONDBLCLK)
					Tray->OnDblClick_.Invoke();
				else if (Event == NIN_BALLOONUSERCLICK)
					Tray->OnBalloonClick_.Invoke();
				else if (Event == WM_CONTEXTMENU)
				{
					const auto Self = Ref;
					const auto Menu = Tray->GetContextMenu();
					auto* Form = TrayForm(*Tray);
					if (!Menu || !Form || !Form->HandleAllocated())
						return;
					if (Point.X == -1 && Point.Y == -1)
					{
						NOTIFYICONIDENTIFIER Key{};
						Key.cbSize = sizeof(Key);
						Key.hWnd = Window;
						Key.uID = Id;
						RECT R{};
						if (FAILED(TrayBounds(&Key, &R)))
							return;
						Point = { static_cast<int>(R.left + (R.right - R.left) / 2), static_cast<int>(R.top + (R.bottom - R.top) / 2) };
					}
					const auto Current = [&]
					{
						return Self && Self.Get()->State_->Registered() && Self.Get()->GetVisible() && TrayForm(*Self.Get()) == Form &&
							Self.Get()->GetContextMenu().Get() == Menu.Get();
					};
					Menu.Get()->Track(*Form, *Tray, { Point.X, Point.Y }, Current);
					if (Self && Self.Get()->State_->Registered())
					{
						Worker->Post({ TTrayOperation::Focus, Self.Get()->State_->Registration, Data(Id) });
					}
				}
				return;
			}
		}
	};

	void TSessionReadiness::ReadinessChanged() noexcept
	{
		CheckHintReadiness(Session);
		try
		{
			RefreshNotifiers(Session);
		}
		catch (...)
		{
			Session.Report(std::current_exception());
		}
		if (Session.IdleTimers)
		{
			try
			{
				Session.IdleTimers->Ready();
			}
			catch (...)
			{
				Session.Report(std::current_exception());
			}
		}
		if (Session.Timers)
			Session.Timers->ReadinessChanged();
		if (Session.TrayIcons)
			Session.TrayIcons->ReadinessChanged();
		for (auto* Bar : Session.Taskbars)
			Bar->Refresh(nullptr);
	}
} // namespace Detail

TTrayIcon::TTrayIcon(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_unique<Detail::TTrayIconState>())
	, MouseDown_(*this)
	, MouseMove_(*this)
	, MouseUp_(*this)
	, OnAnimate_(*this)
	, OnClick_(*this)
	, OnDblClick_(*this)
	, OnBalloonClick_(*this)
{
	if (GetMode() == TCreationMode::Runtime)
	{
		auto& S = State_->Session;
		S = Detail::TNativeSession::Acquire(GetContext());
		if (!S->TrayIcons)
			S->TrayIcons = std::make_unique<Detail::TTrayIconService>(*S);
		S->ObserveReadiness();
		S->TrayIcons->Icons.emplace_back(*this);
	}
}

namespace Detail
{
	void TrayNumber(std::int64_t V, std::int64_t Min, std::int64_t Max)
	{
		if (V < Min || V > Max)
			throw std::out_of_range("Tray setting is outside its valid range.");
	}
}

TComponentRef<TImageList> TTrayIcon::GetIcons() const
{
	GetContext().CheckThread();
	return State_->Icons;
}

std::int64_t TTrayIcon::GetIconIndex() const
{
	GetContext().CheckThread();
	return State_->Index;
}

bool TTrayIcon::GetAnimate() const
{
	GetContext().CheckThread();
	return State_->Animate;
}

std::int64_t TTrayIcon::GetAnimateInterval() const
{
	GetContext().CheckThread();
	return State_->Interval;
}

std::int64_t TTrayIcon::GetBalloonTimeout() const
{
	GetContext().CheckThread();
	return State_->Timeout;
}

TTrayIcon::~TTrayIcon() noexcept = default;

void TTrayIcon::PrepareDisposal() noexcept
{
	if (auto& Session = State_->Session)
	{
		auto& Service = *Session->TrayIcons;
		std::erase_if(Service.Icons,
			[this](const auto& Ref)
			{
				return Ref.GetIdentity() == GetIdentity();
			});
		try
		{
			Service.Remove(*State_);
		}
		catch (...)
		{
			Session->Report(std::current_exception());
		}
		Service.HeldIds.reset(State_->Id);
	}
	TComponent::PrepareDisposal();
}

bool TTrayIcon::GetVisible() const
{
	GetContext().CheckThread();
	return State_->Visible;
}

void TTrayIcon::SetVisible(bool Value)
{
	CheckMutable();
	if (Value == State_->Visible)
		return;
	State_->Visible = Value;
	if (State_->Session)
		State_->Session->TrayIcons->Visibility(*this);
}

std::wstring_view TTrayIcon::GetHint() const
{
	GetContext().CheckThread();
	return State_->Hint;
}

void TTrayIcon::SetHint(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckTrayText(Value);
	if (State_->Hint == Value)
		return;
	std::wstring Next(Value);
	State_->Hint.swap(Next);
	try
	{
		if (State_->Session && Detail::SplitHint(State_->Hint).Short != Detail::SplitHint(Next).Short)
			State_->Session->TrayIcons->Changed(*this, NIF_TIP | NIF_SHOWTIP);
	}
	catch (...)
	{
		State_->Hint.swap(Next);
		throw;
	}
}

TImageCollection TTrayIcon::GetIcon() const
{
	GetContext().CheckThread();
	return State_->Icon;
}

void TTrayIcon::SetIcon(const TImageCollection& Value)
{
	CheckMutable();
	Detail::ValidateSingleIcon(Value);
	if (Value == State_->Icon)
		return;
	const auto Previous = std::exchange(State_->Icon, Value);
	try
	{
		if (State_->Session)
			State_->Session->TrayIcons->Changed(*this);
	}
	catch (...)
	{
		State_->Icon = Previous;
		throw;
	}
}

TComponentRef<TContextMenu> TTrayIcon::GetContextMenu() const
{
	GetContext().CheckThread();
	return State_->Menu ? State_->Menu : TComponentRef<TContextMenu>{};
}

void TTrayIcon::ValidateContextMenu(TComponentRef<TContextMenu> Value) const
{
	if (!Value.GetIdentity())
		return;
	auto* Menu = Value.Get();
	if (!Menu)
		throw std::invalid_argument("ContextMenu has expired.");
	CheckRelationship(*Menu);
	if (Menu->GetMode() != GetMode())
		throw std::invalid_argument("ContextMenu requires matching creation modes.");
	if (auto* Form = Detail::TrayForm(*this))
		Detail::TPopupAccess::Validate(*Menu, *Form);
}

void TTrayIcon::SetContextMenu(TComponentRef<TContextMenu> Value)
{
	CheckMutable();
	ValidateContextMenu(Value);
	State_->Menu = Value;
	Detail::TTrayIconService::Retry(*this);
}

std::wstring_view TTrayIcon::GetBalloonTitle() const
{
	GetContext().CheckThread();
	return State_->BalloonTitle;
}

void TTrayIcon::SetBalloonTitle(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckTrayText(Value);
	State_->BalloonTitle = Value;
	Detail::TTrayIconService::Retry(*this);
}

std::wstring_view TTrayIcon::GetBalloonHint() const
{
	GetContext().CheckThread();
	return State_->BalloonHint;
}

void TTrayIcon::SetBalloonHint(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckTrayText(Value);
	State_->BalloonHint = Value;
	Detail::TTrayIconService::Retry(*this);
}

TBalloonFlags TTrayIcon::GetBalloonFlags() const
{
	GetContext().CheckThread();
	return State_->Flags;
}

void TTrayIcon::SetBalloonFlags(TBalloonFlags Value)
{
	CheckMutable();
	Detail::CheckTrayFlags(static_cast<int>(Value));
	State_->Flags = Value;
	Detail::TTrayIconService::Retry(*this);
}

TEvent<>& TTrayIcon::GetOnAnimate() noexcept
{
	return OnAnimate_;
}

TEvent<>& TTrayIcon::GetOnClick() noexcept
{
	return OnClick_;
}

TEvent<>& TTrayIcon::GetOnDblClick() noexcept
{
	return OnDblClick_;
}

TEvent<>& TTrayIcon::GetOnBalloonClick() noexcept
{
	return OnBalloonClick_;
}

void TTrayIcon::ShowBalloonHint()
{
	CheckMutable();
	if (!State_->Registration || !State_->Visible || State_->BalloonHint.empty())
		return;
	auto D = State_->Session->TrayIcons->Data(State_->Id);
	D.uFlags = NIF_INFO;
	D.uTimeout = static_cast<UINT>(State_->Timeout);
	Detail::CopyHint(D.szInfoTitle, State_->BalloonTitle);
	Detail::CopyHint(D.szInfo, State_->BalloonHint);
	constexpr std::array<DWORD, 4> Flags{ NIIF_NONE, NIIF_INFO, NIIF_WARNING, NIIF_ERROR };
	D.dwInfoFlags = Flags[static_cast<unsigned>(State_->Flags)];
	State_->Session->TrayIcons->Worker->Post({ Detail::TTrayOperation::Balloon, State_->Registration, D });
}
