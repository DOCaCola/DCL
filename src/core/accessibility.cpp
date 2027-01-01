#include "accessibility_access.hpp"
#include "presentation_values.hpp"
#include <algorithm>
#include <limits>
#include <utility>

namespace Dcl
{
	struct TAccessiblePeer::TState
	{
		TComponentRef<TComponent> Owner;
		std::shared_ptr<Detail::TAccessibleBinding> Binding;
		bool Stock = false;

		explicit TState(TComponent& C)
			: Owner(C)
		{
		}
	};

	TAccessiblePeer::TAccessiblePeer(TComponent& Owner)
		: State_(std::make_unique<TState>(Owner))
	{
		Owner.GetContext().CheckThread();
	}

	TAccessiblePeer::~TAccessiblePeer() = default;

	TAccessibleSnapshot TAccessiblePeer::Read(TAccessiblePartId Part) const
	{
		const auto Patterns = GetPatterns(Part);
		auto State = ReadState(Part);
		State.Patterns = Patterns;
		return State;
	}

	TAccessiblePartId TAccessiblePeer::NewPartId()
	{
		auto* Owner = State_->Owner.Get();
		if (!Owner)
			throw std::logic_error("An unavailable accessibility peer cannot allocate parts.");
		return Detail::TAccessibilityAccess::NewPartId(*Owner);
	}

	void TAccessiblePeer::PublishChanges(std::span<const TAccessibleChange> Changes)
	{
		auto* Owner = State_->Owner.Get();
		if (!Owner)
			throw std::logic_error("An unavailable accessibility peer cannot publish changes.");
		TDispatchScope Dispatch(Owner->GetContext());
		Detail::TAccessibilityAccess::Changed(*Owner, Changes);
	}

	std::unique_ptr<TAccessiblePeer> TComponent::CreateAccessibilityPeer()
	{
		return {};
	}

	void TComponent::PublishAccessibilityChanges(std::span<const TAccessibleChange> Changes)
	{
		Detail::TAccessibilityAccess::Changed(*this, Changes);
	}

	const Detail::TAuthoredAccessibility* TComponent::GetAuthoredAccessibility() const
	{
		return nullptr;
	}

	namespace Detail
	{
		void TAccessibilityAccess::MarkStock(TAccessiblePeer& Peer) noexcept
		{
			Peer.State_->Stock = true;
		}

		bool TAccessibilityAccess::IsStock(const TAccessiblePeer& Peer) noexcept
		{
			return Peer.State_->Stock;
		}

		bool TAccessibilityAccess::Ready(const TComponent& C)
		{
			C.GetContext().CheckThread();
			return C.IsReady() && !C.IsLoading();
		}

		TAccessiblePartId TAccessibilityAccess::NewPartId(TComponent& Owner, TAccessiblePartId Count)
		{
			auto& Context = Owner.GetContext();
			Context.CheckThread();
			auto& Next = Context.NextAccessiblePartId_;
			if (Count > std::numeric_limits<TAccessiblePartId>::max() - Next)
				throw std::overflow_error("Accessible part identity exhausted.");
			return std::exchange(Next, Next + Count);
		}

		void TAccessibilityAccess::AdvancePartSequenceForTesting(TUiContext& Context, TAccessiblePartId Next)
		{
			Context.CheckThread();
			if (Next < Context.NextAccessiblePartId_)
				throw std::invalid_argument("Accessible part identities cannot be reused.");
			Context.NextAccessiblePartId_ = Next;
		}

		TAccessiblePublicationBatch::TAccessiblePublicationBatch(TUiContext& C)
			: Context_(C)
			, Previous_(C.AccessibleBatch_)
			, Root_(Previous_ ? Previous_->Root_ : *this)
		{
			C.CheckThread();
			C.AccessibleBatch_ = this;
		}

		TAccessiblePublicationBatch::~TAccessiblePublicationBatch() noexcept
		{
			if (Context_.AccessibleBatch_ != this)
				std::terminate();
			if (!Previous_)
				Drain();
			Context_.AccessibleBatch_ = Previous_;
			if (!Previous_ && Completion_)
				Completion_();
		}

