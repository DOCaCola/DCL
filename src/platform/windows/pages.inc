namespace Detail
{
	std::weak_ptr<const void> TLayoutTestAccess::PageStorage(const TPageControl& C)
	{
		C.GetContext().CheckThread();
		return C.Pages_;
	}

	std::weak_ptr<const void> TLayoutTestAccess::SheetStorage(const TTabSheet& C)
	{
		C.GetContext().CheckThread();
		return C.Sheet_;
	}

	// A page stack can also own components which do not participate in page membership.
	static TTabSheet* PageSheet(TComponent* Component)
	{
		return Component && Component->GetClassIdentity().IsA(TTabSheet::StaticIdentity()) ? static_cast<TTabSheet*>(Component) : nullptr;
	}

	struct TPageSheetState
	{
		explicit TPageSheetState(TTabSheet& Sheet)
			: OnShow(Sheet)
			, OnHide(Sheet)
		{
		}

		TEvent<> OnShow, OnHide;
		bool TabVisible = true;
		int ImageIndex = -1;
		TComponentRef<TPageControl> Control;
		TComponentRef<TWinControl> Focus;
		bool Changing = false;
	};

	struct TPageNativeReceipt
	{
		struct TEntry
		{
			TComponentRef<TTabSheet> Page;
			std::wstring Caption;
			int ImageIndex = -1;
			bool Seen = false;
		};

		std::uint64_t Revision = 0;
		std::vector<std::size_t> Headers;
		std::vector<TEntry> Entries;
		std::shared_ptr<const std::vector<TComponentRef<TTabSheet>>> Arrangement;
		std::vector<wchar_t> Text;
	};

	struct TPageState
	{
		TTabPosition Position = TTabPosition::Top;
		TComponentRef<TTabSheet> Presented;
		TComponentRef<TImageList> Images;
		std::optional<TNativeImageView> ImageView;
		std::vector<TComponentRef<TTabSheet>> Pages;
		std::shared_ptr<const std::vector<TComponentRef<TTabSheet>>> ArrangementPages =
			std::make_shared<const std::vector<TComponentRef<TTabSheet>>>();
		std::shared_ptr<TPageNativeReceipt> CreationReceipt;

		TPageState()
			: Pages(0)
		{
		}

		TComponentRef<TTabSheet> Active;
		TComponentRef<TTabSheet> Configured;
		std::uint64_t Revision = 0;
		bool Arranging = false, ArrangementPending = false, NativeChangeApproved = false;
		std::uint64_t ArrangementRevision = 0;
		std::uint64_t NativeGateRevision = 0;
	};

	std::weak_ptr<const void> TLayoutTestAccess::PageCreationReceipt(const TPageControl& C)
	{
		C.GetContext().CheckThread();
		return C.Pages_->CreationReceipt;
	}

	struct TPreparedPages
	{
		std::optional<std::vector<TComponentRef<TTabSheet>>> Order;
		std::shared_ptr<const std::vector<TComponentRef<TTabSheet>>> ArrangementPages;
		std::vector<TLayoutAccess::TPreparedChange> Layouts;

		struct TSize
		{
			TComponentRef<TWinControl> Control;
			std::shared_ptr<TResizeStorage> Storage;
		};

		std::vector<TSize> Sizes;
		TComponentRef<TTabSheet> Active, Configured, Previous, Added, CaptionPage;
		std::wstring Caption;
		std::vector<TComponentRef<TTabSheet>> Removed;
		std::unordered_set<TComponentId> RemovedIds;
		std::vector<TComponentRef<TWinControl>> Retiring;
		std::uint64_t Revision = 0, WidgetGeneration = 0;
	};

	struct TPageCompletion
	{
		TComponentRef<TPageControl> Owner;
		TComponentRef<TTabSheet> Candidate, Previous;
		std::uint64_t Revision = 0;
		bool MoveFocus = false, HeaderFocus = false, User = false;
		std::optional<TNativeAccessibleSource> Source;
		std::shared_ptr<TPreparedPages> Plan;
	};

	namespace
	{
		std::size_t PageIndex(const TPageState& S, TComponentId Id)
		{
			for (std::size_t I = 0; I < S.Pages.size(); ++I)
				if (S.Pages[I].GetIdentity() == Id)
					return I;
			throw std::invalid_argument("Page is outside this page control.");
		}

		LRESULT HeaderIndex(const TPageState& State, TComponentRef<TTabSheet> Sheet)
		{
			LRESULT Index = 0;
			for (const auto& Page : State.Pages)
				if (Page.Get()->GetTabVisible())
				{
					if (Page.GetIdentity() == Sheet.GetIdentity())
						return Index;
					++Index;
				}
			return -1;
		}

		TComponentRef<TTabSheet> FindHeader(const TPageState& State, std::size_t Start, bool Forward, bool Wrap = false)
		{
			const auto Count = State.Pages.size();
			for (std::size_t Step = 0; Step < Count; ++Step)
			{
				if (!Wrap && (Forward ? Start + Step >= Count : Step > Start))
					break;
				const auto& Page = State.Pages[(Forward ? Start + Step : Start + Count - Step) % Count];
				if (Page.Get()->GetTabVisible() && Page.Get()->GetEnabled())
					return Page;
			}
			return {};
		}

		template<class TCurrent>
		TComponentRef<TTabSheet> NativePageReference(TPageControl& Control, LRESULT Index, const TCurrent& Current)
		{
			if (Index < 0)
				return {};
			TCITEMW Item{};
			Item.mask = TCIF_PARAM;
			const auto Found = SendMessageW(Control.GetHandle(), TCM_GETITEMW, static_cast<WPARAM>(Index), reinterpret_cast<LPARAM>(&Item));
			if (!Current() || !Found)
				return {};
			return TPageAccessibilityAccess::FromNativeId(Control, static_cast<TComponentId>(Item.lParam));
		}

		struct TSheetChange
		{
			TPageSheetState& State;
			bool Previous;

			explicit TSheetChange(TPageSheetState& S)
				: State(S)
				, Previous(S.Changing)
			{
				State.Changing = true;
			}

			~TSheetChange()
			{
				State.Changing = Previous;
			}
		};

		void ValidatePageCaption(std::wstring_view Text)
		{
			TControl::ValidateCaption(Text);
			if (Text.find_first_of(L"\r\n") != Text.npos)
				throw std::invalid_argument("Tab caption requires single-line text.");
		}

		std::shared_ptr<TPageNativeReceipt> PreparePageReceipt(const TPageState& State)
		{
			auto Result = std::make_shared<TPageNativeReceipt>();
			Result->Revision = State.Revision;
			Result->Arrangement = std::make_shared<const std::vector<TComponentRef<TTabSheet>>>(State.Pages);
			Result->Entries.reserve(State.Pages.size());
			Result->Headers.reserve(State.Pages.size());
			std::size_t Longest = 0;
			for (const auto& Ref : State.Pages)
			{
				auto* Page = Ref.Get();
				if (!Page)
					throw std::out_of_range("The page projection source is unavailable.");
				std::wstring Caption(Page->GetLocalCaption());
				Longest = std::max(Longest, Caption.size());
				if (Page->GetTabVisible())
					Result->Headers.push_back(Result->Entries.size());
				Result->Entries.push_back({ Ref, std::move(Caption), Page->GetImageIndex() });
			}
			Result->Text.resize(Longest + 2);
			return Result;
		}

		struct TPageProjectionFrame
		{
			inline static thread_local TPageProjectionFrame* Current = nullptr;
			TPageProjectionFrame* Previous = Current;
			TComponentRef<TPageControl> Owner;
			HWND Window;
			std::uint64_t Native;
			bool Pending = false;
			std::vector<TPageCompletion> Completions;
			TWidgetSuppression Quiet;

			TPageProjectionFrame(TPageControl& C, const std::shared_ptr<TWidgetState>& Widget)
				: Owner(C)
				, Window(C.GetHandle())
				, Native(TNativeAccessibilityAccess::Generation(C))
				, Quiet(Widget)
			{
				Current = this;
			}

			~TPageProjectionFrame()
			{
				Current = Previous;
			}

			bool NativeCurrent() const
			{
				const auto* C = Owner.Get();
				return C && C->GetHandle() == Window && TNativeAccessibilityAccess::Generation(*C) == Native;
			}

			static TPageProjectionFrame* Find(TPageControl& C)
			{
				for (auto* Frame = Current; Frame; Frame = Frame->Previous)
					if (Frame->Owner.GetIdentity() == C.GetIdentity() && Frame->Window == C.GetHandle() &&
						Frame->Native == TNativeAccessibilityAccess::Generation(C))
						return Frame;
				return nullptr;
			}

			static bool Defer(TPageControl& C)
			{
				if (auto* Frame = Find(C))
				{
					Frame->Pending = true;
					return true;
				}
				return false;
			}
		};
	}

	std::shared_ptr<TPreparedPages> TCollectionAccess::PreparePages(TPageControl& C, TComponentRef<TTabSheet> Active,
		TComponentRef<TTabSheet> Configured, TTabSheet* Added, TTabSheet* Removed, TTabSheet* CaptionPage, const std::wstring* Caption,
		std::span<const TComponentRef<TTabSheet>> RemovedPages, std::optional<std::vector<TComponentRef<TTabSheet>>> Order)
	{
		if (C.Pages_->Revision == UINT64_MAX)
			throw std::overflow_error("Page revision exhausted.");
		if (C.Widget_->Generation == UINT64_MAX)
			throw std::overflow_error("Page widget generation exhausted.");
		if (auto* Frame = TPageProjectionFrame::Find(C))
			ReserveAppendCapacity(Frame->Completions);
		const auto S = C.Pages_;
		auto P = std::make_shared<TPreparedPages>();
		P->Revision = S->Revision;
		P->WidgetGeneration = C.Widget_->Generation + 1;
		P->Order = std::move(Order);
		P->Active = Active;
		P->Configured = Configured;
		P->Previous = S->Active;
		if (Added)
		{
			if (Added->Parent_ || Added->Sheet_->Control)
				throw std::invalid_argument("Adopted sheet must be unmanaged and unparented.");
			Added->ValidateVisualParent(&C);
			TPopupAccess::ValidateParent(*Added, &C);
			Added->ValidateControlId(Added->ControlId_, &C);
			ReserveAppendCapacity(C.Controls_);
			ReserveAppendCapacity(C.NativeState_->TabList);
			ReserveAppendCapacity(S->Pages);
			P->Added = TComponentRef<TTabSheet>(*Added);
			P->Caption = Added->GetLocalCaption();
		}
		P->Removed.assign(RemovedPages.begin(), RemovedPages.end());
		if (Removed)
			P->Removed.emplace_back(*Removed);
		P->RemovedIds.reserve(P->Removed.size());
		for (const auto& Ref : P->Removed)
			P->RemovedIds.insert(Ref.GetIdentity());
		if (P->RemovedIds.contains(P->Configured.GetIdentity()))
			P->Configured = {};
		if (P->RemovedIds.contains(P->Active.GetIdentity()))
		{
			TComponentRef<TTabSheet> Last, Following, Fallback;
			bool Reached = false;
			for (const auto& Ref : S->Pages)
			{
				if (Ref.GetIdentity() == P->Active.GetIdentity())
					Reached = true;
				if (P->RemovedIds.contains(Ref.GetIdentity()) || !Ref.Get()->AvailableForNavigation())
					continue;
				Fallback = Ref;
				if (C.HasPageTabs() && !Ref.Get()->GetTabVisible())
					continue;
				Last = Ref;
				if (Reached && !Following)
					Following = Ref;
			}
			P->Active = Following ? Following : (Last ? Last : Fallback);
		}
		if (CaptionPage)
		{
			P->CaptionPage = TComponentRef<TTabSheet>(*CaptionPage);
			P->Caption = *Caption;
		}
		const bool Membership = Added || !P->Removed.empty() || P->Order.has_value();
		P->ArrangementPages = S->ArrangementPages;
		if (Membership && (C.Handle_ || C.GetMode() == TCreationMode::Design))
		{
			auto Receipt = std::make_shared<std::vector<TComponentRef<TTabSheet>>>();
			Receipt->reserve(S->Pages.size() + (Added ? 1 : 0) - P->Removed.size());
			const auto& Ordered = P->Order ? *P->Order : S->Pages;
			for (const auto& Ref : Ordered)
				if (!P->RemovedIds.contains(Ref.GetIdentity()))
					Receipt->push_back(Ref);
			if (Added)
				Receipt->push_back(P->Added);
			P->ArrangementPages = std::move(Receipt);
		}
		if (C.GetMode() == TCreationMode::Design)
		{
			P->Layouts.reserve(P->Removed.size() + 5);
			P->Layouts.push_back(TLayoutAccess::PrepareChange(C));
			std::unordered_set<TComponentId> Prepared;
			const auto Prepare = [&](TComponentRef<TTabSheet> Ref)
			{
				if (!Ref || !Prepared.insert(Ref.GetIdentity()).second)
					return;
				P->Layouts.push_back(TLayoutAccess::PrepareChange(*Ref.Get(), Ref.Get() == Added ? &C : nullptr));
			};
			Prepare(P->Added);
			Prepare(P->CaptionPage);
			Prepare(P->Previous);
			Prepare(P->Active);
			for (const auto& Ref : P->Removed)
				Prepare(Ref);
		}
		for (const auto& Plan : P->Layouts)
			for (const auto& Entry : Plan.Entries)
				if (std::none_of(P->Sizes.begin(), P->Sizes.end(),
						[&](const auto& E)
						{
							return E.Control.Get() == Entry.Control.Get();
						}))
				{
					auto* W = Entry.Control.Get();
					bool ContainsParent = false;
					for (TWinControl* Parent = &C; Parent; Parent = Parent->Parent_)
						if (Parent == W)
							ContainsParent = true;
					P->Sizes.push_back({ Entry.Control, TLayoutAccess::PrepareDesignSizes(*W, Added && ContainsParent ? Added : nullptr) });
				}
		if (P->Previous && P->Previous.GetIdentity() != P->Active.GetIdentity())
		{
			const auto PrepareRetirement = [&](auto&& Self, TWinControl& Control) -> void
			{
				P->Retiring.emplace_back(Control);
				if (Control.NativeOwner_)
					Control.NativeOwner_->PrepareRetirement(Control);
				if (Control.Widget_ && Control.Widget_->Generation == UINT64_MAX)
					throw std::overflow_error("Inactive page widget generation exhausted.");
				for (auto* Child : Control.Controls_)
					if (auto* Native = Child->WindowControl())
						Self(Self, *Native);
			};
			PrepareRetirement(PrepareRetirement, *P->Previous.Get());
		}
		if (P->Revision != S->Revision || P->WidgetGeneration - 1 != C.Widget_->Generation)
			throw std::logic_error("Page preparation was superseded.");
		return P;
	}

	void TCollectionAccess::PublishPages(TPageControl& C, TPreparedPages& P) noexcept
	{
		const auto S = C.Pages_;
		if (S->Revision != P.Revision || C.Widget_->Generation != P.WidgetGeneration - 1)
			std::terminate();
		for (const auto& Plan : P.Layouts)
			Plan.Install();
		for (const auto& E : P.Sizes)
			TLayoutAccess::CarrySizes(*E.Control.Get(), E.Storage);
		if (auto* Added = P.Added.Get())
		{
			Added->Sheet_->Control = TComponentRef<TPageControl>(C);
			Added->Parent_ = &C;
			C.Controls_.push_back(Added);
			C.NativeState_->TabList.push_back(Added);
			S->Pages.push_back(P.Added);
		}
		for (const auto& Ref : P.Removed)
			if (auto* Removed = Ref.Get())
			{
				Removed->Parent_ = nullptr;
				Removed->Visible_ = false;
				Removed->Sheet_->Control = {};
				Removed->Sheet_->Focus = {};
			}
		if (!P.Removed.empty())
		{
			std::erase_if(C.NativeState_->TabList,
				[&](const auto* Child)
				{
					return P.RemovedIds.contains(Child->GetIdentity());
				});
			std::erase_if(C.Controls_,
				[&](const auto* Control)
				{
					return P.RemovedIds.contains(Control->GetIdentity());
				});
			std::erase_if(S->Pages,
				[&](const auto& Ref)
				{
					return P.RemovedIds.contains(Ref.GetIdentity());
				});
		}
		if (P.Order)
			S->Pages.swap(*P.Order);
		S->Active = P.Active;
		S->Configured = P.Configured;
		++S->Revision;
		S->ArrangementPages = std::move(P.ArrangementPages);
		C.Widget_->Generation = P.WidgetGeneration;
		if (auto* Previous = P.Previous.Get(); Previous && Previous != P.Active.Get())
			Previous->Visible_ = false;
		if (auto* Added = P.Added.Get())
			Added->Visible_ = P.Added.GetIdentity() == P.Active.GetIdentity();
		if (auto* Current = P.Active.Get())
			Current->Visible_ = true;
	}

	void TCollectionAccess::ProjectPagesNoThrow(TPageControl& C) noexcept
	{
		if (!C.HandleAllocated())
			return;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const auto ProjectionRoot = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
		const auto Retirement =
			TDeferredAccess::Capture(ProjectionRoot ? static_cast<TWinControl&>(*ProjectionRoot.Get()) : static_cast<TWinControl&>(C),
				C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
		const auto Self = TComponentRef<TPageControl>(C);
		const auto Session = C.Session_;
		const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
		try
		{
			ProjectPages(C);
			if (!Self)
				return;
			C.ApplyZOrder(C.Controls_);
			C.Realign();
			if (Self && C.HandleAllocated())
				TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::Structure);
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			TDeferredAccess::Retire(Retirement);
			ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::ControlViews);
		}
	}

	std::shared_ptr<TPreparedPages> TCollectionAccess::PreparePageOrder(TWinControl& C, std::span<TControl* const> Order)
	{
		if (C.Kind_ != TWinControl::TNativeKind::PageControl)
			return {};
		auto& Control = static_cast<TPageControl&>(C);
		const auto S = Control.Pages_;
		std::vector<TComponentRef<TTabSheet>> Pages;
		Pages.reserve(Order.size());
		for (auto* Child : Order)
		{
			auto* Page = PageSheet(Child);
			if (Page && Page->Sheet_->Control.GetIdentity() == Control.GetIdentity())
				Pages.emplace_back(*Page);
		}
		auto Active = S->Active;
		if (Control.IsLoading() && !S->Configured)
			Active = TPageControl::InitialPage(Pages);
		const bool Same = Pages.size() == S->Pages.size() &&
			std::equal(Pages.begin(), Pages.end(), S->Pages.begin(),
				[](const auto& A, const auto& B)
				{
					return A.GetIdentity() == B.GetIdentity();
				});
		if (Same && Active.GetIdentity() == S->Active.GetIdentity())
			return {};
		return PreparePages(Control, Active, S->Configured, nullptr, nullptr, nullptr, nullptr, {}, std::move(Pages));
	}

	void TCollectionAccess::PublishPageOrder(TWinControl& C, const std::shared_ptr<TPreparedPages>& P) noexcept
	{
		if (P)
			PublishPages(static_cast<TPageControl&>(C), *P);
	}

	void TCollectionAccess::ProjectPageOrder(TWinControl& C, const std::shared_ptr<TPreparedPages>& P) noexcept
	{
		if (P)
			ProjectPagesNoThrow(static_cast<TPageControl&>(C));
	}

	void PreviewPages(std::span<const TComponentRef<TTabSheet>> Sheets)
	{
		std::vector<std::pair<TComponentRef<TPageControl>, std::shared_ptr<TPreparedPages>>> Plans;
		Plans.reserve(Sheets.size());
		for (const auto& Ref : Sheets)
		{
			auto* Sheet = Ref.Get();
			if (!Sheet || Sheet->GetMode() != TCreationMode::Design)
				throw std::invalid_argument("Preview navigation requires a live Design sheet.");
			const auto Control = Sheet->GetPageControl();
			auto* C = Control.Get();
			if (!C || C->GetMode() != TCreationMode::Design)
				throw std::invalid_argument("Preview sheet requires its Design Page Control.");
			if (std::any_of(Plans.begin(), Plans.end(),
					[&](const auto& P)
					{
						return P.first.GetIdentity() == Control.GetIdentity();
					}))
				throw std::invalid_argument("Duplicate preview Page Control.");
			if (C->GetActivePage().GetIdentity() == Ref.GetIdentity())
				continue;
			Plans.emplace_back(Control, TCollectionAccess::PreparePages(*C, Ref, C->Pages_->Configured));
		}
		for (const auto& [Control, Plan] : Plans)
			TCollectionAccess::PublishPages(*Control.Get(), *Plan);
		for (const auto& [Control, Plan] : Plans)
			TCollectionAccess::ProjectPagesNoThrow(*Control.Get());
	}

	bool TCollectionAccess::InputActive(const TWinControl& C)
	{
		for (auto* P = &C; P; P = P->Parent_)
			if (P->Sheet_ && P->Sheet_->Control)
			{
				const auto* Pages = P->Sheet_->Control.Get();
				if (Pages->Pages_->Active.Get() != P)
					return false;
			}
		return true;
	}

	SIZE TCollectionAccess::TabChrome(const TPageControl& C)
	{
		if (C.Handle_ && C.HasPageTabs())
		{
			RECT Body{};
			SendMessageW(C.Handle_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Body));
			return { Body.left - Body.right, Body.top - Body.bottom };
		}
		return { 0, 0 };
	}

	void TCollectionAccess::ArrangePages(TPageControl& C)
	{
		if (!C.Handle_)
			return;
		const auto S = C.Pages_;
		const auto Session = C.Session_;
		if (S->ArrangementRevision == UINT64_MAX)
			throw std::overflow_error("Page arrangement revision exhausted.");
		TLayoutAccess::RequestProjection(C);
		++S->ArrangementRevision;
		S->ArrangementPending = true;
		ProjectPageArrangement(C);
		TLayoutAccess::Drain(*Session);
	}

	void TCollectionAccess::ProjectPageArrangement(TPageControl& C)
	{
		if (!C.Handle_ || C.Pages_->Arranging || !C.Pages_->ArrangementPending)
			return;
		const auto Basis = TLayoutAccess::Basis(C);
		const auto S = C.Pages_;
		const auto Revision = S->Revision, Arrangement = S->ArrangementRevision;
		const auto Current = [&]
		{
			return TLayoutAccess::Current(Basis) && S->Revision == Revision && S->ArrangementRevision == Arrangement;
		};
		const auto Pages = S->ArrangementPages;
		S->ArrangementPending = false;
		S->Arranging = true;

		struct TArrange
		{
			bool& Value;

			~TArrange()
			{
				Value = false;
			}
		} Guard{ S->Arranging };

		try
		{
			RECT Body{};
			if (!GetClientRect(C.Handle_, &Body))
				NativeError("Page client bounds");
			const auto Minimum = C.GetMinimumClientPixelSize().value();
			if (Body.right < Minimum.Width || Body.bottom < Minimum.Height)
			{
				C.NativeState_->Status = TLayoutStatus::Overflow;
				return;
			}
			if (C.HasPageTabs())
				SendMessageW(C.Handle_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Body));
			if (!Current())
				return;
			const TPixelBounds Bounds{ Body.left, Body.top, Body.right - Body.left, Body.bottom - Body.top };
			for (const auto& Ref : *Pages)
				if (auto* Page = Ref.Get())
				{
					if (Page->NativeBounds_ != Bounds)
					{
						Page->ApplyNativePixelBounds(Bounds);
						if (!Current())
							return;
						Page = Ref.Get();
						if (!Page || Page->Sheet_->Control.Get() != &C)
							return;
						Page->NativeBounds_ = Bounds;
						TLayoutAccess::RequestProjection(*Page);
					}
				}
		}
		catch (...)
		{
			S->ArrangementPending = true;
			throw;
		}
	}

	void TCollectionAccess::ProjectPages(TPageControl& C, bool Initialize)
	{
		if (!C.Handle_)
			return;
		const bool Headers = C.HasPageTabs();
		if (TPageProjectionFrame::Defer(C))
			return;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		const auto W = C.Widget_;
		const auto S = C.Pages_;
		std::vector<TPageCompletion> Completions;
		{
			TPageProjectionFrame Frame(C, W);
			auto Initial = Initialize ? std::exchange(S->CreationReceipt, {}) : std::shared_ptr<TPageNativeReceipt>{};
			if (Initialize && C.Design_ && C.Design_->Building && !Initial)
				throw std::logic_error("Design page creation has no prepared native receipt.");
			try
			{
				if (Initialize && Headers)
				{
					if (S->Position != TTabPosition::Top)
						SetWindowTheme(Frame.Window, L"", L"");
					const auto Result = SendMessageW(Frame.Window, TCM_DELETEALLITEMS, 0, 0);
					if (!Frame.NativeCurrent())
						return;
					TreeResult(Result != FALSE, "Native page initialization failed.");
				}
				do
				{
					Frame.Pending = false;
					auto Receipt = Initial ? std::exchange(Initial, {}) : PreparePageReceipt(*S);
					const auto Revision = Receipt->Revision;
					if (Revision != S->Revision)
					{
						Frame.Pending = true;
						continue;
					}
					S->ArrangementPages = Receipt->Arrangement;
					const auto Current = [&]
					{
						if (!Frame.NativeCurrent())
							return false;
						if (S->Revision != Revision)
						{
							Frame.Pending = true;
							return false;
						}
						return true;
					};
					const auto Send = [&](UINT Message, WPARAM A = 0, LPARAM B = 0) -> std::optional<LRESULT>
					{
						const auto Value = SendMessageW(Frame.Window, Message, A, B);
						return Current() ? std::optional<LRESULT>(Value) : std::nullopt;
					};
					const auto Pass = [&]
					{
						if (Headers)
						{
							if (S->Images || S->ImageView)
							{
								std::optional<TNativeImageView> View;
								if (S->Images)
									View.emplace(S->Images.Get()->AcquireNativeView(*C.GetWindowDpi()));
								if (!Current())
									return;
								const auto Images = View ? View->GetHandle() : nullptr;
								const auto Installed = Send(TCM_GETIMAGELIST);
								if (!Installed ||
									(reinterpret_cast<HIMAGELIST>(*Installed) != Images &&
										!Send(TCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(Images))))
									return;
								S->ImageView = std::move(View);
							}
							const auto CountValue = Send(TCM_GETITEMCOUNT);
							if (!CountValue)
								return;
							int Count = static_cast<int>(*CountValue);
							for (int I = Count - 1; I >= 0; --I)
							{
								TCITEMW Item{};
								Item.mask = TCIF_PARAM;
								const auto Read = Send(TCM_GETITEMW, I, reinterpret_cast<LPARAM>(&Item));
								if (!Read)
									return;
								TreeResult(*Read != FALSE, "Native page identity read failed.");
								const auto Found = std::find_if(Receipt->Entries.begin(), Receipt->Entries.end(),
									[&](const auto& Entry)
									{
										return Entry.Page.GetIdentity() == static_cast<TComponentId>(Item.lParam) &&
											Entry.Page.Get()->GetTabVisible();
									});
								if (Found != Receipt->Entries.end() && !Found->Seen)
								{
									Found->Seen = true;
									continue;
								}
								const auto Deleted = Send(TCM_DELETEITEM, I);
								if (!Deleted)
									return;
								TreeResult(*Deleted != FALSE, "Native page deletion failed.");
								--Count;
							}
							for (std::size_t I = 0; I < Receipt->Headers.size(); ++I)
							{
								auto& Entry = Receipt->Entries[Receipt->Headers[I]];
								const auto Id = Entry.Page.GetIdentity();
								TCITEMW Existing{};
								Existing.mask = TCIF_PARAM | TCIF_TEXT | TCIF_IMAGE;
								Existing.pszText = Receipt->Text.data();
								Existing.cchTextMax = static_cast<int>(Receipt->Text.size());
								bool Present = false;
								if (I < static_cast<std::size_t>(Count))
								{
									Receipt->Text[0] = L'\0';
									const auto Read = Send(TCM_GETITEMW, I, reinterpret_cast<LPARAM>(&Existing));
									if (!Read)
										return;
									TreeResult(*Read != FALSE, "Native page identity read failed.");
									Present = static_cast<TComponentId>(Existing.lParam) == Id;
								}
								if (!Present)
								{
									for (int J = static_cast<int>(I) + 1; J < Count; ++J)
									{
										TCITEMW Other{};
										Other.mask = TCIF_PARAM;
										const auto Read = Send(TCM_GETITEMW, J, reinterpret_cast<LPARAM>(&Other));
										if (!Read)
											return;
										TreeResult(*Read != FALSE, "Native page identity read failed.");
										if (static_cast<TComponentId>(Other.lParam) != Id)
											continue;
										const auto Deleted = Send(TCM_DELETEITEM, J);
										if (!Deleted)
											return;
										TreeResult(*Deleted != FALSE, "Native page move deletion failed.");
										--Count;
										break;
									}
									TCITEMW Item{};
									Item.mask = TCIF_TEXT | TCIF_PARAM | TCIF_IMAGE;
									Item.iImage = Entry.ImageIndex;
									Item.pszText = Entry.Caption.data();
									Item.lParam = static_cast<LPARAM>(Id);
									const auto Inserted = Send(TCM_INSERTITEMW, I, reinterpret_cast<LPARAM>(&Item));
									if (!Inserted)
										return;
									TreeResult(*Inserted == static_cast<LRESULT>(I), "Native page insertion failed.");
									++Count;
								}
								else if (std::wstring_view(Receipt->Text.data()) != Entry.Caption || Existing.iImage != Entry.ImageIndex)
								{
									TCITEMW Item{};
									Item.mask = TCIF_TEXT | TCIF_IMAGE;
									Item.iImage = Entry.ImageIndex;
									Item.pszText = Entry.Caption.data();
									const auto Changed = Send(TCM_SETITEMW, I, reinterpret_cast<LPARAM>(&Item));
									if (!Changed)
										return;
									TreeResult(*Changed != FALSE, "Native page caption failed.");
								}
							}
							while (Count > static_cast<int>(Receipt->Headers.size()))
							{
								const auto Deleted = Send(TCM_DELETEITEM, Count - 1);
								if (!Deleted)
									return;
								TreeResult(*Deleted != FALSE, "Native page deletion failed.");
								--Count;
							}
						}
						if (Headers)
						{
							const auto Selected = Send(TCM_GETCURSEL);
							if (!Selected)
								return;
							const auto Index = HeaderIndex(*S, S->Active);
							if (*Selected != Index)
								if (!Send(TCM_SETCURSEL, static_cast<WPARAM>(Index)))
									return;
						}
						ArrangePages(C);
						if (!Current())
							return;
						const bool Runtime = C.GetMode() == TCreationMode::Runtime;
						const auto Incoming = S->Active;
						auto* Active = Incoming.Get();
						const bool ShowPages = !C.Design_ || C.Design_->Active;
						const bool Reveal =
							ShowPages && Active && (!Active->Handle_ || !(GetWindowLongPtrW(Active->Handle_, GWL_STYLE) & WS_VISIBLE));
						constexpr UINT SwitchFlags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW;
						if (Reveal)
						{
							if (!Active->Handle_ || Active->NativeState_->ChildrenAwaitShowing)
								Active->RealizeTree(false, Runtime);
							if (!Current() || !Incoming)
								return;
							if (!SetWindowPos(Active->Handle_, nullptr, 0, 0, 0, 0, SwitchFlags | SWP_SHOWWINDOW))
								NativeError("Show incoming page");
							if (!Current())
								return;
						}
						for (const auto& Entry : Receipt->Entries)
						{
							auto* Page = Entry.Page.Get();
							if (!Page)
								return;
							const bool Visible = Entry.Page.GetIdentity() == S->Active.GetIdentity();
							if (!Visible && !Page->Handle_ && C.GetMode() == TCreationMode::Runtime)
								continue;
							if (!Page->Handle_)
								Page->RealizeTree(true, C.GetMode() == TCreationMode::Runtime);
							if (!Current())
								return;
							Page = Entry.Page.Get();
							if (!Page)
								return;
							const auto Length = GetWindowTextLengthW(Page->Handle_);
							if (!Current())
								return;
							bool Changed = Length != static_cast<int>(Entry.Caption.size());
							if (!Changed)
							{
								const auto Read = GetWindowTextW(Page->Handle_, Receipt->Text.data(), static_cast<int>(Receipt->Text.size()));
								if (!Current())
									return;
								Changed = Read != Length || std::wstring_view(Receipt->Text.data()) != Entry.Caption;
							}
							if (Changed)
							{
								Page->TWinControl::ApplyCaption(Entry.Caption);
								if (!Current())
									return;
							}
							if (((GetWindowLongPtrW(Page->Handle_, GWL_STYLE) & WS_VISIBLE) != 0) != Visible)
							{
								if (ShowPages && !Visible && Incoming)
								{
									if (!SetWindowPos(Page->Handle_, nullptr, 0, 0, 0, 0, SwitchFlags | SWP_HIDEWINDOW))
										NativeError("Hide outgoing page");
								}
								else
									Page->ApplyVisible(Visible);
								if (!Current())
									return;
							}
						}
						if (Reveal && Incoming && IsWindowVisible(Incoming.Get()->Handle_))
						{
							if (!RedrawWindow(Incoming.Get()->Handle_, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE | RDW_ALLCHILDREN))
								NativeError("Invalidate incoming page");
							Current();
						}
					};
					Pass();
				}
				while (Frame.NativeCurrent() && Frame.Pending);
			}
			catch (...)
			{
				if (!Frame.NativeCurrent())
					return;
				TWidgetAccess::RemoveInconsistent(W, W->Generation);
				throw;
			}
			if (!Frame.NativeCurrent())
				return;
			Completions = std::move(Frame.Completions);
		}
		if (C.IsApplicationReady() && S->Presented.GetIdentity() != S->Active.GetIdentity())
		{
			const auto Incoming = S->Active;
			const auto Outgoing = std::exchange(S->Presented, Incoming);
			if (Incoming)
				ApplicationCallback(
					[&]
					{
						Incoming.Get()->GetOnShow().Invoke();
					});
			if (Outgoing && !Outgoing.Get()->GetVisible())
				ApplicationCallback(
					[&]
					{
						Outgoing.Get()->GetOnHide().Invoke();
					});
		}
		for (auto& Completion : Completions)
			(void)FinishPageCompletion(std::move(Completion));
	}

	std::shared_ptr<TPreparedControlPresentation> TCollectionAccess::PreparePagePresentation(TPageControl& C)
	{
		struct TPresentation final : TPreparedControlPresentation
		{
			TComponentRef<TPageControl> Owner;
			std::shared_ptr<TPageState> State;
			std::shared_ptr<TPageNativeReceipt> Receipt;

			TPresentation(TPageControl& Control)
				: Owner(Control)
				, State(Control.Pages_)
				, Receipt(PreparePageReceipt(*State))
			{
			}

			TNativePresentationPhase GetPhase() const noexcept override
			{
				return TNativePresentationPhase::Collections;
			}

			bool IsCurrent() const override
			{
				return Owner && State->Revision == Receipt->Revision;
			}

			void Publish() noexcept override
			{
				State->CreationReceipt = Receipt;
				State->ArrangementPages = Receipt->Arrangement;
			}

			void Release() noexcept
			{
				if (State->CreationReceipt == Receipt)
					State->CreationReceipt.reset();
			}

			~TPresentation()
			{
				Release();
			}

			bool Complete(TNativePresentationMode Mode) override
			{
				if (!NativePresentationCurrent(IsCurrent(), Mode, "Page presentation was superseded."))
				{
					Release();
					return false;
				}
				Release();
				if (Owner.Get()->HandleAllocated())
					ProjectPages(*Owner.Get());
				return true;
			}

			void Abandon() noexcept override
			{
				Release();
			}

			void FinishSourceChange() override
			{
				Release();
				if (Owner)
					ProjectPagesNoThrow(*Owner.Get());
			}
		};

		return std::make_shared<TPresentation>(C);
	}

	namespace
	{
		TComponentRef<TWinControl> PageFocus(HWND Focus)
		{
			if (auto* Control = TFormAccess::InputControl(Focus))
				return TComponentRef<TWinControl>(*Control);
			return {};
		}
	}

	bool TCollectionAccess::FocusPageHeader(TPageControl& C, TComponentRef<TTabSheet> Candidate, const TNativeAccessibleSource& Source)
	{
		const auto S = C.Pages_;
		const auto Revision = S->Revision;
		const TComponentRef<TPageControl> Self(C);
		const auto Current = [&]
		{
			return Self && Candidate && S->Revision == Revision && TNativeAccessibilityAccess::TargetCurrent(Source);
		};
		const auto Index = HeaderIndex(*S, Candidate);
		if (Index < 0)
			return false;
		try
		{
			if (GetFocus() != Source.Window)
			{
				TNativeAccessibilityAccess::FocusNative(C, Source.Window);
				if (!Current() || GetFocus() != Source.Window)
					return false;
			}
			const auto Before = SendMessageW(Source.Window, TCM_GETCURFOCUS, 0, 0);
			if (!Current())
				return false;
			if (Before == static_cast<LRESULT>(Index))
				return true;
			TWidgetSuppression Suppress(C.Widget_);
			SendMessageW(Source.Window, TCM_SETCURFOCUS, static_cast<WPARAM>(Index), 0);
			if (!Current())
				return false;
			const auto After = SendMessageW(Source.Window, TCM_GETCURFOCUS, 0, 0);
			if (!Current())
				return false;
			if (After != static_cast<LRESULT>(Index))
				throw std::runtime_error("The native tab focus was refused.");
		}
		catch (...)
		{
			if (!Current())
				return false;
			throw;
		}
		return true;
	}

	bool TCollectionAccess::CompletePageSwitch(TPageControl& C, TComponentRef<TTabSheet> Candidate, bool MoveFocus, std::uint64_t PublishedRevision,
		bool HeaderFocus, const TNativeAccessibleSource* InputSource, TComponentRef<TTabSheet> Previous,
		std::span<const TComponentRef<TWinControl>> Retiring)
	{
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const auto ProjectionRoot = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
		const auto Retirement =
			TDeferredAccess::Capture(ProjectionRoot ? static_cast<TWinControl&>(*ProjectionRoot.Get()) : static_cast<TWinControl&>(C),
				C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
		const auto S = C.Pages_;
		const TComponentRef<TPageControl> Self(C);
		const auto Current = [&]
		{
			return Self && S->Revision == PublishedRevision && (!InputSource || TNativeAccessibilityAccess::TargetCurrent(*InputSource));
		};
		try
		{
			for (const auto& Ref : Retiring)
				if (auto* Child = Ref.Get())
				{
					if (auto W = Child->Widget_)
					{
						TWidgetAccess::Advance(*W);
						TWidgetAccess::Purge(W, Child->Handle_, W->Generation);
						if (W->Editor)
							TWidgetAccess::Purge(W, W->Editor, W->Generation);
						if (W->Popup)
							TWidgetAccess::Purge(W, W->Popup, W->Generation);
						if (Child->Custom_)
							static_cast<TCustomControl*>(Child)->CancelInteraction();
						if (!Current())
							return false;
						Child = Ref.Get();
						if (!Child)
							continue;
						if (Child->Kind_ == TWinControl::TNativeKind::ComboBox && Child->Handle_)
							SendMessageW(Child->Handle_, CB_SHOWDROPDOWN, FALSE, 0);
						if (!Current())
							return false;
					}
					Child = Ref.Get();
					if (Child && Child->NativeOwner_)
						Child->NativeOwner_->Retire(*Child, false, true);
					if (!Current())
						return false;
				}
			ProjectPages(C);
			if (!Current())
				return false;
			if (MoveFocus && HeaderFocus)
			{
				if (!FocusPageHeader(C, Candidate, *InputSource))
					return false;
			}
			else if (MoveFocus && C.Handle_ && (!Candidate || Candidate.Get()->PresentedByParent()))
			{
				HWND Target = nullptr;
				if (Candidate && Candidate.Get()->GetEnabled())
				{
					auto* Page = Candidate.Get();
					auto* Saved = Page->Sheet_->Focus.Get();
					if (Saved && Saved->Handle_ && IsChild(Page->Handle_, Saved->Handle_) && IsWindowVisible(Saved->Handle_) &&
						IsWindowEnabled(Saved->Handle_) && (GetWindowLongPtrW(Saved->Handle_, GWL_STYLE) & WS_TABSTOP))
						Target = Saved->Handle_;
					if (!Target && Page->Handle_)
						Target = TFormAccess::NextTabStop(*Page, nullptr, false);
				}
				if (!Current())
					return false;
				if (!Target)
					Target = C.Handle_;
				TFormAccess::Focus(C, Target);
			}
		}
		catch (...)
		{
			if (!Current())
				return false;
			const auto Error = std::current_exception();
			TDeferredAccess::Retire(Retirement);
			ReportCommandProjectionFailure(C.Session_, Error, TProjectionContext::Reporting, TDeferredFailureSource::ControlViews);
			return false;
		}
		if (!Current())
			return false;
		NativeAccessibleDialogChanged(C);
		if (!Current())
			return false;
		if (Previous)
			NativeAccessibleSubtreeChanged(*Previous.Get());
		if (!Current())
			return false;
		if (Candidate && Candidate.GetIdentity() != Previous.GetIdentity())
			NativeAccessibleSubtreeChanged(*Candidate.Get());
		return Current();
	}

	bool TCollectionAccess::FinishPageCompletion(TPageCompletion Completion)
	{
		auto* Control = Completion.Owner.Get();
		if (!Control || Control->Pages_->Revision != Completion.Revision ||
			(Completion.Source && !TNativeAccessibilityAccess::TargetCurrent(*Completion.Source)))
			return false;
		if (auto* Frame = TPageProjectionFrame::Find(*Control))
		{
			Frame->Pending = true;
			Frame->Completions.push_back(std::move(Completion));
			return false;
		}
		if (!CompletePageSwitch(*Control, Completion.Candidate, Completion.MoveFocus, Completion.Revision, Completion.HeaderFocus,
				Completion.Source ? &*Completion.Source : nullptr, Completion.Previous,
				Completion.Plan ? std::span<const TComponentRef<TWinControl>>(Completion.Plan->Retiring)
								: std::span<const TComponentRef<TWinControl>>{}))
			return false;
		const auto Current = [&]
		{
			Control = Completion.Owner.Get();
			return Control && Control->Pages_->Revision == Completion.Revision &&
				(!Completion.Source || TNativeAccessibilityAccess::TargetCurrent(*Completion.Source));
		};
		if (!Current())
			return false;
		TAccessibilityAccess::Changed(*Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		if (Completion.Previous)
			TAccessibilityAccess::Changed(*Completion.Previous.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		if (!Current())
			return false;
		if (Completion.Candidate && Completion.Candidate.GetIdentity() != Completion.Previous.GetIdentity())
			TAccessibilityAccess::Changed(*Completion.Candidate.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		if (!Current())
			return false;
		Control->ActivePageChanged(Completion.Previous, Completion.Candidate);
		if (!Current())
			return false;
		if (Completion.User && Control->GetMode() == TCreationMode::Runtime)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					Control->OnPageChange_.Invoke();
				});
		return Current();
	}

	void TCollectionAccess::SwitchPage(TPageControl& C, TComponentRef<TTabSheet> Candidate, bool User,
		std::optional<TComponentRef<TTabSheet>> Configuration, bool HeaderFocus, const TNativeAccessibleSource* InputSource)
	{
		if (InputSource && !TNativeAccessibilityAccess::SourceCurrent(*InputSource))
			return;
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		const auto S = C.Pages_;
		if (Candidate.GetIdentity() && !Candidate)
			throw std::invalid_argument("Page candidate expired.");
		const TComponentRef<TPageControl> Self(C);
		const auto Revision = S->Revision;
		const auto Source =
			User ? std::optional<TNativeAccessibleSource>(InputSource ? *InputSource : TNativeAccessibilityAccess::CaptureSource(C)) : std::nullopt;
		const auto Current = [&]
		{
			return Self && S->Revision == Revision && (!Candidate.GetIdentity() || Candidate) &&
				(!Source || TNativeAccessibilityAccess::TargetCurrent(*Source));
		};
		const auto Admitted = [&]
		{
			return Current() && (!Source || TNativeAccessibilityAccess::SourceCurrent(*Source));
		};
		if (Candidate)
		{
			C.CheckRelationship(*Candidate.Get());
			PageIndex(*S, Candidate.GetIdentity());
		}

		const auto Previous = S->Active;
		if (User)
		{
			const bool Listening = UiaClientsAreListening() != FALSE;
			try
			{
				if (Previous && Previous.Get()->GetTabVisible())
					(void)TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(*Previous.Get()), 0 }, Listening);
				if (!Admitted())
					return;
				if (Candidate && Candidate.GetIdentity() != Previous.GetIdentity())
					(void)TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(*Candidate.Get()), 0 }, Listening);
			}
			catch (...)
			{
				if (!Admitted())
					return;
				throw;
			}
			if (!Admitted())
				return;
		}
		if (S->Active.GetIdentity() == Candidate.GetIdentity())
		{
			if (Configuration && S->Configured.GetIdentity() != Configuration->GetIdentity())
			{
				if (S->Revision == UINT64_MAX)
					throw std::overflow_error("Page revision exhausted.");
				S->Configured = *Configuration;
				++S->Revision;
				S->NativeChangeApproved = false;
			}
			if (HeaderFocus)
			{
				if (auto* Frame = TPageProjectionFrame::Find(C))
					ReserveAppendCapacity(Frame->Completions);
				(void)FinishPageCompletion({ Self, Candidate, Previous, S->Revision, true, true, false, Source, {} });
			}
			return;
		}
		const bool Approved = S->NativeChangeApproved && S->NativeGateRevision == Revision;
		S->NativeChangeApproved = false;
		std::shared_ptr<TPreparedPages> Plan;
		try
		{
			if (User && !Approved &&
				!::Dcl::Detail::ApplicationCallback(
					[&]
					{
						return C.CanChangePage(Candidate);
					}))
				return;
			if (!Current())
				return;
			Plan = PreparePages(C, Candidate, Configuration ? *Configuration : S->Configured);
		}
		catch (...)
		{
			if (!Current())
				return;
			throw;
		}
		if (!Current())
			return;
		auto CompletionSource = Source;
		const auto Focus = GetFocus();
		const bool MoveFocus = C.GetMode() == TCreationMode::Runtime &&
			(User || (Previous && Focus && (Focus == Previous.Get()->Handle_ || IsChild(Previous.Get()->Handle_, Focus))));
		if (Previous && Focus && IsChild(Previous.Get()->Handle_, Focus))
			Previous.Get()->Sheet_->Focus = PageFocus(Focus);
		if (CompletionSource)
			CompletionSource->Meaning = Plan->WidgetGeneration;
		TPageCompletion Completion{ Self, Candidate, Previous, Plan->Revision + 1, MoveFocus, HeaderFocus, User, std::move(CompletionSource), Plan };
		PublishPages(C, *Plan);
		(void)FinishPageCompletion(std::move(Completion));
	}

	std::uint64_t TPageAccessibilityAccess::Revision(const TPageControl& C)
	{
		return C.Pages_->Revision;
	}

	TComponentRef<TTabSheet> TPageAccessibilityAccess::FromNativeId(const TPageControl& C, TComponentId Id)
	{
		for (const auto& Ref : C.Pages_->Pages)
			if (Ref.GetIdentity() == Id)
				return Ref;
		return {};
	}

	void TPageAccessibilityAccess::Select(TPageControl& C, TComponentRef<TTabSheet> Sheet, bool HeaderFocus, const TNativeAccessibleSource& Source)
	{
		TCollectionAccess::SwitchPage(C, Sheet, true, {}, HeaderFocus, &Source);
	}

	void TCollectionAccess::RemovePage(TPageControl& C)
	{
		CompletePageRemoval(C, std::exchange(C.PreparedMembership_, {}));
	}

	void TCollectionAccess::CompletePageRemoval(TPageControl& C, const std::shared_ptr<TPreparedPages>& Plan)
	{
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		PublishPages(C, *Plan);
		for (const auto& Ref : Plan->Removed)
		{
			TAccessibilityAccess::Retire(*Ref.Get());
			TNativeAccessibilityAccess::SourceConfiguration(*Ref.Get()).reset();
			Ref.Get()->ReleaseHandle();
		}
		const TComponentRef<TPageControl> Self(C);
		ProjectPagesNoThrow(C);
		if (Self)
			C.ActivePageChanged(Plan->Previous, Plan->Active);
	}

	bool TCollectionAccess::PageNotify(TPageControl& C, const NMHDR& H, LRESULT& Result)
	{
		Result = 0;
		if (C.GetMode() == TCreationMode::Design)
		{
			if (H.code == TCN_SELCHANGING)
			{
				Result = 1;
				return true;
			}
			if (H.code == TCN_SELCHANGE)
			{
				SendMessageW(C.Handle_, TCM_SETCURSEL, static_cast<WPARAM>(HeaderIndex(*C.Pages_, C.Pages_->Active)), 0);
				return true;
			}
			return false;
		}
		if (H.code == TCN_SELCHANGING)
		{
			const auto S = C.Pages_;
			const auto Revision = S->Revision;
			const TComponentRef<TPageControl> Self(C);
			S->NativeChangeApproved = false;
			Result = 1;
			if (!TNativeAccessibilityAccess::InputAllowed(C))
				return true;
			const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
			const auto Current = [&]
			{
				return Self && S->Revision == Revision && TNativeAccessibilityAccess::TargetCurrent(Source);
			};
			try
			{
				if (::Dcl::Detail::ApplicationCallback(
						[&]
						{
							return C.CanChangePage({});
						}) &&
					Current())
				{
					S->NativeChangeApproved = true;
					S->NativeGateRevision = Revision;
					Result = 0;
				}
			}
			catch (...)
			{
				if (Current())
					throw;
			}
			return true;
		}
		if (H.code == TCN_SELCHANGE)
		{
			if (!TNativeAccessibilityAccess::InputAllowed(C))
				return true;
			const auto S = C.Pages_;
			const auto Revision = S->Revision;
			const TComponentRef<TPageControl> Self(C);
			const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
			const auto Index = SendMessageW(Source.Window, TCM_GETCURSEL, 0, 0);
			if (!Self || S->Revision != Revision || !TNativeAccessibilityAccess::SourceCurrent(Source))
				return true;
			const auto Current = [&]
			{
				return Self && S->Revision == Revision && TNativeAccessibilityAccess::SourceCurrent(Source);
			};
			const auto Page = NativePageReference(C, Index, Current);
			if (!Current() || !Page)
				return true;
			SwitchPage(C, Page, true, {}, false, &Source);
			if (Self)
				ProjectPages(C);
			return true;
		}
		return false;
	}

	bool TCollectionAccess::PageMessage(TPageControl& C, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (C.GetMode() == TCreationMode::Design && WidgetUserInput(M))
		{
			Result = 0;
			return true;
		}
		if (M == WM_SETFONT || M == WM_THEMECHANGED || M == WM_DPICHANGED_AFTERPARENT)
		{
			const auto WState = C.Widget_;
			const auto Generation = WState->Generation;
			Result = DefSubclassProc(C.Handle_, M, W, L);
			TWidgetAccess::Require(WState, Generation, C.Handle_);
			ArrangePages(C);
			TLayoutAccess::RequestProjection(C, true);
			TLayoutAccess::Drain(*C.Session_);
			return true;
		}
		if (TPageProjectionFrame::Find(C) && WidgetUserInput(M))
		{
			Result = 0;
			return true;
		}
		if (C.Widget_->Suppression || !C.IsApplicationReady() || C.Suppressed_ || TFormAccess::PresentationDeliveryHeld(C, M))
			return false;
		const auto S = C.Pages_;
		if (M == WM_SETFOCUS && C.GetMode() == TCreationMode::Runtime && GetFocus() == C.Handle_ && TNativeAccessibilityAccess::Ready(C) &&
			UiaClientsAreListening())
		{
			const auto Revision = S->Revision;
			const TComponentRef<TPageControl> Self(C);
			const auto Window = C.Handle_;
			const auto Generation = C.NativeGeneration_;
			const auto Current = [&]
			{
				return Self && S->Revision == Revision && C.NativeGeneration_ == Generation && C.Handle_ == Window && GetFocus() == Window;
			};
			try
			{
				const auto Caret = SendMessageW(Window, TCM_GETCURFOCUS, 0, 0);
				if (!Current())
				{
					Result = 0;
					return true;
				}
				const auto Page = NativePageReference(C, Caret, Current);
				if (!Current())
				{
					Result = 0;
					return true;
				}
				const auto Reference = Page ? TComponentRef<TComponent>(*Page.Get()) : TComponentRef<TComponent>(C);
				(void)TNativeAccessibilityAccess::PrepareObservedReference(C, { Reference, 0 }, true, TNativeAccessiblePreparationPhase::AfterChange);
			}
			catch (...)
			{
				if (Current())
					throw;
				Result = 0;
				return true;
			}
			if (!Current())
			{
				Result = 0;
				return true;
			}
		}
		if (S->Pages.empty())
			return false;
		if (M != WM_LBUTTONDOWN && (M != WM_KEYDOWN || (GetKeyState(VK_CONTROL) & 0x8000)))
			return false;
		if (!TNativeAccessibilityAccess::InputAllowed(C))
		{
			Result = 0;
			return true;
		}
		const auto Revision = S->Revision;
		const TComponentRef<TPageControl> Self(C);
		const auto Source = TNativeAccessibilityAccess::CaptureSource(C);
		TComponentRef<TTabSheet> Target;
		if (M == WM_LBUTTONDOWN)
		{
			TCHITTESTINFO Hit{ { GET_X_LPARAM(L), GET_Y_LPARAM(L) }, 0 };
			const auto I = SendMessageW(C.Handle_, TCM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
			if (!Self || S->Revision != Revision || !TNativeAccessibilityAccess::SourceCurrent(Source))
			{
				Result = 0;
				return true;
			}
			const auto Current = [&]
			{
				return Self && S->Revision == Revision && TNativeAccessibilityAccess::SourceCurrent(Source);
			};
			const auto Page = NativePageReference(C, I, Current);
			if (!Current())
			{
				Result = 0;
				return true;
			}
			if (!Page)
				return false;
			Target = Page;
		}
		else if (M == WM_KEYDOWN && !(GetKeyState(VK_CONTROL) & 0x8000))
		{
			const auto Current = PageIndex(*S, S->Active.GetIdentity());

			const bool Vertical = S->Position == TTabPosition::Left || S->Position == TTabPosition::Right;
			if (W == (Vertical ? VK_UP : VK_LEFT))
			{
				if (Current)
					Target = FindHeader(*S, Current - 1, false);
			}
			else if (W == (Vertical ? VK_DOWN : VK_RIGHT))
				Target = FindHeader(*S, Current + 1, true);
			else if (W == VK_HOME)
				Target = FindHeader(*S, 0, true);
			else if (W == VK_END)
				Target = FindHeader(*S, S->Pages.size() - 1, false);
			else
				return false;
		}
		if (Target)
			SwitchPage(C, Target, true, {}, false, &Source);
		Result = 0;
		return true;
	}

	bool TCollectionAccess::LocalKey(TForm& Form, MSG& Message)
	{
		if (PopupKey(Form, Message))
			return true;
		if (Message.message != WM_KEYDOWN || GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) < 0 ||
			(Message.wParam != VK_TAB && Message.wParam != VK_NEXT && Message.wParam != VK_PRIOR))
			return false;
		const bool Forward = Message.wParam == VK_TAB ? GetKeyState(VK_SHIFT) >= 0 : Message.wParam == VK_NEXT;
		for (auto Window = GetFocus(); Window; Window = ::GetParent(Window))
			for (const auto& Weak : Form.Session_->Widgets)
				if (auto W = Weak.lock())
					if (auto* Control = W->Self.Get(); Control && Control->Handle_ == Window &&
						Control->Kind_ == TWinControl::TNativeKind::PageControl && static_cast<TPageControl*>(Control)->HasPageTabs() &&
						Control->GetMode() == TCreationMode::Runtime)
					{
						auto& C = static_cast<TPageControl&>(*Control);
						C.SelectNextPage(Forward);
						return true;
					}
		return false;
	}
}

