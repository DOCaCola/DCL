struct TTaskPage;

struct TTaskSession
{
	TDialogAccess& Host;
	std::shared_ptr<TTaskPage> CurrentPage, PendingPage;
	TComponentRef<TTaskDialog> ActiveTask;
	TIndexSet DisabledButtons, ElevatedButtons;
	void Navigate(TTaskDialog&);
	void ActivateTaskPage(TTaskDialog&, HWND);
	void Finish();
	static HRESULT CALLBACK Notify(HWND, UINT, WPARAM, LPARAM, LONG_PTR);
};

// The native page keeps pointers to its strings, button arrays and icons.
struct TTaskPage
{
	TComponentRef<TTaskDialog> Model;
	TASKDIALOGCONFIG Config{ sizeof(Config) };
	std::wstring Caption, Title, Text, Expanded, Footer, Verify;
	TStringList Captions, Radios;
	std::vector<TASKDIALOG_BUTTON> Buttons, Radio;
	using TOwnedIcon = std::unique_ptr<std::remove_pointer_t<HICON>, decltype(&DestroyIcon)>;
	TOwnedIcon MainIcon{ nullptr, DestroyIcon }, FooterIcon{ nullptr, DestroyIcon };

	static PCWSTR StockIcon(TTaskDialogIcon Value)
	{
		const std::array<PCWSTR, 5> Icons{ nullptr, TD_WARNING_ICON, TD_ERROR_ICON, TD_INFORMATION_ICON, TD_SHIELD_ICON };
		return Icons[static_cast<std::size_t>(Value)];
	}

	TTaskPage(TTaskSession& Session, TTaskDialog& D)
		: Model(D)
	{
		auto NativeButtons = [](const TStringList& Items, int Base)
		{
			std::vector<TASKDIALOG_BUTTON> Buttons;
			for (const auto& Text : Items.GetValues())
				Buttons.push_back({ Base + 2 * static_cast<int>(Buttons.size()), Text.c_str() });
			return Buttons;
		};
		Captions = D.GetButtons();
		Radios = D.GetRadioButtons();
		Buttons = NativeButtons(Captions, 100);
		Radio = NativeButtons(Radios, 101);
		Caption = D.GetCaption();
		Title = D.GetTitle();
		Text = D.GetText();
		Expanded = D.GetExpandedText();
		Footer = D.GetFooterText();
		Verify = D.GetVerificationText();
		auto Optional = [](const std::wstring& S)
		{
			return S.empty() ? nullptr : S.c_str();
		};
		auto& P = Config;
		P.hwndParent = Session.Host.Owner.Get()->GetHandle();
		P.dwFlags = static_cast<TASKDIALOG_FLAGS>(Flags(D.Options,
			TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS | TDF_USE_COMMAND_LINKS_NO_ICON | TDF_EXPAND_FOOTER_AREA |
				TDF_EXPANDED_BY_DEFAULT | TDF_VERIFICATION_FLAG_CHECKED | TDF_SHOW_PROGRESS_BAR | TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER |
				TDF_POSITION_RELATIVE_TO_WINDOW | TDF_RTL_LAYOUT | TDF_NO_DEFAULT_RADIO_BUTTON | TDF_CAN_BE_MINIMIZED | TDF_SIZE_TO_CONTENT));
		P.dwCommonButtons = static_cast<TASKDIALOG_COMMON_BUTTON_FLAGS>(Flags(
			D.CommonButtons, TDCBF_OK_BUTTON | TDCBF_YES_BUTTON | TDCBF_NO_BUTTON | TDCBF_CANCEL_BUTTON | TDCBF_RETRY_BUTTON | TDCBF_CLOSE_BUTTON));
		P.pszWindowTitle = Optional(Caption);
		P.pszMainIcon = StockIcon(D.MainIcon);
		P.pszFooterIcon = StockIcon(D.FooterIcon);
		P.pszMainInstruction = Optional(Title);
		P.pszContent = Optional(Text);
		P.pszExpandedInformation = Optional(Expanded);
		P.pszFooter = Optional(Footer);
		P.pszVerificationText = Optional(Verify);
		P.cButtons = static_cast<UINT>(Buttons.size());
		P.pButtons = Buttons.data();
		P.nDefaultButton = static_cast<int>(D.DefaultButton);
		P.cRadioButtons = static_cast<UINT>(Radio.size());
		P.pRadioButtons = Radio.data();
		P.nDefaultRadioButton = static_cast<int>(D.DefaultRadioButton);
		if (D.GetOnTimer().GetBindingKind() != TEventBindingKind::Empty)
			P.dwFlags |= TDF_CALLBACK_TIMER;
		const TDpi Dpi(GetDpiForWindow(P.hwndParent));
		auto Icon = [&](const TImageCollection& Asset, int X, int Y)
		{
			return CreateAssetIcon(Asset.GetAsset(0), Dpi, { GetSystemMetricsForDpi(X, Dpi.GetValue()), GetSystemMetricsForDpi(Y, Dpi.GetValue()) });
		};
		if (D.CustomMainIcon.GetCount())
		{
			MainIcon.reset(Icon(D.CustomMainIcon, SM_CXICON, SM_CYICON));
			P.hMainIcon = MainIcon.get();
			P.dwFlags |= TDF_USE_HICON_MAIN;
		}
		if (D.CustomFooterIcon.GetCount())
		{
			FooterIcon.reset(Icon(D.CustomFooterIcon, SM_CXSMICON, SM_CYSMICON));
			P.hFooterIcon = FooterIcon.get();
			P.dwFlags |= TDF_USE_HICON_FOOTER;
		}
		if (const auto* Test = TDialogTestAccess::Presentation)
			Test->TaskOptions(P);
		P.pfCallback = TTaskSession::Notify;
		P.lpCallbackData = reinterpret_cast<LONG_PTR>(&Session);
	}
};

