namespace Detail
{
	void TCollectionAccess::Size(TWinControl& C)
	{
		C.SizeNativeIntrinsic();
	}

	void TCollectionAccess::LayoutIntrinsic(TWinControl& C)
	{
		C.ProjectNativeIntrinsic();
	}

	bool TCollectionAccess::IntrinsicLayoutActive(const TWinControl& C)
	{
		return C.NativeIntrinsicLayoutActive();
	}

	bool TCollectionAccess::ClientDependentIntrinsic(const TWinControl& C)
	{
		return C.NativeIntrinsicClientDependent();
	}

	constexpr UINT LayoutMessage = WM_APP + 0x4D2;
	int RequiredNativeOuterHeight(const TWinControl&);

	struct TLayoutPlan
	{
		TComponentRef<TControl> Control;
		TPixelBounds Bounds;
		TControlGeometry Geometry;
		TPixelBounds Projected;
	};

	struct TLayoutWorkspace;

	struct THostedLayout
	{
		RECT Client;
		TDpi Dpi;
		TLayoutWorkspace& Work;
		std::vector<TControl*>& Children;
		std::vector<TLayoutPlan>& Plan;
		const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides;

		TControlGeometry GeometryOf(const TControl& Child) const
		{
			if (Overrides)
				if (const auto At = Overrides->find(&Child); At != Overrides->end())
					return At->second.Geometry;
			return Child.GetGeometry();
		}

		void Place(TControl& Child, TControlGeometry Geometry, TPixelBounds Bounds)
		{
			Plan.push_back({ TComponentRef<TControl>(Child), Bounds, Geometry, Bounds });
		}
	};

	struct TResizeReceipt
	{
		TComponentRef<TWinControl> Control, Parent;
		HWND Window, ParentWindow;
		std::uint64_t Generation, ParentGeneration;
	};

	using TResizeStorage = std::vector<TResizeReceipt>;
	TResizeBatchCounts ResizeBatchCounts{};
	TComponentRef<TWinControl> ZOrderTarget;
	void (*ZOrderHook)(bool) = nullptr;

	struct TLayoutWorkspace
	{
		std::vector<TControl*> Ordered = std::vector<TControl*>(0);
		std::vector<TLayoutPlan> Plan = std::vector<TLayoutPlan>(0);
		std::optional<TPreparedScrollLayout> Scroll;
		TLayoutStatus Assignment = TLayoutStatus::Ready;
		RECT Remaining{};
		bool MeasuringAnchors = false;
	};

	// Shared by siblings so each ancestor's design-size layout is measured once.
	struct TAnchorDesignLayout
	{
		TComponentRef<TWinControl> Window;
		std::optional<TLogicalSize> Size;
		std::shared_ptr<TAnchorDesignLayout> Parent;

		TAlign Align = TAlign::None;
		std::optional<TLogicalSize> Resolved;
		using TChildren = std::vector<std::pair<TComponentRef<TControl>, TLogicalSize>>;
		std::optional<TChildren> Children, AdjustedChildren;
	};

	// Siblings created in one pass share the parent's layout until its basis changes.
	struct TChildCreationLayout
	{
		std::uint64_t Revision = 0;
		RECT Client{};
		TLayoutWorkspace Work;
		TLayoutStatus Status = TLayoutStatus::Ready;
	};

	struct TLayoutWakeStamp
	{
		HWND Window;
		std::uint64_t Generation;
	};

	struct TDeferredPlacement
	{
		HWND Window = nullptr;
		TPixelBounds Bounds{};
		UINT Flags = 0;
	};

	struct TNativeControlState
	{
		std::vector<TWinControl*> TabList;
		std::uint64_t RadioTabGeneration = 0;
		bool ThemeDeferred = false;
		TPresentationChangeFlags DeferredAppearance = TPresentationChangeFlags::None;

		bool MoveTab(TWinControl& Control, std::int64_t Position) noexcept
		{
			const auto From = std::ranges::find(TabList, &Control);
			const auto To = TabList.begin() + std::clamp<std::int64_t>(Position, 0, TabList.size() - 1);
			if (To < From)
				std::rotate(To, From, From + 1);
			if (From < To)
				std::rotate(From, From + 1, To + 1);
			return From != To;
		}

		std::shared_ptr<TGraphicParentState> Graphics;
		std::shared_ptr<TScrollingState> Scrolling;
		std::shared_ptr<IAccPropServices> Annotations;
		unsigned AnnotatedProperties = 0;
		bool AnnotateSystemProxy = false;
		bool UseSystemMenuFont = false;
		bool CellEditor = false;
		std::shared_ptr<TNativeAccessibleWindowLifetime> AccessibilityWindow;
		std::shared_ptr<TNativeAccessiblePresentationSource> AccessibilitySource;
		std::optional<TNativeAccessibleSourceConfiguration> AccessibilitySourceConfiguration;
		std::uint64_t RecoveryTurn = 0, ResizeRecoveryTurn = 0;
		TComponentRef<TWinControl> Self;
		bool DisposedWindowDestroyed = false;
		std::uint64_t Revision = 1;
		unsigned Batch = 0;
		bool BatchSiblingMoves = false;
		std::optional<std::vector<TDeferredPlacement>> PendingMoves;
		bool Active = false, Pending = false, Queued = false, DesignLayout = false, ZOrderStale = false;
		bool AwaitingChange = false;
		std::optional<TLayoutWakeStamp> PostedWake;
		TLayoutStatus Status = TLayoutStatus::Ready;
		std::shared_ptr<TLayoutWorkspace> PreparedLayout;
		std::shared_ptr<TResizeStorage> PreparedSizes;
		SIZE LastClient{ -1, -1 };
		TBorderStyle ClientBorder = TBorderStyle::None;
		bool PaintsClient = false;
		bool PaintsNativeClient = false;
		enum class TEdge
		{
			Native,
			Themed,
			Edit
		} Edge = TEdge::Native;
		bool ChildrenAwaitShowing = false;
		TChildCreationLayout* CreatingChildren = nullptr;
		int MeasuredHeight = 0;
		bool ResizePending = false, SizingIntrinsic = false;
		std::uint64_t ResizeGeneration = 0;

		explicit TNativeControlState(TWinControl& Control)
			: Self(Control)
		{
		}
	};

	struct TLayoutAccess
	{
		inline static thread_local const TWinControl* MeasuringDocument = nullptr;

		class TDragLayout
		{
		public:
			explicit TDragLayout(TWinControl& Parent)
				: State_(Parent.NativeState_)
				, Previous_(std::exchange(State_->BatchSiblingMoves, true))
			{
			}

			~TDragLayout()
			{
				State_->BatchSiblingMoves = Previous_;
			}

		private:
			std::shared_ptr<TNativeControlState> State_;
			bool Previous_;
		};

		static void PositionSiblings(std::span<const TDeferredPlacement> Moves)
		{
			if (Moves.empty())
				return;
			auto Positions = BeginDeferWindowPos(static_cast<int>(Moves.size()));
			if (!Positions)
				NativeError("Begin sibling layout");
			for (const auto& Move : Moves)
			{
				const auto& B = Move.Bounds;
				Positions = DeferWindowPos(Positions, Move.Window, nullptr, B.Left, B.Top, B.Width, B.Height, Move.Flags);
				if (!Positions)
					NativeError("Defer sibling layout");
			}
			if (!CallbackNative(
					[&]
					{
						return EndDeferWindowPos(Positions);
					}))
				NativeError("Apply sibling layout");
		}

		static void PaintPending(HWND Parent)
		{
			if (IsWindowVisible(Parent) && !RedrawWindow(Parent, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN))
				NativeError("Paint pending layout damage");
		}

		enum class TWriteKind
		{
			Geometry,
			Align,
			Order,
			MinWidth,
			MinHeight,
			MaxWidth,
			MaxHeight,
			Anchors,
			Padding,
			Margins,
			AlignWithMargins
		};

		struct TMinimumProposal
		{
			const TControl* Control;
			TWriteKind Kind;
			int Value;
			TInsets Insets{};
		};
		struct TWriteGuard;
		struct TLayoutWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareWrite(TControl&, TWriteKind, std::span<const TPropertyValue>);

		static std::uint64_t PublishGeometry(TControl& C, const TControlGeometry& Value) noexcept
		{
			C.AnchorParentSize_.reset();
			C.AnchorDesignParent_.reset();
			C.Geometry_ = Value;
			return ++C.GeometryRevision_;
		}

		static std::optional<TDpi> ProjectionDpi(const TControl& C)
		{
			for (auto* Current = &C; Current; Current = Current->Parent_)
				if (const auto* Window = Current->WindowControl())
				{
					if (Window->Handle_)
						return Window->GetWindowDpi();
					if (Window == MeasuringDocument)
						return TDpi(96);
				}
			if (const auto* Window = C.WindowControl(); Window && Window->Design_)
				if (const auto* Surface = Window->Design_->Surface.Get())
					return Surface->GetWindowDpi();
			return {};
		}

		static TLogicalSize ConstrainedClient(const TControl& C, TLogicalSize Size)
		{
			if (C.MaxWidth_)
				Size.Width = std::min(Size.Width, C.MaxWidth_);
			if (C.MaxHeight_)
				Size.Height = std::min(Size.Height, C.MaxHeight_);
			return Size;
		}

		static TPixelBounds UnscrolledGeometry(const TControl& C, const TControlGeometry& Value, TDpi Dpi)
		{
			if (const auto* Child = std::get_if<TChildGeometry>(&Value))
			{
				auto Bounds =
					LogicalToPixels(TLogicalBounds{ Child->Position.X, Child->Position.Y, Child->Width.value_or(0), Child->Height.value_or(0) }, Dpi);
				if (!Child->Width)
					Bounds.Width = C.NativeBounds_.Width;
				if (!Child->Height)
				{
					const auto& Window = static_cast<const TWinControl&>(C);
					Bounds.Height = Window.NativeState_->MeasuredHeight;
				}
				return Bounds;
			}
			if (const auto* Form = std::get_if<TFormGeometry>(&Value))
			{
				const auto& Window = static_cast<const TForm&>(C);
				const auto Handle = Window.Handle_;
				const auto Style = Handle                        ? static_cast<DWORD>(GetWindowLongPtrW(Handle, GWL_STYLE))
					: Window.GetMode() == TCreationMode::Runtime ? TFormAccess::FrameStyle(Window)
																 : WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | (Window.Design_ ? WS_CHILD : 0);
				const auto Extended = Handle                     ? static_cast<DWORD>(GetWindowLongPtrW(Handle, GWL_EXSTYLE))
					: Window.GetMode() == TCreationMode::Runtime ? TFormAccess::FrameExStyle(Window)
																 : 0;
				const auto Client = ConstrainedClient(C, Form->ClientSize);
				const auto Size = FormOuterPixelSize(
					Client, Dpi, Style, Extended, Window.Design_ || !Handle ? static_cast<bool>(Window.GetMainMenu()) : GetMenu(Handle) != nullptr);
				TPixelBounds Bounds{ Form->DesktopPosition.X, Form->DesktopPosition.Y, Size.Width, Size.Height };
				if (Window.Design_)
					Bounds = Window.Design_->Projection.Bounds(Window, Bounds, Dpi);
				ValidatePixelBounds(Bounds);
				return Bounds;
			}
			return C.NativeBounds_;
		}

		static TPixelBounds ProjectGeometry(const TControl& C, const TControlGeometry& Value, TDpi Dpi)
		{
			// A viewport can own the native bounds of its content.
			if (auto* View = TChildViewport::Get(C.GetParent()); View && View->Manages(C))
				return C.NativeBounds_;
			return TScrollingAccess::ProjectChild(C, UnscrolledGeometry(C, Value, Dpi), Dpi);
		}

		static void PublishValue(TControl& C, TWriteKind Kind, std::int64_t Value, TInsets Insets = {}) noexcept
		{
			switch (Kind)
			{
				case TWriteKind::Anchors:
					C.Anchors_ = static_cast<TAnchors>(Value);
					C.AnchorParentSize_.reset();
					C.AnchorDesignParent_.reset();
					break;
				case TWriteKind::MaxWidth:
					C.MaxWidth_ = static_cast<int>(Value);
					if (Value)
						C.MinWidth_ = std::min(C.MinWidth_, C.MaxWidth_);
					break;
				case TWriteKind::MaxHeight:
					C.MaxHeight_ = static_cast<int>(Value);
					if (Value)
						C.MinHeight_ = std::min(C.MinHeight_, C.MaxHeight_);
					break;
				case TWriteKind::Align:
					C.AnchorParentSize_.reset();
					C.AnchorDesignParent_.reset();
					C.Align_ = static_cast<TAlign>(Value);
					break;
				case TWriteKind::Padding:
					C.Padding_ = Insets;
					break;
				case TWriteKind::Margins:
					C.Margins_ = Insets;
					break;
				case TWriteKind::AlignWithMargins:
					C.AlignWithMargins_ = Value != 0;
					break;
				case TWriteKind::Order:
					C.LayoutOrder_ = static_cast<int>(Value);
					break;
				case TWriteKind::MinWidth:
					C.MinWidth_ = static_cast<int>(Value);
					if (C.MaxWidth_)
						C.MaxWidth_ = std::max(C.MaxWidth_, C.MinWidth_);
					break;
				case TWriteKind::MinHeight:
					C.MinHeight_ = static_cast<int>(Value);
					if (C.MaxHeight_)
						C.MaxHeight_ = std::max(C.MaxHeight_, C.MinHeight_);
					break;
				case TWriteKind::Geometry:
					std::terminate();
			}
		}