		void TAccessiblePublicationBatch::Drain() noexcept
		{
			while (First_)
			{
				auto* Binding = First_;
				First_ = Binding->NextPending_;
				if (!First_)
					Last_ = nullptr;
				auto Hold = std::move(Binding->PendingHold_);
				auto Changes = std::move(Binding->PendingChanges_);
				Binding->PendingChanges_.clear();
				const bool Failed = Binding->PendingFailed_;
				Binding->PendingBatch_ = nullptr;
				Binding->NextPending_ = nullptr;
				Binding->PendingFailed_ = false;
				if (!Failed)
					Binding->Compare(Changes);
			}
		}

		void TAccessibilityAccess::Checkpoint(TUiContext& C) noexcept
		{
			if (auto* Batch = C.AccessibleBatch_)
				Batch->Root_.Drain();
		}

		bool TAccessibilityAccess::PublicationActive(const TUiContext& C) noexcept
		{
			return C.AccessibleBatch_ != nullptr;
		}

		const TAccessiblePublicationBatch* TAccessibilityAccess::PublicationToken(const TUiContext& C) noexcept
		{
			return C.AccessibleBatch_;
		}

		void TAccessibilityAccess::AfterPublication(TUiContext& C, void (*Function)() noexcept) noexcept
		{
			if (auto* Batch = C.AccessibleBatch_)
			{
				auto& Completion = Batch->Root_.Completion_;
				if (Completion && Completion != Function)
					std::terminate();
				Completion = Function;
			}
		}

		void TAccessiblePublicationBatch::Add(const std::shared_ptr<TAccessibleBinding>& B, std::span<const TAccessibleChange> Changes) noexcept
		{
			++B->PublicationSequence_;
			auto& R = Root_;
			if (B->PendingBatch_ != &R)
			{
				B->PendingBatch_ = &R;
				B->PendingHold_ = B;
				B->NextPending_ = nullptr;
				B->PendingFailed_ = false;
				if (R.Last_)
					R.Last_->NextPending_ = B.get();
				else
					R.First_ = B.get();
				R.Last_ = B.get();
			}
			if (B->PendingFailed_)
				return;
			try
			{
				for (const auto& Change : Changes)
					if (std::none_of(B->PendingChanges_.begin(), B->PendingChanges_.end(),
							[&](const auto& Existing)
							{
								return Existing.Part == Change.Part && Existing.Kind == Change.Kind;
							}))
						B->PendingChanges_.push_back(Change);
			}
			catch (...)
			{
				B->PendingFailed_ = true;
				B->NotificationFailed(std::current_exception());
			}
		}

		std::unique_ptr<TAccessiblePeer> TAccessibilityAccess::Create(TComponent& C)
		{
			C.CheckMutable();
			if (!C.IsConstructionComplete())
				throw std::logic_error("Accessibility peers require completed construction.");
			return C.CreateAccessibilityPeer();
		}

		namespace
		{
			thread_local std::size_t AttachedAccessibilityBindings = 0;
		}

		bool TAccessibilityAccess::HasBindingsOnThread() noexcept
		{
			return AttachedAccessibilityBindings != 0;
		}

		void TAccessibilityAccess::Attach(TComponent& C, std::unique_ptr<TAccessiblePeer> Peer, const std::shared_ptr<TAccessibleBinding>& Binding)
		{
			C.CheckMutable();
			if (!Peer || Peer->State_->Owner.Get() != &C || !Binding)
				throw std::invalid_argument("Accessibility binding requires its owner peer.");
			if (C.AccessibilityPeer_)
				throw std::logic_error("The component already has an accessibility presentation.");
			Peer->State_->Binding = Binding;
			C.AccessibilityPeer_ = std::move(Peer);
			++AttachedAccessibilityBindings;
		}

