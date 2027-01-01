#include "editing_state.hpp"
#include "../../src/core/property_topology.hpp"
#include <algorithm>
#include <map>

namespace Dcl
{
	namespace Detail
	{
		struct TChangeEnvelopeStorage
		{
			TDocumentSnapshot Before, After;
			TFormDocumentPolicy Policy;
			std::vector<std::string> BeforeSelection, AfterSelection;
			std::vector<TComponentChange> Changes;
			TDocumentChangeBarrier Barriers = TDocumentChangeBarrier::None;
		};
	}

	namespace
	{
		using TNodes = std::map<std::string_view, const TFormNode*>;

		TNodes ChangeNodes(const TFormDocument& Document)
		{
			TNodes Result;
			for (const auto& Node : Document.GetData().Nodes)
				Result.emplace(Node.Id, &Node);
			return Result;
		}

		std::map<std::string_view, std::string_view> ChangeOwners(const TFormDocument& Document)
		{
			std::map<std::string_view, std::string_view> Result;
			for (const auto& Node : Document.GetData().Nodes)
				for (const auto& Child : Node.Components)
					Result.emplace(Child, Node.Id);
			return Result;
		}

		template<class T>
		std::vector<std::string> ChangedKeys(const std::vector<T>& Before, const std::vector<T>& After)
		{
			std::map<std::string_view, std::pair<const T*, const T*>> Values;
			for (const auto& Item : Before)
				Values[Item.Name].first = &Item;
			for (const auto& Item : After)
				Values[Item.Name].second = &Item;
			std::vector<std::string> Result;
			for (const auto& [Key, Pair] : Values)
				if (!Pair.first || !Pair.second || *Pair.first != *Pair.second)
					Result.emplace_back(Key);
			return Result;
		}

		bool SameChangeName(std::string_view A, std::string_view B)
		{
			if (A.size() != B.size())
				return false;
			const auto Fold = [](char C)
			{
				return C >= 'A' && C <= 'Z' ? static_cast<char>(C + 32) : C;
			};
			for (std::size_t I = 0; I < A.size(); ++I)
				if (Fold(A[I]) != Fold(B[I]))
					return false;
			return true;
		}

		bool CollectionValue(const TFormValue& Value)
		{
			return std::holds_alternative<TTrendSeries>(Value) || std::holds_alternative<TTrendScale>(Value) ||
				std::holds_alternative<TOptionalTrendReferenceLine>(Value) || std::holds_alternative<TGestureDefinitions>(Value) ||
				std::holds_alternative<TDataGridColumns>(Value) || std::holds_alternative<THeaderSections>(Value) ||
				std::holds_alternative<TValueItemProps>(Value) || std::holds_alternative<TComboExItems>(Value) ||
				std::holds_alternative<TFormStringList>(Value) || std::holds_alternative<TImageCollection>(Value) ||
				std::holds_alternative<TFormStatusBarPanelCollection>(Value) || std::holds_alternative<TFormListColumnCollection>(Value) ||
				std::holds_alternative<TFormListItemCollection>(Value) || std::holds_alternative<TFormListGroupCollection>(Value) ||
				std::holds_alternative<TFormFileDialogFilterCollection>(Value) || std::holds_alternative<TIndexSet>(Value);
		}
	}

	TDocumentChangeEnvelope::TDocumentChangeEnvelope(std::shared_ptr<const Detail::TChangeEnvelopeStorage> Storage)
		: Storage_(std::move(Storage))
	{
	}

	const TDocumentSnapshot& TDocumentChangeEnvelope::GetBefore() const noexcept
	{
		return Storage_->Before;
	}

	const TDocumentSnapshot& TDocumentChangeEnvelope::GetAfter() const noexcept
	{
		return Storage_->After;
	}

	TFormDocumentPolicy TDocumentChangeEnvelope::GetPolicy() const noexcept
	{
		return Storage_->Policy;
	}

	std::span<const std::string> TDocumentChangeEnvelope::GetBeforeSelection() const noexcept
	{
		return Storage_->BeforeSelection;
	}

	std::span<const std::string> TDocumentChangeEnvelope::GetAfterSelection() const noexcept
	{
		return Storage_->AfterSelection;
	}

	std::span<const TComponentChange> TDocumentChangeEnvelope::GetChanges() const noexcept
	{
		return Storage_->Changes;
	}

	TDocumentChangeBarrier TDocumentChangeEnvelope::GetBarriers() const noexcept
	{
		return Storage_->Barriers;
	}

