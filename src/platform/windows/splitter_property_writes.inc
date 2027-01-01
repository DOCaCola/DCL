namespace Detail
{
	struct TSplitterAccess::TPaneWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TSplitter> Target;
		TComponentRef<TControl> Edge, Client;
		TLayoutAccess::TWriteGuard Layout;
		std::optional<TLayoutAccess::TWriteGuard> EdgeLayout, ClientLayout;
		std::uint64_t Revision, Generation;
		bool Active;
		int Proposed;

		TPaneWrite(TSplitter& C, TComponentRef<TControl> E, TComponentRef<TControl> R)
			: Target(C)
			, Edge(E)
			, Client(R)
			, Layout(C)
			, Revision(C.Split_->BindingRevision)
			, Generation(C.Widget_->Generation)
			, Active(C.Split_->Active)
			, Proposed(C.Split_->Proposed)
		{
			ValidatePanes(C, Edge, Client);
			if (Edge)
				EdgeLayout.emplace(*Edge.Get());
			if (Client)
				ClientLayout.emplace(*Client.Get());
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			return C && Layout.Current() && (!EdgeLayout || EdgeLayout->Current()) && (!ClientLayout || ClientLayout->Current()) &&
				C->Split_->BindingRevision == Revision && C->Widget_->Generation == Generation && C->Split_->Active == Active &&
				C->Split_->Proposed == Proposed;
		}

		void Publish() noexcept override
		{
			PublishPanes(*Target.Get(), Edge, Client);
		}

		void Complete() override
		{
			CompletePanes(*Target.Get());
			if (!Target || Target.Get()->Split_->BindingRevision != Revision + 1)
				throw std::logic_error("Prepared splitter binding was superseded.");
		}
	};

	template<bool Edge>
	std::unique_ptr<TPreparedPropertyWrite> TSplitterAccess::PreparePane(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Pane = Ref.Get();
		if (Ref.GetIdentity() && !Pane)
			throw std::invalid_argument("Splitter pane requires a live Control.");
		const auto Value = Pane ? TComponentRef<TControl>(DescriptorReceiver<TControl>(*Pane)) : TComponentRef<TControl>{};
		auto& Split = DescriptorReceiver<TSplitter>(C);
		return std::make_unique<TPaneWrite>(Split, Edge ? Value : Split.GetEdgePane(), Edge ? Split.GetClientPane() : Value);
	}
}
