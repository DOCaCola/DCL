#include "../../src/persistence/frame_identity.hpp"
#include "../../src/persistence/module_reference.hpp"
#include <dcl/designer_fragments.hpp>
#include "editing_state.hpp"
#include "tab_order.hpp"
#include "editing_eligibility.hpp"
#include "../../src/core/component_metadata.hpp"
#include "../../src/core/geometry_value.hpp"
#include "page_containment.hpp"
#include "panel_placement.hpp"
#include "child_adoption.hpp"
#include "../../src/persistence/component_closure.hpp"
#include "../../src/persistence/opaque_form_access.hpp"
#include <algorithm>
#include <limits>

namespace Dcl
{
	namespace
	{
		template<class T>
		auto& Node(T& Nodes, std::string_view Id)
		{
			for (auto& N : Nodes)
				if (N.Id == Id)
					return N;
			throw std::invalid_argument("Unknown component ID.");
		}

		bool Contains(const std::vector<std::string>& Ids, std::string_view Id)
		{
			return std::find(Ids.begin(), Ids.end(), Id) != Ids.end();
		}

		const TFormNode* Owner(const std::vector<TFormNode>& Nodes, std::string_view Id)
		{
			for (const auto& N : Nodes)
				if (Contains(N.Components, Id))
					return &N;
			return nullptr;
		}

		template<class T>
		auto& ChildGeometry(T& N)
		{
			for (auto& Property : N.Properties)
				if (Property.Name == "Geometry")
					return std::get<TChildGeometry>(std::get<TControlGeometry>(Property.Value));
			throw std::invalid_argument("Positioned fragment requires child geometry.");
		}

		TChildGeometry WithChildPosition(TChildGeometry Candidate, std::int64_t X, std::int64_t Y)
		{
			constexpr auto Min = (std::numeric_limits<int>::min)(), Max = (std::numeric_limits<int>::max)();
			if (X < Min || X > Max || Y < Min || Y > Max)
				throw std::out_of_range("Fragment position exceeds the logical integer range.");
			Candidate.Position = { static_cast<int>(X), static_cast<int>(Y) };
			Detail::ValidateControlGeometryValue(Candidate);
			return Candidate;
		}

		void SetChildPosition(TFormNode& N, std::int64_t X, std::int64_t Y)
		{
			ChildGeometry(N) = WithChildPosition(ChildGeometry(N), X, Y);
		}

		std::int64_t Add(std::int64_t A, std::int64_t B)
		{
			constexpr auto Min = (std::numeric_limits<std::int64_t>::min)(), Max = (std::numeric_limits<std::int64_t>::max)();
			if ((B > 0 && A > Max - B) || (B < 0 && A < Min - B))
				throw std::overflow_error("Fragment coordinate overflow.");
			return A + B;
		}

		std::int64_t Sub(std::int64_t A, std::int64_t B)
		{
			constexpr auto Min = (std::numeric_limits<std::int64_t>::min)(), Max = (std::numeric_limits<std::int64_t>::max)();
			if ((B > 0 && A < Min + B) || (B < 0 && A > Max + B))
				throw std::overflow_error("Fragment coordinate overflow.");
			return A - B;
		}

		bool SameName(std::string_view A, std::string_view B)
		{
			const auto Fold = [](char C)
			{
				return C >= 'A' && C <= 'Z' ? C + ('a' - 'A') : C;
			};
			return A.size() == B.size() &&
				std::equal(A.begin(), A.end(), B.begin(),
					[&](char X, char Y)
					{
						return Fold(X) == Fold(Y);
					});
		}

		using TIdMap = std::vector<std::pair<std::string, std::string>>;

		std::string_view Mapped(const TIdMap& Map, std::string_view Id, std::string_view Otherwise)
		{
			for (const auto& P : Map)
				if (P.first == Id)
					return P.second;
			return Otherwise;
		}

