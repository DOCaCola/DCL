std::shared_ptr<IAccPropServices> AcquireAnnotationServices();
constexpr GUID MenuAcceleratorProperty{ 0x514865df, 0x2557, 0x4cb9, { 0xae, 0xed, 0x6c, 0xed, 0x08, 0x4c, 0xe5, 0x2c } };

const MSAAPROPID& MenuAnnotationProperty(unsigned I)
{
	switch (I)
	{
		case 0:
			return PROPID_ACC_NAME;
		case 1:
			return PROPID_ACC_DESCRIPTION;
		case 2:
			return FullDescription_Property_GUID;
		case 3:
			return PROPID_ACC_ROLE;
		case 4:
			return MenuAcceleratorProperty;
		default:
			std::terminate();
	}
}

struct TMenuAnnotationValues
{
	std::optional<std::wstring> Name, Description, FullDescription, Accelerator;
	std::optional<long> Role;

	unsigned Mask() const noexcept
	{
		return (Name ? 1u : 0u) | (Description ? 2u : 0u) | (FullDescription ? 4u : 0u) | (Role ? 8u : 0u) | (Accelerator ? 16u : 0u);
	}

	const std::optional<std::wstring>& Text(unsigned I) const
	{
		if (I == 0)
			return Name;
		if (I == 1)
			return Description;
		if (I == 2)
			return FullDescription;
		return Accelerator;
	}

	std::optional<std::wstring>& Text(unsigned I)
	{
		if (I == 0)
			return Name;
		if (I == 1)
			return Description;
		if (I == 2)
			return FullDescription;
		return Accelerator;
	}

	friend bool operator==(const TMenuAnnotationValues&, const TMenuAnnotationValues&) = default;
};
class TMenuAnnotationServer;

struct TMenuAnnotationSlot
{
	HMENU Menu;
	DWORD Child;
	TComponentRef<TMenuItem> Item;
	TMenuItemKind Kind;
	std::wstring Caption, Shortcut;
	TMenuAnnotationValues Applied;
	bool Registered = false, Registering = false;
	long NativeRole = ROLE_SYSTEM_MENUITEM;
	TMenuAnnotationServer* Server = nullptr;
#ifdef DCL_RUNTIME_INSTRUMENTED
	std::uint64_t SetCalls = 0, ClearCalls = 0;
	HRESULT SetResult = S_OK, ClearResult = S_OK;
#endif
};
#ifdef DCL_RUNTIME_INSTRUMENTED
thread_local TCommandTestAccess::TAnnotationCounts MenuAnnotationCounts{};
thread_local TCommandTestAccess::TAnnotationObserver MenuAnnotationObserver = nullptr;

void ObserveMenuAnnotation(const char* Event, const TMenuAnnotationSlot& Slot, unsigned Mask, HRESULT Result = S_OK)
{
	if (MenuAnnotationObserver)
		MenuAnnotationObserver({ Event, Slot.Menu, Slot.Child, Slot.Item.GetIdentity(), Mask, Result, IsMenu(Slot.Menu) != FALSE });
}

#define DCL_MENU_ANNOTATION_OBSERVE(...) ObserveMenuAnnotation(__VA_ARGS__)
#define DCL_MENU_ANNOTATION_COUNT(Field) (++MenuAnnotationCounts.Field)
#else
#define DCL_MENU_ANNOTATION_OBSERVE(...) ((void)0)
#define DCL_MENU_ANNOTATION_COUNT(Field) ((void)0)
#endif
struct TMenuAnnotations;

struct TMenuAnnotationServerState
{
	TMenuAnnotations* Owner;
	const DWORD Thread = GetCurrentThreadId();
};

