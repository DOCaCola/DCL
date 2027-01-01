namespace Detail
{
	template<class C, auto Refresh>
	struct TBoundImagesWrite : TPreparedPropertyWrite
	{
		TPropertyReceiver<C> Target;
		TComponentRef<TImageList>& Slot;
		TComponentRef<TImageList> Before, After;
		TImageMembershipWrite Membership;

		template<class Client = std::nullptr_t>
		TBoundImagesWrite(C& Owner, TComponentRef<TImageList>& Field, TComponentRef<TImageList> New, Client Subscriber = nullptr)
			: Target(Owner)
			, Slot(Field)
			, Before(Field)
			, After(New)
		{
			if (New.GetIdentity() && !New)
				throw std::invalid_argument("Image source expired.");
			if (New)
			{
				Owner.CheckRelationship(*New.Get());
				if (Owner.GetMode() != New.Get()->GetMode())
					throw std::invalid_argument("Control and image list require matching modes.");
			}
			if constexpr (std::is_same_v<Client, std::nullptr_t>)
				Membership.Bind(Target.PublishedRef(), std::array{ Before }, std::array{ After });
			else
				Membership.Bind(Subscriber, std::array{ Before }, std::array{ After });
		}

		bool IsCurrent() const override
		{
			return Target.Model() && Slot.GetIdentity() == Before.GetIdentity() && Membership.Current();
		}

		void Publish() noexcept override
		{
			Membership.Publish();
			Slot = After;
		}

		void Complete() override
		{
			if (Target)
				Refresh(*Target.Get());
		}
	};

	TComponentRef<TImageList> ButtonImageSource(const TPropertyValue&);

	template<class C, auto Prepare>
	TPropertyDescriptor BoundImagesProperty()
	{
		return TPropertyDescriptor(
			"Images", TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(DescriptorReceiver<C>(O).GetImages());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				DescriptorReceiver<C>(O).SetImages(ButtonImageSource(V));
			},
			&TImageList::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)DescriptorReceiver<C>(O);
			},
			L"Image list for this control's items.", {}, TReferenceLoadPhase::References, nullptr, Prepare, {}, TReferenceDeletion::Clear)
			.WithCategory(TPropertyCategory::Appearance);
	}

	int ItemImageIndex(std::int64_t Value)
	{
		if (Value < -1)
			throw std::out_of_range("ImageIndex must be -1 or a nonnegative index.");
		return CheckedIntegerCast<int>(Value);
	}
}
