class TSharedSelectionControl;

class TSharedSelectionAdapter final : public Detail::TNativeAccessibleSourceAdapter
{
public:
	TSharedSelectionAdapter(TSharedSelectionControl&, TAccessiblePartId);
	Detail::TNativeAccessiblePresentationReference Resolve(
		const Detail::TNativeAccessiblePresentationSource&, const TAccessibleReference&) const override;

private:
	TComponentRef<TComponent> Owner_;
	TAccessiblePartId Mirror_;
};

class TSharedSelectionControl final : public TCustomControl
{
public:
	explicit TSharedSelectionControl(TConstructionKey Key)
		: TCustomControl(Key)
		, Mirror(Detail::TAccessibilityAccess::NewPartId(*this))
		, Items{ Detail::TAccessibilityAccess::NewPartId(*this), Detail::TAccessibilityAccess::NewPartId(*this),
			Detail::TAccessibilityAccess::NewPartId(*this) }
	{
		auto Adapter = std::make_shared<const TSharedSelectionAdapter>(*this, Mirror);
		Detail::TNativeAccessibilityTestAccess::ConfigureSource(*this, *this, Adapter);
		Detail::TNativeAccessibilityTestAccess::ConfigureChildSource(*this, *this, Mirror, Mirror, Adapter);
	}

	const TAccessiblePartId Mirror;
	const std::array<TAccessiblePartId, 3> Items;
	std::array<bool, 3> Members{};
	bool Multiple = false;
	unsigned UnobservedReads = 0;

	void SetMembers(std::array<bool, 3> Next)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (Members == Next)
			return;
		Detail::TAccessiblePublicationBatch Publication(GetContext());
		Members = Next;
		Signal();
	}

	void Signal()
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		Detail::TAccessibilityAccess::Changed(*this,
			std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection }, TAccessibleChange{ Mirror, TAccessibleChangeKind::Selection } });
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	void Paint(HDC Dc, const RECT& Bounds) override
	{
		FillRect(Dc, &Bounds, GetSysColorBrush(COLOR_WINDOW));
	}
};

TSharedSelectionAdapter::TSharedSelectionAdapter(TSharedSelectionControl& C, TAccessiblePartId Mirror)
	: Owner_(C)
	, Mirror_(Mirror)
{
}

