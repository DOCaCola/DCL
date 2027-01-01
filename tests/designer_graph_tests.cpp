#include "editing_graph_document.hpp"
#include <dcl/designer_fragments.hpp>
#include "test_support.hpp"
#include "../designer/core/editing_state.hpp"

#ifdef _WINDOWS_
#error Headless library tests must not acquire Windows headers.
#endif

namespace DclTests::GraphSuite
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		using namespace EditingFixture;
		using namespace GraphFixture;

		struct TState
		{
			std::shared_ptr<const TFormDocument> Current, Saved;
			std::shared_ptr<const Detail::TSelectionData> Selection;
			std::vector<Detail::THistoryEntry> History;
			Detail::TEditingIdCounter Counter;
			std::size_t Cursor;
			std::uint64_t Generation;
			bool Pruned;

			explicit TState(TEditingSession& Session)
				: Current(Detail::TEditingAccess::Get(Session).Current)
				, Saved(Detail::TEditingAccess::Get(Session).Saved->Document)
				, Selection(Detail::TEditingAccess::Get(Session).Selection)
				, History(Detail::TEditingAccess::Get(Session).History)
				, Counter(Detail::TEditingAccess::Get(Session).Counter)
				, Cursor(Detail::TEditingAccess::Get(Session).Cursor)
				, Generation(Detail::TEditingAccess::Get(Session).Generation)
				, Pruned(Session.WasHistoryPruned())
			{
			}

			void Check(TEditingSession& Session) const
			{
				const auto& S = Detail::TEditingAccess::Get(Session);
				CHECK(S.Current == Current && S.Saved->Document == Saved && S.Selection == Selection);
				CHECK(S.Counter == Counter && S.Cursor == Cursor && S.Generation == Generation && S.Pruned == Pruned);
				CHECK(S.History.size() == History.size());
				if (S.History.size() == History.size())
				{
					for (std::size_t I = 0; I < History.size(); ++I)
					{
						const auto& A = S.History[I];
						const auto& B = History[I];
						CHECK(A.Before == B.Before && A.After == B.After && A.Label == B.Label && A.BeforeSelection == B.BeforeSelection &&
							A.AfterSelection == B.AfterSelection);
					}
				}
			}
		};

		TEditingSessionOptions Opened(std::size_t Count = 64)
		{
			TEditingSessionOptions O;
			O.InitiallySaved = true;
			O.HistoryLimit = Count;
			return O;
		}

		void InvalidOperations()
		{
			const auto Source = Graph();
			const auto Classes = GraphFixture::Classes();
			TEditingSession Session(Source, Classes, Opened());
			const TState Before(Session);
			for (unsigned Kind = 0; Kind < 22; ++Kind)
			{
				auto Edit = Session.BeginEdit("Invalid local graph request");
				CHECK(Throws<std::exception>(
					[&]
					{
						switch (Kind)
						{
							case 0:
								Edit.Insert("Missing", Root, Root, "Button");
								break;
							case 1:
								Edit.Insert("EditingForm", Root, Root, "Form");
								break;
							case 2:
								Edit.Insert("EditingButton", "missing", Root, "Button");
								break;
							case 3:
								Edit.Insert("EditingButton", Root, First, "Button");
								break;
							case 4:
								Edit.Insert("EditingButton", Root, {}, "Button");
								break;
							case 5:
								Edit.Insert("EditingData", Root, Root, "Data");
								break;
							case 6:
								Edit.Insert("EditingButton", Root, Root, "button1", false);
								break;
							case 7:
								Edit.Insert("EditingButton", Root, Root, "", true);
								break;
							case 8:
								Edit.Insert("EditingButton", Root, Root, "Button", true, {}, 99);
								break;
							case 9:
								Edit.Insert("EditingButton", Root, Root, "Button", true, {}, {}, 99);
								break;
							case 10:
								Edit.MoveOwner(Root, PanelId);
								break;
							case 11:
								Edit.MoveOwner(First, First);
								break;
							case 12:
								Edit.SetParent(Root, PanelId);
								break;
							case 13:
								Edit.SetParent(DataId, Root);
								break;
							case 14:
							{
								const std::array Deleted{ Root };
								Edit.Delete(Deleted);
								break;
							}
							case 15:
							{
								const std::array Deleted{ First, First };
								Edit.Delete(Deleted);
								break;
							}
							case 16:
							{
								const std::array Order{ Second, Second };
								Edit.Reorder(Root, Order);
								break;
							}
							case 17:
							{
								const std::array Deleted{ std::string_view("missing") };
								Edit.Delete(Deleted);
								break;
							}
							case 18:
								Edit.Insert("EditingData", Root, {}, "Data", true, {}, {}, 0);
								break;
							case 19:
								Edit.SetParent(First, Root, 3);
								break;
							case 20:
							{
								const std::array Order{ Second };
								Edit.Reorder(Root, Order);
								break;
							}
							case 21:
							{
								const std::array Order{ First, PanelId };
								Edit.Reorder(Root, Order);
								break;
							}
						}
					}));
				CHECK(!Edit.IsUsable());
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Session.Commit(std::move(Edit));
					}));
				Before.Check(Session);
			}
			for (const auto& Property : { TFormProperty("Link", TFormValue(std::in_place_type<TDocumentReference>, First)),
					 TFormProperty("Link", TFormValue(std::in_place_type<TDocumentReference>, "000000000000000000000000000000ff")),
					 TFormProperty("Text", TFormValue(true)) })
			{
				auto Edit = Session.BeginEdit("Invalid inserted property");
				if (Property.Name == "Text")
				{
					CHECK(Throws<TFormError>(
						[&]
						{
							Edit.Insert("EditingData", Root, {}, "Data", true, std::span(&Property, 1));
						}));
					CHECK(!Edit.IsUsable());
					CHECK(Throws<std::logic_error>(
						[&]
						{
							Session.Commit(std::move(Edit));
						}));
				}
				else
				{
					Edit.Insert("EditingData", Root, {}, "Data", true, std::span(&Property, 1));
					CHECK(Throws<TFormError>(
						[&]
						{
							Session.Commit(std::move(Edit));
						}));
				}
				Before.Check(Session);
			}
			auto BadRole = Session.BeginEdit("Invalid inserted role");
			const std::array Role{ TFormProperty("Parent", TFormValue(true)) };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					BadRole.Insert("EditingButton", Root, Root, "Button", true, Role);
				}));
			CHECK(!BadRole.IsUsable());
			Before.Check(Session);
			TEditingSessionOptions Bounded = Opened();
			Bounded.Limits.NameBytes = 7;
			TEditingSession Limited(Source, Classes, Bounded);
			auto Name = Limited.BeginEdit("No suffix space");
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Name.Insert("EditingData", Root, {}, "Seven77");
				}));
			CHECK(!Name.IsUsable() && !Limited.IsContentModified());
		}

		void Relationships()
		{
			const auto Source = Graph();
			const auto Classes = GraphFixture::Classes();
			TEditingSession Session(Source, Classes, Opened());
			auto DeletePanel = Session.BeginEdit("Ownership-only deletion");
			const std::array RemovedPanel{ PanelId };
			DeletePanel.Delete(RemovedPanel);
			bool Dependency = false;
			try
			{
				Session.Commit(std::move(DeletePanel));
			}
			catch (const TFormError& E)
			{
				Dependency = E.GetDiagnostic().Code == TFormErrorCode::UnresolvedReference && E.GetDiagnostic().Path == "/root/components/0/parent";
				CHECK(E.GetDiagnostic().Actual == PanelId);
			}
			CHECK(Dependency && DeletePanel.IsUsable() && !Session.IsContentModified());
			// Deleted old parent does not prevent explicit repair on this same draft.
			DeletePanel.SetParent(First, Root, 0);
			const std::array Clear{ Link({}) };
			DeletePanel.SetProperties(DataId, Clear);
			CHECK(Session.Commit(std::move(DeletePanel)));
			CHECK(Node(Session.GetSnapshot().GetDocument(), Root).Components.size() == 3);
			CHECK(Node(Session.GetSnapshot().GetDocument(), First).Parent.Id == Root);
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source);
			// Repair visual parent first, leaving the ordinary reference as an independent dependency.
			auto Reference = Session.BeginEdit("Ordinary reference dependency");
			Reference.SetParent(First, Root);
			Reference.Delete(RemovedPanel);
			const TState Unchanged(Session);
			try
			{
				Session.Commit(std::move(Reference));
				CHECK(false);
			}
			catch (const TFormError& E)
			{
				CHECK(E.GetDiagnostic().Path == "/root/components/2/properties/Link");
				CHECK(E.GetDiagnostic().Actual == PanelId);
			}
			Unchanged.Check(Session);
			Reference.SetProperties(DataId, Clear);
			CHECK(Session.Commit(std::move(Reference)) && Session.Undo());

			auto Edit = Session.BeginEdit("Separate graphs and list positions");
			Edit.MoveOwner(First, Root, 3); // post-removal root list has three entries; append
			Edit.SetParent(Second, Root, 1); // root visual post-removal contains just panel
			CHECK(Session.Commit(std::move(Edit)));
			CHECK(Node(Session.GetSnapshot().GetDocument(), Root).Components.back() == First);
			CHECK(Node(Session.GetSnapshot().GetDocument(), First).Parent.Id == PanelId);
			CHECK(Visual(Session.GetSnapshot().GetDocument(), Root).Children.back() == Second);
			CHECK(Session.Undo());
			auto Tree = Session.BeginEdit("Move subtree");
			Tree.MoveOwner(First, PanelId);
			Tree.MoveOwner(PanelId, DataId);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Tree.MoveOwner(DataId, First);
				}));
			CHECK(!Tree.IsUsable() && Session.GetSnapshot().GetDocument() == Source);
			auto Cycle = Session.BeginEdit("Repairable visual cycle");
			const auto Nested = Cycle.Insert("EditingPanel", Root, PanelId, "Panel");
			Cycle.SetParent(PanelId, Nested);
			CHECK(Throws<TFormError>(
				[&]
				{
					Session.Commit(std::move(Cycle));
				}));
			Cycle.SetParent(PanelId, Root);
			CHECK(Session.Commit(std::move(Cycle)));
			const auto Complete = Session.GetSnapshot();
			auto Reorder = Session.BeginEdit("Complete permutation");
			const std::array RootOrder{ PanelId, Second };
			Reorder.Reorder(Root, RootOrder);
			CHECK(Session.Commit(std::move(Reorder)));
			CHECK(Visual(Session.GetSnapshot().GetDocument(), Root).Children.front() == PanelId);
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Complete.GetDocument());
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source);
			auto InvalidPosition = Session.BeginEdit("Post-removal bound");
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					InvalidPosition.MoveOwner(First, Root, 4);
				}));
			CHECK(!InvalidPosition.IsUsable());
			auto Move = Session.BeginEdit("Nested ownership subtree");
			Move.MoveOwner(First, PanelId);
			Move.MoveOwner(PanelId, DataId);
			CHECK(Session.Commit(std::move(Move)));
			CHECK(Node(Session.GetSnapshot().GetDocument(), DataId).Components == std::vector<std::string>{ std::string(PanelId) });
			CHECK(Node(Session.GetSnapshot().GetDocument(), PanelId).Components == std::vector<std::string>{ std::string(First) });
			CHECK(Node(Session.GetSnapshot().GetDocument(), First).Parent.Id == PanelId);
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source);
		}

		void IdsAndSelection()
		{
			const auto Source = Graph();
			const auto Classes = GraphFixture::Classes();
			TEditingSession Session(Source, Classes, Opened(1));
			auto& State = Detail::TEditingAccess::Get(Session);
			const auto Counter = State.Counter;
			auto NoOp = Session.BeginEdit("Insert-delete no-op");
			const auto Temporary = NoOp.Insert("EditingData", Root, {}, "Data");
			const std::array DeleteTemporary{ std::string_view(Temporary) };
			NoOp.Delete(DeleteTemporary);
			Session.Select({});
			const TState Before(Session);
			CHECK(!Session.Commit(std::move(NoOp)));
			Before.Check(Session);
			CHECK(State.Counter == Counter);
			auto Add = Session.BeginEdit("Actual insertion");
			const auto A = Add.Insert("EditingData", Root, {}, "Data");
			CHECK(A == Temporary && A == "00000000000000000000000000000006");
			CHECK(Session.Commit(std::move(Add)));
			CHECK(Session.GetSelection()[0] == A);
			const auto AfterInsert = State.Counter;
			CHECK(Session.Undo() && State.Counter == AfterInsert);
			CHECK(Session.GetSelection().empty());
			CHECK(Session.Redo() && Session.GetSelection()[0] == A && State.Counter == AfterInsert);
			CHECK(Session.Undo());
			auto Branch = Session.BeginEdit("Branch");
			const auto B = Branch.Insert("EditingData", Root, {}, "Data");
			CHECK(B != A && B == "00000000000000000000000000000007");
			CHECK(Session.Commit(std::move(Branch)));
			auto Removed = Session.BeginEdit("Delete selected node");
			const std::array CurrentSelection{ Root, std::string_view(B), First };
			Session.Select(CurrentSelection);
			const std::array DeleteB{ std::string_view(B) };
			Removed.Delete(DeleteB);
			CHECK(Session.Commit(std::move(Removed)));
			CHECK(Session.GetSelection().size() == 2 && Session.GetSelection()[0] == Root && Session.GetSelection()[1] == First &&
				Session.WasHistoryPruned());
			CHECK(Session.Undo() && Session.GetSelection().size() == 3 && Session.GetSelection()[1] == B);
			auto Multi = Session.BeginEdit("Latest surviving insertion");
			const auto C = Multi.Insert("EditingData", Root, {}, "Data");
			const auto D = Multi.Insert("EditingData", Root, {}, "Data");
			const std::array DeleteD{ std::string_view(D) };
			Multi.Delete(DeleteD);
			CHECK(Session.Commit(std::move(Multi)) && Session.GetSelection()[0] == C);
			const auto Consumed = State.Counter;
			CHECK(Consumed.Low == 10); // C=8, D=9; changing commit consumes both provisional IDs.
			Session.PrepareSavedMarker(Session.GetSnapshot()).Publish();
			const auto Marker = Session.PrepareSavedMarker(Session.GetSnapshot());

			CHECK(Session.Undo() && Session.Redo());
			Marker.Publish();
			CHECK(State.Counter == Consumed);
			CHECK(!Session.IsContentModified());

			TEditingSession Last(Source, Classes, Opened());
			auto& LastState = Detail::TEditingAccess::Get(Last);
			LastState.Counter = { (std::numeric_limits<std::uint64_t>::max)(), (std::numeric_limits<std::uint64_t>::max)(), false };
			auto Final = Last.BeginEdit("Last ID");
			CHECK(Final.Insert("EditingData", Root, {}, "Data") == "ffffffffffffffffffffffffffffffff");
			CHECK(Last.Commit(std::move(Final)) && LastState.Counter.Exhausted);
			const TState Exhausted(Last);
			auto Overflow = Last.BeginEdit("Exhausted");
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Overflow.Insert("EditingData", Root, {}, "Data");
				}));
			CHECK(!Overflow.IsUsable());
			Exhausted.Check(Last);
			auto Changed = Last.BeginEdit("No allocation required");
			Changed.Rename(First, "Edited");
			CHECK(Last.Commit(std::move(Changed)) && Last.Undo());
			// Removing an initially reserved ID never makes it available to insertion.
			TEditingSession Reserved(Source, Classes);
			auto DeleteInitial = Reserved.BeginEdit("Remove initially reserved");
			const std::array DeleteFirst{ First };
			DeleteInitial.Delete(DeleteFirst);
			CHECK(Reserved.Commit(std::move(DeleteInitial)));
			auto InsertAfter = Reserved.BeginEdit("Skip removed reservation");
			CHECK(InsertAfter.Insert("EditingData", Root, {}, "Data") == "00000000000000000000000000000006");
			CHECK(Reserved.Commit(std::move(InsertAfter)));
		}

		void Reservations()
		{
			auto Source = Graph();
			const auto Classes = GraphFixture::Classes();
			// Reserve sparse low, high and the last value, independently of traversal order.
			constexpr std::string_view High = "fedcba98765432100123456789abcdef";
			constexpr std::string_view Last = "ffffffffffffffffffffffffffffffff";
			Source.GetData().Nodes[0].Components[3] = High;
			Source.GetData().Nodes[4].Id = High;
			auto& Extra = Source.GetData().Nodes.emplace_back(Source.GetData().Nodes[4]);
			Extra.Id = Last;
			Extra.Name = "LastData";
			Source.GetData().Nodes[0].Components.emplace_back(Last);
			TEditingSession Session(Source, Classes);
			auto Edit = Session.BeginEdit("Reservations");
			CHECK(Edit.Insert("EditingData", Root, {}, "Data") == "00000000000000000000000000000005");
			CHECK(Session.Commit(std::move(Edit)));
			auto& State = Detail::TEditingAccess::Get(Session);
			State.Counter = { 0, (std::numeric_limits<std::uint64_t>::max)(), false };
			auto Carry = Session.BeginEdit("Carry");
			CHECK(Carry.Insert("EditingData", Root, {}, "Data") == "0000000000000000ffffffffffffffff");
			CHECK(Carry.Insert("EditingData", Root, {}, "Data") == "00000000000000010000000000000000");
			CHECK(Session.Commit(std::move(Carry)));
			State.Counter = { 0xfedcba9876543210ULL, 0x0123456789abcdefULL, false };
			auto SkipHigh = Session.BeginEdit("Skip reserved high ID");
			CHECK(SkipHigh.Insert("EditingData", Root, {}, "Data") == "fedcba98765432100123456789abcdf0");
			CHECK(Session.Commit(std::move(SkipHigh)));
			State.Counter = { (std::numeric_limits<std::uint64_t>::max)(), (std::numeric_limits<std::uint64_t>::max)(), false };
			auto SkipLast = Session.BeginEdit("Reserved last");
			const TState Before(Session);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					SkipLast.Insert("EditingData", Root, {}, "Data");
				}));
			Before.Check(Session);
		}

		void ClipboardFragments()
		{
			TEditingSession Source(Graph(), GraphFixture::Classes(), Opened());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					CopyComponents(Source);
				}));
			const std::array MixedRoot{ Root, PanelId };
			Source.Select(MixedRoot);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					CopyComponents(Source);
				}));
			const std::array Mixed{ PanelId, DataId };
			Source.Select(Mixed);
			const TState Original(Source);
			const auto F = CopyComponents(Source);
			Original.Check(Source);
			CHECK(F.Nodes.size() == 3 && F.SelectionRoots == std::vector<std::string>({ std::string(PanelId), std::string(DataId) }));
			CHECK(F.VisualRoots == std::vector<std::string>({ std::string(PanelId) }) && F.OwnershipRoots.size() == 3);
			CHECK(WriteFragment(ReadFragment(WriteFragment(F, GraphFixture::Classes()), GraphFixture::Classes()), GraphFixture::Classes()) ==
				WriteFragment(F, GraphFixture::Classes()));
			CHECK(PasteComponents(Source, F, Root, 400, 300));
			CHECK(Source.GetUndoCount() == 1 && Source.GetSelection().size() == 2);
			const auto PastedPanel = Source.GetSelection()[0], PastedData = Source.GetSelection()[1];
			const auto Pasted = Source.GetSnapshot();
			CHECK(PastedPanel != PanelId && PastedData != DataId);
			CHECK(Node(Pasted.GetDocument(), PastedPanel).Name == "Panel2" && Node(Pasted.GetDocument(), PastedData).Name == "Data2");
			const auto& Data = Node(Pasted.GetDocument(), PastedData);
			CHECK(std::get<TDocumentReference>(Data.Properties[0].Value).Id == PastedPanel);
			const auto& Order = Visual(Pasted.GetDocument(), PastedPanel);
			CHECK(Order.Children.size() == 1);
			const auto& Button = Node(Pasted.GetDocument(), Order.Children[0]);
			CHECK(Button.Name == "Button3" && Button.Events == Node(Graph(), First).Events);
			CHECK(Source.Undo() && Source.GetSnapshot().GetDocument() == *Original.Current);
			CHECK(Source.Redo() && Source.GetSnapshot().GetDocument() == Pasted.GetDocument() && Source.GetSelection()[0] == PastedPanel &&
				Source.GetSelection()[1] == PastedData);
			const TState NoFit(Source);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					PasteComponents(Source, F, Root, 50, 50);
				}));
			NoFit.Check(Source);
			auto Empty = Graph();
			Empty.GetData().Nodes.resize(1);
			Empty.GetData().Nodes[0].Components.clear();
			Empty.GetData().ZOrder.resize(1);
			Empty.GetData().ZOrder[0].Children.clear();
			TEditingSession Destination(Empty, GraphFixture::Classes(), Opened());
			CHECK(PasteComponents(Destination, F, Root, 400, 300));
			const auto FreePanel = Destination.GetSelection()[0];
			CHECK(Node(Destination.GetSnapshot().GetDocument(), FreePanel).Name == "Panel1");
			CHECK(Node(Destination.GetSnapshot().GetDocument(), Destination.GetSelection()[1]).Name == "Data1");
			CHECK(PasteComponents(Destination, F, Root, 400, 300));
			const auto& NewPanel = Node(Destination.GetSnapshot().GetDocument(), Destination.GetSelection()[0]);
			CHECK(NewPanel.Name == "Panel2");
			const auto NewGeometry =
				std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Destination.GetSnapshot().GetDocument(), NewPanel.Id, "Geometry")));
			CHECK((NewGeometry.Position == TLogicalPoint{ 24, 24 }));
			const std::array OnlyData{ DataId };
			Source.Select(OnlyData);
			const auto External = CopyComponents(Source);
			CHECK(External.ExternalReferences.size() == 1 && External.ExternalReferences[0].Path == Node(Graph(), PanelId).Name);
			const auto Resolved = PasteComponents(Source, External, {});
			CHECK(Resolved && Resolved.ClearedReferences.empty());
			CHECK(std::get<TDocumentReference>(Node(Source.GetSnapshot().GetDocument(), Source.GetSelection()[0]).Properties[0].Value).Id == PanelId);
			CHECK(Source.Undo());
			TEditingSession Bare(Empty, GraphFixture::Classes(), Opened());
			CHECK(PasteComponents(Bare, External, {}).ClearedReferences.size() == 1);
			auto Clear = Source.BeginEdit("Clear external reference");
			const std::array Patch{ Link({}) };
			Clear.SetProperties(DataId, Patch);
			CHECK(Source.Commit(std::move(Clear)));
			const auto Nonvisual = CopyComponents(Source);
			CHECK(Nonvisual.Nodes.size() == 1 && Nonvisual.VisualRoots.empty());
			CHECK(PasteComponents(Destination, Nonvisual, {}));
			auto LongName = Source.BeginEdit("Maximum name");
			LongName.Rename(DataId, std::string(128, 'A'));
			CHECK(Source.Commit(std::move(LongName)));
			const auto LongFragment = CopyComponents(Source);
			const TState NameBefore(Source);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					PasteComponents(Source, LongFragment, {});
				}));
			NameBefore.Check(Source);
			TEditingSession Crossing(Graph(), GraphFixture::Classes(), Opened());
			auto Cross = Crossing.BeginEdit("Cross independent graphs");
			Cross.MoveOwner(PanelId, First);
			CHECK(Crossing.Commit(std::move(Cross)));
			const std::array PanelOnly{ PanelId };
			Crossing.Select(PanelOnly);
			const auto CrossFragment = CopyComponents(Crossing);
			CHECK(CrossFragment.Nodes.size() == 2 && CrossFragment.OwnershipRoots == std::vector<std::string>({ std::string(First) }));
			CHECK(PasteComponents(Destination, CrossFragment, Root, 400, 300));
			TEditingSession Dependency(Graph(), GraphFixture::Classes(), Opened());
			Dependency.Select(PanelOnly);
			const auto Copy = CopyComponents(Dependency);
			const TState Still(Dependency);
			std::vector<std::string_view> Deleted;
			for (const auto& N : Copy.Nodes)
				Deleted.push_back(N.Id);
			auto Cut = Dependency.BeginEdit("Cut closure");
			Cut.Delete(Deleted);
			CHECK(Throws<TFormError>(
				[&]
				{
					Dependency.Commit(std::move(Cut));
				}));
			Still.Check(Dependency);
		}

		void SavedOwnershipPaths()
		{
			const auto Catalog = GraphFixture::Classes();
			TEditingSession Session(Graph(), Catalog, Opened());
			auto Edit = Session.BeginEdit("Rename container");
			Edit.SetParent(Second, PanelId);
			Edit.Reorder(PanelId, std::array{ Second, First });
			Edit.Rename(PanelId, "WorkPanel");
			CHECK(Session.Commit(std::move(Edit)));
			const auto Bytes = WriteForm(Session.GetSnapshot().GetDocument(), Catalog);
			CHECK(Bytes.find(R"("parent": "WorkPanel")") != Bytes.npos);
			CHECK(Bytes.find(R"("$ref": "WorkPanel")") != Bytes.npos);
			CHECK(Bytes.find(R"("WorkPanel": [)") != Bytes.npos);
			CHECK(WriteForm(ReadForm(Bytes, Catalog), Catalog) == Bytes);
			const auto RootName = Node(Graph(), Root).Name;
			const auto Reject = [&](std::string_view Name)
			{
				auto Invalid = Session.BeginEdit("Invalid component name");
				Invalid.Rename(PanelId, Name);
				CHECK(Throws<TFormError>(
					[&]
					{
						Session.Commit(std::move(Invalid));
					}));
			};
			Reject("");
			Reject(RootName);
			Reject(Node(Graph(), First).Name);
			auto Dangling = Bytes;
			const auto At = Dangling.find(R"("$ref": "WorkPanel")");
			Dangling.replace(At, std::string_view(R"("$ref": "WorkPanel")").size(), R"("$ref": "Missing")");
			CHECK(Throws<TFormError>(
				[&]
				{
					ReadForm(Dangling, Catalog);
				}));
		}

		void Behavior()
		{
			SavedOwnershipPaths();
			ClipboardFragments();
			InvalidOperations();
			Relationships();
			IdsAndSelection();
			Reservations();
			CHECK(Factories == 0 && Accessors == 0);
		}

	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		if (std::string_view(Argv[1]) == "behavior")
		{
			DclTests::Run("designer graph behavior", Behavior);
		}

		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", DclTests::Checks, DclTests::Failures);
		return DclTests::Failures ? 1 : 0;
	}

} // namespace DclTests::Graph