		enum class TLayoutChange
		{
			Content,
			Geometry
		};

		static void SetGeometry(TControl&, const TControlGeometry&);

		static void CompleteGeometry(TControl& C, std::uint64_t Revision, TLayoutChange Change = TLayoutChange::Content)
		{
			if (C.DeferRestoreGeometry())
				return;
			if (C.Parent_ && (C.Align_ != TAlign::None || ManagesChildren(C.Parent_)))
			{
				if (C.GetMode() == TCreationMode::Runtime && !ManagesChildren(C.Parent_) && !C.Parent_->NativeState_->Scrolling)
				{
					// An aligned child's authored extent divides its parent's client area. Its
					// minimum, which is what ancestors measure, is independent of that extent.
					ProjectChange(C,
						[&]
						{
							Request(*C.Parent_, false, Change);
							Flush(C);
						});
				}
				else
					ChangePublished(C, Change);
				return;
			}
			const auto Dpi = ProjectionDpi(C);
			if (!Dpi)
			{
				Changed(C, Change);
				Flush(C);
				return;
			}
			ProjectChange(C,
				[&]
				{
					const bool WasReady = C.IsReady();
					const TComponentRef<TControl> Self(C);
					const auto Effective = EffectiveBounds(C, ProjectGeometry(C, C.Geometry_, *Dpi));
					C.ApplyNativePixelBounds(Effective);
					if (WasReady && !Self)
						throw std::logic_error("Control disposed during bounds update.");
					C.CheckMutable();
					if (C.GeometryRevision_ != Revision)
						return;
					if (IsMeasured(C))
						static_cast<TWinControl&>(C).NativeOwner_->VerifyBounds(static_cast<TWinControl&>(C), Effective);
					C.NativeBounds_ = EffectiveBounds(C, Effective);
					if (auto* Native = C.WindowControl();
						Native && std::holds_alternative<TFormGeometry>(C.Geometry_) && Native->Handle_ && C.GetMode() == TCreationMode::Runtime)
					{
						RECT Actual{};
						if (!GetWindowRect(Native->Handle_, &Actual))
							NativeError("Effective form bounds");
						C.NativeBounds_ = { Actual.left, Actual.top, Actual.right - Actual.left, Actual.bottom - Actual.top };
					}
					if (auto* View = TChildViewport::Get(C.GetParent()))
						View->GeometryChanged(C);
					Changed(C, Change);
					Flush(C);
				});
		}

		static bool IsMeasured(const TControl& C)
		{
			const auto* W = C.WindowControl();
			return W && W->NativeOwner_ && W->NativeOwner_->IsMeasured(*W);
		}

		static TMeasuredHeightKind HeightRule(const TControl& C)
		{
			if (C.ExactNativeHeight())
				return TMeasuredHeightKind::Exact;
			return IsMeasured(C) ? TMeasuredHeightKind::LowerBound : TMeasuredHeightKind::None;
		}

		static TPixelBounds EffectiveBounds(const TControl& C, TPixelBounds B)
		{
			if (const auto Size = C.MeasureAutomaticSize(B.Width))
			{
				B.Width = Size->Width;
				B.Height = Size->Height;
			}
			if (C.Parent_ && (C.MaxWidth_ || C.MaxHeight_ || C.MinWidth_ || C.MinHeight_))
			{
				if (const auto Dpi = ProjectionDpi(C))
				{
					const auto Min = LogicalToPixels(TLogicalSize{ C.MinWidth_, C.MinHeight_ }, *Dpi);
					const auto Max = LogicalToPixels(TLogicalSize{ C.MaxWidth_, C.MaxHeight_ }, *Dpi);
					B.Width = std::clamp(B.Width, Min.Width, C.MaxWidth_ ? Max.Width : INT_MAX);
					B.Height = std::clamp(B.Height, Min.Height, C.MaxHeight_ ? Max.Height : INT_MAX);
				}
			}
			const auto Kind = HeightRule(C);
			if (Kind == TMeasuredHeightKind::None)
				return B;
			const auto& W = static_cast<const TWinControl&>(C);
			if (Kind == TMeasuredHeightKind::LowerBound)
				B.Height = std::max(B.Height, RequiredNativeOuterHeight(W));
			else if (W.Handle_)
				B.Height = W.NativeState_->MeasuredHeight;
			return B;
		}

		static void MeasuredCombo(TComboBox& C, TPixelBounds Actual)
		{
			const bool ChangedHeight = C.NativeState_->MeasuredHeight != Actual.Height;
			C.NativeState_->MeasuredHeight = Actual.Height;
			C.NativeBounds_ = Actual;
			if (ChangedHeight)
			{
				RequestProjection(C, true);
				Flush(C);
			}
		}

		static std::uint64_t Revision(const TControl& C)
		{
			C.GetContext().CheckThread();
			if (const auto* Native = C.WindowControl())
				return TLayoutAccess::Revision(*Native);
			if (const auto* Parent = C.GetParent())
				return TLayoutAccess::Revision(*Parent);
			return 0;
		}

		static std::uint64_t Revision(const TWinControl& C)
		{
			return C.NativeState_->Revision;
		}

		static bool Ready(const TWinControl& C)
		{
			return C.GetMode() == TCreationMode::Runtime ? C.IsApplicationReady() : C.IsConstructionComplete() && !C.IsLoading();
		}

		using TResizeBatch = std::shared_ptr<const std::vector<TResizeReceipt>>;

		static std::shared_ptr<TResizeStorage> AllocateSizes(TWinControl& C, std::size_t Count)
		{
			if (C.Design_ && C.Design_->Building)
				++ResizeBatchCounts.BuildingAllocations;
			else if (C.GetMode() == TCreationMode::Design)
				++ResizeBatchCounts.PreparedAllocations;
			else
				++ResizeBatchCounts.RuntimeAllocations;
			auto Batch = std::make_shared<TResizeStorage>(0);
			Batch->reserve(Count);
			return Batch;
		}

		static std::shared_ptr<TResizeStorage> PrepareDesignSizes(TWinControl& C, TWinControl* Additional = nullptr)
		{
			std::size_t Count = 0;
			const auto Visit = [&](auto&& Recurse, TWinControl& W) -> void
			{
				++Count;
				for (auto* Child : W.Controls_)
					if (auto* Native = Child->WindowControl())
						Recurse(Recurse, *Native);
			};
			Visit(Visit, C);
			if (Additional)
				Visit(Visit, *Additional);
			return AllocateSizes(C, Count);
		}

		static void CarrySizes(TWinControl& C, const std::shared_ptr<TResizeStorage>& Batch)
		{
			C.NativeState_->PreparedSizes = Batch;
		}

		static TResizeReceipt Basis(TWinControl& C)
		{
			return { TComponentRef<TWinControl>(C), C.Parent_ ? TComponentRef<TWinControl>(*C.Parent_) : TComponentRef<TWinControl>{}, C.Handle_,
				C.Parent_ ? C.Parent_->Handle_ : nullptr, C.NativeGeneration_, C.Parent_ ? C.Parent_->NativeGeneration_ : 0 };
		}

		static bool Current(const TResizeReceipt& B)
		{
			auto* C = B.Control.Get();
			if (!C || !B.Window || C->Handle_ != B.Window || C->NativeGeneration_ != B.Generation || !Ready(*C))
				return false;
			if (!B.Parent.GetIdentity())
				return !C->Parent_;
			auto* Parent = B.Parent.Get();
			return Parent && C->Parent_ == Parent && Parent->Handle_ == B.ParentWindow && Parent->NativeGeneration_ == B.ParentGeneration;
		}

		static bool NeedsSize(TWinControl& C)
		{
			return C.Handle_ && Ready(C) && C.Suppressed_ == 1 &&
				(C.NativeState_->ResizePending || C.NativeState_->ResizeGeneration != C.NativeGeneration_);
		}

		static TResizeBatch PrepareSizes(TWinControl& Root)
		{
			if (Root.Suppressed_ != 1)
				return {};
			std::size_t Count = 0;
			const auto CountWork = [&](auto&& Visit, TWinControl& C) -> void
			{
				if (NeedsSize(C))
					++Count;
				for (auto* Child : C.Controls_)
					if (auto* W = Child->WindowControl())
						Visit(Visit, *W);
			};
			CountWork(CountWork, Root);
			if (!Count)
				return {};
			std::shared_ptr<TResizeStorage> Batch;
			if (Root.Design_ && Root.Design_->Building)
			{
				Batch = Root.NativeState_->PreparedSizes;
				if (!Batch || Batch->capacity() < Count)
					throw std::logic_error("Design resize receipts exceed prepared capacity.");
				Batch->clear();
				++ResizeBatchCounts.BuildingCaptures;
			}
			else
				Batch = AllocateSizes(Root, Count);
			const auto Capture = [&](auto&& Visit, TWinControl& C) -> void
			{
				if (NeedsSize(C))
					Batch->push_back(Basis(C));
				for (auto* Child : C.Controls_)
					if (auto* W = Child->WindowControl())
						Visit(Visit, *W);
			};
			Capture(Capture, Root);
			return Batch;
		}

		static bool DeliverSize(const TResizeReceipt& B, bool Completion)
		{
			if (!Current(B))
				return false;
			auto* C = B.Control.Get();
			if (C->Suppressed_ || TFormAccess::PresentationDeliveryHeld(*C))
				return false;
			if (C->NativeState_->SizingIntrinsic)
			{
				C->NativeState_->ResizePending = true;
				return true;
			}
			RECT Client{};
			if (!GetClientRect(B.Window, &Client))
				NativeError("Resize client rectangle");
			if (!Current(B))
				return false;
			const bool Minimized = IsIconic(B.Window) != FALSE;
			SIZE Size{ Minimized ? 0 : Client.right, Minimized ? 0 : Client.bottom };
			const auto State = C->NativeState_;
			const SIZE Previous = State->LastClient;
			const bool Changed =
				State->ResizePending || State->ResizeGeneration != B.Generation || State->LastClient.cx != Size.cx || State->LastClient.cy != Size.cy;
			if (Changed)
				State->ResizeRecoveryTurn = C->Session_->DeferredTurn;
			State->ResizePending = false;
			State->ResizeGeneration = B.Generation;
			State->LastClient = Size;
			try
			{
				if (Changed)
				{
					const bool ClientDependent = TCollectionAccess::ClientDependentIntrinsic(*C);
					State->SizingIntrinsic = ClientDependent;
					{
						struct TIntrinsic
						{
							std::shared_ptr<TNativeControlState> State;

							~TIntrinsic()
							{
								State->SizingIntrinsic = false;
							}
						} Guard{ State };

						TCollectionAccess::Size(*C);
					}
					if (!Current(B))
						return false;
					C = B.Control.Get();
					if (ClientDependent)
					{
						if (TCollectionAccess::IntrinsicLayoutActive(*C))
						{
							State->ResizePending = true;
							RequestProjection(*C);
							return true;
						}
						if (!GetClientRect(B.Window, &Client))
							NativeError("Final intrinsic resize client");
						Size = { Minimized ? 0 : Client.right, Minimized ? 0 : Client.bottom };
						State->LastClient = Size;
						State->ResizePending = false;
					}
				}
				if (Previous.cx >= 0 && !Minimized && (Previous.cx != Size.cx || Previous.cy != Size.cy))
					TNativeContentAccess::InvalidateResizedClient(*C, Previous, Size);
				if (Changed && C->GetMode() == TCreationMode::Runtime)
				{
					ApplicationCallback(
						[&]
						{
							C->Resize({ Size.cx, Size.cy });
						});
					if (Current(B) && (Previous.cx != Size.cx || Previous.cy != Size.cy) && State->LastClient.cx == Size.cx &&
						State->LastClient.cy == Size.cy)
						TControlInputAccess::Resized(*B.Control.Get());
					if (!Current(B))
						return false;
					C = B.Control.Get();
				}
			}
			catch (...)
			{
				State->ResizePending = true;
				throw;
			}
			// A scrollbar can resize the client during a captured move. Replan
			// the layout without retiring input or discarding the queued release.
			if (Changed && (!Completion || !State->Pending || !State->Queued))
				RequestProjection(*C);
			return Current(B);
		}

