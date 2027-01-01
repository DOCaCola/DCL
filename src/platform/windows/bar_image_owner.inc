namespace Detail
{
	TComponentRef<TImageList> TBarState::BoundImages() const
	{
		const auto* Bar = ToolbarControl();
		return Bar ? Bar->GetImages() : TComponentRef<TImageList>{};
	}

	void TBarState::DetachImages(TImageList& Images)
	{
		auto* Client = ToolbarControl();
		if (!Client || Client->GetImages().GetIdentity() != Images.GetIdentity())
			return;
		TBarAccess::Detach(TBarAccess::State(*Client));
		if (auto* Bar = ToolbarControl())
			Bar->SetImages({});
	}

	struct TBarImageRemap final : TPreparedOwnerImageRemap
	{
		struct TLocalIndex
		{
			TComponentRef<TToolBarButton> Item;
			int After;
		};

		TBarImageStamp Stamp;
		std::vector<TLocalIndex> Locals;

		explicit TBarImageRemap(TToolBar& Bar)
			: Stamp(TBarAccess::State(Bar), Bar)
		{
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void Prepare(TImageRemapContext& Context) override
		{
			auto& Bar = *Stamp.Self.Get();
			const auto Images = Bar.GetImages();
			if (!Context.Contains(Images))
				return;
			for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
			{
				auto& Item = Bar.GetItem(I);
				Locals.push_back({ TComponentRef<TToolBarButton>(Item), Context.Map(Images, Item.GetLocalImageIndex()) });
				if (auto Action = Item.GetAction())
					Context.Claim(*Action.Get(), Images);
			}
		}

		void ValidateAction(TAction& Action, int Before, int After, const TImageRemapContext& Context) const override
		{
			auto& Bar = *Stamp.Self.Get();
			const auto Images = Bar.GetImages();
			if (!Images)
				return;
			for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
				if (Bar.GetItem(I).GetAction().Get() == &Action)
					if (Context.Map(Images, Before) != After)
						throw std::invalid_argument("Toolbars sharing an Action require matching image mappings.");
		}

		void Publish() noexcept override
		{
			for (const auto& Local : Locals)
				TBarAccess::PublishRemapIndex(*Local.Item.Get(), Local.After);
		}
	};

	std::unique_ptr<TPreparedOwnerImageRemap> TBarState::PrepareImageRemap()
	{
		if (auto* Bar = ToolbarControl())
			return std::make_unique<TBarImageRemap>(*Bar);
		return {};
	}
}

namespace Detail
{
	TNativeOwnerImageDelivery TBarState::ObserveImageDelivery(TWinControl& C, HWND H, UINT M, WPARAM W, LPARAM L)
	{
		return TBarAccess::ObserveImageDelivery(C, H, M, W, L);
	}
}
