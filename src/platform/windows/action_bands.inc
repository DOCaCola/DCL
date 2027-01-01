namespace Detail
{

	TActionManager* ActionManagerOf(TComponent& Item)
	{
		for (auto* Current = &Item; Current; Current = Current->GetOwner())
		{
			if (Current->GetClassIdentity().IsA(TActionManager::StaticIdentity()))
				return static_cast<TActionManager*>(Current);
			if (Current->GetClassIdentity().IsA(TActionBarItem::StaticIdentity()))
				return static_cast<TActionBarItem*>(Current)->GetManager();
		}
		return nullptr;
	}

	TActionBandUI::TImageSlots TActionBandUI::ImageSlots(TActionManager& Manager)
	{
		TImageSlots Slots;
		const auto Append = [&](auto&& Visit, TActionClients& Parent) -> void
		{
			for (std::size_t I = 0; I < Parent.GetComponentCount(); ++I)
			{
				auto& Item = Parent.GetItem(I);
				Slots.emplace_back(TComponentRef<TActionClientItem>(Item), Item.GetImageIndex());
				Visit(Visit, Item);
			}
		};
		for (std::size_t I = 0; I < Manager.GetActionBarCount(); ++I)
		{
			auto& B = Manager.GetActionBar(I);
			Append(Append, B);
			if (auto* E = TActionCustomization::Bar(B))
				Append(Append, *E->Display);
		}
		return Slots;
	}

	void TActionBandUI::PublishIndex(TActionClientItem& Item, int Value) noexcept
	{
		Item.ImageIndex_ = Value;
	}

	void CheckActionClientSource(const TActionClientItem& Item, TActionList& List, TComponentRef<TImageList> Images)
	{
		if (const auto Action = Item.GetAction(); Action && Action.Get()->GetActionList().Get() != &List)
			throw std::invalid_argument("Client action belongs to another action list.");
		if (Images && Item.GetImageIndex() >= 0 && static_cast<std::size_t>(Item.GetImageIndex()) >= Images.Get()->GetCount())
			throw std::out_of_range("Client image index exceeds the manager's image count.");
		for (std::size_t I = 0; I < Item.GetComponentCount(); ++I)
			CheckActionClientSource(Item.GetItem(I), List, Images);
	}

	void CheckActionClientSource(const TActionBarItem& Bar, TActionList& List, TComponentRef<TImageList> Images)
	{
		for (std::size_t I = 0; I < Bar.GetComponentCount(); ++I)
			CheckActionClientSource(Bar.GetItem(I), List, Images);
	}

	struct TActionBandAccess
	{
		static void ValidateMapColor(const TColorValue& Value)
		{
			ValidateColorValue(Value);
			if (std::holds_alternative<TParentColor>(Value))
				throw std::invalid_argument("An action color map requires a system or RGB color.");
		}

		static void ValidateColorProperty(const TPropertyValue& Value)
		{
			ValidateMapColor(std::get<TColorValue>(Value));
		}

		template<class C, auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<C>().*Field)>;
			C& Receiver;
			TComponentRef<C> Target;
			V Before, After;

			TWrite(C& Object, V New)
				: Receiver(Object)
				, Target(Object)
				, Before(Object.*Field)
				, After(std::move(New))
			{
				if constexpr (requires { After.GetIdentity(); })
				{
					if (After.GetIdentity() && !After)
						throw std::invalid_argument("Action band reference expired.");
					if (After)
						Object.CheckRelationship(*After.Get());
				}
				if constexpr (std::same_as<C, TCustomizeDlg>)
				{
					if (Object.State_ && Before.Get() != After.Get())
						throw std::logic_error("Close the Customize window before changing its action manager.");
				}
				if constexpr (std::same_as<V, TComponentRef<TActionList>>)
				{
					if (After &&
						(After.Get() == &Object || Object.GetActionCount() || After.Get()->GetClassIdentity().IsA(TActionManager::StaticIdentity())))
						throw std::invalid_argument("Choose an external Action List or own the actions in the manager.");
					auto* List = After ? After.Get() : &Object;
					for (std::size_t I = 0; I < Object.GetActionBarCount(); ++I)
					{
						auto& B = Object.GetActionBar(I);
						CheckActionClientSource(B, *List, Object.GetImages());
						if (auto* E = TActionCustomization::Bar(B))
							CheckActionClientSource(*E->Display, *List, Object.GetImages());
					}
				}
				if constexpr (std::same_as<V, TComponentRef<TWinControl>>)
				{
					if (After && !After.Get()->GetClassIdentity().IsA(TRibbonComboBox::StaticIdentity()) &&
						!After.Get()->GetClassIdentity().IsA(TRibbonSpinEdit::StaticIdentity()))
						throw std::invalid_argument("Choose a ribbon combo or spin editor.");
				}
				if constexpr (std::same_as<V, TComponentRef<TAction>>)
				{
					if (auto* Manager = Object.GetManager();
						After && Manager && !Manager->IsLoading() && After.Get()->GetActionList().Get() != &Manager->EffectiveActions())
						throw std::invalid_argument("Choose an action from the manager's action list.");
				}
				if constexpr (std::same_as<V, std::int64_t> && std::same_as<C, TActionClientItem>)
					if (After < 0 || After > 255)
						throw std::out_of_range("GroupIndex must be between 0 and 255.");
				if constexpr (std::same_as<V, TComponentRef<TActionClientItem>> && std::same_as<C, TActionMainMenuBar>)
					if (After && Object.GetActionBar() && After.Get()->GetOwner() != Object.GetActionBar().Get())
						throw std::invalid_argument("WindowMenu must be a heading of this action bar.");
				if constexpr (std::same_as<V, int>)
				{
					auto* Manager = Object.GetManager();
					const auto Images = Manager ? Manager->GetImages() : TComponentRef<TImageList>{};
					if (After < -1 || (Images && After >= 0 && static_cast<std::size_t>(After) >= Images.Get()->GetCount()))
						throw std::out_of_range("Action client image index exceeds the image list.");
				}
				if constexpr (std::same_as<V, std::wstring>)
					TCommandAccess::Text(After, true);
				if constexpr (std::same_as<V, TColorValue>)
					ValidateMapColor(After);
			}

			bool IsCurrent() const override
			{
				if (!Target)
					return false;
				if constexpr (requires { Before.GetIdentity(); })
					return (Target.Get()->*Field).GetIdentity() == Before.GetIdentity() && (!After.GetIdentity() || After);
				else
					return Target.Get()->*Field == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Receiver.*Field, After);
			}

			void Complete() override
			{
				if constexpr (std::same_as<C, TActionManager> && std::same_as<V, std::wstring>)
				{
					if (Target && Target.Get()->IsApplicationReady() && Before != Target.Get()->GetFileName())
						TActionCustomization::Start(*Target.Get());
				}
				if (Target)
					RefreshCommandViews(*Target.Get());
			}

			static std::unique_ptr<TPreparedPropertyWrite> Prepare(
				TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
			{
				auto& Receiver = DescriptorReceiver<C>(O);
				const auto& A = Values.front();
				if constexpr (requires(V Ref) { Ref.GetIdentity(); })
				{
					using T = std::remove_pointer_t<decltype(std::declval<V>().Get())>;
					return std::make_unique<TWrite>(Receiver, StoredReferenceValue<T>(A));
				}
				else if constexpr (std::same_as<V, int>)
					return std::make_unique<TWrite>(Receiver, CheckedIntegerCast<int>(std::get<std::int64_t>(A)));
				else
					return std::make_unique<TWrite>(Receiver, std::get<V>(A));
			}
		};

		template<class C, auto Field, class V>
		static void Set(C& Object, V Value)
		{
			Object.CheckMutable();
			TDispatchScope Scope(Object.GetContext());
			TWrite<C, Field> Write(Object, std::move(Value));
			Write.Publish();
			Write.Complete();
		}
	};
} // namespace Detail

