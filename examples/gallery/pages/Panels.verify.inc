class TPanelsPageCheck final : public TPanelsPage
{
public:
	using TPanelsPage::TPanelsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TSplitter>("Workspace.Divider").ResizeStyle == TResizeStyle::Update;
	}

	// Clicks the masthead placement radios and checks where the caption is painted: the ink between the caption and
	// the panel edges must be smaller on the chosen side. Ends at the stored Center and Middle placement.
	void VerifyExample() override
	{
		auto& masthead = Demo<TPanel>("Workspace.Masthead");
		const auto click = [this](const char* name)
		{
			SendMessageW(Control<TRadioButton>(name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto margins = [&masthead]
		{
			return InkMargins(masthead.GetHandle());
		};
		click("Views.Example.Options.MastheadHorizontal.MastheadLeft");
		auto ink = margins();
		if (masthead.Alignment != TTextAlignment::Left || ink.left >= ink.right || LoggedDetails != L"Masthead caption Left")
			throw std::logic_error("The Left option did not paint the masthead caption at the left");
		click("Views.Example.Options.MastheadHorizontal.MastheadRight");
		ink = margins();
		if (masthead.Alignment != TTextAlignment::Right || ink.right >= ink.left)
			throw std::logic_error("The Right option did not paint the masthead caption at the right");
		click("Views.Example.Options.MastheadVertical.MastheadTop");
		ink = margins();
		if (masthead.VerticalAlignment != TTextLayout::Top || ink.top >= ink.bottom || LoggedDetails != L"Masthead caption Top")
			throw std::logic_error("The Top option did not paint the masthead caption at the top");
		click("Views.Example.Options.MastheadVertical.MastheadBottom");
		ink = margins();
		if (masthead.VerticalAlignment != TTextLayout::Bottom || ink.bottom >= ink.top)
			throw std::logic_error("The Bottom option did not paint the masthead caption at the bottom");
		click("Views.Example.Options.MastheadHorizontal.MastheadCenter");
		click("Views.Example.Options.MastheadVertical.MastheadMiddle");
		ink = margins();
		if (std::abs(ink.left - ink.right) * 4 > ink.left + ink.right || std::abs(ink.top - ink.bottom) * 4 > ink.top + ink.bottom)
			throw std::logic_error("Center and Middle did not center the masthead caption");
	}

private:
	// Prints the panel and returns the distance from each edge to the first pixel that differs from the panel color.
	static RECT InkMargins(HWND panel)
	{
		RECT client{};
		GetClientRect(panel, &client);
		BITMAPINFO info{};
		info.bmiHeader = { sizeof(BITMAPINFOHEADER), client.right, -client.bottom, 1, 32, BI_RGB };
		void* bits = nullptr;
		const auto bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
		const auto memory = CreateCompatibleDC(nullptr);
		const auto old = SelectObject(memory, bitmap);
		PrintWindow(panel, memory, PW_CLIENTONLY);
		GdiFlush();
		const auto pixels = static_cast<const DWORD*>(bits);
		const auto background = pixels[0];
		RECT ink{ client.right, client.bottom, 0, 0 };
		for (int y = 0; y < client.bottom; ++y)
		{
			for (int x = 0; x < client.right; ++x)
			{
				if (pixels[y * client.right + x] != background)
				{
					ink.left = std::min<LONG>(ink.left, x);
					ink.top = std::min<LONG>(ink.top, y);
					ink.right = std::max<LONG>(ink.right, x + 1);
					ink.bottom = std::max<LONG>(ink.bottom, y + 1);
				}
			}
		}
		SelectObject(memory, old);
		DeleteDC(memory);
		DeleteObject(bitmap);
		if (ink.right == 0)
			throw std::logic_error("The masthead shows no caption");
		return { ink.left, ink.top, client.right - ink.right, client.bottom - ink.bottom };
	}
};