		static void CompleteSizes(const TResizeBatch& Batch, TNativeSession& Session)
		{
			if (!Batch)
				return;
			++Session.LayoutBatchDepth;

			struct TLayoutHold
			{
				TNativeSession& Session;

				~TLayoutHold()
				{
					--Session.LayoutBatchDepth;
				}
			} Hold{ Session };

			for (const auto& B : *Batch)
			{
				if (!Current(B))
					continue;
				auto* C = B.Control.Get();
				if (!C->Suppressed_ && !TFormAccess::PresentationDeliveryHeld(*C) &&
					(C->NativeState_->ResizePending || C->NativeState_->ResizeGeneration != B.Generation))
					DeliverSize(B, true);
			}
		}

		static int Checked(std::int64_t Value)
		{
			if (Value < 0 || Value > INT_MAX)
				throw std::overflow_error("Layout extent exhausted.");
			return static_cast<int>(Value);
		}

		// A Design projection shows every control whose visibility is an authoring
		// property, so parent layout places it as the projection presents it.
		static bool LayoutVisible(const TControl& C)
		{
			return C.GetMode() == TCreationMode::Design ? DesignProjectionVisible(C.GetClassIdentity(), C.Visible_)
														: C.Visible_ && C.IsPresentationVisible();
		}

		static bool ManagesChildren(const TWinControl* Parent)
		{
			return Parent && Parent->GetClassIdentity().GetTraits().Layout.ManagesChildren;
		}

		static bool Participates(const TControl& C)
		{
			if (ManagesChildren(C.Parent_))
				return LayoutVisible(C);
			return (C.GetMode() == TCreationMode::Runtime || C.GetClassIdentity().GetTraits().Layout.AlignMask != 0) && LayoutVisible(C) &&
				C.Align_ != TAlign::None;
		}

		static SIZE Insets(const TWinControl& C)
		{
			if (C.Handle_)
			{
				RECT Outer{}, Client{};
				if (!GetWindowRect(C.Handle_, &Outer) || !GetClientRect(C.Handle_, &Client))
					NativeError("Layout client insets");
				return { std::max(0L, Outer.right - Outer.left - Client.right), std::max(0L, Outer.bottom - Outer.top - Client.bottom) };
			}
			if (C.HasClientEdge())
			{
				const auto Dpi = ProjectionDpi(C);
				if (!Dpi)
					throw std::logic_error("Pixel insets require an actual window DPI.");
				RECT R{};
				const bool FrameLine = C.NativeState_->Scrolling && C.NativeState_->Scrolling->FrameLine;
				if (!AdjustWindowRectExForDpi(&R, WS_CHILD | (FrameLine ? WS_BORDER : 0), FALSE, FrameLine ? 0 : WS_EX_CLIENTEDGE, Dpi->Value))
					NativeError("Layout initial insets");
				return { R.right - R.left, R.bottom - R.top };
			}
			return {};
		}

		static TLayoutMinimum OuterMinimumMeasure(const TControl& C, const TMinimumProposal* Proposal = nullptr)
		{
			const auto Dpi = ProjectionDpi(C);
			if (!Dpi)
				throw std::logic_error("Pixel minima require an actual window DPI.");
			const auto Width = Proposal && Proposal->Control == &C && Proposal->Kind == TWriteKind::MinWidth ? Proposal->Value : C.MinWidth_;
			const auto Height = Proposal && Proposal->Control == &C && Proposal->Kind == TWriteKind::MinHeight ? Proposal->Value : C.MinHeight_;
			TLayoutMinimum Result{ TLayoutMeasure::Logical(Width, *Dpi), TLayoutMeasure::Logical(Height, *Dpi) };
			if (const auto* W = C.WindowControl())
			{
				const auto Client = ViewportContentMinimum(*W, Proposal);
				const auto Frame = Insets(*W);
				Result.Width = Result.Width.Max(TLayoutMeasure::Pixels(Checked(static_cast<std::int64_t>(Client.cx) + Frame.cx)));
				if (HeightRule(*W) == TMeasuredHeightKind::Exact)
					Result.Height = TLayoutMeasure::Pixels(W->NativeState_->MeasuredHeight);
				else
				{
					auto RequiredHeight = Checked(static_cast<std::int64_t>(Client.cy) + Frame.cy);
					if (HeightRule(*W) == TMeasuredHeightKind::LowerBound)
						RequiredHeight = std::max(RequiredHeight, RequiredNativeOuterHeight(*W));
					Result.Height = Result.Height.Max(TLayoutMeasure::Pixels(RequiredHeight));
				}
			}
			return Result;
		}

		static SIZE OuterMinimum(const TControl& C)
		{
			const auto Required = OuterMinimumMeasure(C);
			return { Required.Width.Pixels(), Required.Height.Pixels() };
		}

		struct TPixelInsets
		{
			int Left, Top, Right, Bottom;

			int Width() const
			{
				return Checked(static_cast<std::int64_t>(Left) + Right);
			}

			int Height() const
			{
				return Checked(static_cast<std::int64_t>(Top) + Bottom);
			}

			void Inset(TPixelBounds& Bounds) const
			{
				Bounds.Left += Left;
				Bounds.Top += Top;
				Bounds.Width = Checked(static_cast<std::int64_t>(Bounds.Width) - Width());
				Bounds.Height = Checked(static_cast<std::int64_t>(Bounds.Height) - Height());
			}
		};

		static TPixelInsets PixelInsets(TInsets Value, TDpi Dpi)
		{
			const auto First = LogicalToPixels(TLogicalSize{ Value.Left, Value.Top }, Dpi);
			const auto Last = LogicalToPixels(TLogicalSize{ Value.Right, Value.Bottom }, Dpi);
			return { First.Width, First.Height, Last.Width, Last.Height };
		}

		static TPixelInsets Margins(const TControl& Child, TDpi Dpi, const TMinimumProposal* Proposal = nullptr)
		{
			if (Proposal && Proposal->Control != &Child)
				Proposal = nullptr;
			const bool Enabled = Proposal && Proposal->Kind == TWriteKind::AlignWithMargins ? Proposal->Value != 0 : Child.AlignWithMargins_;
			if (!Enabled || (Child.Align_ == TAlign::None && !ManagesChildren(Child.Parent_)))
				return {};
			return PixelInsets(Proposal && Proposal->Kind == TWriteKind::Margins ? Proposal->Insets : Child.Margins_, Dpi);
		}

		static TLayoutMinimum WithMargins(TLayoutMinimum Minimum, TPixelInsets Insets)
		{
			Minimum.Width += TLayoutMeasure::Pixels(Insets.Width());
			Minimum.Height += TLayoutMeasure::Pixels(Insets.Height());
			return Minimum;
		}

		static SIZE ContentMinimum(const TWinControl& C, const TMinimumProposal* Proposal = nullptr, bool Preferred = false,
			const std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides = nullptr)
		{
			const auto Dpi = *ProjectionDpi(C);
			if (!C.MeasureChildren())
				return {};
			TLayoutMeasure Width, Height, Left, Right, Top, Bottom, ClientW, ClientH;
			// A managed dock site measures its tools and document area through its split tree.
			const auto* Dock = TDockProjection::Get(C);
			const bool Tiled = Dock && Dock->HasClients(C) && Dock->Managed(C);
			const auto* DocumentArea = Tiled ? Dock->Document(C) : nullptr;
			const auto Arranged = [&](const TControl& Child)
			{
				return Tiled && (Child.GetHostDockSite() == &C || &Child == DocumentArea);
			};
			for (const auto* Child : C.Controls_)
				if (!ManagesChildren(&C) && Participates(*Child) && !Arranged(*Child))
				{
					auto M = OuterMinimumMeasure(*Child, Proposal);
					const auto GeometryValue = [&]() -> const TControlGeometry&
					{
						if (Overrides)
							if (const auto At = Overrides->find(Child); At != Overrides->end())
								return At->second.Geometry;
						return Child->Geometry_;
					};
					if (Preferred)
						if (const auto* Geometry = std::get_if<TChildGeometry>(&GeometryValue()))
						{
							if ((Child->Align_ == TAlign::Top || Child->Align_ == TAlign::Bottom) && Geometry->Height)
								M.Height = M.Height.Max(TLayoutMeasure::Logical(*Geometry->Height, Dpi));
							if ((Child->Align_ == TAlign::Left || Child->Align_ == TAlign::Right) && Geometry->Width)
								M.Width = M.Width.Max(TLayoutMeasure::Logical(*Geometry->Width, Dpi));
						}
					M = WithMargins(M, Margins(*Child, Dpi, Proposal));
					switch (Child->Align_)
					{
						case TAlign::Top:
							Top += M.Height;
							Width = Width.Max(M.Width);
							break;
						case TAlign::Bottom:
							Bottom += M.Height;
							Width = Width.Max(M.Width);
							break;
						case TAlign::Left:
							Left += M.Width;
							Height = Height.Max(M.Height);
							break;
						case TAlign::Right:
							Right += M.Width;
							Height = Height.Max(M.Height);
							break;
						case TAlign::Client:
							ClientW = ClientW.Max(M.Width);
							ClientH = ClientH.Max(M.Height);
							break;
						default:
							break;
					}
				}
			if (Tiled)
			{
				const auto Docked = Dock->Minimum(C, Dpi);
				ClientW = ClientW.Max(TLayoutMeasure::Pixels(Docked.cx));
				ClientH = ClientH.Max(TLayoutMeasure::Pixels(Docked.cy));
			}
			const auto Extra = C.GetContentMinimumPixelSize();
			Width = Width.Max(TLayoutMeasure::Pixels(Extra.Width));
			Height = Height.Max(TLayoutMeasure::Pixels(Extra.Height));
			auto Required = TCheckAccess::ContentMinimum(C,
				{ std::max(Width.Pixels(), Checked(static_cast<std::int64_t>(Left.Pixels()) + Right.Pixels() + ClientW.Pixels())),
					Checked(static_cast<std::int64_t>(Top.Pixels()) + Bottom.Pixels() + Height.Max(ClientH).Pixels()) });
			const auto Padding =
				PixelInsets(Proposal && Proposal->Control == &C && Proposal->Kind == TWriteKind::Padding ? Proposal->Insets : C.Padding_, Dpi);
			Required.cx = Checked(static_cast<std::int64_t>(Required.cx) + Padding.Width());
			Required.cy = Checked(static_cast<std::int64_t>(Required.cy) + Padding.Height());
			return Required;
		}

		// An engaged scrolling axis needs no content minimum: the content scrolls on that axis.
		static SIZE ViewportContentMinimum(const TWinControl& C, const TMinimumProposal* Proposal, std::optional<TScrollAxes> Axes = {})
		{
			const auto& View = C.NativeState_->Scrolling;
			const auto Engaged = Axes ? *Axes : View ? View->Configuration.Axes() : TScrollAxes{};
			if (Engaged.Horizontal && Engaged.Vertical)
				return {};
			auto Content = ContentMinimum(C, Proposal);
			if (Engaged.Horizontal)
				Content.cx = 0;
			if (Engaged.Vertical)
				Content.cy = 0;
			return Content;
		}

		static SIZE Minimum(const TWinControl& C, const TMinimumProposal* Proposal = nullptr, std::optional<TScrollAxes> Axes = {})
		{
			const auto Content = ViewportContentMinimum(C, Proposal, Axes);
			const auto Frame = Insets(C);
			const auto Dpi = ProjectionDpi(C);
			if (!Dpi)
				throw std::logic_error("Pixel minima require an actual window DPI.");
			const auto Width = Proposal && Proposal->Control == &C && Proposal->Kind == TWriteKind::MinWidth ? Proposal->Value : C.MinWidth_;
			const auto Height = Proposal && Proposal->Control == &C && Proposal->Kind == TWriteKind::MinHeight ? Proposal->Value : C.MinHeight_;
			auto Configured = LogicalToPixels(TLogicalSize{ Width, HeightRule(C) == TMeasuredHeightKind::Exact ? 0 : Height }, *Dpi);
			if (C.Handle_ && C.GetMode() == TCreationMode::Runtime && std::holds_alternative<TFormGeometry>(C.Geometry_))
				Configured = TFormAccess::ConstrainMinimum(static_cast<const TForm&>(C), Configured);
			return { std::max(Content.cx, static_cast<LONG>(std::max<std::int64_t>(0, Configured.Width - Frame.cx))),
				std::max(Content.cy, static_cast<LONG>(std::max<std::int64_t>(0, Configured.Height - Frame.cy))) };
		}

