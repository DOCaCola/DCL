#pragma once
#include <dcl/component.hpp>
#include <memory>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include <limits>
#include <stdexcept>

namespace Dcl::Detail
{
	class TNativeCommandDrain
	{
		std::uint64_t Sequence_ = 1;
		std::size_t NativeDepth_ = 0;

	public:
		const std::uint64_t& Sequence() const noexcept
		{
			return Sequence_;
		}

		void ObserveEmpty() noexcept
		{
			if (!NativeDepth_ && Sequence_ != UINT64_MAX)
				++Sequence_;
		}

		class TNativeLoop
		{
			TNativeCommandDrain& Drain_;

		public:
			// A nested pump must not reclaim IDs while an enclosing native call can still post a command.
			explicit TNativeLoop(TNativeCommandDrain& Drain) noexcept
				: Drain_(Drain)
			{
				++Drain_.NativeDepth_;
			}

			~TNativeLoop()
			{
				--Drain_.NativeDepth_;
			}

			TNativeLoop(const TNativeLoop&) = delete;
			TNativeLoop& operator=(const TNativeLoop&) = delete;
		};
	};

	struct TNativeCommandIdentityOwner
	{
		virtual ~TNativeCommandIdentityOwner() = default;
		virtual bool IdentityCurrent(const TComponent&, const TComponent&, const void*) const noexcept = 0;
	};

	class TNativeCommandIds
	{
	public:
		static constexpr unsigned First = 0x8000, Count = 0x7000, None = Count;

		struct TSlot
		{
			TComponentRef<TComponent> Item, Root;
			std::weak_ptr<TNativeCommandIdentityOwner> Owner;
			unsigned Next = None;
			std::uint64_t ReleasedAt = 0;
			bool PendingRelease = false;
		};

	private:
		struct TData
		{
			std::vector<TSlot> Slots;
			std::unordered_map<TComponentId, unsigned> Owners;
			unsigned Free = None, Quarantine = None;

			void Release(unsigned Index, std::uint64_t Sequence, bool Pending = false) noexcept
			{
				auto& S = Slots[Index];
				Owners.erase(S.Item.GetIdentity());
				S.Item = {};
				S.Root = {};
				S.Owner.reset();
				S.ReleasedAt = Sequence;
				S.PendingRelease = Pending;
				S.Next = Quarantine;
				Quarantine = Index;
			}

			void Reclaim(std::uint64_t Sequence) noexcept
			{
				auto* Link = &Quarantine;
				while (*Link != None)
				{
					const auto Index = *Link;
					auto& Slot = Slots[Index];
					if (!Slot.PendingRelease && Slot.ReleasedAt < Sequence)
					{
						*Link = Slot.Next;
						Slot.Next = Free;
						Free = Index;
					}
					else
						Link = &Slot.Next;
				}
			}
		};

		std::unique_ptr<TData> Data_;
		std::uint64_t Revision_ = 1;
		const void* Binding_;
		const std::uint64_t& DrainSequence_;

		bool Live(const TSlot& S) const noexcept
		{
			const auto Owner = S.Owner.lock();
			const auto* Item = S.Item.Get();
			const auto* Root = S.Root.Get();
			return Owner && Item && Root && Owner->IdentityCurrent(*Item, *Root, Binding_);
		}

		void ReserveChange(std::size_t SlotsInUse) const
		{
			if (DrainSequence_ == UINT64_MAX)
				throw std::overflow_error("Native command drain sequence exhausted.");
			if (SlotsInUse >= UINT64_MAX - 1 || Revision_ >= UINT64_MAX - SlotsInUse - 1)
				throw std::overflow_error("Native command identity revision exhausted.");
		}

	public:
		explicit TNativeCommandIds(const void* Binding, const std::uint64_t& DrainSequence)
			: Binding_(Binding)
			, DrainSequence_(DrainSequence)
		{
		}

