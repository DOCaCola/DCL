#include "editing_state.hpp"
#include "tab_order.hpp"
#include "editing_eligibility.hpp"
#include "page_containment.hpp"
#include "panel_placement.hpp"
#include <dcl/windows_modern.hpp>
#include "../../src/persistence/component_closure.hpp"
#include "../../src/persistence/value_conversion.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <set>

namespace Dcl
{
	namespace
	{
		TFormNode& Node(TFormDocument& Document, std::string_view Id)
		{
			for (auto& Entry : Document.GetData().Nodes)
			{
				if (Entry.Id == Id)
				{
					return Entry;
				}
			}
			throw std::invalid_argument("Unknown document ID.");
		}

		TFormZOrder& Order(TFormDocument& Document, std::string_view Id)
		{
			for (auto& Entry : Document.GetData().ZOrder)
			{
				if (Entry.Container == Id)
				{
					return Entry;
				}
			}
			throw std::invalid_argument("Unknown visual container.");
		}

		const TClassDescriptor& Type(const Detail::TDocumentEditStorage& Edit, const TFormNode& Node)
		{
			return Detail::RequireEditingClass(Edit.Context->Catalog, Node, "change structure");
		}

		bool Contains(std::span<const std::string> Ids, std::string_view Id)
		{
			return std::find(Ids.begin(), Ids.end(), Id) != Ids.end();
		}

		std::vector<std::string> Placed(std::span<const std::string> List, std::string_view Id, std::optional<std::size_t> Position, bool Remove)
		{
			std::vector<std::string> Prepared(0);
			const auto Count = List.size() - (Remove ? 1 : 0);
			const auto Index = Position.value_or(Count);
			if (Index > Count)
			{
				throw std::out_of_range("Position exceeds post-removal list.");
			}
			Prepared.reserve(Count + 1);
			for (const auto& Existing : List)
			{
				if (Remove && Existing == Id)
				{
					continue;
				}
				if (Prepared.size() == Index)
				{
					Prepared.emplace_back(Id);
				}
				Prepared.emplace_back(Existing);
			}
			if (Prepared.size() == Count)
			{
				Prepared.emplace_back(Id);
			}
			return Prepared;
		}

		std::vector<std::string> Removed(std::span<const std::string> List, std::span<const std::string> Ids)
		{
			std::vector<std::string> Prepared(0);
			Prepared.reserve(List.size());
			for (const auto& Id : List)
			{
				if (!Contains(Ids, Id))
				{
					Prepared.emplace_back(Id);
				}
			}
			return Prepared;
		}

		TFormNode& Owner(TFormDocument& Document, std::string_view Id)
		{
			for (auto& Entry : Document.GetData().Nodes)
			{
				if (Contains(Entry.Components, Id))
				{
					return Entry;
				}
			}
			throw std::invalid_argument("Node has no owner.");
		}

		bool SameName(std::string_view A, std::string_view B)
		{
			if (A.size() != B.size())
			{
				return false;
			}
			auto Fold = [](char C)
			{
				return C >= 'A' && C <= 'Z' ? C + ('a' - 'A') : C;
			};
			for (std::size_t I = 0; I < A.size(); ++I)
			{
				if (Fold(A[I]) != Fold(B[I]))
				{
					return false;
				}
			}
			return true;
		}
	}

	namespace Detail
	{
		std::string PrepareEditingName(TDocumentEditStorage& Edit, const TFormNode& Owner, std::string_view Input, bool Auto)
		{
			if (Input.empty())
			{
				throw std::invalid_argument("Name or name stem must be nonempty.");
			}
			TComponent::ValidateName(Input);
			auto Available = [&](std::string_view Candidate)
			{
				for (const auto& Id : Owner.Components)
				{
					if (SameName(Node(Edit.Document, Id).Name, Candidate))
					{
						return false;
					}
				}
				return true;
			};
			if (!Auto)
			{
				if (Input.size() > Edit.Context->Limits.NameBytes)
				{
					throw std::out_of_range("Name limit exceeded.");
				}
				if (!Available(Input))
				{
					throw std::invalid_argument("Explicit sibling name conflicts.");
				}
				return std::string(Input);
			}
			for (std::uint64_t Suffix = 1;; ++Suffix)
			{
				char Digits[20];
				const auto Converted = std::to_chars(Digits, Digits + 20, Suffix);
				std::string Candidate(Input);
				Candidate.append(Digits, Converted.ptr);
				if (Candidate.size() > Edit.Context->Limits.NameBytes)
				{
					throw std::out_of_range("Generated name limit exceeded.");
				}
				if (Available(Candidate))
				{
					return std::string(Candidate);
				}
				if (Suffix == (std::numeric_limits<std::uint64_t>::max)())
				{
					throw std::overflow_error("Name suffix exhausted.");
				}
			}
		}

