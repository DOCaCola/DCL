class TSelectionBulkPeer;

class TSelectionBulkControl final : public TPanel
{
public:
	explicit TSelectionBulkControl(TConstructionKey K)
		: TPanel(K)
	{
		for (auto& P : Parts)
			P = Detail::TAccessibilityAccess::NewPartId(*this);
	}

	std::array<TAccessiblePartId, 40> Parts{};
	TIndexSet Selected;

	void Set(const TIndexSet& Value)
	{
		TDispatchScope Dispatch(GetContext());
		Selected = Value;
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
};

class TSelectionBulkPeer final : public TAccessiblePeer
{
	TComponentRef<TSelectionBulkControl> Owner;

public:
	explicit TSelectionBulkPeer(TSelectionBulkControl& C)
		: TAccessiblePeer(C)
		, Owner(C)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id && std::ranges::find(Owner.Get()->Parts, Id) == Owner.Get()->Parts.end())
			throw std::out_of_range("Bulk selection part unavailable.");
		return { TAccessiblePattern::Legacy, Id ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Selection };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = *Owner.Get();
		auto S = Detail::ReadNativeAccessibleControl(C, TAccessibleRole::List, false, true);
		if (!Part)
		{
			S.SelectionPolicy = { true, false };
		}
		else
		{
			const auto At = std::ranges::find(C.Parts, Part);
			if (At == C.Parts.end())
				throw std::out_of_range("Bulk selection part unavailable.");
			S.Role = TAccessibleRole::ListItem;
			S.Selected = C.Selected.Contains(At - C.Parts.begin());
		}
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		std::vector<TAccessibleReference> Result;
		if (!Part)
			for (const auto P : Owner.Get()->Parts)
				Result.push_back({ Owner, P });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		return Part ? std::optional<TAccessibleReference>{ { Owner, 0 } } : std::nullopt;
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		std::vector<TAccessibleReference> Result;
		if (!Part)
			for (const auto I : Owner.Get()->Selected.GetValues())
				Result.push_back({ Owner, Owner.Get()->Parts[I] });
		return Result;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& C = *Owner.Get();
		const auto At = std::ranges::find(C.Parts, Request.Part);
		if (At == C.Parts.end())
			throw std::out_of_range("Bulk selection part unavailable.");
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("Selection requires no argument.");
		const auto Index = static_cast<std::size_t>(At - C.Parts.begin());
		const auto Current = C.Selected.GetValues();
		std::vector<std::size_t> Next(Current.begin(), Current.end());
		if (Request.Operation == TAccessibleOperation::Select)
			Next = { Index };
		else if (Request.Operation == TAccessibleOperation::AddToSelection)
			Next.push_back(Index);
		else if (Request.Operation == TAccessibleOperation::RemoveFromSelection)
			std::erase(Next, Index);
		else
			throw std::invalid_argument("Unsupported bulk selection operation.");
		C.Set(TIndexSet(Next));
	}
};

std::unique_ptr<TAccessiblePeer> TSelectionBulkControl::CreateAccessibilityPeer()
{
	return std::make_unique<TSelectionBulkPeer>(*this);
}

