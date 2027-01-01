class TDpiInputProbe final : public TCustomControl
{
public:
	explicit TDpiInputProbe(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}

	std::function<void(UINT)> OnNative;
	std::function<void(HDC)> OnPaint;
	std::function<void()> OnInput, OnPresentation, OnSize;
	unsigned Characters = 0;
	unsigned Cancels = 0;
	mutable unsigned DialogQueries = 0;

protected:
	UINT GetDialogCode() const override
	{
		++DialogQueries;
		return DLGC_WANTCHARS;
	}

	void CancelInteraction() override
	{
		++Cancels;
	}

	bool NativeMessage(UINT M, WPARAM, LPARAM, LRESULT&) override
	{
		if (OnNative)
			OnNative(M);
		return false;
	}

	void Paint(HDC Dc, const RECT&) override
	{
		if (OnPaint)
			OnPaint(Dc);
	}

	bool Input(const TCustomInput& Value) override
	{
		if (Value.Kind == TCustomInputKind::Character)
			++Characters;
		if (OnInput)
			OnInput();
		return true;
	}

	void PresentationChanged(const TPresentationChange&) override
	{
		if (OnPresentation)
			OnPresentation();
	}

	void Resize(TPixelSize) override
	{
		if (OnSize)
			OnSize();
	}
};

void RemoveDpiPacket(TForm& Form)
{
	MSG M{};
	const auto Id = Detail::TFormTestAccess::DpiCompletionMessageId();
	const bool Found = PeekMessageW(&M, Form.GetHandle(), Id, Id, PM_REMOVE) != FALSE;
	if (!Found)
		std::printf("DPI_PACKET_EXPECTATION hwnd=%p message=%u generation=%llu found=0\n", Form.GetHandle(), Id,
			Detail::TFormTestAccess::PresentationGeneration(Form));
	CHECK(Found);
	if (!Found)
		throw TScenarioFailure{};
	DispatchMessageW(&M);
}