		std::uint64_t Revision() const noexcept
		{
			return Revision_;
		}
#ifdef DCL_RUNTIME_INSTRUMENTED
		void AdvanceRevisionForTesting(std::uint64_t Revision)
		{
			Revision_ = Revision;
		}
#endif
		bool Matches(unsigned Id, TComponentId Item) const noexcept
		{
			return Data_ && Id >= First && Id - First < Data_->Slots.size() && Data_->Slots[Id - First].Item.GetIdentity() == Item &&
				Live(Data_->Slots[Id - First]);
		}

		std::size_t LiveCount() const noexcept
		{
			std::size_t N = 0;
			if (Data_)
				for (const auto& S : Data_->Slots)
					if (S.Item.GetIdentity() && Live(S))
						++N;
			return N;
		}

		void Release(TComponentId Item) noexcept
		{
			if (!Data_)
				return;
			const auto I = Data_->Owners.find(Item);
			if (I == Data_->Owners.end())
				return;
			if (Revision_ == UINT64_MAX)
				std::terminate();
			Data_->Release(I->second, DrainSequence_);
			++Revision_;
		}

		class TReservation
		{
			TNativeCommandIds& Pool_;
			std::uint64_t Before_, Published_ = 0;
			bool RequiresDrain_ = false;
			std::unique_ptr<TData> Candidate_;

			TData& Write(bool Cleanup = false)
			{
				if (Published_)
					throw std::logic_error("Native command identity reservation is already published.");
				if (Cleanup)
				{
					if (Pool_.Revision_ == UINT64_MAX)
						throw std::overflow_error("Native command identity revision exhausted.");
				}
				else
				{
					Pool_.ReserveChange(Candidate_ ? Candidate_->Owners.size() : Pool_.Data_ ? Pool_.Data_->Owners.size() : 0);
					RequiresDrain_ = true;
				}
				if (!Candidate_)
				{
					Candidate_ = Pool_.Data_ ? std::make_unique<TData>(*Pool_.Data_) : std::make_unique<TData>();
					for (unsigned I = 0; I < Candidate_->Slots.size(); ++I)
						if (Candidate_->Slots[I].Item.GetIdentity() && !Pool_.Live(Candidate_->Slots[I]))
							Candidate_->Release(I, Pool_.DrainSequence_, true);
				}
				Candidate_->Reclaim(Pool_.DrainSequence_);
				return *Candidate_;
			}

			void ReserveRemaining() const
			{
				if (Candidate_->Owners.size() > UINT64_MAX - Pool_.Revision_ - 1)
					throw std::overflow_error("Native command identity cleanup reserve exhausted.");
			}

		public:
			explicit TReservation(TNativeCommandIds& Pool)
				: Pool_(Pool)
				, Before_(Pool.Revision_)
			{
			}

			bool Current() const noexcept
			{
				return Pool_.Revision_ == (Published_ ? Published_ : Before_) &&
					(Published_ || !RequiresDrain_ || Pool_.DrainSequence_ != UINT64_MAX);
			}

			std::uint16_t Resolve(TComponent& Item, TComponent& Root, const std::shared_ptr<TNativeCommandIdentityOwner>& Owner)
			{
				if (!Current())
					throw std::logic_error("Native command identity preparation was superseded.");
				const auto* D = !Published_ && Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				if (D)
					if (const auto I = D->Owners.find(Item.GetIdentity()); I != D->Owners.end())
					{
						const auto& S = D->Slots[I->second];
						if (S.Item.Get() == &Item && S.Root.Get() == &Root && S.Owner.lock() == Owner && Pool_.Live(S))
							return static_cast<std::uint16_t>(First + I->second);
					}
				auto& W = Write();
				if (const auto Old = W.Owners.find(Item.GetIdentity()); Old != W.Owners.end())
					W.Release(Old->second, Pool_.DrainSequence_, true);
				Pool_.ReserveChange(W.Owners.size() + 1);
				unsigned Index = W.Free;
				if (Index == None)
				{
					if (W.Slots.size() == Count)
						throw std::overflow_error("Native command live item capacity exhausted.");
					Index = static_cast<unsigned>(W.Slots.size());
					W.Slots.emplace_back();
				}
				else
					W.Free = W.Slots[Index].Next;
				W.Owners.emplace(Item.GetIdentity(), Index);
				W.Slots[Index] = { TComponentRef<TComponent>(Item), TComponentRef<TComponent>(Root), Owner, None };
				return static_cast<std::uint16_t>(First + Index);
			}

