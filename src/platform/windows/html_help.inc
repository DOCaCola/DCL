namespace Detail
{
	thread_local decltype(&ShellExecuteExW) HelpOpener = ShellExecuteExW;

	void THtmlHelpTestAccess::SubstituteOpener(decltype(&ShellExecuteExW) Opener) noexcept
	{
		HelpOpener = Opener ? Opener : ShellExecuteExW;
	}

	std::shared_ptr<TFormEndpoint> ActiveHelpEndpoint(const TNativeSession& Session)
	{
		if (!Session.ApplicationEvents.Depth || Session.Stopped || Session.Error)
			return {};
		const auto Modal = Session.Modals.empty() ? nullptr : Session.Modals.back();
		if (Modal && (Modal->Result || !Modal->Dialog))
			return {};
		const auto Active = GetActiveWindow();
		std::shared_ptr<TFormEndpoint> Loop;
		for (const auto& Weak : Session.Forms)
		{
			auto Endpoint = Weak.lock();
			if (!Endpoint || !Endpoint->Window)
				continue;
			auto* Form = Endpoint->Self.Get();
			if (!Form || !Form->IsApplicationReady() || !TFormAccess::Eligible(*Form))
				continue;
			if (Endpoint->Window == Active)
				return Endpoint;
			if (Modal ? Modal->Dialog == Endpoint : Form->GetIdentity() == Session.RunningId)
				Loop = std::move(Endpoint);
		}
		return Loop;
	}

	struct THtmlHelpRequest
	{
		static bool Dispatch(std::shared_ptr<TNativeSession> Session, const std::wstring& Keyword, const TForm* Recipient = nullptr);
	};

	bool THtmlHelpRequest::Dispatch(std::shared_ptr<TNativeSession> Session, const std::wstring& Keyword, const TForm* Recipient)
	{
		auto Endpoint = ActiveHelpEndpoint(*Session);
		if (!Endpoint || (Recipient && Endpoint->Self.Get() != Recipient))
			return false;
		const auto Generation = Endpoint->Generation;
		const auto Current = [&]
		{
			return Endpoint->Generation == Generation && ActiveHelpEndpoint(*Session) == Endpoint;
		};
		if (Session->ApplicationEvents.Offer(&TApplicationEvents::GetOnHelp, Keyword, Current))
			return true;
		if (!Current())
			return false;
		const auto* Settings = FindApplicationProperties(*Endpoint->Self.Get());
		if (!Settings || !Settings->IsApplicationReady())
			return false;
		auto* Database = Settings->GetHelpDatabase().Get();
		return Database && Database->IsApplicationReady() && Database->OpenTopic(Endpoint->Window, Keyword);
	}
} // namespace Detail

bool THTMLHelpDatabase::OpenTopic(HWND OwnerWindow, std::wstring_view Keyword) const
{
	const auto* Browser = Viewer_.Get();
	if (!Browser || !Browser->IsApplicationReady() || BaseURL_.empty())
		return false;
	std::wstring_view Topic = L"index";
	if (!Keyword.empty())
	{
		const auto Prefix = GetKeywordPrefix();
		if (!Keyword.starts_with(Prefix))
			return false;
		Topic = Keyword.substr(Prefix.size());
		if (Topic.empty() ||
			!std::all_of(Topic.begin(), Topic.end(),
				[](wchar_t C)
				{
					return Detail::IsHelpLetter(C) || (C >= L'0' && C <= L'9') || C == L'-' || C == L'_';
				}))
			return false;
	}
	std::wstring Destination(BaseURL_);
	const bool Https = Detail::IsHttpsHelpBase(Destination);
	if (!Https)
		std::replace(Destination.begin(), Destination.end(), L'/', L'\\');
	const auto Separator = Https ? L'/' : L'\\';
	if (Destination.back() != Separator)
		Destination += Separator;
	Destination.append(Topic).append(L".html");
	Browser->Open(OwnerWindow, Destination);
	return true;
}

void THTMLBrowserHelpViewer::Open(HWND OwnerWindow, const std::wstring& Destination) const
{
	SHELLEXECUTEINFOW OpenInfo{ sizeof(SHELLEXECUTEINFOW) };
	OpenInfo.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
	OpenInfo.hwnd = OwnerWindow;
	OpenInfo.lpVerb = L"open";
	OpenInfo.lpFile = Destination.c_str();
	OpenInfo.nShow = SW_SHOWNORMAL;
	if (!Detail::HelpOpener(&OpenInfo))
		NativeError("ShellExecuteExW HTML help");
}

bool TApplication::RequestHelp(std::wstring_view Keyword)
{
	Context_.CheckThread();
	return Detail::THtmlHelpRequest::Dispatch(Session_, std::wstring(Keyword));
}
