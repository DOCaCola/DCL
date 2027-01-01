#pragma once
#include <dcl/accessibility.hpp>
#include <exception>

namespace Dcl::Detail
{
	struct TAccessibleDisconnectionIdentity
	{
	};

	class TAccessibleDisconnectionBackend
	{
	public:
		DCL_API explicit TAccessibleDisconnectionBackend(TUiContext&);
		DCL_API virtual ~TAccessibleDisconnectionBackend();
		TAccessibleDisconnectionBackend(const TAccessibleDisconnectionBackend&) = delete;
		TAccessibleDisconnectionBackend& operator=(const TAccessibleDisconnectionBackend&) = delete;
		virtual void DisconnectSubtree(TComponent&) noexcept = 0;

		const std::shared_ptr<const TAccessibleDisconnectionIdentity>& Identity() const noexcept
		{
			return Identity_;
		}

	private:
		TUiContext& Context_;
		const std::shared_ptr<const TAccessibleDisconnectionIdentity> Identity_;
	};

	class TAccessibleBinding
	{
	public:
		virtual ~TAccessibleBinding() = default;
		virtual void Compare(std::span<const TAccessibleChange>) noexcept = 0;
		virtual void NotificationFailed(std::exception_ptr) noexcept = 0;
		virtual void Disconnect() noexcept = 0;

		std::uint64_t PublicationSequence() const noexcept
		{
			return PublicationSequence_;
		}

	private:
		friend class TAccessiblePublicationBatch;
		TAccessiblePublicationBatch* PendingBatch_ = nullptr;
		TAccessibleBinding* NextPending_ = nullptr;
		std::shared_ptr<TAccessibleBinding> PendingHold_;
		std::vector<TAccessibleChange> PendingChanges_;
		bool PendingFailed_ = false;
		std::uint64_t PublicationSequence_ = 0;
	};

	class TAccessiblePublicationBatch
	{
	public:
		DCL_API explicit TAccessiblePublicationBatch(TUiContext&);
		DCL_API ~TAccessiblePublicationBatch() noexcept;
		TAccessiblePublicationBatch(const TAccessiblePublicationBatch&) = delete;
		TAccessiblePublicationBatch& operator=(const TAccessiblePublicationBatch&) = delete;
		DCL_API void Add(const std::shared_ptr<TAccessibleBinding>&, std::span<const TAccessibleChange>) noexcept;

	private:
		friend struct TAccessibilityAccess;
		void Drain() noexcept;
		TUiContext& Context_;
		TAccessiblePublicationBatch* Previous_;
		TAccessiblePublicationBatch& Root_;
		TAccessibleBinding* First_ = nullptr;
		TAccessibleBinding* Last_ = nullptr;
		void (*Completion_)() noexcept = nullptr;
	};

	struct TAccessibilityAccess
	{
		static void MarkStock(TAccessiblePeer&) noexcept;
		static bool IsStock(const TAccessiblePeer&) noexcept;

		template<class P, class... A>
		static std::unique_ptr<P> MakeStockPeer(A&&... Args)
		{
			auto Peer = std::make_unique<P>(std::forward<A>(Args)...);
			MarkStock(*Peer);
			return Peer;
		}

		DCL_API static bool HasBindingsOnThread() noexcept;
		DCL_API static bool Ready(const TComponent&);
		DCL_API static bool PublicationActive(const TUiContext&) noexcept;
		DCL_API static const TAccessiblePublicationBatch* PublicationToken(const TUiContext&) noexcept;
		DCL_API static void Checkpoint(TUiContext&) noexcept;
		DCL_API static void AfterPublication(TUiContext&, void (*)() noexcept) noexcept;
		DCL_API static TAccessiblePartId NewPartId(TComponent&, TAccessiblePartId Count = 1);
		DCL_API static void AdvancePartSequenceForTesting(TUiContext&, TAccessiblePartId);
		DCL_API static std::unique_ptr<TAccessiblePeer> Create(TComponent&);
		DCL_API static void Attach(TComponent&, std::unique_ptr<TAccessiblePeer>, const std::shared_ptr<TAccessibleBinding>&);
		DCL_API static void Retire(TComponent&) noexcept;
		static void DisconnectSubtree(TComponent&) noexcept;
		static void RegisterDisconnection(TUiContext&, TAccessibleDisconnectionBackend&);
		static void UnregisterDisconnection(TUiContext&, TAccessibleDisconnectionBackend&) noexcept;
		static const std::shared_ptr<const TAccessibleDisconnectionIdentity>& DisconnectionIdentity(TUiContext&) noexcept;
		DCL_API static TAccessiblePeer* Peer(TComponent&);
		DCL_API static std::shared_ptr<TAccessibleBinding> Binding(TComponent&);
		DCL_API static TAccessibleSnapshot Resolve(const TComponent&, TAccessiblePartId, TAccessibleSnapshot);
		DCL_API static void Changed(TComponent&, std::span<const TAccessibleChange>);
	};
}
