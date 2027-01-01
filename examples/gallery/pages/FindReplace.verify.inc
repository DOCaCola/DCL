class TFindReplacePageCheck final : public TFindReplacePage
{
public:
	using TFindReplacePage::TFindReplacePage;

protected:
	bool OptionApplied() override
	{
		return Demo<TRichEdit>("Proof").ReadOnly;
	}

	// Clicks the web address in the proof as a user does, with the link detection on and then off.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& proof = Demo<TRichEdit>("Proof");
		const auto edit = proof.GetHandle();
		constexpr std::wstring_view address = L"https://proofs.example.org/harbour-notes/issue-12";
		const long start = proof.FindText(address, 0, LONG_MAX);
		expect(start > 0 && SendMessageW(edit, EM_GETAUTOURLDETECT, 0, 0) != 0, "The proof does not detect its web address");
		const auto click = [edit, start]
		{
			POINTL point{};
			SendMessageW(edit, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&point), start + 5);
			const auto position = MAKELPARAM(point.x + 2, point.y + 4);
			SendMessageW(edit, WM_LBUTTONDOWN, MK_LBUTTON, position);
			SendMessageW(edit, WM_LBUTTONUP, 0, position);
		};
		click();
		const auto details = std::format(L"{} (characters {} to {})", address, start, start + address.size());
		expect(LoggedDetails == details && Demo<TLabel>("Footer.Result").Caption == L"Link clicked: " + details,
			"Clicking the web address did not report the link and its range");
		const auto option = Control<TCheckBox>("Views.Example.Options.DetectLinks").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		click();
		expect(SendMessageW(edit, EM_GETAUTOURLDETECT, 0, 0) == 0 && LoggedDetails == L"Web addresses stay plain text",
			"With link detection off, the web address still reported a click");
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(SendMessageW(edit, EM_GETAUTOURLDETECT, 0, 0) != 0, "Link detection did not return");
	}
};