TTabSheet::TTabSheet(TConstructionKey Key)
	: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
{
	Sheet_ = std::make_shared<Detail::TPageSheetState>(*this);
	SetGeometry(TManagedGeometry{});
	AccessibleTab_ = Detail::TAccessibilityAccess::NewPartId(*this);
	AccessibleContent_ = Detail::TAccessibilityAccess::NewPartId(*this);
}

TTabSheet::~TTabSheet() noexcept = default;

TEvent<>& TTabSheet::GetOnShow() noexcept
{
	return Sheet_->OnShow;
}

TEvent<>& TTabSheet::GetOnHide() noexcept
{
	return Sheet_->OnHide;
}

TComponentRef<TPageControl> TTabSheet::GetPageControl() const
{
	GetContext().CheckThread();
	return Sheet_->Control;
}

std::optional<TThemeElement> TTabSheet::GetThemeElement() const
{
	// Dark tab controls draw their pane in the face color, so a dark sheet fills with it too.
	if (Detail::DarkModeEnabled())
		return std::nullopt;
	return TThemeElement{ L"TAB", TABP_BODY };
}

void TTabSheet::ValidateAlign(TAlign Value) const
{
	if (Sheet_->Control && Value != TAlign::None)
		throw std::invalid_argument("Managed tab sheet alignment is owned by its page control.");
}

