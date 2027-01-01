#pragma once
#include <dcl/form_fragments.hpp>
// Private designer application implementation, shared with its native workflow tests.
#include <dcl/designer_editing.hpp>
#include <dcl/form_files.hpp>
#include <dcl/forms.hpp>
#include <dcl/windows_design.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include <dcl/windows_modern.hpp>
#include <dcl/windows_text_controls.hpp>
#include <dcl/windows_scrolling.hpp>
#include <array>
#include <set>
#include <functional>
#include <tuple>
#include "gesture_geometry.hpp"
#include "change_effects.hpp"
#include "../../src/forms/design_update.hpp"
#include "component_catalog.hpp"
#include "preview_projection.hpp"
#include "menu_editor.hpp"
#include "toolbar_editor.hpp"
#include "tree_editor.hpp"
#include "list_editor.hpp"
#include "package_manager.hpp"
#include "parent_picker.hpp"
#include "grid_spacing.hpp"
#include "window_messages.hpp"

namespace DclDesigner
{
	class TDesignerShell;
	class TDesignerActions;
	class TDesignerPropertyGrid;
	class TDesignerPane;
	class TDesignerList;
	class TDesignerSplitter;
	class TGridSpacingDialog;
	struct TDesignerTestAccess;

	class TCanvas final : public Dcl::TDesignSurface
	{
	public:
		TCanvas(Dcl::TConstructionKey Key, TDesignerShell& Shell);

		void Adorn(std::span<const Dcl::Detail::TDesignAdornmentCell> Cells, Dcl::TDesignAdornmentUpdate Update)
		{
			SetAdornment(Cells, Update);
		}

		void Grid(const Dcl::TDesignGrid& Grid)
		{
			SetGrid(Grid);
		}

		Dcl::TPreparedDesignGrid PrepareGridView(const Dcl::TDesignGrid& Grid)
		{
			return PrepareGrid(Grid);
		}

	protected:
		void DesignInput(const Dcl::TDesignInput& Input) override;
		HCURSOR GetDesignCursor() const override;
		bool CanSelectMenu(Dcl::TComponentRef<Dcl::TMenuItem> Item) override;

	private:
		friend class TDesignerShell;

		Dcl::TDesignMenuPreviewState CaptureMenu() const
		{
			return CaptureMenuPreview();
		}

		void RestoreMenu(const Dcl::TDesignMenuPreviewState& State)
		{
			RestoreMenuPreview(State);
		}

		Dcl::TComponentRef<TDesignerShell> Shell_;
	};

	class TDesignerShell final : public Dcl::TForm
	{
	public:
		explicit TDesignerShell(Dcl::TConstructionKey Key, const TDesignerHostOptions& Options = {});
		void InstallDeferredFailureHandler(Dcl::TApplication&);
		void Start(
			int ShowCommand = SW_SHOWNORMAL, bool ShowNative = true, HANDLE ProbeReady = nullptr, const std::filesystem::path& InitialDocument = {});

	private:
		friend class TMenuEditor;
		friend class TToolbarEditor;
		friend class TTreeItemsEditor;
		friend class TParentPicker;
		friend class TGridSpacingDialog;
		friend class TCanvas;
		friend class TDesignerActions;
		friend class TDesignerPropertyGrid;
		friend class TDesignerPane;
		friend class TDesignerList;
		friend class TDesignerBrowser;
		friend class TDesignerSplitter;
		friend struct TDesignerTestAccess;
		friend struct TPackageManagerTestAccess;
		enum class TCommand
		{
			RibbonEditor,
			AddRibbonGroup,
			InsertObject,
			NewFrame,
			NewModule,
			AddModule,
			OpenModule,
			RemoveModule,
			EditFrame,
			RevertFrame,
			New,
			Open,
			Save,
			SaveAs,
			Undo,
			Redo,
			Delete,
			Pointer,
			Retry,
			Close,
			Basis,
			Restore,
			StatusDetails,
			ToggleToolbox,
			ToggleComponents,
			ToggleInspector,
			ToggleTray,
			ToggleDescription,
			ResetLayout,
			BringFront,
			SendBack,
			Properties,
			Cut,
			Copy,
			Paste,
			AddAction,
			MoveUp,
			MoveDown,
			AddItem,
			AddSeparator,
			AddSubmenu,
			MenuEditor,
			ImageEditor,
			ToolbarEditor,
			AddCheck,
			AddCheckGroup,
			AddDropDown,
			OpenContextMenu,
			AddPage,
			InsertPage,
			DeletePage,
			MovePageLeft,
			MovePageRight,
			SetActivePage,
			TreeItems,
			ListColumns,
			ListItems,
			ListGroups,
			ListSpacing,
			FileFilters,
			Packages,
			MoveToParent,
			RevealSelection,
			SnapToGrid,
			ShowGrid,
			GridSpacing,
			AlignLefts,
			AlignCenters,
			AlignRights,
			AlignTops,
			AlignMiddles,
			AlignBottoms,
			SameWidth,
			SameHeight,
			SameSize,
			CenterHorizontally,
			CenterVertically,
			About,
			ColorLight,
			ColorDark,
			ColorSystem
		};
		static std::optional<Dcl::TColorMode> CommandColorMode(TCommand);
		enum class TQuestionPhase
		{
			Idle,
			Pending,
			Showing,
			Saving
		};
		enum class TTransition
		{
			None,
			Replace,
			Close
		};