		static void ValidateMinimumProjection(const TControl& C, TWriteKind Kind, int Value, TInsets Insets = {})
		{
			if (!ProjectionDpi(C))
				return;
			const TMinimumProposal Proposal{ &C, Kind, Value, Insets };
			const auto Own = OuterMinimumMeasure(C, &Proposal);
			(void)Own.Width.Pixels();
			(void)Own.Height.Pixels();
			for (const auto* Parent = C.Parent_; Parent; Parent = Parent->Parent_)
				(void)Minimum(*Parent, &Proposal);
		}

		static void ValidateClient(const TControl& C, TWinControl* Parent, TAlign Align, bool Visible)
		{
			if ((C.GetHostDockSite() == Parent && Parent && Parent->GetUseDockManager()) || ManagesChildren(Parent) || Align != TAlign::Client ||
				!Visible || !Parent || Parent->Session_->LayoutBatchDepth)
				return;
			for (const auto* Other : Parent->Controls_)
				if (Other != &C && Other->Visible_ && Other->Align_ == TAlign::Client &&
					!(Other->GetHostDockSite() == Parent && Parent->GetUseDockManager()))
					throw std::invalid_argument("A layout parent permits one visible Client child.");
		}

		static void ValidateClient(const TControl& C, TWinControl* Parent, TAlign Align)
		{
			ValidateClient(C, Parent, Align, C.Visible_);
		}

		static void ValidateConfiguration(const TWinControl& C)
		{
			if (ManagesChildren(&C))
				return;
			bool Client = false;
			for (const auto* Child : C.Controls_)
				if (Child->Visible_ && Child->Align_ == TAlign::Client && !(Child->GetHostDockSite() == &C && C.GetUseDockManager()))
				{
					if (Client)
						throw std::invalid_argument("A layout parent permits one visible Client child.");
					Client = true;
				}
		}

		static void ValidatePending(const TNativeSession& Session)
		{
			for (const auto& Weak : Session.Layouts)
				if (auto State = Weak.lock())
					if (auto* C = State->Self.Get())
						ValidateConfiguration(*C);
		}

		static bool NeedsLayoutProjection(const TWinControl& C)
		{
			const auto* Dock = TDockProjection::Get(C);
			if ((Dock && Dock->HasClients(C)) || ManagesChildren(&C) || C.NativeState_->Scrolling)
				return true;
			return std::any_of(C.Controls_.begin(), C.Controls_.end(),
				[](const auto* Child)
				{
					if (Child->Anchors_ != (TAnchors::Left | TAnchors::Top))
						return true;
					return Child->GetClassIdentity().GetTraits().Layout.AlignMask != 0 && Child->Align_ != TAlign::None;
				});
		}

		static void OrderHook(TWinControl& C, bool Apply)
		{
			if (ZOrderTarget.Get() == &C && ZOrderHook)
				ZOrderHook(Apply);
		}

		static bool Eligible(const TWinControl& C)
		{
			return C.GetMode() != TCreationMode::Design || Ready(C);
		}

		static bool AcceptRequest(const TWinControl& C)
		{
			return Eligible(C);
		}

		static void PrepareRequests(TWinControl& C, bool Source)
		{
			std::size_t Count = 0;
			for (auto* P = &C; P && AcceptRequest(*P); P = Source ? P->Parent_ : nullptr)
			{
				if (P->NativeState_->Revision == UINT64_MAX)
					throw std::overflow_error("Layout revision exhausted.");
				if (!P->NativeState_->Queued)
					++Count;
			}
			ReserveAppendCapacity(C.Session_->Layouts, Count);
		}

		static void PostWake(TWinControl& C)
		{
			const auto State = C.NativeState_;
			if (!C.Handle_ || C.Session_->DeferredRecoveryDepth)
				return;
			if (State->PostedWake && State->PostedWake->Window == C.Handle_ && State->PostedWake->Generation == C.NativeGeneration_)
				return;
			if (!PostMessageW(C.Handle_, LayoutMessage, static_cast<WPARAM>(C.NativeGeneration_), static_cast<LPARAM>(C.GetIdentity())))
				NativeError("Post layout work");
			State->PostedWake = TLayoutWakeStamp{ C.Handle_, C.NativeGeneration_ };
		}

		static void Queue(TWinControl& C)
		{
			const auto State = C.NativeState_;
			State->AwaitingChange = false;
			if (State->Queued)
			{
				PostWake(C);
				if (State->Status == TLayoutStatus::Failed && C.Handle_ && !C.Session_->DeferredRecoveryDepth)
					State->RecoveryTurn = 0;
				return;
			}
			auto& Queue = C.Session_->Layouts;
			ReserveAppendCapacity(Queue);
			PostWake(C);
			Queue.push_back(State);
			State->Queued = true;
		}

		static void PrepareZOrder(TWinControl& C)
		{
			Queue(C);
			C.NativeState_->Pending = true;
		}

		static void Request(TWinControl& C, bool Source = true, TLayoutChange Change = TLayoutChange::Content)
		{
			auto* Target = RequestProjection(C, Source);
			if (!Target || Change == TLayoutChange::Geometry)
				return;
			// Every descendant of a queued child is also a descendant of the highest queued parent.
			for (const auto& Weak : Target->Session_->Widgets)
				if (auto Widget = Weak.lock())
					if (auto* W = Widget->Self.Get(); W && W->Custom_)
					{
						for (auto* Parent = W; Parent; Parent = Parent->Parent_)
							if (Parent == Target)
							{
								TWidgetAccess::Advance(*Widget);
								TWidgetAccess::Purge(Widget, W->Handle_, Widget->Generation);
								static_cast<TCustomControl*>(W)->CancelInteraction();
								break;
							}
					}
		}

		static TWinControl* RequestProjection(TWinControl& C, bool Ancestors = false)
		{
			if (!AcceptRequest(C))
				return nullptr;
			PrepareRequests(C, Ancestors);
			TWinControl* Highest = nullptr;
			for (auto* Target = &C; Target && AcceptRequest(*Target); Target = Ancestors ? Target->Parent_ : nullptr)
			{
				Highest = Target;
				Queue(*Target);
				++Target->NativeState_->Revision;
				Target->NativeState_->Pending = true;
				if (Target->GetMode() == TCreationMode::Design)
					Target->NativeState_->DesignLayout = NeedsLayoutProjection(*Target);
			}
			return Highest;
		}

		static void IntrinsicFailure(TWinControl& C, std::exception_ptr Error) noexcept
		{
			C.NativeState_->Pending = true;
			C.NativeState_->Status = TLayoutStatus::Failed;
			C.NativeState_->AwaitingChange = !C.Session_->AutomaticRecovery();
			C.Session_->ReportDeferred(Error, TDeferredFailureSource::Layout);
		}

		static void Changed(TControl& C, TLayoutChange Change = TLayoutChange::Content)
		{
			if (auto* W = C.WindowControl())
				Request(*W, true, Change);
			else if (C.Parent_)
				Request(*C.Parent_, true, Change);
		}

		static bool Pending(const TWinControl& C)
		{
			if (!C.Handle_)
				return false;
			if (C.NativeState_->Pending || C.NativeState_->Active || C.NativeState_->Batch)
				return true;
			for (const auto* Child : C.Controls_)
				if (const auto* W = Child->WindowControl(); W && Pending(*W))
					return true;
			return false;
		}

		static std::shared_ptr<TLayoutWorkspace> PrepareDesignLayout(TWinControl& C, std::size_t ExtraChildren = 0)
		{
			if (!Eligible(C))
				return {};
			auto Work = std::make_shared<TLayoutWorkspace>();
			Work->Ordered.reserve(C.Controls_.size() + ExtraChildren);
			Work->Plan.reserve(C.Controls_.size() + ExtraChildren);
			return Work;
		}

		static void Carry(TWinControl& C, const std::shared_ptr<TLayoutWorkspace>& Work)
		{
			C.NativeState_->PreparedLayout = Work;
		}

		static void ReserveDesignQueue(TWinControl& C, std::size_t Count)
		{
			ReserveAppendCapacity(C.Session_->Layouts, Count);
		}

		struct TPreparedChange
		{
			struct TEntry
			{
				TComponentRef<TWinControl> Control;
				std::uint64_t Revision;
				std::shared_ptr<TLayoutWorkspace> Work;
			};

			std::vector<TEntry> Entries;

			bool IsCurrent() const noexcept
			{
				return std::ranges::all_of(Entries,
					[](const auto& Entry)
					{
						return Entry.Control && Entry.Control.Get()->NativeState_->Revision == Entry.Revision;
					});
			}

			void Install() const noexcept
			{
				for (const auto& E : Entries)
				{
					auto* C = E.Control.Get();
					if (!C || C->NativeState_->Revision != E.Revision)
						std::terminate();
					C->NativeState_->PreparedLayout = E.Work;
				}
			}
		};

		static TPreparedChange PrepareChange(TControl& C, TWinControl* NewParent = nullptr)
		{
			TPreparedChange Plan;
			if (C.GetMode() != TCreationMode::Design || !C.IsConstructionComplete() || C.IsLoading())
				return Plan;
			auto* Container = C.WindowControl();
			if (!Container)
				Container = C.Parent_;
			std::size_t Count = 0;
			for (auto* Start : { Container, NewParent })
				for (auto* P = Start; P; P = P->Parent_)
					if (P->GetMode() == TCreationMode::Design && Eligible(*P))
						++Count;
			Plan.Entries.reserve(Count);
			for (auto* Start : { Container, NewParent })
				for (auto* P = Start; P; P = P->Parent_)
					if (P->GetMode() == TCreationMode::Design && Eligible(*P) &&
						std::none_of(Plan.Entries.begin(), Plan.Entries.end(),
							[&](const auto& E)
							{
								return E.Control.Get() == P;
							}))
					{
						if (P->NativeState_->Revision == UINT64_MAX)
							throw std::overflow_error("Layout revision exhausted.");
						Plan.Entries.push_back({ TComponentRef<TWinControl>(*P), P->NativeState_->Revision,
							PrepareDesignLayout(*P, P == NewParent && C.Parent_ != NewParent ? 1 : 0) });
					}
			if (Container)
				ReserveDesignQueue(*Container, Count);
			return Plan;
		}

		template<class TProject>
		static void ProjectChange(TControl& C, TProject&& Project)
		{
			if (C.GetMode() != TCreationMode::Design)
			{
				Project();
				return;
			}
			const auto Native = C.WindowControl();
			if (!Native && !C.Parent_)
				return;
			const auto Session = Native ? Native->Session_ : C.Parent_->Session_;
			const auto Root = Native && Native->Design_ ? Native->Design_->Root : TComponentRef<TForm>{};
			TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
			auto* Target = Root ? static_cast<TWinControl*>(Root.Get()) : Native ? const_cast<TWinControl*>(Native) : C.Parent_;
			const auto Retirement = TDeferredAccess::Capture(*Target, TDeferredFailureSource::Layout);
			try
			{
				Project();
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				TDeferredAccess::Retire(Retirement);
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Layout);
			}
		}

		static void ChangePublished(TControl& C, TLayoutChange Change = TLayoutChange::Content)
		{
			if (C.Align_ == TAlign::None && !ManagesChildren(C.Parent_) && C.MeasureAutomaticSize(C.NativeBounds_.Width))
			{
				CompleteGeometry(C, C.GeometryRevision_, Change);
				return;
			}
			ProjectChange(C,
				[&]
				{
					if (auto* W = C.WindowControl(); W && W->Custom_)
						TNativeThemeAccess::Invalidate(static_cast<TCustomControl&>(*W));
					Changed(C, Change);
					Flush(C);
				});
		}

		// Parent layout places aligned children only. A control leaving alignment
		// takes its authored geometry, as its creation does.
		static void ChangeAlignment(TControl& C, TLayoutChange Change = TLayoutChange::Content)
		{
			if (auto* W = C.WindowControl(); W && W->NativeOwner_)
				W->NativeOwner_->AlignmentChanged();
			if (C.Align_ == TAlign::None)
			{
				CompleteGeometry(C, C.GeometryRevision_, Change);
				return;
			}
			ChangePublished(C, Change);
		}

#include "band_layout.inc"
#include "relative_layout.inc"
#include "stack_layout.inc"
#include "flow_layout.inc"
#include "grid_layout.inc"

		static TAnchorDesignLayout::TChildren MeasureDesignChildren(TWinControl& Window, RECT Body, TDpi Dpi)
		{
			TLayoutWorkspace Work;
			Work.MeasuringAnchors = true;
			PrepareUnscrolledPlan(Window, Body, Work);
			TAnchorDesignLayout::TChildren Sizes;
			Sizes.reserve(Work.Plan.size());
			for (const auto& Entry : Work.Plan)
				Sizes.emplace_back(Entry.Control, PixelsToLogical(TPixelSize{ Entry.Bounds.Width, Entry.Bounds.Height }, Dpi));
			return Sizes;
		}

