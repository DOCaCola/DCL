class TMultipleSelectionPeer;

class TMultipleSelectionFixture final : public TPanel
{
public:
	explicit TMultipleSelectionFixture(TConstructionKey Key)
		: TPanel(Key)
	{
		for (auto& Id : Parts)
			Id = Detail::TAccessibilityAccess::NewPartId(*this);
	}

	std::array<TAccessiblePartId, 3> Parts{};
	unsigned Mask = 3;
	std::wstring ModelName;

	void SetMask(unsigned Value)
	{
		TDispatchScope Dispatch(GetContext());
		Mask = Value;
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
};

class TMultipleSelectionPeer final : public TAccessiblePeer
{
public:
	explicit TMultipleSelectionPeer(TMultipleSelectionFixture& C)
		: TAccessiblePeer(C)
		, Owner_(C)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
			(void)Index(Id);
		return { TAccessiblePattern::Legacy, Id ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Selection };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = *Owner_.Get();
		auto S = Detail::ReadNativeAccessibleControl(C, TAccessibleRole::List, false, true);
		if (!Part)
		{
			S.Name = C.ModelName;
			S.SelectionPolicy = { true, false };
			return S;
		}
		const auto I = Index(Part);
		S.Role = TAccessibleRole::ListItem;
		S.Name = L"multi " + std::to_wstring(I);
		S.Selected = (C.Mask & (1u << I)) != 0;
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			Index(Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		for (const auto Id : Owner_.Get()->Parts)
			Result.push_back({ TComponentRef<TComponent>(*Owner_.Get()), Id });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return {};
		Index(Part);
		return TAccessibleReference{ TComponentRef<TComponent>(*Owner_.Get()), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			Index(Part);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		auto& C = *Owner_.Get();
		for (std::size_t I = 0; I < C.Parts.size(); ++I)
			if (C.Mask & (1u << I))
				Result.push_back({ TComponentRef<TComponent>(C), C.Parts[I] });
		return Result;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = *Owner_.Get();
		const auto Bit = 1u << Index(R.Part);
		if (R.Operation == TAccessibleOperation::Select)
			C.SetMask(Bit);
		else if (R.Operation == TAccessibleOperation::AddToSelection)
			C.SetMask(C.Mask | Bit);
		else if (R.Operation == TAccessibleOperation::RemoveFromSelection)
			C.SetMask(C.Mask & ~Bit);
		else
			throw std::invalid_argument("Unsupported multiple selection fixture operation.");
	}

private:
	std::size_t Index(TAccessiblePartId Part) const
	{
		const auto& Ids = Owner_.Get()->Parts;
		const auto I = std::find(Ids.begin(), Ids.end(), Part);
		if (!Part || I == Ids.end())
			throw std::out_of_range("Multiple selection fixture part missing.");
		return static_cast<std::size_t>(I - Ids.begin());
	}

	TComponentRef<TMultipleSelectionFixture> Owner_;
};

std::unique_ptr<TAccessiblePeer> TMultipleSelectionFixture::CreateAccessibilityPeer()
{
	return std::make_unique<TMultipleSelectionPeer>(*this);
}

struct TAccessibleMultipleSelectionTag
{
};

struct TAccessibleMultipleEventTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Target = nullptr;
	inline static unsigned Added = 0, Removed = 0, Selected = 0, Structure = 0, Properties = 0;

	explicit TAccessibleMultipleEventTrace(HWND W)
	{
		Target = W;
		Added = Removed = Selected = Structure = Properties = 0;
		Previous = A::Observe(Observe);
	}