void TTabSheet::ValidateVisualParent(TWinControl* Value) const
{
	if (!Sheet_->Changing && Sheet_->Control && Value != Sheet_->Control.Get())
		throw std::invalid_argument("Managed tab sheet parent is its page control.");
}

void TTabSheet::ValidateVisible(bool Value) const
{
	if (!Sheet_->Changing && Sheet_->Control && Value != (Sheet_->Control.Get()->GetActivePage().Get() == this))
		throw std::invalid_argument("Managed tab sheet visibility follows page activity.");
}

void Detail::TCollectionAccess::PublishSheetCaption(TTabSheet& Page, std::wstring& Caption, TPageControl* Control, TPreparedPages* Plan) noexcept
{
	TControlAccess::PublishCaption(Page, Caption);
	if (Control)
		PublishPages(*Control, *Plan);
}

void Detail::TCollectionAccess::SheetCaption(TTabSheet& Page, const std::wstring& Value)
{
	Detail::ValidatePageCaption(Value);
	const auto Control = Page.Sheet_->Control;
	auto* C = Control.Get();
	if (!C)
	{
		Page.TWinControl::ApplyCaption(Value);
		return;
	}
	std::wstring Prepared(Value);
	auto Plan = PreparePages(*C, C->Pages_->Active, C->Pages_->Configured, nullptr, nullptr, &Page, &Value);
	PublishSheetCaption(Page, Prepared, C, Plan.get());
	ProjectPagesNoThrow(*C);
}

