// Window-frame styles are shared by placement, live changes and the design surface.
static TFormBorderStyle EffectiveBorder(const TForm& Form)
{
	auto Border = Form.GetBorderStyle();
	if (Form.GetFormStyle() == TFormStyle::MDIChild && (Border == TFormBorderStyle::None || Border == TFormBorderStyle::Dialog))
		return TFormBorderStyle::Window;
	return Border;
}

static bool HasBorderIcon(const TForm& Form, TBorderIcons Icon)
{
	return (static_cast<unsigned>(Form.GetBorderIcons()) & static_cast<unsigned>(Icon)) != 0;
}

DWORD TFormAccess::FrameStyle(const TForm& Form)
{
	const auto Border = EffectiveBorder(Form);
	DWORD Style = WS_CLIPCHILDREN;
	if (Border == TFormBorderStyle::None)
		return Style | WS_POPUP;
	Style |= WS_CAPTION;
	if (Border == TFormBorderStyle::Window || Border == TFormBorderStyle::Dialog || Border == TFormBorderStyle::SizeToolWindow)
		Style |= WS_THICKFRAME;
	if (HasBorderIcon(Form, TBorderIcons::SystemMenu))
		Style |= WS_SYSMENU;
	if ((Border == TFormBorderStyle::Window || Border == TFormBorderStyle::Single) &&
		(Form.FormStyle_ != TFormStyle::MDIChild || (Style & WS_SYSMENU)))
	{
		if (HasBorderIcon(Form, TBorderIcons::Minimize))
			Style |= WS_MINIMIZEBOX;
		if (HasBorderIcon(Form, TBorderIcons::Maximize))
			Style |= WS_MAXIMIZEBOX;
	}
	if (Form.FormStyle_ == TFormStyle::MDIChild)
		Style |= WS_CHILD | WS_CLIPSIBLINGS;
	return Form.GetShowTitleBar() ? Style : Style & ~TitleBarBits;
}

DWORD TFormAccess::FrameExStyle(const TForm& Form)
{
	const auto Border = EffectiveBorder(Form);
	DWORD Style = Border == TFormBorderStyle::Dialog ? WS_EX_DLGMODALFRAME : 0;
	if (ToolBorder(Border) && Form.FormStyle_ != TFormStyle::MDIChild)
		Style |= WS_EX_TOOLWINDOW;
	if (Form.GetShowTitleBar() && Border != TFormBorderStyle::None && !ToolBorder(Border) && HasBorderIcon(Form, TBorderIcons::Help) &&
		!(FrameStyle(Form) & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)))
		Style |= WS_EX_CONTEXTHELP;
	if (Form.GetMode() != TCreationMode::Runtime)
		return Style;
	if (Form.FormStyle_ == TFormStyle::StayOnTop)
		Style |= WS_EX_TOPMOST;
	if (Form.ShowInTaskbar_ && !Form.WindowOwner_ && !ToolBorder(Border) && Form.FormStyle_ != TFormStyle::MDIChild)
		Style |= WS_EX_APPWINDOW;
	if (Form.AlphaBlend_ || Form.TransparentColor_)
		Style |= WS_EX_LAYERED;
	return Style;
}

static void SetFrameWord(HWND Window, int Index, LONG_PTR Value)
{
	if (GetWindowLongPtrW(Window, Index) == Value)
		return;
	SetLastError(0);
	if (!SetWindowLongPtrW(Window, Index, Value) && GetLastError())
		NativeError("Set form window style");
}

// Closing a hidden owner directly would destroy the owned form without its close query.
static LRESULT CALLBACK TaskbarOwnerProc(HWND W, UINT M, WPARAM Word, LPARAM Data, UINT_PTR Id, DWORD_PTR Ref)
{
	auto& State = *reinterpret_cast<TFormPresentation*>(Ref);
	if (M == WM_CLOSE)
	{
		if (auto* Form = State.Root.Get())
		{
			const auto Window = Form->GetHandle();
			if (Window && GetWindow(Window, GW_OWNER) == W)
				SendMessageW(Window, WM_CLOSE, Word, Data);
		}
		return 0;
	}
	if (M == WM_NCDESTROY)
	{
		State.TaskbarOwner = nullptr;
		RemoveWindowSubclass(W, TaskbarOwnerProc, Id);
	}
	return DefSubclassProc(W, M, Word, Data);
}

HWND TFormAccess::TaskbarOwner(TForm& Form)
{
	if (Form.WindowOwner_)
		return Form.WindowOwner_.Get()->GetHandle();
	if (Form.ShowInTaskbar_ || Form.FormStyle_ == TFormStyle::MDIChild)
		return nullptr;
	auto& Owner = Form.Presentation_->TaskbarOwner;
	if (!Owner)
	{
		Owner = CreateWindowExW(
			WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		if (!Owner)
			NativeError("Create hidden form owner");
		if (!SetWindowSubclass(Owner, TaskbarOwnerProc, 1, reinterpret_cast<DWORD_PTR>(Form.Presentation_.get())))
		{
			const auto Error = GetLastError();
			DestroyWindow(std::exchange(Owner, nullptr));
			throw std::system_error(Error, std::system_category(), "Subclass hidden form owner");
		}
	}
	return Owner;
}

void TFormAccess::ProjectLayer(TForm& Form)
{
	const auto Flags = (Form.AlphaBlend_ ? LWA_ALPHA : 0) | (Form.TransparentColor_ ? LWA_COLORKEY : 0);
	if (!Flags || Form.GetMode() != TCreationMode::Runtime)
		return;
	auto Color = ProjectNativeColor(Form.TransparentColorValue_, TSystemColor::ControlFace, ReadNativeColorEnvironment()).Color;
	if (!SetLayeredWindowAttributes(Form.GetHandle(), Color, static_cast<BYTE>(Form.AlphaBlendValue_), Flags))
		NativeError("Set window transparency");
}

void TFormAccess::ProjectFrame(TForm& Form)
{
	const HWND Window = Form.GetHandle();
	if (!Window)
		return;
	TClientFrameUpdate Update(Form);
	const bool Design = Form.GetMode() == TCreationMode::Design;
	constexpr DWORD Mask = WS_OVERLAPPEDWINDOW | WS_POPUP;
	constexpr DWORD Extended = WS_EX_DLGMODALFRAME | WS_EX_TOOLWINDOW | WS_EX_APPWINDOW | WS_EX_CONTEXTHELP | WS_EX_LAYERED;
	SetFrameWord(Window, GWL_STYLE,
		(GetWindowLongPtrW(Window, GWL_STYLE) & ~static_cast<LONG_PTR>(Mask)) | (FrameStyle(Form) & Mask & (Design ? ~WS_POPUP : ~0u)));
	SetFrameWord(Window, GWL_EXSTYLE, (GetWindowLongPtrW(Window, GWL_EXSTYLE) & ~static_cast<LONG_PTR>(Extended)) | (FrameExStyle(Form) & Extended));
	if (!Design)
	{
		if (!(FrameExStyle(Form) & WS_EX_APPWINDOW))
			WithdrawTaskbarButton(Form);
		ProjectLayer(Form);
		if (Form.FormStyle_ != TFormStyle::MDIChild)
			SetFrameWord(Window, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(TaskbarOwner(Form)));
		RefreshFrame(Form);
	}
	else if (!SetWindowPos(Window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
		NativeError("Apply window frame");
	Update.Complete();
	InvalidateRect(Window, nullptr, FALSE);
}
