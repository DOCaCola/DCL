HRESULT TNativeProvider::Realize()
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::VirtualizedItem))
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			return DispatchCommand(B, TAccessibleOperation::Realize);
		});
}

HRESULT TNativeProvider::FindItemByProperty(IRawElementProviderSimple* Start, PROPERTYID Property, VARIANT Value, IRawElementProviderSimple** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	TAccessibleItemQuery Query;
	switch (Property)
	{
		case 0:
			break;
		case UIA_NamePropertyId:
		case UIA_AutomationIdPropertyId:
			if (Value.vt != VT_BSTR)
				return E_INVALIDARG;
			Query.Property = Property == UIA_NamePropertyId ? TAccessibleItemProperty::Name : TAccessibleItemProperty::AutomationId;
			if (Value.bstrVal)
				Query.Text = { Value.bstrVal, SysStringLen(Value.bstrVal) };
			break;
		case UIA_SelectionItemIsSelectedPropertyId:
		case UIA_HasKeyboardFocusPropertyId:
			if (Value.vt != VT_BOOL)
				return E_INVALIDARG;
			Query.Property =
				Property == UIA_HasKeyboardFocusPropertyId ? TAccessibleItemProperty::HasKeyboardFocus : TAccessibleItemProperty::IsSelected;
			Query.Flag = Value.boolVal != VARIANT_FALSE;
			break;
		default:
			return E_INVALIDARG;
	}
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			if (!B.Patterns().Contains(TAccessiblePattern::ItemContainer))
				return UIA_E_NOTSUPPORTED;
			std::optional<TAccessiblePartId> After;
			if (Start)
			{
				ComPtr<IUnknown> Identity;
				if (FAILED(Start->QueryInterface(IID_PPV_ARGS(&Identity))))
					return E_INVALIDARG;
				ComPtr<IRawElementProviderFragment> Fragment;
				TVariantValue Runtime;
				Runtime.Value.vt = VT_ARRAY | VT_I4;
				if (FAILED(Start->QueryInterface(IID_PPV_ARGS(&Fragment))) || FAILED(Fragment->GetRuntimeId(&Runtime.Value.parray)))
					return E_INVALIDARG;
				const auto Id = Runtime.Value.parray;
				VARTYPE Type{};
				LONG Lower{}, Upper{};
				if (!Id || SafeArrayGetDim(Id) != 1 || FAILED(SafeArrayGetVartype(Id, &Type)) || Type != VT_I4 ||
					FAILED(SafeArrayGetLBound(Id, 1, &Lower)) || FAILED(SafeArrayGetUBound(Id, 1, &Upper)) || Lower != 0 || Upper != 4)
					return E_INVALIDARG;
				ULONG Low{}, High{};
				LONG Index = 3;
				if (FAILED(SafeArrayGetElement(Id, &Index, &Low)))
					return E_INVALIDARG;
				++Index;
				if (FAILED(SafeArrayGetElement(Id, &Index, &High)))
					return E_INVALIDARG;
				const auto Root = B.RootBinding();
				const auto Part = (static_cast<TAccessiblePartId>(High) << 32) | Low;
				std::shared_ptr<TNativeBinding> Previous;
				if (const auto Found = Root->Parts.find(Part); Found != Root->Parts.end())
					Previous = Found->second;
				else if (auto Child = TNativeAccessibilityAccess::FindChildSource(*B.Source(), { B.Owner, Part }))
					Previous = Child->State->Root.lock();
				if (!Previous || static_cast<IRawElementProviderSimple*>(Previous->Provider.Get()) != Identity.Get())
					return E_INVALIDARG;
				if (!Previous->Current())
					throw TUnavailable{};
				After = Previous->SemanticPart;
			}
			const auto Match = TAccessibilityAccess::Peer(*B.Owner.Get())->FindItem(B.SemanticPart, After, Query);
			if (!B.Current())
				throw TUnavailable{};
			if (!Match.Supported)
				return E_INVALIDARG;
			if (Match.Target)
			{
				auto Target = ExposedReference(*Match.Target, B);
				if (!B.Current())
					throw TUnavailable{};
				*Out = static_cast<IRawElementProviderSimple*>(Target.Detach());
			}
			return S_OK;
		});
}

