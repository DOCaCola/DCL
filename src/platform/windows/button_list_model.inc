namespace Detail
{
	TCustomButtonList* ButtonListOf(TComponent& Entry)
	{
		for (auto* P = &Entry; P; P = P->GetOwner())
			if (P->GetClassIdentity().IsA(TCustomButtonList::StaticIdentity()))
				return static_cast<TCustomButtonList*>(P);
		return nullptr;
	}

	void RedrawButtons(TComponent& Entry) noexcept
	{
		if (auto* List = ButtonListOf(Entry); List && List->GetHandle())
			InvalidateRect(List->GetHandle(), nullptr, FALSE);
	}

	struct TButtonItemLink final : TCommandViewConsumer
	{
		TComponentRef<TButtonItem> Item;
		std::size_t Index = 0;
		std::shared_ptr<TActionConsumerLink> Link;
		std::shared_ptr<TNativeSession> Session;

		explicit TButtonItemLink(TButtonItem& Button)
			: Item(Button)
			, Session(TNativeSession::Acquire(Button.GetContext()))
		{
		}

		TControl* CommandControl() const noexcept override
		{
			return Item ? ButtonListOf(*Item.Get()) : nullptr;
		}

		bool UsesAction(TComponentId Id) const override
		{
			return Link && Id == Link->Action.GetIdentity();
		}

		bool RelatedCommands(const std::shared_ptr<TFormCommands>& C) const override
		{
			auto* List = CommandControl();
			return Link && List && ComponentCommandRoot(*List) == C->Form.Get();
		}

		void ValidateActionList(const std::shared_ptr<TFormCommands>& C, TActionList* Actions) const override
		{
			if (RelatedCommands(C) && Link->Action && (Actions || Item.Get()->GetMode() == TCreationMode::Design) &&
				!IncludesActionList(*C->Form.Get(), Actions, Link->Action.Get()->GetActionList().Get()))
				throw std::invalid_argument("Button item uses another action list.");
		}

		void ValidateActionValue(TAction&, int, bool, std::span<const TComponentRef<TAction>>) const override
		{
		}

		TCommandViewValues CommandValues() const override
		{
			auto* L = CommandControl();
			return { Link ? Link->Action.GetIdentity() : 0, L ? L->GetIdentity() : 0, L ? static_cast<TWinControl*>(L)->GetHandle() : nullptr, 0 };
		}

		const char* PreparationFailure() const noexcept override
		{
			return "Button item command changed during preparation.";
		}

		void ReserveCommand(const TPreparedCommandInvalidation&) override
		{
		}

		void PrepareCommandRetirement(const TPreparedCommandInvalidation&) override
		{
		}

		void InvalidateCommand(const TPreparedCommandInvalidation&, bool) override
		{
			if (Item)
				RedrawButtons(*Item.Get());
		}

		bool HasCommandProjection(const std::shared_ptr<TFormCommands>&) const override
		{
			return false;
		}

		void ProjectCommand(const std::shared_ptr<TFormCommands>&, TCommandViewProjection) override
		{
		}

		void RetireCommandProjection(const TPreparedCommandInvalidation*) noexcept override
		{
			if (Item)
				RedrawButtons(*Item.Get());
		}
	};

	struct TButtonListAccess
	{
		static int ItemIndex(const TButtonItem& Item)
		{
			auto& Owner = *Item.GetOwner();
			auto& Index = Item.Link_->Index;
			const auto Count = Owner.GetComponentCount();
			// Reindex once on the first lookup affected by an ownership change or reorder.
			if (Index >= Count || &Owner.GetComponent(Index) != &Item)
			{
				for (std::size_t I = 0; I < Count; ++I)
					static_cast<TButtonItem&>(Owner.GetComponent(I)).Link_->Index = I;
			}
			return CheckedIntegerCast<int>(Index);
		}

		template<class F>
		static void VisitItems(TCustomButtonList& List, const F& Visit)
		{
			for (std::size_t I = 0; I < List.GetComponentCount(); ++I)
			{
				auto& E = List.GetComponent(I);
				if (!List.HasCategories())
					Visit(static_cast<TButtonItem&>(E));
				else
					for (std::size_t J = 0; J < E.GetComponentCount(); ++J)
						Visit(static_cast<TButtonItem&>(E.GetComponent(J)));
			}
		}

		static void CheckIndex(int Index, TComponentRef<TImageList> Images)
		{
			if (Images && Index >= 0 && static_cast<std::size_t>(Index) >= Images.Get()->GetCount())
				throw std::out_of_range("Button image index exceeds the image list.");
		}

		struct TImageRemap final : TPreparedImageClient
		{
			TComponentRef<TCustomButtonList> Target;
			TComponentRef<TImageList> Source;

			struct TSlot
			{
				TComponentRef<TButtonItem> Item;
				int Before, After;
			};

			std::vector<TSlot> Slots;

			TImageRemap(TCustomButtonList& List, TImageSourceChange& Change)
				: Target(List)
				, Source(List.GetImages())
			{
				VisitItems(List,
					[&](TButtonItem& B)
					{
						auto V = Change.Map(Source, B.ImageIndex_);
						if (V >= 0 && static_cast<std::size_t>(V) >= Change.Count(Source))
							V = -1;
						Slots.push_back({ TComponentRef<TButtonItem>(B), B.ImageIndex_, V });
					});
			}

			TImageClientPhase Phase() const noexcept override
			{
				return TImageClientPhase::Lists;
			}

			bool IsCurrent() const override
			{
				return Target && Target.Get()->GetImages().GetIdentity() == Source.GetIdentity() &&
					std::ranges::all_of(Slots,
						[](const auto& S)
						{
							return S.Item && S.Item.Get()->ImageIndex_ == S.Before;
						});
			}

			void PrepareNative() override
			{
			}

			void Publish() noexcept override
			{
				for (const auto& S : Slots)
					S.Item.Get()->ImageIndex_ = S.After;
			}

			void Complete() override
			{
				if (Target)
					RedrawButtons(*Target.Get());
			}
		};

		template<class C, auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<C>().*Field)>;
			TPropertyReceiver<C> Target;
			V Before, After;
			std::unique_ptr<TImageMembershipWrite> ImageLink;
			std::optional<TPreparedActionLink> ActionLink;

			TWrite(C& O, V New)
				: Target(O)
				, Before(O.*Field)
				, After(std::move(New))
			{
				if constexpr (std::same_as<V, TComponentRef<TAction>> || std::same_as<V, TComponentRef<TImageList>>)
				{
					if (After.GetIdentity() && !After)
						throw std::invalid_argument("Expired button list reference.");
					if (After)
						O.CheckRelationship(*After.Get());
				}
				if constexpr (std::same_as<V, TComponentRef<TImageList>>)
				{
					VisitItems(O,
						[&](TButtonItem& B)
						{
							CheckIndex(B.GetImageIndex(), After);
						});
					ImageLink = std::make_unique<TImageMembershipWrite>();
					ImageLink->Bind(Target.PublishedRef(), std::array{ Before }, std::array{ After });
				}
				if constexpr (std::same_as<C, TButtonItem> && std::same_as<V, int>)
					if (auto* L = ButtonListOf(O))
						CheckIndex(After, L->GetImages());
				if constexpr (std::same_as<V, TComponentRef<TAction>>)
				{
					auto* Root = ComponentCommandRoot(O, ButtonListOf(O), nullptr, nullptr);
					if (After &&
						(!After.Get()->GetActionList() ||
							(Root && !Root->IsLoading() &&
								!IncludesActionList(*Root, Root->GetActionList().Get(), After.Get()->GetActionList().Get()))))
						throw std::invalid_argument("Button item requires an action in the current command scope.");
					ActionLink.emplace(O, O.Link_->Link, O.Link_, After);
				}
			}

			bool IsCurrent() const override
			{
				if (!Target.Model() || (ActionLink && !ActionLink->Current()) || (ImageLink && !ImageLink->Current()))
					return false;
				if constexpr (std::same_as<V, TComponentRef<TAction>> || std::same_as<V, TComponentRef<TImageList>>)
					return (Target.Model()->*Field).GetIdentity() == Before.GetIdentity() && (!After.GetIdentity() || After);
				else
					return Target.Model()->*Field == Before;
			}

			void Publish() noexcept override
			{
				if (ImageLink)
					ImageLink->Publish();
				if (ActionLink)
					ActionLink->Publish();
				std::swap(Target.Model()->*Field, After);
			}

			void Complete() override
			{
				if (!Target)
					return;
				RedrawButtons(*Target.Get());
				if constexpr (std::same_as<C, TButtonGroup> && std::same_as<V, unsigned>)
				{
					if (!(Target.Get()->Options_ & static_cast<unsigned>(TButtonGroupOption::GroupStyle)))
						Target.Get()->Selected_ = {};
				}
				if constexpr (std::same_as<C, TButtonCategory> && std::same_as<V, bool>)
				{
					auto& Category = *Target.Get();
					if (auto* List = static_cast<TCategoryButtons*>(Category.GetOwner());
						List && List->IsApplicationReady() && List->GetMode() == TCreationMode::Runtime && Before != Category.GetCollapsed())
						ApplicationCallback(
							[&]
							{
								List->GetOnCategoryCollapse().Invoke(Category, Category.GetCollapsed());
							});
				}
			}

			static auto Prepare(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
				-> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Target = DescriptorReceiver<C>(O);
				const auto& Value = Values.front();
				if constexpr (std::same_as<V, TComponentRef<TAction>>)
					return std::make_unique<TWrite>(Target, StoredReferenceValue<TAction>(Value));
				else if constexpr (std::same_as<V, TComponentRef<TImageList>>)
					return std::make_unique<TWrite>(Target, StoredReferenceValue<TImageList>(Value));
				else if constexpr (std::is_enum_v<V>)
					return std::make_unique<TWrite>(Target, static_cast<V>(std::get<std::int64_t>(Value)));
				else if constexpr (std::same_as<V, int> || std::same_as<V, unsigned>)
					return std::make_unique<TWrite>(Target, CheckedIntegerCast<V>(std::get<std::int64_t>(Value)));
				else
					return std::make_unique<TWrite>(Target, std::get<V>(Value));
			}
		};

		template<class C, auto Field, class V>
		static void Set(C& O, V Value)
		{
			TDispatchScope Scope(O.GetContext());
			TWrite<C, Field> Write(O, std::move(Value));
			Write.Publish();
			Write.Complete();
		}
	};
} // namespace Detail
