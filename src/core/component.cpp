#include <dcl/component.hpp>
#include "component_readiness.hpp"
#include "ui_dispatcher_state.hpp"
#include "accessibility_access.hpp"
#include "container_capacity.hpp"
#include "modal_retirement.hpp"

#include <algorithm>
#include <exception>
#include <limits>
#include <unordered_set>

namespace Dcl
{
	namespace
	{

		bool IsIdentifier(std::string_view Name)
		{
			const auto IsLetter = [](char Character)
			{
				return (Character >= 'A' && Character <= 'Z') || (Character >= 'a' && Character <= 'z') || Character == '_';
			};
			if (Name.empty())
			{
				return true;
			}
			if (!IsLetter(Name.front()))
			{
				return false;
			}
			return std::all_of(Name.begin(), Name.end(),
				[&](char Character)
				{
					return IsLetter(Character) || (Character >= '0' && Character <= '9');
				});
		}

		char FoldAscii(char Character)
		{
			return Character >= 'A' && Character <= 'Z' ? static_cast<char>(Character + ('a' - 'A')) : Character;
		}

		bool SameName(std::string_view Left, std::string_view Right)
		{
			return Left.size() == Right.size() &&
				std::equal(Left.begin(), Left.end(), Right.begin(),
					[](char A, char B)
					{
						return FoldAscii(A) == FoldAscii(B);
					});
		}

	} // namespace

	std::shared_ptr<Detail::TPreparedImageClient> TComponent::PrepareImageSourceChange(Detail::TImageSourceChange&)
	{
		return {};
	}