Detail::TNativeAccessiblePresentationReference TSharedSelectionAdapter::Resolve(
	const Detail::TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const
{
	if (Reference.Owner.GetIdentity() != Owner_.GetIdentity())
		return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
	const auto Root = Source.Kind == Detail::TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
	if (!Root)
		throw std::out_of_range("Selection fixture root missing.");
	if (!Reference.Part)
		return { Root, 0 };
	const auto Mirror = TNativeAccessibleSourceAdapter::Resolve(*Root, { Owner_, Mirror_ });
	return { Mirror.Source, Reference.Part };
}

class TSharedSelectionPeer final : public TAccessiblePeer
{
public:
	explicit TSharedSelectionPeer(TSharedSelectionControl& C)
		: TAccessiblePeer(C)
		, Owner_(C)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& C = *Owner_.Get();
		if (!Id || Id == C.Mirror)
			return { TAccessiblePattern::Legacy, TAccessiblePattern::Selection };
		(void)IndexOf(C, Id);
		return { TAccessiblePattern::Legacy, TAccessiblePattern::SelectionItem };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		if (!Detail::TNativeAccessibilityTestAccess::ComDepth() && (Part == C.Items[1] || Part == C.Items[2]))
			++C.UnobservedReads;
		auto S = Detail::ReadNativeAccessibleControl(C, TAccessibleRole::List, false, false);
		S.Focusable = S.Focused = false;
		if (!Part || Part == C.Mirror)
		{
			S.Name = Part ? L"Mirror" : L"Selection root";
			S.SelectionPolicy = { C.Multiple, false };
			return S;
		}
		const auto Index = IndexOf(C, Part);
		S.Role = TAccessibleRole::ListItem;
		S.Name = std::wstring(1, static_cast<wchar_t>(L'A' + Index));
		S.Selected = C.Members[Index];
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		if (!Part)
			return { { Owner_, C.Mirror } };
		if (Part != C.Mirror)
		{
			(void)IndexOf(C, Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		for (const auto Item : C.Items)
			Result.push_back({ Owner_, Item });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		if (!Part)
			return TAccessibleReference{ TComponentRef<TComponent>(*C.GetParent()), 0 };
		if (Part == C.Mirror)
			return TAccessibleReference{ Owner_, 0 };
		(void)IndexOf(C, Part);
		return TAccessibleReference{ Owner_, C.Mirror };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		if (Part && Part != C.Mirror)
		{
			(void)IndexOf(C, Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		for (std::size_t I = 0; I < C.Items.size(); ++I)
			if (C.Members[I])
				Result.push_back({ Owner_, C.Items[I] });
		return Result;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& C = *Owner_.Get();
		const auto Index = IndexOf(C, Request.Part);
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("Selection requires no argument.");
		auto Next = C.Members;
		if (Request.Operation == TAccessibleOperation::Select)
		{
			Next = {};
			Next[Index] = true;
		}
		else if (Request.Operation == TAccessibleOperation::AddToSelection)
			Next[Index] = true;
		else if (Request.Operation == TAccessibleOperation::RemoveFromSelection)
			Next[Index] = false;
		else
			throw std::invalid_argument("Unsupported selection fixture operation.");
		C.SetMembers(Next);
	}

private:
	static std::size_t IndexOf(const TSharedSelectionControl& C, TAccessiblePartId Part)
	{
		const auto Found = std::ranges::find(C.Items, Part);
		if (Found == C.Items.end())
			throw std::out_of_range("Selection fixture item missing.");
		return static_cast<std::size_t>(Found - C.Items.begin());
	}

	TComponentRef<TSharedSelectionControl> Owner_;
};

std::unique_ptr<TAccessiblePeer> TSharedSelectionControl::CreateAccessibilityPeer()
{
	return std::make_unique<TSharedSelectionPeer>(*this);
}

struct TSharedSelectionTag
{
};

void AccessibilityClientSequenceMatcher()
{
	constexpr auto Id = UIA_SelectionItem_ElementSelectedEventId;
	const std::vector<TAccessibleClientExpectedEvent> Server{ { Id, { 1 } }, { Id, { 2 } }, { Id, { 1 } }, { Id, { 1 } } };
	const auto Arrival = [](const TAccessibleClientExpectedEvent& Value, DWORD Thread)
	{
		TAccessibleClientEvent E{ TAccessibleClientEvent::TKind::Automation, Value.Id };
		E.RequestedId = Value.Id;
		E.Runtime = Value.Runtime;
		E.CallbackThread = Thread;
		return E;
	};
	std::vector<TAccessibleClientEvent> Values;
	Values.push_back(Arrival(Server[0], 10));
	Values.push_back(Arrival(Server[0], 20));
	Values.push_back(Arrival(Server[1], 10));
	Values.push_back(Arrival(Server[2], 10));
	Values.push_back(Arrival(Server[2], 20));
	Values.push_back(Arrival(Server[3], 10));
	CHECK(AccessibleClientSequenceMatches(Values, Id, Server));
	auto MissingEpoch = Values;
	MissingEpoch.pop_back();
	CHECK(!AccessibleClientSequenceMatches(MissingEpoch, Id, Server));
	auto Unraised = Values;
	Unraised.back().Runtime = { 9 };
	CHECK(!AccessibleClientSequenceMatches(Unraised, Id, Server));
	auto WrongOrder = Values;
	WrongOrder.push_back(Arrival(Server[1], 20));
	WrongOrder.push_back(Arrival(Server[0], 20));
	WrongOrder.push_back(Arrival(Server[1], 20));
	CHECK(!AccessibleClientSequenceMatches(WrongOrder, Id, Server));
	auto TwoFull = Values;
	for (const auto& E : Server)
		TwoFull.push_back(Arrival(E, 30));
	CHECK(AccessibleClientSequenceMatches(TwoFull, Id, Server));
	CHECK(AccessibleClientSequenceMatches({}, Id, {}));
	std::vector<TAccessibleClientEvent> Split{ Arrival(Server[1], 20), Arrival(Server[0], 10), Arrival(Server[2], 30), Arrival(Server[3], 10) };
	CHECK(AccessibleClientSequenceMatches(Split, Id, Server));
	Split.pop_back();
	CHECK(!AccessibleClientSequenceMatches(Split, Id, Server));
	Split.push_back(Arrival(Server[1], 30));
	CHECK(!AccessibleClientSequenceMatches(Split, Id, Server));
	const std::vector<TAccessibleClientExpectedEvent> Repeated(3, Server[0]);
	Split.clear();
	for (const auto Thread : { 10u, 20u, 30u, 20u, 10u, 40u })
		Split.push_back(Arrival(Server[0], Thread));
	CHECK(AccessibleClientSequenceMatches(Split, Id, Repeated));
	Split.pop_back();
	CHECK(!AccessibleClientSequenceMatches(Split, Id, Repeated));
}

void AccessibilitySharedSelectionEvents()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	using Fault = A::TNotificationFault;
	AccessibilityClientSequenceMatcher();
	TNativeFixtureLease<TSharedSelectionTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TSharedSelectionControl>();
	C.Parent = &Root;
	C.SetGeometry(TChildGeometry{ { 10, 10 }, 180, 80 });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(C);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	CHECK(A::DomainCount(C) == 1);
	TAccessibleWinEvents WinEvents;
	wchar_t NativeClass[256]{};
	const auto ClassLength = GetClassNameW(C.GetHandle(), NativeClass, 256);
	std::printf("SHARED_SELECTION_NATIVE_HOST hwnd=%p class=%ls class_length=%d native_selection_messages=none fixture=SetMembers-Changed\n",
		C.GetHandle(), NativeClass, ClassLength);
	TAccessiblePublicationTrace Trace(C.GetHandle());
	unsigned Reports = 0;
	Fixture.App().GetOnDeferredFailure().BindRuntime(Root,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Reports;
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
	const auto Raised = [&](EVENTID Id, bool Attempt = false)
	{
		return std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
			[&](const auto& O)
			{
				return std::string_view(O.Event) == (Attempt ? "automation-raise" : "automation-raised") && O.Result == Id &&
					(Attempt || O.Code == S_OK);
			});
	};
	const auto Selected = [&]
	{
		return Raised(UIA_SelectionItem_ElementSelectedEventId);
	};
	C.UnobservedReads = 0;
	C.SetMembers({ true, false, false });
	CHECK(A::DomainCount(C) == 2 && C.UnobservedReads == 0 && Selected() == 1);
	auto ItemA = AccessibleComboSelected(*Selection.Get());
	ComPtr<IRawElementProviderFragment> Main, Mirror;
	CHECK(Raw.As(&Main) == S_OK && Main->Navigate(NavigateDirection_FirstChild, &Mirror) == S_OK && Mirror);
	ComPtr<IRawElementProviderSimple> MirrorRaw;
	CHECK(Mirror.As(&MirrorRaw) == S_OK);
	auto MirrorSelection = NativeAccessiblePattern<ISelectionProvider>(*MirrorRaw.Get(), UIA_SelectionPatternId);
	CHECK(AccessibleComboSelected(*MirrorSelection.Get()) == ItemA);
	ComPtr<IRawElementProviderFragment> FirstItem, SecondItem;
	CHECK(Mirror->Navigate(NavigateDirection_FirstChild, &FirstItem) == S_OK && FirstItem);
	CHECK(FirstItem->Navigate(NavigateDirection_NextSibling, &SecondItem) == S_OK && SecondItem);
	ComPtr<IRawElementProviderSimple> FirstRaw, SecondRaw;
	CHECK(FirstItem.As(&FirstRaw) == S_OK && SecondItem.As(&SecondRaw) == S_OK);
	const auto TraceOptions = [](const char* Label, IRawElementProviderSimple* Provider)
	{
		ProviderOptions Options{};
		const auto Code = Provider->get_ProviderOptions(&Options);
		std::printf("SHARED_SELECTION_PROVIDER label=%s provider=%p options=%d hr=%08lx\n", Label, static_cast<void*>(Provider),
			static_cast<int>(Options), static_cast<unsigned long>(Code));
	};
	TraceOptions("root", Raw.Get());
	TraceOptions("mirror", MirrorRaw.Get());
	TraceOptions("item-A", FirstRaw.Get());
	TraceOptions("item-B", SecondRaw.Get());
	std::printf("SHARED_SELECTION_SUBSCRIBE_BEGIN tick=%llu owner=%llu item_a=%llu item_b=%llu server_selected=%lld\n",
		static_cast<unsigned long long>(GetTickCount64()), static_cast<unsigned long long>(C.GetIdentity()),
		static_cast<unsigned long long>(C.Items[0]), static_cast<unsigned long long>(C.Items[1]), static_cast<long long>(Selected()));
	const auto BeforeSubscription = Trace.Entries().size();
	TAccessibilityEventClient Client(C.GetHandle());
	CHECK(Client.Code == S_OK);
	const auto SelectedRuntime = [&]
	{
		Client.Selection();
		CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 1);
		if (Client.Code != S_OK || Client.SelectedIds.size() != 1)
			throw std::runtime_error("Shared selection client identity missing.");
		return Client.SelectedIds.front();
	};
	const auto RuntimeA = SelectedRuntime();
	const auto Boundary = [&](const char* Phase)
	{
		std::printf("SHARED_SELECTION_PHASE phase=%s tick=%llu attempts=%lld raises=%lld added=%lld removed=%lld reports=%u\n", Phase,
			static_cast<unsigned long long>(GetTickCount64()), static_cast<long long>(Raised(UIA_SelectionItem_ElementSelectedEventId, true)),
			static_cast<long long>(Selected()), static_cast<long long>(Raised(UIA_SelectionItem_ElementAddedToSelectionEventId)),
			static_cast<long long>(Raised(UIA_SelectionItem_ElementRemovedFromSelectionEventId)), Reports);
		Client.Trace(Phase);
	};
	Boundary("subscribed-before-B");
	C.SetMembers({ false, true, false });
	CHECK(Selected() == 2);
	const auto RuntimeB = SelectedRuntime();
	Boundary("B");
	C.SetMembers({ true, false, false });
	CHECK(Selected() == 3 && AccessibleComboSelected(*Selection.Get()) == ItemA);
	Boundary("A-again");
	A::FailProjection(C.GetHandle(), 0);
	C.SetMembers({ false, true, false });
	CHECK(Reports == 1 && Selected() == 4);
	C.Signal();
	CHECK(Reports == 1 && Selected() == 4);
	Boundary("projection-catchup-B");
	A::FailNotification(Fault::EventRaise);
	C.SetMembers({ true, false, false });
	CHECK(Reports == 2 && Selected() == 4 && Raised(UIA_SelectionItem_ElementSelectedEventId, true) == 5);
	C.Signal();
	CHECK(Reports == 2 && Selected() == 4);
	Boundary("failed-A-no-replay");
	C.SetMembers({ false, true, false });
	CHECK(Selected() == 5);
	Boundary("final-B");
	C.Multiple = true;
	C.Signal();
	C.SetMembers({ true, true, false });
	CHECK(Raised(UIA_SelectionItem_ElementAddedToSelectionEventId) == 1);
	C.SetMembers({ true, false, false });
	CHECK(Selected() == 6 && Raised(UIA_SelectionItem_ElementRemovedFromSelectionEventId) == 0);
	C.SetMembers({ false, false, false });
	CHECK(Raised(UIA_SelectionItem_ElementRemovedFromSelectionEventId) == 1);
	C.SetMembers({ false, false, false });
	C.Signal();
	CHECK(Selected() == 6 && Raised(UIA_SelectionItem_ElementAddedToSelectionEventId) == 1 &&
		Raised(UIA_SelectionItem_ElementRemovedFromSelectionEventId) == 1 && Reports == 2);
	const auto CheckRuntime = [&](IRawElementProviderFragment& Provider, const auto& Runtime)
	{
		const auto Item = AccessibleItemRuntime(Provider);
		CHECK(!Client.RootRuntime.empty() && !Item.empty() && Item.front() == UiaAppendRuntimeId &&
			Runtime.size() >= Client.RootRuntime.size() + Item.size() - 1 &&
			std::equal(Client.RootRuntime.begin(), Client.RootRuntime.end(), Runtime.begin()) &&
			std::equal(Item.begin() + 1, Item.end(), Runtime.end() - static_cast<std::ptrdiff_t>(Item.size() - 1)));
	};
	CheckRuntime(*FirstItem.Get(), RuntimeA);
	CheckRuntime(*SecondItem.Get(), RuntimeB);
	CHECK(RuntimeA != RuntimeB);
	std::vector<TAccessibleClientExpectedEvent> Server;
	for (const auto& O : Trace.Entries().subspan(BeforeSubscription))
		if (std::string_view(O.Event) == "automation-raised" && O.Result == UIA_SelectionItem_ElementSelectedEventId && O.Code == S_OK)
		{
			CHECK(O.Canonical == FirstRaw.Get() || O.Canonical == SecondRaw.Get());
			Server.push_back({ static_cast<int>(O.Result), O.Canonical == FirstRaw.Get() ? RuntimeA : RuntimeB });
		}
	CHECK(Server.size() == 5);
	try
	{
		Client.Wait(
			[&](const auto& Events)
			{
				return AccessibleClientSequenceMatches(Events, UIA_SelectionItem_ElementSelectedEventId, Server);
			});
	}
	catch (...)
	{
		(void)AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementSelectedEventId, Server, true);
		throw;
	}
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedNames.empty());
	Client.Close();
	CHECK(Client.Code == S_OK);
	Boundary("final");
	const auto Events = Client.Events();
	const auto Received = std::count_if(Events.begin(), Events.end(),
		[](const auto& E)
		{
			return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_SelectionItem_ElementSelectedEventId;
		});
	std::printf("SHARED_SELECTION_CLIENT_COUNT actual=%lld server_post_subscription=5 server_attempts=%lld server_raises=%lld\n",
		static_cast<long long>(Received), static_cast<long long>(Raised(UIA_SelectionItem_ElementSelectedEventId, true)),
		static_cast<long long>(Selected()));
	for (const auto& O : Trace.Entries())
		if ((std::string_view(O.Event) == "automation-raise" || std::string_view(O.Event) == "automation-raised") &&
			O.Result == UIA_SelectionItem_ElementSelectedEventId)
			std::printf("SHARED_SELECTION_SERVER event=%s tick=%llu provider=%p owner=%llu epoch=%llu presentation=%llu part=%llu hr=%08lx\n",
				O.Event, static_cast<unsigned long long>(O.Tick), O.Canonical, static_cast<unsigned long long>(O.OwnerIdentity),
				static_cast<unsigned long long>(O.SelectionEpoch), static_cast<unsigned long long>(O.Presentation),
				static_cast<unsigned long long>(O.Part), static_cast<unsigned long>(O.Code));
	CHECK(AccessibleClientSequenceMatches(Events, UIA_SelectionItem_ElementSelectedEventId, Server, true));
	CHECK(!Trace.Overflow && !Fixture.App().GetLastException());
	Fixture.App().GetOnDeferredFailure().Clear();
	std::puts(
		"ACCESSIBILITY_SHARED_SELECTION_EVENTS lazy_first=1 shared_capture_once=1 same_target=1 selected=6 added=1 removed=1 projection_catchup_quiet=1 failed_attempt_no_replay=1 aba=1 singleton_result=1 noop_quiet=1 real_client=1");
}