			void RetireRoot(TComponentId Root)
			{
				if (!Current())
					throw std::logic_error("Native command identity preparation was superseded.");
				const auto* D = Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				if (!D ||
					std::none_of(D->Slots.begin(), D->Slots.end(),
						[&](const auto& S)
						{
							return S.Item.GetIdentity() && S.Root.GetIdentity() == Root;
						}))
					return;
				auto& W = Write(true);
				for (unsigned I = 0; I < W.Slots.size(); ++I)
					if (W.Slots[I].Item.GetIdentity() && W.Slots[I].Root.GetIdentity() == Root)
						W.Release(I, Pool_.DrainSequence_, true);
				ReserveRemaining();
			}

			void RetireItem(TComponentId Item)
			{
				if (!Current())
					throw std::logic_error("Native command identity preparation was superseded.");
				const auto* D = Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				if (!D || !D->Owners.contains(Item))
					return;
				auto& W = Write(true);
				if (const auto At = W.Owners.find(Item); At != W.Owners.end())
					W.Release(At->second, Pool_.DrainSequence_, true);
				ReserveRemaining();
			}

			std::uint16_t Relocate(TComponent& Item, TComponent& Root, const std::shared_ptr<TNativeCommandIdentityOwner>& Owner)
			{
				if (!Current())
					throw std::logic_error("Native command identity preparation was superseded.");
				const auto* D = Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				if (D)
					if (const auto At = D->Owners.find(Item.GetIdentity()); At != D->Owners.end())
					{
						const auto Index = At->second;
						const auto& Before = D->Slots[Index];
						if (Before.Item.Get() == &Item && Pool_.Live(Before))
						{
							if (Before.Root.Get() != &Root || Before.Owner.lock() != Owner)
							{
								auto& Slot = Write().Slots[Index];
								Slot.Root = TComponentRef<TComponent>(Root);
								Slot.Owner = Owner;
							}
							return static_cast<std::uint16_t>(First + Index);
						}
					}
				return Resolve(Item, Root, Owner);
			}

			void RelocateExisting(TComponent& Item, TComponent& Root, const std::shared_ptr<TNativeCommandIdentityOwner>& Owner)
			{
				const auto* D = Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				if (D)
					if (const auto At = D->Owners.find(Item.GetIdentity()); At != D->Owners.end())
						if (Pool_.Live(D->Slots[At->second]))
							Relocate(Item, Root, Owner);
			}

			std::size_t LiveCount() const noexcept
			{
				return Candidate_ && !Published_ ? Candidate_->Owners.size() : Pool_.LiveCount();
			}

			bool Matches(unsigned Id, TComponentId Item) const noexcept
			{
				const auto* D = !Published_ && Candidate_ ? Candidate_.get() : Pool_.Data_.get();
				return D && Id >= First && Id - First < D->Slots.size() && D->Slots[Id - First].Item.GetIdentity() == Item;
			}

			void Publish() noexcept
			{
				if (Published_)
					return;
				if (!Current())
					std::terminate();
				if (Candidate_)
				{
					for (auto Index = Candidate_->Quarantine; Index != None; Index = Candidate_->Slots[Index].Next)
					{
						auto& Slot = Candidate_->Slots[Index];
						if (Slot.PendingRelease)
						{
							Slot.ReleasedAt = Pool_.DrainSequence_;
							Slot.PendingRelease = false;
						}
					}
					Pool_.Data_.swap(Candidate_);
					++Pool_.Revision_;
				}
				Published_ = Pool_.Revision_;
			}
		};
	};
}
