namespace Detail
{
	struct TImageAccess::TNotifications
	{
		struct TRoot
		{
			TComponentRef<TForm> Source;
			std::uint64_t NativeGeneration, Presentation;
		};

		struct TEntry
		{
			TResizeReceipt Basis;
			TComponentRef<TForm> Root;
			std::optional<TDpi> Dpi;
		};

		std::vector<TRoot> Roots;
		std::vector<TEntry> Entries;
		std::shared_ptr<TNativeSession> Session;

		explicit TNotifications(std::span<const TComponentRef<TWinControl>> Sources)
		{
			for (const auto& Source : Sources)
				if (auto* C = Source.Get(); C && C->Handle_)
				{
					auto* Root = TFormAccess::DpiRoot(*C);
					if (!Root)
						throw std::logic_error("An image consumer requires a physical form.");
					if (std::none_of(Roots.begin(), Roots.end(),
							[&](const auto& R)
							{
								return R.Source.Get() == Root;
							}))
					{
						if (Roots.empty())
							Session = Root->Session_;
						if (!Root->Presentation_->Transition && Root->Presentation_->Generation == UINT64_MAX)
							throw std::overflow_error("Presentation generation exhausted.");
						Roots.push_back({ TComponentRef<TForm>(*Root), Root->NativeGeneration_, Root->Presentation_->Generation });
					}
					if (std::none_of(Entries.begin(), Entries.end(),
							[&](const auto& E)
							{
								return E.Basis.Control.Get() == C;
							}))
						Entries.push_back({ TLayoutAccess::Basis(*C), TComponentRef<TForm>(*Root), C->GetWindowDpi() });
				}
		}

		bool RootCurrent(const TRoot& R) const
		{
			return R.Source && R.Source.Get()->NativeGeneration_ == R.NativeGeneration && R.Source.Get()->Presentation_->Generation == R.Presentation;
		}

		bool IsCurrent() const
		{
			for (const auto& R : Roots)
				if (!RootCurrent(R))
					return false;
			for (const auto& E : Entries)
				if (!TLayoutAccess::Current(E.Basis) || E.Basis.Control.Get()->GetWindowDpi() != E.Dpi)
					return false;
			return true;
		}

		void Complete()
		{
			if (Roots.empty())
				return;
			if (std::none_of(Roots.begin(), Roots.end(),
					[&](const auto& R)
					{
						return RootCurrent(R);
					}))
				return;
			TLayoutAccess::Drain(*Session);
			for (auto& R : Roots)
			{
				if (!RootCurrent(R))
					continue;
				const auto Generation = TFormAccess::AdvancePresentation(*R.Source.Get(), TPresentationChangeFlags::Images);
				if (!Generation)
					continue;
				R.Presentation = *Generation;
				for (const auto& E : Entries)
					if (E.Root.Get() == R.Source.Get())
					{
						if (!RootCurrent(R) || !TLayoutAccess::Current(E.Basis) || E.Basis.Control.Get()->GetWindowDpi() != E.Dpi)
							break;
						const TPresentationChange Change{ TPresentationChangeFlags::Images, *E.Dpi, *Generation };
						ApplicationCallback(
							[&]
							{
								E.Basis.Control.Get()->PresentationChanged(Change);
							});
					}
			}
		}
	};

	std::shared_ptr<TImageAccess::TNotifications> TImageAccess::PrepareNotifications(std::span<const TComponentRef<TWinControl>> Sources)
	{
		if (Sources.empty())
			return {};
		return std::make_shared<TNotifications>(Sources);
	}

	bool TImageAccess::NotificationsCurrent(const std::shared_ptr<TNotifications>& P)
	{
		return !P || P->IsCurrent();
	}

	void TImageAccess::CompleteNotifications(const std::shared_ptr<TNotifications>& P)
	{
		if (!P)
			return;
		try
		{
			P->Complete();
		}
		catch (...)
		{
			for (const auto& R : P->Roots)
				if (R.Source && R.Source.Get()->NativeGeneration_ == R.NativeGeneration)
					TDeferredAccess::Retire(*R.Source.Get(), TDeferredFailureSource::ControlViews);
			throw;
		}
	}
}