std::wstring_view TActionManager::GetFileName() const
{
	GetContext().CheckThread();
	return FileName_;
}

void TActionManager::SetFileName(std::wstring_view V)
{
	CheckMutable();
	if (FileName_ == V)
		return;
	std::wstring Path(V);
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady() && !Path.empty() && std::filesystem::exists(Path))
	{
		LoadFromFile(Path);
		SaveToFile(Path);
	}
	FileName_.swap(Path);
}

namespace Detail
{
	TStringList DefaultPrioritySchedule()
	{
		constexpr std::array Sessions{ 3, 3, 6, 9, 12, 12, 17, 17, 17, 23, 23, 23, 23, 23, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31, 31 };
		std::vector<std::wstring> Rules;
		for (std::size_t I = 0; I < Sessions.size(); ++I)
			Rules.push_back(std::to_wstring(I) + L"=" + std::to_wstring(Sessions[I]));
		std::vector<std::wstring_view> Views(Rules.begin(), Rules.end());
		return TStringList(Views);
	}

	int Retention(std::wstring_view Rule)
	{
		int Sessions = 0;
		if (Rule.empty())
			throw std::invalid_argument("PrioritySchedule requires a session count.");
		for (const auto Digit : Rule)
		{
			if (Digit < L'0' || Digit > L'9' || Sessions > (INT_MAX - (Digit - L'0')) / 10)
				throw std::invalid_argument("Invalid PrioritySchedule session count.");
			Sessions = Sessions * 10 + (Digit - L'0');
		}
		return Sessions;
	}