		struct TPresentation
		{
			Dcl::TDocumentSnapshot Snapshot;
			std::vector<std::string> Ids;
			std::vector<std::wstring> Rows;
			std::optional<std::size_t> Selected;
			std::string SelectedId;
			std::vector<std::string> Targets = std::vector<std::string>(0);
			std::vector<Dcl::TPropertyGridRow> Properties = std::vector<Dcl::TPropertyGridRow>(0);
			std::vector<Dcl::TPropertyGridRow> Events = std::vector<Dcl::TPropertyGridRow>(0);
			std::shared_ptr<const Dcl::TMetadataRows> Metadata;
			Dcl::TFormDocumentPolicy Policy = Dcl::TFormDocumentPolicy::Strict;
			std::shared_ptr<const Dcl::TFormComponentSet> Provider;
		};

		struct TProjection
		{
			TPresentation Presentation;
			std::vector<Dcl::TLoadedForm> Modules;
			Dcl::TLoadedForm Graph;
			std::wstring Error;
			std::exception_ptr Failure;
			std::vector<TPreviewEntry> Entries = std::vector<TPreviewEntry>(0);
			std::optional<TDesignerPreviewPlan> Retained;
		};

		struct TSelectionMark
		{
			std::string Id;
			bool Primary = false;
			std::wstring Badge;
			TPixelRect Rectangle, Clip;
			Dcl::TComponentRef<Dcl::TControl> Control;
			TAdornmentShape Shape;
		};

		struct TScene
		{
			Dcl::TDocumentSnapshot Snapshot;
			std::string Id, ParentId;
			TGestureBounds Bounds;
			TPixelRect Rectangle, Viewport, Clip;
			std::optional<Dcl::Detail::TAdornmentView> AdornmentView;
			POINT Basis{}, ViewOrigin{};
			bool Root = false, Eligible = false, Fixed = false;
			Dcl::TAlign Align = Dcl::TAlign::None;
			Dcl::Detail::TMeasuredHeightKind HeightKind = Dcl::Detail::TMeasuredHeightKind::None;
			TGeometryAxes Axes;
			Dcl::TComponentRef<Dcl::TToolBarButton> ToolbarItem;
			TAdornmentShape Shape;
			std::vector<TSelectionMark> Marks;
			std::vector<Dcl::Detail::TDesignAdornmentCell> Cells;
			Dcl::TComponentRef<Dcl::TControl> Selected;
			Dcl::TComponentRef<Dcl::TWinControl> Parent, RootControl;
			Dcl::TComponentRef<TCanvas> Canvas;
			std::uint64_t NativeGeneration = 0, DocumentSerial = 0, SelectionSerial = 0;
			std::uint64_t ContentRevision = 0, SelectionRevision = 0, SessionSerial = 0;
			std::uint64_t LayoutRevision = 0, ParentRevision = 0;
		};

		struct TGeometryProposal
		{
			TScene Scene;
			TGrip Grip;
			TGestureBounds Bounds;
			Dcl::TPixelBounds Assigned;
			std::optional<Dcl::Detail::TLayoutResizeIntent> Resize;
		};

		struct TGeometryPlan
		{
			Dcl::TDocumentEdit Edit;
			std::vector<Dcl::TPixelBounds> Assigned;
		};

		struct TSelectionGeometryPlan
		{
			TGeometryPlan Geometry;
			std::vector<TGeometryProposal> Proposals;
			std::vector<std::string> Selection;
		};

		TGeometryProposal ProposeGeometry(const TScene&, TGrip, std::int64_t DX, std::int64_t DY, const TGeometryGrid&) const;
		TGeometryPlan PrepareGeometry(const Dcl::TDocumentEdit&, std::span<const TGeometryProposal>) const;
		bool GeometryFrameCurrent(const TScene&) const;
		void ResizeSelection(UINT Key);
		TSelectionGeometryPlan PrepareSelectionResize(UINT Key) const;

		TGeometryGrid GeometryGrid() const
		{
			return TGeometryGrid(SnapToGrid_, GridSpacing_);
		}

		bool SnapToGrid_ = true, ShowGrid_ = false;
		int GridSpacing_ = 8;
		std::shared_ptr<TDesignerGridSettingsStore> GridSettings_;
		void ApplyGridSettings(const TDesignerGridSettings&);
		// The window layout: the tools dock around the design surface. The default
		// layout is captured after docking the tools at startup.
		std::shared_ptr<TDesignerLayoutStore> LayoutSettings_;
		std::string DefaultLayout_;
		void DockDefaultLayout();
		void RestoreLayout();
		void ResetLayout();
		void HideModuleTray();
		void SaveLayout();
		void OrderTools();
		void OpenGridSpacing();
		void (*GridSpacingOpened_)(TGridSpacingDialog&) = nullptr;

