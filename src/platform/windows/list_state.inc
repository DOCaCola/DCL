namespace Detail
{
	namespace
	{
		void ValidateDropMode(std::int64_t Value)
		{
			if (Value < 0 || Value > static_cast<int>(TDropMode::None))
				throw std::invalid_argument("Invalid list DropMode.");
		}

		void ValidateListDragMode(std::int64_t Mode)
		{
			if (Mode != static_cast<int>(TListItemDragMode::Manual) && Mode != static_cast<int>(TListItemDragMode::Automatic))
				throw std::invalid_argument("Invalid list item drag mode.");
		}

		void ValidateListStyle(std::int64_t Style)
		{
			if (Style < 0 || Style > static_cast<int>(TListViewStyle::List))
				throw std::invalid_argument("Unknown list view style.");
		}
	}

	// Column records have positional identity. When the count changes, retain the
	// unchanged suffix after the insertion/removal as well as common leading slots.
	struct TListColumnSplice
	{
		int First, Removed, Added;

		TListColumnSplice(const TListColumnCollection& Before, const TListColumnCollection& After)
		{
			const int OldCount = static_cast<int>(Before.GetCount()), NewCount = static_cast<int>(After.GetCount());
			First = std::min(OldCount, NewCount);
			Removed = OldCount - First;
			Added = NewCount - First;
			if (!Removed && !Added)
				return;
			int Prefix = 0;
			while (Prefix < First && Before.Get(Prefix) == After.Get(Prefix))
				++Prefix;
			while (First > Prefix && Before.Get(First + Removed - 1) == After.Get(First + Added - 1))
				--First;
		}

		int Previous(int Index) const
		{
			if (Index < First)
				return Index;
			return Index < First + Added ? -1 : Index - Added + Removed;
		}
	};

	struct TListContent
	{
		bool HasAnnotations = false, HasDisabled = false;

		bool Disabled(int Row) const
		{
			return HasDisabled && Row >= 0 && static_cast<size_t>(Row) < Items.GetCount() && !Items.Get(Row).Enabled;
		}

		bool Navigable(std::string_view Key) const
		{
			const auto I = Index.Items.find(Key);
			return I != Index.Items.end() && Items.Get(I->second).Enabled;
		}

		TListColumnCollection Columns;
		TListItemCollection Items;
		TListGroupCollection Groups;
		std::size_t ProjectedGroups = 0;
		TListDataIndex Index;
		std::vector<LPARAM> Cookies = std::vector<LPARAM>(0);
		std::shared_ptr<const TListAccessibleMembers> Accessible;
	};

	struct TListAnchor
	{
		std::string Key;
		RECT Bounds{};
	};

	struct TListReportOptions
	{
		bool OwnerData = false;
		bool AllowColumnReorder = false;
		bool HeaderTabStop = false;
		bool LabelTips = false;
		bool HideSelection = false;
		bool CheckBoxes = false;
		bool operator==(const TListReportOptions&) const = default;
	};

	// Sorted half-open ranges. Touching ranges always coalesce, including single-row notifications.
	struct TListRowSelection
	{
		std::vector<TListSelectionRange> Ranges;

		bool operator==(const TListRowSelection&) const = default;

		void Append(int Row)
		{
			if (!Ranges.empty() && Ranges.back().End == Row)
				++Ranges.back().End;
			else
				Ranges.push_back({ Row, Row + 1 });
		}

		void Set(int First, int End, bool Selected)
		{
			auto It = std::ranges::lower_bound(Ranges, First, {}, &TListSelectionRange::End);
			if (Selected)
			{
				if (It == Ranges.end() || It->First > End)
				{
					Ranges.insert(It, { First, End });
					return;
				}
				const auto After = std::ranges::upper_bound(It, Ranges.end(), End, {}, &TListSelectionRange::First);
				It->First = std::min(It->First, First);
				It->End = std::max(std::prev(After)->End, End);
				Ranges.erase(std::next(It), After);
				return;
			}
			if (It != Ranges.end() && It->First < First)
			{
				const int OldEnd = std::exchange(It->End, First);
				++It;
				if (OldEnd > End)
				{
					Ranges.insert(It, { End, OldEnd });
					return;
				}
			}
			const auto After = std::ranges::upper_bound(It, Ranges.end(), End, {}, &TListSelectionRange::End);
			if (After != Ranges.end() && After->First < End)
				After->First = End;
			Ranges.erase(It, After);
		}

		void Truncate(int Count) noexcept
		{
			while (!Ranges.empty() && Ranges.back().First >= Count)
				Ranges.pop_back();
			if (!Ranges.empty())
				Ranges.back().End = std::min(Count, Ranges.back().End);
		}

		int Adjacent(int Row, bool Next) const
		{
			if (Next)
			{
				const auto It = std::ranges::upper_bound(Ranges, Row + 1, {}, &TListSelectionRange::End);
				return It == Ranges.end() ? -1 : std::max(Row + 1, It->First);
			}
			const auto It = std::ranges::lower_bound(Ranges, Row, {}, &TListSelectionRange::First);
			return It == Ranges.begin() ? -1 : std::min(Row, std::prev(It)->End) - 1;
		}

		int Count() const
		{
			int Total = 0;
			for (const auto& R : Ranges)
				Total += R.End - R.First;
			return Total;
		}

		std::vector<int> Rows() const
		{
			std::vector<int> Rows;
			Rows.reserve(Count());
			for (const auto& R : Ranges)
			{
				for (int Row = R.First; Row < R.End; ++Row)
					Rows.push_back(Row);
			}
			return Rows;
		}
	};

	struct TListViewState : TListReportOptions
	{
		std::weak_ptr<const TNativePaintLifetime> FailedPaint;
		TNativePaintLease Painting;
		TComponentRef<TListView> Self;
		std::shared_ptr<const TListContent> Content;
		TComponentRef<TImageList> Images[2];
		std::shared_ptr<TImageProjection> Leases[2];
		std::shared_ptr<TImageProjection> InstalledLeases[2];
		std::shared_ptr<const TListViewSelection> Current = std::make_shared<const TListViewSelection>();
		std::string ConfiguredSelected = TListDataDefaults::EmptyKey, ConfiguredFocused = TListDataDefaults::EmptyKey, Activated = "", Dragged = "",
					SelectionMark = "", PendingActivation = "";
		std::optional<TListViewSelectionChangeContext> InputContext, NotificationContext;
		std::vector<unsigned char> Collapsed = std::vector<unsigned char>(0);
		std::uint64_t Revision = 0;
		LPARAM NextCookie = 1;
		LPARAM EditingCookie = 0;
		int EditingRow = -1;
		int RefusedFocus = -1;
		bool ReadOnly = true;
		unsigned DispatchDepth = 0, Batch = 0;
		bool Quiet = false, Activate = false, Background = false, PrimaryInput = false, RedrawDisabled = false;
		std::uint64_t Requested = 0, Reconciled = 0;
		std::exception_ptr ProjectionFailure;
		std::optional<std::uint64_t> RetiredFailureRevision;
		bool InputRetirementPending = false;
		std::optional<TListAnchor> AnchorBaseline, PendingAnchor;
		bool AnchorStarted = false;
		HWND Header = nullptr;
		TAccessiblePartId AccessibleHeader;
		std::shared_ptr<TNativeAccessibleOwnedWindow> AccessibleHeaderWindow;
		unsigned HeaderInputDepth = 0;
		int PendingWidth = -1;
		int PendingOrder = -1;

		struct TRowRange
		{
			int First, End;
			TAccessiblePartId Base;
		};

		std::vector<TRowRange> AccessibleRows;
		size_t AccessibleStride = 0;

		struct TReportMetrics
		{
			std::vector<RECT> Columns;
			int RowHeight = 0, FirstY = 0, Width = 0;
		} ReportMetrics;

		int PendingActivationRow = -1, ActivatedRow = -1;
		std::uint64_t VirtualDomain = 0, SelectionWrite = 0;
		int VirtualCount = 0;
		int VirtualFocus = -1;
		int ContextRow = -1;
		TListRowSelection VirtualSelection;
		std::vector<int> ColumnOrder;
		std::optional<TListColumnCollection> InstalledColumns{ TListColumnCollection{} };
		std::vector<int> ExactColumnPixels;
		std::optional<TDpi> ExactColumnDpi;
		std::unordered_set<std::string> CheckedKeys;
		TEvent<TListDataArgs&> OnData;
		TEvent<TListFindArgs&> OnDataFind;
		TEvent<int, int> OnDataHint;
		TEvent<int, int, bool> OnRowSelectionChange;
		TEvent<int> OnColumnClick;
		TEvent<int, TPixelPoint> OnColumnRightClick;
		TListItemDragMode ItemDragMode = TListItemDragMode::Manual;
		TDropMode DropMode = TDropMode::Insert;
		std::shared_ptr<TListItemTracking> ItemTracking;
		std::optional<RECT> InsertLine;
		TEvent<TListColumnReorder&> OnColumnReordering;
		TEvent<int> OnColumnDragged;
		TEvent<int, int> OnColumnWidthChanged;
		TEvent<int, bool> OnItemChecked;
		TEvent<TListLabelEdit&> OnEditing, OnEdited;

		void ResizeVirtualRows(TListView& C, int Count)
		{
			++VirtualDomain;
			VirtualCount = Count;
			if (VirtualFocus >= Count)
				VirtualFocus = -1;
			VirtualSelection.Truncate(Count);
			while (!AccessibleRows.empty() && AccessibleRows.back().End > Count)
			{
				auto& Range = AccessibleRows.back();
				const auto End = Range.Base + (Range.End - Range.First) * AccessibleStride;
				Range.End = (std::max)(Count, Range.First);
				const auto First = Range.Base + (Range.End - Range.First) * AccessibleStride;
				if (Range.First == Range.End)
					AccessibleRows.pop_back();
				TNativeAccessibilityAccess::RetirePartRange(C, First, End);
			}
		}

		explicit TListViewState(TListView& C)
			: Self(C)
			, AccessibleHeader(TAccessibilityAccess::NewPartId(C))
			, OnData(C)
			, OnDataFind(C)
			, OnDataHint(C)
			, OnRowSelectionChange(C)
			, OnColumnClick(C)
			, OnColumnRightClick(C)
			, OnColumnReordering(C)
			, OnColumnDragged(C)
			, OnColumnWidthChanged(C)
			, OnItemChecked(C)
			, OnEditing(C)
			, OnEdited(C)
		{
		}
	};

	std::shared_ptr<const TListAccessibleMembers> TListViewAccessibilityAccess::Members(const TListView& C)
	{
		C.GetContext().CheckThread();
		return C.List_->Content->Accessible;
	}

	TAccessiblePartId TListViewAccessibilityAccess::Header(const TListView& C)
	{
		C.GetContext().CheckThread();
		return C.List_->AccessibleHeader;
	}

	std::shared_ptr<TNativeAccessibleOwnedWindow> TListViewAccessibilityAccess::HeaderWindow(const TListView& C)
	{
		C.GetContext().CheckThread();
		return C.List_->AccessibleHeaderWindow;
	}

	std::uint64_t TListViewAccessibilityAccess::Revision(const TListView& C)
	{
		C.GetContext().CheckThread();
		return C.List_->Revision;
	}

	std::shared_ptr<const TListViewSelection> TListViewAccessibilityAccess::Selection(const TListView& C)
	{
		C.GetContext().CheckThread();
		return C.List_->Current;
	}

	int TListViewAccessibilityAccess::ItemGroup(const TListView& C, std::size_t Index)
	{
		C.GetContext().CheckThread();
		return C.List_->Content->Index.ItemGroups.at(Index);
	}

	int TListViewAccessibilityAccess::ItemIndex(const TListView& C, std::string_view Key)
	{
		C.GetContext().CheckThread();
		const auto Found = C.List_->Content->Index.Items.find(Key);
		return Found == C.List_->Content->Index.Items.end() ? -1 : static_cast<int>(Found->second);
	}

	// A range reserves identities, not providers or data. Appending rows preserves earlier identities.
	TAccessiblePartId TListViewAccessibilityAccess::VirtualPart(TListView& C, int Row, int Column)
	{
		auto& S = *C.List_;
		const auto Stride = S.Content->Columns.GetCount() + 1;
		if (!S.OwnerData || Row < 0 || Row >= S.VirtualCount || Column < -1 || static_cast<size_t>(Column + 1) >= Stride)
			throw std::out_of_range("Virtual list part is unavailable.");
		if (S.AccessibleStride != Stride)
		{
			S.AccessibleRows.clear();
			S.AccessibleStride = Stride;
		}
		const int First = S.AccessibleRows.empty() ? 0 : S.AccessibleRows.back().End;
		if (Row >= First)
		{
			const auto Base = TAccessibilityAccess::NewPartId(C, (S.VirtualCount - First) * Stride);
			S.AccessibleRows.push_back({ First, S.VirtualCount, Base });
		}
		const auto It = std::lower_bound(S.AccessibleRows.begin(), S.AccessibleRows.end(), Row,
			[](const auto& Range, int Index)
			{
				return Range.End <= Index;
			});
		return It->Base + (Row - It->First) * Stride + (Column + 1);
	}

	TListAccessiblePart TListViewAccessibilityAccess::Part(TListView& C, TAccessiblePartId Id)
	{
		const auto& S = *C.List_;
		if (const auto It = S.Content->Accessible->Parts.find(Id); It != S.Content->Accessible->Parts.end())
			return It->second;
		if (S.OwnerData && S.AccessibleStride == S.Content->Columns.GetCount() + 1)
		{
			auto It = std::upper_bound(S.AccessibleRows.begin(), S.AccessibleRows.end(), Id,
				[](TAccessiblePartId Value, const auto& Range)
				{
					return Value < Range.Base;
				});
			if (It != S.AccessibleRows.begin())
			{
				--It;
				const auto Offset = Id - It->Base;
				const auto Row = Offset / S.AccessibleStride;
				if (Row < static_cast<size_t>(It->End - It->First))
				{
					const auto Slot = Offset % S.AccessibleStride;
					return { Slot ? TListAccessiblePartKind::Cell : TListAccessiblePartKind::Item, It->First + Row, Slot ? Slot - 1 : 0 };
				}
			}
		}
		throw std::out_of_range("The accessible ListView member is unavailable.");
	}

	bool TListViewAccessibilityAccess::Selected(const TListView& C, int Row)
	{
		if (C.GetHandle() && TWidgetAccess::State(C)->Suppression)
			return (ListView_GetItemState(C.GetHandle(), Row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
		return C.List_->VirtualSelection.Adjacent(Row - 1, true) == Row;
	}

	LPARAM TListViewAccessibilityAccess::ItemCookie(const TListView& C, std::size_t Index)
	{
		C.GetContext().CheckThread();
		return C.List_->Content->Cookies.at(Index);
	}

	std::shared_ptr<const TListAccessibleMembers> PrepareListAccessibleMembers(
		TListView& C, const TListContent& Data, const TListContent* Old, bool Report)
	{
		const auto Previous = Old ? Old->Accessible : std::shared_ptr<const TListAccessibleMembers>{};
		bool SameGroups = Old && Data.ProjectedGroups == Old->ProjectedGroups;
		if (SameGroups)
			for (std::size_t I = 0; I < Data.ProjectedGroups; ++I)
				if (Data.Groups.Get(I).Key != Old->Groups.Get(I).Key)
				{
					SameGroups = false;
					break;
				}
		if (Previous && Previous->Report == Report && Data.Cookies == Old->Cookies && Data.Columns.GetCount() == Old->Columns.GetCount() &&
			SameGroups)
			return Previous;
		auto Result = std::make_shared<TListAccessibleMembers>();
		Result->Report = Report;
		const auto Rows = Data.Items.GetCount(), Columns = Data.Columns.GetCount(), Groups = Data.ProjectedGroups;
		const auto Maximum = Result->Cells.max_size();
		if (Report && Columns && Rows > Maximum / Columns)
			throw std::length_error("List accessibility cell extent is too large.");
		const auto Cells = Report ? Rows * Columns : 0;
		if (Columns > SIZE_MAX - Groups || Columns + Groups > SIZE_MAX - Rows || Columns + Groups + Rows > SIZE_MAX - Cells)
			throw std::length_error("List accessibility membership extent is too large.");
		Result->Columns.reserve(Columns);
		Result->Groups.reserve(Groups);
		Result->Items.reserve(Rows);
		Result->Cells.reserve(Cells);
		Result->Parts.reserve(Columns + Groups + Rows + Cells);
		if (Columns + Groups + Rows + Cells >= Result->Published.max_size())
			throw std::length_error("List accessibility published extent is too large.");
		Result->Published.reserve(1 + Columns + Groups + Rows + Cells);
		Result->Published.push_back(TListViewAccessibilityAccess::Header(C));
		const auto Add = [&](TAccessiblePartId Part, TListAccessiblePartKind Kind, std::size_t Index, std::size_t Column = 0)
		{
			Result->Parts.emplace(Part, TListAccessiblePart{ Kind, Index, Column });
			Result->Published.push_back(Part);
			return Part;
		};
		for (std::size_t I = 0; I < Columns; ++I)
		{
			const auto Part = Previous && I < Previous->Columns.size() ? Previous->Columns[I] : TAccessibilityAccess::NewPartId(C);
			Result->Columns.push_back(Add(Part, TListAccessiblePartKind::Column, I));
		}
		for (std::size_t I = 0; I < Groups; ++I)
		{
			TAccessiblePartId Part = 0;
			if (Previous && Old->ProjectedGroups)
				if (const auto Found = Old->Index.Groups.find(Data.Groups.Get(I).Key); Found != Old->Index.Groups.end())
					Part = Previous->Groups[Found->second];
			if (!Part)
				Part = TAccessibilityAccess::NewPartId(C);
			Result->Groups.push_back(Add(Part, TListAccessiblePartKind::Group, I));
		}
		for (std::size_t I = 0; I < Rows; ++I)
		{
			std::optional<std::size_t> Before;
			if (Previous)
				if (const auto Found = Old->Index.Items.find(Data.Items.Get(I).Key);
					Found != Old->Index.Items.end() && Data.Cookies[I] == Old->Cookies[Found->second])
					Before = Found->second;
			const auto Part = Before ? Previous->Items[*Before] : TAccessibilityAccess::NewPartId(C);
			Result->Items.push_back(Add(Part, TListAccessiblePartKind::Item, I));
			if (Report)
				for (std::size_t Column = 0; Column < Columns; ++Column)
				{
					const auto Cell = Before && Previous->Report && Column < Previous->Columns.size()
						? Previous->Cells[*Before * Previous->Columns.size() + Column]
						: TAccessibilityAccess::NewPartId(C);
					Result->Cells.push_back(Add(Cell, TListAccessiblePartKind::Cell, I, Column));
				}
		}
		return Result;
	}

	std::array<const void*, 4> TCollectionAccess::ImageOwnership(const TListView& C)
	{
		const auto& S = *C.List_;
		return { S.Leases[0].get(), S.InstalledLeases[0].get(), S.InstalledLeases[0] ? S.InstalledLeases[0]->Handle : nullptr,
			S.Leases[0] ? S.Leases[0]->Handle : nullptr };
	}

	struct TCollectionAccess::TListStamp
	{
		TComponentRef<TListView> Self;
		std::shared_ptr<TListViewState> State;
		std::shared_ptr<TWidgetState> Widget;
		std::shared_ptr<const TListContent> Data;
		HWND Window;
		std::uint64_t Generation, Revision, NativeGeneration, VirtualDomain;
		std::optional<TDpi> Dpi;
		TComponentRef<TImageList> Images[2];
		std::shared_ptr<TImageState> ImageStates[2];
		std::shared_ptr<TImageProjection> Leases[2];
		std::uint64_t ImageRevisions[2]{};

		explicit TListStamp(TListView& C)
			: Self(C)
			, State(C.List_)
			, Widget(C.Widget_)
			, Data(State->Content)
			, Window(C.GetHandle())
			, Generation(Widget->Generation)
			, Revision(State->Revision)
			, NativeGeneration(C.NativeGeneration_)
			, VirtualDomain(State->VirtualDomain)
			, Dpi(C.GetWindowDpi())
		{
			for (unsigned I = 0; I < 2; ++I)
			{
				Images[I] = State->Images[I];
				Leases[I] = State->Leases[I];
				if (auto* Source = Images[I].Get())
				{
					ImageStates[I] = Source->State_;
					ImageRevisions[I] = Source->State_->Revision;
				}
			}
		}

		bool NativeCurrent() const
		{
			return Self && Self.Get()->List_ == State && Self.Get()->GetHandle() == Window && Self.Get()->NativeGeneration_ == NativeGeneration;
		}

		// Native rows and groups belong to this window and row model. Display callbacks may update images independently.
		bool NativeModelCurrent() const
		{
			return NativeCurrent() && State->VirtualDomain == VirtualDomain && (State->OwnerData || State->Revision == Revision);
		}

		std::optional<LRESULT> SendNative(UINT Message, WPARAM W = 0, LPARAM L = 0) const
		{
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			const auto Result = CallbackSendMessage(Window, Message, W, L);
			if (!NativeModelCurrent())
				return {};
			return Result;
		}

		bool Current() const
		{
			const auto* C = Self.Get();
			if (!C || C->List_ != State || C->Widget_ != Widget || C->GetHandle() != Window || C->GetWindowDpi() != Dpi ||
				Widget->Generation != Generation || State->Revision != Revision || State->Content != Data)
				return false;
			for (unsigned I = 0; I < 2; ++I)
				if (State->Images[I].GetIdentity() != Images[I].GetIdentity() || State->Leases[I] != Leases[I] ||
					(ImageStates[I] && !TImageAccess::Current(Images[I], ImageStates[I], ImageRevisions[I])))
					return false;
			return true;
		}

		void Require() const
		{
			if (!Current())
				throw std::logic_error("List operation was superseded.");
		}

		std::optional<LRESULT> Send(UINT M, WPARAM W = 0, LPARAM L = 0) const
		{
			// A synchronous native operation returns its callback failure to its caller.
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			const bool Installing = M == LVM_SETIMAGELIST && (W == LVSIL_SMALL || W == LVSIL_NORMAL);
			const unsigned Slot = W == LVSIL_SMALL ? 0u : 1u;
			const auto Previous = Installing ? State->InstalledLeases[Slot] : std::shared_ptr<TImageProjection>{};
			std::optional<TListImageDelivery> Delivery;
			if (Installing)
			{
				if (TListImageDelivery::Pending(*Self.Get(), Window, NativeGeneration, State, W))
					return LRESULT{ 0 };
				Delivery.emplace(*Self.Get(), Window, NativeGeneration, State, M, W, reinterpret_cast<HIMAGELIST>(L), Leases[Slot]);
			}
			const auto Result = CallbackSendMessage(Window, M, W, L);
			if (Installing && NativeCurrent())
			{
				const auto Actual = reinterpret_cast<HIMAGELIST>(CallbackSendMessage(Window, LVM_GETIMAGELIST, W, 0));
				if (!NativeCurrent())
					return {};
				if (Actual == (Leases[Slot] ? Leases[Slot]->Handle : nullptr))
					State->InstalledLeases[Slot] = Leases[Slot];
				else if (Actual == (Previous ? Previous->Handle : nullptr))
					State->InstalledLeases[Slot] = Previous;
				else if (Actual != (State->InstalledLeases[Slot] ? State->InstalledLeases[Slot]->Handle : nullptr))
					throw std::runtime_error("Native list image owner differs.");
				if (Current() && Actual != reinterpret_cast<HIMAGELIST>(L))
					throw std::runtime_error("Native list image binding differs.");
			}
			if (!Current())
				return {};
			return Result;
		}

		std::optional<LRESULT> Query(UINT M, WPARAM W = 0, LPARAM L = 0) const
		{
			TWidgetSuppression Quiet(Widget);
			return Send(M, W, L);
		}
	};

	LRESULT TListViewAccessibilityAccess::Query(TListView& C, HWND Window, UINT Message, WPARAM W, LPARAM L)
	{
		const TCollectionAccess::TListStamp Stamp(C);
		TWidgetSuppression Quiet(Stamp.Widget);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const auto Result = CallbackSendMessage(Window, Message, W, L);
		if (!Stamp.Current())
			throw TNativeAccessibleUnavailable{};
		return Result;
	}

	namespace
	{
		using TListStamp = TCollectionAccess::TListStamp;
		bool NativeListWidths(const TListStamp& Stamp);

		template<class F>
		void ProjectListViewStep(const TListStamp& Stamp, const TViewRetirement& Retirement, F&& Project)
		{
			try
			{
				Project();
			}
			catch (...)
			{
				if (!Stamp.Current())
					return;
				Stamp.State->RetiredFailureRevision = Stamp.Revision;
				TDeferredAccess::Retire(Retirement);
				throw;
			}
		}

		int ListIndex(const TListContent& Data, std::string_view Key)
		{
			const auto Found = Data.Index.Items.find(Key);
			return Found == Data.Index.Items.end() ? -1 : static_cast<int>(Found->second);
		}

		int ListGroupIndex(const TListContent& Data, std::size_t Item)
		{
			return Data.Index.ItemGroups.at(Item);
		}

		void ListResult(bool Result, const char* Operation)
		{
			if (!Result)
				throw std::runtime_error(Operation);
		}
	}

	std::optional<TListAnchor> TCollectionAccess::CaptureListAnchor(TListView& C)
	{
		const TListStamp Stamp(C);
		if (!Stamp.Window || !Stamp.Data->Items.GetCount())
			return {};
		// Group headers can occupy the entire viewport. Only visible items can anchor a rebuild.
		const auto Top =
			Stamp.Data->ProjectedGroups ? Stamp.Query(LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_VISIBLEONLY) : Stamp.Query(LVM_GETTOPINDEX);
		if (!Top)
			Stamp.Require();
		if (*Top < 0 || static_cast<std::size_t>(*Top) >= Stamp.Data->Items.GetCount())
			return {};
		TListAnchor Anchor{ Stamp.Data->Items.Get(static_cast<std::size_t>(*Top)).Key, {} };
		const auto Bounds = C.GetItemRect(Anchor.Key);
		Stamp.Require();
		if (!Bounds)
			return {};
		Anchor.Bounds = Dcl::Detail::PixelBoundsToRect(*Bounds);
		return Anchor;
	}

	void TCollectionAccess::BeginList(TListView& C, bool Explicit)
	{
		const auto S = C.List_;
		if (S->Batch == UINT_MAX)
			throw std::overflow_error("List update depth exhausted.");
		if (!S->Batch && Explicit)
		{
			auto Baseline = CaptureListAnchor(C);
			S->AnchorBaseline = std::move(Baseline);
			S->AnchorStarted = false;
			S->PendingAnchor.reset();
		}
		if (!S->Batch && C.Handle_)
		{
			const TListStamp Stamp(C);
			TWidgetSuppression Quiet(Stamp.Widget);
			Stamp.Send(WM_SETREDRAW, FALSE);
			S->RedrawDisabled = true;
		}
		++S->Batch;
	}

	void TCollectionAccess::EndList(TListView& C)
	{
		const auto S = C.List_;
		if (!S->Batch)
			throw std::logic_error("Unmatched list update end.");
		if (--S->Batch)
			return;
		auto Error = std::exchange(S->ProjectionFailure, {});
		auto Anchor = std::move(S->PendingAnchor);
		S->AnchorBaseline.reset();
		S->PendingAnchor.reset();
		S->AnchorStarted = false;
		const TListStamp Completion(C);
		try
		{
			if (S->RedrawDisabled)
			{
				S->RedrawDisabled = false;
				if (C.Handle_)
				{
					const TListStamp Stamp(C);
					TWidgetSuppression Quiet(Stamp.Widget);
					if (Stamp.Send(WM_SETREDRAW, TRUE))
					{
						const bool Visible =
							C.GetMode() == TCreationMode::Design ? DesignProjectionVisible(C.GetClassIdentity(), C.Visible_) : C.Visible_;
						if (!Visible)
							ShowWindow(Stamp.Window, SW_HIDE);
						// Redraw restoration completes scrollbar geometry. The outer
						// update owns widths for that final client area.
						if (!Error && Stamp.Current() && !S->Batch)
						{
							const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
							const auto Retirement = TDeferredAccess::Capture(
								Root ? static_cast<TWinControl&>(*Root.Get()) : static_cast<TWinControl&>(C),
								C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
							ProjectListViewStep(Stamp, Retirement,
								[&]
								{
									NativeListWidths(Stamp);
								});
						}
						if (Stamp.Current() && !InvalidateRect(Stamp.Window, nullptr, FALSE))
							NativeError("List batch invalidation");
					}
				}
			}
		}
		catch (...)
		{
			if (!Error)
				Error = std::current_exception();
		}
		if (!Error && Completion.Current() && !S->Batch)
			try
			{
				RestoreListAnchor(C, std::move(Anchor));
			}
			catch (...)
			{
				Error = std::current_exception();
			}
		if (Error)
			std::rethrow_exception(Error);
	}

	namespace
	{
		struct TListBatch
		{
			TComponentRef<TListView> Self;
			bool Active = true;

			explicit TListBatch(TListView& C)
				: Self(C)
			{
				TCollectionAccess::BeginList(C);
			}

			void End()
			{
				Active = false;
				if (auto* C = Self.Get())
					TCollectionAccess::EndList(*C);
			}

			~TListBatch() noexcept
			{
				if (Active)
					if (auto* C = Self.Get())
						try
						{
							TCollectionAccess::EndList(*C);
						}
						catch (...)
						{
							TCollectionAccess::ReportDeferred(*C, std::current_exception());
						}
			}
		};
	}