class TVirtualTableFixture final : public TPanel
{
public:
	using TPanel::TPanel;
	static constexpr int Rows = 2000, Columns = 15;
	std::vector<TAccessiblePartId> Reads;
	int Revision = 0;
	int RowCount = Rows;

	void Refresh(TAccessibleChangeKind Kind = TAccessibleChangeKind::Properties)
	{
		++Revision;
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, Kind } });
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
};

class TVirtualTablePeer final : public TAccessiblePeer
{
public:
	explicit TVirtualTablePeer(TVirtualTableFixture& C)
		: TAccessiblePeer(C)
		, Owner(C)
	{
		Ids.reserve(C.Rows * (1 + C.Columns));
		for (int I = 0; I < C.Rows * (1 + C.Columns); ++I)
			Ids.push_back(NewPartId());
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (!Id)
			return { TAccessiblePattern::Legacy, TAccessiblePattern::Grid };
		if (Index(Id) % Stride)
			return { TAccessiblePattern::Legacy, TAccessiblePattern::GridItem };
		return { TAccessiblePattern::Legacy };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto& C = *Owner.Get();
		C.Reads.push_back(Id);
		auto S = Detail::ReadNativeAccessibleControl(C, TAccessibleRole::DataGrid, true, false);
		if (!Id)
		{
			S.Grid = TAccessibleGrid{ C.RowCount, C.Columns };
		}
		else
		{
			const int I = Index(Id);
			S.Role = TAccessibleRole::DataItem;
			S.View = I % Stride ? TAccessibleViewMembership::Control : TAccessibleViewMembership::Raw;
			if (I % Stride)
			{
				S.GridItem = TAccessibleGridItem{ { Owner, 0 }, I / Stride, I % Stride - 1 };
			}
		}
		S.Name = std::to_wstring(C.Revision);
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		std::vector<TAccessibleReference> Result;
		if (!Id)
		{
			for (int R = 0; R < Owner.Get()->RowCount; ++R)
				Result.push_back({ Owner, Ids[R * Stride] });
		}
		else if (const auto I = Index(Id); I % Stride == 0)
		{
			for (int C = 1; C < Stride; ++C)
				Result.push_back({ Owner, Ids[I + C] });
		}
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return {};
		const auto I = Index(Id);
		return TAccessibleReference{ Owner, I % Stride ? Ids[I - I % Stride] : 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override
	{
		return {};
	}

	void Execute(const TAccessibleRequest&) override
	{
		throw std::invalid_argument("Read-only table.");
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId) const override
	{
		return { true, {} };
	}

	TAccessibleLookup GridCell(TAccessiblePartId Id, int R, int C) const override
	{
		return Id ? TAccessibleLookup{} : TAccessibleLookup{ true, TAccessibleReference{ Owner, Ids.at(R * Stride + C + 1) } };
	}

private:
	static constexpr int Stride = TVirtualTableFixture::Columns + 1;
	TComponentRef<TVirtualTableFixture> Owner;
	std::vector<TAccessiblePartId> Ids;

	int Index(TAccessiblePartId Id) const
	{
		const auto I = std::lower_bound(Ids.begin(), Ids.end(), Id);
		if (I == Ids.end() || *I != Id || I - Ids.begin() >= Owner.Get()->RowCount * Stride)
			throw std::out_of_range("Unavailable table member.");
		return static_cast<int>(I - Ids.begin());
	}
};

std::unique_ptr<TAccessiblePeer> TVirtualTableFixture::CreateAccessibilityPeer()
{
	return std::make_unique<TVirtualTablePeer>(*this);
}

void AccessibilityVirtualTablePublication()
{
	TNativeFixtureLease<TVirtualTableFixture> Fixture;
	auto& Host = *Fixture.Host();
	auto& Table = Host.Create<TVirtualTableFixture>();
	Table.Parent = &Host;
	RealizeHost(Host, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Table);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid->GetItem(1999, 14, &Cell) == S_OK && Cell);
	VARIANT Content{};
	CHECK(Cell->GetPropertyValue(UIA_IsContentElementPropertyId, &Content) == S_OK && Content.vt == VT_BOOL && Content.boolVal == VARIANT_FALSE);
	TAccessiblePublicationTrace Trace(Table.GetHandle());
	const auto Raised = [&](std::string_view Event, IRawElementProviderSimple* Provider, LRESULT Notification)
	{
		return std::ranges::any_of(Trace.Entries(),
			[&](const auto& O)
			{
				return O.Event == Event && O.Canonical == Provider && O.Result == Notification && O.Code == S_OK;
			});
	};
	Table.Reads.clear();
	Table.Refresh();
	CHECK(Raised("property-raised", Cell.Get(), UIA_NamePropertyId));
	CHECK(Table.Reads.size() == 3 && std::ranges::count(Table.Reads, TAccessiblePartId{}) == 1);
	VARIANT Name{};
	CHECK(Cell->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"1");
	VariantClear(&Name);
	Cell.Reset();
	Table.Reads.clear();
	Table.Refresh();
	CHECK(Table.Reads == std::vector<TAccessiblePartId>{ TAccessiblePartId{} });
	CHECK(Grid->GetItem(1999, 14, &Cell) == S_OK && Cell);
	--Table.RowCount;
	Table.Refresh(TAccessibleChangeKind::Structure);
	CHECK(Raised("structure-raised", Raw.Get(), StructureChangeType_ChildrenInvalidated));
	CHECK(Cell->GetPropertyValue(UIA_NamePropertyId, &Name) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(!Fixture.App().GetLastException());
}