void TTaskSession::Navigate(TTaskDialog& Target)
{
	if (PendingPage || (&Target != Host.Dialog.Get() && (Target.Executing_ || Target.GetHandle())) || ActiveTask.Get() == &Target)
		throw std::logic_error("Task dialog page already active.");
	auto Next = std::make_shared<TTaskPage>(*this, Target);
	PendingPage = Next;
	SendMessageW(Host.Window, TDM_NAVIGATE_PAGE, 0, reinterpret_cast<LPARAM>(&Next->Config));
}

void TTaskSession::ActivateTaskPage(TTaskDialog& Target, HWND W)
{
	if (auto* Previous = ActiveTask.Get(); Previous && Previous != Host.Dialog.Get())
	{
		Previous->Executing_ = false;
		Previous->Window_ = nullptr;
		Previous->Session_ = nullptr;
	}
	ActiveTask = TComponentRef<TTaskDialog>(Target);
	if (&Target != Host.Dialog.Get())
		Target.Executing_ = true;
	Target.Window_ = W;
	Target.Session_ = this;
	Host.Window = W;
	DisabledButtons = {};
	ElevatedButtons = {};
	ApplyTaskDialogTheme(W);
	Target.Project(TTaskDialog::TUpdate::ProgressMode);
	Target.Project(TTaskDialog::TUpdate::Buttons);
	SetPropW(W, DialogOwnerKey, Host.Owner.Get()->GetHandle());
	Target.GetOnShow().Invoke();
}

void TTaskSession::Finish()
{
	auto Last = ActiveTask;
	if (auto* Active = Last.Get())
	{
		if (Active != Host.Dialog.Get())
			Active->Executing_ = false;
		Active->Window_ = nullptr;
		Active->Session_ = nullptr;
	}
	if (Host.Dialog)
		static_cast<TTaskDialog*>(Host.Dialog.Get())->Session_ = nullptr;
	ActiveTask = {};
	Host.Closed();
	if (Last && Last.Get() != Host.Dialog.Get())
		Last.Get()->GetOnClose().Invoke();
}

HRESULT CALLBACK TTaskSession::Notify(HWND W, UINT Message, WPARAM A, LPARAM L, LONG_PTR Data)
{
	auto& S = *reinterpret_cast<TTaskSession*>(Data);
	return static_cast<HRESULT>(S.Host.Callback(
		[&]() -> LRESULT
		{
			if (Message == TDN_NAVIGATED && S.PendingPage)
			{
				S.CurrentPage = std::move(S.PendingPage);
				if (auto* Target = S.CurrentPage->Model.Get())
					S.ActivateTaskPage(*Target, W);
				else
					PostMessageW(W, WM_CLOSE, 0, 0);
				return S_OK;
			}
			auto* Current = S.CurrentPage->Model.Get();
			if (!Current)
				return S_OK;
			auto& D = *Current;
			switch (Message)
			{
				case TDN_DIALOG_CONSTRUCTED:
					SetPropW(W, TaskDialogKey, reinterpret_cast<HANDLE>(1));
					SetTaskDialogThemeWindow(W);
					ApplyTaskDialogTheme(W);
					break;
				case TDN_CREATED:
					S.ActivateTaskPage(D, W);
					break;
				case TDN_BUTTON_CLICKED:
				{
					const auto InvokedPage = S.CurrentPage;
					bool Close = true;
					D.GetOnButtonClicked().Invoke(static_cast<int>(A), Close);
					return Close && InvokedPage == S.CurrentPage && !S.PendingPage ? S_OK : S_FALSE;
				}
				case TDN_RADIO_BUTTON_CLICKED:
					D.Radio_ = static_cast<int>(A);
					D.GetOnRadioButtonClicked().Invoke(D.Radio_);
					break;
				case TDN_HYPERLINK_CLICKED:
					D.GetOnHyperlinkClicked().Invoke(std::wstring(reinterpret_cast<const wchar_t*>(L)));
					break;
				case TDN_EXPANDO_BUTTON_CLICKED:
					D.GetOnExpanded().Invoke(A != 0);
					break;
				case TDN_VERIFICATION_CLICKED:
					D.Verified_ = A != 0;
					D.GetOnVerificationClicked().Invoke(D.Verified_);
					break;
				case TDN_TIMER:
				{
					bool Reset = false;
					D.GetOnTimer().Invoke(static_cast<unsigned>(A), Reset);
					return Reset ? S_FALSE : S_OK;
				}
				case TDN_DESTROYED:
					S.Finish();
					break;
			}
			return S_OK;
		}));
}

bool TDialogAccess::Task(TTaskDialog& D)
{
	TTaskSession Session{ *this };
	auto First = std::make_shared<TTaskPage>(Session, D);
	Session.CurrentPage = First;
	int Button = 0, Selected = 0;
	BOOL Checked = FALSE;
	const auto Result = ShowNativeTaskDialog(First->Config, Button, Selected, Checked);
	if (Window)
		Session.Finish();
	if (FAILED(Result))
		throw std::system_error(Result, std::system_category(), "TaskDialogIndirect");
	if (!Dialog)
		return false;
	D.Result_ = Button;
	D.Radio_ = Selected;
	D.Verified_ = Checked != FALSE;
	if (auto* Final = Session.CurrentPage->Model.Get(); Final && Final != &D)
	{
		Final->Result_ = Button;
		Final->Radio_ = Selected;
		Final->Verified_ = Checked != FALSE;
	}
	return true;
}
