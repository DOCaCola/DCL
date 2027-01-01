class TScrollBoxesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_ScrollBoxes::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TScrollBox>("Checklist").BorderStyle = enabled ? TBorderStyle::None : TBorderStyle::Single;
		Log(sender, L"OnClick", enabled ? L"Border removed" : L"Border restored");
	}

	void Handle_StepClick(TComponent& sender)
	{
		auto& check = static_cast<TCheckBox&>(sender);
		Log(sender, L"OnClick", check.GetCaption());
	}

	void Handle_JumpClick(TComponent& sender)
	{
		Demo<TScrollBox>("Checklist").ScrollInView(Demo<TCheckBox>("Checklist.Step7"));
		Log(sender, L"OnClick", L"Publish step revealed");
	}

	// OnMouseWheel runs before the box scrolls. Setting handled to true keeps the box where it is.
	void Handle_ChecklistMouseWheel(TComponent& sender, const TMouseWheelArgs& wheel, bool& handled)
	{
		handled = Control<TCheckBox>("Views.Example.Options.HandleWheel").Checked;
		Log(sender, L"OnMouseWheel", std::format(L"Delta {}, {}", wheel.Delta, handled ? L"handled without scrolling" : L"the box scrolls"));
	}

	void Handle_HandleWheelClick(TComponent& sender)
	{
		const bool handled = static_cast<TCheckBox&>(sender).Checked;
		Log(sender, L"OnClick", handled ? L"The page handles the wheel" : L"The wheel scrolls the box");
	}

	// With Tracking on, the box scrolls while the scroll bar thumb is dragged. Off, it scrolls once the thumb is released.
	void Handle_TrackingClick(TComponent& sender)
	{
		auto& box = Demo<TScrollBox>("Checklist");
		auto bar = box.VertScrollBar;
		bar.Tracking = static_cast<TCheckBox&>(sender).Checked;
		box.VertScrollBar = bar;
		Log(sender, L"OnClick", bar.Tracking ? L"The steps move while the thumb is dragged" : L"The steps move when the thumb is released");
	}

	// OnContextPopup runs on the step or the box that was clicked, before the box's step menu opens. A request from the keyboard has no
	// pointer position.
	void Handle_StepContextPopup(TComponent& sender, const TContextPopupArgs& request, bool&)
	{
		Log(sender, L"OnContextPopup",
			request.Keyboard ? std::wstring(L"Requested from the keyboard")
							 : std::format(L"Requested by the pointer at {}, {}", request.ClientPosition.X, request.ClientPosition.Y));
	}

	// OnResize reports each change of the client area: the anchored box follows the window, and removing the frame enlarges the area inside it.
	void Handle_ChecklistResize(TComponent& sender)
	{
		RECT client{};
		GetClientRect(static_cast<TScrollBox&>(sender).GetHandle(), &client);
		Log(sender, L"OnResize", std::format(L"Client area {} \u00d7 {} pixels", client.right, client.bottom));
	}

	void Handle_CheckAllClick(TComponent& sender)
	{
		MarkSteps(true);
		Log(sender, L"OnClick", L"Every step checked");
	}

	void Handle_ClearAllClick(TComponent& sender)
	{
		MarkSteps(false);
		Log(sender, L"OnClick", L"Every step cleared");
	}

protected:
	static constexpr int StepCount = 8;

	void MarkSteps(bool done)
	{
		for (int step = 0; step < StepCount; ++step)
			Demo<TCheckBox>(std::format("Checklist.Step{}", step)).Checked = done;
	}
};