		std::string NextEditingId(TDocumentEditStorage& Edit)
		{
			auto& Counter = Edit.Counter;
			for (;;)
			{
				if (Counter.Exhausted)
				{
					throw std::overflow_error("Document ID space exhausted.");
				}
				char Buffer[32];
				constexpr char Hex[] = "0123456789abcdef";
				for (unsigned I = 0; I < 16; ++I)
				{
					Buffer[I] = Hex[(Counter.High >> (60 - 4 * I)) & 15];
					Buffer[16 + I] = Hex[(Counter.Low >> (60 - 4 * I)) & 15];
				}
				if (Counter.Low == (std::numeric_limits<std::uint64_t>::max)())
				{
					if (Counter.High == (std::numeric_limits<std::uint64_t>::max)())
					{
						Counter.Exhausted = true;
					}
					else
					{
						++Counter.High;
						Counter.Low = 0;
					}
				}
				else
				{
					++Counter.Low;
				}
				const std::string_view Id(Buffer, 32);
				if (!Contains(*Edit.ReservedIds, Id))
				{
					return std::string(Id);
				}
			}
		}
	}

	std::string TDocumentEdit::Insert(std::string_view Class, std::string_view OwnerId, std::optional<std::string_view> Parent,
		std::string_view InputName, bool AutoName, std::span<const TFormProperty> Patch, std::optional<std::size_t> OwningPosition,
		std::optional<std::size_t> VisualPosition)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		try
		{
			const auto* Descriptor = Edit.Context->Catalog.Find(Class);
			if (!Descriptor)
			{
				throw std::invalid_argument("Class is not in the document catalog.");
			}
			const auto Caps = Descriptor->GetVisualCapabilities();
			if (Caps.TopLevelOnly)
			{
				throw std::invalid_argument("Cannot insert a top-level form.");
			}
			auto& Owning = Node(Edit.Document, OwnerId);
			if (Owning.Frame || !Owning.InheritedFrom.empty())
				throw std::invalid_argument("Add components in the frame definition.");
			Descriptor->ValidateOwner(Type(Edit, Owning));
			if (Caps.Visual)
			{
				if (!Parent)
				{
					throw std::invalid_argument("Visual insertion requires a parent.");
				}
				Descriptor->ValidateVisualParent(Type(Edit, Node(Edit.Document, *Parent)));
			}
			else if (Parent || VisualPosition)
			{
				throw std::invalid_argument("Nonvisual insertion has no visual placement.");
			}
			const auto NewName = Detail::PrepareEditingName(Edit, Owning, InputName, AutoName);
			const auto Id = Detail::NextEditingId(Edit);
			auto OwningOrder = Placed(Owning.Components, Id, OwningPosition, false);
			std::vector<std::string> ZOrder(0);
			if (Parent)
			{
				ZOrder = Placed(Order(Edit.Document, *Parent).Children, Id, VisualPosition, false);
			}
			TFormNode Inserted;
			Inserted.Id = Id;
			Inserted.Class = Class;
			Inserted.Name = NewName;
			Inserted.HasParent = Caps.Visual;
			if (Parent)
			{
				Inserted.Parent = TDocumentReference(*Parent);
			}
			const auto Defaults = Edit.Context->Catalog.PropertyClass(Edit.Document.GetData(), Inserted).PreparePersistentValues();
			Inserted.Properties.reserve(Defaults.GetValues().size());
			for (const auto& Default : Defaults.GetValues())
			{
				Inserted.Properties.emplace_back(Default.Name, Detail::ConvertPropertyValue(Default.Value));
			}
			if (Parent && Detail::HasTabOrder(Edit.Context->Catalog, Inserted))
				Detail::TabOrderField(Inserted) = Detail::TabSiblings(Edit.Document.GetData(), Edit.Context->Catalog, *Parent).size();
			// Copy nodes into existing storage; inserted leaf strings never use allocating-noexcept moves.
			Edit.Document.GetData().Nodes.emplace_back(Inserted);
			Node(Edit.Document, OwnerId).Components.swap(OwningOrder);
			if (Parent)
			{
				Order(Edit.Document, *Parent).Children.swap(ZOrder);
			}
			if (Caps.AcceptsChildren)
			{
				Edit.Document.GetData().ZOrder.emplace_back(Id);
			}
			auto Insertions = Placed(Edit.InsertedIds, Id, {}, false);
			Edit.InsertedIds.swap(Insertions);
			Edit.Usable = true;
			if (Parent)
			{
				auto& Child = Node(Edit.Document, Id);
				auto& Container = Node(Edit.Document, *Parent);
				if (Detail::IsGridParent(Edit.Context->Catalog, Container))
					Detail::PlaceDocumentChild(Edit.Document.GetData(), Container, Child, {});
			}
			SetProperties(Id, Patch);
			return std::string(Id);
		}
		catch (...)
		{
			Edit.Usable = false;
			throw;
		}
	}

	void TDocumentEdit::Delete(std::span<const std::string_view> Ids)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		for (std::size_t I = 0; I < Ids.size(); ++I)
		{
			if (Ids[I] == Edit.Document.GetData().Root)
			{
				throw std::invalid_argument("Cannot delete the root.");
			}
			if (!Node(Edit.Document, Ids[I]).InheritedFrom.empty())
				throw std::invalid_argument("Delete inherited components in their frame definition.");
			for (std::size_t J = 0; J < I; ++J)
			{
				if (Ids[I] == Ids[J])
				{
					throw std::invalid_argument("Duplicate deletion ID.");
				}
			}
		}
		auto Deleted = Detail::ComponentClosure(Edit.Document, Edit.Context->Catalog, Ids, Detail::TClosureRelations::Logical);
		std::vector<std::string_view> Frames;
		for (const auto& Id : Deleted)
			if (Node(Edit.Document, Id).Frame)
				Frames.push_back(Id);
		if (!Frames.empty())
		{
			const auto Members = Detail::ComponentClosure(
				Edit.Document, Edit.Context->Catalog, Frames, Detail::TClosureRelations::Visual | Detail::TClosureRelations::Logical);
			for (const auto& Id : Members)
				if (!Contains(Deleted, Id))
					Deleted.push_back(Id);
		}
		if (Edit.Context->Policy == TFormDocumentPolicy::DesignerPreserveUnknown)
		{
			auto Structural = Detail::ComponentClosure(
				Edit.Document, Edit.Context->Catalog, Ids, Detail::TClosureRelations::Visual | Detail::TClosureRelations::Logical);
			if (std::any_of(Structural.begin(), Structural.end(),
					[&](const auto& Id)
					{
						return Node(Edit.Document, Id).Opaque.has_value();
					}))
				Deleted.swap(Structural);
			for (const auto& Survivor : Edit.Document.GetData().Nodes)
				if (Survivor.Opaque && !Contains(Deleted, Survivor.Id))
					for (const auto& Reference : Survivor.Opaque->GetReferences())
						if (Contains(Deleted, Reference.GetId()))
							throw std::invalid_argument("Cannot delete " + std::string(Reference.GetId()) + ": " + Survivor.Name + " [" +
								Survivor.Id + "] class " + Survivor.Class + " retains reference " + std::string(Reference.GetPath()) + ".");
		}
		auto& Data = Edit.Document.GetData();
		std::vector<TFormNode> Nodes(0);
		Nodes.reserve(Data.Nodes.size());
		for (const auto& Entry : Data.Nodes)
		{
			if (!Contains(Deleted, Entry.Id))
			{
				auto& Copy = Nodes.emplace_back(Entry);
				auto Children = Removed(Copy.Components, Deleted);
				Copy.Components.swap(Children);
				for (auto& Field : Copy.Properties)
					if (auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Field.Value))
						Panels->RemapControls(
							[&](const auto& Id) -> std::optional<std::string>
							{
								if (Contains(Deleted, Id))
									return {};
								return Id;
							});
			}
		}
		std::vector<TFormZOrder> Visual(0);
		Visual.reserve(Data.ZOrder.size());
		for (const auto& Entry : Data.ZOrder)
		{
			if (!Contains(Deleted, Entry.Container))
			{
				auto& Copy = Visual.emplace_back(Entry);
				auto Children = Removed(Copy.Children, Deleted);
				Copy.Children.swap(Children);
			}
		}
		std::set<std::string> Parents;
		for (const auto& Entry : Data.Nodes)
			if (Entry.Parent.Id && Contains(Deleted, Entry.Id) && Detail::HasTabOrder(Edit.Context->Catalog, Entry))
				Parents.insert(*Entry.Parent.Id);
		Data.Nodes.swap(Nodes);
		Data.ZOrder.swap(Visual);
		for (const auto& Parent : Parents)
			Detail::NumberTabSiblings(Detail::TabSiblings(Data, Edit.Context->Catalog, Parent));
		Edit.Deleted = Edit.Deleted || !Deleted.empty();
		Edit.Usable = true;
	}

	void TDocumentEdit::MoveOwner(std::string_view Id, std::string_view NewOwner, std::optional<std::size_t> Position)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		if (Id == Edit.Document.GetData().Root)
		{
			throw std::invalid_argument("Cannot move root ownership.");
		}
		const auto& Child = Node(Edit.Document, Id);
		auto& Target = Node(Edit.Document, NewOwner);
		if (!Child.InheritedFrom.empty() || Target.Frame || !Target.InheritedFrom.empty())
			throw std::invalid_argument("Change frame ownership in its definition.");
		Type(Edit, Child).ValidateOwner(Type(Edit, Target));
		const auto Descendants =
			Detail::ComponentClosure(Edit.Document, Edit.Context->Catalog, std::span(&Id, 1), Detail::TClosureRelations::Ownership);
		if (Contains(Descendants, NewOwner))
		{
			throw std::invalid_argument("Ownership cycle.");
		}
		auto& Previous = Owner(Edit.Document, Id);
		(void)Type(Edit, Previous);
		auto NewList = Placed(Target.Components, Id, Position, &Previous == &Target);
		if (&Previous != &Target)
		{
			const std::array<std::string, 1> RemovedIds{ std::string(Id) };
			auto OldList = Removed(Previous.Components, RemovedIds);
			Previous.Components.swap(OldList);
		}
		Target.Components.swap(NewList);
		Edit.Usable = true;
	}

	void TDocumentEdit::SetParent(std::string_view Id, std::string_view Parent, std::optional<std::size_t> Position)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		if (Id == Edit.Document.GetData().Root)
		{
			throw std::invalid_argument("Cannot reparent root.");
		}
		const auto& Destination = Node(Edit.Document, Parent);
		const auto InFrame = Destination.Frame || !Destination.InheritedFrom.empty();
		if (!Node(Edit.Document, Id).InheritedFrom.empty())
			throw std::invalid_argument("Reparent inherited children in their frame definition.");
		auto& Child = Node(Edit.Document, Id);
		(void)Type(Edit, Child);
		(void)Type(Edit, Node(Edit.Document, Parent));
		// A draft may have deleted the old parent before moving a surviving child.
		if (Child.Parent.Id)
			for (const auto& Previous : Edit.Document.GetData().Nodes)
				if (Previous.Id == *Child.Parent.Id)
				{
					(void)Type(Edit, Previous);
					break;
				}
		const bool Sheet = Detail::IsPageSheet(Child.Class);
		const bool MoveOwnership = Sheet || Detail::InSheetSubtree(Edit.Document, Id) || Detail::InSheetSubtree(Edit.Document, Parent);
		std::vector<std::string> Subtree;
		if (MoveOwnership)
		{
			Subtree.emplace_back(Id);
			for (std::size_t I = 0; I < Subtree.size(); ++I)
			{
				const auto Current = Subtree[I];
				for (const auto& N : Edit.Document.GetData().Nodes)
					if (N.Parent.Id && *N.Parent.Id == Current && !Contains(Subtree, N.Id))
						Subtree.push_back(N.Id);
			}
		}
		Type(Edit, Child).ValidateVisualParent(Type(Edit, Node(Edit.Document, Parent)));
		auto& Target = Order(Edit.Document, Parent);
		auto NewList = Placed(Target.Children, Id, Position, Contains(Target.Children, Id));
		// Old parent can already have been deleted in this draft. Its order no longer exists.
		for (auto& Entry : Edit.Document.GetData().ZOrder)
		{
			if (&Entry != &Target && Contains(Entry.Children, Id))
			{
				const std::array<std::string, 1> RemovedIds{ std::string(Id) };
				auto OldList = Removed(Entry.Children, RemovedIds);
				Entry.Children.swap(OldList);
			}
		}
		const auto Preferred = Detail::DocumentCell(Child);
		if (Child.Parent.Id != Parent)
		{
			if (Detail::HasTabOrder(Edit.Context->Catalog, Child))
			{
				auto& Data = Edit.Document.GetData();
				if (Child.Parent.Id)
					Detail::NumberTabSiblings(Detail::TabSiblings(Data, Edit.Context->Catalog, *Child.Parent.Id, &Child));
				Detail::TabOrderField(Child) = Detail::TabSiblings(Data, Edit.Context->Catalog, Parent).size();
			}
			const auto Previous = std::ranges::find(Edit.Document.GetData().Nodes, Child.Parent.Id.value_or(""), &TFormNode::Id);
			const auto* Before = Previous == Edit.Document.GetData().Nodes.end() ? nullptr : Edit.Context->Catalog.Find(Previous->Class);
			auto& Container = Node(Edit.Document, Parent);
			const auto* Next = Edit.Context->Catalog.Find(Container.Class);
			if (Previous != Edit.Document.GetData().Nodes.end())
				for (auto& Field : Previous->Properties)
					if (auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Field.Value))
						Panels->RemapControls(
							[&](const auto& Key) -> std::optional<std::string>
							{
								if (Key == Id)
									return {};
								return Key;
							});
			if (Before && Before->IsA(TRelativePanel::StaticIdentity()))
			{
				const auto* Placement = Before->GetChildProperties();
				for (auto& Sibling : Edit.Document.GetData().Nodes)
				{
					if (Sibling.Parent != Child.Parent)
						continue;
					for (auto& Field : Sibling.Properties)
					{
						const auto* Property = Placement->FindProperty(Field.Name);
						if (!Property || Property->GetKind() != TValueKind::ComponentReference)
							continue;
						auto& Reference = std::get<TDocumentReference>(Field.Value);
						if (Sibling.Id == Id || Reference.Id == Id)
							Reference = {};
					}
				}
			}
			Detail::RemoveContributions(Child, Before, Next);
			if (const auto* Added = Next->GetChildProperties())
			{
				const auto Defaults = Added->PreparePersistentValues();
				for (const auto& Field : Defaults.GetValues())
				{
					if (!Detail::GridProperty(Child, Field.Name))
						Child.Properties.emplace_back(Field.Name, Detail::ConvertPropertyValue(Field.Value));
				}
			}
			if (Detail::IsGridParent(Edit.Context->Catalog, Container))
				Detail::PlaceDocumentChild(Edit.Document.GetData(), Container, Child, Preferred);
		}
		Child.Parent = TDocumentReference(Parent);
		Target.Children.swap(NewList);
		Edit.Usable = true;
		if (MoveOwnership || InFrame)
			try
			{
				const auto NewOwner = InFrame ? Edit.Document.GetData().Root : std::string(Parent);
				if (Owner(Edit.Document, Id).Id != NewOwner)
					MoveOwner(Id, NewOwner);
				for (std::size_t I = 1; I < Subtree.size(); ++I)
				{
					const auto& N = Node(Edit.Document, Subtree[I]);
					if (!N.InheritedFrom.empty())
						continue;
					const auto OwnerId = InFrame ? Edit.Document.GetData().Root : *N.Parent.Id;
					if (Owner(Edit.Document, N.Id).Id != OwnerId)
						MoveOwner(N.Id, OwnerId);
				}
			}
			catch (...)
			{
				Edit.Usable = false;
				throw;
			}
	}

	void TDocumentEdit::Reorder(std::string_view Container, std::span<const std::string_view> Permutation)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		(void)Type(Edit, Node(Edit.Document, Container));
		auto& Target = Order(Edit.Document, Container);
		if (Permutation.size() != Target.Children.size())
		{
			throw std::invalid_argument("Incomplete visual permutation.");
		}
		std::vector<std::string> Prepared(0);
		Prepared.reserve(Permutation.size());
		for (auto Id : Permutation)
		{
			if (!Contains(Target.Children, Id) || Contains(Prepared, Id))
			{
				throw std::invalid_argument("Invalid visual permutation.");
			}
			Prepared.emplace_back(Id);
		}
		Target.Children.swap(Prepared);
		Edit.Usable = true;
	}
}