		// The owner-qualified name of a component: the names from the root's direct
		// component down to it, joined by dots. The root itself has the empty path.
		std::string OwnerPath(const TFormDocumentData& Data, std::string_view Id)
		{
			std::string Path;
			for (std::string Current(Id); Current != Data.Root;)
			{
				const auto& N = Node(Data.Nodes, Current);
				Path = Path.empty() ? N.Name : N.Name + "." + Path;
				Current = Owner(Data.Nodes, Current)->Id;
			}
			return Path;
		}

		std::optional<std::string> ResolveOwnerPath(const TFormDocumentData& Data, std::string_view Path)
		{
			std::string Current = Data.Root;
			while (!Path.empty())
			{
				const auto Dot = Path.find('.');
				const auto Name = Path.substr(0, Dot);
				const auto& Components = Node(Data.Nodes, Current).Components;
				const auto Next = std::find_if(Components.begin(), Components.end(),
					[&](const auto& Id)
					{
						return SameName(Node(Data.Nodes, Id).Name, Name);
					});
				if (Next == Components.end())
					return std::nullopt;
				Current = *Next;
				Path = Dot == std::string_view::npos ? std::string_view() : Path.substr(Dot + 1);
			}
			return Current;
		}

		// The destination owner of each ownership root copied through an exclusive
		// reference: the component with the copied owner's path in the destination.
		TIdMap ResolveLinkedOwners(const TFormDocumentData& Data, const TFormFragment& Fragment)
		{
			TIdMap Owners(0);
			for (const auto& Linked : Fragment.LinkedOwners)
			{
				const auto Owner = ResolveOwnerPath(Data, Linked.Owner);
				if (!Owner)
					throw std::invalid_argument("Cannot paste " + Node(Fragment.Nodes, Linked.Component).Name + ": its owner " + Linked.Owner +
						" is not in the destination.");
				Owners.emplace_back(Linked.Component, *Owner);
			}
			return Owners;
		}

		// Sets each external reference to the destination component with the copied
		// target path when the result is valid. The others stay empty and are reported.
		std::vector<std::string> ResolveExternalReferences(TDocumentEdit& Edit, const TFormFragment& Fragment, const TIdMap& Map)
		{
			std::vector<std::string> Cleared(0);
			for (const auto& Item : Fragment.Nodes)
				for (const auto& P : Item.Properties)
				{
					const auto* Ref = std::get_if<TDocumentReference>(&P.Value);
					const auto& Data = Edit.GetDocument().GetData();
					if (!Ref || Ref->Module.empty() || Data.Modules.contains(Ref->Module))
						continue;
					const auto Id = std::string(Mapped(Map, Item.Id, {}));
					const auto& Target = Node(Data.Nodes, Id);
					if (Detail::InheritsReference(Data, Target, P.Name, *Ref))
						continue;
					Cleared.push_back(Target.Name + "." + P.Name + " (" + Ref->Module + "." + Ref->Path + ")");
					Edit.SetProperties(Id, std::array{ TFormProperty(P.Name, TDocumentReference{}) });
				}
			for (const auto& External : Fragment.ExternalReferences)
			{
				const auto Id = std::string(Mapped(Map, External.Component, {}));
				const auto Target = ResolveOwnerPath(Edit.GetDocument().GetData(), External.Path);
				if (Target)
				{
					auto Trial = Edit.Fork();
					try
					{
						Trial.SetProperties(Id, std::array{ TFormProperty(External.Property, TDocumentReference(*Target)) });
						(void)Trial.Validate();
						Edit = std::move(Trial);
						continue;
					}
					catch (const TFormError&)
					{
					}
					catch (const std::invalid_argument&)
					{
					}
				}
				const auto& Name = Node(Edit.GetDocument().GetData().Nodes, Id).Name;
				Cleared.push_back(Name + "." + External.Property + " (" + External.Path + ")");
			}
			return Cleared;
		}

