namespace Detail
{
	struct TBarImageStamp
	{
		struct TItem
		{
			TComponentRef<TToolBarButton> Self;
			int Local, Effective;
		};

		std::shared_ptr<TBarState> State;
		TComponentRef<TToolBar> Self;
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageProjection> Lease;
		std::uint64_t Generation;
		std::uint64_t ImageVersion;
		std::optional<TDpi> Dpi;
		std::vector<TItem> Items;

		TBarImageStamp(std::shared_ptr<TBarState> S, TToolBar& C)
			: State(std::move(S))
			, Self(C)
			, Images(C.GetImages())
			, Lease(State->ImageLease)
			, Generation(State->Generation)
			, ImageVersion(Images ? ImageRevision(*Images.Get()) : 0)
			, Dpi(C.GetWindowDpi())
		{
			for (std::size_t I = 0; I < C.GetItemCount(); ++I)
			{
				auto& Item = C.GetItem(I);
				Items.push_back({ TComponentRef<TToolBarButton>(Item), Item.GetLocalImageIndex(), Item.GetImageIndex() });
			}
		}

		bool Current() const
		{
			auto* C = Self.Get();
			if (!C || State->Self.Get() != C || State->Generation != Generation || State->ImageLease != Lease ||
				C->GetImages().Get() != Images.Get() || C->GetWindowDpi() != Dpi || (Images && ImageRevision(*Images.Get()) != ImageVersion) ||
				C->GetItemCount() != Items.size())
				return false;
			for (std::size_t I = 0; I < Items.size(); ++I)
			{
				const auto& Item = C->GetItem(I);
				if (&Item != Items[I].Self.Get() || Item.GetLocalImageIndex() != Items[I].Local || Item.GetImageIndex() != Items[I].Effective)
					return false;
			}
			return true;
		}
	};
}
