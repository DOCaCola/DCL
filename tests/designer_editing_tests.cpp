#include "editing_document.hpp"
#include <dcl/designer_fragments.hpp>
#include "test_support.hpp"
#include "../designer/core/editing_state.hpp"
#include "../src/persistence/validation_dependencies.hpp"
#include <optional>
#include <type_traits>

#ifdef _WINDOWS_
#error Headless library tests must not acquire Windows headers.
#endif

namespace DclTests::Editing
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		using namespace EditingFixture;
		static_assert(std::is_same_v<decltype(std::declval<TDocumentSnapshot>().GetDocument()), const TFormDocument&>);

		struct TObserved
		{
			std::shared_ptr<const TFormDocument> Document, Saved;
			std::shared_ptr<const Detail::TSelectionData> Selection;
			std::vector<Detail::THistoryEntry> History;
			std::size_t Cursor;
			std::uint64_t Generation;
			bool Pruned;
			Detail::TEditingIdCounter Counter;

			explicit TObserved(TEditingSession& Session)
				: Document(Detail::TEditingAccess::Get(Session).Current)
				, Saved(Detail::TEditingAccess::Get(Session).Saved->Document)
				, Selection(Detail::TEditingAccess::Get(Session).Selection)
				, History(Detail::TEditingAccess::Get(Session).History)
				, Cursor(Detail::TEditingAccess::Get(Session).Cursor)
				, Generation(Detail::TEditingAccess::Get(Session).Generation)
				, Pruned(Session.WasHistoryPruned())
				, Counter(Detail::TEditingAccess::Get(Session).Counter)
			{
			}

			void Check(TEditingSession& Session) const
			{
				const auto& S = Detail::TEditingAccess::Get(Session);
				CHECK(S.Current == Document && S.Saved->Document == Saved);
				CHECK(S.Selection == Selection && S.Cursor == Cursor && S.Generation == Generation);
				CHECK(S.Pruned == Pruned && S.History.size() == History.size());
				CHECK(S.Counter == Counter);
				if (S.History.size() == History.size())
				{
					for (std::size_t I = 0; I < History.size(); ++I)
					{
						const auto& A = S.History[I];
						const auto& B = History[I];
						CHECK(A.Before == B.Before && A.After == B.After && A.BeforeSelection == B.BeforeSelection &&
							A.AfterSelection == B.AfterSelection && A.Label == B.Label);
						CHECK(A.Forward == B.Forward && A.Reverse == B.Reverse);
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

		void Validation()
		{
			const auto Source = Document();
			const auto Classes = Catalog();
			TEditingSession Session(Source, Classes, Opened());
			Change(Session, "Changed");
			CHECK(Session.Undo());
			const TObserved Before(Session);
			for (auto Name : { "Missing", "Name", "Parent", "Transient", "ReadOnly" })
			{
				auto Draft = Session.BeginEdit("Invalid role");
				const std::array Patch{ TFormProperty(Name, TFormValue(std::int64_t{ 1 })) };
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Draft.SetProperties(First, Patch);
					}));
				CHECK(!Draft.IsUsable());
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Session.Commit(std::move(Draft));
					}));
				Before.Check(Session);
			}
			auto Duplicate = Session.BeginEdit("Failed multi-step");
			Duplicate.Rename(First, "PartlyRenamed");
			const std::array Duplicates{ Caption("First"), Caption("Second") };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Duplicate.SetProperties(First, Duplicates);
				}));
			CHECK(!Duplicate.IsUsable());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Duplicate.Rename(First, "Again");
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Session.Commit(std::move(Duplicate));
				}));
			Before.Check(Session);
			auto Missing = Session.BeginEdit("Missing ID");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Missing.Rename("missing", "Name");
				}));
			CHECK(!Missing.IsUsable());
			Before.Check(Session);
			for (bool Clear : { false, true })
			{
				auto Draft = Session.BeginEdit("Unknown event");
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						if (Clear)
						{
							Draft.ClearEvent(First, "Missing");
						}
						else
						{
							Draft.SetEventSymbol(First, "Missing", "OnOther");
						}
					}));
				CHECK(!Draft.IsUsable());
				Before.Check(Session);
			}
			auto Empty = Session.BeginEdit("Empty symbol");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Empty.SetEventSymbol(First, "OnClick", "");
				}));
			CHECK(!Empty.IsUsable());
			Before.Check(Session);
			for (auto InvalidName : { "", "not an identifier" })
			{
				auto Draft = Session.BeginEdit("Invalid name");
				Draft.Rename(First, InvalidName);
				CHECK(Throws<TFormError>(
					[&]
					{
						Session.Commit(std::move(Draft));
					}));
				Before.Check(Session);
			}
			auto Symbol = Session.BeginEdit("Invalid Unicode symbol");
			Symbol.SetEventSymbol(First, "OnClick", "\xff");
			CHECK(Throws<TFormError>(
				[&]
				{
					Session.Commit(std::move(Symbol));
				}));
			Before.Check(Session);

			for (const auto& Patch :
				{ TFormProperty("Geometry", TFormValue(true)), TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 10, 20 }, -1, 24 })),
					TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { INT32_MAX, 20 }, 1, 24 })),
					TFormProperty("Caption", TFormValue(std::in_place_type<std::string>, "\xff")) })
			{
				auto Draft = Session.BeginEdit("Invalid value");
				if (Patch.Name == "Caption")
				{
					Draft.SetProperties(First, std::span(&Patch, 1));
					CHECK(Draft.IsUsable());
					CHECK(Throws<TFormError>(
						[&]
						{
							Session.Commit(std::move(Draft));
						}));
				}
				else
				{
					CHECK(Throws<std::exception>(
						[&]
						{
							Draft.SetProperties(First, std::span(&Patch, 1));
						}));
					CHECK(!Draft.IsUsable());
					CHECK(Throws<std::logic_error>(
						[&]
						{
							Session.Commit(std::move(Draft));
						}));
				}
				Before.Check(Session);
			}
			auto Name = Session.BeginEdit("Duplicate sibling");
			Name.Rename(First, "button2");
			CHECK(Throws<TFormError>(
				[&]
				{
					Session.Commit(std::move(Name));
				}));
			Before.Check(Session);
			// Intermediate name collision is allowed; the final pair is validated together.
			Name.Rename(Second, "Button3");
			CHECK(Session.Commit(std::move(Name)));
			CHECK(Node(Session.GetSnapshot().GetDocument(), First).Name == "button2");
			CHECK(Session.Undo());
			CHECK(Session.GetSnapshot().GetDocument() == Source && !Session.IsContentModified());
			CHECK(Session.GetUndoCount() == 0 && Session.GetRedoCount() == 1);
			auto Bounds = Session.BeginEdit("Complete bounds");
			const std::array FinalTuple{ TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 2147483642, 20 }, 5, 24 })) };
			Bounds.SetProperties(First, FinalTuple);
			CHECK(Session.Commit(std::move(Bounds)));
			CHECK(std::get<TControlGeometry>(Value(Session.GetSnapshot().GetDocument(), First, "Geometry")) ==
				TControlGeometry(TChildGeometry{ { 2147483642, 20 }, 5, 24 }));
			auto InvalidBounds = Session.BeginEdit("Invalid merged bounds");
			const std::array OverEdge{ TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 2147483642, 20 }, 6, 24 })) };
			const TObserved EdgeBefore(Session);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					InvalidBounds.SetProperties(First, OverEdge);
				}));
			CHECK(!InvalidBounds.IsUsable());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Session.Commit(std::move(InvalidBounds));
				}));
			EdgeBefore.Check(Session);
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Source);
		}

		void SelectionHistory()
		{
			const auto Source = Document();
			const auto Classes = Catalog();
			TEditingSession Session(Source, Classes, Opened(2));
			auto Draft = Session.BeginEdit("At commit");
			Draft.Rename(First, "One");
			const std::array Selection{ Second, Root, First };
			Session.Select(Selection);
			CHECK(Session.Commit(std::move(Draft)));
			Session.Select({});
			CHECK(Session.Undo() && Session.GetSelection().size() == 3 && Session.GetSelection().back() == First);
			const auto Generation = Detail::TEditingAccess::Get(Session).Generation;
			auto NoOp = Session.BeginEdit("No-op");
			NoOp.Rename(First, "Button1");
			const std::array DefaultPatch{ Caption(""), TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 10, 20 }, 80, 24 })) };
			NoOp.SetProperties(First, DefaultPatch);
			NoOp.SetEventSymbol(First, "OnClick", "OnApply");
			CHECK(!Session.Commit(std::move(NoOp)) && !NoOp.IsUsable());
			CHECK(Detail::TEditingAccess::Get(Session).Generation == Generation && Session.GetRedoCount() == 1);
			Session.Select({});
			CHECK(Session.GetRedoCount() == 1 && !Session.IsContentModified());
			CHECK(Session.Redo() && Session.GetSelection().size() == 3);
			const TObserved Before(Session);
			const std::array Unknown{ First, std::string_view("missing") };
			const std::array Duplicate{ Root, Root };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Session.Select(Unknown);
				}));
			Before.Check(Session);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Session.Select(Duplicate);
				}));
			Before.Check(Session);
			Change(Session, "Two");
			const auto SavedTwo = Session.GetSnapshot();
			Session.PrepareSavedMarker(SavedTwo).Publish();
			Change(Session, "Three");
			CHECK(Session.GetUndoCount() == 2 && Session.WasHistoryPruned());
			CHECK(Session.GetUndoLabel() == "Three");
			CHECK(Session.Undo() && !Session.IsContentModified() && Session.GetRedoLabel() == "Three");
			CHECK(Session.Undo() && Session.IsContentModified());
			CHECK(!Session.Undo());
			Change(Session, "Branch");
			CHECK(Session.GetUndoCount() == 1 && Session.GetRedoCount() == 0 && Session.WasHistoryPruned());
			CHECK(Session.IsContentModified());
			auto Equal = Session.BeginEdit("Manually restore saved content");
			Equal.Rename(First, "Two");
			CHECK(Session.Commit(std::move(Equal)) && !Session.IsContentModified());
			CHECK(Session.GetUndoCount() == 2);

			TEditingSession Default(Source, Classes);
			for (unsigned I = 0; I < 501; ++I)
			{
				Change(Default, "Button" + std::to_string(I + 10));
			}
			CHECK(Default.GetUndoCount() == 500 && Default.WasHistoryPruned());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TEditingSession Bad(Source, Classes, Opened(0));
				}));
		}

		void LifetimesAndMarkers()
		{
			const auto Source = Document();
			const auto Classes = Catalog();
			auto Mutable = Source;
			TEditingSession Independent(Mutable, Classes);
			Mutable.GetData().Nodes[0].Name = "CallerMutation";
			CHECK(Node(Independent.GetSnapshot().GetDocument(), Root).Name == "Main");
			TEditingSession Session(Source, Classes, Opened(1));
			const auto Initial = Session.GetSnapshot();
			auto Prepared = Session.PrepareSavedMarker(Initial);
			auto Stale = Session.BeginEdit("Stale");
			Stale.Rename(First, "StaleName");
			Change(Session, "One");
			Change(Session, "Two");
			const TObserved Before(Session);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Session.Commit(std::move(Stale));
				}));
			Before.Check(Session);
			Prepared.Publish();
			CHECK(Session.IsContentModified());
			CHECK(Session.Undo());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Session.Commit(std::move(Stale));
				}));
			CHECK(Session.Redo());
			auto Current = Session.GetSnapshot();
			auto Submitted = Session.PrepareSavedMarker(Current);
			Change(Session, "Three");
			Submitted.Publish();
			CHECK(Session.IsContentModified());
			CHECK(Session.Undo() && !Session.IsContentModified());

			TEditingSession Foreign(Source, Classes, Opened());
			auto Other = Foreign.BeginEdit("Foreign");
			Other.Rename(First, "ForeignName");
			const TObserved Unchanged(Session);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Session.Commit(std::move(Other));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Session.PrepareSavedMarker(Foreign.GetSnapshot());
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Session.PrepareSavedMarker(TDocumentSnapshot{});
				}));
			Unchanged.Check(Session);
			TDocumentSnapshot Empty;
			CHECK(!Empty &&
				Throws<std::logic_error>(
					[&]
					{
						Empty.GetDocument();
					}));
			auto Moved = std::move(Current);
			CHECK(!Current && Moved &&
				Throws<std::logic_error>(
					[&]
					{
						Current.GetDocument();
					}));
			auto Edit = Session.BeginEdit("Moved");
			Edit.Rename(First, "MovedName");
			auto MovedEdit = std::move(Edit);
			CHECK(!Edit.IsUsable() && MovedEdit.IsUsable());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Session.Commit(std::move(Edit));
				}));
			CHECK(Session.Commit(std::move(MovedEdit)));

			std::optional<TDocumentEdit> Retained;
			TDocumentSnapshot RetainedSnapshot;
			std::optional<TPreparedSavedMarker> RetainedMarker;
			std::shared_ptr<Detail::TSavedDocumentSlot> OldSlot;
			alignas(TEditingSession) std::byte Memory[sizeof(TEditingSession)];
			auto* Old = std::construct_at(reinterpret_cast<TEditingSession*>(Memory), Source, Classes);
			RetainedSnapshot = Old->GetSnapshot();
			Retained.emplace(Old->BeginEdit("Outliving session"));
			RetainedMarker.emplace(Old->PrepareSavedMarker(RetainedSnapshot));
			OldSlot = Detail::TEditingAccess::Get(*Old).Saved;
			std::destroy_at(Old);
			Retained->Rename(First, "StillOwned");
			const std::array Patch{ Caption("Retained draft data") };
			Retained->SetProperties(First, Patch);
			Retained->SetEventSymbol(First, "OnClick", "RetainedSymbol");
			Retained->ClearEvent(Second, "OnClick");
			auto* Reused = std::construct_at(reinterpret_cast<TEditingSession*>(Memory), Source, Classes);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Reused->Commit(std::move(*Retained));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Reused->PrepareSavedMarker(RetainedSnapshot);
				}));
			RetainedMarker->Publish();
			CHECK(OldSlot->Document && *OldSlot->Document == Source);
			CHECK(Reused->IsContentModified() && RetainedSnapshot.GetDocument() == Source);
			std::destroy_at(Reused);
			CHECK(Retained->IsUsable());
		}

		void ExhaustionAndNonallocation()
		{
			const auto Source = Document();
			const auto Classes = Catalog();
			TEditingSession Session(Source, Classes, Opened());
			Change(Session, "One");
			const auto Shot = Session.GetSnapshot();
			const auto Marker = Session.PrepareSavedMarker(Shot);
			auto& State = Detail::TEditingAccess::Get(Session);
			State.Generation = (std::numeric_limits<std::uint64_t>::max)();
			const TObserved Before(Session);
			auto Draft = Session.BeginEdit("Exhausted");
			Draft.Rename(First, "Two");
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Session.Commit(std::move(Draft));
				}));
			Before.Check(Session);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Session.Undo();
				}));
			Before.Check(Session);
			auto NoOp = Session.BeginEdit("No-op at exhaustion");
			CHECK(!Session.Commit(std::move(NoOp)));
			Before.Check(Session);

			Marker.Publish();
			auto Copy = Marker;
			auto RvalueCopy = std::move(Copy);
			Copy.Publish();
			RvalueCopy.Publish();
			const auto Preflight = Session.PrepareSavedMarker(Shot);
			Preflight.Publish();
			CHECK(!Session.IsContentModified());

			State.Generation = 10;
			const auto Calls = Validations;

			CHECK(Session.Undo());
			CHECK(Session.GetRedoLabel() == "One");
			CHECK(Session.Redo());
			CHECK(Session.GetUndoLabel() == "One");
			CHECK(Session.GetSnapshot().GetDocument() == Shot.GetDocument());
			CHECK(Validations == Calls);

			CHECK(Session.Undo());
			State.Generation = (std::numeric_limits<std::uint64_t>::max)();
			const TObserved RedoBefore(Session);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Session.Redo();
				}));
			RedoBefore.Check(Session);
		}

		struct TNotificationReceipt
		{
			TEditingSession& Session;
			unsigned Content = 0, Selection = 0;
			bool ReentryRejected = false;

			static void Changed(void* Receiver, const TEditingChange& Change) noexcept
			{
				auto& R = *static_cast<TNotificationReceipt*>(Receiver);
				if (Change.Content)
					++R.Content;
				if (Change.Selection)
					++R.Selection;
				try
				{
					R.Session.Select({});
				}
				catch (const std::logic_error&)
				{
					R.ReentryRejected = true;
				}
				catch (...)
				{
					std::terminate();
				}
			}
		};

		void Notifications()
		{
			const auto Source = Document();
			const auto Classes = Catalog();
			TEditingSession Session(Source, Classes, Opened());
			TNotificationReceipt Receipt{ Session };
			auto Subscription = Session.Observe(&Receipt, TNotificationReceipt::Changed);
			const std::array<std::string_view, 1> Selection{ First };
			Session.Select(Selection);
			CHECK(Receipt.Selection == 1 && Receipt.Content == 0 && Receipt.ReentryRejected);
			Session.Select(Selection);
			CHECK(Receipt.Selection == 1);
			Change(Session, "Notified");
			CHECK(Receipt.Content == 1 && Session.GetUndoCount() == 1);
			CHECK(Session.Undo() && Receipt.Content == 2);
			CHECK(Session.Redo() && Receipt.Content == 3);
			auto NoChange = Session.BeginEdit("No change");
			CHECK(!Session.Commit(std::move(NoChange)) && Receipt.Content == 3);
			Subscription.Reset();
			Change(Session, "Detached");
			CHECK(Receipt.Content == 3);
			TEditingSubscription Surviving;
			{
				TEditingSession Temporary(Source, Classes);
				Surviving = Temporary.Observe(&Receipt, TNotificationReceipt::Changed);
			}
			Surviving.Reset();
		}

		void ResultSelection()
		{
			TEditingSession Session(Document(), Catalog(), Opened());
			const TObserved Before(Session);
			for (const auto& Ids : { std::vector<std::string_view>{ "missing" }, std::vector<std::string_view>{ First, First } })
			{
				auto Noop = Session.BeginEdit("Invalid no-op selection");
				Noop.SetResultSelection(Ids);
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Session.Commit(std::move(Noop));
					}));
				Before.Check(Session);
			}
			const std::array<std::string_view, 2> Result{ Second, First };
			auto Noop = Session.BeginEdit("Valid no-op selection");
			Noop.SetResultSelection(Result);
			CHECK(!Session.Commit(std::move(Noop)));
			Before.Check(Session);
			auto Edit = Session.BeginEdit("Result selection");
			Edit.Rename(First, "Changed");
			Edit.SetResultSelection(Result);
			unsigned Content = 0, Selection = 0;
			const auto Listener = [](void* Data, const TEditingChange& Change) noexcept
			{
				auto* Counts = static_cast<std::array<unsigned*, 2>*>(Data);
				if (Change.Content)
					++*(*Counts)[0];
				if (Change.Selection)
					++*(*Counts)[1];
			};
			std::array<unsigned*, 2> Counts{ &Content, &Selection };
			auto Subscription = Session.Observe(&Counts, Listener);
			CHECK(Session.Commit(std::move(Edit)) && Content == 1 && Selection == 1 && Session.GetUndoCount() == 1);
			CHECK(std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end()) ==
				std::vector<std::string>({ std::string(Second), std::string(First) }));
			CHECK(Session.Undo());
			CHECK(Session.GetSelection().size() == Before.Selection->Ids.size());
			CHECK(Session.Redo());
			CHECK(Session.GetSelection().size() == 2 && Session.GetSelection()[0] == Second && Session.GetSelection()[1] == First);
		}

#include "editing_envelope_tests.inc"
#include "editing_draft_tests.inc"
#include "unknown_editing_tests.inc"

		void Behavior()
		{
			UnknownEditing();
			UnknownEditingFragments();
			DraftCandidates();
			Notifications();
			ResultSelection();
			Validation();
			SelectionHistory();
			LifetimesAndMarkers();
			ExhaustionAndNonallocation();
			CHECK(Factories == 0 && Accessors == 0);
		}

	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Scenario(Argv[1]);
		if (Scenario == "behavior")
		{
			DclTests::Run("designer editing behavior", Behavior);
		}
		else if (Scenario == "envelopes")
		{
			DclTests::Run("canonical change envelopes", ChangeEnvelopes);
		}

		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", DclTests::Checks, DclTests::Failures);
		return DclTests::Failures ? 1 : 0;
	}

} // namespace DclTests::Editing