void TTabSheet::ApplyCaption(const std::wstring& Value)
{
	Detail::TCollectionAccess::SheetCaption(*this, Value);
}

TPageControl::TPageControl(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::PageControl, TConstructionModes::RuntimeAndDesign)
	, Pages_(std::make_shared<Detail::TPageState>())
	, OnPageChanging_(*this)
	, OnPageChange_(*this)
{
}

TPageControl::~TPageControl() noexcept
{
	Detail::TCollectionAccess::Destroy(*this);
}

std::optional<SIZE> TPageControl::DesignPageChrome(const TControl& Child) const
{
	if (!Child.GetClassIdentity().IsA(TTabSheet::StaticIdentity()))
		return {};
	return Detail::TCollectionAccess::TabChrome(*this);
}

void TPageControl::SizeNativeIntrinsic()
{
	Detail::TCollectionAccess::ArrangePages(*this);
}

void TPageControl::ProjectNativeIntrinsic()
{
	Detail::TCollectionAccess::ProjectPageArrangement(*this);
}

bool TPageControl::NativeIntrinsicLayoutActive() const
{
	return Pages_->Arranging;
}

bool TPageControl::HasNativePresentationWork() const noexcept
{
	return true;
}

std::shared_ptr<Detail::TPreparedControlPresentation> TPageControl::PrepareNativePresentation(TDpi)
{
	return Detail::TCollectionAccess::PreparePagePresentation(*this);
}