		// Run the ordinary alignment or managed layout at the size stored by the defining document.
		static void MeasureDesignSize(TAnchorDesignLayout& Layout)
		{
			if (!Layout.Parent)
			{
				Layout.Resolved = Layout.Size;
				return;
			}
			auto& Parent = *Layout.Parent;
			auto* Window = Parent.Window.Get();
			auto* Child = Layout.Window.Get();
			Layout.Align = Child->Align_;
			const TDpi Dpi(96);

			struct TMeasureDocument
			{
				const TWinControl* Previous;

				~TMeasureDocument()
				{
					MeasuringDocument = Previous;
				}
			} Measuring{ std::exchange(MeasuringDocument, Window) };

			const auto Size = LogicalToPixels(*Parent.Size, Dpi);
			const auto Frame = std::holds_alternative<TFormGeometry>(Window->Geometry_) ? SIZE{} : Insets(*Window);
			RECT Body{ 0, 0, std::max(0L, Size.Width - Frame.cx), std::max(0L, Size.Height - Frame.cy) };
			const auto Chrome = Window->DesignPageChrome(*Child);
			if (Chrome)
			{
				Layout.Size = PixelsToLogical(TPixelSize{ std::max(0L, Body.right - Chrome->cx), std::max(0L, Body.bottom - Chrome->cy) }, Dpi);
			}
			else
			{
				if (!Parent.Children)
					Parent.Children = MeasureDesignChildren(*Window, Body, Dpi);
				for (const auto& [Control, ChildSize] : *Parent.Children)
					if (Control.Get() == Child)
					{
						Layout.Size = ChildSize;
						break;
					}
			}
			if (Parent.Resolved && !Window->NeedsNativeLayoutMetrics())
				Layout.Resolved = Layout.Size;
		}

		// Managed layouts (for instance percentage grid tracks) distribute a
		// change in client size themselves. Only reuse the manager while it still
		// owns the document's children. A different tree cannot define their size.
		static TAnchorDesignLayout::TChildren AdjustManagedChildren(TAnchorDesignLayout& Parent, TWinControl& Window, TDpi Dpi)
		{
			if (Window.Controls_.size() != Parent.Children->size())
				return {};
			for (const auto& [Ref, Size] : *Parent.Children)
				if (!Ref || Ref.Get()->Parent_ != &Window)
					return {};
			const auto Size = LogicalToPixels(*Parent.Resolved, Dpi);
			const auto Frame = Insets(Window);
			return MeasureDesignChildren(Window, { 0, 0, std::max(0L, Size.Width - Frame.cx), std::max(0L, Size.Height - Frame.cy) }, Dpi);
		}

		// The document plan is complete before loading ends. Only the native
		// tab insets require a window. Pass their effect down the original free
		// axes, independently of the current parents and aligned siblings.
		static TLogicalSize DesignOuterSize(TAnchorDesignLayout& Layout)
		{
			if (Layout.Resolved)
				return *Layout.Resolved;
			auto& Parent = *Layout.Parent;
			const auto Outer = DesignOuterSize(Parent);
			auto Size = *Layout.Size;
			auto* Window = Parent.Window.Get();
			auto* Child = Layout.Window.Get();
			int DX = Parent.Size->Width - Outer.Width;
			int DY = Parent.Size->Height - Outer.Height;
			if (Window && Window->Handle_)
			{
				const auto Dpi = *Window->GetWindowDpi();
				if (Window->NeedsNativeLayoutMetrics())
				{
					auto Chrome = Child ? Window->DesignPageChrome(*Child) : std::nullopt;
					if (!Chrome)
					{
						RECT R{};
						Window->AdjustLayoutClient(R);
						Chrome = SIZE{ R.left - R.right, R.top - R.bottom };
					}
					const auto Gap = PixelsToLogical(TPixelSize{ Chrome->cx, Chrome->cy }, Dpi);
					DX += Gap.Width;
					DY += Gap.Height;
				}
				else if (ManagesChildren(Window) && Parent.Children)
				{
					if (!Parent.AdjustedChildren)
						Parent.AdjustedChildren = AdjustManagedChildren(Parent, *Window, Dpi);
					for (const auto& [Ref, Adjusted] : *Parent.AdjustedChildren)
						if (Ref.Get() == Child)
							return Layout.Resolved.emplace(Adjusted);
				}
			}
			if (Layout.Align != TAlign::Left && Layout.Align != TAlign::Right)
				Size.Width = std::max(0, Size.Width - DX);
			if (Layout.Align != TAlign::Top && Layout.Align != TAlign::Bottom)
				Size.Height = std::max(0, Size.Height - DY);
			return Layout.Resolved.emplace(Size);
		}

		// Subtract actual nonclient and content insets from the designed outer bounds.
		static std::optional<TLogicalSize> DesignAnchorBase(const TControl& Child, TPixelSize Client, TDpi Dpi)
		{
			const auto Window = Child.Parent_->Handle_;
			RECT Outer{}, Inner{};
			if (!Window)
				return std::nullopt;
			if (!GetWindowRect(Window, &Outer) || !GetClientRect(Window, &Inner))
				NativeError("Measure anchor parent");
			const auto& Now = std::holds_alternative<TFormGeometry>(Child.Parent_->Geometry_) ? Inner : Outer;
			const auto Stored = LogicalToPixels(DesignOuterSize(*Child.AnchorDesignParent_), Dpi);
			const TPixelSize Base{ Client.Width - (Now.right - Now.left - Stored.Width), Client.Height - (Now.bottom - Now.top - Stored.Height) };
			return PixelsToLogical(Base, Dpi);
		}

		static void DesignAnchorParent(TControl& Child, std::shared_ptr<TAnchorDesignLayout> Layout)
		{
			Child.AnchorParentSize_.reset();
			Child.AnchorDesignParent_ = std::move(Layout);
		}

		static TPixelBounds AnchoredBounds(TControl& Child, TControlGeometry Geometry, TPixelSize Client, TDpi Dpi)
		{
			auto Bounds = UnscrolledGeometry(Child, Geometry, Dpi);
			const auto Anchors = static_cast<unsigned>(Child.Anchors_);
			if (Anchors == 3 || Child.Align_ != TAlign::None || ManagesChildren(Child.Parent_) || !std::holds_alternative<TChildGeometry>(Geometry))
				return EffectiveBounds(Child, Bounds);
			const auto Current = PixelsToLogical(Client, Dpi);
			if (!Child.AnchorParentSize_)
			{
				if (!Child.AnchorDesignParent_)
					Child.AnchorParentSize_ = Current;
				else if (const auto Base = DesignAnchorBase(Child, Client, Dpi))
				{
					Child.AnchorParentSize_ = *Base;
					Child.AnchorDesignParent_.reset();
				}
			}
			if (!Child.AnchorParentSize_)
				return EffectiveBounds(Child, Bounds);
			const auto Anchored = AnchorGeometry(std::get<TChildGeometry>(Geometry), Anchors, *Child.AnchorParentSize_, Current);
			return EffectiveBounds(Child, UnscrolledGeometry(Child, Anchored, Dpi));
		}

		static int CategoryHeight(const TCategoryPanel& Panel, const TCategoryPanelGroup& Group, const TControlGeometry& Geometry, TDpi Dpi)
		{
			const auto Header = Group.GetHeaderHeight();
			const auto Height = Panel.GetCollapsed() ? Header : std::max(Header, std::get<TChildGeometry>(Geometry).Height.value());
			return LogicalToPixels(TLogicalSize{ 0, Height }, Dpi).Height;
		}

		static void PrepareUnscrolledPlan(TWinControl& C, RECT Client, TLayoutWorkspace& Work,
			std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides = nullptr, bool Runtime = false)
		{
			auto& Ordered = Work.Ordered;
			auto& Plan = Work.Plan;
			Ordered.clear();
			Plan.clear();
			for (auto* Child : C.Controls_)
				if (Participates(*Child))
					Ordered.push_back(Child);
			const auto Dpi = Work.MeasuringAnchors ? *ProjectionDpi(C) : *C.GetWindowDpi();
			Client = TCheckAccess::ContentRectangle(C, Client);
			C.AdjustLayoutClient(Client);
			if (auto* Frame = TEmbeddedFrame::Get(C.GetHandle()))
				Frame->AdjustClient(Client);
			const auto Padding = PixelInsets(C.Padding_, Dpi);
			auto& Remaining = Work.Remaining;
			Remaining = { Client.left + Padding.Left, Client.top + Padding.Top, Client.right - Padding.Right, Client.bottom - Padding.Bottom };
			if (const auto* Dock = TDockProjection::Get(C); Dock && !Work.MeasuringAnchors)
			{
				Dock->Arrange(C, Remaining, Dpi, Ordered,
					[&](TControl& Child, RECT R)
					{
						const TPixelBounds Bounds{ R.left, R.top, R.right - R.left, R.bottom - R.top };
						Plan.push_back({ TComponentRef<TControl>(Child), Bounds, Child.Geometry_, Bounds });
					});
			}
			THostedLayout Hosted{ Client, Dpi, Work, Ordered, Plan, Overrides };
			if (C.ArrangeHostedChildren(Hosted))
				return;
			if (!C.NativeState_->Scrolling && !Work.MeasuringAnchors)
			{
				for (auto* Child : C.Controls_)
				{
					if (Child->Align_ != TAlign::None || Child->Anchors_ == (TAnchors::Left | TAnchors::Top) || Child->GetHostDockSite() == &C ||
						!std::holds_alternative<TChildGeometry>(Child->Geometry_))
						continue;
					const auto Bounds = AnchoredBounds(*Child, Child->Geometry_, { Client.right, Client.bottom }, Dpi);
					Plan.push_back({ TComponentRef<TControl>(*Child), Bounds, Child->Geometry_, Bounds });
				}
			}
			const auto Order = [&C](const auto* A, const auto* B)
			{
				if (A->Align_ != B->Align_)
					return A->Align_ < B->Align_;
				if (A->LayoutOrder_ != B->LayoutOrder_)
					return A->LayoutOrder_ < B->LayoutOrder_;
				return std::find(C.Controls_.begin(), C.Controls_.end(), A) < std::find(C.Controls_.begin(), C.Controls_.end(), B);
			};
			if (Runtime)
				std::stable_sort(Ordered.begin(), Ordered.end(), Order);
			else
				std::sort(Ordered.begin(), Ordered.end(), Order);
			if (Runtime)
				Plan.reserve(Ordered.size());
			std::array<TLayoutEdgeMeasure, 6> Edges;
			for (std::size_t Index = 0; Index < Ordered.size(); ++Index)
			{
				auto& Child = *Ordered[Index];
				const auto Margin = Margins(Child, Dpi);
				const auto Minimum = WithMargins(OuterMinimumMeasure(Child), Margin);
				auto Geometry = Child.Geometry_;
				TLayoutBoundsProposal* Override = nullptr;
				if (Overrides)
					if (const auto At = Overrides->find(&Child); At != Overrides->end())
					{
						Override = &At->second;
						Geometry = Override->Geometry;
					}
				const bool Vertical = Child.Align_ == TAlign::Top || Child.Align_ == TAlign::Bottom;
				const bool Horizontal = Child.Align_ == TAlign::Left || Child.Align_ == TAlign::Right;
				const bool Near = Child.Align_ == TAlign::Bottom || Child.Align_ == TAlign::Right;
				const auto EdgeIndex = static_cast<std::size_t>(Child.Align_);
				auto& Cursor = Edges[EdgeIndex];
				TPixelBounds B{ Remaining.left, Remaining.top, Remaining.right - Remaining.left, Remaining.bottom - Remaining.top };
				auto Projected = B;
				if (const auto Sizes = Horizontal ? Child.AlignedWidths(B.Width, Margin.Width(), Dpi) : std::nullopt)
				{
					const auto [Width, Reserved] = *Sizes;
					B.Width = Width;
					if (Near)
					{
						B.Left = Remaining.right - Width;
						Remaining.right -= Reserved;
					}
					else
					{
						Remaining.left += Reserved;
					}
					Projected = B;
				}
				else if (Vertical || Horizontal)
				{
					auto Authored = std::get<TChildGeometry>(Geometry);
					const bool Intrinsic = Vertical && HeightRule(Child) == TMeasuredHeightKind::Exact;
					auto& Extent = Vertical ? Authored.Height : Authored.Width;
					const auto MinMeasure = Vertical ? Minimum.Height : Minimum.Width;
					if (Override && Override->Resize)
					{
						const auto& Intent = *Override->Resize;
						if ((Intent.Direction != 1 && Intent.Direction != -1) || Intrinsic || !Extent)
							throw std::invalid_argument("Layout resize requires a configurable free axis and direction.");
						const auto FirstPixels = Vertical ? Remaining.top + Margin.Top : Remaining.left + Margin.Left;
						const auto LastPixels = Vertical ? Remaining.bottom - Margin.Bottom : Remaining.right - Margin.Right;
						const auto Anchors = PixelsToLogical(TPixelPoint{ FirstPixels, LastPixels }, Dpi);
						const auto Edge = Near ? static_cast<std::int64_t>(Anchors.Y) - *Extent : static_cast<std::int64_t>(Anchors.X) + *Extent;
						const auto Next = NextGridCoordinate(Edge, Near ? -Intent.Direction : Intent.Direction, Intent.Grid);
						const auto NewExtent = Near ? static_cast<std::int64_t>(Anchors.Y) - Next : Next - Anchors.X;
						Extent = Checked(NewExtent);
						Geometry = Authored;
						ValidateControlGeometryValue(Geometry);
					}
					if (!Intrinsic && !Extent)
						throw std::logic_error("Aligned geometry lacks its configurable axis.");
					const auto AxisMargins = TLayoutMeasure::Pixels(Vertical ? Margin.Height() : Margin.Width());
					const auto Maximum = Vertical ? Child.MaxHeight_ : Child.MaxWidth_;
					auto Wanted = MinMeasure;
					if (!Intrinsic)
						Wanted = (TLayoutMeasure::Logical(Maximum ? std::min(*Extent, Maximum) : *Extent, Dpi) + AxisMargins).Max(MinMeasure);
					if (Vertical)
					{
						if (const auto Size = Child.MeasureAutomaticSize(std::max(0, B.Width - Margin.Width())))
						{
							const int Height =
								Maximum ? std::min(Size->Height, LogicalToPixels(TLogicalSize{ 0, Maximum }, Dpi).Height) : Size->Height;
							Wanted = (TLayoutMeasure::Pixels(Height) + AxisMargins).Max(MinMeasure);
						}
					}
					const auto WantedPixels = Cursor.Preview(Wanted), MinPixels = Cursor.Preview(MinMeasure);
					const auto Reserve = [&](TLayoutMeasure Current)
					{
						std::array<TLayoutMeasure, 6> Future;
						TLayoutMeasure Cross;
						for (std::size_t Next = Index + 1; Next < Ordered.size(); ++Next)
						{
							const auto& Sibling = *Ordered[Next];
							const auto Required = WithMargins(OuterMinimumMeasure(Sibling), Margins(Sibling, Dpi));
							const auto Align = Sibling.Align_;
							const auto Slot = static_cast<std::size_t>(Align);
							if (Vertical)
							{
								if (Align == TAlign::Top || Align == TAlign::Bottom)
									Future[Slot] += Required.Height;
								else
									Cross = Cross.Max(Required.Height);
							}
							else
							{
								if (Align == TAlign::Left || Align == TAlign::Right)
									Future[Slot] += Required.Width;
								else if (Align == TAlign::Client)
									Cross = Cross.Max(Required.Width);
							}
						}
						std::int64_t Pixels = Cross.Pixels();
						for (std::size_t Slot = 1; Slot < 5; ++Slot)
						{
							const auto Before = Edges[Slot].GetConsumed() + (Slot == EdgeIndex ? Current : TLayoutMeasure{});
							Pixels += (Before + Future[Slot]).Pixels() - Before.Pixels();
						}
						return Checked(Pixels);
					};
					const auto Available = Vertical ? B.Height : B.Width;
					auto Chosen = Wanted;
					if (static_cast<std::int64_t>(WantedPixels) + Reserve(Wanted) > Available && !Intrinsic)
					{
						const auto Capacity = static_cast<std::int64_t>(Available) - Reserve(TLayoutMeasure{});
						Chosen = Capacity > MinPixels ? TLayoutMeasure::Pixels(Checked(Capacity)) : MinMeasure;
					}
					const auto Assigned = Cursor.Preview(Chosen);
					if (Assigned < MinPixels || static_cast<std::int64_t>(Assigned) + Reserve(Chosen) > Available)
						throw std::out_of_range("Layout minima cannot fit the available client extent.");
					if (Override && Override->Resize && (Assigned != WantedPixels || (Override->Resize->Direction < 0 && WantedPixels <= MinPixels)))
						throw std::out_of_range("The joint resize reaches a minimum or cannot fit the parent layout.");
					(void)Cursor.Advance(Chosen);
					if (Vertical)
					{
						Projected.Height = WantedPixels;
						B.Height = Assigned;
						if (Near)
						{
							Projected.Top = Remaining.bottom - WantedPixels;
							B.Top = Remaining.bottom - Assigned;
							Remaining.bottom = B.Top;
						}
						else
							Remaining.top += Assigned;
					}
					else
					{
						Projected.Width = WantedPixels;
						B.Width = Assigned;
						if (Near)
						{
							Projected.Left = Remaining.right - WantedPixels;
							B.Left = Remaining.right - Assigned;
							Remaining.right = B.Left;
						}
						else
							Remaining.left += Assigned;
					}
				}
				Margin.Inset(B);
				Margin.Inset(Projected);
				if (Child.MaxWidth_ || Child.MaxHeight_)
				{
					B = EffectiveBounds(Child, B);
					Projected = EffectiveBounds(Child, Projected);
				}
				ValidatePixelBounds(B);
				ValidatePixelBounds(Projected);
				Plan.push_back({ TComponentRef<TControl>(Child), B, Geometry, Projected });
			}
		}

#include "scrolling_layout.inc"

