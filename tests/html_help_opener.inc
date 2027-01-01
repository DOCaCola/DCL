struct THtmlHelpReceipt
{
	static inline THtmlHelpReceipt* Active = nullptr;
	std::vector<std::wstring> Destinations;
	HWND Owner = nullptr;
	bool Fail = false, Valid = true;

	static BOOL WINAPI Open(SHELLEXECUTEINFOW* Info)
	{
		auto& Receipt = *Active;
		Receipt.Valid &= Info->cbSize == sizeof(*Info) && Info->hwnd && Info->lpVerb && std::wstring_view(Info->lpVerb) == L"open" &&
			!Info->lpParameters && !Info->lpDirectory;
		Receipt.Owner = Info->hwnd;
		Receipt.Destinations.emplace_back(Info->lpFile);
		if (!Receipt.Fail)
			return TRUE;
		SetLastError(ERROR_NO_ASSOCIATION);
		return FALSE;
	}

	THtmlHelpReceipt()
	{
		Active = this;
		::Dcl::Detail::THtmlHelpTestAccess::SubstituteOpener(&Open);
	}

	~THtmlHelpReceipt()
	{
		::Dcl::Detail::THtmlHelpTestAccess::SubstituteOpener(nullptr);
		std::printf("HTML_HELP_OPENER substituted=%zu\n", Destinations.size());
		Active = nullptr;
	}
};