		struct TGesture
		{
			Dcl::TDocumentEdit Draft;
			TScene Scene;
			POINT Anchor{};
			TGrip Grip = TGrip::None;
			std::uint64_t Serial = 0, Command = 0;
			TGeometryGrid Grid;
			bool Crossed = false;
		};

		struct TCommandScope
		{
			Dcl::TComponentRef<TDesignerShell> Shell;
			bool Owner;
			explicit TCommandScope(TDesignerShell&, bool Delivery = false);
			~TCommandScope() noexcept;
			TCommandScope(const TCommandScope&) = delete;
			TCommandScope& operator=(const TCommandScope&) = delete;
		};

		struct TWork
		{
			TCommandScope Completion;
			TDesignerShell& Shell;
			bool PreviousBusy;
			explicit TWork(TDesignerShell& Shell, bool Delivery = false);
			~TWork() noexcept;
			TWork(const TWork&) = delete;
			TWork& operator=(const TWork&) = delete;
		};

		void CompleteCommand() noexcept;

		struct TModalCommandScope
		{
			Dcl::TComponentRef<TDesignerShell> Shell;
			explicit TModalCommandScope(TDesignerShell& Value);
			~TModalCommandScope() noexcept;
			TModalCommandScope(const TModalCommandScope&) = delete;
			TModalCommandScope& operator=(const TModalCommandScope&) = delete;

		private:
			void Leave() noexcept;
		};

		void ProjectModalCommands(bool Entry);
		void Attempt();
		bool IsCommandReady() const;
		void SignalProbeReady() const noexcept;
		void CancelGesture();
		void DrainAdornment();
		void QueueAdornment();
		void RestoreAdornment();
		TScene PrepareScene() const;
		TScene PrepareScene(const TPresentation& Presentation) const;
		TScene PrepareMemberScene(const TPresentation& Presentation, std::string_view Id) const;
		bool ValidScene(const TScene& Scene) const;
		std::string HitVisual(POINT Point) const;
		void BeginGesture(POINT Point, TGrip Grip);
		void GesturePointer(const Dcl::TDesignInput& Input);
		void NudgeSelection(UINT Key, bool Large);
		void AdornmentFailure(std::wstring_view Message);
		static void Advance(std::uint64_t& Serial);

		struct TReplacement
		{
			std::unique_ptr<Dcl::TEditingSession> Session;
			TProjection Projection;
			std::filesystem::path Path;
		};

		struct TSaveJob
		{
			Dcl::TDocumentSnapshot Snapshot;
			Dcl::TPreparedSavedMarker Marker;
			std::filesystem::path Path;
			std::wstring Success;
			std::unique_ptr<TReplacement> ReplacementAfterSave;
			Dcl::TFormDocumentPolicy Policy;
		};

		void Execute(TCommand Command);
		void Perform(TCommand Command, const std::filesystem::path* DocumentPath = nullptr, std::string Module = {});
		void BuildCommands();
		Dcl::TPopupActionBar& CreateCommandPopup(std::string_view Name);
		void AddCommandItem(Dcl::TActionClients& Parent, TCommand Command);
		bool BeforeAction(Dcl::TActionId Id);
		void UpdateAction(Dcl::TAction& Action, TCommand Command);

		struct TCommandBinding
		{
			TDesignerCommandKey Key;
			TCommand Command;
			Dcl::TComponentRef<Dcl::TAction> Action;
			Dcl::TComponentRef<Dcl::TActionClientItem> MenuItem;
			Dcl::TComponentRef<Dcl::TToolBarButton> ToolItem;
			Dcl::TComponentRef<Dcl::TMenuItem> PopupItem;
		};

		struct TContextState
		{
			Dcl::TDocumentSnapshot Snapshot;
			const Dcl::TEditingSession* Session = nullptr;
			std::vector<std::string> Selection;
			std::uint64_t Generation = 0;
			std::vector<std::string> Ancestors;
			bool Valid = true;
		};

