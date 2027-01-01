template<bool Windowless>
struct TAccessibleFailureSourcesTag
{
};

template<bool Windowless>
struct TAccessibleFailureSources
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using TRaw = Microsoft::WRL::ComPtr<IRawElementProviderSimple>;
	TNativeFixtureLease<TAccessibleFailureSourcesTag<Windowless>> Lease;
	TForm& Root = *Lease.Host();
	std::shared_ptr<TAccessibleViewsState> State = std::make_shared<TAccessibleViewsState>();
	TAccessibleViewsControl& C = Root.Create<TAccessibleViewsControl>(State);
	TAccessibleAuxiliaryHost& Host;
	TRaw Primary, Auxiliary;
	unsigned Reports = 0;

	explicit TAccessibleFailureSources(bool Discover = true, bool ExtraRoot = false, bool SelectedChild = false)
		: Host(Root.Create<TAccessibleAuxiliaryHost>(C, State, Windowless, ExtraRoot ? C.SemanticPart : 0, SelectedChild))
	{
		C.Parent = &Root;
		Host.Parent = &Root;
		C.SetGeometry(TChildGeometry{ { 10, 10 }, 130, 70 });
		Host.SetGeometry(TChildGeometry{ { 180, 30 }, 170, 90 });
		C.SetAccessibleName(TExplicitAccessibleText{ std::wstring(16, L'A') });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		Primary = NativeAccessibleRaw(C);
		Lease.App().GetOnDeferredFailure().BindRuntime(Root,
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
		if (Discover)
			CHECK(DiscoverAuxiliary(Auxiliary) == S_OK && Auxiliary);
	}

	~TAccessibleFailureSources()
	{
		A::FailProjection(nullptr, 0);
		A::FailNotification(A::TNotificationFault::None);
		Lease.App().GetOnDeferredFailure().Clear();
	}

	HRESULT DiscoverAuxiliary(TRaw& Out)
	{
		Out.Reset();
		Microsoft::WRL::ComPtr<IAccessible> Legacy;
		auto Code = Detail::TNativeAccessibilityTestAccess::ClientObject(Host, IID_PPV_ARGS(&Legacy));
		if (FAILED(Code))
			return Code;
		TRaw Raw;
		Code = A::OwnedSource(Host, IID_PPV_ARGS(&Raw));
		if (FAILED(Code))
			return Code;
		if constexpr (!Windowless)
		{
			Out = Raw;
			return S_OK;
		}
		else
		{
			Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment, Child;
			Code = Raw.As(&Fragment);
			if (FAILED(Code))
				return Code;
			Code = Fragment->Navigate(NavigateDirection_FirstChild, &Child);
			return FAILED(Code) ? Code : Child ? Child.As(&Out) : E_UNEXPECTED;
		}
	}

	void Signal()
	{
		TDispatchScope Dispatch(Lease.Ui());
		Detail::TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	}

	void Name(std::size_t Size, wchar_t Value)
	{
		C.SetAccessibleName(TExplicitAccessibleText{ std::wstring(Size, Value) });
	}

	TAccessiblePartId NativePart() const
	{
		return Windowless ? C.AuxiliaryPart : 0;
	}
};

unsigned AccessibleSourceNameRaises(HWND Window)
{
	const auto Entries = TAccessiblePublicationTrace::Entries();
	return static_cast<unsigned>(std::count_if(Entries.begin(), Entries.end(),
		[&](const auto& O)
		{
			return O.Window == Window && std::string_view(O.Event) == "property-raise" && O.Result == UIA_NamePropertyId;
		}));
}