	void ValidateSchedule(const TStringList& Rules)
	{
		for (std::size_t I = 0; I < Rules.GetCount(); ++I)
		{
			const auto Prefix = std::to_wstring(I) + L"=";
			const auto Rule = Rules.GetItem(I);
			if (!Rule.starts_with(Prefix))
				throw std::invalid_argument("PrioritySchedule requires consecutive use counts starting at zero.");
			Retention(Rule.substr(Prefix.size()));
		}
	}
}

TActionManager::TActionManager(TConstructionKey Key)
	: TActionList(Key)
	, Schedule_(Detail::DefaultPrioritySchedule())
{
	struct TCustomizationPublication final : Detail::TFormPublication
	{
		void Prepare(TComponent& Component) const override
		{
			Detail::TActionCustomization::Start(static_cast<TActionManager&>(Component));
		}
	};

	static const TCustomizationPublication Publication;
	Publication.Register(*this);
}

TStringList TActionManager::GetPrioritySchedule() const
{
	GetContext().CheckThread();
	return Schedule_;
}

void TActionManager::SetPrioritySchedule(const TStringList& Value)
{
	CheckMutable();
	Detail::ValidateSchedule(Value);
	Schedule_ = Value;
	Detail::RefreshCommandViews(*this);
}

bool TActionManager::RecentlyUsed(const TActionClientItem& Item) const
{
	GetContext().CheckThread();
	const auto Uses = Item.GetUsageCount();
	if (Uses < 0 || !Schedule_.GetCount())
		return true;
	const auto Rule = Schedule_.GetItem(std::min(static_cast<std::size_t>(Uses), Schedule_.GetCount() - 1));
	return Session_ - Item.GetLastSession() < Detail::Retention(Rule.substr(Rule.find(L'=') + 1));
}

TActionBarItem& TActionManager::AddActionBar()
{
	return Create<TActionBarItem>();
}

std::size_t TActionManager::GetActionBarCount() const
{
	return GetComponentCount() - GetActionCount();
}

TActionBarItem& TActionManager::GetActionBar(std::size_t Index) const
{
	for (std::size_t I = 0; I < GetComponentCount(); ++I)
		if (auto& Child = GetComponent(I); Child.GetClassIdentity().IsA(TActionBarItem::StaticIdentity()) && !Index--)
			return static_cast<TActionBarItem&>(Child);
	throw std::out_of_range("Action bar index exceeds the collection.");
}

