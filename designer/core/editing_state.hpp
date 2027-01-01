#pragma once
#include <dcl/designer_editing.hpp>

namespace Dcl::Detail
{
	// Source definitions belong to a preview snapshot. Reloading the same file
	// changes that snapshot even when the serialized path has not changed.
	inline bool SameModuleSources(const TFormDocument& A, const TFormDocument& B, bool CompareDefinitions)
	{
		const auto& Old = A.GetData();
		const auto& Next = B.GetData();
		if (Old.Modules != Next.Modules)
			return false;
		for (const auto& [Name, File] : Old.Modules)
		{
			const auto X = Old.ModuleSources.find(Name);
			const auto Y = Next.ModuleSources.find(Name);
			if (X == Old.ModuleSources.end() || Y == Next.ModuleSources.end())
			{
				if ((X == Old.ModuleSources.end()) != (Y == Next.ModuleSources.end()))
					return false;
				continue;
			}
			if (X->second.SourcePath != Y->second.SourcePath || (CompareDefinitions && X->second.Definition != Y->second.Definition))
				return false;
		}
		return true;
	}

	struct TEditingIdentity
	{
	};

	struct TEditingEpoch
	{
		std::uint64_t Generation = 0;
		bool Alive = true;
	};

	struct TEditingContext
	{
		std::shared_ptr<const TEditingIdentity> Identity;
		TFormClassCatalog Catalog;
		TFormLimits Limits;
		TFormDocumentPolicy Policy;

		TEditingContext(const TFormClassCatalog& Classes, const TFormLimits& Bounds, TFormDocumentPolicy Policy)
			: Identity(std::make_shared<const TEditingIdentity>())
			, Catalog(Classes)
			, Limits(Bounds)
			, Policy(Policy)
		{
		}
	};

	struct TSelectionData
	{
		std::vector<std::string> Ids;

		TSelectionData()
			: Ids(0)
		{
		}
	};

	struct TSavedDocumentSlot
	{
		std::shared_ptr<const TFormDocument> Document;
	};

	struct THistoryEntry
	{
		std::shared_ptr<const TFormDocument> Before, After;
		std::shared_ptr<const TSelectionData> BeforeSelection, AfterSelection;
		std::shared_ptr<const std::string> Label;
		std::shared_ptr<const TDocumentChangeEnvelope> Forward, Reverse;
	};

	struct TEditingIdCounter
	{
		std::uint64_t High = 0, Low = 1;
		bool Exhausted = false;
		bool operator==(const TEditingIdCounter&) const = default;
	};

	struct TEditingObserverSlot
	{
		void* Receiver;
		TEditingListener Listener;
		bool Active = true;
	};

	struct TEditingSessionStorage
	{
		std::shared_ptr<const TEditingContext> Context;
		std::shared_ptr<const TFormDocument> Current;
		std::shared_ptr<const TSelectionData> Selection;
		std::shared_ptr<TSavedDocumentSlot> Saved;
		std::vector<THistoryEntry> History;
		std::size_t Cursor = 0, HistoryLimit;
		std::shared_ptr<TEditingEpoch> Epoch = std::make_shared<TEditingEpoch>();
		std::uint64_t& Generation = Epoch->Generation;
		bool Pruned = false;
		std::vector<std::shared_ptr<TEditingObserverSlot>> Observers = std::vector<std::shared_ptr<TEditingObserverSlot>>(0);
		std::uint64_t SelectionRevision = 0;
		bool Notifying = false;

		void CheckMutation() const
		{
			if (Notifying)
				throw std::logic_error("Editing-session listeners may not mutate their session.");
		}

		void Notify(bool Content, bool ChangedSelection, std::shared_ptr<const TDocumentChangeEnvelope> Envelope) noexcept
		{
			Notifying = true;
			const TEditingChange Change{ Content, ChangedSelection, Generation, SelectionRevision, std::move(Envelope) };
			const auto Count = Observers.size();
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto Slot = Observers[I];
				if (Slot->Active)
					Slot->Listener(Slot->Receiver, Change);
			}
			Notifying = false;
		}

		~TEditingSessionStorage()
		{
			Epoch->Alive = false;
			for (const auto& Slot : Observers)
				Slot->Active = false;
		}

		std::shared_ptr<const std::vector<std::string>> ReservedIds;
		TEditingIdCounter Counter;
		TEditingSessionStorage(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TEditingSessionOptions& Options);
	};

	struct TDocumentEditStorage
	{
		bool EditingPeerProperties = true;
		std::shared_ptr<const TEditingContext> Context;
		std::weak_ptr<const TEditingEpoch> Epoch;
		std::uint64_t Generation;
		TFormDocument Document;
		std::string Label;
		bool Usable = true;
		std::shared_ptr<const std::vector<std::string>> ReservedIds;
		TEditingIdCounter Counter;
		std::vector<std::string> InsertedIds;
		bool Deleted = false;
		std::shared_ptr<const TSelectionData> ResultSelection;

		TDocumentEditStorage(const TEditingSessionStorage& Session, std::string_view Action)
			: Context(Session.Context)
			, Epoch(Session.Epoch)
			, Generation(Session.Generation)
			, Document(*Session.Current)
			, Label(Action)
			, ReservedIds(Session.ReservedIds)
			, Counter(Session.Counter)
			, InsertedIds(0)
		{
		}
	};

	std::string PrepareEditingName(TDocumentEditStorage&, const TFormNode& Owner, std::string_view Input, bool Auto);
	std::string NextEditingId(TDocumentEditStorage&);

	// Private storage access also permits bounded generation tests; no installed testing API.
	struct TEditingAccess
	{
		static auto PrepareReverse(const TDocumentChangeEnvelope& E)
		{
			return TDocumentChangeEnvelope::Prepare(E.GetAfter(), E.GetBefore(), E.GetPolicy(), E.GetAfterSelection(), E.GetBeforeSelection());
		}

		static TEditingSessionStorage& Get(TEditingSession& Session)
		{
			return *Session.Storage_;
		}

		static const TEditingSessionStorage& Get(const TEditingSession& Session)
		{
			return *Session.Storage_;
		}
	};
}