TTabSheet& TPageControl::AddPage(std::wstring_view Caption)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	TControl::ValidateCaption(Caption);
	auto Pending = MakeComponent<TTabSheet>(GetConstructionContext());
	Pending->SetCaption(Caption);
	return Adopt(std::move(Pending));
}

void TPageControl::PrepareOwnedComponentAdoption(TComponent& C)
{
	auto* Page = Detail::PageSheet(&C);
	if (!Page)
		return;
	if (&PageFamily() != &Page->PageFamily())
		throw std::invalid_argument("The page type must match its owning page stack.");
	auto Active = Pages_->Active;
	if (Page->AvailableForNavigation() &&
		(!Active || (IsLoading() && HasPageTabs() && !Active.Get()->GetTabVisible() && Page->GetTabVisible() && !Pages_->Configured)))
		Active = TComponentRef<TTabSheet>(*Page);
	PreparedMembership_ = Detail::TCollectionAccess::PreparePages(*this, Active, Pages_->Configured, Page);
}

void TPageControl::OwnedComponentAdded(TComponent& C) noexcept
{
	if (!C.GetClassIdentity().IsA(TTabSheet::StaticIdentity()))
		return;
	auto P = std::exchange(PreparedMembership_, {});
	Detail::TCollectionAccess::PublishPages(*this, *P);
	const TComponentRef<TPageControl> Self(*this);
	Detail::TCollectionAccess::ProjectPagesNoThrow(*this);
	if (Self)
	{
		try
		{
			ActivePageChanged(P->Previous, P->Active);
		}
		catch (...)
		{
			Detail::TCollectionAccess::Report(*this, std::current_exception());
		}
	}
}