	~TAccessibleMultipleEventTrace()
	{
		A::Observe(Previous);
		Target = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		const std::string_view E(O.Event);
		if (O.Window == Target)
		{
			if (E == "automation-raise")
			{
				if (O.Result == UIA_SelectionItem_ElementAddedToSelectionEventId)
					++Added;
				if (O.Result == UIA_SelectionItem_ElementRemovedFromSelectionEventId)
					++Removed;
				if (O.Result == UIA_SelectionItem_ElementSelectedEventId)
					++Selected;
			}
			if (E == "structure-raise")
				++Structure;
			if (E == "property-raise")
				++Properties;
		}
		if (O.Window == Target && (E.starts_with("automation-") || E.starts_with("structure-") || E.starts_with("property-")))
			std::printf("ACCESSIBILITY_NATIVE_EVENT event=%s presentation=%llu part=%llu id=%lld hr=%08lx\n", O.Event,
				static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long long>(O.Part), static_cast<long long>(O.Result),
				static_cast<unsigned long>(O.Code));
		if (Previous)
			Previous(O);
	}
};

void AccessibilityMultipleSelectionTransport()
{
	using Microsoft::WRL::ComPtr;
	TNativeFixtureLease<TAccessibleMultipleSelectionTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Control = Root.Create<TMultipleSelectionFixture>();
	Control.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto Focus = GetFocus();
	TAccessibleMultipleEventTrace Trace(Control.GetHandle());
	using Emitted = TAccessibleMultipleEventTrace;
	auto Raw = NativeAccessibleRaw(Control);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	BOOL Multiple = FALSE;
	CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && Multiple);
	TAccessibilityEventClient Client(Control.GetHandle());
	CHECK(Client.Code == S_OK);
	if (Client.Code != S_OK)
		throw std::runtime_error("Subscribed multiple selection client missing.");
	Client.Trace("subscribed");
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedNames == std::vector<std::wstring>({ L"multi 0", L"multi 1" }));
	Client.Trace("initial-selection");
	CHECK(Emitted::Added == 0 && Emitted::Removed == 0 && Emitted::Selected == 0 && Emitted::Structure == 0 && Emitted::Properties == 0);
	CHECK(Client.SelectedIds.size() == 2 && Client.SelectedIds[0] != Client.SelectedIds[1]);
	if (Client.SelectedIds.size() != 2)
		throw std::runtime_error("Multiple selected identities missing.");
	const auto OriginalIds = Client.SelectedIds;
	auto Legacy = NativeAccessiblePattern<ILegacyIAccessibleProvider>(*Raw.Get(), UIA_LegacyIAccessiblePatternId);
	ComPtr<IAccessible> Msaa;
	CHECK(Legacy->GetIAccessible(&Msaa) == S_OK);
	VARIANT Chosen{};
	CHECK(Msaa->get_accSelection(&Chosen) == S_OK && Chosen.vt == VT_UNKNOWN);
	if (Chosen.vt != VT_UNKNOWN)
		throw std::runtime_error("Multiple legacy selection enumerator missing.");
	ComPtr<IEnumVARIANT> Items;
	CHECK(Chosen.punkVal->QueryInterface(IID_PPV_ARGS(&Items)) == S_OK);
	VariantClear(&Chosen);
	if (!Items)
		throw std::runtime_error("Multiple legacy selection enumeration interface missing.");
	VARIANT Values[2]{};
	ULONG Fetched = 0;
	CHECK(Items->Next(2, Values, &Fetched) == S_OK && Fetched == 2);
	CHECK(Values[0].vt == VT_DISPATCH && Values[1].vt == VT_DISPATCH && Values[0].pdispVal != Values[1].pdispVal);
	for (auto& V : Values)
		VariantClear(&V);
	CHECK(Items->Reset() == S_OK && Items->Skip(1) == S_OK);
	ComPtr<IEnumVARIANT> Clone;
	CHECK(Items->Clone(&Clone) == S_OK);
	CHECK(Clone->Next(2, Values, &Fetched) == S_FALSE && Fetched == 1 && Values[0].vt == VT_DISPATCH);
	VariantClear(&Values[0]);
	CHECK(Items->Next(1, Values, nullptr) == S_OK);
	VariantClear(&Values[0]);
	CHECK(Items->Next(1, Values, &Fetched) == S_FALSE && Fetched == 0);
	const auto Count = [](const auto& Events, int Id)
	{
		return std::count_if(Events.begin(), Events.end(),
			[&](const auto& E)
			{
				return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == Id;
			});
	};
	Control.SetMask(1);
	Client.Wait(
		[&](const auto& E)
		{
			return Count(E, UIA_SelectionItem_ElementSelectedEventId) >= 1;
		});
	Client.Trace("singleton");
	auto Events = Client.Events();
	const auto Selected = std::find_if(Events.begin(), Events.end(),
		[](const auto& E)
		{
			return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_SelectionItem_ElementSelectedEventId;
		});
	CHECK(Selected != Events.end() && Selected->Code == S_OK && Selected->Runtime == OriginalIds[0]);
	Control.SetMask(3);
	Client.Wait(
		[&](const auto& E)
		{
			return Count(E, UIA_SelectionItem_ElementAddedToSelectionEventId) >= 1;
		});
	Client.Trace("added");
	Events = Client.Events();
	const auto Added = std::find_if(Events.begin(), Events.end(),
		[](const auto& E)
		{
			return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_SelectionItem_ElementAddedToSelectionEventId;
		});
	CHECK(Added != Events.end() && Added->Code == S_OK && Added->Runtime == OriginalIds[1]);
	CHECK(Count(Events, UIA_SelectionItem_ElementRemovedFromSelectionEventId) == 0);
	Control.SetMask(3);
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds == OriginalIds);
	Client.Trace("same-mask");
	Events = Client.Events();
	CHECK(Emitted::Added == 1 && Emitted::Removed == 0 && Emitted::Selected == 1 && Emitted::Structure == 0 && Emitted::Properties == 0 &&
		Count(Events, UIA_SelectionItem_ElementAddedToSelectionEventId) >= 1 && Count(Events, UIA_SelectionItem_ElementSelectedEventId) >= 1 &&
		std::none_of(Events.begin(), Events.end(),
			[](const auto& E)
			{
				return E.Kind == TAccessibleClientEvent::TKind::Structure;
			}));
	CHECK(std::all_of(Events.begin(), Events.end(),
		[&](const auto& E)
		{
			return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Code == S_OK &&
				((E.Id == UIA_SelectionItem_ElementAddedToSelectionEventId && E.Runtime == OriginalIds[1]) ||
					(E.Id == UIA_SelectionItem_ElementSelectedEventId && E.Runtime == OriginalIds[0]));
		}));
	const auto ActualFocus = GetFocus();
	const auto Exception = Fixture.App().GetLastException();

	if (Exception)
		try
		{
			std::rethrow_exception(Exception);
		}
		catch (const std::exception& E)
		{
			std::printf("ACCESSIBILITY_SELECTION_EXCEPTION what=[%s]\n", E.what());
		}
		catch (...)
		{
			std::puts("ACCESSIBILITY_SELECTION_EXCEPTION unknown=1");
		}
	CHECK(ActualFocus == Focus && !Exception);
	std::puts(
		"ACCESSIBILITY_MULTIPLE_SELECTION real_client=1 two_selected_ids=1 legacy_enumerator=1 clone_reset_skip=1 singleton_selected=1 canonical_add=1 stable_ids=1 no_removed_alias=1 no_focus=1");
}
