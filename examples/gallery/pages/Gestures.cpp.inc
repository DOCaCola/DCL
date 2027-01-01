class TGesturesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Gestures::Fields FormFields;

	void ConfigureExample() override
	{
		auto& list = Demo<TGestureListView>("List");
		auto manager = TComponentRef<TGestureManager>(Demo<TGestureManager>("Manager"));
		list.GestureManager = manager;
		Demo<TGestureRecorder>("Recorder").GestureManager = manager;
		auto& preview = Demo<TGesturePreview>("Preview");
		preview.GestureProvider = TComponentRef<TGestureListView>(list);
		list.SelectGesture(TGestureManager::StandardGestures().GetValues().front().GestureID);
		auto& studio = Demo<TGestureManager>("StudioManager");
		auto& studioList = Demo<TGestureListView>("StudioList");
		studioList.GestureManager = TComponentRef<TGestureManager>(studio);
		studioList.SelectGesture(studio.CustomGestures.GetValues().front().GestureID);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TGesturePreview>("Preview").Animate = enabled;
		Log(sender, L"OnClick", enabled ? L"Animate preview on" : L"Animate preview off");
	}

	void Handle_Recorded(TComponent& s, const TGestureDefinition& g)
	{
		Demo<TGesturePreview>("Preview").SetGesture(g);
		Log(s, L"OnGestureRecorded", std::format(L"{} points", g.Points.size()));
	}

	void Handle_GetStudioClick(TComponent& sender)
	{
		CopyGestures(sender, Demo<TGestureManager>("StudioManager"), Demo<TGestureManager>("Manager"), Demo<TGestureListView>("List"));
	}

	void Handle_ShareMineClick(TComponent& sender)
	{
		CopyGestures(sender, Demo<TGestureManager>("Manager"), Demo<TGestureManager>("StudioManager"), Demo<TGestureListView>("StudioList"));
	}

protected:
	// ExportGestures writes the custom gestures as portable JSON, which could also go to a file with ExportToFile. ImportGestures merges them
	// by ID: an identical gesture is skipped, and a different gesture with an existing ID or name rejects the whole import.
	void CopyGestures(TComponent& sender, const TGestureManager& source, TGestureManager& target, TGestureListView& targetList)
	{
		const auto before = target.CustomGestures.GetCount();
		try
		{
			target.ImportGestures(source.ExportGestures());
		}
		catch (const std::invalid_argument&)
		{
			Log(sender, L"OnClick", L"Rejected: a gesture with the same ID or name differs");
			return;
		}
		const auto added = target.CustomGestures.GetCount() - before;
		if (added)
			targetList.SelectGesture(target.CustomGestures.GetValues()[before].GestureID);
		Log(sender, L"OnClick", std::format(L"{} added, {} already present", added, source.CustomGestures.GetCount() - added));
	}
};
