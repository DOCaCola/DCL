namespace Detail
{
	void TCollectionAccess::Destroy(TWinControl& C) noexcept
	{
		C.Cleanup();
	}

	void TCollectionAccess::Report(TWinControl& C, std::exception_ptr Error) noexcept
	{
		C.Session_->Report(Error);
	}

	struct TTreeEntry
	{
		TComponentRef<TTreeNode> Node;
		HTREEITEM Handle = nullptr;
	};

	using TTreeEntries = std::unordered_map<TComponentId, TTreeEntry>;

	struct TTreeState
	{
		TComponentRef<TTreeView> Self;
		std::vector<TComponentRef<TTreeNode>> Roots;
		TTreeEntries Entries;
		TComponentRef<TTreeNode> Selected, Configured, Activated, Activation;
		std::shared_ptr<const std::vector<TTreeViewMark>> Marks;
		std::uint64_t Revision = 0;
		std::size_t ColoredNodes = 0;
		unsigned DispatchDepth = 0;
		std::optional<std::uint64_t> NavigationGeneration;
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageProjection> Lease;
		std::shared_ptr<TImageProjection> InstalledLease;
		int DefaultIndent = 0;
		unsigned Batch = 0;
		bool RedrawDisabled = false;
		std::exception_ptr ProjectionFailure;

		explicit TTreeState(TTreeView& Value)
			: Self(Value)
			, Roots(0)
			, Entries(0)
		{
		}
	};

	struct TPreparedTree
	{
		struct TNode
		{
			TComponentRef<TTreeNode> Node, Parent;
			int Order = 0;
			bool Expanded = false, ConfiguredExpanded = false;
			std::vector<TComponentRef<TTreeNode>> Children;
		};

		std::vector<TNode> Nodes;
		std::unordered_map<TComponentId, std::size_t> Index;
		std::vector<TComponentRef<TTreeNode>> Roots;
		TTreeEntries Entries;
		TComponentRef<TTreeNode> Selected, Configured, Activated, Activation;
		std::uint64_t Revision = 0;
		std::vector<TTreeExpansionChange> ExpandedChanges;
		TTreeNavigationChange Navigation;
	};

	std::array<const void*, 4> TCollectionAccess::ImageOwnership(const TTreeView& C)
	{
		const auto& S = *C.Tree_;
		return { S.Lease.get(), S.InstalledLease.get(), S.InstalledLease ? S.InstalledLease->Handle : nullptr, S.Lease ? S.Lease->Handle : nullptr };
	}

	struct TCollectionAccess::TTreeProjectionStamp
	{
		TComponentRef<TTreeView> Self;
		std::shared_ptr<TTreeState> State;
		std::shared_ptr<TWidgetState> Widget;
		HWND Window;
		std::uint64_t Generation, Revision, NativeGeneration;
		std::shared_ptr<TImageProjection> Lease;
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageState> ImageState;
		std::uint64_t ImageRevision;
		std::optional<TDpi> Dpi;

		explicit TTreeProjectionStamp(TTreeView& Tree)
			: Self(Tree)
			, State(Tree.Tree_)
			, Widget(Tree.Widget_)
			, Window(Tree.GetHandle())
			, Generation(Widget->Generation)
			, Revision(State->Revision)
			, NativeGeneration(Tree.NativeGeneration_)
			, Lease(State->Lease)
			, Images(State->Images)
			, ImageState(Images ? Images.Get()->State_ : nullptr)
			, ImageRevision(ImageState ? ImageState->Revision : 0)
			, Dpi(Tree.GetWindowDpi())
		{
		}

		bool NativeCurrent() const
		{
			return Self && Self.Get()->Tree_ == State && Self.Get()->GetHandle() == Window && Self.Get()->NativeGeneration_ == NativeGeneration;
		}

		bool Current() const
		{
			const auto* Tree = Self.Get();
			return Tree && Tree->Tree_ == State && Tree->Widget_ == Widget && Tree->GetHandle() == Window &&
				Tree->NativeGeneration_ == NativeGeneration && Tree->GetWindowDpi() == Dpi && Widget->Generation == Generation &&
				State->Revision == Revision && State->Lease == Lease && State->Images.GetIdentity() == Images.GetIdentity() &&
				(!ImageState || TImageAccess::Current(Images, ImageState, ImageRevision));
		}

		std::optional<LRESULT> Send(UINT Message, WPARAM W = 0, LPARAM L = 0) const
		{
			const bool Installing = Message == TVM_SETIMAGELIST && W == TVSIL_NORMAL;
			const auto Previous = Installing ? State->InstalledLease : std::shared_ptr<TImageProjection>{};
			std::optional<TTreeImageDelivery> Delivery;
			if (Installing)
			{
				if (TTreeImageDelivery::Pending(*Self.Get(), Window, NativeGeneration, State, W))
					return LRESULT{ 0 };
				Delivery.emplace(*Self.Get(), Window, NativeGeneration, State, Message, W, reinterpret_cast<HIMAGELIST>(L), Lease);
			}
			const auto Result = CallbackSendMessage(Window, Message, W, L);
			if (Installing && NativeCurrent())
			{
				const auto Actual = reinterpret_cast<HIMAGELIST>(CallbackSendMessage(Window, TVM_GETIMAGELIST, W, 0));
				if (!NativeCurrent())
					return {};
				if (Actual == (Lease ? Lease->Handle : nullptr))
					State->InstalledLease = Lease;
				else if (Actual == (Previous ? Previous->Handle : nullptr))
					State->InstalledLease = Previous;
				else if (Actual != (State->InstalledLease ? State->InstalledLease->Handle : nullptr))
					throw std::runtime_error("Native tree image owner differs.");
				if (Current() && Actual != reinterpret_cast<HIMAGELIST>(L))
					throw std::runtime_error("Native tree image binding differs.");
			}
			if (!Current())
				return {};
			return Result;
		}
	};

	struct TTreeAppendDelta
	{
		TCollectionAccess::TTreeProjectionStamp Basis;
		TComponentRef<TTreeNode> Node, Parent;
		int PreviousOrder = 0, Order = 0;
		bool Expanded = false, ConfiguredExpanded = false;
		std::vector<std::pair<TComponentRef<TTreeNode>, int>> Renumber;
		TTreeEntries::node_type Entry;

		TTreeAppendDelta(TTreeView& Tree, TTreeNode& Value)
			: Basis(Tree)
			, Node(Value)
			, Parent(Value.GetParentNode())
			, PreviousOrder(Value.GetNodeOrder())
			, Expanded(Value.GetExpanded())
			, ConfiguredExpanded(Value.GetConfiguredExpanded())
		{
		}
	};

	struct TTreeRemovalDelta
	{
		struct TSiblings
		{
			TComponentRef<TTreeNode> Parent;
			std::vector<TComponentRef<TTreeNode>> Children;
		};

		TCollectionAccess::TTreeProjectionStamp Basis;
		std::vector<TComponentRef<TTreeNode>> Detached;
		std::unordered_set<TComponentId> Identities;
		std::vector<TSiblings> Siblings;
		std::vector<HTREEITEM> Handles;
		bool ClearCaret = false;

		explicit TTreeRemovalDelta(TTreeView& Tree)
			: Basis(Tree)
		{
		}
	};

	struct TPreparedTreeMembership
	{
		std::variant<TTreeAppendDelta, TTreeRemovalDelta> Change;

		explicit TPreparedTreeMembership(TTreeAppendDelta&& Value)
			: Change(std::move(Value))
		{
		}

		explicit TPreparedTreeMembership(TTreeRemovalDelta&& Value)
			: Change(std::move(Value))
		{
		}
	};

	namespace
	{
		HTREEITEM TreeHandle(const TTreeState& State, TComponentId Id)
		{
			const auto At = State.Entries.find(Id);
			return At == State.Entries.end() ? nullptr : At->second.Handle;
		}

		TComponentRef<TTreeNode> TreeNode(const TTreeState& State, HTREEITEM Item, TComponentId Id)
		{
			const auto At = State.Entries.find(Id);
			return Item && At != State.Entries.end() && At->second.Handle == Item ? At->second.Node : TComponentRef<TTreeNode>{};
		}

		TComponentRef<TTreeNode> TreeNode(const TTreeState& State, HTREEITEM Handle)
		{
			if (!Handle || !State.Self)
				return {};
			const TCollectionAccess::TTreeProjectionStamp Stamp(*State.Self.Get());
			TVITEMW Item{};
			Item.hItem = Handle;
			Item.mask = TVIF_PARAM;
			const auto Result = Stamp.Send(TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
			if (!Result)
				return {};
			if (!*Result)
				throw std::runtime_error("Native tree navigation readback failed.");
			return TreeNode(State, Handle, static_cast<TComponentId>(Item.lParam));
		}

		std::vector<TTreeEntry> TreeEntriesInOrder(const TTreeState& State)
		{
			std::vector<TTreeEntry> Result;
			Result.reserve(State.Entries.size());
			const auto Append = [&](auto&& Self, TTreeNode& Node) -> void
			{
				Result.push_back(State.Entries.at(Node.GetIdentity()));
				for (std::size_t I = 0; I < Node.GetChildCount(); ++I)
					Self(Self, Node.GetChild(I));
			};
			for (const auto& Root : State.Roots)
				Append(Append, *Root.Get());
			return Result;
		}

		bool TreeDescendant(TTreeNode& Node, const TTreeNode& Ancestor)
		{
			for (auto* N = &Node; N; N = N->GetParentNode().Get())
				if (N == &Ancestor)
					return true;
			return false;
		}

		bool TreeItemDraw(const TTreeState& State, const TNativeColorEnvironment& Colors, NMTVCUSTOMDRAW& Draw, LRESULT& Result)
		{
			const auto Marks = State.Marks;
			if (!Marks && (!State.ColoredNodes || Colors.HighContrast))
				return false;
			if (Draw.nmcd.dwDrawStage == CDDS_PREPAINT)
			{
				Result = CDRF_NOTIFYITEMDRAW;
				return true;
			}
			const auto Ref = TreeNode(State, reinterpret_cast<HTREEITEM>(Draw.nmcd.dwItemSpec), static_cast<TComponentId>(Draw.nmcd.lItemlParam));
			if (!Ref || Draw.nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
				return false;
			// The native selection has its own focused and inactive theme colors.
			// Only the extra marked rows need a selection drawn here.
			if (Draw.nmcd.uItemState & CDIS_SELECTED)
				return false;
			if (Marks &&
				std::ranges::any_of(*Marks,
					[&](const auto& Mark)
					{
						return Mark.Node.Get() == Ref.Get();
					}))
			{
				Draw.clrText = ::Dcl::SystemColor(COLOR_HIGHLIGHTTEXT);
				Draw.clrTextBk = ::Dcl::SystemColor(COLOR_HIGHLIGHT);
			}
			else
			{
				const auto Color = Ref.Get()->GetTextColor();
				if (Colors.HighContrast || std::holds_alternative<TParentColor>(Color))
					return false;
				Draw.clrText = ResolveNativeColorToken(Color, Colors);
			}
			Result = CDRF_DODEFAULT;
			return true;
		}

		// The selection frame extends a pixel to the left of the label. The native
		// checkbox images occupy their entire slot, so reserve a trailing gutter in
		// every state (including the optional mixed, dimmed and exclusion states).
		void SpaceTreeCheckImages(HWND Window)
		{
			const auto Source = TreeView_GetImageList(Window, TVSIL_STATE);
			int Width{}, Height{};
			if (!Source || !ImageList_GetIconSize(Source, &Width, &Height))
				return;
			const int Gap = MulDiv(3, GetDpiForWindow(Window), 96);
			using TImages = std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)>;
			const int Count = ImageList_GetImageCount(Source);
			TImages Images(ImageList_Create(Width + Gap, Height, ILC_COLOR32 | ILC_MASK, Count, 1), ImageList_Destroy);
			if (!Images)
				NativeError("Create spaced tree check images");
			// Merge the original with a transparent pixel at the trailing edge. This
			// extends the canvas without scaling the system glyph or losing its mask.
			TImages Blank(ImageList_Create(1, 1, ILC_COLOR32 | ILC_MASK, 1, 1), ImageList_Destroy);
			const WORD Transparent = 0xffff;
			const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Pixel(
				CreateBitmap(1, 1, 1, 1, &Transparent), DeleteObject);
			if (!Blank || !Pixel || ImageList_Add(Blank.get(), Pixel.get(), Pixel.get()) < 0)
				NativeError("Create tree check gutter");
			for (int I = 0; I < Count; ++I)
			{
				TImages Merged(ImageList_Merge(Source, I, Blank.get(), 0, Width + Gap - 1, 0), ImageList_Destroy);
				if (!Merged)
					NativeError("Extend tree check image");
				const std::unique_ptr<std::remove_pointer_t<HICON>, decltype(&DestroyIcon)> Icon(
					ImageList_GetIcon(Merged.get(), 0, ILD_TRANSPARENT), DestroyIcon);
				if (!Icon || ImageList_AddIcon(Images.get(), Icon.get()) != I)
					NativeError("Append tree check image");
			}
			auto Old = TreeView_SetImageList(Window, Images.get(), TVSIL_STATE);
			Images.release();
			if (Old)
				ImageList_Destroy(Old);
		}

		constexpr TNodeCheckState ExtendedTreeChecks[]{ TNodeCheckState::Partial, TNodeCheckState::Dimmed, TNodeCheckState::Exclusion };

		int TreeStateIndex(TNodeCheckState State, TTreeCheckStyles Styles)
		{
			if (State <= TNodeCheckState::Checked)
				return static_cast<int>(State);
			int Index = 3;
			for (unsigned I = 0; I < std::size(ExtendedTreeChecks); ++I)
			{
				if (!(static_cast<unsigned>(Styles) & (1u << I)))
					continue;
				if (State == ExtendedTreeChecks[I])
					return Index;
				++Index;
			}
			throw std::invalid_argument("Tree check state requires its corresponding CheckStyles option.");
		}

		TNodeCheckState TreeStateFromMask(UINT Mask, TTreeCheckStyles Styles)
		{
			int Index = (Mask & TVIS_STATEIMAGEMASK) >> 12;
			if (Index <= 2)
				return static_cast<TNodeCheckState>(Index);
			for (unsigned I = 0; I < std::size(ExtendedTreeChecks); ++I)
			{
				if ((static_cast<unsigned>(Styles) & (1u << I)) && Index-- == 3)
					return ExtendedTreeChecks[I];
			}
			throw std::logic_error("Unknown tree state image index.");
		}

		void ProjectTreeCheck(const TTreeView& Tree, const TTreeNode& Node, TVITEMW& Item)
		{
			if (!Tree.GetCheckBoxes())
				return;
			Item.mask |= TVIF_STATE;
			Item.stateMask = TVIS_STATEIMAGEMASK;
			Item.state = INDEXTOSTATEIMAGEMASK(TreeStateIndex(Node.GetCheckState(), Tree.GetCheckStyles()));
		}

		LONG_PTR TreeBranchStyle(const TTreeView& Tree)
		{
			return (Tree.GetShowButtons() ? TVS_HASBUTTONS : 0) | (Tree.GetShowLines() ? TVS_HASLINES : 0) |
				(Tree.GetShowRoot() ? TVS_LINESATROOT : 0);
		}

		void TreeResult(bool Value, const char* Operation)
		{
			if (!Value)
				throw std::runtime_error(Operation);
		}
	}

	TCollectionAccess::TTreeViewport TCollectionAccess::CaptureTreeViewport(TTreeView& Tree)
	{
		const TTreeProjectionStamp Stamp(Tree);
		TTreeViewport View;
		TreeResult(GetClientRect(Stamp.Window, &View.Client) != FALSE && ClientToScreen(Stamp.Window, &View.Origin) != FALSE,
			"Native tree viewport read failed.");
		SCROLLINFO H{ sizeof(H), SIF_POS }, V{ sizeof(V), SIF_POS };
		const auto Style = GetWindowLongPtrW(Stamp.Window, GWL_STYLE);
		TreeResult((!(Style & WS_HSCROLL) || GetScrollInfo(Stamp.Window, SB_HORZ, &H)) &&
				(!(Style & WS_VSCROLL) || GetScrollInfo(Stamp.Window, SB_VERT, &V)),
			"Native tree viewport scroll read failed.");
		if (!Stamp.Current())
			throw std::logic_error("Native tree viewport read was superseded.");
		View.Horizontal = H.nPos;
		View.Vertical = V.nPos;
		return View;
	}

	void TCollectionAccess::PublishTreeNavigation(TTreeView& Tree, const TTreeNavigationChange& Change, const TTreeViewport* Before)
	{
		TAccessiblePublicationBatch Publication(Tree.GetContext());
		// A native selection notification may arrive while its originating dispatch is held for presentation.
		// Without a prior viewport, publish bounds for every exposed part along with the selection.
		if (!Before || !Change.Expanded.empty() || !(CaptureTreeViewport(Tree) == *Before))
		{
			TNativeAccessibilityAccess::PhysicalChanged(Tree, TAccessibleChangeKind::State);
			return;
		}
		TNativeAccessibilityAccess::SourceChanged(Tree, TAccessibleChangeKind::State);
		const auto Mark = [](TComponentRef<TTreeNode> Node)
		{
			if (Node)
				TAccessibilityAccess::Changed(*Node.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		};
		Mark(Change.Before);
		if (Change.After.GetIdentity() != Change.Before.GetIdentity())
			Mark(Change.After);
	}

	thread_local TCollectionAccess::TTreeDispatch* TCollectionAccess::TTreeDispatch::Current_ = nullptr;

	const TCollectionAccess::TTreeViewport* TCollectionAccess::ActiveTreeViewport(const TTreeView& Tree)
	{
		for (auto* Frame = TTreeDispatch::Current_; Frame; Frame = Frame->Previous_)
			if (Frame->Entered_ && Frame->Active_ && Frame->State_ == Tree.Tree_ && Frame->Viewport_)
				return &*Frame->Viewport_;
		return nullptr;
	}

	namespace
	{
		bool RequireTreeExpansion(const TCollectionAccess::TTreeProjectionStamp& Stamp, TTreeNode& Node, HTREEITEM Handle)
		{
			if (!Node.GetHasChildren())
				return true;
			const auto Expanded = Node.GetExpanded();
			TVITEMW Item{};
			Item.hItem = Handle;
			Item.mask = TVIF_STATE;
			Item.stateMask = TVIS_EXPANDED;
			const auto Result = Stamp.Send(TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
			if (!Result)
				return false;
			TreeResult(*Result != FALSE, "Native tree expansion readback failed.");
			TreeResult(((Item.state & TVIS_EXPANDED) != 0) == Expanded, "Native tree expansion differs.");
			return true;
		}

		struct TTreeBatch
		{
			TComponentRef<TTreeView> Tree;
			bool Active = true;

			explicit TTreeBatch(TTreeView& Value)
				: Tree(Value)
			{
				TCollectionAccess::BeginTree(Value);
			}

			void End()
			{
				Active = false;
				if (auto* Live = Tree.Get())
					TCollectionAccess::EndTree(*Live);
			}

			~TTreeBatch() noexcept
			{
				if (Active)
					if (auto* Live = Tree.Get())
						EndTreeUpdateNoThrow(*Live);
			}
		};
	}

	void TCollectionAccess::ValidateNode(const TTreeView& Tree, const TTreeNode& Node)
	{
		Tree.CheckRelationship(Node);
		if (Node.GetOwner() != &Tree || Node.Tree_.lock() != Tree.Tree_)
			throw std::invalid_argument("Tree node is outside this tree's collection.");
	}

	TAccessiblePartId TTreeAccessibilityAccess::Part(const TTreeNode& Node)
	{
		return Node.AccessiblePart_;
	}

	TComponentRef<TTreeNode> TTreeAccessibilityAccess::Node(const TTreeView& Tree, HTREEITEM Item)
	{
		return TreeNode(*Tree.Tree_, Item);
	}

	std::uint64_t TTreeAccessibilityAccess::Revision(const TTreeView& Tree)
	{
		return Tree.Tree_->Revision;
	}

	HTREEITEM TTreeAccessibilityAccess::Item(const TTreeNode& Node)
	{
		const auto State = Node.Tree_.lock();
		if (!State || !State->Self || Node.GetOwner() != State->Self.Get())
			throw std::out_of_range("The accessible tree node is unavailable.");
		return TreeHandle(*State, Node.GetIdentity());
	}

	template<class TCurrent>
	std::optional<TNativeAccessibleObservedReference> PrepareCurrentTreeReference(
		TTreeView& Tree, const TAccessibleReference& Reference, TNativeAccessiblePreparationPhase Phase, bool Listening, const TCurrent& Current)
	{
		if (!Current())
			return {};
		TNativeAccessibleObservedReference Observed;
		try
		{
			Observed = TNativeAccessibilityAccess::PrepareObservedReference(Tree, Reference, Listening, Phase);
		}
		catch (...)
		{
			if (!Current())
				return {};
			throw;
		}
		if (!Current())
			return {};
		return Observed;
	}

	void TTreeAccessibilityAccess::Activate(TTreeView& Tree, TComponentRef<TTreeNode> Node, const TNativeAccessibleSource* InputSource)
	{
		if (InputSource && !TNativeAccessibilityAccess::SourceCurrent(*InputSource))
			return;
		if (!Node)
			throw std::out_of_range("The accessible tree node is unavailable.");
		TCollectionAccess::ValidateNode(Tree, *Node.Get());
		const TCollectionAccess::TTreeProjectionStamp Stamp(Tree);
		const auto Source = InputSource ? *InputSource : TNativeAccessibilityAccess::CaptureSource(Tree);
		const auto Owner = TNativeAccessibilityAccess::CaptureOwner(*Node.Get(), Tree);
		const auto Current = [&]
		{
			return Stamp.Current() && Node && TNativeAccessibilityAccess::SourceCurrent(Source) && TNativeAccessibilityAccess::OwnerCurrent(Owner) &&
				TCollectionAccess::InputActive(Tree);
		};
		const auto Observed = PrepareCurrentTreeReference(Tree, { TComponentRef<TComponent>(*Node.Get()), 0 },
			TNativeAccessiblePreparationPhase::BeforeChange, UiaClientsAreListening() != FALSE, Current);
		if (!Observed)
			return;
		Tree.Tree_->Activated = Node;
		TNativeAccessibilityAccess::CompleteInvocation(*Observed);
		if (!Current())
			return;
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				Tree.OnActivate_.Invoke();
			});
	}

	void TCollectionAccess::ValidateImage(const TTreeState& State, std::optional<std::size_t> Index)
	{
		if (Index && (*Index > INT_MAX || (State.Images && *Index >= State.Images.Get()->GetCount())))
			throw std::out_of_range("Tree image index is outside the image list.");
	}

	void TCollectionAccess::BeginTree(TTreeView& Tree)
	{
		const auto S = Tree.Tree_;
		if (S->Batch == UINT_MAX)
			throw std::overflow_error("Tree update depth exhausted.");
		if (!S->Batch && Tree.Handle_)
		{
			TWidgetSuppression Suppress(Tree.Widget_);
			SendMessageW(Tree.Handle_, WM_SETREDRAW, FALSE, 0);
			S->RedrawDisabled = true;
		}
		++S->Batch;
	}

	void TCollectionAccess::EndTree(TTreeView& Tree)
	{
		const auto S = Tree.Tree_;
		if (!S->Batch)
			throw std::logic_error("Unmatched tree update end.");
		if (--S->Batch)
			return;
		auto Error = std::exchange(S->ProjectionFailure, {});
		try
		{
			if (S->RedrawDisabled)
			{
				S->RedrawDisabled = false;
				if (Tree.Handle_)
				{
					const TTreeProjectionStamp Stamp(Tree);
					TWidgetSuppression Suppress(Stamp.Widget);
					// WM_SETREDRAW changes WS_VISIBLE; retain the current managed visibility.
					if (Stamp.Send(WM_SETREDRAW, TRUE))
					{
						const bool Visible =
							Tree.GetMode() == TCreationMode::Design ? DesignProjectionVisible(Tree.GetClassIdentity(), Tree.Visible_) : Tree.Visible_;
						if (!Visible)
							ShowWindow(Stamp.Window, SW_HIDE);
						if (Stamp.Current() && !InvalidateRect(Stamp.Window, nullptr, FALSE))
							NativeError("Tree batch invalidation");
					}
				}
			}
		}
		catch (...)
		{
			if (!Error)
				Error = std::current_exception();
		}
		if (Error)
			std::rethrow_exception(Error);
	}

	void EndTreeUpdateNoThrow(TTreeView& Tree) noexcept
	{
		TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
		try
		{
			TCollectionAccess::EndTree(Tree);
		}
		catch (...)
		{
			TCollectionAccess::ReportDeferred(Tree, std::current_exception());
		}
	}

#include "tree_model.inc"

	void TCollectionAccess::InsertNode(TTreeView& Tree, TTreeNode& Node)
	{
		const TTreeProjectionStamp Stamp(Tree);
		if (!Stamp.Window)
			return;
		const auto& S = Stamp.State;
		const TComponentRef<TTreeNode> NodeRef(Node), Parent(Node.ParentNode_);
		const auto& Siblings = Parent ? Parent.Get()->Children_ : S->Roots;
		HTREEITEM After = TVI_FIRST;
		for (const auto& Ref : Siblings)
		{
			if (Ref.Get() == &Node)
				break;
			After = TreeHandle(*S, Ref.GetIdentity());
		}
		std::wstring Text(Node.Text_);
		TVINSERTSTRUCTW Item{};
		Item.hParent = Parent ? TreeHandle(*S, Parent.GetIdentity()) : TVI_ROOT;
		Item.hInsertAfter = After;
		Item.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
		Item.item.cChildren = Node.HasChildren_ ? 1 : I_CHILDRENAUTO;
		ProjectTreeCheck(Tree, Node, Item.item);
		Item.item.pszText = Text.data();
		Item.item.lParam = static_cast<LPARAM>(Node.GetIdentity());
		Item.item.iImage = S->Images && Node.Image_ ? static_cast<int>(*Node.Image_) : I_IMAGENONE;
		Item.item.iSelectedImage = S->Images && Node.SelectedImage_ ? static_cast<int>(*Node.SelectedImage_) : I_IMAGENONE;
		TWidgetSuppression Suppress(Stamp.Widget);
		try
		{
			WidgetFail(TWidgetFault::AddRow);
			const auto Result = Stamp.Send(TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&Item));
			if (!Result)
				return;
			const auto Handle = reinterpret_cast<HTREEITEM>(*Result);
			TreeResult(Handle != nullptr, "Native tree insertion failed.");
			S->Entries.at(NodeRef.GetIdentity()).Handle = Handle;
			if (Tree.GetCheckBoxes() && Node.GetCheckState() == TNodeCheckState::None)
			{
				// Insertion assigns the unchecked image to an empty state slot.
				TVITEMW State{};
				State.hItem = Handle;
				State.mask = TVIF_STATE;
				State.stateMask = TVIS_STATEIMAGEMASK;
				const auto Cleared = Stamp.Send(TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&State));
				if (!Cleared)
					return;
				TreeResult(*Cleared != FALSE, "Native tree state image could not be cleared.");
			}
			if (Node.GetExpanded() && !Stamp.Send(TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(Handle)))
				return;
			if (Parent && Parent.Get()->GetExpanded() &&
				!Stamp.Send(TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(TreeHandle(*S, Parent.GetIdentity()))))
				return;
			if (Parent)
				RequireTreeExpansion(Stamp, *Parent.Get(), TreeHandle(*S, Parent.GetIdentity()));
		}
		catch (...)
		{
			if (!Stamp.Current())
				return;
			throw;
		}
	}

	void TCollectionAccess::UpdateNode(TTreeNode& Node)
	{
		const auto S = Node.Tree_.lock();
		if (!S)
			return;
		auto* Tree = S->Self.Get();
		if (!Tree)
			return;
		const TTreeProjectionStamp Stamp(*Tree);
		if (!Stamp.Window)
			return;
		std::wstring Text(Node.Text_);
		TVITEMW Item{};
		Item.hItem = TreeHandle(*S, Node.GetIdentity());
		Item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
		Item.cChildren = Node.HasChildren_ ? 1 : I_CHILDRENAUTO;
		Item.pszText = Text.data();
		ProjectTreeCheck(*Tree, Node, Item);
		Item.iImage = S->Images && Node.Image_ ? static_cast<int>(*Node.Image_) : I_IMAGENONE;
		Item.iSelectedImage = S->Images && Node.SelectedImage_ ? static_cast<int>(*Node.SelectedImage_) : I_IMAGENONE;
		TWidgetSuppression Suppress(Stamp.Widget);
		try
		{
			WidgetFail(TWidgetFault::ApplyText);
			const auto Result = Stamp.Send(TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
			if (!Result)
				return;
			TreeResult(*Result != FALSE, "Native tree item update failed.");
		}
		catch (...)
		{
			if (!Stamp.Current())
				return;
			throw;
		}
	}

	void TCollectionAccess::ProjectTree(TTreeView& Tree)
	{
		const TTreeProjectionStamp Before(Tree);
		if (!Before.Window)
			return;
		auto Lease = Before.Images ? TImageAccess::Acquire(*Before.Images.Get(), *Tree.GetWindowDpi()) : nullptr;
		if (!Before.Current())
			return;
		Before.State->Lease = std::move(Lease);
		const TTreeProjectionStamp Stamp(Tree);
		const auto& S = Stamp.State;
		TTreeBatch Batch(Tree);
		if (!Stamp.Current())
			return;
		TWidgetSuppression Suppress(Stamp.Widget);
		try
		{
			TWidgetAccess::Purge(Stamp.Widget, Stamp.Window, Stamp.Generation);
			if (!Stamp.Current())
				return;
			const auto Reset = Stamp.Send(TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>(TVI_ROOT));
			if (!Reset)
				return;
			TreeResult(*Reset != FALSE, "Native tree reset failed.");
			for (auto& Entry : S->Entries)
				Entry.second.Handle = nullptr;
			const auto Insert = [&](auto&& Self, TTreeNode& Node) -> bool
			{
				const auto Children = Node.Children_;
				InsertNode(Tree, Node);
				if (!Stamp.Current())
					return false;
				for (const auto& Ref : Children)
					if (auto* Child = Ref.Get())
						if (!Self(Self, *Child))
							return false;
				if (Node.Expanded_ && !Stamp.Send(TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(TreeHandle(*S, Node.GetIdentity()))))
					return false;
				return true;
			};
			const auto Roots = S->Roots;
			for (const auto& Ref : Roots)
				if (auto* Node = Ref.Get())
					if (!Insert(Insert, *Node))
						return;
			if (!ProjectTreeImages(Stamp))
				return;
			const auto Selected = TreeHandle(*S, S->Selected.GetIdentity());
			if (!Stamp.Send(TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Selected)))
				return;
			const auto ActualSelection = Stamp.Send(TVM_GETNEXTITEM, TVGN_CARET);
			if (!ActualSelection)
				return;
			TreeResult(reinterpret_cast<HTREEITEM>(*ActualSelection) == Selected, "Native tree selection differs.");
			for (const auto& Entry : TreeEntriesInOrder(*S))
				if (!RequireTreeExpansion(Stamp, *Entry.Node.Get(), Entry.Handle))
					return;
			Batch.End();
		}
		catch (...)
		{
			if (!Stamp.Current())
				return;
			throw;
		}
	}

	void TCollectionAccess::DisposeTreeImages(TImageList& Images)
	{
		const auto Clients = TreeImageClients(Images);
		if (!Clients)
			return;
		for (const auto& Weak : *Clients)
			if (auto S = Weak.lock())
				if (auto* Tree = S->Self.Get(); Tree && S->Images.GetIdentity() == Images.GetIdentity())
					Tree->SetImages({});
	}

	std::optional<std::vector<std::weak_ptr<TTreeState>>> TCollectionAccess::TreeImageClients(TImageList& Images)
	{
		for (const auto& W : Images.State_->GetTrees())
			if (auto S = W.lock(); S && S->Self && S->Images.GetIdentity() == Images.GetIdentity())
				return Images.State_->GetTrees();
		return {};
	}

	TCollectionAccess::TTreeDispatch::TTreeDispatch(TTreeView& C, HWND Window, UINT Message, WPARAM W)
	{
		State_ = C.Tree_;
		Widget_ = C.Widget_;
		Window_ = Window;
		Generation_ = Widget_->InputMeaning;
		Outer_ = State_->DispatchDepth == 0;
		Active_ = C.Handle_ == Window && !C.Suppressed_ && C.IsApplicationReady() && !Widget_->Suppression &&
			!TFormAccess::PresentationDeliveryHeld(C, Message);
		if (Outer_ && Active_ && (Message == WM_LBUTTONDBLCLK || (Message == WM_KEYDOWN && W == VK_RETURN)) &&
			TNativeAccessibilityAccess::InputAllowed(C))
			ActivationSource_ = TNativeAccessibilityAccess::CaptureSource(C);
		if (Active_ &&
			(WidgetUserInput(Message) || Message == WM_SETFOCUS || Message == TVM_SELECTITEM || Message == TVM_EXPAND ||
				Message == TVM_ENSUREVISIBLE))
		{
			const auto View = CaptureTreeViewport(static_cast<TTreeView&>(C));
			Viewport_ = View;
			if (!Outer_)
				for (auto* Frame = Current_; Frame; Frame = Frame->Previous_)
					if (Frame->Entered_ && Frame->State_ == State_ && Frame->Outer_)
					{
						if (!Frame->Viewport_)
							Frame->Viewport_ = View;
						break;
					}
		}
		Previous_ = Current_;
		Current_ = this;
		++State_->DispatchDepth;
		Entered_ = true;
		if (Outer_)
		{
			State_->Activation = {};
			State_->NavigationGeneration.reset();
		}
		if (Active_ && !State_->NavigationGeneration &&
			((Message == TVM_SELECTITEM && W == TVGN_CARET) || (Message == TVM_EXPAND && (W == TVE_EXPAND || W == TVE_COLLAPSE || W == TVE_TOGGLE))))
			State_->NavigationGeneration = Generation_;
	}

	TCollectionAccess::TTreeDispatch::~TTreeDispatch() noexcept
	{
		if (Entered_)
			--State_->DispatchDepth;
		if (State_)
		{
			if (Current_ != this)
				std::terminate();
			Current_ = Previous_;
		}
	}

	void TCollectionAccess::TTreeDispatch::Complete()
	{
		if (!State_ || !Outer_ || !Active_)
			return;
		auto* C = State_->Self.Get();
		if (!C || C->GetHandle() != Window_ || Widget_->InputMeaning != State_->NavigationGeneration.value_or(Generation_) || Widget_->Suppression ||
			!InputActive(*C))
			return;
		TAccessiblePublicationBatch Publication(C->GetContext());
		const auto Node = State_->Activation;
		State_->Activation = {};
		std::vector<TTreeExpansionChange> Expanded;
		TTreeNavigationChange Navigation;
		Navigation.Before = State_->Selected;
		bool SelectionChanged = false;
		if (State_->NavigationGeneration)
		{
			const TTreeProjectionStamp Stamp(*C);
			const auto Session = C->Session_;
			const bool Caller = TCallbackFailureScope::HasCaller();
			bool Prepared = false;
			const auto Prepare = [&]
			{
				// Native getters can reenter the model, so iterate owned weak entries.
				const auto Entries = TreeEntriesInOrder(*State_);
				const auto Caret = Stamp.Send(TVM_GETNEXTITEM, TVGN_CARET);
				if (!Caret)
					return;
				const auto Selected = TreeNode(*State_, reinterpret_cast<HTREEITEM>(*Caret));
				TreeResult(!*Caret || Selected, "Native tree selection is outside the component collection.");
				for (const auto& Entry : Entries)
				{
					TVITEMW Item{};
					Item.hItem = Entry.Handle;
					Item.mask = TVIF_STATE | TVIF_PARAM;
					Item.stateMask = TVIS_EXPANDED;
					const auto Result = Stamp.Send(TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
					if (!Result)
						return;
					TreeResult(*Result != FALSE && static_cast<TComponentId>(Item.lParam) == Entry.Node.GetIdentity(),
						"Native tree navigation readback failed.");
					const bool Value = (Item.state & TVIS_EXPANDED) != 0;
					if (Entry.Node.Get()->GetHasChildren() && Entry.Node.Get()->Expanded_ != Value)
						Expanded.emplace_back(Entry.Node, Value);
				}
				Navigation.After = Selected;
				Navigation.Expanded = Expanded;
				SelectionChanged = Selected.GetIdentity() != State_->Selected.GetIdentity();
				if (SelectionChanged || !Expanded.empty())
				{
					TreeGeneration(*C, State_->Revision);
					State_->Selected = Selected;
					for (const auto& [Ref, Value] : Expanded)
						Ref.Get()->Expanded_ = Value;
					++State_->Revision;
				}
				Prepared = true;
			};
			TApplicationFailureScope Applications;
			try
			{
				TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
				Prepare();
			}
			catch (...)
			{
				if (const auto ApplicationError = TApplicationFailureScope::CurrentError())
					std::rethrow_exception(ApplicationError);
				const auto Error = std::current_exception();
				if (auto* Live = State_->Self.Get())
					TDeferredAccess::Retire(*Live, TDeferredFailureSource::ControlViews);
				if (Caller)
				{
					TProjectionFailureScope::Capture(TDeferredFailureSource::ControlViews);
					std::rethrow_exception(Error);
				}
				Session->ReportDeferred(Error, TDeferredFailureSource::ControlViews);
				return;
			}
			if (!Prepared)
				return;
		}
		const TTreeProjectionStamp Completed(*C);
		--State_->DispatchDepth;
		Entered_ = false;
		if (SelectionChanged || !Expanded.empty())
		{
			PublishTreeNavigation(*C, Navigation, Viewport_ ? &*Viewport_ : nullptr);
		}
		if (SelectionChanged)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					C->OnSelectionChange_.Invoke();
				});
		if (!Completed.Current() || !InputActive(*C))
			return;
		for (const auto& [Ref, Value] : Expanded)
		{
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					Ref.Get()->OnExpandedChange_.Invoke();
				});
			if (!Completed.Current() || !InputActive(*C))
				return;
		}
		if (Widget_->InputMeaning != Generation_ || !TControlInputAccess::CompleteClick(*C))
			return;
		if (!TControlInputAccess::CompleteDouble(*C))
			return;
		C = State_->Self.Get();
		if (!C || C->GetHandle() != Window_ || Widget_->InputMeaning != Generation_ || !Node || !ActivationSource_)
			return;
		TTreeAccessibilityAccess::Activate(*C, Node, &*ActivationSource_);
	}

	bool TCollectionAccess::CanExpand(TTreeView& Tree, HTREEITEM Item, TComponentId Id)
	{
		const TTreeProjectionStamp Before(Tree);
		const auto Node = TreeNode(*Before.State, Item, Id);
		if (!Node || !Node.Get()->GetHasChildren())
			return false;
		const auto Generation = Before.Widget->InputMeaning;
		TTreeExpansion Expansion{ Node };
		ApplicationCallback(
			[&]
			{
				Tree.OnExpanding_.Invoke(Expansion);
			});
		// Adding children changes the model revision. Only the original native item may finish this expansion.
		if (!Expansion.Allow || !Before.NativeCurrent() || !Node || TreeHandle(*Before.State, Id) != Item || !Node.Get()->GetHasChildren() ||
			!InputActive(Tree))
			return false;
		if (Before.State->NavigationGeneration == Generation)
			Before.State->NavigationGeneration = Before.Widget->InputMeaning;
		return true;
	}

	bool TCollectionAccess::TreeMessage(TTreeView& C, UINT M, WPARAM W, LPARAM L, LRESULT& R)
	{
		const auto S = C.Tree_;
		const auto Widget = C.Widget_;
		if (M == WM_DPICHANGED_AFTERPARENT)
		{
			const auto Window = C.Handle_;
			const auto Generation = Widget->Generation;
			R = DefSubclassProc(Window, M, W, L);
			TWidgetAccess::Require(Widget, Generation, Window);
			C.NativeBounds_ = *C.GetNativeBounds();
			return true;
		}
		if (M == WM_GETDLGCODE && W == VK_RETURN)
		{
			R = DefSubclassProc(C.GetHandle(), M, W, L) | DLGC_WANTMESSAGE;
			return true;
		}
		if (Widget->Suppression || !C.IsApplicationReady() || C.Suppressed_ || TFormAccess::PresentationDeliveryHeld(C, M))
			return false;
		// Once expanded, an explicit TVM_EXPAND can skip both native notifications.
		if (M == TVM_EXPAND && (W == TVE_EXPAND || W == TVE_TOGGLE) && C.OnExpanding_.GetBindingKind() != TEventBindingKind::Empty && InputActive(C))
		{
			TVITEMW Item{};
			Item.mask = TVIF_PARAM | TVIF_STATE;
			Item.hItem = reinterpret_cast<HTREEITEM>(L);
			Item.stateMask = TVIS_EXPANDED | TVIS_EXPANDEDONCE;
			const TTreeProjectionStamp Before(C);
			const auto Read = Before.Send(TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item));
			if (!Read || !*Read ||
				((Item.state & Item.stateMask) == TVIS_EXPANDEDONCE && !CanExpand(C, Item.hItem, static_cast<TComponentId>(Item.lParam))))
			{
				R = FALSE;
				return true;
			}
		}
		if (M == WM_KEYDOWN && W == VK_F2 && !C.ReadOnly_ && C.GetMode() == TCreationMode::Runtime)
		{
			if (const auto Node = C.GetSelectedNode())
			{
				C.BeginLabelEdit(*Node.Get());
				R = 0;
				return true;
			}
		}
		if (M == TVM_ENSUREVISIBLE)
		{
			const TTreeProjectionStamp Before(C);
			R = DefSubclassProc(Before.Window, M, W, L);
			if (Before.Current())
				TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::State);
			return true;
		}
		if (M == WM_SETFOCUS && C.GetMode() == TCreationMode::Runtime && GetFocus() == C.Handle_ && TNativeAccessibilityAccess::Ready(C) &&
			UiaClientsAreListening())
		{
			const TTreeProjectionStamp Before(C);
			const auto Caret = Before.Send(TVM_GETNEXTITEM, TVGN_CARET);
			if (!Caret)
			{
				R = 0;
				return true;
			}
			const auto Focused = TreeNode(*S, reinterpret_cast<HTREEITEM>(*Caret));
			TreeResult(!*Caret || Focused, "Native Tree focus is outside the component collection.");
			const auto Current = [&]
			{
				return Before.Current() && GetFocus() == Before.Window && (!Focused.GetIdentity() || Focused);
			};
			if (!PrepareCurrentTreeReference(C, { Focused ? TComponentRef<TComponent>(*Focused.Get()) : TComponentRef<TComponent>(C), 0 },
					TNativeAccessiblePreparationPhase::AfterChange, true, Current))
			{
				R = 0;
				return true;
			}
		}
		if (M == WM_KEYDOWN || M == WM_KEYUP || M == WM_SYSKEYDOWN || M == WM_SYSKEYUP || M == WM_CHAR || M == WM_LBUTTONDOWN)
		{
			const TTreeProjectionStamp Stamp(C);
			TCustomInput Value{ M == WM_LBUTTONDOWN           ? TCustomInputKind::PointerDown
					: M == WM_CHAR                            ? TCustomInputKind::Character
					: (M == WM_KEYDOWN || M == WM_SYSKEYDOWN) ? TCustomInputKind::KeyDown
															  : TCustomInputKind::KeyUp };
			Value.Key = static_cast<unsigned>(W);
			Value.Repeat = (L & (static_cast<LPARAM>(1) << 30)) != 0;
			Value.ClientPosition = { GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			if (M == WM_LBUTTONDOWN)
			{
				Value.Button = TPointerButton::Left;
				Value.Control = (W & MK_CONTROL) != 0;
				Value.Shift = (W & MK_SHIFT) != 0;
			}
			else
			{
				Value.Control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
				Value.Shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
			}
			Value.Alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
			const bool Handled = ::Dcl::Detail::ApplicationCallback(
				[&]
				{
					return C.Input(Value);
				});
			if (Handled || !Stamp.Current())
			{
				R = 0;
				return true;
			}
		}
		if ((M == WM_CHAR || M == WM_KEYUP) && W == VK_RETURN)
		{
			R = 0;
			return true;
		}
		if (M == WM_KEYDOWN && W == VK_RETURN)
		{
			if (!(L & (static_cast<LPARAM>(1) << 30)))
			{
				const auto Item = reinterpret_cast<HTREEITEM>(SendMessageW(C.GetHandle(), TVM_GETNEXTITEM, TVGN_CARET, 0));
				const auto Node = TreeNode(*S, Item);
				if (Node.GetIdentity() == S->Selected.GetIdentity())
					S->Activation = Node;
			}
			R = 0;
			return true;
		}
		if (M == WM_LBUTTONDBLCLK)
		{
			const auto Generation = Widget->Generation;
			const auto Window = C.GetHandle();
			TVHITTESTINFO Hit{};
			Hit.pt = { GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			const auto Item = reinterpret_cast<HTREEITEM>(SendMessageW(C.GetHandle(), TVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
			if (!S->Self || C.GetHandle() != Window || Widget->Generation != Generation)
			{
				R = 0;
				return true;
			}
			if (Hit.flags & (TVHT_ONITEMICON | TVHT_ONITEMLABEL))
				S->Activation = TreeNode(*S, Item);
		}
		return false;
	}

	void TCollectionAccess::Created(TWinControl& C)
	{
		if (C.Kind_ == TWinControl::TNativeKind::ListView)
			ProjectList(static_cast<TListView&>(C));
		if (C.Kind_ == TWinControl::TNativeKind::PageControl)
		{
			ProjectPages(static_cast<TPageControl&>(C), true);
		}
		if (C.Kind_ == TWinControl::TNativeKind::ComboBox)
			ComboCreated(static_cast<TComboBox&>(C));
		if (C.Kind_ == TWinControl::TNativeKind::TreeView)
		{
			auto& Tree = static_cast<TTreeView&>(C);
			{
				TWidgetSuppression Quiet(C.Widget_);
				Tree.ApplyTreeTheme(C.Session_->Colors.GetEnvironment().HighContrast);
				DWORD Extended = TVS_EX_DOUBLEBUFFER;
				if (Tree.CheckBoxes_)
				{
					const unsigned Styles = static_cast<unsigned>(Tree.CheckStyles_);
					if (!Styles)
						SetWindowLongPtrW(C.Handle_, GWL_STYLE, GetWindowLongPtrW(C.Handle_, GWL_STYLE) | TVS_CHECKBOXES);
					if (Styles & 1)
						Extended |= TVS_EX_PARTIALCHECKBOXES;
					if (Styles & 2)
						Extended |= TVS_EX_DIMMEDCHECKBOXES;
					if (Styles & 4)
						Extended |= TVS_EX_EXCLUSIONCHECKBOXES;
				}
				SendMessageW(C.Handle_, TVM_SETEXTENDEDSTYLE, Extended, Extended);
				if (Tree.CheckBoxes_)
					SpaceTreeCheckImages(C.Handle_);
			}
			Tree.Tree_->DefaultIndent = TreeView_GetIndent(C.Handle_);
			ProjectTree(Tree);
		}
	}

	void TCollectionAccess::Release(TWinControl& C)
	{
		if (C.Kind_ == TWinControl::TNativeKind::ListView)
			ReleaseList(static_cast<TListView&>(C));
		if (C.Kind_ == TWinControl::TNativeKind::ComboBox)
			ComboReleased(static_cast<TComboBox&>(C));
		if (C.Kind_ == TWinControl::TNativeKind::TreeView)
		{
			TWidgetSuppression Suppress(C.Widget_);
			const auto S = static_cast<TTreeView&>(C).Tree_;
			SendMessageW(C.Handle_, TVM_SETIMAGELIST, TVSIL_NORMAL, 0);
			// The native tree transfers ownership of its generated checkbox images to the caller.
			if (auto Images = TreeView_SetImageList(C.Handle_, nullptr, TVSIL_STATE))
				ImageList_Destroy(Images);
			S->InstalledLease.reset();
			for (auto& Entry : S->Entries)
				Entry.second.Handle = nullptr;
			S->RedrawDisabled = false;
			S->Activated = {};
			S->Activation = {};
		}
	}

	bool TCollectionAccess::ComboMessage(TComboBox& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& R, TNativeFontDelivery FontDelivery)
	{
		if (C.GetMode() == TCreationMode::Design)
		{
			const bool ContextSource = C.Design_ && (M == WM_RBUTTONUP || M == WM_NCRBUTTONUP || (Keyboard(M) && (W == VK_APPS || W == VK_F10)));
			if (!ContextSource &&
				(WidgetUserInput(M) || M == WM_CONTEXTMENU || M == CB_SHOWDROPDOWN || M == WM_GETDLGCODE || M == EM_REPLACESEL ||
					(M >= WM_CUT && M <= WM_UNDO) || (M >= WM_IME_STARTCOMPOSITION && M <= WM_IME_KEYLAST) || M == WM_COMMAND))
			{
				R = 0;
				return true;
			}
		}
		if (M == WM_COMMAND && L && reinterpret_cast<HWND>(L) == C.Widget_->Editor && HIWORD(W) == EN_MAXTEXT && !C.Widget_->Suppression)
		{
			const auto State = C.Widget_;
			const auto Before = TWidgetAccess::Status(*State);
			const auto Generation = State->Generation;
			State->Limited = true;
			State->OperationLimited = true;
			if (State->Composing)
				State->CompositionLimited = true;
			TWidgetAccess::Sample(C, true, Before != TWidgetAccess::Status(*State));
			if (State->Self && State->Generation == Generation && C.Handle_ == Window)
				R = DefSubclassProc(Window, M, W, L);
			else
				R = 0;
			return true;
		}
		if ((M == WM_DPICHANGED_AFTERPARENT || M == WM_SETFONT || M == WM_THEMECHANGED))
		{
			const auto State = C.Widget_;
			const auto Generation = State->Generation;
			const auto Bounds = *C.GetNativeBounds();
			const auto Selection =
				State->Editor && !C.Session_->RealizeDepth ? TWidgetAccess::NativeSelection(State, State->Editor) : State->Selection;
			const bool Previous = C.ApplyingBounds_;
			C.ApplyingBounds_ = true;

			struct TBoundsWork
			{
				bool& Flag;
				bool Previous;

				~TBoundsWork()
				{
					Flag = Previous;
				}
			} Work{ C.ApplyingBounds_, Previous };

			TWidgetSuppression Suppress(State);
			R = TNativeFontAccess::Default(C, Window, M, W, L, true, FontDelivery);
			TWidgetAccess::Require(State, Generation, Window);
			ApplyComboBounds(C, Bounds, Selection);
			return true;
		}
		return false;
	}

	bool TCollectionAccess::NotificationSuppressed(const TWinControl& Control, const NMHDR& Notice)
	{
		return Control.ControlId_ != Notice.idFrom || Control.Suppressed_ || Control.Widget_->Suppression;
	}

	bool TCollectionAccess::TreeNotification(TTreeView& Tree, const NMHDR& H, LRESULT& Result)
	{
		const auto L = reinterpret_cast<LPARAM>(&H);
		if (NotificationSuppressed(Tree, H))
			return true;
		if (H.code == NM_CUSTOMDRAW)
			return TreeItemDraw(*Tree.Tree_, Tree.Session_->Colors.GetEnvironment(), *reinterpret_cast<NMTVCUSTOMDRAW*>(L), Result);
		if (!InputActive(Tree) || !Tree.IsApplicationReady())
			return true;
		if (H.code == NM_CLICK)
		{
			// The tree consumes the release in its tracking loop. NM_CLICK has
			// no point of its own, so use the last message retrieved by that loop.
			const auto Position = GetMessagePos();
			POINT Point{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
			if (!ScreenToClient(Tree.Handle_, &Point))
				NativeError("Native tree release coordinates");
			TControlInputAccess::NativeClickNotification(Tree, TControlInputAccess::LeftReleaseAt({ Point.x, Point.y }));
			return true;
		}
		const auto S = Tree.Tree_;
		if (H.code == TVN_ITEMCHANGINGW || H.code == TVN_ITEMCHANGEDW)
		{
			const auto& N = *reinterpret_cast<const NMTVITEMCHANGE*>(L);
			if (!Tree.CheckBoxes_ || !((N.uStateOld ^ N.uStateNew) & TVIS_STATEIMAGEMASK))
				return true;
			const auto Node = TreeNode(*S, N.hItem, static_cast<TComponentId>(N.lParam));
			if (!Node)
				return true;
			const TTreeCheckChange Change{ Node, TreeStateFromMask(N.uStateOld, Tree.CheckStyles_),
				TreeStateFromMask(N.uStateNew, Tree.CheckStyles_) };
			if (H.code == TVN_ITEMCHANGINGW)
			{
				const TTreeProjectionStamp Before(Tree);
				bool Allow = true;
				ApplicationCallback(
					[&]
					{
						Tree.OnCheckStateChanging_.Invoke(Change, Allow);
					});
				Result = !Allow || !Before.Current();
			}
			else
			{
				Node.Get()->CheckState_ = Change.NewState;
				++S->Revision;
				ApplicationCallback(
					[&]
					{
						Tree.OnCheckStateChanged_.Invoke(Change);
					});
			}
			return true;
		}
		if (H.code == TVN_BEGINLABELEDITW || H.code == TVN_ENDLABELEDITW)
		{
			const bool Starting = H.code == TVN_BEGINLABELEDITW;
			Result = Starting ? TRUE : FALSE;
			const auto& Item = reinterpret_cast<const NMTVDISPINFOW*>(L)->item;
			if (Tree.GetMode() != TCreationMode::Runtime || Tree.ReadOnly_ || (!Starting && !Item.pszText))
				return true;
			const TTreeProjectionStamp Before(Tree);
			const auto Node = TreeNode(*S, Item.hItem);
			if (!Before.Current() || !Node)
				return true;
			if (Starting)
				Result = Tree.EditLabelEvent(Node, true, Node.Get()->GetText()) ? FALSE : TRUE;
			else
				Tree.EditLabelEvent(Node, false, Item.pszText);
			return true;
		}
		if (H.code == TVN_SELCHANGINGW || H.code == TVN_ITEMEXPANDINGW)
		{
			const auto& N = *reinterpret_cast<const NMTREEVIEWW*>(L);
			if (H.code == TVN_ITEMEXPANDINGW && (N.action & TVE_EXPAND) && Tree.OnExpanding_.GetBindingKind() != TEventBindingKind::Empty &&
				!CanExpand(Tree, N.itemNew.hItem, static_cast<TComponentId>(N.itemNew.lParam)))
			{
				Result = TRUE;
				return true;
			}
			if (!TNativeAccessibilityAccess::Ready(Tree) || !UiaClientsAreListening())
				return true;
			const TTreeProjectionStamp Before(Tree);
			const auto Prepare = [&](const TVITEMW& Item)
			{
				if (!Item.hItem)
					return true;
				const auto Node = TreeNode(*S, Item.hItem, static_cast<TComponentId>(Item.lParam));
				if (!Node || Node.Get()->GetOwner() != &Tree || static_cast<TComponentId>(Item.lParam) != Node.GetIdentity())
					return false;
				const auto Current = [&]
				{
					return Before.Current() && Node && InputActive(Tree);
				};
				return PrepareCurrentTreeReference(
					Tree, { TComponentRef<TComponent>(*Node.Get()), 0 }, TNativeAccessiblePreparationPhase::BeforeChange, true, Current)
					.has_value();
			};
			if (H.code == TVN_SELCHANGINGW && !Prepare(N.itemOld))
			{
				Result = TRUE;
				return true;
			}
			if (!Prepare(N.itemNew))
				Result = TRUE;
			return true;
		}
		if (S->NavigationGeneration && S->DispatchDepth && (H.code == TVN_SELCHANGEDW || H.code == TVN_ITEMEXPANDEDW))
			return true;
		TAccessiblePublicationBatch Publication(Tree.GetContext());
		if (H.code == TVN_SELCHANGEDW)
		{
			const auto& N = *reinterpret_cast<NMTREEVIEWW*>(L);
			if (reinterpret_cast<HTREEITEM>(SendMessageW(Tree.Handle_, TVM_GETNEXTITEM, TVGN_CARET, 0)) != N.itemNew.hItem)
				return true;
			const auto Ref = TreeNode(*S, N.itemNew.hItem, static_cast<TComponentId>(N.itemNew.lParam));
			auto* Node = Ref.Get();
			if (Node && (Node->GetOwner() != &Tree || Node->Tree_.lock() != S))
				return true;
			if (N.itemNew.hItem && (!Node || static_cast<TComponentId>(N.itemNew.lParam) != Node->GetIdentity()))
				return true;
			if (S->Selected.GetIdentity() != Ref.GetIdentity())
			{
				const auto* Viewport = ActiveTreeViewport(Tree);
				const TTreeNavigationChange Change{ S->Selected, Ref, {} };
				TreeGeneration(Tree, S->Revision);
				S->Selected = Ref;
				++S->Revision;
				PublishTreeNavigation(Tree, Change, Viewport);
				::Dcl::Detail::ApplicationCallback(
					[&]
					{
						Tree.OnSelectionChange_.Invoke();
					});
			}
		}
		else if (H.code == TVN_ITEMEXPANDEDW)
		{
			const auto& N = *reinterpret_cast<NMTREEVIEWW*>(L);
			const auto Ref = TreeNode(*S, N.itemNew.hItem, static_cast<TComponentId>(N.itemNew.lParam));
			if (auto* Node = Ref.Get();
				Node && Node->GetOwner() == &Tree && Node->Tree_.lock() == S && static_cast<TComponentId>(N.itemNew.lParam) == Node->GetIdentity())
			{
				TVITEMW Item{};
				Item.hItem = N.itemNew.hItem;
				Item.mask = TVIF_STATE;
				Item.stateMask = TVIS_EXPANDED;
				if (!SendMessageW(Tree.Handle_, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)))
					return true;
				const bool Expanded = (Item.state & TVIS_EXPANDED) != 0;
				if (Expanded != ((N.action & TVE_EXPAND) != 0))
					return true;
				if (Node->Expanded_ != Expanded)
				{
					const auto* Viewport = ActiveTreeViewport(Tree);
					const std::array<TTreeExpansionChange, 1> ExpandedChanges{ { { Ref, Expanded } } };
					const TTreeNavigationChange Change{ S->Selected, S->Selected, ExpandedChanges };
					TreeGeneration(Tree, S->Revision);
					Node->Expanded_ = Expanded;
					++S->Revision;
					PublishTreeNavigation(Tree, Change, Viewport);
					::Dcl::Detail::ApplicationCallback(
						[&]
						{
							Node->OnExpandedChange_.Invoke();
						});
				}
			}
		}
		return true;
	}
}

#include "tree_property_writes.inc"
#include "tree_components.inc"

bool TTreeView::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

LRESULT TTreeView::DispatchWindowMessage(Detail::TWindowMessage& Event)
{
	Detail::TCollectionAccess::TTreeDispatch Dispatch(*this, Event.Window, Event.Id, Event.WParam);
	const auto Result = TWinControl::DispatchWindowMessage(Event);
	Dispatch.Complete();
	return Result;
}

bool TTreeView::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TCollectionAccess::TreeMessage(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TTreeView::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& H = *reinterpret_cast<const NMHDR*>(LParam);
		Result = 0;
		return Detail::TCollectionAccess::TreeNotification(*this, H, Result);
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
