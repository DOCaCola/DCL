template<class C>
struct Detail::TGridImages final : Detail::TImageSubscriber
{
	TComponentRef<TImageList> List;

	explicit TGridImages(C& Grid)
		: TImageSubscriber(Grid)
	{
	}

	void DetachImages(TImageList& Source) override
	{
		if (List.GetIdentity() == Source.GetIdentity())
			static_cast<C*>(Self.Get())->SetImages({});
	}

	static void Refresh(C& Grid)
	{
		Grid.ImagesChanged();
	}

	struct TWrite : Detail::TBoundImagesWrite<C, Refresh>
	{
		TWrite(C& Grid, TComponentRef<TImageList> Source)
			: Detail::TBoundImagesWrite<C, Refresh>(Grid, Grid.Images_->List, Source, std::weak_ptr<Detail::TImageSubscriber>(Grid.Images_))
		{
		}
	};

	static void Set(C& Grid, TComponentRef<TImageList> Images)
	{
		if (!Grid.Images_)
			Grid.Images_ = std::make_shared<TGridImages>(Grid);
		TWrite Write(Grid, Images);
		Write.Publish();
		Write.Complete();
	}

	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& G = Detail::DescriptorReceiver<C>(O);
		if (!G.Images_)
			G.Images_ = std::make_shared<TGridImages>(G);
		return std::make_unique<TWrite>(G, Detail::ButtonImageSource(V.front()));
	}

	static std::shared_ptr<Detail::TPreparedImageClient> PrepareChange(C& Owner, Detail::TImageSourceChange& Change)
	{
		if (!Change.Data(Owner.GetImages()))
			return {};

		// The image slot participates in text layout and wrapped row heights.
		struct TRefresh final : Detail::TPreparedImageClient
		{
			TComponentRef<C> Grid;
			TComponentRef<TImageList> Source;

			explicit TRefresh(C& G)
				: Grid(G)
				, Source(G.GetImages())
			{
			}

			Detail::TImageClientPhase Phase() const noexcept override
			{
				return Detail::TImageClientPhase::Lists;
			}

			bool IsCurrent() const override
			{
				return Grid && Grid.Get()->GetImages().Get() == Source.Get();
			}

			void PrepareNative() override
			{
			}

			void Publish() noexcept override
			{
			}

			void Complete() override
			{
				if (Grid)
					Refresh(*Grid.Get());
			}
		};

		return std::make_shared<TRefresh>(Owner);
	}
};

TComponentRef<TImageList> TDataGrid::GetImages() const
{
	GetContext().CheckThread();
	return Images_ ? Images_->List : TComponentRef<TImageList>{};
}

void TDataGrid::SetImages(TComponentRef<TImageList> Images)
{
	CheckMutable();
	if (GetImages().GetIdentity() != Images.GetIdentity())
		TGridImages::Set(*this, Images);
}

std::shared_ptr<Detail::TPreparedImageClient> TDataGrid::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return TGridImages::PrepareChange(*this, Change);
}

TPropertyDescriptor TDataGrid::ImagesProperty()
{
	return Detail::BoundImagesProperty<TDataGrid, &TGridImages::Prepare>();
}

TComponentRef<TImageList> TPropertyGrid::GetImages() const
{
	GetContext().CheckThread();
	return Images_ ? Images_->List : TComponentRef<TImageList>{};
}

void TPropertyGrid::SetImages(TComponentRef<TImageList> Images)
{
	CheckMutable();
	if (GetImages().GetIdentity() != Images.GetIdentity())
		TGridImages::Set(*this, Images);
}

std::shared_ptr<Detail::TPreparedImageClient> TPropertyGrid::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return TGridImages::PrepareChange(*this, Change);
}