		std::shared_ptr<TContextState> Context_;
		Dcl::TComponentRef<Dcl::TPopupActionBar> ContextPopup_;
		std::vector<Dcl::TComponentRef<Dcl::TAction>> AncestorActions_;
		std::vector<std::tuple<std::size_t, bool, bool, bool, Dcl::TComponentRef<Dcl::TPopupActionBar>>> ContextMenus_;
		bool ConsumeContext_ = false;
		bool ContextCurrent() const;
		void InvalidateContext();
		void OpenContext(const Dcl::TDesignInput& Input, bool SelectionSource = false);
		void PrepareContextMenu(const std::shared_ptr<TContextState>& Context);
		bool OpenTreeContext(HWND, POINT);
		void SelectParent();
		bool CanMoveToParent() const;
		std::shared_ptr<TParentMovePlan> PrepareParentMove() const;
		Dcl::TDocumentEdit PrepareParentMoveTo(const TParentMovePlan&, std::string_view) const;
		bool ParentMoveCurrent(const TParentMovePlan&) const;
		void OpenParentPicker();
		int ParentPickerShow_ = SW_SHOWNORMAL;
		void (*ParentPickerOpened_)(TParentPicker&) = nullptr;
		void FocusProperties();
		// Shows the events grid or the properties grid of the inspector.
		void ShowInspectorPage(bool Events);
		// Orders both inspector grids by category or alphabetically.
		void SetInspectorSort(Dcl::TPropertySort Sort);
		void SyncInspectorToolbar();
		Dcl::TPropertyGrid& ActiveInspectorGrid() const;
		UINT ClipboardFormat_ = 0;
		bool ClipboardListening_ = false;
		Dcl::TDocumentSnapshot ClipboardSnapshot_;
		std::vector<std::string> ClipboardSelection_;
		std::shared_ptr<const Dcl::TFormFragment> ClipboardFragment_;
		std::string ClipboardRefusal_;
		bool CanCopy();
		void CopyOrCut(bool Cut);
		void PasteClipboard();
		using TOrders = std::vector<std::pair<std::string, std::vector<std::string>>>;
		TOrders PrepareOrder(bool Front) const;

		struct TFormatTarget
		{
			std::string Id;
			Dcl::TChildGeometry Geometry;
			Dcl::TLogicalBounds Bounds;
		};

		std::vector<TFormatTarget> FormatTargets() const;
		bool CanFormat(TCommand Command) const;
		void ApplyFormat(TCommand Command);
		bool CanDelete() const;
		std::pair<std::string, std::string> PageTarget() const;
		bool PageCommandAvailable(TCommand) const;
		void PerformPageCommand(TCommand);
		void RevealPages(std::string_view Id);
		void RestorePages();
		void DeleteComponents(std::span<const std::string_view>, std::string_view Selection = {}, std::string_view Label = "Delete components");
		std::vector<std::pair<std::string, std::string>> PreviewPages_ = std::vector<std::pair<std::string, std::string>>(0);
		std::string ActionOwner() const;
		std::string ContainingMenu(std::string_view Id) const;

		struct TImageEditorRequest
		{
			std::string Id;
			std::uint64_t Session;
			Dcl::TDocumentSnapshot Snapshot;
		};

		std::optional<TImageEditorRequest> ImageEditorRequest_;
		std::uint64_t ImageEditorSerial_ = 0;
		bool ImageEditorQueued_ = false, ImageEditorPreparing_ = false;
		Dcl::TPopupActionBar* OleEditorPopup_ = nullptr;
		Dcl::TPopupActionBar* ImageEditorPopup_ = nullptr;

		struct TImageEditCandidate
		{
			std::string Id;
			Dcl::TImageListEditValue Value;
		};