void TPageControl::PrepareOwnedComponentRemoval(TComponent& C)
{
	auto* Page = Detail::PageSheet(&C);
	if (!Page || Page->Sheet_->Control.GetIdentity() != GetIdentity())
		return;
	Detail::PageIndex(*Pages_, Page->GetIdentity());
	PreparedMembership_ = Detail::TCollectionAccess::PreparePages(*this, Pages_->Active, Pages_->Configured, nullptr, Page);
}

void TPageControl::ErasePage(TTabSheet& Page)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::PageIndex(*Pages_, Page.GetIdentity());
	Erase(Page);
}

void TPageControl::OwnedComponentRemoved(TComponent& Component) noexcept
{
	const auto Retirement = Detail::TDeferredAccess::Capture(*this, TDeferredFailureSource::ControlViews);
	auto* Page = Detail::PageSheet(&Component);
	if (!Page || Page->Sheet_->Control.GetIdentity() != GetIdentity())
		return;
	try
	{
		Detail::TCollectionAccess::RemovePage(*this);
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		Detail::TDeferredAccess::Retire(Retirement);
		Detail::TCollectionAccess::ReportDeferred(*this, Error);
	}
}

void TPageControl::PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components)
{
	std::vector<TComponentRef<TTabSheet>> Removed;
	for (const auto& Ref : Components)
		if (auto* Page = Detail::PageSheet(Ref.Get()); Page && Page->Sheet_->Control.Get() == this)
			Removed.emplace_back(*Page);
	if (Removed.empty())
	{
		TComponent::PrepareOwnedComponentsRemoval(Components);
		return;
	}
	PreparedMembership_ =
		Detail::TCollectionAccess::PreparePages(*this, Pages_->Active, Pages_->Configured, nullptr, nullptr, nullptr, nullptr, Removed);
}

void TPageControl::OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>> Components) noexcept
{
	const auto Retirement = Detail::TDeferredAccess::Capture(*this, TDeferredFailureSource::ControlViews);
	if (std::none_of(Components.begin(), Components.end(),
			[&](const auto& Ref)
			{
				auto* Page = Detail::PageSheet(Ref.Get());
				return Page && Page->Sheet_->Control.Get() == this;
			}))
	{
		TComponent::OwnedComponentsRemoved(Components);
		return;
	}
	auto Plan = std::exchange(PreparedMembership_, {});
	try
	{
		Detail::TCollectionAccess::CompletePageRemoval(*this, Plan);
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		Detail::TDeferredAccess::Retire(Retirement);
		Detail::TCollectionAccess::ReportDeferred(*this, Error);
		return;
	}
}

void TPageControl::ValidatePreparedOwnedComponentAdoption(const TComponent& C) const
{
	if (!C.GetClassIdentity().IsA(TTabSheet::StaticIdentity()))
		return;
	const auto* Page = static_cast<const TTabSheet*>(&C);
	const auto& P = *PreparedMembership_;
	if (P.Revision != Pages_->Revision || P.WidgetGeneration - 1 != Widget_->Generation || P.Added.Get() != Page || Page->GetPageControl() ||
		Page->GetParent())
		throw std::logic_error("Page adoption preparation was superseded.");
	if (P.Caption != Page->GetLocalCaption())
		throw std::logic_error("Prepared page caption changed.");
}

