class TNativeMenusPageCheck final : public TNativeMenusPage
{
public:
	using TNativeMenusPage::TNativeMenusPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TMenuItem>("Layouts.Compact").GetChecked();
	}

	void VerifyExample() override
	{
		auto& layouts = Demo<TContextMenu>("Layouts");
		if (Demo<TLabel>("Mode").ContextMenu.Get() != &layouts || layouts.Images.Get() != &Demo<TImageList>("Icons"))
			throw std::logic_error("The reading layout label has no imaged context menu");
		Demo<TAction>("Commands.PrintProof").Execute();
		if (Demo<TLabel>("Result").Caption != L"Proof sent to the printer.")
			throw std::logic_error("The page command did not run");
		auto window = BuildWindow();
		window->Realize();
		const auto root = GetMenu(window->GetHandle());
		const auto popup = GetSubMenu(root, 0);
		if (!popup || GetMenuDefaultItem(popup, TRUE, 0) != 1)
			throw std::logic_error("Missing default layout command");
		MENUITEMINFOW info{ sizeof(info) };
		info.fMask = MIIM_BITMAP;
		if (!GetMenuItemInfoW(popup, 0, TRUE, &info) || !info.hbmpItem)
			throw std::logic_error("Layout command has no menu image");
		auto& help = static_cast<TStatusBar&>(*window->FindComponent("Help"));
		auto& zoom = static_cast<TTrackBar&>(*window->FindComponent("Zoom"));
		const auto cell = help.GetPanelRect(1).value();
		const auto slider = zoom.GetNativeBounds().value();
		if (!IsWindowVisible(zoom.GetHandle()) || slider.Left < cell.Left || slider.Left + slider.Width > cell.Left + cell.Width)
			throw std::logic_error("Zoom slider is not inside its status bar panel");
		SendMessageW(zoom.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		if (help.GetPanel(2).Text != L"110%")
			throw std::logic_error("Zoom slider did not update the status bar");
	}
};