void DpiReentrantInputAndPaint()
{
	TNativeFixtureLease<TDpiFixtureTag> F;
	auto& Form = *F.Host();
	auto& Button = Form.Create<TDpiButton>();
	Button.Parent = &Form;
	auto& Probe = Form.Create<TDpiInputProbe>();
	Probe.Parent = &Form;
	RealizeHost(Form, TDesktopPolicy::Hidden);
	unsigned Clicks = 0, Presentations = 0, Sizes = 0, FontCalls = 0, PaintCalls = 0;
	Button.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	Probe.OnPresentation = [&]
	{
		++Presentations;
	};
	Probe.OnSize = [&]
	{
		++Sizes;
		CHECK(Presentations == Sizes);
	};
	Probe.OnNative = [&](UINT M)
	{
		if (M != WM_SETFONT)
			return;
		++FontCalls;
		CHECK(!Presentations && !Sizes);
		NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
		CHECK(Clicks == 1);
	};
	Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	CHECK(FontCalls == 1 && Clicks == 2 && Presentations == 1 && Sizes == 1);
	RemoveDpiPacket(Form);
	CHECK(Presentations == 1 && Clicks == 2);
	Probe.OnNative = {};
	TImageBitmap Memory(64, 64);
	const auto Original = GetCurrentObject(Memory.Dc, OBJ_FONT);
	Probe.OnPaint = [&](HDC Dc)
	{
		++PaintCalls;
		const auto Font = GetCurrentObject(Dc, OBJ_FONT);
		LOGFONTW Object{};
		CHECK(GetObjectW(Font, sizeof(Object), &Object) == sizeof(Object));
		Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
		NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
		CHECK(Clicks == 3 && Presentations == 2 && Sizes == 2);
		CHECK(GetCurrentObject(Dc, OBJ_FONT) == Font);
		CHECK(GetObjectW(Font, sizeof(Object), &Object) == sizeof(Object));
	};
	NativeSendMessage(Probe.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
	CHECK(PaintCalls == 1 && GetCurrentObject(Memory.Dc, OBJ_FONT) == Original);
	RemoveDpiPacket(Form);
	CHECK(Presentations == 2 && Clicks == 3);
	Probe.OnPaint = {};
	Probe.OnPresentation = {};
	Probe.OnSize = {};
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("DPI_REENTRANT_INPUT font_callback_input_once=1 completion_not_recursive=1 presentation_before_size=1 active_paint_font_lease=1");
}

void DpiQueuedInput()
{
	TNativeFixtureLease<TDpiFixtureTag> F;
	auto& Form = *F.Host();
	auto& Probe = Form.Create<TDpiInputProbe>();
	Probe.Parent = &Form;
	RealizeHost(Form, TDesktopPolicy::Hidden);
	unsigned Presentations = 0;
	bool End = false;
	constexpr UINT EndMessage = WM_APP + 0x7B9;
	Probe.OnPresentation = [&]
	{
		++Presentations;
	};
	Probe.OnNative = [&](UINT M)
	{
		if (M == EndMessage)
			End = true;
	};
	const auto PumpToEnd = [&]
	{
		struct TState
		{
			bool& End;
		} State{ End };
		Detail::TFormTestAccess::WithPump(
			Form,
			+[](TForm& Root, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& S = *static_cast<TState*>(Data);
				int Quit = 0;
				while (!S.End)
					CHECK(Detail::TFormTestAccess::PumpStep(Root, Pump, Quit));
			},
			&State);
	};
	MSG Character{};
	Character.hwnd = Probe.GetHandle();
	Character.message = WM_CHAR;
	Character.wParam = 'x';
	const auto Code = NativeSendMessage(Probe.GetHandle(), WM_GETDLGCODE, 'x', reinterpret_cast<LPARAM>(&Character));
	const auto Style = GetWindowLongPtrW(Probe.GetHandle(), GWL_STYLE);
	const auto Extended = GetWindowLongPtrW(Probe.GetHandle(), GWL_EXSTYLE);
	const auto BaselineQueries = Probe.DialogQueries;
	const auto BaselineFocus = GetFocus();
	CHECK(PostMessageW(Probe.GetHandle(), WM_CHAR, 'x', 0));
	CHECK(PostMessageW(Probe.GetHandle(), EndMessage, 0, 0));
	PumpToEnd();
	const auto BaselineCharacters = Probe.Characters;
	std::printf("DPI_CHARACTER_TARGET phase=baseline hwnd=%p focus=%p code=%llx exstyle=%llx tabstop=%d queries=%u characters=%u end=%d\n",
		Probe.GetHandle(), BaselineFocus, static_cast<unsigned long long>(Code), static_cast<unsigned long long>(Extended), (Style & WS_TABSTOP) != 0,
		Probe.DialogQueries - BaselineQueries, Probe.Characters, End);
	End = false;
	Probe.OnInput = [&]
	{
		CHECK(Presentations == 1);
	};
	const auto PendingQueries = Probe.DialogQueries;
	const auto PendingFocus = GetFocus();
	const auto Cancels = Probe.Cancels;
	const auto Canonical = Form.GetGeometry();
	CHECK(PostMessageW(Probe.GetHandle(), WM_CHAR, 'x', 0));
	Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
	const auto Bounds = Form.GetNativeBounds().value();
	CHECK(SetWindowPos(Form.GetHandle(), nullptr, 0, 0, Bounds.Width + 11, Bounds.Height + 13, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
	CHECK(Form.GetNativeBounds()->Width == Bounds.Width + 11 && !Presentations);
	CHECK(PostMessageW(Probe.GetHandle(), EndMessage, 0, 0));
	PumpToEnd();
	std::printf(
		"DPI_CHARACTER_TARGET phase=pending hwnd=%p focus=%p code=%llx exstyle=%llx tabstop=%d queries=%u characters=%u end=%d presentations=%u\n",
		Probe.GetHandle(), PendingFocus, static_cast<unsigned long long>(Code), static_cast<unsigned long long>(Extended), (Style & WS_TABSTOP) != 0,
		Probe.DialogQueries - PendingQueries, Probe.Characters - BaselineCharacters, End, Presentations);
	CHECK(End && Presentations == 1 && Probe.Characters == BaselineCharacters + 1);
	CHECK(Probe.Cancels == Cancels && Form.GetGeometry() == Canonical);
	Probe.OnInput = {};
	Probe.OnNative = {};
	Probe.OnPresentation = {};
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("DPI_QUEUED_INPUT captured_claims_preserved=1 completion_before_character=1 input_once=1");
}

struct TDpiModalActor
{
	static constexpr UINT MessageId = WM_APP + 0x7BA;
	TForm* Dialog = nullptr;
	std::function<void()> Call;
	std::exception_ptr Error;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& A = *reinterpret_cast<TDpiModalActor*>(Data);
		if (M == MessageId)
		{
			try
			{
				A.Call();
			}
			catch (...)
			{
				A.Error = std::current_exception();
			}
			A.Dialog->FinishModal(TModalResult::Accepted);
			return 0;
		}
		if (M == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(H, Message, Id));
		return DefSubclassProc(H, M, W, L);
	}
};

class TDpiInputSurface final : public TDesignSurface
{
public:
	explicit TDpiInputSurface(TConstructionKey Key)
		: TDesignSurface(Key)
	{
	}

	std::function<void(const TDesignInput&)> OnDesign;

protected:
	void DesignInput(const TDesignInput& Input) override
	{
		if (OnDesign)
			OnDesign(Input);
	}
};

struct TDpiPublicationObserver
{
	static constexpr UINT EndMessage = WM_APP + 0x7BC;
	unsigned Inputs = 0, Deletes = 0, ImagePublishes = 0;
	bool End = false, Toolbar = false;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TDpiPublicationObserver*>(Data);
		if ((S.Toolbar && M == WM_KEYUP && W == VK_RIGHT) || (!S.Toolbar && M == BM_CLICK))
			++S.Inputs;
		if (S.Toolbar && M == TB_DELETEBUTTON)
			++S.Deletes;
		if (!S.Toolbar && M == BCM_SETIMAGELIST)
			++S.ImagePublishes;
		if (M == EndMessage)
		{
			S.End = true;
			return 0;
		}
		if (M == WM_NCDESTROY)
			CHECK(RemoveWindowSubclass(H, Message, Id));
		return DefSubclassProc(H, M, W, L);
	}

	void Install(HWND H)
	{
		CHECK(SetWindowSubclass(H, Message, 0x7BC, reinterpret_cast<DWORD_PTR>(this)));
	}

	void Post(HWND H)
	{
		CHECK(PostMessageW(H, Toolbar ? WM_KEYUP : BM_CLICK, Toolbar ? VK_RIGHT : 0, 0));
	}

	void Finish(TForm& Form, HWND H)
	{
		CHECK(PostMessageW(H, EndMessage, 0, 0));
		Detail::TFormTestAccess::WithPump(
			Form,
			+[](TForm& Root, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& S = *static_cast<TDpiPublicationObserver*>(Data);
				int Quit = 0;
				while (!S.End)
					CHECK(Detail::TFormTestAccess::PumpStep(Root, Pump, Quit));
			},
			this);
	}
};
