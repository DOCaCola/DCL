namespace Detail
{
	enum class TNativePublicationPurpose;
	struct TNativeFontDelivery;
	struct TNativeImageDelivery;
	template<class TState, class TRequest>
	class TNativeImageDeliveryToken;
	struct TPreparedPages;
	struct TPageCompletion;
	struct TNativeAccessibleSource;
	struct TPreparedTree;
	struct TPreparedTreeMembership;
	struct TTreeRemovalDelta;
	using TTreeExpansionChange = std::pair<TComponentRef<TTreeNode>, bool>;

	struct TTreeNavigationChange
	{
		TComponentRef<TTreeNode> Before, After;
		std::span<const TTreeExpansionChange> Expanded;
	};
	struct TPreparedList;
	struct TPreparedGridPreview;

	struct TProspectiveListImages
	{
		TComponentRef<TImageList> Source;
		std::size_t Count;
		std::function<std::shared_ptr<TImageProjection>(TDpi)> View;
	};
	struct TListAnchor;

	struct TCollectionAccess
	{
		static TNativeImageDelivery ObserveImageDelivery(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		template<class TState, class TRequest>
		static LRESULT ForwardImageDelivery(TNativeImageDeliveryToken<TState, TRequest>*, TWinControl&, HWND, UINT, WPARAM, LPARAM, bool,
			const std::shared_ptr<TState>&, const std::shared_ptr<TImageProjection>&, std::shared_ptr<TImageProjection>&, UINT, HIMAGELIST*, bool);
		static LRESULT ImageDefault(TWinControl&, HWND, UINT, WPARAM, LPARAM, bool, TNativeImageDelivery);
		static std::array<const void*, 4> ImageOwnership(const TTreeView&);
		static std::array<const void*, 4> ImageOwnership(const TListView&);
		static void InvalidateComboColors(TComboBox&);
		struct TGridDividerWrite;
		struct TGridTargetWrite;
		struct TGridSortWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareGridSort(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareGridTarget(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareGridDivider(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void PublishGridDivider(TPropertyGrid&, int) noexcept;
		static std::shared_ptr<TPreparedGridPreview> PrepareGridPreview(TPropertyGrid&);
		static void InstallGridPreview(const std::shared_ptr<TPreparedGridPreview>&) noexcept;
		DCL_API static bool HasActiveBatch(const TWinControl&);
		static bool RedrawSuspended(const TWinControl&);

		struct TListDispatch
		{
			DCL_API TListDispatch(TListView& Control, HWND Window, UINT Message);
			DCL_API ~TListDispatch() noexcept;
			DCL_API void Complete();
			TListDispatch(const TListDispatch&) = delete;
			TListDispatch& operator=(const TListDispatch&) = delete;

		private:
			std::shared_ptr<TListViewState> State_;
			std::shared_ptr<TWidgetState> Widget_;
			HWND Window_ = nullptr;
			std::uint64_t Generation_ = 0;
			bool Outer_ = false, Active_ = false, Entered_ = false;
		};

		struct TTreeViewport
		{
			RECT Client{};
			POINT Origin{};
			int Horizontal = 0, Vertical = 0;

			bool operator==(const TTreeViewport& Other) const
			{
				return Client.left == Other.Client.left && Client.top == Other.Client.top && Client.right == Other.Client.right &&
					Client.bottom == Other.Client.bottom && Origin.x == Other.Origin.x && Origin.y == Other.Origin.y &&
					Horizontal == Other.Horizontal && Vertical == Other.Vertical;
			}
		};

		static TTreeViewport CaptureTreeViewport(TTreeView&);
		static const TTreeViewport* ActiveTreeViewport(const TTreeView&);
		static void PublishTreeNavigation(TTreeView&, const TTreeNavigationChange&, const TTreeViewport*);

		struct TTreeDispatch
		{
			DCL_API TTreeDispatch(TTreeView& Control, HWND Window, UINT Message, WPARAM W);
			DCL_API ~TTreeDispatch() noexcept;
			DCL_API void Complete();
			TTreeDispatch(const TTreeDispatch&) = delete;
			TTreeDispatch& operator=(const TTreeDispatch&) = delete;

		private:
			friend struct TCollectionAccess;
			static thread_local TTreeDispatch* Current_;
			TTreeDispatch* Previous_ = nullptr;
			std::shared_ptr<TTreeState> State_;
			std::shared_ptr<TWidgetState> Widget_;
			HWND Window_ = nullptr;
			std::uint64_t Generation_ = 0;
			std::optional<TNativeAccessibleSource> ActivationSource_;
			std::optional<TTreeViewport> Viewport_;
			bool Outer_ = false, Active_ = false, Entered_ = false;
		};

		DCL_API static bool TreeMessage(TTreeView& Control, UINT M, WPARAM W, LPARAM L, LRESULT& Result);
		DCL_API static void Destroy(TWinControl& Control) noexcept;
		DCL_API static void ProjectList(TListView& Control, bool Rebuild = true);
		struct TListStamp;
		enum class TListProjection
		{
			Whole,
			Label,
			Columns,
			Content,
			Navigation,
			Groups,
			Images,
			Spacing,
			Recreate
		};
		DCL_API static std::shared_ptr<TPreparedList> PrepareList(TListView&);
		DCL_API static void FinishList(TListView&, TPreparedList&, std::span<const TProspectiveListImages> Images = {});
		DCL_API static void PublishList(TListView&, TPreparedList&) noexcept;
		DCL_API static void ProjectListNoThrow(
			TListView&, TNativePublicationPurpose, TListProjection, bool Rebuild = false, int LabelRow = -1) noexcept;
		DCL_API static void ApplyListData(TListView&, std::span<const TPropertyValue>);
		DCL_API static std::shared_ptr<TPreparedList> PrepareListData(TListView&, std::span<const TPropertyValue>);
		DCL_API static bool CurrentListPreparation(TListView&, const TPreparedList&);
		struct TListWrite;
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareListWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareListImageWrite(TComponent&, std::span<const TPropertyValue>, unsigned Slot);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareListSmallImages(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareListLargeImages(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::optional<TListAnchor> CaptureListAnchor(TListView&);
		DCL_API static void RestoreListAnchor(TListView&, std::optional<TListAnchor>);
		DCL_API static void BeginList(TListView&, bool Explicit = false);
		DCL_API static void EndList(TListView&);
		DCL_API static void SetListImages(TListView&, TComponentRef<TImageList>, unsigned Slot);
		static bool UsesOwnerData(const TListView&);
		static void ListDisplayInfo(TListView&, NMLVDISPINFOW&);
		static int FindVirtualItem(const TListView&, const NMLVFINDITEMW&);
		DCL_API static bool ListRawMutation(UINT);
		DCL_API static LRESULT CALLBACK ListHeaderProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		DCL_API static void ReleaseList(TListView& Control);
		DCL_API static void ArrangeList(TListView& Control);
		DCL_API static bool ListMessage(TListView& Control, UINT M, WPARAM W, LPARAM L, LRESULT& Result);
		DCL_API static bool ListNotify(TListView& Control, const NMHDR& Header, LRESULT& Result);
		DCL_API static void DisposeListImages(TImageList& Images);
		DCL_API static std::optional<std::vector<std::weak_ptr<TListViewState>>> ListImageClients(TImageList&);

		DCL_API static void Report(TWinControl& Control, std::exception_ptr Error) noexcept;
		DCL_API static void ReportDeferred(TWinControl&, std::exception_ptr) noexcept;
		DCL_API static void SheetCaption(TTabSheet& Page, const std::wstring& Value);
		DCL_API static void ProjectPages(TPageControl& Control, bool Initialize = false);
		static std::shared_ptr<TPreparedControlPresentation> PreparePagePresentation(TPageControl&);
		DCL_API static void ArrangePages(TPageControl& Control);
		DCL_API static void ProjectPageArrangement(TPageControl&);
		DCL_API static std::shared_ptr<TPreparedPages> PreparePages(TPageControl&, TComponentRef<TTabSheet>, TComponentRef<TTabSheet>,
			TTabSheet* Added = nullptr, TTabSheet* Removed = nullptr, TTabSheet* CaptionPage = nullptr, const std::wstring* Caption = nullptr,
			std::span<const TComponentRef<TTabSheet>> RemovedPages = {}, std::optional<std::vector<TComponentRef<TTabSheet>>> Order = {});
		DCL_API static void PublishPages(TPageControl&, TPreparedPages&) noexcept;
		DCL_API static void ProjectPagesNoThrow(TPageControl&) noexcept;
		struct TActivePageWrite;
		struct TSheetCaptionWrite;
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareActivePage(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareSheetCaption(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static bool CompletePageSwitch(TPageControl&, TComponentRef<TTabSheet>, bool, std::uint64_t, bool HeaderFocus = false,
			const TNativeAccessibleSource* InputSource = nullptr, TComponentRef<TTabSheet> Previous = {},
			std::span<const TComponentRef<TWinControl>> Retiring = {});
		static bool FinishPageCompletion(TPageCompletion);
		static bool FocusPageHeader(TPageControl&, TComponentRef<TTabSheet>, const TNativeAccessibleSource&);
		static void PublishSheetCaption(TTabSheet&, std::wstring&, TPageControl*, TPreparedPages*) noexcept;
		DCL_API static std::shared_ptr<TPreparedPages> PreparePageOrder(TWinControl&, std::span<TControl* const>);
		DCL_API static void PublishPageOrder(TWinControl&, const std::shared_ptr<TPreparedPages>&) noexcept;
		DCL_API static void ProjectPageOrder(TWinControl&, const std::shared_ptr<TPreparedPages>&) noexcept;
		DCL_API static void Size(TWinControl&);
		DCL_API static void LayoutIntrinsic(TWinControl&);
		DCL_API static bool IntrinsicLayoutActive(const TWinControl&);
		DCL_API static bool ClientDependentIntrinsic(const TWinControl&);
		DCL_API static void SwitchPage(TPageControl& Control, TComponentRef<TTabSheet> Page, bool User,
			std::optional<TComponentRef<TTabSheet>> Configuration = {}, bool HeaderFocus = false,
			const TNativeAccessibleSource* InputSource = nullptr);
		DCL_API static void RemovePage(TPageControl& Control);
		static void CompletePageRemoval(TPageControl&, const std::shared_ptr<TPreparedPages>&);
		DCL_API static bool PageNotify(TPageControl& Control, const NMHDR& Header, LRESULT& Result);
		DCL_API static bool InputActive(const TWinControl& Control);
		DCL_API static bool LocalKey(TForm& Form, MSG& Message);
		DCL_API static SIZE TabChrome(const TPageControl& Control);
		DCL_API static bool PageMessage(TPageControl& Control, UINT Message, WPARAM W, LPARAM L, LRESULT& Result);
		DCL_API static void ProjectCombo(TComboBox& Control);
		DCL_API static DWORD ComboCreateStyle(const TComboBox&);
		DCL_API static void ApplyComboData(TComboBox& Control, TComboBoxStyle Style, const TStringList& Items, std::optional<std::size_t> Index,
			std::wstring_view Caption, int DropHeight, int DropCount, TComboDropDownSizing Sizing, bool Populate);
		struct TComboWrite;
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareComboWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void PublishComboData(TComboBox&, TComboBoxStyle, const TStringList&, std::optional<std::size_t>, std::wstring&, std::wstring&, int,
			int, TComboDropDownSizing, bool, std::optional<std::vector<TAccessiblePartId>>&) noexcept;
		static std::optional<std::vector<TAccessiblePartId>> PrepareComboParts(TComboBox&, const TStringList&);
		static void ComboCurrentChanging(TComboBox&);
		static void PublishComboCurrent(TComboBox&, std::size_t, std::wstring, bool NativeClick, TTextSelection Selection = {});
		static bool CompleteComboCharacter(TComboBox&, wchar_t);
		static void SelectComboCurrent(TComboBox&, std::size_t, std::wstring_view Prefix);
		static void SelectComboInput(TComboBox&, std::optional<std::size_t>);
		static void ProjectComboData(TComboBox&, bool Content, bool ItemsChanged, bool DropChanged, bool CountChanged);
		static void ProjectComboCount(TComboBox&);
		DCL_API static void ComboCaption(TComboBox& Control, std::wstring_view Caption);
		DCL_API static void ComboPatch(TComboBox& Control, std::span<const TPropertyAssignment> Patch, bool Populate);
		DCL_API static void SelectCombo(TComboBox& Control);
		DCL_API static void ComboText(TComboBox& Control);
		DCL_API static void ComboCreated(TComboBox& Control);
		DCL_API static void ComboReleased(TComboBox& Control);
		DCL_API static void NotifyCombo(TComboBox& Control, UINT Code);
		DCL_API static void FitCombo(TComboBox& Control);
		DCL_API static void ApplyComboBounds(TComboBox& Control, TPixelBounds Bounds, std::optional<TTextSelection> Selection);
		DCL_API static bool PopupKey(TForm& Form, MSG& Message);
		DCL_API static bool NativePopupActive(const TForm& Form);
		DCL_API static LRESULT CALLBACK ComboEditProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		DCL_API static void Realized(TNativeSession& Session);
		DCL_API static void Created(TWinControl& Control);
		DCL_API static void Release(TWinControl& Control);
		DCL_API static bool TreeNotification(TTreeView&, const NMHDR&, LRESULT&);
		static bool NotificationSuppressed(const TWinControl&, const NMHDR&);
		DCL_API static bool ComboMessage(
			TComboBox& Control, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT& Result, TNativeFontDelivery FontDelivery);
		struct TTreeProjectionStamp;
		static bool CanExpand(TTreeView&, HTREEITEM, TComponentId);
		static bool ProjectTreeImages(const TTreeProjectionStamp&);
		enum class TTreeNodeWriteKind
		{
			Text,
			HasChildren,
			Expanded,
			Parent,
			Order,
			Image,
			SelectedImage
		};
		struct TTreeNodeWrite;
		struct TTreeSelectionWrite;
		struct TTreeImagesWrite;
		template<TTreeNodeWriteKind Kind>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTreeNodeWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTreeSelectionWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareTreeImagesWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void PublishTreeHasChildren(TTreeNode&, bool) noexcept;
		static void PublishTreeText(TTreeNode&, std::wstring&) noexcept;
		static void PublishTreeIndex(TTreeNode&, std::optional<std::size_t>, bool) noexcept;
		DCL_API static void ProjectTree(TTreeView& Tree);
		enum class TTreeProjection
		{
			Whole,
			Insert,
			Node,
			Navigation,
			Remove,
			Images
		};
		DCL_API static std::shared_ptr<TPreparedTree> PrepareTree(TTreeView&);
		DCL_API static void FinishTree(TTreeView&, TPreparedTree&);
		DCL_API static void PublishTree(TTreeView&, TPreparedTree&) noexcept;
		static std::shared_ptr<TPreparedTreeMembership> PrepareTreeAppend(TTreeView&, TTreeNode&);
		static std::shared_ptr<TPreparedTreeMembership> PrepareTreeRemoval(TTreeView&, std::span<const TComponentRef<TComponent>>);
		static void PublishTreeMembership(TTreeView&, TPreparedTreeMembership&) noexcept;
		DCL_API static void ProjectTreeNoThrow(TTreeView&, TNativePublicationPurpose, TTreeProjection, TComponentRef<TTreeNode> Node = {},
			const TTreeRemovalDelta* Removal = nullptr, const TTreeNavigationChange* Navigation = nullptr) noexcept;
		DCL_API static void ConfigureTreeParent(TTreeNode&, TComponentRef<TTreeNode>, std::optional<int> Order = {});
		DCL_API static void ConfigureTreeExpansion(TTreeNode&, bool);
		DCL_API static void ConfigureTreeSelection(TTreeView&, TComponentRef<TTreeNode>);
		DCL_API static void ConfigureTreeIndex(TTreeNode&, std::optional<std::size_t>, bool Selected);
		DCL_API static void ConfigureTreeImages(TTreeView&, TComponentRef<TImageList>);
		DCL_API static bool TreeRawMutation(UINT Message);
		DCL_API static void InsertNode(TTreeView& Tree, TTreeNode& Node);
		DCL_API static void UpdateNode(TTreeNode& Node);
		DCL_API static void DisposeTreeImages(TImageList& Images);
		DCL_API static std::optional<std::vector<std::weak_ptr<TTreeState>>> TreeImageClients(TImageList&);
		DCL_API static void ValidateNode(const TTreeView& Tree, const TTreeNode& Node);
		DCL_API static void ValidateImage(const TTreeState& State, std::optional<std::size_t> Index);
		DCL_API static void BeginTree(TTreeView& Tree);
		DCL_API static void EndTree(TTreeView& Tree);
	};
}