		static SIZE AssignmentMinimum(const TWinControl& Parent, std::optional<TScrollAxes> Axes = {})
		{
			// A form's own minimum limits window tracking. Windows can still supply a smaller client.
			if (Parent.GetMode() == TCreationMode::Runtime && std::holds_alternative<TFormGeometry>(Parent.Geometry_))
				return ViewportContentMinimum(Parent, nullptr, Axes);
			return Minimum(Parent, nullptr, Axes);
		}

		static TLayoutStatus AssignmentStatus(const TWinControl& Parent, RECT Client, std::optional<TScrollAxes> Axes = {})
		{
			if (IsIconic(Parent.Handle_) || Client.right == 0 || Client.bottom == 0)
				return TLayoutStatus::Suspended;
			const auto Needed = AssignmentMinimum(Parent, Axes);
			return Client.right < Needed.cx || Client.bottom < Needed.cy ? TLayoutStatus::Overflow : TLayoutStatus::Ready;
		}

		static TPixelBounds CreationBounds(TWinControl& C, TPixelBounds Canonical)
		{
			auto* Parent = C.Parent_;
			if (!Parent || (!Parent->NativePublished_ && !Parent->NativeState_->CreatingChildren) || !Participates(C))
			{
				if (C.MaxWidth_ || C.MaxHeight_ || C.MinWidth_ || C.MinHeight_)
					return EffectiveBounds(C, Canonical);
				return Canonical;
			}
			const TComponentRef<TWinControl> Self(C), Owner(*Parent);
			const auto ParentWindow = Parent->Handle_, ChildWindow = C.Handle_;
			const auto ParentGeneration = Parent->NativeGeneration_, ChildGeneration = C.NativeGeneration_;
			const auto ParentRevision = Parent->NativeState_->Revision;
			const auto Current = [&]
			{
				return Self && Owner && C.Parent_ == Owner.Get() && C.Handle_ == ChildWindow && C.NativeGeneration_ == ChildGeneration &&
					(Parent->NativePublished_ || Parent->NativeState_->CreatingChildren) && Parent->Handle_ == ParentWindow &&
					Parent->NativeGeneration_ == ParentGeneration && Parent->NativeState_->Revision == ParentRevision;
			};
			RECT Client{};
			if (!GetClientRect(ParentWindow, &Client))
				NativeError("Creation layout client");
			TChildCreationLayout Local;
			auto& Layout = Parent->NativeState_->CreatingChildren ? *Parent->NativeState_->CreatingChildren : Local;
			if (Layout.Revision != ParentRevision || !EqualRect(&Layout.Client, &Client))
			{
				Layout.Status = AssignmentStatus(*Parent, Client);
				if (!Current())
					throw std::logic_error("Creation layout basis was superseded.");
				if (Layout.Status == TLayoutStatus::Ready)
					PreparePlan(*Parent, Client, Layout.Work, nullptr, true);
				if (!Current())
					throw std::logic_error("Creation layout basis was superseded.");
				Layout.Revision = ParentRevision;
				Layout.Client = Client;
			}
			if (Layout.Status != TLayoutStatus::Ready)
				return Canonical;
			const auto& Work = Layout.Work;
			const auto Item = std::find_if(Work.Plan.begin(), Work.Plan.end(),
				[&](const auto& P)
				{
					return P.Control.GetIdentity() == Self.GetIdentity();
				});
			// Native containers such as the rebar size their own HWND children after attachment.
			return Item == Work.Plan.end() ? Canonical : Item->Bounds;
		}

		static void ValidateGeometryProjection(TControl& C, const TControlGeometry& Geometry)
		{
			const auto Dpi = ProjectionDpi(C);
			if (!Dpi)
				return;
			const auto Projected = ProjectGeometry(C, Geometry, *Dpi);
			const auto ValidatePlan = [](TWinControl& Parent, RECT Client, std::unordered_map<const TControl*, TLayoutBoundsProposal>* Overrides)
			{
				const auto Needed = AssignmentMinimum(Parent);
				if (Client.right == 0 || Client.bottom == 0 || Client.right < Needed.cx || Client.bottom < Needed.cy)
					return;
				auto Work = PrepareDesignLayout(Parent);
				PreparePlan(Parent, Client, *Work, Overrides);
			};
			if (C.Parent_ && C.Parent_->Handle_ && (C.Align_ != TAlign::None || ManagesChildren(C.Parent_) || C.Parent_->NativeState_->Scrolling))
			{
				RECT Client{};
				if (!GetClientRect(C.Parent_->Handle_, &Client))
					NativeError("Geometry preflight parent client");
				std::unordered_map<const TControl*, TLayoutBoundsProposal> Overrides;
				Overrides.emplace(&C, TLayoutBoundsProposal{ TComponentRef<TControl>(C), Geometry, {} });
				ValidatePlan(*C.Parent_, Client, &Overrides);
			}
			auto* Window = C.WindowControl();
			if (!Window || !Window->Handle_ || !NeedsLayoutProjection(*Window))
				return;
			TPixelSize Client;
			if (const auto* Form = std::get_if<TFormGeometry>(&Geometry))
				Client = LogicalToPixels(ConstrainedClient(C, Form->ClientSize), *Dpi);
			else
			{
				const auto Frame = Insets(*Window);
				Client = { std::max(0, Projected.Width - static_cast<int>(Frame.cx)), std::max(0, Projected.Height - static_cast<int>(Frame.cy)) };
			}
			ValidatePlan(*Window, { 0, 0, Client.Width, Client.Height }, nullptr);
		}

		static void Pass(TWinControl& C, TProjectionContext Context = TProjectionContext::Throwing)
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
			if (Context == TProjectionContext::Reporting && C.NativeState_->Status == TLayoutStatus::Failed &&
				C.NativeState_->RecoveryTurn == C.Session_->DeferredTurn)
				return;
			if (Context == TProjectionContext::Reporting)
				C.NativeState_->RecoveryTurn = C.Session_->DeferredTurn;
			const bool Recovery = C.NativeState_->Status == TLayoutStatus::Failed;
			if (Recovery)
				++C.Session_->DeferredRecoveryDepth;

			struct TRecovery
			{
				TNativeSession& S;
				bool Active;

				~TRecovery()
				{
					if (Active)
						--S.DeferredRecoveryDepth;
				}
			} Recovering{ *C.Session_, Recovery };

			const auto State = C.NativeState_;
			State->Active = true;

			struct TActive
			{
				std::shared_ptr<TNativeControlState> State;

				~TActive()
				{
					State->PendingMoves.reset();
					State->Active = false;
				}
			} Active{ State };