TActionList& TActionManager::EffectiveActions()
{
	GetContext().CheckThread();
	return ActionList_ ? *ActionList_.Get() : *this;
}

void TActionManager::PrepareOwnedComponentAdoption(TComponent& Child)
{
	if (Child.GetClassIdentity().IsA(TActionBarItem::StaticIdentity()))
	{
		Detail::CheckActionClientSource(static_cast<TActionBarItem&>(Child), EffectiveActions(), GetImages());
		return;
	}
	if (ActionList_)
		throw std::invalid_argument("This action manager uses an external list.");
	TActionList::PrepareOwnedComponentAdoption(Child);
}

void TActionManager::OwnedComponentAdded(TComponent& C) noexcept
{
	if (C.GetClassIdentity().IsA(TAction::StaticIdentity()))
		TActionList::OwnedComponentAdded(C);
}

void TActionManager::OwnedComponentRemoved(TComponent& C) noexcept
{
	if (C.GetClassIdentity().IsA(TAction::StaticIdentity()))
		TActionList::OwnedComponentRemoved(C);
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TActionManager::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	std::vector<TComponentRef<TComponent>> Actions;
	for (const auto& C : Change.Components)
		if (C && C.Get()->GetClassIdentity().IsA(TAction::StaticIdentity()))
			Actions.push_back(C);
	if (Actions.empty())
		return {};
	return TActionList::PrepareOwnershipChange({ Change.Source, Change.Destination, Actions, Change.Position });
}

TActionClients::TActionClients(TConstructionKey Key, TOwnerPredicate Predicate)
	: TComponent(Key, Predicate)
{
}

TActionClientItem::TActionClientItem(TConstructionKey Key)
	: TActionClients(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TActionClients::StaticIdentity());
		  })
{
}

TActionBarItem::TActionBarItem(TConstructionKey Key)
	: TActionClients(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TActionManager::StaticIdentity());
		  })
{
}

TActionManager* TActionClients::GetManager() const
{
	auto* Parent = GetOwner();
	return Parent ? Detail::ActionManagerOf(*Parent) : nullptr;
}

TActionClientItem& TActionClients::AddItem()
{
	return Create<TActionClientItem>();
}

TActionClientItem& TActionClients::GetItem(std::size_t Index) const
{
	return static_cast<TActionClientItem&>(GetComponent(Index));
}

void TActionClients::MoveItem(TActionClientItem& Item, std::size_t Position)
{
	if (Item.GetManager() != GetManager())
		throw std::invalid_argument("Action clients must belong to the same manager.");
	MoveOwnedComponent(Item, Position);
	Detail::RefreshCommandViews(*this);
}