	std::shared_ptr<const TDocumentChangeEnvelope> TDocumentChangeEnvelope::Prepare(const TDocumentSnapshot& Before, const TDocumentSnapshot& After,
		TFormDocumentPolicy Policy, std::span<const std::string> BeforeSelection, std::span<const std::string> AfterSelection,
		TDocumentChangeBarrier Sticky, const TFormClassCatalog* Catalog)
	{
		if (!Before || !After || Before.Identity_ != After.Identity_)
			throw std::invalid_argument("A change envelope requires same-session document snapshots.");
		auto Data = std::make_shared<Detail::TChangeEnvelopeStorage>();
		Data->Before = Before;
		Data->After = After;
		Data->Policy = Policy;
		Data->Barriers = Sticky;
		Data->BeforeSelection.assign(BeforeSelection.begin(), BeforeSelection.end());
		Data->AfterSelection.assign(AfterSelection.begin(), AfterSelection.end());
		const auto& A = Before.GetDocument();
		const auto& B = After.GetDocument();
		const auto Old = ChangeNodes(A), Next = ChangeNodes(B);
		const auto OldOwners = ChangeOwners(A), NextOwners = ChangeOwners(B);
		std::map<std::string_view, TComponentChange> Changes;
		const auto Record = [&](std::string_view Id) -> TComponentChange&
		{
			auto& Result = Changes[Id];
			Result.Id = Id;
			return Result;
		};
		const auto Owner = [](const auto& Owners, std::string_view Id)
		{
			const auto At = Owners.find(Id);
			return At == Owners.end() ? std::string_view{} : At->second;
		};
		if (A.GetData().Root != B.GetData().Root || A.GetData().Version != B.GetData().Version || !Detail::SameModuleSources(A, B, true))
			Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Document;
		for (const auto& [Id, Node] : Old)
		{
			const auto At = Next.find(Id);
			if (At == Next.end())
			{
				auto& R = Record(Id);
				R.Kinds = TComponentChangeKind::Deleted;
				R.BeforeClass = Node->Class;
				R.BeforeName = Node->Name;
				R.BeforeOwner = Owner(OldOwners, Id);
				R.BeforeParent = Node->Parent.Id;
				Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Topology;
				continue;
			}
			const auto& Current = *At->second;
			auto& R = Record(Id);
			R.BeforeClass = Node->Class;
			R.AfterClass = Current.Class;
			R.BeforeName = Node->Name;
			R.AfterName = Current.Name;
			R.BeforeOwner = Owner(OldOwners, Id);
			R.AfterOwner = Owner(NextOwners, Id);
			R.BeforeParent = Node->Parent.Id;
			R.AfterParent = Current.Parent.Id;
			if (Node->Class != Current.Class)
				R.Kinds = R.Kinds | TComponentChangeKind::Class;
			if (Node->Name != Current.Name)
				R.Kinds = R.Kinds | TComponentChangeKind::Name;
			if (R.BeforeOwner != R.AfterOwner)
				R.Kinds = R.Kinds | TComponentChangeKind::Owner;
			if (Node->HasParent != Current.HasParent || Node->Parent != Current.Parent)
				R.Kinds = R.Kinds | TComponentChangeKind::Parent;
			if (Node->Components != Current.Components)
				R.Kinds = R.Kinds | TComponentChangeKind::OwningOrder | TComponentChangeKind::ComponentCollection;
			R.Properties = ChangedKeys(Node->Properties, Current.Properties);
			R.Events = ChangedKeys(Node->Events, Current.Events);
			if (!R.Properties.empty())
				R.Kinds = R.Kinds | TComponentChangeKind::Property;
			if (Catalog)
				if (const auto* Type = Catalog->Find(Current.Class))
					for (const auto& Key : R.Properties)
					{
						const auto* Property = Type->FindProperty(Key);
						if (Property && Detail::IsLogicalTopology(*Type, *Property))
							Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Topology;
					}
			if (!R.Events.empty())
				R.Kinds = R.Kinds | TComponentChangeKind::EventSymbol;
			if (Node->Opaque != Current.Opaque)
				R.Kinds = R.Kinds | TComponentChangeKind::Opaque;
			for (const auto& Key : R.Properties)
				for (const auto* Values : { &Node->Properties, &Current.Properties })
					for (const auto& P : *Values)
						if (P.Name == Key && CollectionValue(P.Value))
							R.Kinds = R.Kinds | TComponentChangeKind::ValueCollection;
			if (R.Has(TComponentChangeKind::Owner | TComponentChangeKind::Parent | TComponentChangeKind::OwningOrder |
					TComponentChangeKind::ComponentCollection | TComponentChangeKind::Class))
				Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Topology;
		}
		for (const auto& [Id, Node] : Next)
			if (!Old.contains(Id))
			{
				auto& R = Record(Id);
				R.Kinds = TComponentChangeKind::Created;
				R.AfterClass = Node->Class;
				R.AfterName = Node->Name;
				R.AfterOwner = Owner(NextOwners, Id);
				R.AfterParent = Node->Parent.Id;
				Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Topology;
			}
		std::map<std::string_view, std::pair<const TFormZOrder*, const TFormZOrder*>> Orders;
		for (const auto& Order : A.GetData().ZOrder)
			Orders[Order.Container].first = &Order;
		for (const auto& Order : B.GetData().ZOrder)
			Orders[Order.Container].second = &Order;
		for (const auto& [Id, Pair] : Orders)
			if (!Pair.first || !Pair.second || *Pair.first != *Pair.second)
			{
				auto& R = Record(Id);
				R.Kinds = R.Kinds | TComponentChangeKind::ZOrder;
				Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Topology;
			}
		for (const auto* Document : { &A, &B })
			for (const auto& Node : Document->GetData().Nodes)
				if (Node.Opaque)
					Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Opaque;
		for (const auto& [Id, Item] : Changes)
			if (Item.Has(TComponentChangeKind::Name))
				for (const auto& [OtherId, Other] : Old)
					if (OtherId != Id && SameChangeName(Other->Name, Item.AfterName) && Owner(OldOwners, OtherId) == Item.AfterOwner)
						Data->Barriers = Data->Barriers | TDocumentChangeBarrier::Namespace;
		for (auto& [Id, Item] : Changes)
			if (Item.Kinds != TComponentChangeKind::None)
				Data->Changes.push_back(std::move(Item));
		if (Data->Changes.empty() && Data->Barriers == TDocumentChangeBarrier::None && A != B)
			throw std::logic_error("A changed document has no canonical change record.");
		return std::shared_ptr<const TDocumentChangeEnvelope>(new TDocumentChangeEnvelope(std::move(Data)));
	}