			State->Pending = false;
			const auto Session = C.Session_;
			const auto FailedSession = [&]
			{
				if (!Session->Error)
					return false;
				State->Status = TLayoutStatus::Failed;
				return true;
			};
			if (FailedSession())
				return;
			// A child may attach itself during construction. Its reference becomes usable only
			// after the factory returns from the constructor. Keep the queued layout for then.
			if (!C.Handle_ || !Ready(C) ||
				std::any_of(C.Controls_.begin(), C.Controls_.end(),
					[](const TControl* Child)
					{
						return !Child->IsConstructionComplete();
					}))
			{
				State->Pending = true;
				return;
			}
			const auto View = State->Scrolling;
			const auto ViewModel = View ? View->ModelRevision : 0;
			auto ViewOwner = View ? View->ViewRevision : 0;
			// A failed child view is retired and recreated under its parent; a form root keeps its window and retries.
			const auto ViewRetirement = View && C.GetParent()
				? std::optional<TViewRetirement>(TDeferredAccess::Capture(C, TDeferredFailureSource::Layout))
				: std::optional<TViewRetirement>{};
			try
			{
				if (State->ZOrderStale)
				{
					C.SynchronizeZOrder();
					State->Pending = false;
				}
				const auto IntrinsicBasis = Basis(C);
				const auto IntrinsicRevision = State->Revision;
				TCollectionAccess::LayoutIntrinsic(C);
				if (!Current(IntrinsicBasis) || State->Revision != IntrinsicRevision)
					return;
				RECT Client{};
				if (!GetClientRect(C.Handle_, &Client))
					NativeError("Layout client rectangle");
				const auto Assignment = AssignmentStatus(C, Client);
				if (Assignment != TLayoutStatus::Ready && !State->Scrolling)
				{
					State->Status = Assignment;
					return;
				}
				const TComponentRef<TWinControl> Self(C);
				const auto Revision = State->Revision;
				std::optional<TLayoutWorkspace> RuntimeWork;
				const auto Prepared = State->PreparedLayout;
				if (!Prepared && (C.GetMode() == TCreationMode::Runtime || !C.Design_ || !C.Design_->Building))
					RuntimeWork.emplace();
				else if (!Prepared)
				{
					std::string Classes;
					for (const auto* Child : C.Controls_)
						if (Participates(*Child))
						{
							if (!Classes.empty())
								Classes += ", ";
							Classes += Child->GetClassIdentity().GetName();
						}
					throw std::logic_error("Design layout for " + Classes + " was not prepared before native publication.");
				}
				auto& Work = RuntimeWork ? *RuntimeWork : *Prepared;
				PreparePlan(C, Client, Work, nullptr, RuntimeWork.has_value());
				auto& Plan = Work.Plan;
				if (!Self || State->Revision != Revision)
					return;
				if (Work.Scroll && !TScrollingAccess::PublishLayout(C, *Work.Scroll))
					return;
				if (View)
					ViewOwner = View->ViewRevision;
				if (!Self || State->Revision != Revision)
					return;
				if (State->BatchSiblingMoves)
					State->PendingMoves.emplace();
				for (const auto& Item : Plan)
				{
					if (!Self || State->Revision != Revision)
						break;
					auto* Child = Item.Control.Get();
					if (!Child || Child->Parent_ != &C)
					{
						Request(C);
						break;
					}
					const bool Changed = Child->NativeBounds_ != Item.Bounds;
					if (Changed)
					{
						const auto Before = State->PendingMoves ? State->PendingMoves->size() : 0;
						Child->ApplyNativePixelBounds(Item.Bounds);
						if (State->PendingMoves && State->PendingMoves->size() != Before)
							continue; // WM_MOVE and WM_SIZE publish the bounds at EndDeferWindowPos.
					}
					if (FailedSession())
						return;
					if (Changed && (!Self || !Item.Control || Child->Parent_ != &C || State->Revision != Revision))
					{
						if (Self && (!Item.Control || Child->Parent_ != &C))
							Request(C);
						break;
					}
					if (IsMeasured(*Child))
						static_cast<TWinControl&>(*Child).NativeOwner_->VerifyBounds(static_cast<TWinControl&>(*Child), Item.Bounds);
					if (Changed)
						Child->NativeBounds_ = Item.Bounds;
				}
				if (auto Moves = std::exchange(State->PendingMoves, std::nullopt); Moves && Self && State->Revision == Revision)
					PositionSiblings(*Moves);
				if (Self && State->Revision == Revision && Work.Assignment == TLayoutStatus::Ready)
					C.AlignClientArea(Work.Remaining);
				State->Status = Work.Assignment;
				if (C.GetMode() == TCreationMode::Design)
					State->DesignLayout = NeedsLayoutProjection(C);
				if (View && Self && State->Revision == Revision && View->NotifiedViewRevision != View->ViewRevision)
				{
					View->NotifiedViewRevision = View->ViewRevision;
					if (C.Design_)
						C.Design_->Projection.ViewChanged(C);
				}
			}
			catch (...)
			{
				TProjectionFailureScope::Capture(TDeferredFailureSource::Layout);
				if (ViewRetirement && View->Self && View->ModelRevision == ViewModel && View->ViewRevision == ViewOwner)
					TDeferredAccess::Retire(*ViewRetirement);
				State->Status = TLayoutStatus::Failed;
				State->AwaitingChange = !Session->AutomaticRecovery();
				State->Pending = true;
				throw;
			}
		}

		static void Drain(TNativeSession& Session, TProjectionContext Context = TProjectionContext::Throwing)
		{
			if (Session.LayoutDraining || Session.LayoutBatchDepth)
				return;
			ValidatePending(Session);
			Session.LayoutDraining = true;

			struct TDrain
			{
				TNativeSession& Session;

				~TDrain()
				{
					Session.LayoutDraining = false;
					for (const auto& Weak : Session.Layouts)
						if (auto State = Weak.lock())
							State->Queued = false;
					std::size_t Count = 0;
					for (std::size_t I = 0; I < Session.Layouts.size(); ++I)
						if (auto State = Session.Layouts[I].lock(); State && State->Self && State->Pending && !State->Queued)
						{
							State->Queued = true;
							Session.Layouts[Count++] = Session.Layouts[I];
						}
					Session.Layouts.resize(Count);
				}
			} Guard{ Session };

			for (std::size_t Index = 0; Index < Session.Layouts.size(); ++Index)
				if (auto State = Session.Layouts[Index].lock())
				{
					if (auto* C = State->Self.Get();
						C && State->Pending && !State->AwaitingChange && !State->Batch && !TFormAccess::PresentationLayoutHeld(*C))
					{
						State->Queued = false;
						try
						{
							Pass(*C, Context);
						}
						catch (...)
						{
							if (Context == TProjectionContext::Throwing)
								throw;
							Session.ReportDeferred(std::current_exception(), TDeferredFailureSource::Layout);
						}
					}
				}
		}

		static bool NativeMessage(TWinControl& C, bool Size)
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
			const bool Caller = TCallbackFailureScope::HasCaller();
			try
			{
				if (Size)
				{
					const auto Basis = TLayoutAccess::Basis(C);
					if (!DeliverSize(Basis, false))
						return false;
				}
				Drain(*C.Session_, Caller ? TProjectionContext::Throwing : TProjectionContext::Reporting);
				return true;
			}
			catch (...)
			{
				C.NativeState_->Pending = true;
				C.NativeState_->Status = TLayoutStatus::Failed;
				C.NativeState_->AwaitingChange = !C.Session_->AutomaticRecovery();
				if (Size)
					C.NativeState_->ResizePending = true;
				if (Caller)
				{
					TProjectionFailureScope::Capture(TDeferredFailureSource::Layout);
					throw;
				}
				C.Session_->ReportDeferred(std::current_exception(), TDeferredFailureSource::Layout);
				return false;
			}
		}

		static void DeliverWake(TWinControl& C, HWND Window, WPARAM Generation, LPARAM Identity)
		{
			const auto State = C.NativeState_;
			if (!State->PostedWake || C.Handle_ != Window || State->PostedWake->Window != Window ||
				State->PostedWake->Generation != C.NativeGeneration_ || static_cast<std::uint64_t>(Generation) != C.NativeGeneration_ ||
				static_cast<TComponentId>(Identity) != C.GetIdentity())
				return;
			State->PostedWake.reset();
			if (State->Pending)
				NativeMessage(C, false);
		}

		static void RetryPending(TWinControl& C)
		{
			const auto State = C.NativeState_;
			if (!C.Handle_ || !State->Pending || State->Status != TLayoutStatus::Failed || State->ResizeRecoveryTurn == C.Session_->DeferredTurn ||
				State->RecoveryTurn == C.Session_->DeferredTurn)
				return;
			State->ResizeRecoveryTurn = C.Session_->DeferredTurn;
			TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
			try
			{
				RequestProjection(C);
				NativeMessage(C, State->ResizePending);
			}
			catch (...)
			{
				C.Session_->ReportDeferred(std::current_exception(), TDeferredFailureSource::Layout);
			}
		}

		static void Flush(TControl& C)
		{
			if (auto* W = C.WindowControl())
				Drain(*W->Session_);
			else if (C.Parent_)
				Drain(*C.Parent_->Session_);
		}
	};
}

bool TForm::DeferRestoreGeometry()
{
	return Detail::TFormAccess::DeferRestoreGeometry(*this);
}

void TTabControl::AdjustLayoutClient(RECT& Client) const
{
	if (GetHandle())
		SendMessageW(GetHandle(), TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Client));
}

bool TSplitContainer::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	const auto Panels = ArrangePanels(Layout.Work.Remaining, Layout.Dpi, Layout.Work.MeasuringAnchors);
	for (auto* Child : Layout.Children)
	{
		const auto& R = Child == &GetPanel1() ? Panels.first : Panels.second;
		if (R)
			Layout.Place(*Child, Child->GetGeometry(), { R->left, R->top, std::max(0L, R->right - R->left), std::max(0L, R->bottom - R->top) });
	}
	return true;
}

bool TStatusBar::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	if (Layout.Children.empty() || !GetHandle() || Layout.Work.MeasuringAnchors)
		return false;
	const auto Panels = GetPanels();
	const auto Window = GetHandle();
	const bool Grip = (GetWindowLongPtrW(Window, GWL_STYLE) & SBARS_SIZEGRIP) != 0;
	const LONG Limit = Layout.Client.right - (Grip ? GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(Window)) : 0);
	for (std::size_t I = 0; I < Panels.GetCount(); ++I)
	{
		const auto& Panel = Panels.GetPanel(I);
		auto* Child = Panel.Control.Get();
		if (!Child || !std::erase(Layout.Children, Child))
			continue;
		RECT R{};
		SendMessageW(Window, SB_GETRECT, I, reinterpret_cast<LPARAM>(&R));
		R.right = std::min(R.right, Limit);
		if (Panel.Bevel != TStatusBarPanelBevel::None)
			InflateRect(&R, -1, -1);
		const TPixelBounds Bounds{ R.left, R.top, std::max(0L, R.right - R.left), std::max(0L, R.bottom - R.top) };
		Layout.Place(*Child, Child->GetGeometry(), Bounds);
	}
	return false;
}

bool TControlBar::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	Detail::TLayoutAccess::PrepareBandPlan(*this, Layout.Work.Remaining, Layout.Work, Layout.Dpi, Layout.Overrides);
	return true;
}

bool TCategoryPanelGroup::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	auto& Remaining = Layout.Work.Remaining;
	for (auto* Child : Layout.Children)
	{
		const auto Geometry = Layout.GeometryOf(*Child);
		const auto Height = Detail::TLayoutAccess::CategoryHeight(static_cast<const TCategoryPanel&>(*Child), *this, Geometry, Layout.Dpi);
		Layout.Place(*Child, Geometry, { Remaining.left, Remaining.top, std::max(0L, Remaining.right - Remaining.left), Height });
		Remaining.top = Detail::TLayoutAccess::Checked(static_cast<std::int64_t>(Remaining.top) + Height);
	}
	return true;
}

bool TGridPanel::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	Detail::TLayoutAccess::PrepareGridPlan(*this, Layout.Work.Remaining, Layout.Work, Layout.Dpi, Layout.Overrides);
	return true;
}

bool TRelativePanel::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	Detail::TLayoutAccess::PrepareRelativePlan(*this, Layout.Work.Remaining, Layout.Work, Layout.Dpi, Layout.Overrides);
	return true;
}

bool TStackPanel::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	Detail::TLayoutAccess::PrepareStackPlan(*this, Layout.Work.Remaining, Layout.Work, Layout.Dpi, Layout.Overrides);
	return true;
}

bool TFlowPanel::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	Detail::TLayoutAccess::PrepareFlowPlan(*this, Layout.Work.Remaining, Layout.Work, Layout.Dpi, Layout.Overrides);
	return true;
}

std::optional<TControl::TAlignedWidths> TSplitView::AlignedWidths(int Available, int Margin, TDpi Dpi) const
{
	const int Width = std::min(Available, Detail::TLayoutMeasure::Logical(Extent_, Dpi).Pixels() + Margin);
	const auto Closed = CloseStyle_ == TSplitViewCloseStyle::Compact ? CompactWidth_ : 0;
	const int Reserved =
		DisplayMode_ == TSplitViewDisplayMode::Docked ? Width : std::min(Width, Detail::TLayoutMeasure::Logical(Closed, Dpi).Pixels() + Margin);
	return TAlignedWidths{ Width, Reserved };
}

#include "layout_property_writes.inc"

Detail::TMeasuredHeightKind Detail::MeasuredHeightRule(const TControl& C)
{
	return TLayoutAccess::HeightRule(C);
}

std::uint64_t Detail::LayoutRevision(const TControl& C)
{
	return TLayoutAccess::Revision(C);
}

