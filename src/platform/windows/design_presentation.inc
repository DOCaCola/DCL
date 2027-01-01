namespace Detail
{
	struct TDesignPresentation
	{
		std::shared_ptr<TDesignAttachment> State;
		std::shared_ptr<TPreparedNativeFontViews> Fonts;
		std::shared_ptr<TPreparedNativeContent> Content;

		struct TLayoutEntry
		{
			TComponentRef<TWinControl> Source;
			std::shared_ptr<TLayoutWorkspace> Work;
			std::shared_ptr<TResizeStorage> Sizes;
		};

		TNativePresentationBuckets Views;
		std::vector<TLayoutEntry> Layouts = std::vector<TLayoutEntry>(0);
	};

	std::shared_ptr<TDesignPresentation> PrepareDesignPresentation(const std::shared_ptr<TDesignAttachment>& State)
	{
		bool Work = false;
		for (const auto& Ref : State->Controls)
			if (auto* C = Ref.Get())
			{
				if (TDesignAccess::HasNativePresentationWork(*C) || TLayoutAccess::Eligible(*C))
					Work = true;
			}
		if (!Work)
			return {};
		auto Result = std::make_shared<TDesignPresentation>();
		Result->State = State;
		TLayoutAccess::ReserveDesignQueue(*State->Root.Get(), State->Controls.size());
		for (const auto& Ref : State->Controls)
		{
			auto* C = Ref.Get();
			if (!C)
				throw std::logic_error("Design presentation source is unavailable.");
			if (auto View = TDesignAccess::PrepareNativePresentation(*C, *State->Surface.Get()->GetWindowDpi()))
			{
				AddNativePresentation(Result->Views, std::move(View));
			}
			Result->Layouts.push_back({ Ref, TLayoutAccess::PrepareDesignLayout(*C), TLayoutAccess::PrepareDesignSizes(*C) });
		}
		Result->Fonts = TNativeFontAccess::PrepareViews(State->Controls, *State->Surface.Get()->GetWindowDpi());
		Result->Content =
			TNativeContentAccess::PrepareViews(State->Controls, *State->Surface.Get()->GetWindowDpi(), *State->Shell.Get(), Result->Fonts);
		for (const auto& Phase : Result->Views)
			for (const auto& View : Phase)
				if (!View->IsCurrent())
					throw std::logic_error("Design presentation source changed during preparation.");
		return Result;
	}

	void InstallDesignPresentation(const std::shared_ptr<TDesignPresentation>& P) noexcept
	{
		if (!P)
			return;
		P->State->PreparedFonts = P->Fonts;
		P->State->PreparedContent = P->Content;
		for (const auto& Phase : P->Views)
			for (const auto& View : Phase)
				View->Publish();
		for (const auto& E : P->Layouts)
		{
			TLayoutAccess::Carry(*E.Source.Get(), E.Work);
			TLayoutAccess::CarrySizes(*E.Source.Get(), E.Sizes);
		}
	}
}