void SelectionModesBulkEvents()
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TSelectionBulkTag
	{
	};

	TNativeFixtureLease<TSelectionBulkTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetSelectionMode(TSelectionMode::MultiExtended);
	std::vector<std::wstring_view> Labels(40, L"member");
	List.SetItems(Labels);
	auto& Other = Root.Create<TSelectionBulkControl>();
	Other.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto Check = [&](TWinControl& C, const auto& Set)
	{
		auto Raw = NativeAccessibleRaw(C);
		const std::array<EVENTID, 1> Extra{ UIA_Selection_InvalidatedEventId };
		TAccessibilityEventClient Client(C.GetHandle(), false, nullptr, Extra);
		CHECK(Client.Code == S_OK);
		TAccessiblePublicationTrace Trace(C.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
		const auto Events = [&](std::size_t Begin)
		{
			std::vector<int> Values;
			for (const auto& O : Trace.Entries().subspan(Begin))
				if (std::string_view(O.Event) == "automation-raised")
				{
					CHECK(O.Code == S_OK);
					Values.push_back(static_cast<int>(O.Result));
				}
			return Values;
		};
		std::size_t Previous = 0;
		for (const std::size_t Count : { 19, 20, 21 })
		{
			const auto ClearBegin = Trace.Entries().size();
			Set(TIndexSet{});
			CHECK(Events(ClearBegin) == std::vector<int>(Previous, UIA_SelectionItem_ElementRemovedFromSelectionEventId));
			const auto Begin = Trace.Entries().size();
			std::vector<std::size_t> Values(Count);
			for (std::size_t I = 0; I < Count; ++I)
				Values[I] = I;
			Set(TIndexSet(Values));
			const auto Expected = Count > 20 ? std::vector<int>{ UIA_Selection_InvalidatedEventId }
											 : std::vector<int>(Count, UIA_SelectionItem_ElementAddedToSelectionEventId);
			CHECK(Events(Begin) == Expected);
			Client.Selection();
			CHECK(Client.Code == S_OK && Client.SelectedIds.size() == Count);
			Microsoft::WRL::ComPtr<IAccessible> Legacy;
			CHECK(Raw.As(&Legacy) == S_OK);
			VARIANT Chosen{};
			CHECK(Legacy->get_accSelection(&Chosen) == S_OK && Chosen.vt == VT_UNKNOWN);
			if (Chosen.vt != VT_UNKNOWN || !Chosen.punkVal)
				throw TScenarioFailure{};
			Microsoft::WRL::ComPtr<IEnumVARIANT> Enumeration;
			CHECK(Chosen.punkVal->QueryInterface(IID_PPV_ARGS(&Enumeration)) == S_OK);
			if (!Enumeration)
				throw TScenarioFailure{};
			unsigned Enumerated = 0;
			VARIANT Item{};
			ULONG Fetched = 0;
			HRESULT Next = S_OK;
			while ((Next = Enumeration->Next(1, &Item, &Fetched)) == S_OK && Fetched)
			{
				++Enumerated;
				CHECK(Item.vt == VT_DISPATCH);
				VariantClear(&Item);
			}
			CHECK(Next == S_FALSE && !Fetched);
			CHECK(Enumerated == Count);
			VariantClear(&Chosen);
			std::printf("SELECTION_BULK_THRESHOLD count=%zu events=%zu invalidated=%d%c", Count, Events(Begin).size(), Count > 20, 10);
			Previous = Count;
		}
		Set(TIndexSet{});
		unsigned Reports = 0;
		std::exception_ptr LastReport;
		F.App().GetOnDeferredFailure().BindRuntime(Root,
			[&](std::exception_ptr Error, TDeferredFailureSource Source)
			{
				++Reports;
				LastReport = Error;
				CHECK(Source == TDeferredFailureSource::ControlViews);
				try
				{
					std::rethrow_exception(Error);
				}
				catch (const std::bad_alloc&)
				{
				}
				catch (const std::system_error&)
				{
				}
				catch (...)
				{
					CHECK(false);
				}
			});
		std::vector<std::size_t> Large(21);
		for (std::size_t I = 0; I < Large.size(); ++I)
			Large[I] = I;
		const auto BeforeFailure = Trace.Entries().size();
		A::FailNotification(A::TNotificationFault::EventRaise);
		Set(TIndexSet(Large));
		CHECK(Reports == 1 && Events(BeforeFailure).empty());
		Set(TIndexSet(Large));
		CHECK(Reports == 1 && Events(BeforeFailure).empty());
		Set(TIndexSet{});
		CHECK(Events(BeforeFailure) == std::vector<int>{ UIA_Selection_InvalidatedEventId });
		A::FailNotification(A::TNotificationFault::SnapshotRead);
		Set(TIndexSet(Large));
		CHECK(Reports == 2);
		Large.push_back(21);
		Set(TIndexSet(Large));
		Set(TIndexSet{});
		CHECK(Reports == 2);
		CHECK(std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
				  [](const auto& O)
				  {
					  return std::string_view(O.Event) == "automation-raised" && O.Result == UIA_Selection_InvalidatedEventId;
				  }) == 5);
		const std::vector<TAccessibleClientExpectedEvent> Expected(5, { UIA_Selection_InvalidatedEventId, Client.RootRuntime });
		Client.Wait(
			[&](const auto& E)
			{
				return AccessibleClientSequenceMatches(E, UIA_Selection_InvalidatedEventId, Expected);
			});
		Client.Close();
		CHECK(AccessibleClientSequenceMatches(Client.Events(), UIA_Selection_InvalidatedEventId, Expected, true));
		const auto ApplicationError = F.App().GetLastException();
		const auto Report = F.App().GetLastDeferredFailure();
		const bool Same = Report && Report->Source == TDeferredFailureSource::ControlViews && Report->Exception == LastReport;
		std::printf("SELECTION_BULK_REPORT reports=%u exception=%d retained=%d source=%d identity=%d%c", Reports, bool(ApplicationError),
			bool(Report), Report ? static_cast<int>(Report->Source) : -1, Same, 10);
		CHECK(Reports == 2 && !ApplicationError && Same);
		F.App().GetOnDeferredFailure().Clear();
		return LastReport;
	};
	Check(List,
		[&](const TIndexSet& S)
		{
			List.SetSelectedIndices(S);
		});
	const auto LastReport = Check(Other,
		[&](const TIndexSet& S)
		{
			Other.Set(S);
		});
	const auto Report = F.App().GetLastDeferredFailure();
	CHECK(!F.App().GetLastException() && Report && Report->Source == TDeferredFailureSource::ControlViews && Report->Exception == LastReport);
}