		void ApplyImageCandidates(Dcl::TDocumentEdit&, std::span<const TImageEditCandidate>) const;
		void QueueImageEditor(std::string_view);
		void ScheduleImageEditor();
		void ShowImageEditor(std::uint64_t);
		bool OpenEditorContext(HWND, POINT);
		Dcl::TPopupActionBar* TreeEditorPopup_ = nullptr;
		void OpenMenuEditor(std::string_view Id);
		std::string ResolveContextMenu(std::string_view Id) const;
		void OpenContextMenu(std::string_view Id);
		Dcl::TComponentRef<Dcl::TMenuItem> SelectedPopupItem(std::string_view Popup) const;
		void MenuEditorClosed(Dcl::TComponentId Id);
		std::string ContainingToolbar(std::string_view Id) const;
		void OpenToolbarEditor(std::string_view);
		std::string TreeTarget() const;
		void OpenTreeItems();
		std::string ListTarget() const;
		Dcl::TPropertyDialogResult OpenListEditor(Dcl::TListDataEditorKind, std::function<bool()> Current = {},
			std::function<Dcl::TPropertyAcceptResult(const Dcl::TListDataEditValue&)> Accept = {});
		Dcl::TComponentRef<Dcl::TListDataDialog> ActiveListEditor_;
		int ListEditorShow_ = SW_SHOWNORMAL;
		void (*ListEditorOpened_)(Dcl::TListDataDialog&) = nullptr;
		void (*ListRefusalOpened_)(Dcl::TForm&) = nullptr;
		Dcl::TComponentRef<TTreeItemsEditor> ActiveTreeEditor_;
		int TreeEditorShow_ = SW_SHOWNORMAL;
		void (*TreeEditorOpened_)(TTreeItemsEditor&) = nullptr;
		void (*TreeRefusalOpened_)(Dcl::TForm&) = nullptr;
		void ToolbarEditorClosed(Dcl::TComponentId);
		void CloseToolbarEditors();
		void SyncToolbarEditors();
		std::vector<Dcl::TComponentPtr<TToolbarEditor>> ToolbarEditors_ = std::vector<Dcl::TComponentPtr<TToolbarEditor>>(0);
		bool ClosingToolbarEditors_ = false;
		int ToolbarEditorShow_ = SW_SHOWNORMAL;
		void CloseMenuEditors();
		void SyncMenuEditors();
		void ActivateBrowserMenu();
		void ActivateTrayMenu();
		std::vector<Dcl::TComponentPtr<TMenuEditor>> MenuEditors_ = std::vector<Dcl::TComponentPtr<TMenuEditor>>(0);
		bool ClosingMenuEditors_ = false;
		int MenuEditorShow_ = SW_SHOWNORMAL;
		std::string AttachRibbonBar(Dcl::TDocumentEdit& Edit, const std::string& Ribbon, const std::string& Bar);
		std::string ActionClientOwner() const;
		std::string MenuOwner() const;
		std::string OrderedItemOwner() const;
		bool CanMoveOwnedItem(int Direction) const;
		bool BeforeMenuSelection(Dcl::TComponentRef<Dcl::TMenuItem> Item);
		void CanvasInput(const Dcl::TDesignInput& Input);
		bool IsModule() const;
		void AddModule();
		void SyncModuleMenu(Dcl::TActionClientItem& Submenu, TCommand Command);
		Dcl::TActionClientItem* OpenModules_ = nullptr;
		Dcl::TActionClientItem* RemoveModules_ = nullptr;
		bool TrayWasVisible_ = false;
		void BuildToolbox();
		void ToolboxSelect();
		void UpdateToolboxDetails(const TDesignerComponentEntry& Entry);
		void ToolboxActivate();
		// A toolbox row dragged past the drag threshold arms its class and tracks the
		// pointer with canvas capture; the release places the component.
		void ToolboxDrag();
		void ToolDragPointer(const Dcl::TDesignInput& Input);
		void TraySelect(bool Background = false);
		void TrayBackground();
		void SyncTray(const TPresentation& Presentation);
		void SetArmed(std::string_view Class);
		void CancelArmed();
		// The container that receives components of the given classes when the
		// target is the component Id.
		std::string PlacementContainer(std::string Id, std::span<const std::string> Classes) const;
		// The container that receives a component of the class dropped at a canvas
		// point, or empty outside the form. A moved component never drops into its
		// own subtree; there its current parent receives it.
		std::string DropContainer(POINT Point, std::string_view Class, std::string_view Moved = {}) const;
		// The grid-snapped content position, in 96 units, of a canvas point in a container.
		Dcl::TLogicalPoint DropPosition(const Dcl::TWinControl& Container, POINT Point) const;
		// The canvas point of a content position of a container.
		POINT ContentCanvasPoint(const Dcl::TWinControl& Container, Dcl::TLogicalPoint Position) const;

		// Where a component dropped at a client point of a container goes: the
		// insertion index of a flowing container or the preferred grid panel cell.
		struct TDropSlot
		{
			std::optional<std::size_t> Index;
			Dcl::TGridCell Cell;
		};

		static TDropSlot DropSlot(const Dcl::TWinControl& Container, Dcl::TPixelPoint Local);
		// Places the component in the preferred cell when the cell is free; otherwise
		// child adoption assigns the next free cell.
		static void ClaimGridCell(Dcl::TDocumentEdit& Edit, std::string_view Container, std::string_view Id, Dcl::TGridCell Cell);
		// The part of the canvas viewport where the content of a container shows.
		TPixelRect ContentClip(const Dcl::TWinControl& Container, TPixelRect Viewport) const;
		// Moves the scene's component into another container at the dragged corner.
		TGeometryPlan PrepareReparent(
			const TScene& Scene, const Dcl::TDocumentEdit& Base, std::string_view Target, POINT Corner, POINT Pointer) const;
		void InsertComponent(const TDesignerComponentEntry& Entry, std::string_view Container = {}, Dcl::TLogicalPoint Position = {});
		// Places a component dropped or clicked at a canvas point: a visual one in
		// the container under the point, a nonvisual one in the tray.
		void PlaceAt(const TDesignerComponentEntry& Entry, POINT Point);
		void UpdatePreviewState();
		void ListSelect();
		void SelectorSelect();
		void ChangeProjection();
		bool BrowserInput(const Dcl::TCustomInput& Input);
		void RevealSelection();
		bool RequestSelection(const std::string& Id);
		bool RequestSelection(std::span<const std::string_view> Ids, std::string_view BrowserCaret = {});
		void SyncBrowserMarks(const TPresentation& Presentation, const TScene* Scene = nullptr);
		void SyncSelection(const TPresentation& Presentation, bool Tray = true);
		void SyncBrowserLabels(const TPresentation& Presentation, const TShellEffectPlan& Effects);
		void SyncBrowser(const TPresentation& Presentation, bool SaveExpansion = true);
		void ClearBrowser() noexcept;
		void ClearSelector() noexcept;
		bool AcceptPendingProperty();
		bool HasPendingProperty() const;
		std::string FileDialogTarget() const;
		void OpenFileFilters();
		Dcl::TPropertyAcceptResult AcceptProperty(Dcl::TPropertyGrid& Grid, const Dcl::TPropertyGridEdit& Edit);
		void UpdateInspector(const TPresentation& Presentation, const TShellEffectPlan* Effects = nullptr);
		void DescribeProperty();
		void SetDescription(std::wstring_view Text);
		void BuildModelInspectorRows(TPresentation& Presentation) const;
		void DecoratePreviewPresentation(TPresentation& Presentation) const;
		void ObserveSession();
		static void ModelChanged(void* Receiver, const Dcl::TEditingChange& Change) noexcept;
		void FlushModelChanges();
		bool PublishChange(const Dcl::TDocumentChangeEnvelope&);
		void CompletePreviewRecovery();
		TShellEffectPlan PrepareEffects(const Dcl::TDocumentChangeEnvelope&, const TPresentation&) const;
		Dcl::TDocumentChangeBatch PendingChanges_;
		std::optional<std::uint64_t> FullRecoveryRevision_;
		TShellEffectPlan LastEffects_;
		void ShowModelError();
		template<class F>
		bool DeferredProjection(Dcl::TDeferredFailureSource, F&&) noexcept;
		void ReceiveDeferredFailure(std::exception_ptr, Dcl::TDeferredFailureSource) noexcept;
		void RecoverDeferredViews() noexcept;
		void RenderDeferredFailures();
		std::wstring DeferredFailureText() const;
		void RenderStatus();
		void RenderHotStatus();
		static bool DeferredRecoveryMessage(HWND, UINT) noexcept;