class TMenuAnnotationServer final : public IAccPropServer
{
	std::atomic<ULONG> References_{ 1 };
	std::weak_ptr<TMenuAnnotationServerState> State_;
	const HMENU Menu_;
	const DWORD Child_;

public:
	TMenuAnnotationServer(const std::shared_ptr<TMenuAnnotationServerState>& State, HMENU Menu, DWORD Child)
		: State_(State)
		, Menu_(Menu)
		, Child_(Child)
	{
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Id, void** Out) override
	{
		if (!Out)
			return E_POINTER;
		*Out = nullptr;
		if (Id == IID_IUnknown || Id == IID_IAccPropServer)
		{
			*Out = static_cast<IAccPropServer*>(this);
			AddRef();
			return S_OK;
		}
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return References_.fetch_add(1, std::memory_order_relaxed) + 1;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		const auto Count = References_.fetch_sub(1, std::memory_order_acq_rel) - 1;
		if (!Count)
			delete this;
		return Count;
	}

	HRESULT STDMETHODCALLTYPE GetPropValue(const BYTE*, DWORD, MSAAPROPID, VARIANT*, BOOL*) override;
};

struct TMenuAnnotations
{
	std::vector<TMenuAnnotationSlot> Slots = std::vector<TMenuAnnotationSlot>(0);
	std::shared_ptr<IAccPropServices> Services;
	std::shared_ptr<TMenuAnnotationServerState> ServerState;
	bool Applying = false, Pending = false;

	~TMenuAnnotations() noexcept
	{
		if (ServerState)
			ServerState->Owner = nullptr;
		Clear();
		for (auto& Slot : Slots)
			if (Slot.Server)
				Slot.Server->Release();
	}

	bool Empty() const noexcept
	{
		return std::none_of(Slots.begin(), Slots.end(),
			[](const auto& S)
			{
				return S.Registered;
			});
	}

	static std::array<MSAAPROPID, 5> Properties()
	{
		return { MenuAnnotationProperty(0), MenuAnnotationProperty(1), MenuAnnotationProperty(2), MenuAnnotationProperty(3),
			MenuAnnotationProperty(4) };
	}

	static void Check(HRESULT Result, const char* Operation)
	{
		if (FAILED(Result))
			throw std::system_error(static_cast<int>(Result), std::system_category(), Operation);
	}

	void Ensure()
	{
		if (Services)
			return;
		CommandCall(TCommandFault::MenuAnnotationCreate);
		auto State = std::make_shared<TMenuAnnotationServerState>(this);
		Services = AcquireAnnotationServices();
		ServerState = std::move(State);
		DCL_MENU_ANNOTATION_COUNT(ServicesCreated);
	}

	HRESULT ClearSlot(TMenuAnnotationSlot& Slot)
	{
		const auto Props = Properties();
		DCL_MENU_ANNOTATION_OBSERVE("cleanup-clear-before", Slot, 31);
		const auto H = Services->ClearHmenuProps(Slot.Menu, Slot.Child, Props.data(), static_cast<int>(Props.size()));
		DCL_MENU_ANNOTATION_COUNT(LifetimeClears);
#ifdef DCL_RUNTIME_INSTRUMENTED
		++Slot.ClearCalls;
		Slot.ClearResult = H;
#endif
		if (SUCCEEDED(H))
		{
			Slot.Registered = false;
			Slot.Applied = {};
			if (auto* Previous = std::exchange(Slot.Server, nullptr))
				Previous->Release();
		}
		DCL_MENU_ANNOTATION_OBSERVE("cleanup-clear-after", Slot, 31, H);
		return H;
	}

	void Clear() noexcept
	{
		for (auto& Slot : Slots)
			if (Slot.Registered && FAILED(ClearSlot(Slot)))
				FatalNativeCleanup();
	}

	bool ClearPositions(HMENU Menu, DWORD First, DWORD Last, const std::function<bool()>& Current)
	{
		if (Applying)
		{
			Pending = true;
			return false;
		}
		Applying = true;

		struct TWork
		{
			bool& Flag;

			~TWork()
			{
				Flag = false;
			}
		} Work{ Applying };

		for (auto& Slot : Slots)
		{
			if (!Current())
				return false;
			if (Slot.Menu != Menu || Slot.Child < First || Slot.Child > Last || !Slot.Registered)
				continue;
			Check(ClearSlot(Slot), "Clear displaced menu annotation server");
			if (!Current())
				return false;
		}
		return Current();
	}

