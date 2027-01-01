#pragma once
#include <dcl/persistence.hpp>

namespace Dcl
{
	struct TFormFragment;
	class TEditingSession;

	namespace Detail
	{
		struct TEditingIdentity;
		struct TDocumentEditStorage;
		struct TEditingSessionStorage;
		struct TSavedDocumentSlot;
		struct TEditingAccess;
		struct TEditingObserverSlot;
		struct TChangeEnvelopeStorage;
	}

	class TDocumentSnapshot
	{
	public:
		TDocumentSnapshot() noexcept = default;
		TDocumentSnapshot(const TDocumentSnapshot&) noexcept = default;
		TDocumentSnapshot& operator=(const TDocumentSnapshot&) noexcept = default;
		TDocumentSnapshot(TDocumentSnapshot&&) noexcept = default;
		TDocumentSnapshot& operator=(TDocumentSnapshot&&) noexcept = default;
		explicit operator bool() const noexcept;
		const TFormDocument& GetDocument() const;

	private:
		friend class TEditingSession;
		friend class TDocumentChangeEnvelope;
		TDocumentSnapshot(std::shared_ptr<const Detail::TEditingIdentity> Identity, std::shared_ptr<const TFormDocument> Document) noexcept;
		std::shared_ptr<const Detail::TEditingIdentity> Identity_;
		std::shared_ptr<const TFormDocument> Document_;
	};

	struct TPasteResult;

	class TDocumentEdit
	{
	public:
		~TDocumentEdit();
		TDocumentEdit(TDocumentEdit&&) noexcept;
		TDocumentEdit& operator=(TDocumentEdit&&) noexcept;
		TDocumentEdit(const TDocumentEdit&) = delete;
		TDocumentEdit& operator=(const TDocumentEdit&) = delete;
		bool IsUsable() const noexcept;
		const TFormDocument& GetDocument() const;
		TDocumentEdit Fork() const;
		TFormDocument Validate() const;
		void SetProperties(std::string_view Id, std::span<const TFormProperty> Patch);
		void AddModule(std::string_view RelativeFile, TFormModuleSource Source);
		void RemoveModule(std::string_view Name);
		void SetFrameDefinition(std::string_view Id, const std::filesystem::path& Source, std::string_view RelativeFile,
			const TFormDocument& Definition, TLogicalPoint Position);
		void RevertFrameValue(std::string_view Id, std::string_view Key, bool Event);
		void Rename(std::string_view Id, std::string_view Name);
		void SetEventSymbol(std::string_view Id, std::string_view Event, std::string_view Symbol);
		void SetResultSelection(std::span<const std::string_view> Ids);
		void ClearEvent(std::string_view Id, std::string_view Event);
		std::string Insert(std::string_view Class, std::string_view Owner, std::optional<std::string_view> Parent, std::string_view Name,
			bool AutoName = true, std::span<const TFormProperty> Patch = {}, std::optional<std::size_t> OwningPosition = {},
			std::optional<std::size_t> VisualPosition = {});
		void Delete(std::span<const std::string_view> Ids);
		void MoveOwner(std::string_view Id, std::string_view Owner, std::optional<std::size_t> Position = {});
		void SetParent(std::string_view Id, std::string_view Parent, std::optional<std::size_t> Position = {});
		void Reorder(std::string_view Container, std::span<const std::string_view> Order);

	private:
		friend class TEditingSession;
		friend TPasteResult PasteComponents(TEditingSession&, const TFormFragment&, std::string_view, std::int64_t, std::int64_t, std::string_view);
		explicit TDocumentEdit(std::unique_ptr<Detail::TDocumentEditStorage> Storage) noexcept;
		Detail::TDocumentEditStorage& GetStorage();
		std::unique_ptr<Detail::TDocumentEditStorage> Storage_;
	};

	// Every instance is prevalidated. Copying preserves validity; publication is idempotent.
	class TPreparedSavedMarker
	{
	public:
		TPreparedSavedMarker(const TPreparedSavedMarker&) noexcept = default;
		TPreparedSavedMarker& operator=(const TPreparedSavedMarker&) noexcept = default;
		void Publish() const noexcept;

	private:
		friend class TEditingSession;
		TPreparedSavedMarker(std::shared_ptr<Detail::TSavedDocumentSlot> Slot, std::shared_ptr<const TFormDocument> Document) noexcept;
		std::shared_ptr<Detail::TSavedDocumentSlot> Slot_;
		std::shared_ptr<const TFormDocument> Document_;
	};

	struct TEditingSessionOptions
	{
		TFormLimits Limits;
		TFormDocumentPolicy DocumentPolicy = TFormDocumentPolicy::Strict;
		std::size_t HistoryLimit = 500;
		bool InitiallySaved = false;
	};

	enum class TComponentChangeKind : std::uint32_t
	{
		None = 0,
		Property = 1,
		EventSymbol = 2,
		Name = 4,
		Owner = 8,
		Parent = 16,
		OwningOrder = 32,
		ZOrder = 64,
		Created = 128,
		Deleted = 256,
		Class = 512,
		ValueCollection = 1024,
		ComponentCollection = 2048,
		Opaque = 4096
	};

	constexpr TComponentChangeKind operator|(TComponentChangeKind A, TComponentChangeKind B) noexcept
	{
		return static_cast<TComponentChangeKind>(static_cast<std::uint32_t>(A) | static_cast<std::uint32_t>(B));
	}
	enum class TDocumentChangeBarrier : std::uint32_t
	{
		None = 0,
		Topology = 1,
		Opaque = 2,
		Document = 4,
		Noncontiguous = 8,
		Namespace = 16
	};