	std::shared_ptr<const TDocumentChangeEnvelope> TDocumentChangeEnvelope::Reverse() const
	{
		auto Data = std::make_shared<Detail::TChangeEnvelopeStorage>(*Storage_);
		std::swap(Data->Before, Data->After);
		std::swap(Data->BeforeSelection, Data->AfterSelection);
		for (auto& Change : Data->Changes)
		{
			std::swap(Change.BeforeClass, Change.AfterClass);
			std::swap(Change.BeforeName, Change.AfterName);
			std::swap(Change.BeforeOwner, Change.AfterOwner);
			std::swap(Change.BeforeParent, Change.AfterParent);
			auto Bits = static_cast<std::uint32_t>(Change.Kinds);
			const auto Created = static_cast<std::uint32_t>(TComponentChangeKind::Created);
			const auto Deleted = static_cast<std::uint32_t>(TComponentChangeKind::Deleted);
			const auto Lifetime = Bits & (Created | Deleted);
			Bits &= ~(Created | Deleted);
			if (Lifetime & Created)
				Bits |= Deleted;
			if (Lifetime & Deleted)
				Bits |= Created;
			Change.Kinds = static_cast<TComponentChangeKind>(Bits);
		}
		return std::shared_ptr<const TDocumentChangeEnvelope>(new TDocumentChangeEnvelope(std::move(Data)));
	}

	std::shared_ptr<const TDocumentChangeEnvelope> TDocumentChangeEnvelope::Compose(
		const TDocumentChangeEnvelope& First, const TDocumentChangeEnvelope& Last, TDocumentChangeBarrier Sticky)
	{
		if (First.GetPolicy() != Last.GetPolicy())
			throw std::invalid_argument("Change envelope policies differ.");
		auto Barriers = First.GetBarriers() | Last.GetBarriers() | Sticky;
		if (&First.GetAfter().GetDocument() != &Last.GetBefore().GetDocument())
			Barriers = Barriers | TDocumentChangeBarrier::Noncontiguous;
		return Prepare(First.GetBefore(), Last.GetAfter(), First.GetPolicy(), First.GetBeforeSelection(), Last.GetAfterSelection(), Barriers);
	}

	void TDocumentChangeBatch::Append(std::shared_ptr<const TDocumentChangeEnvelope> Envelope) noexcept
	{
		if (!Envelope)
			std::terminate();
		if (Last_ && &Last_->GetAfter().GetDocument() != &Envelope->GetBefore().GetDocument())
			Barriers_ = Barriers_ | TDocumentChangeBarrier::Noncontiguous;
		if (!First_)
			First_ = Envelope;
		Barriers_ = Barriers_ | Envelope->GetBarriers();
		Last_ = std::move(Envelope);
	}

	void TDocumentChangeBatch::Reset() noexcept
	{
		First_.reset();
		Last_.reset();
		Barriers_ = TDocumentChangeBarrier::None;
	}

	std::shared_ptr<const TDocumentChangeEnvelope> TDocumentChangeBatch::Seal() const
	{
		if (!First_)
			throw std::logic_error("An empty change batch has no content envelope.");
		if (First_ == Last_ && Barriers_ == First_->GetBarriers())
			return First_;
		return TDocumentChangeEnvelope::Prepare(
			First_->GetBefore(), Last_->GetAfter(), First_->GetPolicy(), First_->GetBeforeSelection(), Last_->GetAfterSelection(), Barriers_);
	}
}