		struct TDeferredRecord
		{
			std::exception_ptr Error;
			std::uint64_t Repeats = 0, Session = 0, Question = 0, ImageEditor = 0;
			bool Pending = false, Active = false;
		};

		std::array<TDeferredRecord, 11> DeferredFailures_{};
		bool DeferredOutputDirty_ = false, SelectionStatusDirty_ = false, StatusDirty_ = false, HotStatusDirty_ = false, DescriptionDirty_ = false;
		bool RecoveringDeferred_ = false;
		enum class TDeferredPreparationSite
		{
			SelectionStatus,
			Question,
			ImageEditor,
			FailureOutput
		};

		struct TDeferredPreparation
		{
			TDeferredPreparationSite Site;
			void (*Hook)() noexcept;
		};

		std::optional<TDeferredPreparation> DeferredPreparation_;
		std::optional<TDeferredPreparationSite> DeferredPreparationConsumed_;
		unsigned DeferredPreparationConsumptions_ = 0;
		void PrepareDeferredSite(TDeferredPreparationSite Site) noexcept;
		bool QuestionRetryBlocked_ = false, ImageEditorRetryBlocked_ = false;
		void ProjectionFailure(std::exception_ptr) noexcept;
		TPresentation PrepareModelPresentation(Dcl::TEditingSession& Session) const;
		TPresentation PreparePresentation(Dcl::TEditingSession& Session) const;
		bool IsCurrentPresentation(const TPresentation& Presentation) const;
		bool HasActualPreview(std::string_view Id) const;
		bool HasAvailableImageSources(std::string_view Id) const;
		Dcl::TComponentRef<Dcl::TComponent> PreviewReference(std::string_view Id) const;
		TProjection PrepareProjection(Dcl::TEditingSession& Session, bool LoadGraph = true);
		std::unique_ptr<TReplacement> PrepareReplacement(const std::filesystem::path& Path = {}, std::string_view RootClass = "TForm");
		void Open();
		void FrameCommand(TCommand);
		void OpenDocument(const std::filesystem::path& Path);
		void SaveDocument(std::filesystem::path Path);
		void InstallReplacement();
		void Refresh();
		void Present(TProjection&& Projection, const TShellEffectPlan* Effects = nullptr);
		void Save(bool SaveAs);
		bool WriteSave();
		void RequestTransition(TTransition Transition, std::unique_ptr<TReplacement> Replacement = {});
		void FinishTransition();
		void CancelTransition(bool Retiring = false);
		void SetQuestionPhase(TQuestionPhase Phase, bool Retiring = false) noexcept;
		void ScheduleQuestion();
		void ShowQuestion(std::uint64_t Serial);
		bool QuestionCurrent(std::uint64_t Serial) const;
		void UpdateDocumentState();
		enum class TStatusKind
		{
			Information,
			Error
		};
		enum class TStatusSource
		{
			General,
			ComponentViews
		};

		struct TStatusContext
		{
			std::uint64_t Session, Content, Selection, Tool;
			bool operator==(const TStatusContext&) const = default;
		};

		struct TStatusNotice
		{
			std::wstring Text;
			TStatusContext Context;
			TStatusKind Kind;
		};

		struct TStatusPresentation
		{
			std::wstring Text;
			TStatusKind Kind = TStatusKind::Information;
		};