void TPageControl::ValidatePreparedOwnedComponentRemoval(const TComponent& C) const
{
	if (!C.GetClassIdentity().IsA(TTabSheet::StaticIdentity()))
		return;
	const auto* Page = static_cast<const TTabSheet*>(&C);
	if (Page->GetPageControl().Get() != this)
		return;
	if (PreparedMembership_->Revision != Pages_->Revision || PreparedMembership_->WidgetGeneration - 1 != Widget_->Generation ||
		std::none_of(Pages_->Pages.begin(), Pages_->Pages.end(),
			[&](const auto& Ref)
			{
				return Ref.Get() == Page;
			}))
		throw std::logic_error("Page removal preparation was superseded.");
}

void TPageControl::ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components) const
{
	for (const auto& Ref : Components)
		ValidatePreparedOwnedComponentRemoval(*Ref.Get());
}

std::size_t TPageControl::GetPageCount() const
{
	GetContext().CheckThread();
	return Pages_->Pages.size();
}

TTabSheet& TPageControl::GetPage(std::size_t Index) const
{
	GetContext().CheckThread();
	return *Pages_->Pages.at(Index).Get();
}

TComponentRef<TTabSheet> TPageControl::InitialPage(std::span<const TComponentRef<TTabSheet>> Pages)
{
	TComponentRef<TTabSheet> First;
	for (const auto& Page : Pages)
	{
		if (!Page.Get()->AvailableForNavigation())
			continue;
		if (Page.Get()->GetTabVisible())
			return Page;
		if (!First)
			First = Page;
	}
	return First;
}

TComponentRef<TTabSheet> TPageControl::GetActivePage() const
{
	GetContext().CheckThread();
	return Pages_->Active;
}

void TPageControl::SetActivePage(TComponentRef<TTabSheet> Page)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!Page.GetIdentity() && !Pages_->Pages.empty())
		throw std::invalid_argument("A nonempty page control requires an active page.");
	Detail::TCollectionAccess::SwitchPage(*this, Page, false, Page);
}

void TPageControl::SelectNextPage(bool Forward)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto& S = *Pages_;
	if (S.Pages.empty() || GetMode() != TCreationMode::Runtime || !Detail::TNativeAccessibilityAccess::InputAllowed(*this))
		return;
	const auto Index = Detail::PageIndex(S, S.Active.GetIdentity());
	const auto Start = Forward ? Index + 1 : (Index ? Index - 1 : S.Pages.size() - 1);
	if (auto Page = Detail::FindHeader(S, Start, Forward, true); Page && Page.GetIdentity() != S.Active.GetIdentity())
		Detail::TCollectionAccess::SwitchPage(*this, Page, true);
}

TComponentRef<TTabSheet> TPageControl::GetConfiguredActivePage() const
{
	GetContext().CheckThread();
	return Pages_->Configured;
}

void TPageControl::SetConfiguredActivePage(TComponentRef<TTabSheet> Page)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto Current = Page.GetIdentity() ? Page : InitialPage(Pages_->Pages);
	Detail::TCollectionAccess::SwitchPage(*this, Current, false, Page);
}

const wchar_t* TPageControl::NativeCreationText() const
{
	return L"";
}

void TPageControl::ApplyCaption(const std::wstring&)
{
}

TEvent<bool&>& TPageControl::GetOnPageChanging() noexcept
{
	return OnPageChanging_;
}

bool TPageControl::CanChangePage(TComponentRef<TTabSheet>)
{
	bool Allow = true;
	OnPageChanging_.Invoke(Allow);
	return Allow;
}

TPixelSize TPageControl::GetContentMinimumPixelSize() const
{
	SIZE Result = Detail::TCollectionAccess::TabChrome(*this);
	int RequiredWidth = 0, RequiredHeight = 0;
	for (const auto& Ref : Pages_->Pages)
		if (auto* Page = Ref.Get())
		{
			const auto Min = Detail::TLayoutAccess::Minimum(*Page);
			RequiredWidth = std::max(RequiredWidth, static_cast<int>(Min.cx));
			RequiredHeight = std::max(RequiredHeight, static_cast<int>(Min.cy));
		}
	Result.cx = Detail::TLayoutAccess::Checked(static_cast<std::int64_t>(Result.cx) + RequiredWidth);
	Result.cy = Detail::TLayoutAccess::Checked(static_cast<std::int64_t>(Result.cy) + RequiredHeight);
	return { Result.cx, Result.cy };
}

TEvent<>& TPageControl::GetOnPageChange() noexcept
{
	return OnPageChange_;
}

namespace Detail
{
	void ValidateSheetOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TPageControl::StaticIdentity()))
			throw std::invalid_argument("A tab sheet requires a Page Control owner.");
	}

	void ValidatePagesComposition(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& Child : Children)
		{
			if (!Child.IsClassAvailable())
			{
				Graph.Defer(Child, "PageComposition");
				continue;
			}
			if (!Child.RequireClass("PageComposition").IsA(TTabSheet::StaticIdentity()) &&
				!TRibbonAccess::IsHeader(Child.RequireClass("PageComposition").GetIdentity()))
				throw std::invalid_argument("A document Page Control owns only tab sheets.");
		}
	}

	void ValidateSheetGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const bool Boundary = !G.Root && !N.Owner && !N.Parent;
		if (!Boundary && (!N.Owner || N.Parent != N.Owner))
			throw TComponentGraphError(TComponentGraphErrorKind::Ownership, N.Id, "Parent", "A sheet is parented to its owning Page Control.");
		const auto& Caption = std::get<std::wstring>(N.GetValue("Caption", "PageGraph"));
		if (Caption.find_first_of(L"\r\n") != Caption.npos)
			throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "Caption", "Tab caption requires single-line text.");
		for (const auto& Child : G.Nodes)
			if (Child.Parent)
			{
				auto Parent = Child.Parent;
				while (Parent && *Parent != N.Id)
					Parent = G.Find(*Parent).Parent;
				if (Parent && Child.Owner != Child.Parent)
					throw TComponentGraphError(
						TComponentGraphErrorKind::Ownership, Child.Id, "Parent", "Sheet descendants are owned by their visual container.");
			}
	}

	void ValidatePagesGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const bool Cards = N.RequireClass("PageGraph").IsA(TCardPanel::StaticIdentity());
		const auto Key = Cards ? "ActiveCard" : "ActivePage";
		if (const auto Active = N.GetReference(Key, "PageGraph"); Active && G.Find(*Active).Owner != N.Id)
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, Key, "Active selection requires a sheet owned by this Page Control.");
		for (const auto& Child : G.Nodes)
			if (Child.Parent == N.Id)
			{
				// Ribbon header bars belong to the form like any other control.
				const bool Header = Child.IsClassAvailable() && N.RequireClass("PageGraph").IsA(TRibbon::StaticIdentity()) &&
					TRibbonAccess::IsHeader(Child.RequireClass("PageGraph").GetIdentity());
				if (Header)
					continue;
				if (Child.Owner != N.Id)
					throw TComponentGraphError(
						TComponentGraphErrorKind::Ownership, Child.Id, "Parent", "A document Page Control hosts only its owned sheets.");
				if (!Child.IsClassAvailable())
				{
					G.Defer(Child, "PageHostedClass");
					continue;
				}
				if (Child.RequireClass("PageGraph").IsA(TPage::StaticIdentity()) != N.RequireClass("PageGraph").IsA(TNotebook::StaticIdentity()) ||
					Child.RequireClass("PageGraph").IsA(TCard::StaticIdentity()) != Cards ||
					Child.RequireClass("PageGraph").IsA(TRibbonPage::StaticIdentity()) != N.RequireClass("PageGraph").IsA(TRibbon::StaticIdentity()))
					throw TComponentGraphError(TComponentGraphErrorKind::Ownership, Child.Id, "Parent", "Page type does not match its stack.");
				if (!Child.RequireClass("PageGraph").IsA(TTabSheet::StaticIdentity()))
					throw TComponentGraphError(
						TComponentGraphErrorKind::Ownership, Child.Id, "Parent", "A document Page Control hosts only its owned sheets.");
			}
	}
}

#include "page_property_writes.inc"

const Dcl::TClassIdentity& TTabSheet::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TTabSheet", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 0, false, true, true, false };
			Traits.Geometry = std::nullopt;
			Traits.InputEvents |= Detail::InputClick | Detail::InputDoubleClick;
			Traits.PublishesVisible = false;
			return Traits;
		}());
	return Identity;
}

namespace Detail
{
	void RefreshSheetImage(TComponent& C)
	{
		if (auto Pages = static_cast<TTabSheet&>(C).GetPageControl())
			TCollectionAccess::ProjectPages(*Pages.Get());
	}
}

bool TTabSheet::GetTabVisible() const
{
	GetContext().CheckThread();
	return Sheet_->TabVisible;
}

void TTabSheet::SetTabVisible(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == Sheet_->TabVisible)
		return;
	if (auto* Control = Sheet_->Control.Get())
	{
		if (!Control->HasPageTabs())
			throw std::invalid_argument("This page has no tab header.");
		Detail::TCollectionAccess::TActivePageWrite Change(*Control, Control->GetConfiguredActivePage(), TComponentRef<TTabSheet>(*this), Value);
		Change.Publish();
		Change.Complete();
	}
	else
		Sheet_->TabVisible = Value;
}

int TTabSheet::GetImageIndex() const
{
	GetContext().CheckThread();
	return Sheet_->ImageIndex;
}

void TTabSheet::SetImageIndex(int Value)
{
	CheckMutable();
	Detail::ItemImageIndex(Value);
	if (Value == Sheet_->ImageIndex)
		return;
	Sheet_->ImageIndex = Value;
	Detail::RefreshSheetImage(*this);
}