std::vector<Detail::TLayoutBoundsPreview> Detail::PreviewLayoutBounds(TWinControl& Parent, std::span<const TLayoutBoundsProposal> Proposals)
{
	Parent.GetContext().CheckThread();
	RECT Client{};
	if (!GetClientRect(Parent.GetHandle(), &Client))
		NativeError("Preview layout client");
	std::unordered_map<const TControl*, TLayoutBoundsProposal> Overrides;
	Overrides.reserve(Proposals.size());
	for (const auto& Proposal : Proposals)
	{
		auto* Control = Proposal.Control.Get();
		if (!Control || Control->GetParent() != &Parent)
			throw std::invalid_argument("Layout preview control is outside this parent.");
		ValidateControlGeometryValue(Proposal.Geometry);
		if (!Overrides.emplace(Control, Proposal).second)
			throw std::invalid_argument("Duplicate layout preview control.");
	}
	auto Work = TLayoutAccess::PrepareDesignLayout(Parent);
	TLayoutAccess::PreparePlan(Parent, Client, *Work, &Overrides);
	std::vector<TLayoutBoundsPreview> Result;
	Result.reserve(Proposals.size());
	for (const auto& Proposal : Proposals)
	{
		const auto At = std::find_if(Work->Plan.begin(), Work->Plan.end(),
			[&](const auto& Item)
			{
				return Item.Control.GetIdentity() == Proposal.Control.GetIdentity();
			});
		if (At == Work->Plan.end())
			throw std::logic_error("Preview target does not participate in parent layout.");
		Result.push_back({ At->Geometry, At->Projected, At->Bounds });
	}
	return Result;
}

TPixelBounds Detail::MeasuredBounds(const TControl& C, TPixelBounds B)
{
	return TLayoutAccess::EffectiveBounds(C, B);
}

#ifdef DCL_RUNTIME_INSTRUMENTED
TPixelBounds Detail::TFormTestAccess::ProjectAnchors(TControl& Child, TPixelSize Client, TDpi Dpi)
{
	return TLayoutAccess::AnchoredBounds(Child, Child.GetGeometry(), Client, Dpi);
}
#endif

TPixelBounds Detail::ProjectControlGeometry(const TControl& C, const TControlGeometry& V, TDpi Dpi)
{
	return TLayoutAccess::ProjectGeometry(C, V, Dpi);
}

int Detail::RequiredNativeOuterHeight(const TWinControl& Bar)
{
	return TLayoutAccess::Checked(
		static_cast<std::int64_t>(TNativeControlOwnerAccess::State(Bar)->RequiredClientSize().Height) + TLayoutAccess::Insets(Bar).cy);
}

TAlign TControl::GetAlign() const
{
	GetContext().CheckThread();
	return Align_;
}

void TControl::SetAlign(TAlign Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value < TAlign::None || Value > TAlign::Client)
		throw std::invalid_argument("Invalid alignment.");
	ValidateAlign(Value);
	if (GetMode() == TCreationMode::Design && Value != TAlign::None &&
		!(GetClassIdentity().GetTraits().Layout.AlignMask & (1U << static_cast<unsigned>(Value))))
		throw std::invalid_argument("Alignment is not admitted in Design mode.");
	Detail::TLayoutAccess::ValidateClient(*this, Parent_, Value);
	if (auto* View = Detail::TChildViewport::Get(GetParent()))
		View->ValidateAlign(*this, Value);
	if (Align_ == Value)
		return;
	auto Plan = Detail::TLayoutAccess::PrepareChange(*this);
	Plan.Install();
	Detail::TLayoutAccess::PublishValue(*this, Detail::TLayoutAccess::TWriteKind::Align, static_cast<std::int64_t>(Value));
	Detail::TLayoutAccess::ChangeAlignment(*this);
}

int TControl::GetLayoutOrder() const
{
	GetContext().CheckThread();
	return LayoutOrder_;
}

void TControl::SetLayoutOrder(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() == TCreationMode::Design && Value && !GetClassIdentity().GetTraits().Layout.SupportsOrder)
		throw std::invalid_argument("Layout order is not admitted in Design mode.");
	if (LayoutOrder_ == Value)
		return;
	auto Plan = Detail::TLayoutAccess::PrepareChange(*this);
	Plan.Install();
	Detail::TLayoutAccess::PublishValue(*this, Detail::TLayoutAccess::TWriteKind::Order, Value);
	Detail::TLayoutAccess::ChangePublished(*this);
}

TInsets TControl::GetPadding() const
{
	GetContext().CheckThread();
	return Padding_;
}

void TControl::SetPadding(const TInsets& Value)
{
	using Layout = Detail::TLayoutAccess;
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateInsets(Value);
	if (Padding_ == Value)
		return;
	Layout::ValidateMinimumProjection(*this, Layout::TWriteKind::Padding, 0, Value);
	auto Plan = Layout::PrepareChange(*this);
	Plan.Install();
	Padding_ = Value;
	Layout::ChangePublished(*this);
}

TInsets TControl::GetMargins() const
{
	GetContext().CheckThread();
	return Margins_;
}

void TControl::SetMargins(const TInsets& Value)
{
	using Layout = Detail::TLayoutAccess;
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateInsets(Value);
	if (Margins_ == Value)
		return;
	Layout::ValidateMinimumProjection(*this, Layout::TWriteKind::Margins, 0, Value);
	auto Plan = Layout::PrepareChange(*this);
	Plan.Install();
	Margins_ = Value;
	Layout::ChangePublished(*this);
}

bool TControl::GetAlignWithMargins() const
{
	GetContext().CheckThread();
	return AlignWithMargins_;
}

void TControl::SetAlignWithMargins(bool Value)
{
	using Layout = Detail::TLayoutAccess;
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (AlignWithMargins_ == Value)
		return;
	Layout::ValidateMinimumProjection(*this, Layout::TWriteKind::AlignWithMargins, Value);
	auto Plan = Layout::PrepareChange(*this);
	Plan.Install();
	AlignWithMargins_ = Value;
	Layout::ChangePublished(*this);
}

int TControl::GetMinWidth() const
{
	GetContext().CheckThread();
	return MinWidth_;
}

void TControl::SetMinWidth(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateSize(Value);
	if (GetMode() == TCreationMode::Design && Value && !GetClassIdentity().GetTraits().Layout.SupportsMinWidth)
		throw std::invalid_argument("Layout minimum is not admitted in Design mode.");
	if (MinWidth_ == Value)
		return;
	Detail::TLayoutAccess::ValidateMinimumProjection(*this, Detail::TLayoutAccess::TWriteKind::MinWidth, Value);
	auto Plan = Detail::TLayoutAccess::PrepareChange(*this);
	Plan.Install();
	Detail::TLayoutAccess::PublishValue(*this, Detail::TLayoutAccess::TWriteKind::MinWidth, Value);
	Detail::TLayoutAccess::ChangePublished(*this);
}

int TControl::GetMinHeight() const
{
	GetContext().CheckThread();
	return MinHeight_;
}

void TControl::SetMinHeight(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateSize(Value);
	if (GetMode() == TCreationMode::Design && Value && !GetClassIdentity().GetTraits().Layout.SupportsMinHeight)
		throw std::invalid_argument("Layout minimum is not admitted in Design mode.");
	if (MinHeight_ == Value)
		return;
	Detail::TLayoutAccess::ValidateMinimumProjection(*this, Detail::TLayoutAccess::TWriteKind::MinHeight, Value);
	auto Plan = Detail::TLayoutAccess::PrepareChange(*this);
	Plan.Install();
	Detail::TLayoutAccess::PublishValue(*this, Detail::TLayoutAccess::TWriteKind::MinHeight, Value);
	Detail::TLayoutAccess::ChangePublished(*this);
}

void TWinControl::BeginLayoutUpdate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	++NativeState_->Batch;
	++Session_->LayoutBatchDepth;
}

void TWinControl::EndLayoutUpdate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!NativeState_->Batch)
		throw std::logic_error("Unmatched layout update end.");
	--NativeState_->Batch;
	--Session_->LayoutBatchDepth;
	if (!Session_->LayoutBatchDepth)
		Detail::TLayoutAccess::Drain(*Session_);
}

void TWinControl::Realign()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TLayoutAccess::Request(*this);
	Detail::TLayoutAccess::Drain(*Session_);
}

bool TWinControl::GetLayoutPending() const
{
	GetContext().CheckThread();
	return Detail::TLayoutAccess::Pending(*this);
}

TLayoutStatus TWinControl::GetLayoutStatus() const
{
	GetContext().CheckThread();
	return NativeState_->Status;
}

std::optional<TPixelSize> TWinControl::GetMinimumClientPixelSize() const
{
	GetContext().CheckThread();
	if (!Handle_)
		return {};
	const auto Minimum = Detail::TLayoutAccess::Minimum(*this);
	return TPixelSize{ Minimum.cx, Minimum.cy };
}

TWinControl::TResizeRedraw TWinControl::GetResizeRedraw() const noexcept
{
	return { NativeState_->PaintsClient, NativeState_->PaintsClient };
}

void TWinControl::Resize(TPixelSize)
{
}

TControlGeometry Detail::TLayoutTestAccess::AuthoredGeometry(const TControl& C)
{
	return C.GetGeometry();
}

std::uint64_t Detail::TLayoutTestAccess::GeometryRevision(const TControl& C)
{
	return C.GeometryRevision_;
}

Detail::TResizeBatchCounts Detail::TLayoutTestAccess::ResizeBatches()
{
	return ResizeBatchCounts;
}

void Detail::TLayoutTestAccess::RequestOnly(TWinControl& C)
{
	TLayoutAccess::Request(C, false);
}

std::pair<std::size_t, std::size_t> Detail::TLayoutTestAccess::QueueStorage(const TWinControl& C)
{
	C.GetContext().CheckThread();
	return { C.Session_->Layouts.size(), C.Session_->Layouts.capacity() };
}

Detail::TLayoutFailureState Detail::TLayoutTestAccess::FailureState(const TWinControl& C)
{
	C.GetContext().CheckThread();
	const auto& S = *C.NativeState_;
	bool Quiescent =
		!S.Pending || S.Queued || S.Active || (S.Status == TLayoutStatus::Failed && (C.Session_->LastDeferredFailure || C.Session_->Error));
	for (const auto* Child : C.Controls_)
		if (const auto* W = Child->WindowControl(); W && !FailureState(*W).Quiescent)
			Quiescent = false;
	return { S.Pending, S.Queued, S.Active, C.DeferredRetired_, S.ZOrderStale, Quiescent, C.NativePublished_, C.NativeGeneration_, S.Status };
}

std::size_t Detail::TLayoutTestAccess::LayoutQueueLength(const TWinControl& C)
{
	return C.Session_->Layouts.size();
}

std::pair<std::weak_ptr<const void>, std::weak_ptr<const void>> Detail::TLayoutTestAccess::Workspaces(const TWinControl& C)
{
	return { C.NativeState_->PreparedLayout, C.NativeState_->PreparedSizes };
}

std::optional<TLogicalSize> TControl::GetAutomaticSize() const
{
	return {};
}

std::optional<TPixelSize> TControl::MeasureAutomaticSize(int) const
{
	if (const auto Size = GetAutomaticSize())
	{
		if (const auto Dpi = Detail::TLayoutAccess::ProjectionDpi(*this))
			return LogicalToPixels(*Size, *Dpi);
	}
	return {};
}

void TControl::ValidateAlign(TAlign) const
{
}

TPixelSize TWinControl::GetContentMinimumPixelSize() const
{
	return {};
}

void Detail::TLayoutTestAccess::BeforeZOrder(TWinControl* C, void (*Hook)(bool))
{
	ZOrderTarget = C ? TComponentRef<TWinControl>(*C) : TComponentRef<TWinControl>{};
	ZOrderHook = Hook;
}

bool Detail::TLayoutTestAccess::ZOrderStale(const TWinControl& C)
{
	return C.NativeState_->ZOrderStale;
}

namespace Detail
{
	// The loader records the parent size stored in the document that defines a control.
	std::shared_ptr<TAnchorDesignLayout> MakeAnchorDesignLayout(
		TWinControl& Window, std::optional<TLogicalSize> Stored, std::shared_ptr<TAnchorDesignLayout> Parent)
	{
		if (!Stored && !Parent)
			return {};
		auto Layout = std::make_shared<TAnchorDesignLayout>(TComponentRef<TWinControl>(Window), Stored, std::move(Parent));
		TLayoutAccess::MeasureDesignSize(*Layout);
		return Layout->Size ? Layout : nullptr;
	}

	void DesignAnchorParent(TControl& Child, std::shared_ptr<TAnchorDesignLayout> Layout)
	{
		TLayoutAccess::DesignAnchorParent(Child, std::move(Layout));
	}
} // namespace Detail
