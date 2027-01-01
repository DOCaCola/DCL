class TDockingPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Docking::Fields FormFields;

	void ConfigureExample() override
	{
		auto& site = Demo<TPanel>("Site");
		site.GetOnGetSiteInfo().BindRuntime(*this,
			[this](TComponent&, TDockSiteInfo& info)
			{
				info.CanDock = std::ranges::any_of(panes,
					[&](const char* name)
					{
						return &info.Client == &Demo<TPanel>(name);
					});
			});
		site.GetOnDockDrop().BindRuntime(*this,
			[this](TComponent& sender, TDragObject& drag)
			{
				Log(sender, L"OnDockDrop", drag.Source.GetCaption());
			});
		site.GetOnUnDock().BindRuntime(*this,
			[this](TComponent& sender, TUnDockArgs& args)
			{
				Log(sender, L"OnUnDock", args.Client.GetCaption());
			});
	}

	void EnterPage() override
	{
		if (!Demo<TPanel>("Site.Layers").GetHostDockSite())
			Arrange(false);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Arrange(enabled);
		Log(sender, L"OnClick", enabled ? L"Tab the panes on" : L"Tab the panes off");
	}

	void Handle_RestorePanesClick(TComponent& s)
	{
		Control<TCheckBox>("Views.Example.Options.Option").Checked = false;
		Arrange(false);
		Log(s, L"OnClick", L"Panes restored");
	}

protected:
	static constexpr std::array panes{ "Site.Layers", "Site.Swatches", "Site.Notes" };
	bool tabbed = false;

	void Arrange(bool together)
	{
		auto& site = Demo<TPanel>("Site");
		auto& layers = Demo<TPanel>("Site.Layers");
		auto& swatches = Demo<TPanel>("Site.Swatches");
		auto& notes = Demo<TPanel>("Site.Notes");
		for (auto* pane : { &layers, &swatches, &notes })
			pane->Visible = true;
		const bool docked = together
			? layers.ManualDock(site, TAlign::Left) && swatches.ManualDock(site, TAlign::Client, &layers) &&
				notes.ManualDock(site, TAlign::Client, &layers)
			: layers.ManualDock(site, TAlign::Left) && swatches.ManualDock(site, TAlign::Right) && notes.ManualDock(site, TAlign::Bottom, &swatches);
		if (!docked)
			throw std::logic_error("Could not dock the layout tools");
		tabbed = together;
	}
};