	TUiContext::TUiContext()
		: Thread_(std::this_thread::get_id())
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		// Unattended scenarios fail on unexpected callback errors, including on worker UI threads.
		StopOnException_ = true;
#endif
	}

	TUiContext::~TUiContext() noexcept
	{
		if (!IsCurrentThread() || DispatchDepth_ != 0 || Draining_ || ModalRetirements_ || AccessibleBatch_)
		{
			std::terminate();
		}
		if (Dispatcher_)
			Dispatcher_->Close();
		if (LiveCount_ != 0 || AccessibleDisconnection_)
		{
			std::terminate();
		}
		if (ReleaseOle_)
			ReleaseOle_();
	}

	bool TUiContext::IsCurrentThread() const noexcept
	{
		return Thread_ == std::this_thread::get_id();
	}

	void TUiContext::CheckThread() const
	{
		if (!IsCurrentThread())
		{
			throw std::logic_error("Component access requires its context thread.");
		}
	}

	TComponentId TUiContext::RegisterComponent()
	{
		CheckThread();
		if (NextId_ == std::numeric_limits<TComponentId>::max())
		{
			throw std::overflow_error("Component identity space exhausted.");
		}
		++LiveCount_;
		return NextId_++;
	}

	void TUiContext::UnregisterComponent() noexcept
	{
		--LiveCount_;
	}

	void TUiContext::EnterDispatch()
	{
		CheckThread();
		++DispatchDepth_;
	}

	void TUiContext::LeaveDispatch() noexcept
	{
		if (!IsCurrentThread())
		{
			std::terminate();
		}
		--DispatchDepth_;
		if (DispatchDepth_ == 0 && !Draining_)
		{
			DrainRetired();
		}
	}

	void TUiContext::Retire(TComponent* Component) noexcept
	{
		if (ModalRetirements_)
		{
			const auto Oldest = OldestOwnedIdentity(*Component);
			for (auto* Frame = ModalRetirements_; Frame; Frame = Frame->Previous_)
			{
				if (Oldest >= Frame->FirstNewIdentity_)
				{
					AppendRetired(Frame->Head_, Frame->Tail_, Component, Component);
					return;
				}
			}
		}
		AppendRetired(RetiredHead_, RetiredTail_, Component, Component);
		if (DispatchDepth_ == 0 && !Draining_)
		{
			DrainRetired();
		}
	}

	void TUiContext::DrainRetired() noexcept
	{
		DrainRetiredQueue(RetiredHead_, RetiredTail_);
	}

	TComponentId TUiContext::OldestOwnedIdentity(const TComponent& Component) noexcept
	{
		auto Oldest = Component.Identity_;
		for (const auto& Child : Component.Components_)
			Oldest = std::min(Oldest, OldestOwnedIdentity(*Child));
		return Oldest;
	}

	void TUiContext::AppendRetired(TComponent*& Head, TComponent*& Tail, TComponent* First, TComponent* Last) noexcept
	{
		if (Tail)
			Tail->RetiredNext_ = First;
		else
			Head = First;
		Tail = Last;
	}

	void TUiContext::DrainRetiredQueue(TComponent*& Head, TComponent*& Tail) noexcept
	{
		Draining_ = true;
		while (Head)
		{
			auto* Component = Head;
			Head = Component->RetiredNext_;
			if (!Head)
			{
				Tail = nullptr;
			}
			Component->RetiredNext_ = nullptr;
			delete Component;
		}
		Draining_ = false;
	}

	Detail::TModalRetirementFrame::TModalRetirementFrame(TUiContext& Context) noexcept
		: Context_(Context)
		, Previous_(Context.ModalRetirements_)
		, FirstNewIdentity_(Context.NextId_)
		, EntryDepth_(Context.DispatchDepth_)
	{
		Context_.ModalRetirements_ = this;
	}

	Detail::TModalRetirementFrame::~TModalRetirementFrame() noexcept
	{
		if (Context_.ModalRetirements_ != this)
			std::terminate();
		Context_.ModalRetirements_ = Previous_;
		if (Head_)
		{
			if (Previous_)
				TUiContext::AppendRetired(Previous_->Head_, Previous_->Tail_, Head_, Tail_);
			else
				TUiContext::AppendRetired(Context_.RetiredHead_, Context_.RetiredTail_, Head_, Tail_);
		}
	}

	void Detail::TModalRetirementFrame::Drain() noexcept
	{
		if (Context_.ModalRetirements_ != this)
			std::terminate();
		if (Context_.DispatchDepth_ == EntryDepth_ && !Context_.Draining_)
			Context_.DrainRetiredQueue(Head_, Tail_);
	}

	TDispatchScope::TDispatchScope(TUiContext& Context)
		: Context_(Context)
	{
		Context_.EnterDispatch();
	}

	TDispatchScope::~TDispatchScope() noexcept
	{
		Context_.LeaveDispatch();
	}

	TConstructionContext::TConstructionContext(TUiContext& Context, TConstructionMode Mode, std::shared_ptr<const TFormComponentSet> Metadata)
		: TConstructionContext(Context, Mode, {}, std::move(Metadata))
	{
	}

	TConstructionContext::TConstructionContext(
		TUiContext& Context, TConstructionMode Mode, std::shared_ptr<Detail::TLoadDomain> Domain, std::shared_ptr<const TFormComponentSet> Metadata)
		: Context_(&Context)
		, Mode_(Mode)
		, Domain_(std::move(Domain))
		, Metadata_(std::move(Metadata))
	{
		Context.CheckThread();
	}

	TUiContext& TConstructionContext::GetUiContext() const noexcept
	{
		return *Context_;
	}

	TCreationMode TConstructionContext::GetMode() const noexcept
	{
		return Mode_.GetCreationMode();
	}

	bool TConstructionContext::Matches(const TConstructionContext& Other) const
	{
		Context_->CheckThread();
		Other.Context_->CheckThread();
		return Context_ == Other.Context_ && GetMode() == Other.GetMode() && Domain_ == Other.Domain_;
	}

	TLoadCoordinator::TLoadCoordinator(TUiContext& Context, TConstructionMode Mode, std::shared_ptr<const TFormComponentSet> Metadata)
		: Context_(Context, Mode, std::make_shared<Detail::TLoadDomain>(), std::move(Metadata))
	{
	}

	TLoadCoordinator::~TLoadCoordinator() noexcept
	{
		if (!Context_.GetUiContext().IsCurrentThread())
		{
			std::terminate();
		}
		if (Context_.Domain_->State == TLoadState::Pending)
		{
			Context_.Domain_->State = TLoadState::Aborted;
		}
	}

	TConstructionContext TLoadCoordinator::GetConstructionContext() const
	{
		Context_.GetUiContext().CheckThread();
		return Context_;
	}

	TLoadState TLoadCoordinator::GetState() const
	{
		Context_.GetUiContext().CheckThread();
		return Context_.Domain_->State;
	}

	void TLoadCoordinator::Commit()
	{
		Context_.GetUiContext().CheckThread();
		if (Context_.Domain_->State != TLoadState::Pending || Context_.Domain_->ConstructionDepth != 0)
		{
			throw std::logic_error("Commit requires a pending domain with no active construction.");
		}
		Context_.Domain_->State = TLoadState::Committed;
		// Services that waited for the load, such as timers and tray icons, start now.
		Detail::TComponentReadinessObserver::Notify(Context_.GetUiContext());
	}

	void TLoadCoordinator::Abort()
	{
		Context_.GetUiContext().CheckThread();
		if (Context_.Domain_->State == TLoadState::Committed)
		{
			throw std::logic_error("A committed domain cannot be aborted.");
		}
		Context_.Domain_->State = TLoadState::Aborted;
	}

	Detail::TConstructionScope::TConstructionScope(const TConstructionContext& Context)
		: Context_(Context)
	{
		Context_.GetUiContext().CheckThread();
		if (Context_.Domain_)
		{
			if (Context_.Domain_->State == TLoadState::Aborted)
			{
				throw std::logic_error("Cannot construct in an aborted domain.");
			}
			++Context_.Domain_->ConstructionDepth;
		}
	}

	Detail::TConstructionScope::~TConstructionScope() noexcept
	{
		if (!Context_.GetUiContext().IsCurrentThread())
		{
			std::terminate();
		}
		if (Context_.Domain_)
		{
			--Context_.Domain_->ConstructionDepth;
		}
	}

	TComponent::TComponent(TConstructionKey Key)
		: TComponent(Key, nullptr)
	{
	}

	TComponent::TComponent(TConstructionKey Key, TOwnerPredicate OwnerPredicate)
		: Construction_(Key.Context_)
		, Class_(Key.Class_)
		, CppType_(Key.CppType_)
		, OwnerPredicate_(OwnerPredicate)
		, Context_(Construction_.GetUiContext())
		, Lifetime_(std::make_shared<Detail::TLifetimeState>())
		, Identity_(0)
		, Components_(0)
	{
		Identity_ = Context_.RegisterComponent();
		Lifetime_->Target = this;
		Lifetime_->Context = &Context_;
	}

	TComponent::~TComponent() noexcept
	{
		// This also covers base cleanup after an unpublished derived constructor throws.
		InvalidateSubtree();
		PrepareSubtree();
		while (!Components_.empty())
		{
			auto Child = std::move(Components_.back());
			Components_.pop_back();
			Child->Owner_ = nullptr;
			Child.reset();
		}
		Context_.UnregisterComponent();
	}

	void TComponentDeleter::operator()(TComponent* Component) const noexcept
	{
		if (!Component->Context_.IsCurrentThread())
		{
			std::terminate();
		}
		if (Component->Prepared_ && Component->Context_.DispatchDepth_ == 0)
		{
			// Owned descendants have already expired and are detached by base cleanup.
			// Preserve synchronous reverse subtree release while draining their root.
			delete Component;
		}
		else
		{
			TDispatchScope Preparation(Component->Context_);
			Detail::TAccessiblePublicationBatch Accessibility(Component->Context_);
			// End active drag callbacks while both endpoints are still valid event senders.
			if (Component->Context_.BeforeDragDisposal_)
				Component->Context_.BeforeDragDisposal_(*Component);
			Detail::TAccessibilityAccess::DisconnectSubtree(*Component);
			Component->InvalidateSubtree();
			Component->PrepareSubtree();
			Component->Context_.Retire(Component);
		}
	}

	void TComponent::NotifyReadiness() noexcept
	{
		Detail::TComponentReadinessObserver::Notify(Context_);
	}

	void TComponent::CompleteConstruction() noexcept
	{
		Lifetime_->Constructed = true;
		NotifyReadiness();
	}

	void TComponent::InvalidateSubtree() noexcept
	{
		if (Destroying_)
		{
			return;
		}
		Destroying_ = true;
		Detail::TAccessibilityAccess::Retire(*this);
		Lifetime_->Target = nullptr;
		NotifyReadiness();
		for (const auto& Child : Components_)
		{
			Child->InvalidateSubtree();
		}
	}

	void TComponent::CheckMutable() const
	{
		Context_.CheckThread();
		if (Destroying_)
		{
			throw std::logic_error("A disposing component cannot be mutated.");
		}
	}

	void TComponent::PrepareDisposal() noexcept
	{
	}

	void TComponent::PrepareOwnedComponentAdoption(TComponent&)
	{
	}

	void TComponent::OwnedComponentAdded(TComponent&) noexcept
	{
	}

	void TComponent::PrepareOwnedComponentRemoval(TComponent&)
	{
	}

	void TComponent::OwnedComponentRemoved(TComponent&) noexcept
	{
	}

	void TComponent::PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components)
	{
		const TComponentRef<TComponent> Self(*this);
		for (const auto& Ref : Components)
		{
			if (!Self || !Ref || Ref.Get()->Owner_ != this)
				throw std::logic_error("Batch removal preparation was superseded.");
			PrepareOwnedComponentRemoval(*Ref.Get());
		}
	}

	void TComponent::OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>> Components) noexcept
	{
		for (const auto& Ref : Components)
			OwnedComponentRemoved(*Ref.Get());
	}

	void TComponent::ValidatePreparedOwnedComponentAdoption(const TComponent&) const
	{
	}

	void TComponent::ValidatePreparedOwnedComponentRemoval(const TComponent&) const
	{
	}

	void TComponent::ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components) const
	{
		const auto Self = Lifetime_;
		for (const auto& Ref : Components)
		{
			if (Self->Target != this || !Ref || Ref.Get()->Owner_ != this)
				throw std::logic_error("Batch removal validation was superseded.");
			ValidatePreparedOwnedComponentRemoval(*Ref.Get());
		}
	}

	std::unique_ptr<TComponent::TPreparedOwnershipChange> TComponent::PrepareOwnershipChange(const TOwnershipChange& Change)
	{
		if (Change.Source && Change.Destination)
			throw std::logic_error("This owner does not support ownership moves.");
		return {};
	}

	void TComponent::PrepareSubtree() noexcept
	{
		if (Prepared_)
		{
			return;
		}
		Prepared_ = true;
		if (Lifetime_->Constructed)
		{
			PrepareDisposal();
		}
		for (const auto& Child : Components_)
		{
			Child->PrepareSubtree();
		}
	}

	bool TComponent::IsReady() const noexcept
	{
		for (const auto* Component = this; Component; Component = Component->Owner_)
		{
			if (Component->Destroying_ || !Component->Lifetime_->Constructed)
			{
				return false;
			}
		}
		return true;
	}

	bool TComponent::IsEventReady() const noexcept
	{
		return IsReady() && Construction_.GetMode() == TCreationMode::Runtime &&
			(!Construction_.Domain_ || Construction_.Domain_->State == TLoadState::Committed);
	}

	TConstructionContext TComponent::GetConstructionContext() const
	{
		Context_.CheckThread();
		return Construction_;
	}

	TCreationMode TComponent::GetMode() const
	{
		Context_.CheckThread();
		return Construction_.GetMode();
	}

	bool TComponent::IsLoading() const
	{
		Context_.CheckThread();
		return Construction_.Domain_ && Construction_.Domain_->State != TLoadState::Committed;
	}

	bool TComponent::IsConstructionComplete() const
	{
		Context_.CheckThread();
		return Lifetime_->Constructed && !Destroying_;
	}

	bool TComponent::IsApplicationReady() const
	{
		Context_.CheckThread();
		return IsEventReady();
	}

	void TComponent::CheckRelationship(const TComponent& Target) const
	{
		CheckMutable();
		Target.CheckMutable();
		if (&Context_ != &Target.Context_)
		{
			throw std::invalid_argument("Relationship endpoints must share a UI context.");
		}
		const auto& SourceDomain = Construction_.Domain_;
		const auto& TargetDomain = Target.Construction_.Domain_;
		// Only the property being bound may point out of a private load domain.
		if (SourceDomain && SourceDomain->LinkSource == this && SourceDomain->LinkTarget == &Target)
			return;
		if ((SourceDomain && SourceDomain->State != TLoadState::Committed) || (TargetDomain && TargetDomain->State != TLoadState::Committed))
		{
			if (!SourceDomain || SourceDomain != TargetDomain || SourceDomain->State != TLoadState::Pending)
			{
				throw std::invalid_argument("Uncommitted endpoints require the same active load domain.");
			}
		}
	}

	TUiContext& TComponent::GetContext() const noexcept
	{
		return Context_;
	}

	TComponentId TComponent::GetIdentity() const noexcept
	{
		return Identity_;
	}

	std::string_view TComponent::GetName() const
	{
		Context_.CheckThread();
		return Name_;
	}

	TComponent* TComponent::GetOwner() const
	{
		Context_.CheckThread();
		return Owner_;
	}

	std::size_t TComponent::GetComponentCount() const
	{
		Context_.CheckThread();
		return Components_.size();
	}

	TComponent& TComponent::GetComponent(std::size_t Index) const
	{
		Context_.CheckThread();
		return *Components_.at(Index);
	}

	TComponent* TComponent::FindComponent(std::string_view Name) const
	{
		Context_.CheckThread();
		if (Name.empty())
		{
			return nullptr;
		}
		for (const auto& Child : Components_)
		{
			if (SameName(Child->Name_, Name))
			{
				return Child.get();
			}
		}
		return nullptr;
	}

	void TComponent::ValidateSiblingName(const TComponent& Component, std::string_view Name) const
	{
		if (Name.empty())
		{
			return;
		}
		for (const auto& Child : Components_)
		{
			if (Child.get() != &Component && SameName(Child->Name_, Name))
			{
				throw std::invalid_argument("Duplicate component name among owned siblings.");
			}
		}
	}

	void TComponent::ValidateName(std::string_view Value)
	{
		if (!IsIdentifier(Value))
		{
			throw std::invalid_argument("Component names must be ASCII identifiers or empty.");
		}
	}

	void TComponent::SetName(std::string_view Value)
	{
		CheckMutable();
		ValidateName(Value);
		if (Owner_)
		{
			Owner_->ValidateSiblingName(*this, Value);
		}
		std::string Prepared(Value);
		Name_.swap(Prepared);
	}

	void TComponent::ValidateOwnershipDestination(const TComponent& Component) const
	{
		Component.CheckMutable();
		if (!Component.Lifetime_->Constructed)
		{
			throw std::invalid_argument("Cannot adopt a constructing component.");
		}
		CheckRelationship(Component);
		if (Construction_.GetMode() != Component.Construction_.GetMode())
		{
			throw std::invalid_argument("Ownership requires matching creation modes.");
		}
		for (const TComponent* Ancestor = this; Ancestor; Ancestor = Ancestor->Owner_)
		{
			if (Ancestor == &Component)
			{
				throw std::invalid_argument("Ownership would create a cycle.");
			}
		}
		ValidateSiblingName(Component, Component.Name_);
		if (Component.Owner_ != this && Component.OwnerPredicate_ && !Component.OwnerPredicate_(*this))
			throw std::invalid_argument("Component requires a compatible owner.");
	}

	std::unique_ptr<TComponent::TPreparedOwnershipChange> TComponent::PrepareAdoption(TComponent& Component, std::size_t Position)
	{
		const auto Self = Lifetime_;
		const TComponentRef<TComponent> Child(Component);
		const auto Generation = OwnershipGeneration_;
		if (Generation == UINT64_MAX)
			throw std::overflow_error("Ownership generation exhausted.");
		if (Position > Components_.size())
			throw std::out_of_range("Ownership position is outside the destination.");
		if (Component.Owner_)
			throw std::invalid_argument("Adoption requires an unowned component.");
		ValidateOwnershipDestination(Component);
		PrepareOwnedComponentAdoption(Component);
		if (Self->Target != this || !Child || OwnershipGeneration_ != Generation)
			throw std::logic_error("Adoption preparation was superseded.");
		if (Component.Owner_)
			throw std::invalid_argument("Adoption endpoints changed during preparation.");
		ValidateOwnershipDestination(Component);
		Detail::ReserveAppendCapacity(Components_);
		ValidatePreparedOwnedComponentAdoption(Component);
		if (Self->Target != this || !Child || OwnershipGeneration_ != Generation)
			throw std::logic_error("Adoption validation was superseded.");
		if (Component.Owner_ || Construction_.GetMode() != Component.Construction_.GetMode())
			throw std::invalid_argument("Adoption endpoints changed during validation.");
		auto Change = PrepareOwnershipChange({ nullptr, this, std::span(&Child, 1), Position });
		const auto Current = [&]
		{
			return Self->Target == this && Child && OwnershipGeneration_ == Generation && !Component.Owner_;
		};
		if (!Current())
			throw std::logic_error("Adoption transaction preparation was superseded.");
		const bool PreparedCurrent = !Change || Change->IsCurrent();
		if (!Current() || !PreparedCurrent)
			throw std::logic_error("Adoption transaction validation was superseded.");
		ValidateOwnershipDestination(Component);
		return Change;
	}

	void TComponent::CommitAdoption(TComponentPtr<TComponent>&& Component, std::size_t Position) noexcept
	{
		Component->Owner_ = this;
		Components_.insert(Components_.begin() + Position, std::move(Component));
		++OwnershipGeneration_;
		NotifyReadiness();
		OwnedComponentAdded(*Components_[Position]);
	}

	TComponentPtr<TComponent> TComponent::Extract(TComponent& Component)
	{
		TDispatchScope Scope(Context_);
		CheckMutable();
		Component.CheckMutable();
		if (Component.Owner_ != this)
		{
			throw std::invalid_argument("Extract requires a direct owned child.");
		}
		if (OwnershipGeneration_ == UINT64_MAX)
			throw std::overflow_error("Ownership generation exhausted.");
		const auto Self = Lifetime_;
		const TComponentRef<TComponent> Child(Component);
		const auto Generation = OwnershipGeneration_;
		PrepareOwnedComponentRemoval(Component);
		if (Self->Target != this || !Child || OwnershipGeneration_ != Generation)
			throw std::logic_error("Removal preparation was superseded.");
		CheckMutable();
		Component.CheckMutable();
		CheckRelationship(Component);
		if (Component.Owner_ != this)
			throw std::invalid_argument("Removal endpoints changed during preparation.");
		ValidatePreparedOwnedComponentRemoval(Component);
		if (Self->Target != this || !Child || OwnershipGeneration_ != Generation || Component.Owner_ != this)
			throw std::logic_error("Removal validation was superseded.");
		auto Change = PrepareOwnershipChange({ this, nullptr, std::span(&Child, 1), 0 });
		const auto Current = [&]
		{
			return Self->Target == this && Child && OwnershipGeneration_ == Generation && Component.Owner_ == this;
		};
		if (!Current())
			throw std::logic_error("Removal transaction preparation was superseded.");
		const bool PreparedCurrent = !Change || Change->IsCurrent();
		if (!Current() || !PreparedCurrent)
			throw std::logic_error("Removal transaction validation was superseded.");
		CheckRelationship(Component);
		const auto Position = std::find_if(Components_.begin(), Components_.end(),
			[&](const auto& Child)
			{
				return Child.get() == &Component;
			});
		auto Result = std::move(*Position);
		Components_.erase(Position);
		Result->Owner_ = nullptr;
		++OwnershipGeneration_;
		NotifyReadiness();
		OwnedComponentRemoved(*Result);
		if (Change)
		{
			Change->Publish();
			Change->Complete();
		}
		return Result;
	}

	void TComponent::Erase(TComponent& Component)
	{
		auto Removed = Extract(Component);
	}

	void TComponent::MoveOwnedComponent(TComponent& Component, std::size_t Position)
	{
		TDispatchScope Scope(Context_);
		CheckMutable();
		CheckRelationship(Component);
		auto* Source = Component.Owner_;
		if (!Source)
			throw std::invalid_argument("Ownership move requires an owned component.");
		Source->CheckMutable();
		CheckRelationship(*Source);
		ValidateOwnershipDestination(Component);
		const bool Same = Source == this;
		const auto Count = Components_.size() - (Same ? 1u : 0u);
		if (Position > Count)
			throw std::out_of_range("Ownership position is outside the destination.");
		const auto At = std::find_if(Source->Components_.begin(), Source->Components_.end(),
			[&](const auto& Entry)
			{
				return Entry.get() == &Component;
			});
		const auto Before = static_cast<std::size_t>(At - Source->Components_.begin());
		if (Same && Before == Position)
			return;
		const auto SourceLife = Source->Lifetime_, DestinationLife = Lifetime_;
		const auto SourceGeneration = Source->OwnershipGeneration_, DestinationGeneration = OwnershipGeneration_;
		const TComponentRef<TComponent> Child(Component);
		if (SourceGeneration == UINT64_MAX || DestinationGeneration == UINT64_MAX)
			throw std::overflow_error("Ownership generation exhausted.");
		const auto Current = [&]
		{
			return SourceLife->Target == Source && DestinationLife->Target == this && Child && Child.Get()->Owner_ == Source &&
				Source->OwnershipGeneration_ == SourceGeneration && OwnershipGeneration_ == DestinationGeneration;
		};
		if (!Same)
		{
			Source->PrepareOwnedComponentRemoval(Component);
			if (!Current())
				throw std::logic_error("Ownership move removal was superseded.");
			PrepareOwnedComponentAdoption(Component);
			if (!Current())
				throw std::logic_error("Ownership move adoption was superseded.");
			Detail::ReserveAppendCapacity(Components_);
			Source->ValidatePreparedOwnedComponentRemoval(Component);
			if (!Current())
				throw std::logic_error("Ownership move removal validation was superseded.");
			ValidatePreparedOwnedComponentAdoption(Component);
			if (!Current())
				throw std::logic_error("Ownership move adoption validation was superseded.");
		}
		auto Change = Source->PrepareOwnershipChange({ Source, this, std::span(&Child, 1), Position });
		if (!Current())
			throw std::logic_error("Ownership move preparation was superseded.");
		const bool PreparedCurrent = !Change || Change->IsCurrent();
		if (!Current() || !PreparedCurrent)
			throw std::logic_error("Ownership move preparation was superseded.");
		CheckRelationship(*Source);
		ValidateOwnershipDestination(Component);
		auto Moving = std::move(Source->Components_[Before]);
		Source->Components_.erase(Source->Components_.begin() + Before);
		Components_.insert(Components_.begin() + Position, std::move(Moving));
		Component.Owner_ = this;
		++OwnershipGeneration_;
		if (!Same)
			++Source->OwnershipGeneration_;
		NotifyReadiness();
		if (Change)
		{
			Change->Publish();
			Change->Complete();
		}
		if (!Child || Child.Get()->Owner_ != this)
			throw std::logic_error("Ownership move completion was superseded.");
	}

	void TComponent::EraseOwnedComponents(std::span<const TComponentRef<TComponent>> Components)
	{
		TDispatchScope Scope(Context_);
		CheckMutable();
		if (Components.empty())
			throw std::invalid_argument("Batch removal requires components.");
		const auto Self = Lifetime_;
		const auto Generation = OwnershipGeneration_;
		if (Generation == UINT64_MAX)
			throw std::overflow_error("Ownership generation exhausted.");
		std::vector<TComponentRef<TComponent>> Targets(Components.begin(), Components.end());
		const auto Validate = [&](const TComponentRef<TComponent>& Ref)
		{
			auto* Child = Ref.Get();
			if (!Child || Child->Owner_ != this)
				throw std::invalid_argument("Batch removal requires live direct children.");
			CheckRelationship(*Child);
		};
		std::unordered_set<TComponentId> Identities;
		Identities.reserve(Targets.size());
		for (const auto& Ref : Targets)
		{
			Validate(Ref);
			if (!Identities.emplace(Ref.GetIdentity()).second)
				throw std::invalid_argument("Batch removal requires distinct children.");
		}
		std::vector<TComponentPtr<TComponent>> Retired;
		Retired.reserve(Targets.size());
		PrepareOwnedComponentsRemoval(Targets);
		if (Self->Target != this || OwnershipGeneration_ != Generation ||
			std::any_of(Targets.begin(), Targets.end(),
				[&](const auto& Ref)
				{
					return !Ref || Ref.Get()->Owner_ != this;
				}))
			throw std::logic_error("Batch removal preparation was superseded.");
		CheckMutable();
		for (const auto& Ref : Targets)
			Validate(Ref);
		ValidatePreparedOwnedComponentsRemoval(Targets);
		if (Self->Target != this || OwnershipGeneration_ != Generation ||
			std::any_of(Targets.begin(), Targets.end(),
				[&](const auto& Ref)
				{
					return !Ref || Ref.Get()->Owner_ != this;
				}))
			throw std::logic_error("Batch removal validation was superseded.");
		auto Change = PrepareOwnershipChange({ this, nullptr, Targets, 0 });
		const auto Current = [&]
		{
			return Self->Target == this && OwnershipGeneration_ == Generation &&
				std::all_of(Targets.begin(), Targets.end(),
					[&](const auto& Ref)
					{
						return Ref && Ref.Get()->Owner_ == this;
					});
		};
		if (!Current())
			throw std::logic_error("Batch removal transaction preparation was superseded.");
		const bool PreparedCurrent = !Change || Change->IsCurrent();
		if (!Current() || !PreparedCurrent)
			throw std::logic_error("Batch removal transaction validation was superseded.");
		CheckMutable();
		for (const auto& Ref : Targets)
			Validate(Ref);
		auto Next = Components_.begin();
		for (auto At = Components_.begin(); At != Components_.end(); ++At)
		{
			if (Identities.contains((*At)->Identity_))
			{
				(*At)->Owner_ = nullptr;
				Retired.push_back(std::move(*At));
			}
			else
			{
				if (Next != At)
					*Next = std::move(*At);
				++Next;
			}
		}
		Components_.erase(Next, Components_.end());
		++OwnershipGeneration_;
		OwnedComponentsRemoved(Targets);
		if (Change)
		{
			Change->Publish();
			Change->Complete();
		}
		while (!Retired.empty())
			Retired.pop_back();
	}

} // namespace Dcl