		TStatusContext StatusContext() const noexcept;
		TStatusPresentation ResolveStatus();
		bool StatusSourceUnavailable(Dcl::TDeferredFailureSource);
		void RefreshStatusSources();
		std::wstring SelectionGeometry() const;
		void MeasureStatusBarPanels(std::array<Dcl::TStatusBarPanel, 4>&);
		void Status(std::wstring_view Message, TStatusKind Kind = TStatusKind::Information, TStatusSource Source = TStatusSource::General);
		void CreateChrome();
		void CreateLayout();
		void DeclareShellOrder();
		void InitializeLayout();
		void MeasureLayout();
		void CoordinateLayout(const std::function<void()>& Change = {});
		void RequestLayoutRebind();
		void ChangeViewOrigin(Dcl::TLogicalPoint Origin);
		void SyncCanvasScroll();
		void ScrollCanvas(std::size_t Axis, int Position);
		void SettleLayout();
		void Resize(Dcl::TPixelSize ClientSize) override;
		void UpdateSelectionStatus();
		void ShowStatusDetails();
		void ShowAbout();
		void Expected(std::exception_ptr Error) noexcept;
		void CheckLive() const;
		static void CompleteNativeDispatch(const Dcl::TComponentRef<TDesignerShell>&, UINT);
		static LRESULT CALLBACK CloseHook(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		Dcl::TButton& Button(std::string_view Name, std::wstring_view Caption, Dcl::TWinControl& Parent, int Width, TCommand Command);
		Dcl::TLabel& Label(std::string_view Name, std::wstring_view Caption, Dcl::TWinControl& Parent, int Height = 22);
		std::shared_ptr<const Dcl::TFormComponentSet> FormComponents_;
		std::filesystem::path PackageSettingsPath_;
		void OpenPackageManager();
		void (*PackageManagerOpened_)(TPackageManager&) = nullptr;
		HINSTANCE ResourceModule_;
		TDesignerComponentCatalog ComponentCatalog_;
		const Dcl::TFormClassCatalog& Catalog_;
		std::unique_ptr<Dcl::TEditingSession> Session_;
		std::vector<Dcl::TLoadedForm> PreviewModules_;
		Dcl::TLoadedForm Preview_;
		Dcl::TDocumentSnapshot PreviewOriginal_;
		std::vector<TPreviewEntry> PreviewEntries_ = std::vector<TPreviewEntry>(0);
		TPresentation Display_;
		std::filesystem::path SavedPath_;
		std::wstring PreviewError_;
		std::wstring AdornmentError_;
		TScene Scene_;
		std::optional<TGesture> Gesture_;
		bool ToolDrag_ = false;
		std::uint64_t SessionSerial_ = 0, DocumentSerial_ = 0, SelectionSerial_ = 0, GestureSerial_ = 0, CommandSerial_ = 0;
		HANDLE ProbeReady_ = nullptr;
		bool ProbeStartupDispatched_ = false;
		bool LayoutPending_ = false, CoordinatingLayout_ = false, LayoutReady_ = false, Sizing_ = false, LayoutFailed_ = false;
		unsigned LayoutRestorations_ = 0;
		Dcl::TPanel *Body_ = nullptr, *Centre_ = nullptr, *Inspector_ = nullptr, *Viewport_ = nullptr;
		Dcl::TPanel *InspectorContent_ = nullptr, *DescriptionPane_ = nullptr;
		// The dockable tools in View menu order: toolbox, components, inspector, component tray.
		std::array<Dcl::TPanel*, 4> Tools_{};
		Dcl::TSplitter* DescriptionSplitter_ = nullptr;
		Dcl::TPanel* ToolboxDetails_ = nullptr;
		Dcl::TLabel *ToolboxName_ = nullptr, *ToolboxType_ = nullptr, *ToolboxKeywords_ = nullptr;
		Dcl::TLinkLabel* ToolboxTags_ = nullptr;
		Dcl::TSearchBox* ToolboxFilter_ = nullptr;
		std::array<Dcl::TScrollBar*, 2> CanvasScrollBars_{};
		// Initial view origin of the design form; the canvas scroll bars offset it.
		static constexpr Dcl::TLogicalPoint CanvasOrigin{ 16, 16 };
		std::wstring StatusMessage_;
		std::exception_ptr OperationError_;
		std::exception_ptr ProjectionError_;
		std::exception_ptr PreviewFailure_;
		std::optional<TStatusNotice> StatusNotice_;
		std::uint64_t StatusContentRevision_ = 0, StatusSelectionRevision_ = 0, ToolRevision_ = 0;
		TStatusKind StatusKind_ = TStatusKind::Information;
		TStatusSource StatusSource_ = TStatusSource::General;
		Dcl::TActionManager* MenuCommands_ = nullptr;
		Dcl::TActionMainMenuBar* MainMenuBar_ = nullptr;
		Dcl::TControlBar* ToolbarTray_ = nullptr;
		Dcl::TToolBar* Toolbar_ = nullptr;
		Dcl::TStatusBar* StatusBar_ = nullptr;
		Dcl::TImageList* CommandImages_ = nullptr;
		unsigned NativeAdornmentWork_ = 0;
		unsigned CommandCompletionDepth_ = 0;
		bool CompletingCommands_ = false;
		bool RestorePending_ = false, Completing_ = false, TabPending_ = false, TabPrevious_ = false;
		bool RestoreQueued_ = false;
		std::unique_ptr<TReplacement> Replacement_;
		std::optional<TSaveJob> SaveJob_;
		TQuestionPhase QuestionPhase_ = TQuestionPhase::Idle;
		std::uint64_t QuestionSerial_ = 0, QuestionSessionSerial_ = 0;
		Dcl::TDocumentSnapshot QuestionSnapshot_;
		bool QuestionQueued_ = false;
		std::function<Dcl::TQuestionResult(const Dcl::TQuestionOptions&)> QuestionDecision_;
		std::function<std::optional<std::filesystem::path>()> SavePathDecision_;
		std::function<std::optional<std::filesystem::path>()> FramePathDecision_;
		TTransition Transition_ = TTransition::None;
		bool Busy_ = false;
		bool FailPreview_ = false;
		Dcl::TComponentRef<TDesignerShell> Self_;
		TCanvas* Canvas_ = nullptr;

		struct TBrowserEntry
		{
			std::string Id = "";
			Dcl::TComponentRef<Dcl::TTreeNode> Node;
			std::array<bool, 2> Expanded{};
		};

		std::vector<TBrowserEntry> BrowserEntries_ = std::vector<TBrowserEntry>(0);
		std::string BrowserCaretId_, BrowserAnchorId_;
		Dcl::TEditingSession* BrowserSession_ = nullptr;
		bool BrowserStale_ = true, SelectorStale_ = true;
		std::vector<std::string> SelectorIds_ = std::vector<std::string>(0);
		std::wstring BrowserError_ = L"", SelectorError_ = L"";
		std::exception_ptr BrowserFailure_, SelectorFailure_;
		unsigned ProjectionMode_ = 0;
		Dcl::TImageList *ClassImages_ = nullptr, *TrayImages_ = nullptr;
		Dcl::TListView *Toolbox_ = nullptr, *Tray_ = nullptr;
		Dcl::TTextEdit* PreviewState_ = nullptr;
		enum class TPreviewStateMode
		{
			Normal,
			PreviewError,
			LayoutError
		};

		struct TPreviewStateLayout
		{
			TPreviewStateMode Mode = TPreviewStateMode::Normal;
			bool HelpVisible = false, CanvasVisible = true;
			bool operator==(const TPreviewStateLayout&) const = default;
		};

		TPreviewStateLayout PreviewStateLayout_;

		std::optional<std::set<std::string>> ToolboxCollapsedPages_;
		std::string ArmedClass_ = "";
		Dcl::TTreeView* Components_ = nullptr;
		Dcl::TComboBox *BrowserProjection_ = nullptr, *ComponentSelector_ = nullptr;
		// The inspector toolbar holds the sort order and the properties/events switch.
		Dcl::TToolBar* InspectorToolbar_ = nullptr;
		std::array<Dcl::TToolBarButton*, 4> InspectorTools_{};
		bool EventsShown_ = false;
		Dcl::TLabel* DescriptionLabel_ = nullptr;
		Dcl::TFileOpenDialog* OpenDialog_ = nullptr;
		Dcl::TFileSaveDialog* SaveDialog_ = nullptr;
		Dcl::TTaskDialog* MessageDialog_ = nullptr;
		Dcl::TPropertyGrid *PropertiesGrid_ = nullptr, *EventsGrid_ = nullptr;
		Dcl::TTextEdit* Description_ = nullptr;
		Dcl::TEditingSubscription ModelSubscription_;
		Dcl::TDocumentSnapshot InspectorSnapshot_;
		std::vector<std::string> InspectorTargets_ = std::vector<std::string>(0);
		bool ModelContentPending_ = false, ModelSelectionPending_ = false, InspectorCommit_ = false;
		std::exception_ptr ModelError_;
		std::vector<Dcl::TWinControl*> Actions_;
		std::vector<std::pair<TCommand, Dcl::TComponentRef<Dcl::TButton>>> ActionButtons_ =
			std::vector<std::pair<TCommand, Dcl::TComponentRef<Dcl::TButton>>>(0);
		std::vector<TCommandBinding> CommandBindings_ = std::vector<TCommandBinding>(0);
		Dcl::TActionList* CommandActions_ = nullptr;
		void (*ModalCommandUpdateHook_)(TDesignerShell&, bool) noexcept = nullptr;
		void (*InitialEditorProjectionHook_)(Dcl::TForm&) noexcept = nullptr;
		void (*ObserverAdornmentHook_)() = nullptr;
		unsigned ObserverAdornmentConsumptions_ = 0;
		std::size_t ModalCommandDepth_ = 0;
		Dcl::TActionId ExitActionId_ = 0;
	};
}