		void TAccessibilityAccess::Retire(TComponent& C) noexcept
		{
			if (C.AccessibilityPeer_)
			{
				TAccessiblePublicationBatch Retirement(C.GetContext());
				auto Peer = std::move(C.AccessibilityPeer_);
				--AttachedAccessibilityBindings;
				if (auto Binding = Peer->State_->Binding)
					Binding->Disconnect();
				Peer.reset();
			}
		}

		TAccessibleDisconnectionBackend::TAccessibleDisconnectionBackend(TUiContext& C)
			: Context_(C)
			, Identity_(std::make_shared<TAccessibleDisconnectionIdentity>())
		{
			TAccessibilityAccess::RegisterDisconnection(C, *this);
		}

		TAccessibleDisconnectionBackend::~TAccessibleDisconnectionBackend()
		{
			TAccessibilityAccess::UnregisterDisconnection(Context_, *this);
		}

		void TAccessibilityAccess::RegisterDisconnection(TUiContext& C, TAccessibleDisconnectionBackend& Backend)
		{
			C.CheckThread();
			if (C.AccessibleDisconnection_)
				throw std::logic_error("The UI context already has a disconnection backend.");
			C.AccessibleDisconnection_ = &Backend;
		}

		void TAccessibilityAccess::UnregisterDisconnection(TUiContext& C, TAccessibleDisconnectionBackend& Backend) noexcept
		{
			if (!C.IsCurrentThread() || C.AccessibleDisconnection_ != &Backend)
				std::terminate();
			C.AccessibleDisconnection_ = nullptr;
		}

		const std::shared_ptr<const TAccessibleDisconnectionIdentity>& TAccessibilityAccess::DisconnectionIdentity(TUiContext& C) noexcept
		{
			return C.AccessibleDisconnection_->Identity();
		}

		void TAccessibilityAccess::DisconnectSubtree(TComponent& C) noexcept
		{
			if (auto* Backend = C.GetContext().AccessibleDisconnection_)
				Backend->DisconnectSubtree(C);
		}

		TAccessiblePeer* TAccessibilityAccess::Peer(TComponent& C)
		{
			C.GetContext().CheckThread();
			return C.AccessibilityPeer_.get();
		}

		std::shared_ptr<TAccessibleBinding> TAccessibilityAccess::Binding(TComponent& C)
		{
			C.GetContext().CheckThread();
			return C.AccessibilityPeer_ ? C.AccessibilityPeer_->State_->Binding : nullptr;
		}

		TAccessibleSnapshot TAccessibilityAccess::Resolve(const TComponent& C, TAccessiblePartId Part, TAccessibleSnapshot Value)
		{
			C.GetContext().CheckThread();
			(void)AccessibleRoleName(Value.Role);
			if (Value.Role == TAccessibleRole::Auto)
				throw std::logic_error("A class accessibility snapshot requires its actual semantic role.");
			if (Part == 0)
				if (const auto* Authored = C.GetAuthoredAccessibility())
				{
					ValidateAccessibleText(Authored->Name);
					ValidateAccessibleText(Authored->Description);
					(void)AccessibleRoleName(Authored->Role);
					if (const auto* Text = std::get_if<TExplicitAccessibleText>(&Authored->Name))
						Value.Name = Text->Text;
					if (const auto* Text = std::get_if<TExplicitAccessibleText>(&Authored->Description))
						Value.Description = Text->Text;
					if (Authored->View != TAccessibleViewMembership::Content)
						Value.View = Authored->View;
					if (Authored->Role != TAccessibleRole::Auto)
						Value.Role = Authored->Role;
				}
			return Value;
		}

		void TAccessibilityAccess::Changed(TComponent& C, std::span<const TAccessibleChange> Changes)
		{
			C.GetContext().CheckThread();
			if (Changes.empty() || !C.AccessibilityPeer_)
				return;
			const auto Binding = C.AccessibilityPeer_->State_->Binding;
			if (!Binding)
				return;
			if (auto* Batch = C.GetContext().AccessibleBatch_)
				Batch->Add(Binding, Changes);
			else
			{
				TAccessiblePublicationBatch Publication(C.GetContext());
				Publication.Add(Binding, Changes);
			}
		}
	}
}
