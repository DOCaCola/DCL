namespace Detail
{
	namespace
	{
		// The callback is synchronous, including for a source which explicitly
		// requests operation start/completion notifications.
		struct TDropOperation
		{
			IDataObjectAsyncCapability* Async = nullptr;
			DWORD Effect = DROPEFFECT_NONE;
			HRESULT Status = E_FAIL;

			explicit TDropOperation(IDataObject* Data)
			{
				if (SUCCEEDED(Data->QueryInterface(IID_PPV_ARGS(&Async))))
				{
					BOOL Enabled = FALSE;
					if (FAILED(Async->GetAsyncMode(&Enabled)) || !Enabled || FAILED(Async->StartOperation(nullptr)))
						std::exchange(Async, nullptr)->Release();
				}
			}

			~TDropOperation()
			{
				if (Async)
				{
					Async->EndOperation(Status, nullptr, Effect);
					Async->Release();
				}
			}
		};

		class TOleDropTarget final : public IDropTarget
		{
			LONG References = 1;
			TComponentRef<TWinControl> Host;
			std::shared_ptr<TDropTracking> Drag;

			HRESULT Track(IDataObject* Data, DWORD Keys, POINTL Where, DWORD* Result, bool DropNow) noexcept
			{
				if (!Result)
					return E_POINTER;
				const auto Allowed = static_cast<TDragEffect>(std::exchange(*Result, DWORD{ 0 }));
				if (!Host)
					return S_OK;
				const auto Session = ExistingSession(Host.Get()->GetContext());
				try
				{
					TDispatchScope Scope(Session->Context);
					if (Data && !DropNow)
					{
						DragLeave();
						Drag = TDropTracking::Start(Session->Context);
					}
					const auto D = Drag;
					if (!D)
						return S_OK;
					if (Data)
						D->SetData(Data);
					const POINT P{ Where.x, Where.y };
					const auto Shift = MouseShift(Keys & ~MK_ALT, false) | (Keys & MK_ALT ? TShiftState::Alt : TShiftState::None);
					using TPhase = TDropTracking::TPhase;
					const auto Phase = DropNow ? TPhase::Drop : Data ? TPhase::Enter : TPhase::Over;
					const auto Effect = D->Track(TDropTracking::At(P), P, Shift, Allowed, Phase);
					if (DropNow)
					{
						Drag.reset();
						if (Effect == TDragEffect::None)
							D->Cancel();
						else
						{
							TDropOperation Operation(Data);
							Operation.Effect = *Result = static_cast<DWORD>(D->Drop());
							Operation.Status = D->Failed ? E_FAIL : S_OK;
						}
					}
					else
						*Result = static_cast<DWORD>(Effect);
					return S_OK;
				}
				catch (...)
				{
					DragLeave();
					Session->Report(std::current_exception());
					return S_OK;
				}
			}

		public:
			explicit TOleDropTarget(TWinControl& W)
				: Host(W)
			{
			}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID IID, void** Out) noexcept override
			{
				if (!Out)
					return E_POINTER;
				*Out = nullptr;
				if (IID != IID_IUnknown && IID != IID_IDropTarget)
					return E_NOINTERFACE;
				AddRef();
				*Out = static_cast<IDropTarget*>(this);
				return S_OK;
			}

			ULONG STDMETHODCALLTYPE AddRef() noexcept override
			{
				return InterlockedIncrement(&References);
			}

			ULONG STDMETHODCALLTYPE Release() noexcept override
			{
				const auto N = InterlockedDecrement(&References);
				if (!N)
					delete this;
				return N;
			}

			HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* Data, DWORD Keys, POINTL P, DWORD* Effect) noexcept override
			{
				return Data ? Track(Data, Keys, P, Effect, false) : E_POINTER;
			}

			HRESULT STDMETHODCALLTYPE DragOver(DWORD Keys, POINTL P, DWORD* Effect) noexcept override
			{
				return Track(nullptr, Keys, P, Effect, false);
			}

			HRESULT STDMETHODCALLTYPE DragLeave() noexcept override
			{
				if (auto D = std::exchange(Drag, {}))
					D->Cancel();
				return S_OK;
			}

			HRESULT STDMETHODCALLTYPE Drop(IDataObject* Data, DWORD Keys, POINTL P, DWORD* Effect) noexcept override
			{
				return Data ? Track(Data, Keys, P, Effect, true) : E_POINTER;
			}

			void Disconnect()
			{
				Host = {};
				DragLeave();
			}
		};

		bool ReceivesDrops(TWinControl& Host)
		{
			if (Host.GetAllowDrop())
				return true;
			for (size_t I = 0; I < Host.GetControlCount(); ++I)
			{
				auto& Child = Host.GetControl(I);
				if (!TControlAccess::IsWindowed(Child) && Child.GetAllowDrop())
					return true;
			}
			return false;
		}
	}

	// Only setting AllowDrop installs this hook. Merely constructing a
	// control or reading AllowDrop need not link the OLE target.
	void TDropTracking::Install(TUiContext& Context)
	{
		Context.SyncDropHost_ = [](TComponent& C, bool Destroy)
		{
			auto& Host = static_cast<TWinControl&>(C);
			const HWND Window = Host.GetHandle();
			if (!Window || C.GetMode() != TCreationMode::Runtime)
				return;
			auto& Current = TDockingState::PropertiesOf(Host).Registered;
			if (!Destroy && ReceivesDrops(Host))
			{
				if (Current)
					return;
				auto* Object = new TOleDropTarget(Host);
				const auto Hr = RegisterDragDrop(Window, Object);
				if (FAILED(Hr))
				{
					Object->Release();
					throw std::system_error(Hr, std::system_category(), "RegisterDragDrop");
				}
				Current = Object;
			}
			else if (Current)
			{
				const auto Hr = RevokeDragDrop(Window);
				if (FAILED(Hr) && Hr != DRAGDROP_E_NOTREGISTERED)
					throw std::system_error(Hr, std::system_category(), "RevokeDragDrop");
				auto* Old = static_cast<TOleDropTarget*>(std::exchange(Current, nullptr));
				Old->Disconnect();
				Old->Release();
			}
		};
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	DCL_API IDropTarget* RegisteredDropTarget(TWinControl& Host)
	{
		return TDockingState::PropertiesOf(Host).Registered;
	}
#endif
}
