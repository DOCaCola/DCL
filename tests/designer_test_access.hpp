#pragma once
#include "../designer/app/shell.hpp"
#include "native_callback.hpp"
#include <dcl/windows_scrolling.hpp>
#include "../designer/core/editing_state.hpp"
#include "../src/platform/windows/list_data_dialog_access.hpp"
#include "../src/platform/windows/control_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclDesigner
{
	struct TDesignerTestAccess
	{
		static TDesignerGridSettings GridSettings(const TDesignerShell& S)
		{
			return { S.SnapToGrid_, S.ShowGrid_, S.GridSpacing_ };
		}

		static auto GridStore(TDesignerShell& S)
		{
			return S.GridSettings_;
		}

		struct TPostedFence
		{
			static constexpr UINT MessageId = WM_APP + 0x7D8;
			unsigned Calls = 0;
			Dcl::TApplication& Application;
			HWND Target;
			std::uint64_t Generation;

			static LRESULT CALLBACK Message(HWND Window, UINT Id, WPARAM W, LPARAM L, UINT_PTR Subclass, DWORD_PTR Data)
			{
				auto& Fence = *reinterpret_cast<TPostedFence*>(Data);
				if (Id == MessageId)
				{
					++Fence.Calls;
					return 0;
				}
				if (Id == WM_NCDESTROY)
					RemoveWindowSubclass(Window, Message, Subclass);
				return DefSubclassProc(Window, Id, W, L);
			}
		};

		static void SettlePostedWork(TDesignerShell& Shell, Dcl::TApplication& Application)
		{
			const auto Window = Shell.GetHandle();
			TPostedFence Fence{ 0, Application, Window, Dcl::Detail::TFormTestAccess::NativeWindowGeneration(Shell) };
			if (!SetWindowSubclass(Window, TPostedFence::Message, 0x7D8, reinterpret_cast<DWORD_PTR>(&Fence)))
				throw std::system_error(GetLastError(), std::system_category(), "Install Workbench fence");

			struct TRemove
			{
				HWND Window;

				~TRemove()
				{
					if (IsWindow(Window))
						CHECK(RemoveWindowSubclass(Window, TPostedFence::Message, 0x7D8));
				}
			} Remove{ Window };

			Dcl::Detail::TFormTestAccess::WithPump(
				Shell,
				+[](Dcl::TForm& Form, Dcl::Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Current = *static_cast<TPostedFence*>(Data);
					int Quit = 0;
					if (!PostMessageW(Current.Target, TPostedFence::MessageId, 0, 0))
						throw std::system_error(GetLastError(), std::system_category(), "Post Workbench fence");
					while (!Current.Calls)
					{
						if (Form.GetHandle() != Current.Target || Dcl::Detail::TFormTestAccess::NativeWindowGeneration(Form) != Current.Generation)
							throw std::runtime_error("Workbench fence target retired.");
						const bool Continue = Dcl::Detail::TFormTestAccess::PumpStep(Form, Pump, Quit);
						if (const auto Error = Current.Application.GetLastException())
							std::rethrow_exception(Error);
						CHECK(Continue);
						if (!Continue)
							throw std::runtime_error("Workbench pump stopped before its posted fence.");
					}
				},
				&Fence);
			CHECK(Fence.Calls == 1);
		}

		static void GridSettings(TDesignerShell& S, const TDesignerGridSettings& Settings)
		{
			S.ApplyGridSettings(Settings);
			Settle(S);
		}

		static void GridSpacingOpened(TDesignerShell& S, void (*Actor)(TGridSpacingDialog&))
		{
			S.GridSpacingOpened_ = Actor;
		}

		static auto ResizePlan(TDesignerShell& S, UINT Key)
		{
			return S.PrepareSelectionResize(Key);
		}

		template<class F>
		static void CommandWork(TDesignerShell& S, F&& Body, bool Delivery = false)
		{
			Dcl::TDispatchScope Dispatch(S.GetContext());
			TDesignerShell::TWork Work(S, Delivery);
			std::forward<F>(Body)();
		}

		static bool CommandBusy(const TDesignerShell& S)
		{
			return S.Busy_ || S.CommandCompletionDepth_ != 0;
		}

		static bool CompletingCommand(const TDesignerShell& S)
		{
			return S.CompletingCommands_;
		}

		static void ParentPickerVisibility(TDesignerShell& S, int Show)
		{
			S.ParentPickerShow_ = Show;
		}

		static void ParentPickerOpened(TDesignerShell& S, void (*Actor)(TParentPicker&))
		{
			S.ParentPickerOpened_ = Actor;
		}

		static Dcl::TTreeView& ParentTree(TParentPicker& D)
		{
			return *D.Tree_;
		}

		static Dcl::TComponentRef<Dcl::TTreeNode> ParentNode(TParentPicker& D, std::string_view Id)
		{
			for (const auto& R : D.Rows_)
				if (R.Id == Id)
					return R.Node;
			return {};
		}

		static auto ParentPlan(TDesignerShell& S)
		{
			return S.PrepareParentMove();
		}

		static auto ParentCandidate(TDesignerShell& S, const TParentMovePlan& P, std::string_view Id)
		{
			return S.PrepareParentMoveTo(P, Id);
		}

		static bool ParentCurrent(TDesignerShell& S, const TParentMovePlan& P)
		{
			return S.ParentMoveCurrent(P);
		}

		static void DirtySelectionStatus(TDesignerShell& S)
		{
			S.SelectionStatusDirty_ = true;
		}

		// Owned hidden modal actors exercise the editor through its normal command and modal loop.
		static void CoordinatedListImages(
			TDesignerShell& S, std::string Small, std::string Large, const Dcl::TImageListEditValue& A, const Dcl::TImageListEditValue& B)
		{
			auto E = S.Session_->BeginEdit("Coordinated image remap");
			S.ApplyImageCandidates(E,
				std::array{ TDesignerShell::TImageEditCandidate{ std::move(Small), A }, TDesignerShell::TImageEditCandidate{ std::move(Large), B } });
			(void)E.Validate();
			TDesignerShell::TWork Work(S);
			S.Session_->Commit(std::move(E));
		}

		static bool AnyCollectionEditorActive(TDesignerShell& S)
		{
			return static_cast<bool>(S.ActiveListEditor_) || static_cast<bool>(S.ActiveTreeEditor_);
		}

		static void InitialEditorProjection(TDesignerShell& S, void (*Hook)(Dcl::TForm&) noexcept)
		{
			S.InitialEditorProjectionHook_ = Hook;
		}

		static void ListEditorVisibility(TDesignerShell& S, int Show)
		{
			S.ListEditorShow_ = Show;
		}

		static void ListEditorOpened(TDesignerShell& S, void (*Actor)(Dcl::TListDataDialog&))
		{
			S.ListEditorOpened_ = Actor;
		}

		static void ListRefusalOpened(TDesignerShell& S, void (*Actor)(Dcl::TForm&))
		{
			S.ListRefusalOpened_ = Actor;
		}

		static const Dcl::TFormDocument& ListDraft(Dcl::TListDataDialog& E)
		{
			return dynamic_cast<const TDocumentListDraft&>(Dcl::Detail::TListDataDialogAccess::Draft(E)).GetDocument();
		}

		static Dcl::TListView& ListEditorRows(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Rows(E);
		}

		static Dcl::TToolBar& ListEditorTools(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Tools(E);
		}

		static Dcl::TListDataEditorKind ListEditorKind(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Kind(E);
		}

		static bool ListEditorReady(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Ready(E);
		}

		static std::exception_ptr ListError(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Error(E);
		}

		static std::exception_ptr TreeError(TTreeItemsEditor& E)
		{
			return E.OperationError_;
		}

		static bool ListEditorFieldsValid(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::FieldsValid(E);
		}

		static bool ListEditorCurrent(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Current(E);
		}

		static std::optional<std::size_t> ListEditorSelection(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Selection(E);
		}

		static bool ListAccepted(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Accepted(E);
		}

		static std::wstring_view ListStatus(Dcl::TListDataDialog& E)
		{
			return Dcl::Detail::TListDataDialogAccess::Status(E);
		}

		static void ListAccept(Dcl::TListDataDialog& E)
		{
			Dcl::Detail::TListDataDialogAccess::Accept(E);
		}

		static void ListProject(Dcl::TListDataDialog& E)
		{
			Dcl::Detail::TListDataDialogAccess::Project(E);
		}

		static void ListPublishProject(TDesignerShell& S, std::string_view Id, const Dcl::TFormListItemCollection& Items, void (*AfterPublish)())
		{
			TDesignerShell::TWork Work(S);
			auto Edit = S.Session_->BeginEdit("List projection boundary");
			Edit.SetProperties(Id, std::array{ Dcl::TFormProperty("Items", Items) });
			S.Session_->Commit(std::move(Edit));
			AfterPublish();
		}

		static bool ListEditorActive(TDesignerShell& S)
		{
			return static_cast<bool>(S.ActiveListEditor_);
		}

		static Dcl::TPropertyDialogResult ListOpen(TDesignerShell& S, Dcl::TListDataEditorKind K)
		{
			return S.OpenListEditor(K);
		}

		static void TreeEditorVisibility(TDesignerShell& S, int Show)
		{
			S.TreeEditorShow_ = Show;
		}

		static void OpenTreeForTest(TDesignerShell& S)
		{
			S.OpenTreeItems();
		}

		static void TreeEditorOpened(TDesignerShell& S, void (*Actor)(TTreeItemsEditor&))
		{
			S.TreeEditorOpened_ = Actor;
		}

		static void TreeRefusalOpened(TDesignerShell& S, void (*Actor)(Dcl::TForm&))
		{
			S.TreeRefusalOpened_ = Actor;
		}

		static const Dcl::TFormDocument& TreeDraft(TTreeItemsEditor& E)
		{
			return E.Draft_->GetDocument();
		}

		static std::string TreeSelection(TTreeItemsEditor& E)
		{
			return E.Selection_;
		}

		static bool TreeReady(TTreeItemsEditor& E)
		{
			return E.Ready_;
		}

		static bool TreeFieldsValid(TTreeItemsEditor& E)
		{
			return E.FieldsValid_;
		}

		static bool TreeCurrent(TTreeItemsEditor& E)
		{
			return E.Current();
		}

		// Place allocation failure at draft acceptance, after native event delivery preparation.
		static void TreeAccept(TTreeItemsEditor& E)
		{
			E.Accept();
		}

		static Dcl::TTreeView& EditorTree(TTreeItemsEditor& E)
		{
			return *E.Tree_;
		}

		static Dcl::TToolBar& TreeToolbar(TTreeItemsEditor& E)
		{
			return *E.Tools_;
		}

		static Dcl::TComponentRef<Dcl::TTreeNode> EditorNode(TTreeItemsEditor& E, std::string_view Id)
		{
			for (const auto& R : E.Rows_)
				if (R.Id == Id)
					return R.View;
			return {};
		}

		static Dcl::TEditingSession& Session(TDesignerShell& S)
		{
			return *S.Session_;
		}

		static Dcl::TLoadedForm& Preview(TDesignerShell& S)
		{
			return S.Preview_;
		}

		static const auto& PreviewMapping(TDesignerShell& S)
		{
			return S.PreviewEntries_;
		}

		static bool PreviewMatchesSource(TDesignerShell& S)
		{
			return S.PreviewOriginal_ && S.PreviewOriginal_.GetDocument() == S.Session_->GetSnapshot().GetDocument();
		}

		static std::string HitVisual(TDesignerShell& S, POINT Point)
		{
			return S.HitVisual(Point);
		}

		static TCanvas& Canvas(TDesignerShell& S)
		{
			return *S.Canvas_;
		}

		static const auto& Catalog(TDesignerShell& S)
		{
			return S.ComponentCatalog_;
		}

		static void Place(TDesignerShell& S, std::string_view Class, std::string_view Container, Dcl::TLogicalPoint Position = { 12, 12 })
		{
			TDesignerShell::TWork Work(S);
			S.InsertComponent(S.ComponentCatalog_.Find(Class), Container, Position);
		}

		static Dcl::TFileOpenDialog& OpenDialog(TDesignerShell& S)
		{
			return *S.OpenDialog_;
		}

		static Dcl::TFileSaveDialog& SaveDialog(TDesignerShell& S)
		{
			return *S.SaveDialog_;
		}

		static const auto& Scene(TDesignerShell& S)
		{
			return S.Scene_;
		}

		static std::wstring_view AdornmentError(TDesignerShell& S)
		{
			return S.AdornmentError_;
		}

		static std::exception_ptr ModelError(TDesignerShell& S)
		{
			return S.ModelError_;
		}

		static std::exception_ptr OperationError(TDesignerShell& S)
		{
			return S.OperationError_;
		}

		static const Dcl::TTaskDialog& MessageDialog(TDesignerShell& S)
		{
			return *S.MessageDialog_;
		}

		static std::exception_ptr PreviewFailure(TDesignerShell& S)
		{
			return S.PreviewFailure_;
		}

		static void ExpectedError(TDesignerShell& S, std::exception_ptr Error)
		{
			S.Expected(std::move(Error));
		}

		static std::wstring_view PreviewError(TDesignerShell& S)
		{
			return S.PreviewError_;
		}

		static bool HasPreview(TDesignerShell& S)
		{
			return static_cast<bool>(S.Preview_);
		}

		static Dcl::TComponentRef<Dcl::TAction> CommandAction(TDesignerShell& S, TDesignerCommandKey Key)
		{
			for (const auto& B : S.CommandBindings_)
				if (B.Key == Key)
					return B.Action;
			throw std::logic_error("Missing designer command action.");
		}

		static Dcl::TActionClientItem& MenuItem(TDesignerShell& S, TDesignerCommandKey Key)
		{
			for (const auto& B : S.CommandBindings_)
			{
				if (B.Key == Key && B.MenuItem)
					return *B.MenuItem.Get();
			}
			throw std::logic_error("Missing designer menu item.");
		}

		static Dcl::TActionMainMenuBar& MainMenuBar(TDesignerShell& S)
		{
			return *S.MainMenuBar_;
		}

		static void ModalUpdateHook(TDesignerShell& S, void (*Hook)(TDesignerShell&, bool) noexcept)
		{
			S.ModalCommandUpdateHook_ = Hook;
		}

		static void UpdateModalCommands(TDesignerShell& S)
		{
			TDesignerShell::TModalCommandScope Scope(S);
		}

		static std::size_t ModalDepth(TDesignerShell& S)
		{
			return S.ModalCommandDepth_;
		}

		static void InjectModelError(TDesignerShell& S, std::exception_ptr Error)
		{
			S.ModelError_ = Error;
			::DclTests::Check(PostMessageW(S.GetHandle(), ModelErrorMessage, 0, 0) != FALSE, "Post model error", __LINE__);
		}

		static void PrintStatusFailure(TDesignerShell& S, bool Cleared, bool Shown, std::wstring_view Actual)
		{
			const auto Context = S.StatusContext();
			std::fprintf(stderr,
				"7J_STATUS_ASSERT model_cleared=%d expected_shown=%d native=[%ls] kind=%d resolved=[%ls] context=%llu,%llu,%llu,%llu\n", Cleared,
				Shown, std::wstring(Actual).c_str(), static_cast<int>(S.StatusKind_), S.StatusMessage_.c_str(), Context.Session, Context.Content,
				Context.Selection, Context.Tool);
			std::fprintf(stderr,
				"7J_STATUS_PRIORITY preview=[%ls] adornment=[%ls] browser=[%ls] selector=[%ls] properties=[%ls] events=[%ls] layout_failed=%d dirty=%d,%d,%d notice=%d\n",
				S.PreviewError_.c_str(), S.AdornmentError_.c_str(), S.BrowserError_.c_str(), S.SelectorError_.c_str(),
				std::wstring(S.PropertiesGrid_->GetError()).c_str(), std::wstring(S.EventsGrid_->GetError()).c_str(), S.LayoutFailed_, S.StatusDirty_,
				S.SelectionStatusDirty_, S.HotStatusDirty_, S.StatusNotice_.has_value());
			if (S.StatusNotice_)
			{
				const auto& N = *S.StatusNotice_;
				std::fprintf(stderr, "7J_STATUS_NOTICE kind=%d context=%llu,%llu,%llu,%llu text=[%ls]\n", static_cast<int>(N.Kind), N.Context.Session,
					N.Context.Content, N.Context.Selection, N.Context.Tool, N.Text.c_str());
			}
			const auto Error = [](const char* Name, std::exception_ptr E)
			{
				if (!E)
					return;
				try
				{
					std::rethrow_exception(E);
				}
				catch (const std::exception& Cause)
				{
					std::fprintf(stderr, "7J_STATUS_ERROR source=%s type=%s what=[%s]\n", Name, typeid(Cause).name(), Cause.what());
				}
				catch (...)
				{
					std::fprintf(stderr, "7J_STATUS_ERROR source=%s type=nonstandard\n", Name);
				}
			};
			Error("model", S.ModelError_);
			Error("projection", S.ProjectionError_);
			for (std::size_t I = 0; I < S.DeferredFailures_.size(); ++I)
			{
				const auto& R = S.DeferredFailures_[I];
				if (!R.Error && !R.Pending && !R.Active)
					continue;
				std::fprintf(stderr, "7J_STATUS_DEFERRED index=%zu active=%d pending=%d repeats=%llu session=%llu question=%llu image=%llu\n", I,
					R.Active, R.Pending, R.Repeats, R.Session, R.Question, R.ImageEditor);
				Error("deferred", R.Error);
			}
		}

		static auto PreparedScene(TDesignerShell& S)
		{
			return S.PrepareScene();
		}

		static Dcl::TPixelPoint PlacementInputPoint(TDesignerShell& S, std::string_view Id)
		{
			S.RevealSelection();
			Settle(S);
			auto& Canvas = *S.Canvas_;
			auto& Target = *S.Preview_.GetReference<Dcl::TWinControl>(Id).Get();
			const auto Client = Dcl::Detail::TControlAccess::MeasureViewPixels(Target, Canvas, true);
			if (!Client)
				throw std::logic_error("Placement target has no projected client.");
			RECT View{};
			if (!GetClientRect(Canvas.GetHandle(), &View))
				throw std::system_error(GetLastError(), std::system_category(), "Placement canvas client");
			RECT Visible{ Client->Left, Client->Top, Client->Left + Client->Width, Client->Top + Client->Height };
			if (!IntersectRect(&Visible, &Visible, &View))
				throw std::logic_error("Placement target has no visible client.");
			for (auto* Parent = Target.GetParent(); Parent; Parent = Parent->GetParent())
			{
				const auto Bounds = Dcl::Detail::TControlAccess::MeasureViewPixels(*Parent, Canvas, true);
				if (!Bounds)
					throw std::logic_error("Placement ancestor has no projected client.");
				const RECT Clip{ Bounds->Left, Bounds->Top, Bounds->Left + Bounds->Width, Bounds->Top + Bounds->Height };
				if (!IntersectRect(&Visible, &Visible, &Clip))
					throw std::logic_error("Placement target is clipped by its ancestor.");
			}
			std::vector<LONG> X{ Visible.left, Visible.right }, Y{ Visible.top, Visible.bottom };
			std::vector<RECT> Containers;
			for (const auto& N : S.Session_->GetSnapshot().GetDocument().GetData().Nodes)
			{
				if (!S.HasActualPreview(N.Id))
					continue;
				const auto Ref = S.PreviewReference(N.Id);
				const auto* Control = dynamic_cast<Dcl::TControl*>(Ref.Get());
				if (!Control)
					continue;
				bool Ancestor = false;
				for (const auto* P = &Target; P; P = P->GetParent())
					if (P == Control)
						Ancestor = true;
				bool Shown = true;
				for (const auto* P = Control; P && P->GetParent(); P = P->GetParent())
					if (const auto* Window = dynamic_cast<const Dcl::TWinControl*>(P);
						Window && !(GetWindowLongPtrW(Window->GetHandle(), GWL_STYLE) & WS_VISIBLE))
						Shown = false;
				if (Ancestor || !Shown || !Control->GetClassIdentity().GetTraits().Visual.AcceptsChildren)
					continue;
				const auto Bounds = Dcl::Detail::TControlAccess::MeasureViewPixels(*Control, Canvas, false);
				if (!Bounds)
					continue;
				Containers.push_back({ Bounds->Left, Bounds->Top, Bounds->Left + Bounds->Width, Bounds->Top + Bounds->Height });
				X.push_back(std::clamp<LONG>(Bounds->Left, Visible.left, Visible.right));
				X.push_back(std::clamp<LONG>(Bounds->Left + Bounds->Width, Visible.left, Visible.right));
				Y.push_back(std::clamp<LONG>(Bounds->Top, Visible.top, Visible.bottom));
				Y.push_back(std::clamp<LONG>(Bounds->Top + Bounds->Height, Visible.top, Visible.bottom));
			}
			const auto Sort = [](auto& Values)
			{
				std::sort(Values.begin(), Values.end());
				Values.erase(std::unique(Values.begin(), Values.end()), Values.end());
			};
			Sort(X);
			Sort(Y);
			for (std::size_t Row = 1; Row < Y.size(); ++Row)
				for (std::size_t Column = 1; Column < X.size(); ++Column)
				{
					POINT Point{ X[Column - 1] + (X[Column] - X[Column - 1]) / 2, Y[Row - 1] + (Y[Row] - Y[Row - 1]) / 2 };
					if (std::any_of(Containers.begin(), Containers.end(),
							[&](const auto& R)
							{
								return PtInRect(&R, Point) != FALSE;
							}))
						continue;
					const auto Hit = S.HitVisual(Point);
					const bool Intended = !Hit.empty() && S.PlacementContainer(Hit, std::array{ S.ArmedClass_ }) == Id;
					::DclTests::Check(Intended, "Derived native placement point hits the intended container", __LINE__);
					if (!Intended)
						throw ::DclTests::TScenarioFailure{};
					MapWindowPoints(Canvas.GetHandle(), Target.GetHandle(), &Point, 1);
					return { Point.x, Point.y };
				}
			throw std::logic_error("Placement target has no exposed native client point.");
		}

		static const auto& Ids(TDesignerShell& S)
		{
			return S.Display_.Ids;
		}

		static Dcl::TComponentRef<Dcl::TTreeNode> BrowserNode(TDesignerShell& S, std::string_view Id)
		{
			for (const auto& E : S.BrowserEntries_)
				if (E.Id == Id)
					return E.Node;
			return {};
		}

		static std::size_t BrowserMapCount(TDesignerShell& S)
		{
			return S.BrowserEntries_.size();
		}

		static std::string_view Armed(TDesignerShell& S)
		{
			return S.ArmedClass_;
		}

		static void PrintListGateState(TDesignerShell& S)
		{
			std::fprintf(stderr,
				"LIST_GATE_STATE ready=%d busy=%d native_adornment=%d restore_pending=%d restore_queued=%d layout_pending=%d native_layout=%d layout_failed=%d sizing=%d prompt=%u properties_pending=%d events_pending=%d popup=%d properties_error=[%ls]\n",
				S.IsCommandReady(), S.Busy_, S.NativeAdornmentWork_, S.RestorePending_, S.RestoreQueued_, S.LayoutPending_, S.GetLayoutPending(),
				S.LayoutFailed_, S.Sizing_, static_cast<unsigned>(S.QuestionPhase_), S.PropertiesGrid_->HasPendingEdit(),
				S.EventsGrid_->HasPendingEdit(), S.GetNativePopupActive(), std::wstring(S.PropertiesGrid_->GetError()).c_str());
		}

		static bool RestorationPending(TDesignerShell& S)
		{
			return S.RestorePending_;
		}

		static bool ModelErrorPending(TDesignerShell& S)
		{
			return static_cast<bool>(S.ModelError_);
		}

		static bool BrowserStale(TDesignerShell& S)
		{
			return S.BrowserStale_;
		}

		static const auto& BrowserError(TDesignerShell& S)
		{
			return S.BrowserError_;
		}

		static const auto& BrowserFailure(TDesignerShell& S)
		{
			return S.BrowserFailure_;
		}

		static const auto& SelectorError(TDesignerShell& S)
		{
			return S.SelectorError_;
		}

		static bool SelectorStale(TDesignerShell& S)
		{
			return S.SelectorStale_;
		}

		static void RebuildBrowser(TDesignerShell& S)
		{
			S.SyncBrowser(S.Display_);
		}

		static void RebuildCurrentBrowser(TDesignerShell& S)
		{
			S.SyncBrowser(S.PreparePresentation(*S.Session_));
		}

		static Dcl::TToolBar& InspectorToolbar(TDesignerShell& S)
		{
			return *S.InspectorToolbar_;
		}

		static bool InspectorEvents(TDesignerShell& S)
		{
			return S.EventsShown_;
		}

		static void InspectorPage(TDesignerShell& S, bool Events)
		{
			S.ShowInspectorPage(Events);
		}

		static void InspectorSort(TDesignerShell& S, Dcl::TPropertySort Sort)
		{
			S.SetInspectorSort(Sort);
		}

		static std::string Selected(TDesignerShell& S)
		{
			return S.Display_.SelectedId;
		}

		static const auto& Path(TDesignerShell& S)
		{
			return S.SavedPath_;
		}

		static void OpenDocument(TDesignerShell& S, const std::filesystem::path& Path)
		{
			S.Attempt();
			S.Perform(TDesignerShell::TCommand::Open, &Path);
			S.DrainAdornment();
		}

		static void SaveDocument(TDesignerShell& S, const std::filesystem::path& Path)
		{
			S.Attempt();
			S.Perform(TDesignerShell::TCommand::SaveAs, &Path);
			S.DrainAdornment();
		}

		static Dcl::TPopupActionBar& ContextMenu(TDesignerShell& S)
		{
			return *S.ContextPopup_.Get();
		}

		static Dcl::TComponentRef<Dcl::TPopupActionBar> ContextTemplate(TDesignerShell& S)
		{
			auto Context = std::make_shared<TDesignerShell::TContextState>();
			Context->Snapshot = S.Session_->GetSnapshot();
			Context->Session = S.Session_.get();
			Context->Selection.assign(S.Session_->GetSelection().begin(), S.Session_->GetSelection().end());
			Context->Generation = S.Canvas_->GetViewGeneration();
			auto Id = Context->Selection.back();
			for (;;)
			{
				const auto& Nodes = Context->Snapshot.GetDocument().GetData().Nodes;
				const auto& N = *std::find_if(Nodes.begin(), Nodes.end(),
					[&](const auto& V)
					{
						return V.Id == Id;
					});
				if (!N.Parent.Id)
					break;
				Id = *N.Parent.Id;
				Context->Ancestors.push_back(Id);
			}
			S.Context_ = Context;
			S.ContextPopup_ = {};
			try
			{
				S.PrepareContextMenu(Context);
				S.CommandActions_->Update();
				const auto Result = S.ContextPopup_;
				S.ContextPopup_ = {};
				S.Context_.reset();
				return Result;
			}
			catch (...)
			{
				S.ContextPopup_ = {};
				S.Context_.reset();
				throw;
			}
		}

		static Dcl::TPopupActionBar& ImageContextMenu(TDesignerShell& S)
		{
			return *S.ImageEditorPopup_;
		}

		static void ContextGateFailure(TDesignerShell& S)
		{
			std::fprintf(stderr,
				"CONTEXT_GATE busy=%d prompt=%u adornment_work=%d layout_ready=%d layout_pending=%d native_layout_pending=%d layout_failed=%d preview=%d armed=%s gesture=%d sizing=%d adornment_error=%d context=%d selection=%s%c",
				S.Busy_, static_cast<unsigned>(S.QuestionPhase_), S.NativeAdornmentWork_, S.LayoutReady_, S.LayoutPending_, S.GetLayoutPending(),
				S.LayoutFailed_, static_cast<bool>(S.Preview_), S.ArmedClass_.c_str(), S.Gesture_.has_value(), S.Sizing_, !S.AdornmentError_.empty(),
				static_cast<bool>(S.Context_), S.Display_.SelectedId.c_str(), 10);
		}

		static bool Active(TDesignerShell& S)
		{
			return S.Gesture_.has_value();
		}

		static Dcl::TActionClientItem& OpenModules(TDesignerShell& S)
		{
			return *S.OpenModules_;
		}

		static Dcl::TActionClientItem& RemoveModules(TDesignerShell& S)
		{
			return *S.RemoveModules_;
		}

		static Dcl::TPanel& Tool(TDesignerShell& S, std::size_t I)
		{
			return *S.Tools_.at(I);
		}

		static Dcl::TPanel& Body(TDesignerShell& S)
		{
			return *S.Body_;
		}

		static Dcl::TPanel& Centre(TDesignerShell& S)
		{
			return *S.Centre_;
		}

		static Dcl::TSplitter& DescriptionSplitter(TDesignerShell& S)
		{
			return *S.DescriptionSplitter_;
		}

		static void RestoreLayout(TDesignerShell& S)
		{
			S.CoordinateLayout(
				[&]
				{
					S.RestoreLayout();
				});
		}

		static void SaveLayout(TDesignerShell& S)
		{
			S.SaveLayout();
		}

		static std::shared_ptr<TDesignerLayoutStore> LayoutStore(TDesignerShell& S)
		{
			return S.LayoutSettings_;
		}

		static const std::string& DefaultLayout(TDesignerShell& S)
		{
			return S.DefaultLayout_;
		}

		static unsigned LayoutRestorations(TDesignerShell& S)
		{
			return S.LayoutRestorations_;
		}

		static void Settle(TDesignerShell& S, std::string_view ExpectedModelError = {})
		{
			DclTests::TNativeActorBoundary Actor("designer work barrier");
			bool ExpectedSeen = false;
			const auto CheckModel = [&]
			{
				if (!S.ModelError_)
					return;
				try
				{
					std::rethrow_exception(S.ModelError_);
				}
				catch (const std::exception& Error)
				{
					const bool Matches = !ExpectedModelError.empty() && Error.what() == ExpectedModelError;
					if (!Matches)
						std::fprintf(stderr, "UNEXPECTED_MODEL_ERROR %s\n", Error.what());
					::DclTests::Check(Matches, "Expected model error text", __LINE__);
					if (!Matches)
						throw ::DclTests::TScenarioFailure{};
					ExpectedSeen = true;
				}
				catch (...)
				{
					std::fprintf(stderr, "UNEXPECTED_MODEL_ERROR nonstandard\n");
					::DclTests::Check(false, "Standard model error", __LINE__);
					throw;
				}
			};
			CheckModel();

			struct TQuitRestoration
			{
				bool Pending = false;
				int Code = 0;

				~TQuitRestoration()
				{
					if (Pending)
						PostQuitMessage(Code);
				}
			} Quit;

			const auto Drain = [&](UINT Message)
			{
				MSG M{};
				while (PeekMessageW(&M, S.GetHandle(), Message, Message, PM_REMOVE))
				{
					if (M.message == WM_QUIT)
					{
						if (Quit.Pending)
						{
							std::fprintf(stderr, "DESIGNER_BARRIER_DUPLICATE_QUIT first=%d second=%llu%c", Quit.Code,
								static_cast<unsigned long long>(M.wParam), 10);
							::DclTests::Check(false, "Designer work barrier retrieved a second WM_QUIT", __LINE__);
						}
						else
						{
							Quit.Pending = true;
							Quit.Code = static_cast<int>(M.wParam);
						}
					}
					else
					{
						if (M.message == ModelErrorMessage)
							CheckModel();
						DispatchMessageW(&M);
					}
				}
			};
			constexpr UINT LayoutMessage = WM_APP + 0x4D2;
			Drain(LayoutMessage);
			Drain(RestoreAdornmentMessage);
			Drain(QuestionMessage);
			Drain(ImageEditorMessage);
			Drain(ModelErrorMessage);
			Drain(LayoutMessage);
			Drain(RestoreAdornmentMessage);
			CheckModel();
			if (!ExpectedModelError.empty())
			{
				::DclTests::Check(ExpectedSeen, "Expected model error observed", __LINE__);
				if (!ExpectedSeen)
					throw ::DclTests::TScenarioFailure{};
			}
		}

		static void Origin(TDesignerShell& S, Dcl::TLogicalPoint P)
		{
			S.ChangeViewOrigin(P);
			Settle(S);
		}

		static void Select(TDesignerShell& S, std::string_view Id)
		{
			S.Attempt();
			S.Session_->Select(std::array{ Id });
			S.FlushModelChanges();
			S.DrainAdornment();
		}

		static void Refresh(TDesignerShell& S)
		{
			S.Attempt();
			S.Refresh();
			S.DrainAdornment();
		}

		static void FailPreview(TDesignerShell& S)
		{
			S.FailPreview_ = true;
		}

		// Seed a presentation fixture through the existing replacement path.
		// Open dialogs and dirty-document transitions have their own workflow tests.
		static void LoadFixture(TDesignerShell& S, const std::filesystem::path& Path)
		{
			S.Attempt();
			S.Session_->PrepareSavedMarker(S.Session_->GetSnapshot()).Publish();
			auto Replacement = S.PrepareReplacement(Path);
			if (!Replacement)
				throw std::logic_error("Invalid designer fixture document.");
			S.RequestTransition(TDesignerShell::TTransition::Replace, std::move(Replacement));
			S.DrainAdornment();
		}

		static void Typed(TDesignerShell& S, Dcl::TDesignInput Input)
		{
			S.CanvasInput(Input);
		}

		static std::uint64_t CommandSerial(TDesignerShell& S)
		{
			return S.CommandSerial_;
		}

		static void Busy(TDesignerShell& S, bool Value)
		{
			S.Busy_ = Value;
		}

		static void QuestionBlocked(TDesignerShell& S, bool Value)
		{
			S.SetQuestionPhase(Value ? TDesignerShell::TQuestionPhase::Showing : TDesignerShell::TQuestionPhase::Idle);
		}

		static void QueueModalRestore(TDesignerShell& S)
		{
			S.RequestLayoutRebind();
		}

		static bool RecoveryRestoreQueued(TDesignerShell& S)
		{
			return S.RestoreQueued_;
		}

		static bool RecoveryLayoutSettled(TDesignerShell& S)
		{
			return !S.RestoreQueued_ && !S.LayoutPending_;
		}

		static bool Ready(TDesignerShell& S)
		{
			return S.IsCommandReady();
		}

		using TPreparationSite = TDesignerShell::TDeferredPreparationSite;

		static bool DeferredPreparationArmed(TDesignerShell& S)
		{
			return S.DeferredPreparation_.has_value() || S.ObserverAdornmentHook_;
		}

		static void ObserverAdornmentPreparation(TDesignerShell& S, void (&Hook)())
		{
			RequireNoDeferredPreparation(S);
			S.ObserverAdornmentConsumptions_ = 0;
			S.ObserverAdornmentHook_ = &Hook;
		}

		static bool ObserverAdornmentConsumed(TDesignerShell& S)
		{
			return !S.ObserverAdornmentHook_ && S.ObserverAdornmentConsumptions_ == 1;
		}

		static void RequireNoDeferredPreparation(TDesignerShell& S)
		{
			const bool Clear = !DeferredPreparationArmed(S);
			::DclTests::Check(Clear, "Deferred preparation hook must be consumed before reset", __LINE__);
			if (!Clear)
				throw ::DclTests::TScenarioFailure{};
		}

		static void DeferredPreparation(TDesignerShell& S, TPreparationSite Site, void (&Hook)() noexcept)
		{
			RequireNoDeferredPreparation(S);
			S.DeferredPreparation_ = TDesignerShell::TDeferredPreparation{ Site, &Hook };
			S.DeferredPreparationConsumed_.reset();
			S.DeferredPreparationConsumptions_ = 0;
		}

		static bool DeferredPreparationConsumed(TDesignerShell& S, TPreparationSite Site)
		{
			return !S.DeferredPreparation_ && S.DeferredPreparationConsumed_ == Site && S.DeferredPreparationConsumptions_ == 1;
		}

		static std::uint64_t DeferredReceipts(TDesignerShell& S, Dcl::TDeferredFailureSource Source)
		{
			switch (Source)
			{
				case Dcl::TDeferredFailureSource::CommandViews:
					return S.DeferredFailures_[0].Repeats;
				case Dcl::TDeferredFailureSource::Accelerators:
					return S.DeferredFailures_[1].Repeats;
				case Dcl::TDeferredFailureSource::Menus:
					return S.DeferredFailures_[2].Repeats;
				case Dcl::TDeferredFailureSource::ToolBars:
					return S.DeferredFailures_[3].Repeats;
				case Dcl::TDeferredFailureSource::Buttons:
					return S.DeferredFailures_[4].Repeats;
				case Dcl::TDeferredFailureSource::ControlViews:
					return S.DeferredFailures_[5].Repeats;
				case Dcl::TDeferredFailureSource::Status:
					return S.DeferredFailures_[6].Repeats;
				case Dcl::TDeferredFailureSource::Adornments:
					return S.DeferredFailures_[7].Repeats;
				case Dcl::TDeferredFailureSource::Layout:
					return S.DeferredFailures_[8].Repeats;
				case Dcl::TDeferredFailureSource::EditorPreview:
					return S.DeferredFailures_[9].Repeats;
				case Dcl::TDeferredFailureSource::Continuations:
					return S.DeferredFailures_[10].Repeats;
			}
			std::terminate();
		}

		static std::uint64_t DeferredTotal(TDesignerShell& S)
		{
			std::uint64_t N = 0;
			for (const auto& R : S.DeferredFailures_)
				N += R.Repeats;
			return N;
		}

		static bool DeferredViewsCurrent(TDesignerShell& S)
		{
			return !S.SelectionStatusDirty_ && !S.DescriptionDirty_ && !S.HotStatusDirty_ && !S.StatusDirty_ && !S.DeferredOutputDirty_ &&
				!S.ModelError_ && !S.LayoutPending_ && !S.LayoutFailed_ && !S.RestorePending_ && S.Toolbar_->HandleAllocated() &&
				S.StatusBar_->HandleAllocated();
		}

		static bool SelectionStatusDirty(TDesignerShell& S)
		{
			return S.SelectionStatusDirty_;
		}

		static std::wstring DeferredDetails(TDesignerShell& S)
		{
			return S.DeferredFailureText();
		}

		static std::exception_ptr DeferredStatusError(TDesignerShell& S)
		{
			return S.DeferredFailures_[6].Error;
		}

		static bool DeferredStatusPending(TDesignerShell& S)
		{
			return S.DeferredFailures_[6].Pending;
		}

		static bool DeferredOutputDirty(TDesignerShell& S)
		{
			return S.DeferredOutputDirty_;
		}

		static void RenderDeferredOutput(TDesignerShell& S)
		{
			S.RenderDeferredFailures();
		}

		static bool DeferredPending(TDesignerShell& S, std::size_t Index)
		{
			return S.DeferredFailures_[Index].Pending;
		}

		static void DeferredRepeatCount(TDesignerShell& S, std::size_t Index, std::uint64_t Count)
		{
			S.DeferredFailures_[Index].Repeats = Count;
		}

		static bool StatusIsError(TDesignerShell& S)
		{
			return S.StatusKind_ == TDesignerShell::TStatusKind::Error;
		}

		static bool ImageRequestPending(TDesignerShell& S)
		{
			return S.ImageEditorRequest_.has_value();
		}

		static std::uint64_t ImageRequestSerial(TDesignerShell& S)
		{
			return S.ImageEditorSerial_;
		}

		static void QueueImageRequest(TDesignerShell& S, std::string_view Id)
		{
			S.QueueImageEditor(Id);
		}

		static void ShowImageRequest(TDesignerShell& S)
		{
			S.ImageEditorQueued_ = false;
			S.ShowImageEditor(S.ImageEditorSerial_);
		}

		static void SupersedeNew(TDesignerShell& S)
		{
			S.RequestTransition(TDesignerShell::TTransition::Replace, S.PrepareReplacement());
		}

		static void ToolbarEditorVisibility(TDesignerShell& S, int Show)
		{
			S.ToolbarEditorShow_ = Show;
		}

		static std::size_t ToolbarEditorCount(TDesignerShell& S)
		{
			return S.ToolbarEditors_.size();
		}

		static Dcl::TComponentRef<TToolbarEditor> ToolbarEditor(TDesignerShell& S, std::string_view Id)
		{
			for (const auto& E : S.ToolbarEditors_)
				if (E->BarId_ == Id)
					return Dcl::TComponentRef<TToolbarEditor>(*E);
			return {};
		}

		static Dcl::TTreeView& ToolbarTree(TToolbarEditor& E)
		{
			return *E.Tree_;
		}

		static Dcl::TToolBar& ToolbarCommands(TToolbarEditor& E)
		{
			return *E.Toolbar_;
		}

		static Dcl::TToolBar& ToolbarPreview(TToolbarEditor& E)
		{
			return *E.PreviewGraph_.GetReference<Dcl::TToolBar>(E.BarId_).Get();
		}

		static const Dcl::TLoadedForm& ToolbarPreviewGraph(TToolbarEditor& E)
		{
			return E.PreviewGraph_;
		}

		static Dcl::TComponentRef<Dcl::TTreeNode> ToolbarNode(TToolbarEditor& E, std::string_view Id)
		{
			for (const auto& N : E.Entries_)
				if (N.Id == Id)
					return N.Node;
			return {};
		}

		static bool ToolbarReady(TToolbarEditor& E)
		{
			return E.Ready_;
		}

		static void CloseToolbarEditors(TDesignerShell& S)
		{
			S.CloseToolbarEditors();
		}

		static void MenuEditorVisibility(TDesignerShell& S, int Show)
		{
			S.MenuEditorShow_ = Show;
		}

		static std::size_t MenuEditorCount(TDesignerShell& S)
		{
			return S.MenuEditors_.size();
		}

		static Dcl::TComponentRef<TMenuEditor> MenuEditor(TDesignerShell& S, std::string_view Id)
		{
			for (const auto& E : S.MenuEditors_)
				if (E->MenuRoot_ == Id)
					return Dcl::TComponentRef<TMenuEditor>(*E);
			return {};
		}

		static Dcl::TTreeView& MenuTree(TMenuEditor& E)
		{
			return *E.Tree_;
		}

		static Dcl::TToolBar& MenuToolbar(TMenuEditor& E)
		{
			return *E.Toolbar_;
		}

		static Dcl::TComponentRef<Dcl::TTreeNode> MenuNode(TMenuEditor& E, std::string_view Id)
		{
			for (const auto& N : E.Entries_)
				if (N.Id == Id)
					return N.Node;
			return {};
		}

		static bool MenuReady(TMenuEditor& E)
		{
			return E.Ready_;
		}

		static void CloseMenuEditors(TDesignerShell& S)
		{
			S.CloseMenuEditors();
		}

		static void ExecuteNew(TDesignerShell& S)
		{
			S.Perform(TDesignerShell::TCommand::New);
		}

		static void CancelQuestion(TDesignerShell& S)
		{
			S.CancelTransition();
		}

		static bool QuestionPending(TDesignerShell& S)
		{
			return S.QuestionPhase_ == TDesignerShell::TQuestionPhase::Pending;
		}

		static bool QuestionShowing(TDesignerShell& S)
		{
			return S.QuestionPhase_ == TDesignerShell::TQuestionPhase::Showing;
		}

		static void QuestionDecision(TDesignerShell& S, std::function<Dcl::TQuestionResult(const Dcl::TQuestionOptions&)> Decision)
		{
			S.QuestionDecision_ = std::move(Decision);
		}

		static void SavePathDecision(TDesignerShell& S, std::function<std::optional<std::filesystem::path>()> Decision)
		{
			S.SavePathDecision_ = std::move(Decision);
		}

		// Chooses the frame file of a Frames placement without the common open dialog, which tests never show.
		static void FramePathDecision(TDesignerShell& S, std::function<std::optional<std::filesystem::path>()> Decision)
		{
			S.FramePathDecision_ = std::move(Decision);
		}

		static std::uint64_t QuestionSerial(TDesignerShell& S)
		{
			return S.QuestionSerial_;
		}

		static std::uint64_t SessionSerial(TDesignerShell& S)
		{
			return S.SessionSerial_;
		}

		static bool QuestionQueued(TDesignerShell& S)
		{
			return S.QuestionQueued_;
		}

		static bool QuestionIdle(TDesignerShell& S)
		{
			return S.QuestionPhase_ == TDesignerShell::TQuestionPhase::Idle;
		}

		struct TInitialShellView
		{
			Dcl::TFormGeometry Form;
			Dcl::TControlGeometry Description;
			std::array<int, 2> GridDividers;
			std::string ToolboxFocus;
			Dcl::TListGroupCollection ToolboxPages;
		};

		static TInitialShellView InitialShellView(const TDesignerShell& S)
		{
			TInitialShellView View{};
			View.Form = std::get<Dcl::TFormGeometry>(S.GetGeometry());
			View.Description = S.DescriptionPane_->GetGeometry();
			View.GridDividers = { S.PropertiesGrid_->GetDivider(), S.EventsGrid_->GetDivider() };
			View.ToolboxFocus = S.Toolbox_->GetFocusedKey();
			View.ToolboxPages = S.Toolbox_->GetGroups();
			return View;
		}

		static void ResetForScenario(TDesignerShell& S, const TInitialShellView& Initial)
		{
			RequireNoDeferredPreparation(S);
			if (S.Busy_ || S.NativeAdornmentWork_)
				throw std::logic_error("Designer fixture is still working.");
			S.Attempt();
			S.ApplyGridSettings({ false, false, 8 });
			MSG Message{};
			while (PeekMessageW(&Message, S.GetHandle(), RestoreAdornmentMessage, RestoreAdornmentMessage, PM_REMOVE))
			{
				DispatchMessageW(&Message);
			}
			S.CancelTransition();
			S.FailPreview_ = false;
			S.PropertiesGrid_->CancelEdit();
			S.EventsGrid_->CancelEdit();
			InspectorPage(S, false);
			if (S.ProjectionMode_ != 0)
			{
				S.BrowserProjection_->SetSelectedIndex(0);
				S.ChangeProjection();
			}
			if (std::get<Dcl::TFormGeometry>(S.GetGeometry()) != Initial.Form)
				S.SetGeometry(Initial.Form);
			const bool DescriptionChanged = !S.DescriptionPane_->GetVisible() || S.DescriptionPane_->GetGeometry() != Initial.Description;
			if (DescriptionChanged || S.SaveDockLayout() != S.DefaultLayout_)
				S.ResetLayout();
			if (S.Canvas_->GetViewOrigin() != Dcl::TLogicalPoint{})
				S.ChangeViewOrigin({});
			S.ToolboxFilter_->SetText(L"");
			for (const auto& Page : Initial.ToolboxPages.GetValues())
				if (S.Toolbox_->GetGroupCollapsed(Page.Key) != Page.Collapsed)
					S.Toolbox_->SetGroupCollapsed(Page.Key, Page.Collapsed);
			if (S.Toolbox_->GetFocusedKey() != Initial.ToolboxFocus)
				S.Toolbox_->SetFocusedKey(Initial.ToolboxFocus);
			const std::array Grids{ S.PropertiesGrid_, S.EventsGrid_ };
			for (std::size_t I = 0; I < Grids.size(); ++I)
			{
				Grids[I]->Clear();
				Grids[I]->SetDivider(Initial.GridDividers[I]);
				Grids[I]->SetScrollOffset(0);
			}
			S.UpdateInspector(S.Display_);
			S.Session_->PrepareSavedMarker(S.Session_->GetSnapshot()).Publish();
			S.Execute(TDesignerShell::TCommand::New);
			Settle(S);
			S.DrainAdornment();
			if (!S.IsCommandReady() || !S.SavedPath_.empty() || S.Session_->GetUndoCount() ||
				S.Session_->GetSnapshot().GetDocument().GetData().Nodes.size() != 1)
			{
				std::fprintf(stderr,
					"DESIGNER_RESET ready=%d path=%d undo=%zu nodes=%zu layout_pending=%d native_layout_pending=%d layout_failed=%d restore_queued=%d restore_pending=%d busy=%d sizing=%d\n",
					S.IsCommandReady(), !S.SavedPath_.empty(), S.Session_->GetUndoCount(),
					S.Session_->GetSnapshot().GetDocument().GetData().Nodes.size(), S.LayoutPending_, S.GetLayoutPending(), S.LayoutFailed_,
					S.RestoreQueued_, S.RestorePending_, S.Busy_, S.Sizing_);
				throw std::logic_error("Designer fixture reset did not establish a fresh document.");
			}
		}
	};
}
