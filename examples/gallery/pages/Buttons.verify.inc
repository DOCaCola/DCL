class TButtonsPageCheck final : public TButtonsPage
{
public:
	using TButtonsPage::TButtonsPage;

protected:
	bool OptionApplied() override
	{
		return !Control<TPanel>("Views.Example.Demo").Enabled;
	}

	void VerifyExample() override
	{
		auto& exportButton = Demo<TButton>("Export");
		if (exportButton.Style != TButtonStyle::SplitButton || exportButton.GetDropDownMenu().Get() != &Demo<TContextMenu>("ExportFormats"))
			throw std::logic_error("Export is not a split button with the format menu");
		SendMessageW(exportButton.GetHandle(), BM_CLICK, 0, 0);
		if (Demo<TLabel>("Result").GetCaption() != L"Exported as PDF document")
			throw std::logic_error("Export button did not run its click");
		VerifyCommandLink();
	}

	// The portal button is a native command link with its note. Clicking it publishes, and the option adds the shield.
	void VerifyCommandLink()
	{
		auto& portal = Demo<TButton>("Portal");
		const auto link = portal.GetHandle();
		wchar_t note[80]{};
		DWORD capacity = static_cast<DWORD>(std::size(note));
		if ((GetWindowLongPtrW(link, GWL_STYLE) & BS_TYPEMASK) != BS_COMMANDLINK ||
			!SendMessageW(link, BCM_GETNOTE, reinterpret_cast<WPARAM>(&capacity), reinterpret_cast<LPARAM>(note)) ||
			std::wstring_view(note) != portal.CommandLinkHint)
			throw std::logic_error("The portal button is not a command link with its note");
		SendMessageW(link, BM_CLICK, 0, 0);
		if (Demo<TLabel>("Result").GetCaption() != L"Published to the press portal")
			throw std::logic_error("The command link did not run its click");
		const auto option = Control<TCheckBox>("Views.Example.Options.Elevate").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		if (!portal.ElevationRequired || !Demo<TButton>("Publish").ElevationRequired || LoggedDetails != L"Publishing shows the shield")
			throw std::logic_error("Require administrator rights did not add the shield");
		SendMessageW(option, BM_CLICK, 0, 0);
		if (portal.ElevationRequired || Demo<TButton>("Publish").ElevationRequired)
			throw std::logic_error("The shield stayed after the option was cleared");
	}
};
