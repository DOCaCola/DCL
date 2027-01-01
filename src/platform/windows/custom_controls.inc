namespace Detail
{
	struct TCustomState
	{
		unsigned ThemePaints = 0, SystemPaints = 0;
		bool InteractionReleased = true;
		std::weak_ptr<const TNativePaintLifetime> FailedPaint;
		TCustomPaintStyle PaintStyle = TCustomPaintStyle::Default;
		TCustomPaintBuffering Buffering = TCustomPaintBuffering::Buffered;
		std::shared_ptr<TNativeThemeView> Theme, PendingTheme;
		TComponentId ReportedThemeRoot = 0;
		std::uint64_t ReportedThemeEpoch = 0;
	};

	void PaintErrorMark(HDC Dc, const RECT& Bounds)
	{
		TNativeDcState Guard(Dc);
		FillRect(Dc, &Bounds, GetSysColorBrush(COLOR_WINDOW));
		SelectObject(Dc, GetStockObject(DC_PEN));
		SetDCPenColor(Dc, RGB(210, 0, 0));
		MoveToEx(Dc, Bounds.left, Bounds.top, nullptr);
		LineTo(Dc, Bounds.right, Bounds.bottom);
		MoveToEx(Dc, Bounds.left, Bounds.bottom - 1, nullptr);
		LineTo(Dc, Bounds.right, Bounds.top - 1);
	}

	void MarkFailedPaint(std::weak_ptr<const TNativePaintLifetime>& Failed, const TNativePaintLease& Lifetime, TNativeSession& Session, HWND Window)
	{
		if (Lifetime->Current && Session.CanContinue() && !TCallbackFailureScope::HasCaller())
		{
			Failed = Lifetime;
			InvalidateRect(Window, nullptr, FALSE);
		}
	}

	// Only a recreated window gets a fresh paint attempt. A failed graphic
	// child uses its parent's window lifetime, independently of its siblings.
	template<class Paint>
	void PaintView(std::weak_ptr<const TNativePaintLifetime>& Failed, const TNativePaintLease& Lifetime, TNativeSession& Session, HWND Window, HDC Dc,
		const RECT& Bounds, Paint Draw)
	{
		if (Failed.lock() == Lifetime)
		{
			PaintErrorMark(Dc, Bounds);
			return;
		}
		try
		{
			Draw();
		}
		catch (...)
		{
			MarkFailedPaint(Failed, Lifetime, Session, Window);
			throw;
		}
	}

	struct TCustomAccess
	{
		static void SetPaintStyle(TCustomControl& C, TCustomPaintStyle Style, TCustomPaintBuffering Buffering)
		{
			C.Custom_->PaintStyle = Style;
			C.Custom_->Buffering = Buffering;
		}

		static bool ForwardInput(TCustomControl& Control, const TCustomInput& Value)
		{
			return Control.Input(Value);
		}

		static bool DesignInput(UINT Message)
		{
			return WidgetUserInput(Message) || Message == WM_COMMAND || Message == WM_NOTIFY || Message == WM_SYSCOMMAND ||
				Message == WM_APPCOMMAND || Message == WM_CLOSE || Message == BM_CLICK || Message == WM_HSCROLL || Message == WM_VSCROLL ||
				Message == WM_GETDLGCODE || Message == WM_SETCURSOR || Message == WM_SETFOCUS || Message == WM_KILLFOCUS;
		}

		static bool Background(TCustomControl& C, HWND Window, HDC Dc, const RECT& Bounds, const RECT& Clip,
			const std::shared_ptr<TNativeThemeView>& View, TNativePaintLease Paint = {})
		{
			if (!TNativeThemeAccess::Current(C, View) || (Paint && !Paint->Current))
				return false;
			if (C.Custom_->PaintStyle == TCustomPaintStyle::Opaque)
				return true;
			const TComponentRef<TCustomControl> Self(C);
			const auto State = C.Custom_;
			if (View->UseTheme && View->Declaration.Element && View->Theme && !View->Undefined)
			{
				const auto Interaction = ApplicationCallback(
					[&]
					{
						return C.GetThemeState();
					});
				if (!Self || !TNativeThemeAccess::Current(C, View))
					return false;
				const auto Part = View->Declaration.Element->Part;
				const auto Theme = View->Theme->GetHandle();
				if (IsThemeBackgroundPartiallyTransparent(Theme, Part, Interaction))
				{
					if (const auto Result = DrawThemeParentBackground(Window, Dc, &Bounds); FAILED(Result))
						throw std::system_error(Result, std::system_category(), "DrawThemeParentBackground");
					if (!Self || !TNativeThemeAccess::Current(C, View))
						return false;
				}
				const auto Result = DrawThemeBackground(Theme, Dc, Part, Interaction, &Bounds, &Clip);
				if (FAILED(Result))
					throw std::system_error(Result, std::system_category(), "DrawThemeBackground");
				if (!Self || !TNativeThemeAccess::Current(C, View))
					return false;
				++State->ThemePaints;
			}
			else if (TNativeContentAccess::InheritsThemedSurface(C))
			{
				if (const auto Result = DrawThemeParentBackground(Window, Dc, &Clip); FAILED(Result))
					throw std::system_error(Result, std::system_category(), "DrawThemeParentBackground");
				if (!Self || !TNativeThemeAccess::Current(C, View))
					return false;
			}
			else
			{
				if (!FillRect(Dc, &Clip, View->Background->GetHandle()))
					NativeError("Custom control background");
				++State->SystemPaints;
			}
			if (C.Design_)
				C.Design_->Projection.PaintGrid(C, Dc, std::move(Paint));
			return Self && TNativeThemeAccess::Current(C, View);
		}

		static void Release(TCustomControl& C)
		{
			const auto State = C.Custom_;
			if (State->InteractionReleased)
				return;
			State->InteractionReleased = true;
			try
			{
				C.ReleaseInteraction();
			}
			catch (...)
			{
				State->InteractionReleased = false;
				throw;
			}
		}

		static LRESULT PaintWindow(TWinControl& C, HWND Window)
		{
			const auto Lifetime = TNativeFontAccess::PaintLifetime(C);
			TNativePaintScope Paint(Window, Lifetime);
			if (!Lifetime->Current)
				return 0;
			const auto& Clip = Paint.GetClip();
			if (IsRectEmpty(&Clip))
				return 0;
			const int Width = Clip.right - Clip.left;
			const int Height = Clip.bottom - Clip.top;
			const bool Direct = C.Custom_ && C.Custom_->Buffering == TCustomPaintBuffering::Direct;
			const auto Buffer = Direct ? nullptr : TCustomPaintBitmap::Acquire(Paint.GetDc(), Width, Height);
			const auto Dc = Direct ? Paint.GetDc() : Buffer->GetDc();
			if (C.Custom_)
			{
				auto& Custom = static_cast<TCustomControl&>(C);
				const TComponentRef<TCustomControl> Self(Custom);
				RECT Client{};
				if (!GetClientRect(Window, &Client))
					NativeError("Custom paint client");
				const auto View = TNativeThemeAccess::View(Custom);
				if (!View)
					throw std::logic_error("Custom presentation was not prepared.");
				const auto BorrowedWindow = Direct ? Lifetime : TNativePaintLease{};
				TNativeColorDcState Guard(Dc, C.GetEnabled() ? View->Text : View->DisabledText, View->Background, BorrowedWindow);
				if (Buffer)
					Buffer->SetClip(Paint.GetDc(), Clip);
				const auto State = C.Custom_;
				PaintView(State->FailedPaint, Lifetime, *C.Session_, Window, Dc, Client,
					[&]
					{
						if (!Background(Custom, Window, Dc, Client, Clip, View, Lifetime) || !Self || !Lifetime->Current)
						{
							return;
						}
						auto Font = TNativeFontAccess::Select(C, Dc, BorrowedWindow);
						ApplicationCallback(
							[&]
							{
								Custom.Paint(Dc, Clip);
							});
					});
			}
			else
			{
				TNativeDcState Guard(Dc);
				Buffer->SetClip(Paint.GetDc(), Clip);
				if (!C.PaintBufferedClient(Dc) && !TNativeContentAccess::PaintClient(C, Dc))
				{
					TNativeContentAccess::PaintParentBackground(C, Dc, Clip);
					if (C.Design_)
						C.Design_->Projection.PaintGrid(C, Dc, Lifetime);
				}
			}
			// BeginPaint's destination clip preserves disjoint update regions and child windows.
			if (Buffer && Lifetime->Current && !BitBlt(Paint.GetDc(), Clip.left, Clip.top, Width, Height, Dc, 0, 0, SRCCOPY))
				NativeError("Present custom paint bitmap");
			return 0;
		}

		static bool Message(TCustomControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
		{
			if (Message == WM_ERASEBKGND)
			{
				Result = 1;
				return true;
			}
			if (Message == WM_PRINTCLIENT)
			{
				const auto Dc = reinterpret_cast<HDC>(W);
				RECT Client{};
				if (!GetClientRect(Window, &Client))
					NativeError("Custom print client");
				const auto View = TNativeThemeAccess::View(C);
				if (!View)
					throw std::logic_error("Custom presentation was not prepared.");
				TNativeColorDcState Guard(Dc, C.GetEnabled() ? View->Text : View->DisabledText, View->Background);
				const TComponentRef<TCustomControl> Self(C);
				const auto State = C.Custom_;
				PaintView(State->FailedPaint, TNativeFontAccess::PaintLifetime(C), *C.Session_, Window, Dc, Client,
					[&]
					{
						if (Background(C, Window, Dc, Client, Client, View) && Self && C.GetHandle() == Window)
						{
							auto Font = TNativeFontAccess::Select(C, Dc);
							ApplicationCallback(
								[&]
								{
									C.Paint(Dc, Client);
								});
						}
					});
				Result = 0;
				return true;
			}
			if (Message == WM_SETCURSOR && reinterpret_cast<HWND>(W) == Window && LOWORD(L) == HTCLIENT)
			{
				if (const auto Cursor = C.GetClientCursor())
				{
					SetCursor(Cursor);
					Result = 1;
					return true;
				}
			}
			if (Message == WM_CANCELMODE || Message == WM_CAPTURECHANGED)
				C.CancelInteraction();
			TCustomInput Input{ TCustomInputKind::Cancel };
			Input.ClientPosition = { GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			switch (Message)
			{
				case WM_LBUTTONDOWN:
				case WM_RBUTTONDOWN:
				case WM_MBUTTONDOWN:
				case WM_XBUTTONDOWN:
				case WM_LBUTTONDBLCLK:
				case WM_RBUTTONDBLCLK:
				case WM_MBUTTONDBLCLK:
				case WM_XBUTTONDBLCLK:
					Input.Kind = TCustomInputKind::PointerDown;
					break;
				case WM_LBUTTONUP:
				case WM_RBUTTONUP:
				case WM_MBUTTONUP:
				case WM_XBUTTONUP:
					Input.Kind = TCustomInputKind::PointerUp;
					break;
				case WM_MOUSEMOVE:
					Input.Kind = TCustomInputKind::PointerMove;
					break;
				case WM_KEYDOWN:
				case WM_SYSKEYDOWN:
					Input.Kind = TCustomInputKind::KeyDown;
					break;
				case WM_KEYUP:
				case WM_SYSKEYUP:
					Input.Kind = TCustomInputKind::KeyUp;
					break;
				case WM_CHAR:
					Input.Kind = TCustomInputKind::Character;
					break;
				case WM_MOUSEWHEEL:
				case WM_MOUSEHWHEEL:
					Input.Kind = Message == WM_MOUSEHWHEEL ? TCustomInputKind::HorizontalWheel : TCustomInputKind::Wheel;
					Input.WheelDelta = GET_WHEEL_DELTA_WPARAM(W);
					{
						POINT Point{ Input.ClientPosition.X, Input.ClientPosition.Y };
						if (!ScreenToClient(Window, &Point))
							NativeError("Custom wheel coordinates");
						Input.ClientPosition = { Point.x, Point.y };
					}
					break;
				case WM_CANCELMODE:
				case WM_CAPTURECHANGED:
					break;
				default:
					return false;
			}
			if (Message == WM_LBUTTONDOWN || Message == WM_LBUTTONUP || Message == WM_LBUTTONDBLCLK)
				Input.Button = TPointerButton::Left;
			if (Message == WM_RBUTTONDOWN || Message == WM_RBUTTONUP || Message == WM_RBUTTONDBLCLK)
				Input.Button = TPointerButton::Right;
			if (Message == WM_MBUTTONDOWN || Message == WM_MBUTTONUP || Message == WM_MBUTTONDBLCLK)
				Input.Button = TPointerButton::Middle;
			if (Message == WM_XBUTTONDOWN || Message == WM_XBUTTONUP || Message == WM_XBUTTONDBLCLK)
			{
				switch (GET_XBUTTON_WPARAM(W))
				{
					case XBUTTON1:
						Input.Button = TPointerButton::X1;
						break;
					case XBUTTON2:
						Input.Button = TPointerButton::X2;
						break;
					default:
						return false;
				}
			}
			if (Input.Kind == TCustomInputKind::PointerMove && (W & MK_LBUTTON))
				Input.Button = TPointerButton::Left;
			Input.DoubleClick =
				Message == WM_LBUTTONDBLCLK || Message == WM_RBUTTONDBLCLK || Message == WM_MBUTTONDBLCLK || Message == WM_XBUTTONDBLCLK;
			Input.Key = static_cast<unsigned>(W);
			Input.Repeat = (L & (1LL << 30)) != 0;
			const bool Pointer = Input.Kind == TCustomInputKind::PointerDown || Input.Kind == TCustomInputKind::PointerMove ||
				Input.Kind == TCustomInputKind::PointerUp || Input.Kind == TCustomInputKind::Wheel || Input.Kind == TCustomInputKind::HorizontalWheel;
			if (Pointer)
			{
				Input.Shift = (W & MK_SHIFT) != 0;
				Input.Control = (W & MK_CONTROL) != 0;
			}
			else
			{
				Input.Shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
				Input.Control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
			}
			Input.Alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
			if (Input.Kind != TCustomInputKind::Cancel && (!C.GetEnabled() || (!Pointer && !C.GetVisible())))
			{
				Result = 0;
				return true;
			}
			if (C.GetMode() == TCreationMode::Design)
			{
				Result = 0;
				return true;
			}
			const TComponentRef<TCustomControl> Self(C);
			if (Input.Kind == TCustomInputKind::KeyDown && (W == VK_TAB || (W >= VK_PRIOR && W <= VK_DOWN)) &&
				(SendMessageW(Window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
			{
				SendMessageW(GetAncestor(Window, GA_ROOT), WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
				if (!Self || C.GetHandle() != Window)
				{
					Result = 0;
					return true;
				}
			}
			const bool Handled = NativeInputCallback(
				[&]
				{
					return ForwardInput(C, Input);
				});
			Result = (Message == WM_XBUTTONDOWN || Message == WM_XBUTTONUP || Message == WM_XBUTTONDBLCLK) ? TRUE : 0;
			return Handled || !Self || C.GetHandle() != Window;
		}
	};
}

TCustomControl::TCustomControl(TConstructionKey Key)
	: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
{
}

TCustomControl::TCustomControl(TConstructionKey Key, TConstructionModes Modes)
	: TWinControl(Key, TNativeKind::Custom, Modes)
{
}

TCustomControl::TCustomControl(TConstructionKey Key, TCustomPaintStyle PaintStyle, TConstructionModes Modes)
	: TCustomControl(Key, PaintStyle, TCustomPaintBuffering::Buffered, Modes)
{
}

TCustomControl::TCustomControl(TConstructionKey Key, TCustomPaintStyle PaintStyle, TCustomPaintBuffering Buffering, TConstructionModes Modes)
	: TCustomControl(Key, Modes)
{
	Detail::TCustomAccess::SetPaintStyle(*this, PaintStyle, Buffering);
}

TCustomControl::~TCustomControl() noexcept = default;

void TCustomControl::Invalidate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TNativeThemeAccess::Invalidate(*this);
}

void TCustomControl::Paint(HDC, const RECT&)
{
}

bool TCustomControl::Input(const TCustomInput&)
{
	return false;
}

std::optional<TThemeElement> TCustomControl::GetThemeElement() const
{
	return {};
}

int TCustomControl::GetThemeState() const
{
	return 0;
}

namespace
{
	constexpr unsigned CustomControlInput =
		Detail::InputMouse | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown | Detail::InputKeyUp | Detail::InputKeyPress;
}

const Dcl::TClassIdentity& TCustomControl::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TCustomControl", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, true, false, false, false };
			Traits.InputEvents |= CustomControlInput;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TCustomControl::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), {}, Detail::ControlInputEvents<TCustomControl, CustomControlInput>(),
			Dcl::TClassConstruction::Abstract, {}, {}, TVisualCapabilities{ true, true, false });
	}();
	return Type;
}

const TClassIdentity& TCustomControl::GetClassIdentity() const
{
	return StaticIdentity();
}

UINT TCustomControl::GetDialogCode() const
{
	return 0;
}

HCURSOR TCustomControl::GetClientCursor() const
{
	return nullptr;
}

void TCustomControl::CancelInteraction()
{
}

void TCustomControl::ReleaseInteraction()
{
}

const TCustomControlLayoutMetadata& GetCustomControlLayoutMetadata()
{
	static const TCustomControlLayoutMetadata Metadata = []
	{
		return TCustomControlLayoutMetadata{ Detail::WithLayoutProperties<63>(std::array<TPropertyDescriptor, 0>{}),
			Detail::WithLayoutDefaults<63>(std::array<TPropertyAssignment, 0>{}), Detail::OrdinaryLayout };
	}();
	return Metadata;
}