void SelectionModesAccessibility()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	for (const auto Mode : { TSelectionMode::None, TSelectionMode::One, TSelectionMode::MultiSimple, TSelectionMode::MultiExtended })
	{
		struct TSelectionModesPeerTag
		{
		};

		TNativeFixtureLease<TSelectionModesPeerTag> F;
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui()));
		Root->Visible = false;
		auto& List = Root->Create<TListBox>();
		List.Parent = Root.get();
		List.SetSelectionMode(Mode);
		List.SetItems(std::array<std::wstring_view, 3>{ L"a", L"b", L"c" });
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		TToolbarAccessibleBoundary Boundary("selection-mode-query-and-operations");
		auto Raw = NativeAccessibleRaw(List), First = ToolbarChild(*Raw.Get(), 0), Second = ToolbarChild(*Raw.Get(), 1);
		TAccessibilityEventClient Client(List.GetHandle());
		CHECK(Client.Code == S_OK);
		Client.Selection();
		CHECK(Client.Code == S_OK && Client.SelectedIds.empty());
		auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
		BOOL Multiple = TRUE, Required = TRUE;
		CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK &&
			bool(Multiple) == (Mode == TSelectionMode::MultiSimple || Mode == TSelectionMode::MultiExtended));
		CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && !Required);
		ComPtr<IUnknown> Pattern;
		CHECK(First->GetPatternProvider(UIA_SelectionItemPatternId, &Pattern) == S_OK && bool(Pattern) == (Mode != TSelectionMode::None));
		if (Mode == TSelectionMode::None)
		{
			Client.Close();
			continue;
		}
		auto P = NativeAccessiblePattern<ISelectionItemProvider>(*First.Get(), UIA_SelectionItemPatternId);
		auto Q = NativeAccessiblePattern<ISelectionItemProvider>(*Second.Get(), UIA_SelectionItemPatternId);
		unsigned Calls = 0;
		List.GetOnSelectionChange().BindRuntime(*Root,
			[&](TComponent&)
			{
				++Calls;
				CHECK(!A::ComDepth());
			});

		const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
		CHECK(P->Select() == S_OK && List.GetCurrentSelectedCount() == 0);
		DrainAccessibleSourceCommands();
		CHECK(List.GetCurrentIndices() == TIndexSet{ 0 } && List.GetSelectedCount() == 0 && Calls == 1);
		CHECK(P->AddToSelection() == S_OK && P->Select() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Calls == 1);
		if (Multiple)
		{
			CHECK(Q->AddToSelection() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK((List.GetCurrentIndices() == TIndexSet{ 0, 1 } && Calls == 2));
			CHECK(P->Select() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK(List.GetCurrentIndices() == TIndexSet{ 0 } && Calls == 3);
			CHECK(Q->AddToSelection() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK(P->RemoveFromSelection() == S_OK);
			DrainAccessibleSourceCommands();
			CHECK(List.GetCurrentIndices() == TIndexSet{ 1 } && Calls == 5);
		}
		else
			CHECK(Q->AddToSelection() == UIA_E_INVALIDOPERATION);
		CHECK(Q->Select() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(List.GetCurrentIndices() == TIndexSet{ 1 });
		CHECK(Q->RemoveFromSelection() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(!List.GetCurrentIndex());
		List.Enabled = false;
		CHECK(P->Select() == UIA_E_ELEMENTNOTENABLED);
		List.Enabled = true;
		CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture);
		Client.Selection();
		CHECK(Client.Code == S_OK && Client.SelectedIds.empty());
		Client.Close();
		const auto Parts = Detail::TListBoxAccessibilityAccess::Parts(List);
		const std::vector<TAccessiblePartId> Before(Parts.begin(), Parts.end());
		const auto CheckRecreated = [&](bool CanMultiple, bool HasItem)
		{
			auto Live = NativeAccessibleRaw(List), Item = ToolbarChild(*Live.Get(), 0);
			auto Policy = NativeAccessiblePattern<ISelectionProvider>(*Live.Get(), UIA_SelectionPatternId);
			BOOL Many = TRUE, Needed = TRUE;
			CHECK(Policy->get_CanSelectMultiple(&Many) == S_OK && bool(Many) == CanMultiple);
			CHECK(Policy->get_IsSelectionRequired(&Needed) == S_OK && !Needed);
			ComPtr<IUnknown> Member;
			CHECK(Item->GetPatternProvider(UIA_SelectionItemPatternId, &Member) == S_OK && bool(Member) == HasItem);
		};
		if (Mode == TSelectionMode::One)
		{
			List.SetSelectionMode(TSelectionMode::MultiExtended);
			BOOL OldSelected = FALSE;
			CHECK(P->get_IsSelected(&OldSelected) == UIA_E_ELEMENTNOTAVAILABLE);
			CheckRecreated(true, true);
			auto Live = NativeAccessibleRaw(List), Item = ToolbarChild(*Live.Get(), 0);
			P = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
		}
		CHECK(P->Select() == S_OK);
		List.SetSelectionMode(TSelectionMode::None);
		DrainAccessibleSourceCommands();
		CHECK(!List.GetCurrentIndex());
		BOOL Selected = FALSE;
		CHECK(P->get_IsSelected(&Selected) == UIA_E_ELEMENTNOTAVAILABLE);
		CheckRecreated(false, false);
		CHECK(std::ranges::equal(Detail::TListBoxAccessibilityAccess::Parts(List), Before));
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
	{
		struct TSelectionModesDesignTag
		{
		};

		TNativeFixtureLease<TSelectionModesDesignTag> F;
		auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui(), TConstructionMode::Design()));
		Root->Visible = false;
		auto& List = Root->Create<TListBox>();
		List.Parent = Root.get();
		List.SetSelectionMode(TSelectionMode::MultiExtended);
		List.SetItems(std::array<std::wstring_view, 2>{ L"a", L"b" }, TIndexSet{ 0, 1 });
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(List), Item = ToolbarChild(*Raw.Get(), 0);
		ComPtr<IUnknown> Pattern;
		CHECK(Raw->GetPatternProvider(UIA_SelectionPatternId, &Pattern) == S_OK && !Pattern);
		CHECK(Item->GetPatternProvider(UIA_SelectionItemPatternId, &Pattern) == S_OK && !Pattern);
	}
	SelectionModesBulkEvents();
}

void SelectionEventsGrid()
{
	struct TSelectionEventsGridTag
	{
	};

	TNativeFixtureLease<TSelectionEventsGridTag> F;
	auto& Root = *F.Host();
	auto& Grid = Root.Adopt(MakeComponent<TPropertyGrid>(TConstructionContext(Root.GetContext(), {}, GetBuiltinFormComponents())));
	Grid.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	Grid.SetPropertySort(TPropertySort::Unsorted);
	AccessibilityPropertyGridMembers(Grid);
	CHECK(!F.App().GetLastException());
}

void SelectionEventsListViewRegression()
{
	using Microsoft::WRL::ComPtr;

	struct TSelectionEventsListViewTag
	{
	};

	TNativeFixtureLease<TSelectionEventsListViewTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetMultiSelect(true);
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 120 } }),
		TListItemCollection(std::array{ TListViewItem{ "a", L"A", "", {}, {} }, TListViewItem{ "b", L"B", "", {}, {} } }), TListGroupCollection{});
	List.SetCurrentSelection({ { "a", "b" }, "a", "a" });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	auto Row = AccessibleListViewRow(*Raw.Get(), 0);
	ComPtr<IRawElementProviderSimple> Item;
	CHECK(Row.As(&Item) == S_OK);
	auto Pattern = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	CHECK(Pattern->Select() == S_OK && List.GetCurrentSelection().Keys.size() == 2);
	DrainAccessibleSourceCommands();
	CHECK(List.GetCurrentSelection().Keys == std::vector<std::string>{ "a" } && Changes == 1);
	CHECK(Pattern->Select() == S_OK && Pattern->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Changes == 1);
	CHECK(Pattern->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(List.GetCurrentSelection().Keys.empty() && Changes == 2);
	CHECK(Pattern->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Changes == 2 && !F.App().GetLastException());
}