void TActionClients::PrepareOwnedComponentAdoption(TComponent& Child)
{
	if (!Child.GetClassIdentity().IsA(TActionClientItem::StaticIdentity()))
		throw std::invalid_argument("Action clients own only action client items.");
	if (auto* Manager = GetManager())
		Detail::CheckActionClientSource(static_cast<TActionClientItem&>(Child), Manager->EffectiveActions(), Manager->GetImages());
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TActionClients::PrepareOwnershipChange(const TOwnershipChange&)
{
	return {};
}

void TActionClients::OwnedComponentAdded(TComponent& Child) noexcept
{
	auto& Item = static_cast<TActionClientItem&>(Child);
	if (!Item.GetUsageCount() && !Item.GetLastSession())
		Detail::TActionCustomization::NewItem(Item);
	Detail::RefreshCommandViews(*this);
}

void TActionClients::OwnedComponentRemoved(TComponent&) noexcept
{
	Detail::RefreshCommandViews(*this);
}

std::wstring_view TActionClientItem::EffectiveCaption() const
{
	return GetAction() && GetCaption().empty() ? Action_.Get()->GetCaption() : GetCaption();
}

bool TActionClientItem::GetSeparator() const
{
	GetContext().CheckThread();
	return !Action_.GetIdentity() && (Caption_ == L"-" || Caption_ == L"|");
}

int TActionClientItem::EffectiveImageIndex() const
{
	return GetAction() && GetImageIndex() == -1 ? Action_.Get()->GetImageIndex() : GetImageIndex();
}

bool TActionClientItem::CanExecute() const
{
	if (Control_)
		return Control_.Get()->GetEnabled() && Control_.Get()->GetVisible();
	const auto Command = GetAction();
	if (!Command)
		return !Command.GetIdentity() && GetComponentCount() != 0;
	auto* Manager = GetManager();
	return Manager && Command.Get()->GetActionList().Get() == &GetManager()->EffectiveActions() && Command.Get()->GetEnabled() &&
		(GetComponentCount() || Detail::TCommandAccess::HasExecuteReceiver(*Command.Get()));
}

int TActionClientItem::GetUsageCount() const
{
	GetContext().CheckThread();
	return UsageCount_;
}

void TActionClientItem::SetUsageCount(int Value)
{
	CheckMutable();
	if (Value < -1)
		throw std::out_of_range("UsageCount must be at least -1.");
	if (UsageCount_ == Value)
		return;
	UsageCount_ = Value;
	if (auto* M = GetManager(); M && IsApplicationReady() && GetMode() == TCreationMode::Runtime)
		Detail::TActionCustomization::Save(*M);
}

int TActionClientItem::GetLastSession() const
{
	GetContext().CheckThread();
	return LastSession_;
}

bool TActionClientItem::Execute()
{
	if (!IsApplicationReady() || GetMode() != TCreationMode::Runtime || !GetVisible() || !CanExecute() || !Action_)
		return false;
	TComponentRef<TActionClientItem> Self(*this);
	if (!Detail::TCommandAccess::ExecuteLinked(*Action_.Get(), *this))
		return false;
	if (Self && Self.Get()->GetManager())
		Detail::TActionCustomization::RecordUse(*Self.Get());
	return true;
}

TPopupActionBar::TPopupActionBar(TConstructionKey Key)
	: TContextMenu(Key)
{
}

void TPopupActionBar::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("Edit popup commands in the manager's ActionBars collection.");
}

#include "action_band_graph.inc"
DCL_BEGIN_COLD_CODE
#include "action_band_metadata.inc"
DCL_END_COLD_CODE
#include "action_band_view.inc"

std::unique_ptr<TPreparedPropertyWrite> TActionManager::PrepareClientImageIndices(
	TComponentRef<TImageList> Images, Detail::TImageSourceChange* Change)
{
	struct TIndices final : TPreparedPropertyWrite
	{
		Detail::TActionBandUI::TImageSlots Slots;
		std::vector<int> Next;

		bool IsCurrent() const override
		{
			return std::ranges::all_of(Slots,
				[](const auto& Slot)
				{
					return Slot.first && Slot.first.Get()->GetImageIndex() == Slot.second;
				});
		}

		void Publish() noexcept override
		{
			for (std::size_t I = 0; I < Next.size(); ++I)
				Detail::TActionBandUI::PublishIndex(*Slots[I].first.Get(), Next[I]);
		}

		void Complete() override
		{
		}
	};

	auto Write = std::make_unique<TIndices>();
	Write->Slots = Detail::TActionBandUI::ImageSlots(*this);
	const auto Count = Change ? Change->Count(Images) : Images ? Images.Get()->GetCount() : 0;
	for (const auto& [Client, Index] : Write->Slots)
	{
		const int Next = Change ? Change->Map(Images, Index) : Index;
		if (Images && Next >= 0 && static_cast<std::size_t>(Next) >= Count)
			throw std::out_of_range("Action client image index exceeds the image list.");
		if (Change)
			Write->Next.push_back(Next);
	}
	return Write;
}
