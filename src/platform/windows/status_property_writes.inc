namespace Detail
{
	struct TBarAccess::TStatusWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TStatusBar> Target;
		TStatusBarPanelCollection Panels;
		TPreparedStatusChange Plan;
		std::uint64_t Revision;

		TStatusWrite(TStatusBar& C, const TStatusBarPanelCollection& V)
			: Target(C)
			, Panels(V)
			, Plan(PrepareStatusChange(C, Panels))
			, Revision(Plan.State->StatusRevision)
		{
		}

		bool IsCurrent() const override
		{
			return Target && Plan.Current();
		}

		void Publish() noexcept override
		{
			PublishStatusValue(*Target.Get(), Panels, Plan);
		}

		void Complete() override
		{
			CompleteStatusChange(*Target.Get(), Plan);
			if (!Target || Plan.State->StatusRevision != Revision + 1)
				throw std::logic_error("Prepared status panels publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareStatusWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TStatusWrite>(DescriptorReceiver<TStatusBar>(C), std::get<TStatusBarPanelCollection>(V[0]));
	}
}