		TIdMap PrepareOpaquePaste(
			Detail::TDocumentEditStorage& Edit, const TFormFragment& Fragment, std::string_view Container, std::string_view Destination)
		{
			Edit.Usable = false;
			const auto& Catalog = Edit.Context->Catalog;
			auto& Data = Edit.Document.GetData();
			const auto LinkedOwners = ResolveLinkedOwners(Data, Fragment);
			for (const auto& Id : Fragment.OwnershipRoots)
			{
				const auto& Root = Node(Fragment.Nodes, Id);
				const auto& OwnerType =
					Detail::RequireEditingClass(Catalog, Node(Data.Nodes, Mapped(LinkedOwners, Id, Destination)), "paste into owner");
				if (!Root.Opaque)
					Detail::RequireEditingClass(Catalog, Root, "paste ownership").ValidateOwner(OwnerType);
			}
			if (!Fragment.VisualRoots.empty())
			{
				const auto& ParentType = Detail::RequireEditingClass(Catalog, Node(Data.Nodes, Container), "paste into visual parent");
				if (!ParentType.GetVisualCapabilities().AcceptsChildren)
					throw std::invalid_argument("Paste requires a known child-accepting visual container.");
				for (const auto& Id : Fragment.VisualRoots)
				{
					const auto& Root = Node(Fragment.Nodes, Id);
					if (!Root.Opaque)
						Detail::RequireEditingClass(Catalog, Root, "paste parent").ValidateVisualParent(ParentType);
				}
			}
			TIdMap Map;
			Map.reserve(Fragment.Nodes.size());
			for (const auto& N : Fragment.Nodes)
			{
				if (!N.InheritedFrom.empty())
					continue;
				const auto Id = Detail::NextEditingId(Edit);
				Map.emplace_back(N.Id, Id);
				if (N.Frame)
				{
					const auto& Members = N.Frame->Definition->GetData().Nodes;
					for (std::size_t I = 1; I < Members.size(); ++I)
						Map.emplace_back(N.Frame->InstanceIds[I], Detail::FrameMemberId(Id, Members[I].Id));
				}
			}
			const auto Remap = [&](std::string_view Id) -> const std::string&
			{
				for (const auto& P : Map)
					if (P.first == Id)
						return P.second;
				throw std::invalid_argument("Unmapped fragment component.");
			};
			Data.Nodes.reserve(Data.Nodes.size() + Fragment.Nodes.size());
			Edit.InsertedIds.reserve(Edit.InsertedIds.size() + Fragment.Nodes.size());
			for (const auto& N : Fragment.Nodes)
			{
				const auto* OriginalOwner = Owner(Fragment.Nodes, N.Id);
				const auto OwnerId = OriginalOwner ? std::string_view(Remap(OriginalOwner->Id)) : Mapped(LinkedOwners, N.Id, Destination);
				const auto& Owning = Node(Data.Nodes, OwnerId);
				const bool Free = std::none_of(Owning.Components.begin(), Owning.Components.end(),
					[&](const auto& Id)
					{
						return SameName(Node(Data.Nodes, Id).Name, N.Name);
					});
				auto Stem = N.Name;
				if (!Free)
					while (!Stem.empty() && Stem.back() >= '0' && Stem.back() <= '9')
						Stem.pop_back();
				TFormNode Copy(N);
				Copy.Id = Remap(N.Id);
				Copy.FragmentParentClass.clear();
				Copy.Name = Detail::PrepareEditingName(Edit, Owning, Stem, !Free);
				Copy.Components.clear();
				if (!Copy.InheritedFrom.empty())
					Copy.InheritedFrom = Remap(Copy.InheritedFrom);
				if (Copy.Frame)
					for (auto& Id : Copy.Frame->InstanceIds)
						Id = Remap(Id);
				for (auto& E : Copy.Events)
					if (!E.ReceiverId.empty())
						E.ReceiverId = Remap(E.ReceiverId);
				if (Copy.HasParent)
					Copy.Parent = TDocumentReference(N.Parent.Id ? std::string_view(Remap(*N.Parent.Id)) : Container);
				for (auto& P : Copy.Properties)
					if (auto* Ref = std::get_if<TDocumentReference>(&P.Value); Ref && Ref->Id)
						Ref->Id = Remap(*Ref->Id);
					else if (auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&P.Value))
						Panels->RemapControls(Remap);
				if (Copy.Opaque)
					Detail::TOpaqueFormAccess::RemapReferences(Copy, Map, Edit.Context->Limits);
				Data.Nodes.emplace_back(Copy);
				Node(Data.Nodes, OwnerId).Components.emplace_back(Copy.Id);
				Edit.InsertedIds.emplace_back(Copy.Id);
			}
			for (const auto& Entry : Fragment.ZOrder)
			{
				auto& Order = Data.ZOrder.emplace_back(Remap(Entry.Container));
				Order.Children.reserve(Entry.Children.size());
				for (const auto& Id : Entry.Children)
					Order.Children.emplace_back(Remap(Id));
			}
			if (!Fragment.VisualRoots.empty())
			{
				const auto At = std::find_if(Data.ZOrder.begin(), Data.ZOrder.end(),
					[&](const auto& Entry)
					{
						return Entry.Container == Container;
					});
				if (At == Data.ZOrder.end())
					throw std::invalid_argument("Paste destination has no visual order.");
				for (const auto& Id : Fragment.VisualRoots)
					At->Children.emplace_back(Remap(Id));
			}
			auto Selection = std::make_shared<Detail::TSelectionData>();
			Selection->Ids.reserve(Fragment.SelectionRoots.size());
			for (const auto& Id : Fragment.SelectionRoots)
				Selection->Ids.emplace_back(Remap(Id));
			Edit.ResultSelection = Selection;
			Edit.Usable = true;
			return Map;
		}
	}

	TFormFragment CopyComponents(const TEditingSession& Session)
	{
		const auto& State = Detail::TEditingAccess::Get(Session);
		const auto& Data = State.Current->GetData();
		const auto Selected = Session.GetSelection();
		if (Selected.empty() || std::find(Selected.begin(), Selected.end(), Data.Root) != Selected.end())
			throw std::invalid_argument("Select components without the form root to copy or cut.");
		std::vector<std::string_view> Roots(Selected.begin(), Selected.end());
		const auto Closure = Detail::ComponentClosure(*State.Current, State.Context->Catalog, Roots,
			Detail::TClosureRelations::Visual | Detail::TClosureRelations::Logical | Detail::TClosureRelations::Linked);
		std::vector<std::string> Linked(0);
		for (const auto& Id : Closure)
		{
			for (auto& Target : Detail::ExclusiveTargets(Node(Data.Nodes, Id), State.Context->Catalog))
				Linked.push_back(std::move(Target));
		}
		const bool Opaque = std::any_of(Closure.begin(), Closure.end(),
			[&](const auto& Id)
			{
				return Node(Data.Nodes, Id).Opaque.has_value();
			});
		TFormFragment Result;
		for (const auto& Id : Selected)
		{
			auto O = Owner(Data.Nodes, Id);
			bool Nested = false;
			while (O)
			{
				if (std::find(Selected.begin(), Selected.end(), O->Id) != Selected.end())
				{
					Nested = true;
					break;
				}
				O = Owner(Data.Nodes, O->Id);
			}
			auto Parent = Detail::LogicalParent(Node(Data.Nodes, Id), State.Context->Catalog);
			while (Parent)
			{
				if (std::find(Selected.begin(), Selected.end(), *Parent) != Selected.end())
				{
					Nested = true;
					break;
				}
				Parent = Detail::LogicalParent(Node(Data.Nodes, *Parent), State.Context->Catalog);
			}
			if (!Nested)
				Result.SelectionRoots.push_back(Id);
		}
		for (const auto& N : Data.Nodes)
			if (Contains(Closure, N.Id))
			{
				auto& Copy = Result.Nodes.emplace_back(N);
				const auto O = Owner(Data.Nodes, N.Id);
				if (!N.InheritedFrom.empty() && !Contains(Closure, N.InheritedFrom))
				{
					Copy.InheritedFrom.clear();
					Copy.Frame.reset();
					for (auto& Event : Copy.Events)
						Event.ReceiverId.clear();
				}
				if (!Contains(Closure, O->Id))
				{
					Result.OwnershipRoots.push_back(N.Id);
					if (Contains(Linked, N.Id))
						Result.LinkedOwners.push_back({ N.Id, OwnerPath(Data, O->Id) });
				}
				for (auto& P : Copy.Properties)
				{
					auto* R = std::get_if<TDocumentReference>(&P.Value);
					if (!R || !R->Id || Contains(Closure, *R->Id))
						continue;
					Result.ExternalReferences.push_back({ N.Id, P.Name, OwnerPath(Data, *R->Id) });
					*R = TDocumentReference{};
				}
				// An unknown class's references cannot be checked against a destination.
				if (N.Opaque)
					for (const auto& R : N.Opaque->GetReferences())
						if (!Contains(Closure, R.GetId()))
							throw std::invalid_argument("Cannot copy " + N.Name + " [" + N.Id + "] class " + N.Class + ": reference " +
								std::string(R.GetPath()) + " targets outside the fragment (" + std::string(R.GetId()) + ").");
				if (N.Parent.Id && !Contains(Closure, *N.Parent.Id))
				{
					const auto& SourceParent = Node(Data.Nodes, *N.Parent.Id);
					const auto* Type = State.Context->Catalog.Find(SourceParent.Class);
					if (Type && Type->GetChildProperties())
						Copy.FragmentParentClass = SourceParent.Class;
					Copy.Parent.Id.reset();
					if (!Opaque && Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, N, "copy geometry")))
					{
						std::int64_t Left = 0, Top = 0;
						const auto* Current = &N;
						while (Current->Id != Data.Root)
						{
							if (Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, *Current, "copy geometry")))
							{
								const auto Position = ChildGeometry(*Current).Position;
								Left = Add(Left, Position.X);
								Top = Add(Top, Position.Y);
							}
							Current = &Node(Data.Nodes, *Current->Parent.Id);
						}
						SetChildPosition(Copy, Left, Top);
					}
				}
			}
		for (const auto& O : Data.ZOrder)
			if (Contains(Closure, O.Container))
				Result.ZOrder.emplace_back(O);
		std::vector<std::string> Pending{ Data.Root };
		while (!Pending.empty())
		{
			const auto Id = Pending.back();
			Pending.pop_back();
			if (Contains(Closure, Id) && !Node(Result.Nodes, Id).Parent.Id)
				Result.VisualRoots.push_back(Id);
			for (const auto& O : Data.ZOrder)
				if (O.Container == Id)
				{
					for (auto I = O.Children.rbegin(); I != O.Children.rend(); ++I)
						Pending.push_back(*I);
					break;
				}
		}
		std::vector<std::string> Positioned;
		if (!Opaque)
			for (const auto& Id : Result.VisualRoots)
				if (Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, Node(Result.Nodes, Id), "copy geometry")))
					Positioned.push_back(Id);
		if (!Positioned.empty())
		{
			auto Left = ChildGeometry(Node(Result.Nodes, Positioned.front())).Position.X;
			auto Top = ChildGeometry(Node(Result.Nodes, Positioned.front())).Position.Y;
			for (const auto& Id : Positioned)
			{
				const auto Position = ChildGeometry(Node(Result.Nodes, Id)).Position;
				Left = (std::min)(Left, Position.X);
				Top = (std::min)(Top, Position.Y);
			}
			for (auto& N : Result.Nodes)
				if (Contains(Positioned, N.Id))
				{
					const auto Position = ChildGeometry(N).Position;
					SetChildPosition(N, Sub(Position.X, Left), Sub(Position.Y, Top));
				}
		}
		return NormalizeFragment(Result, State.Context->Catalog, State.Context->Limits, State.Context->Policy);
	}

	TPasteResult PasteComponents(TEditingSession& Session, const TFormFragment& Input, std::string_view Container, std::int64_t ClientWidth,
		std::int64_t ClientHeight, std::string_view OwnershipDestination)
	{
		const auto& State = Detail::TEditingAccess::Get(Session);
		const auto F = NormalizeFragment(Input, State.Context->Catalog, State.Context->Limits, State.Context->Policy);
		if (std::any_of(F.Nodes.begin(), F.Nodes.end(),
				[](const auto& N)
				{
					return N.Opaque.has_value();
				}))
		{
			const bool Structural = std::any_of(F.VisualRoots.begin(), F.VisualRoots.end(),
				[&](const auto& Id)
				{
					const auto& N = Node(F.Nodes, Id);
					return !N.Opaque && !Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, N, "paste geometry"));
				});
			const auto& Data = State.Current->GetData();
			const std::string Destination(OwnershipDestination.empty()
					? (Structural ||
								  (!F.VisualRoots.empty() &&
									  (Node(Data.Nodes, Container).InheritedFrom.empty() && !Node(Data.Nodes, Container).Frame &&
										  Detail::InSheetSubtree(*State.Current, Container)))
							  ? Container
							  : std::string_view(Data.Root))
					: OwnershipDestination);
			auto Edit = Session.BeginEdit("Paste components");
			const auto Map = PrepareOpaquePaste(Edit.GetStorage(), F, Container, Destination);
			auto Cleared = ResolveExternalReferences(Edit, F, Map);
			return TPasteResult{ Session.Commit(std::move(Edit)), std::move(Cleared) };
		}
		const auto& Data = State.Current->GetData();
		std::int64_t Offset = 0;
		std::vector<std::string> Positioned;
		for (const auto& Id : F.VisualRoots)
			if (Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, Node(F.Nodes, Id), "paste geometry")))
				Positioned.push_back(Id);
		if (!Positioned.empty() && Positioned.size() != F.VisualRoots.size())
			throw std::invalid_argument("Structural sheets and ordinary components require separate paste destinations.");
		const bool Structural = !F.VisualRoots.empty() && Positioned.empty();
		const std::string Destination(OwnershipDestination.empty()
				? (Structural ||
							  (!F.VisualRoots.empty() &&
								  (Node(Data.Nodes, Container).InheritedFrom.empty() && !Node(Data.Nodes, Container).Frame &&
									  Detail::InSheetSubtree(*State.Current, Container)))
						  ? Container
						  : std::string_view(Data.Root))
				: OwnershipDestination);
		const auto LinkedOwners = ResolveLinkedOwners(Data, F);
		for (const auto& Id : F.OwnershipRoots)
		{
			const auto& OwnerType =
				Detail::RequireEditingClass(State.Context->Catalog, Node(Data.Nodes, Mapped(LinkedOwners, Id, Destination)), "paste into owner");
			Detail::RequireEditingClass(State.Context->Catalog, Node(F.Nodes, Id), "paste ownership").ValidateOwner(OwnerType);
		}
		std::vector<std::string> ExistingOrder;
		if (!F.VisualRoots.empty())
		{
			const auto& Parent = Node(Data.Nodes, Container);
			const auto* ParentType = &Detail::RequireEditingClass(State.Context->Catalog, Parent, "paste into visual parent");
			for (const auto& Id : F.VisualRoots)
				Detail::RequireEditingClass(State.Context->Catalog, Node(F.Nodes, Id), "paste parent").ValidateVisualParent(*ParentType);
			for (const auto& O : Data.ZOrder)
				if (O.Container == Container)
					ExistingOrder = O.Children;
		}
		if (!Positioned.empty() && !State.Context->Catalog.Find(Node(Data.Nodes, Container).Class)->GetLayoutCapabilities().ManagesChildren)
		{
			std::int64_t Right = 0, Bottom = 0;
			for (const auto& Id : Positioned)
			{
				const auto& Root = Node(F.Nodes, Id);
				// Layout places an aligned root along its edge, whatever its position.
				if (Detail::LayoutInteger(Root, Detail::RequireEditingClass(State.Context->Catalog, Root, "paste geometry"), "Align") != 0)
					continue;
				const auto& Geometry = ChildGeometry(Root);
				const auto Position = Geometry.Position;
				if (Position.X < 0 || Position.Y < 0)
					throw std::invalid_argument("Fragment root bounds must be normalized.");
				Right = (std::max)(Right, Add(Position.X, Geometry.Width.value_or(0)));
				Bottom = (std::max)(Bottom, Add(Position.Y, Geometry.Height.value_or(0)));
			}
			const auto& Anchor = Node(F.Nodes, Positioned.front());
			bool Found = false;
			for (std::size_t K = 1; K <= ExistingOrder.size() + 1; ++K)
			{
				const auto Candidate = std::int64_t(K) * 12;
				if (Add(Candidate, Right) > ClientWidth || Add(Candidate, Bottom) > ClientHeight)
					break;
				const auto Position = ChildGeometry(Anchor).Position;
				const auto Left = Add(Candidate, Position.X), Top = Add(Candidate, Position.Y);
				const auto Occupied = std::any_of(ExistingOrder.begin(), ExistingOrder.end(),
					[&](const auto& Id)
					{
						const auto& N = Node(Data.Nodes, Id);
						if (N.Opaque || !Detail::HasConfiguredPosition(Detail::RequireEditingClass(State.Context->Catalog, N, "paste geometry")))
							return false;
						const auto Existing = ChildGeometry(N).Position;
						return Existing.X == Left && Existing.Y == Top;
					});
				if (!Occupied)
				{
					Offset = Candidate;
					Found = true;
					break;
				}
			}
			if (!Found)
				throw std::invalid_argument("The pasted group does not fit an available destination origin.");
		}
		auto Edit = Session.BeginEdit("Paste components");
		TIdMap Map;
		const auto Remap = [&](std::string_view Id) -> const std::string&
		{
			for (const auto& P : Map)
				if (P.first == Id)
					return P.second;
			throw std::invalid_argument("Unmapped fragment component.");
		};
		for (const auto& N : F.Nodes)
		{
			if (!N.InheritedFrom.empty())
				continue;
			const auto O = Owner(F.Nodes, N.Id);
			const std::string OwnerId(O ? std::string_view(Remap(O->Id)) : Mapped(LinkedOwners, N.Id, Destination));
			// Read the private draft only to test names; graph changes use the normal edit operations.
			const auto& DraftNodes = Edit.GetStorage().Document.GetData().Nodes;
			const auto& Owning = Node(DraftNodes, OwnerId);
			const auto Free = std::none_of(Owning.Components.begin(), Owning.Components.end(),
				[&](const auto& Id)
				{
					return SameName(Node(DraftNodes, Id).Name, N.Name);
				});
			auto Stem = N.Name;
			if (!Free)
				while (!Stem.empty() && Stem.back() >= '0' && Stem.back() <= '9')
					Stem.pop_back();
			const bool StageGridChild = N.HasParent && Detail::IsGridParent(State.Context->Catalog, Node(Data.Nodes, Container));
			const auto StagingParent = StageGridChild ? std::string_view(Data.Root) : Container;
			const auto Id = Edit.Insert(N.Class, OwnerId, N.HasParent ? std::optional<std::string_view>(StagingParent) : std::nullopt, Stem, !Free);
			Map.emplace_back(N.Id, Id);
			if (N.Frame)
			{
				Edit.SetFrameDefinition(Id, N.Frame->SourcePath, N.Frame->File, *N.Frame->Definition, {});
				const auto& Frame = *Node(Edit.GetDocument().GetData().Nodes, Id).Frame;
				for (std::size_t I = 1; I < Frame.InstanceIds.size(); ++I)
					Map.emplace_back(N.Frame->InstanceIds[I], Frame.InstanceIds[I]);
			}
		}
		// A fragment supplies complete authored tuples. Validate their relationships at commit.
		Edit.GetStorage().EditingPeerProperties = false;
		std::vector<std::pair<std::int64_t, std::string>> TabPositions;
		for (const auto& N : F.Nodes)
		{
			if (N.HasParent)
			{
				const auto Parent = N.Parent.Id ? std::string_view(Remap(*N.Parent.Id)) : Container;
				if (Node(Edit.GetStorage().Document.GetData().Nodes, Remap(N.Id)).Parent.Id != Parent)
					Edit.SetParent(Remap(N.Id), Parent);
			}
			auto& Draft = Edit.GetStorage().Document;
			auto& Child = Node(Draft.GetData().Nodes, Remap(N.Id));
			auto Source = N;
			if (Child.Parent.Id)
			{
				auto& Parent = Node(Draft.GetData().Nodes, *Child.Parent.Id);
				const auto* Before = State.Context->Catalog.Find(N.Parent.Id ? Node(F.Nodes, *N.Parent.Id).Class : N.FragmentParentClass);
				Detail::RemoveContributions(Source, Before, State.Context->Catalog.Find(Parent.Class));
				if (N.InheritedFrom.empty() && Detail::IsGridParent(State.Context->Catalog, Parent))
				{
					Detail::PlaceDocumentChild(Draft.GetData(), Parent, Child, Detail::DocumentCell(N));
					const auto* Schema = State.Context->Catalog.Find(Parent.Class)->GetChildProperties();
					std::erase_if(Source.Properties,
						[&](const auto& P)
						{
							return Schema->FindProperty(P.Name) != nullptr;
						});
				}
			}
			auto Patch = Source.Properties;
			if (Detail::HasTabOrder(State.Context->Catalog, Source))
			{
				if (N.Parent.Id)
					TabPositions.emplace_back(Detail::TabOrderField(Source), Remap(N.Id));
				std::erase_if(Patch,
					[](const auto& P)
					{
						return P.Name == "TabOrder";
					});
			}
			for (auto& P : Patch)
			{
				if (auto* R = std::get_if<TDocumentReference>(&P.Value); R && R->Id)
					R->Id = Remap(*R->Id);
				else if (auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&P.Value))
					Panels->RemapControls(Remap);
				if (Contains(Positioned, N.Id) && P.Name == "Geometry")
				{
					const auto Position = ChildGeometry(N).Position;
					P.Value = TControlGeometry{ WithChildPosition(ChildGeometry(N), Add(Position.X, Offset), Add(Position.Y, Offset)) };
				}
			}
			Edit.SetProperties(Remap(N.Id), Patch);
			auto& Events = Node(Draft.GetData().Nodes, Remap(N.Id)).Events;
			Events = N.Events;
			for (auto& Event : Events)
			{
				if (!Event.ReceiverId.empty())
					Event.ReceiverId = Remap(Event.ReceiverId);
			}
		}
		std::ranges::sort(TabPositions);
		for (const auto& [Index, Id] : TabPositions)
			Edit.SetProperties(Id, std::array{ TFormProperty("TabOrder", Index) });
		Edit.GetStorage().EditingPeerProperties = true;
		for (const auto& O : F.ZOrder)
		{
			std::vector<std::string_view> Order;
			for (const auto& Id : O.Children)
				Order.push_back(Remap(Id));
			Edit.Reorder(Remap(O.Container), Order);
		}
		if (!F.VisualRoots.empty())
		{
			std::vector<std::string_view> Order(ExistingOrder.begin(), ExistingOrder.end());
			for (const auto& Id : F.VisualRoots)
				Order.push_back(Remap(Id));
			Edit.Reorder(Container, Order);
		}
		std::vector<std::string> Arrived(0);
		for (const auto& Id : F.VisualRoots)
			Arrived.push_back(Remap(Id));
		Detail::AdoptChildren(Edit, State.Context->Catalog, Arrived);
		std::vector<std::string_view> Selected;
		for (const auto& Id : F.SelectionRoots)
			Selected.push_back(Remap(Id));
		Edit.SetResultSelection(Selected);
		auto Cleared = ResolveExternalReferences(Edit, F, Map);
		return TPasteResult{ Session.Commit(std::move(Edit)), std::move(Cleared) };
	}
}