const TClassDescriptor& TTabSheet::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Events{ MakeEvent<TTabSheet, &TTabSheet::GetOnShow>("OnShow", L"When the sheet becomes the displayed page.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTabSheet, &TTabSheet::GetOnHide>("OnHide", L"When the sheet stops being the displayed page.")
				.WithCategory(TPropertyCategory::Behavior) };
		const auto Properties = Detail::WithLayoutProperties<0>(std::array{
			MakeProperty<TTabSheet, bool, &TTabSheet::GetTabVisible, &TTabSheet::SetTabVisible>("TabVisible", nullptr, TPropertyRole::PersistentValue,
				nullptr, L"Show this sheet in the tab strip. Hidden sheets remain available to code.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Sheet = Detail::DescriptorReceiver<TTabSheet>(O);
					const bool Value = std::get<bool>(V.front());
					if (auto* Control = Sheet.GetPageControl().Get())
						return std::make_unique<Detail::TCollectionAccess::TActivePageWrite>(
							*Control, Control->GetConfiguredActivePage(), TComponentRef<TTabSheet>(Sheet), Value);
					return std::make_unique<Detail::TPreparedStoredField<bool>>(Sheet, Sheet.Sheet_->TabVisible, Value);
				})
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTabSheet, std::int64_t, &TTabSheet::GetImageIndex, &TTabSheet::SetImageIndex>(
				"ImageIndex", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					(void)Detail::ItemImageIndex(std::get<std::int64_t>(V));
				},
				L"Image in the associated image list, or -1 for none.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TTabSheet>(O);
					return std::make_unique<Detail::TPreparedStoredField<int, Detail::RefreshSheetImage>>(
						C, C.Sheet_->ImageIndex, Detail::ItemImageIndex(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex)) });
		const auto Defaults = Detail::WithLayoutDefaults<0>(
			std::array{ TPropertyAssignment{ "TabVisible", true }, TPropertyAssignment{ "ImageIndex", std::int64_t{ -1 } } });
		const std::array<std::string_view, 2> Withheld{ "Geometry", "Visible" };
		const std::array<std::string_view, 1> Members{ "Caption" };
		const std::array Groups{ TPropertyGroupDescriptor(
			"SheetCaption", Members,
			[](std::span<const TPropertyValue> V)
			{
				Detail::ValidatePageCaption(std::get<std::wstring>(V[0]));
			},
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::DescriptorReceiver<TTabSheet>(C).SetLocalCaption(std::get<std::wstring>(V[0]));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TTabSheet>(C);
			},
			nullptr, TPropertyGroupLoadPhase::Ordinary, Detail::TCollectionAccess::PrepareSheetCaption) };

		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TTabSheet, Detail::InputClick | Detail::InputDoubleClick>(Events), Dcl::TClassConstruction::Concrete,
			std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()), TVisualCapabilities{ true, true, false },
			Detail::ValidateSheetOwner, nullptr, Detail::ValidateSheetGraph, Withheld, Detail::RootLayout);
	}();
	return Type;
}

const TClassIdentity& TTabSheet::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TPageControl::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TPageControl", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit;
			return Traits;
		}());
	return Identity;
}

namespace Detail
{
	void RefreshPageImages(TComponent& Owner)
	{
		auto& Pages = static_cast<TPageControl&>(Owner);
		TCollectionAccess::ProjectPages(Pages);
	}
}

TComponentRef<TImageList> TPageControl::GetImages() const
{
	GetContext().CheckThread();
	return Pages_->Images;
}

void TPageControl::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Value.GetIdentity() == Pages_->Images.GetIdentity())
		return;
	Detail::TBoundImagesWrite<TPageControl, Detail::RefreshPageImages> Write(*this, Pages_->Images, Value);
	Write.Publish();
	Write.Complete();
}

std::unique_ptr<TPreparedPropertyWrite> TPageControl::PrepareImages(
	TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	auto& C = Detail::DescriptorReceiver<TPageControl>(Owner);
	return std::make_unique<Detail::TBoundImagesWrite<TPageControl, Detail::RefreshPageImages>>(
		C, C.Pages_->Images, Detail::ButtonImageSource(V.front()));
}

namespace Detail
{
	void TabPositionChanged(TComponent& Owner)
	{
		auto& Control = static_cast<TPageControl&>(Owner);
		const auto Window = Control.GetHandle();
		if (!Window)
			return;
		const auto Focus = GetFocus();
		const auto Saved = Focus && (Focus == Window || IsChild(Window, Focus)) ? PageFocus(Focus) : TComponentRef<TWinControl>{};
		Control.RecreateHandle();
		if (auto* Target = Saved.Get(); Target && Target->HandleAllocated() && IsWindowEnabled(Target->GetHandle()))
			TFormAccess::Focus(*Target, Target->GetHandle());
	}
}

TTabPosition TPageControl::GetTabPosition() const
{
	GetContext().CheckThread();
	return Pages_->Position;
}

void TPageControl::SetTabPosition(TTabPosition Value)
{
	CheckMutable();
	if (Pages_->Position == Value)
		return;
	if (!SupportsTabPosition() || static_cast<unsigned>(Value) > 3)
		throw std::invalid_argument("Unsupported tab position.");
	Pages_->Position = Value;
	Detail::TabPositionChanged(*this);
}

const TClassDescriptor& TPageControl::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Events{ MakeEvent<TPageControl, &TPageControl::GetOnPageChanging>(
									 "OnPageChanging", L"Before a user changes pages. Set Allow to false to keep the current page and focus.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TPageControl, &TPageControl::GetOnPageChange>("OnPageChange",
				L"After a Runtime user changes the current active page. Read GetActivePage; the configured page is unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array Own{ Detail::BoundImagesProperty<TPageControl, &TPageControl::PrepareImages>(),
			TPropertyDescriptor(
				"TabPosition", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TPageControl>(C).GetTabPosition());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TPageControl>(C).SetTabPosition(static_cast<TTabPosition>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TPageControl>(C);
				},
				L"Edge occupied by page tabs. Side tabs wrap into columns.",
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Top" }, TPropertyChoice{ std::int64_t{ 1 }, L"Bottom" },
					TPropertyChoice{ std::int64_t{ 2 }, L"Left" }, TPropertyChoice{ std::int64_t{ 3 }, L"Right" } },
				TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TPageControl>(O);
					return std::make_unique<Detail::TPreparedStoredField<TTabPosition, Detail::TabPositionChanged>>(
						C, C.Pages_->Position, static_cast<TTabPosition>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::Layout),
			TPropertyDescriptor(
				"ActivePage", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TPageControl>(C).GetConfiguredActivePage());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& Ref = std::get<TComponentRef<TComponent>>(V);
					auto* Page = Detail::PageSheet(Ref.Get());
					if (Ref.GetIdentity() && !Page)
						throw std::invalid_argument("ActivePage requires a live tab sheet.");
					Detail::DescriptorReceiver<TPageControl>(C).SetConfiguredActivePage(
						Page ? TComponentRef<TTabSheet>(*Page) : TComponentRef<TTabSheet>{});
				},
				&TTabSheet::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TPageControl>(C);
				},
				L"Configured initial page; empty selects the first ordered page. User navigation is current state only.", {},
				TReferenceLoadPhase::References, nullptr, Detail::TCollectionAccess::PrepareActivePage, {}, TReferenceDeletion::Clear)
				.WithCompiledRead("GetConfiguredActivePage")
				.WithCategory(TPropertyCategory::Layout) };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(
			std::array{ TPropertyAssignment{ "TabStop", true }, TPropertyAssignment{ "TabPosition", std::int64_t{ 0 } },
				TPropertyAssignment{ "Images", TComponentRef<TComponent>{} }, TPropertyAssignment{ "ActivePage", TComponentRef<TComponent>{} } });
		const std::array<std::string_view, 1> Withheld{ "Caption" };

		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TPageControl,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit>(Events),
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, true, false }, nullptr,
			Detail::ValidatePagesComposition, Detail::ValidatePagesGraph, Withheld, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TPageControl::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TPage::StaticIdentity()
{
	static const TClassIdentity Id("TPage", &TTabSheet::StaticIdentity());
	return Id;
}

const TClassIdentity& TPage::GetClassIdentity() const
{
	return StaticIdentity();
}

TPage::TPage(TConstructionKey Key)
	: TTabSheet(Key)
{
	SetBackgroundColor(TParentColor{});
}

const TClassDescriptor& TPage::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		return TClassDescriptor(StaticIdentity(), &TTabSheet::StaticClass(), std::move(Colors.Properties), {}, TClassConstruction::Concrete,
			std::move(Colors.Defaults), std::move(Colors.Groups), {}, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "TabVisible" });
	}();
	return Type;
}

std::optional<TContentColorDefaults> TPage::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

std::optional<TThemeElement> TPage::GetThemeElement() const
{
	return std::nullopt;
}

const TClassIdentity& TNotebook::StaticIdentity()
{
	static const TClassIdentity Id("TNotebook", &TPageControl::StaticIdentity(),
		[]
		{
			auto Traits = TPageControl::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 150 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TNotebook::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TNotebook::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		Colors.Properties.push_back(MakeProperty<TNotebook, std::int64_t, &TNotebook::GetPageIndex, &TNotebook::SetPageIndex>(
			"PageIndex", nullptr, TPropertyRole::RuntimeOnly)
				.WithCategory(TPropertyCategory::Layout));
		Colors.Defaults.push_back({ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 150 } } });
		return TClassDescriptor(StaticIdentity(), &TPageControl::StaticClass(), std::move(Colors.Properties), {}, TClassConstruction::Concrete,
			std::move(Colors.Defaults), std::move(Colors.Groups), {}, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "TabPosition" });
	}();
	return Type;
}

TNotebook::TNotebook(TConstructionKey Key)
	: TPageControl(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 150 });
	SetBackgroundColor(TParentColor{});
}

std::optional<TContentColorDefaults> TNotebook::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

bool TNotebook::EraseNativeContentBackground(HDC Dc)
{
	return Detail::TNativeContentAccess::FillBackground(*this, Dc);
}

TPage& TNotebook::GetPage(std::size_t Index) const
{
	return static_cast<TPage&>(TPageControl::GetPage(Index));
}

TComponentRef<TPage> TNotebook::GetActivePage() const
{
	const auto Current = TPageControl::GetActivePage();
	return Current ? TComponentRef<TPage>(static_cast<TPage&>(*Current.Get())) : TComponentRef<TPage>{};
}

void TNotebook::SetActivePage(TComponentRef<TPage> Page)
{
	SetConfiguredActivePage(Page);
}

TPage& TNotebook::AddPage(std::wstring_view Caption)
{
	auto Pending = MakeComponent<TPage>(GetConstructionContext());
	Pending->SetCaption(Caption);
	return Adopt(std::move(Pending));
}

int TNotebook::GetPageIndex() const
{
	const auto Current = GetActivePage();
	for (std::size_t I = 0; I < GetPageCount(); ++I)
		if (&GetPage(I) == Current.Get())
			return static_cast<int>(I);
	return -1;
}

void TNotebook::SetPageIndex(int Index)
{
	if (Index < -1 || (Index >= 0 && static_cast<std::size_t>(Index) >= GetPageCount()))
		throw std::out_of_range("Notebook page index is outside its pages.");
	SetConfiguredActivePage(Index < 0 ? TComponentRef<TTabSheet>{} : TComponentRef<TTabSheet>(GetPage(Index)));
}

bool TPageControl::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (HasPageTabs() &&
		(Detail::DarkTabMessage(GetHandle(), Message, WParam, LParam, Result) ||
			Detail::TCollectionAccess::PageMessage(*this, Message, WParam, LParam, Result)))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TPageControl::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& H = *reinterpret_cast<const NMHDR*>(LParam);
		Result = 0;
		if (Detail::TCollectionAccess::NotificationSuppressed(*this, H) || !Detail::TCollectionAccess::InputActive(*this) ||
			(GetMode() != TCreationMode::Design && !IsApplicationReady()))
			return true;
		return Detail::TCollectionAccess::PageNotify(*this, H, Result);
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

void TCompiledFormWrites::SheetCaption(TTabSheet& Control, const std::wstring& Caption)
{
	using namespace Detail;
	Control.SetLocalCaption(Caption);
}