HRESULT TNativeProvider::ReadGridInteger(int* Out, PROPERTYID Property)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = 0;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			TVariantValue Value;
			if (!ReadAccessibleProperty(B.Read(), Property, Value.Value))
				return UIA_E_NOTSUPPORTED;
			if (!B.Current())
				throw TUnavailable{};
			*Out = Value.Value.lVal;
			return S_OK;
		});
}

HRESULT TNativeProvider::GetItem(int Row, int Column, IRawElementProviderSimple** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto Snapshot = B.Read();
			if (!Snapshot.Patterns.Contains(TAccessiblePattern::Grid) || !Snapshot.Grid)
				return UIA_E_NOTSUPPORTED;
			if (Row < 0 || Column < 0 || Row >= Snapshot.Grid->Rows || Column >= Snapshot.Grid->Columns)
				return E_INVALIDARG;
			const auto Source = B.Source();
			const auto Target = Source->Adapter->GridTarget(*Source, B.SemanticPart, Row, Column);
			if (!B.Current() || !Source->Current())
				throw TUnavailable{};
			ComPtr<TNativeProvider> Provider;
			if (Target)
				Provider = ExposedRoute(*Target, B);
			if (!B.Current())
				throw TUnavailable{};
			if (Provider)
			{
				*Out = static_cast<IRawElementProviderSimple*>(Provider.Detach());
			}
			return S_OK;
		});
}

HRESULT TNativeProvider::get_ContainingGrid(IRawElementProviderSimple** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto Snapshot = B.Read();
			if (!Snapshot.Patterns.Contains(TAccessiblePattern::GridItem) || !Snapshot.GridItem)
				return UIA_E_NOTSUPPORTED;
			const auto Provider = ExposedReference(Snapshot.GridItem->Container, B);
			if (!B.Current())
				throw TUnavailable{};
			*Out = static_cast<IRawElementProviderSimple*>(Provider.Get());
			(*Out)->AddRef();
			return S_OK;
		});
}

HRESULT TNativeProvider::get_RowOrColumnMajor(RowOrColumnMajor* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = RowOrColumnMajor_Indeterminate;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			TVariantValue Value;
			if (!ReadAccessibleProperty(B.Read(), UIA_TableRowOrColumnMajorPropertyId, Value.Value))
				return UIA_E_NOTSUPPORTED;
			if (!B.Current())
				throw TUnavailable{};
			*Out = static_cast<RowOrColumnMajor>(Value.Value.lVal);
			return S_OK;
		});
}

HRESULT TNativeProvider::ReadTableHeaders(SAFEARRAY** Out, bool Item, bool Columns)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto Snapshot = B.Read();
			if (!Snapshot.Patterns.Contains(Item ? TAccessiblePattern::TableItem : TAccessiblePattern::Table))
				return UIA_E_NOTSUPPORTED;
			const auto& References = Columns ? Snapshot.ColumnHeaders : Snapshot.RowHeaders;
			TVariantValue Array;
			Array.Value.vt = VT_ARRAY | VT_UNKNOWN;
			Array.Value.parray = SafeArrayCreateVector(VT_UNKNOWN, 0, static_cast<ULONG>(References.size()));
			if (!Array.Value.parray)
				return E_OUTOFMEMORY;
			for (LONG I = 0; I < static_cast<LONG>(References.size()); ++I)
			{
				const auto Provider = ExposedReference(References[I], B);
				if (!B.Current())
					throw TUnavailable{};
				const auto Code = SafeArrayPutElement(Array.Value.parray, &I, static_cast<IRawElementProviderSimple*>(Provider.Get()));
				if (FAILED(Code))
					return Code;
			}
			if (!B.Current())
				throw TUnavailable{};
			*Out = Array.Value.parray;
			Array.Value.vt = VT_EMPTY;
			return S_OK;
		});
}
