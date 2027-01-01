class TTrayPageCheck final : public TTrayPage
{
public:
	using TTrayPage::TTrayPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTrayIcon>("Icon").BalloonFlags == TBalloonFlags::Warning;
	}

	// The check runs on a private desktop. Explorer on Windows Server refuses icons whose window belongs to another desktop, so the
	// check accepts the requests itself.
	struct TAcceptedIcons
	{
		TAcceptedIcons()
		{
			Dcl::Detail::TTrayIconTestAccess::SetShellCalls(
				[](DWORD, PNOTIFYICONDATAW) -> BOOL
				{
					return TRUE;
				},
				nullptr);
		}

		~TAcceptedIcons()
		{
			Dcl::Detail::TTrayIconTestAccess::SetShellCalls(nullptr, nullptr);
		}
	};

	// The icon is shown briefly for the upload: each animation step raises OnAnimate, and the last one stops the animation.
	void VerifyExample() override
	{
		const TAcceptedIcons accepted;
		auto& icon = Demo<TTrayIcon>("Icon");
		const auto toggle = Demo<TButton>("Toggle").GetHandle();
		const auto upload = Demo<TButton>("Upload").GetHandle();
		if (IsWindowEnabled(upload))
			throw std::logic_error("Upload proofs is available without a tray icon");
		SendMessageW(toggle, BM_CLICK, 0, 0);
		SendMessageW(upload, BM_CLICK, 0, 0);
		const bool animating = icon.Animate && !IsWindowEnabled(upload);
		const auto finished = std::format(L"{} proofs uploaded", ProofCount);
		const auto deadline = GetTickCount64() + 10000;
		while (LoggedDetails != finished && GetTickCount64() < deadline)
		{
			MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
			TApplication(GetContext()).ProcessMessages();
		}
		const bool stopped = !icon.Animate && icon.IconIndex == 0 && IsWindowEnabled(upload);
		SendMessageW(toggle, BM_CLICK, 0, 0);
		if (!animating || LoggedDetails != L"Tray icon hidden" || icon.Visible)
			throw std::logic_error("The upload did not animate the tray icon");
		if (!stopped)
			throw std::logic_error("OnAnimate did not finish the upload");
	}
};