	constexpr TDocumentChangeBarrier operator|(TDocumentChangeBarrier A, TDocumentChangeBarrier B) noexcept
	{
		return static_cast<TDocumentChangeBarrier>(static_cast<std::uint32_t>(A) | static_cast<std::uint32_t>(B));
	}

	struct TComponentChange
	{
		std::string Id, BeforeClass, AfterClass, BeforeName, AfterName, BeforeOwner, AfterOwner;
		std::optional<std::string> BeforeParent, AfterParent;
		TComponentChangeKind Kinds = TComponentChangeKind::None;
		std::vector<std::string> Properties, Events;
		bool operator==(const TComponentChange&) const = default;

		bool Has(TComponentChangeKind Kind) const noexcept
		{
			return (static_cast<std::uint32_t>(Kinds) & static_cast<std::uint32_t>(Kind)) != 0;
		}
	};

	class TDocumentChangeEnvelope
	{
	public:
		const TDocumentSnapshot& GetBefore() const noexcept;
		const TDocumentSnapshot& GetAfter() const noexcept;
		TFormDocumentPolicy GetPolicy() const noexcept;
		std::span<const std::string> GetBeforeSelection() const noexcept;
		std::span<const std::string> GetAfterSelection() const noexcept;
		std::span<const TComponentChange> GetChanges() const noexcept;
		TDocumentChangeBarrier GetBarriers() const noexcept;
		static std::shared_ptr<const TDocumentChangeEnvelope> Compose(
			const TDocumentChangeEnvelope& First, const TDocumentChangeEnvelope& Last, TDocumentChangeBarrier Sticky = TDocumentChangeBarrier::None);

	private:
		friend class TEditingSession;
		friend class TDocumentChangeBatch;
		friend struct Detail::TEditingAccess;
		std::shared_ptr<const TDocumentChangeEnvelope> Reverse() const;
		explicit TDocumentChangeEnvelope(std::shared_ptr<const Detail::TChangeEnvelopeStorage>);
		static std::shared_ptr<const TDocumentChangeEnvelope> Prepare(const TDocumentSnapshot&, const TDocumentSnapshot&, TFormDocumentPolicy,
			std::span<const std::string>, std::span<const std::string>, TDocumentChangeBarrier = TDocumentChangeBarrier::None,
			const TFormClassCatalog* Catalog = nullptr);
		std::shared_ptr<const Detail::TChangeEnvelopeStorage> Storage_;
	};

	class TDocumentChangeBatch
	{
	public:
		void Append(std::shared_ptr<const TDocumentChangeEnvelope> Envelope) noexcept;
		void Reset() noexcept;
		std::shared_ptr<const TDocumentChangeEnvelope> Seal() const;

	private:
		std::shared_ptr<const TDocumentChangeEnvelope> First_, Last_;
		TDocumentChangeBarrier Barriers_ = TDocumentChangeBarrier::None;
	};

	struct TEditingChange
	{
		bool Content = false, Selection = false;
		std::uint64_t ContentRevision = 0, SelectionRevision = 0;
		std::shared_ptr<const TDocumentChangeEnvelope> Envelope;
	};

	using TEditingListener = void (*)(void* Receiver, const TEditingChange& Change) noexcept;

	class TEditingSubscription
	{
	public:
		TEditingSubscription() noexcept = default;
		~TEditingSubscription();
		TEditingSubscription(TEditingSubscription&& Other) noexcept;
		TEditingSubscription& operator=(TEditingSubscription&& Other) noexcept;
		TEditingSubscription(const TEditingSubscription&) = delete;
		TEditingSubscription& operator=(const TEditingSubscription&) = delete;
		void Reset() noexcept;

	private:
		friend class TEditingSession;
		explicit TEditingSubscription(std::shared_ptr<Detail::TEditingObserverSlot> Slot) noexcept;
		std::shared_ptr<Detail::TEditingObserverSlot> Slot_;
	};

	class TEditingSession
	{
	public:
		TEditingSession(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TEditingSessionOptions& Options = {});
		~TEditingSession();
		TEditingSession(const TEditingSession&) = delete;
		TEditingSession& operator=(const TEditingSession&) = delete;
		TEditingSession(TEditingSession&&) = delete;
		TEditingSession& operator=(TEditingSession&&) = delete;

		TEditingSubscription Observe(void* Receiver, TEditingListener Listener);
		TDocumentSnapshot GetSnapshot() const noexcept;
		TFormDocumentPolicy GetDocumentPolicy() const noexcept;
		std::uint64_t GetContentRevision() const noexcept;
		std::span<const std::string> GetSelection() const noexcept;
		void Select(std::span<const std::string_view> Ids);
		TDocumentEdit BeginEdit(std::string_view Label) const;
		bool Commit(TDocumentEdit&& Edit);
		bool Undo();
		bool Redo();
		std::size_t GetUndoCount() const noexcept;
		std::size_t GetRedoCount() const noexcept;
		bool WasHistoryPruned() const noexcept;
		std::string_view GetUndoLabel() const noexcept;
		std::string_view GetRedoLabel() const noexcept;
		bool IsContentModified() const;
		TPreparedSavedMarker PrepareSavedMarker(const TDocumentSnapshot& Submitted) const;

	private:
		friend struct Detail::TEditingAccess;
		std::unique_ptr<Detail::TEditingSessionStorage> Storage_;
	};
}