	bool Apply(std::vector<TMenuAnnotationValues>& Values, const std::function<bool()>& Current)
	{
		const auto Props = Properties();
		for (std::size_t N = 0; N < Slots.size(); ++N)
		{
			if (!Current())
				return false;
			auto& Slot = Slots[N];
			auto& Next = Values[N];
			if (!(Slot.Applied == Next))
			{
				Slot.Applied = std::move(Next);
				DCL_MENU_ANNOTATION_OBSERVE("cache-published", Slot, Slot.Applied.Mask());
				if (!Current())
					return false;
			}
			if (Slot.Registered && !Slot.Applied.Mask())
			{
				Check(ClearSlot(Slot), "Clear menu annotation server");
				if (!Current())
					return false;
			}
			if (Slot.Registered || !Slot.Applied.Mask())
				continue;
			Ensure();
			if (!Current())
				return false;
			DCL_MENU_ANNOTATION_OBSERVE("set-before", Slot, 31);
			if (!Current())
				return false;
			CommandCall(TCommandFault::MenuAnnotationSet);
			if (!Slot.Server)
				Slot.Server = new TMenuAnnotationServer(ServerState, Slot.Menu, Slot.Child);
			Slot.Registering = true;
			const auto H = Services->SetHmenuPropServer(Slot.Menu, Slot.Child, Props.data(), static_cast<int>(Props.size()), Slot.Server, ANNO_THIS);
			Slot.Registering = false;
#ifdef DCL_RUNTIME_INSTRUMENTED
			++Slot.SetCalls;
			Slot.SetResult = H;
#endif
			if (SUCCEEDED(H))
				Slot.Registered = true;
			DCL_MENU_ANNOTATION_COUNT(Sets);
			DCL_MENU_ANNOTATION_OBSERVE("set-after", Slot, 31, H);
			Check(H, "Register menu annotation server");
			if (!Current())
				return false;
		}
		return Current();
	}
};

HRESULT STDMETHODCALLTYPE TMenuAnnotationServer::GetPropValue(const BYTE* Identity, DWORD Length, MSAAPROPID Property, VARIANT* Value, BOOL* Has)
{
	if (!Value || !Has)
		return E_POINTER;
	VariantInit(Value);
	*Has = FALSE;
	const auto State = State_.lock();
	if (!State)
		return S_OK;
	if (State->Thread != GetCurrentThreadId())
		return RPC_E_WRONG_THREAD;
	if (!State->Owner)
		return S_OK;
	auto& Owner = *State->Owner;
	HMENU Menu = nullptr;
	DWORD Child = 0;
	if (FAILED(Owner.Services->DecomposeHmenuIdentityString(Identity, Length, &Menu, &Child)))
		return S_OK;
	if (Menu != Menu_ || Child != Child_)
		return S_OK;
	const auto Slot = std::find_if(Owner.Slots.begin(), Owner.Slots.end(),
		[&](const auto& S)
		{
			return S.Menu == Menu && S.Child == Child;
		});
	if (Slot == Owner.Slots.end() || Slot->Server != this || (!Slot->Registered && !Slot->Registering))
		return S_OK;
	unsigned I = 0;
	for (; I < 5; ++I)
		if (Property == MenuAnnotationProperty(I))
			break;
	if (I == 5)
		return S_OK;
	if (I == 3)
	{
		if (!Slot->Applied.Role)
			return S_OK;
		Value->vt = VT_I4;
		Value->lVal = *Slot->Applied.Role;
		*Has = TRUE;
		return S_OK;
	}
	const auto& Text = Slot->Applied.Text(I);
	if (!Text)
		return S_OK;
	if (Text->size() > std::numeric_limits<UINT>::max())
		return E_OUTOFMEMORY;
	const auto Result = SysAllocStringLen(Text->data(), static_cast<UINT>(Text->size()));
	if (!Result)
		return E_OUTOFMEMORY;
	Value->vt = VT_BSTR;
	Value->bstrVal = Result;
	*Has = TRUE;
	return S_OK;
}
