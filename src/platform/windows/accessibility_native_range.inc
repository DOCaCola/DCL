HRESULT TNativeProvider::TRangeValue::QueryInterface(REFIID Id, void** Out)
{
	return Provider_.QueryInterface(Id, Out);
}

ULONG TNativeProvider::TRangeValue::AddRef()
{
	return Provider_.AddRef();
}

ULONG TNativeProvider::TRangeValue::Release()
{
	return Provider_.Release();
}

HRESULT TNativeProvider::TRangeValue::ReadNumber(double* Out, PROPERTYID Property)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = 0;
	return Provider_.Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			TVariantValue Value;
			if (!ReadAccessibleProperty(B.Read(), Property, Value.Value))
				return UIA_E_NOTSUPPORTED;
			*Out = Value.Value.dblVal;
			return S_OK;
		});
}

HRESULT TNativeProvider::TRangeValue::get_IsReadOnly(BOOL* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = FALSE;
	return Provider_.Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			TVariantValue Value;
			if (!ReadAccessibleProperty(B.Read(), UIA_RangeValueIsReadOnlyPropertyId, Value.Value))
				return UIA_E_NOTSUPPORTED;
			*Out = Value.Value.boolVal != VARIANT_FALSE;
			return S_OK;
		});
}

HRESULT TNativeProvider::TRangeValue::SetValue(double Value)
{
	return Provider_.Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::RangeValue) || !S.Range)
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			if (S.Range->ReadOnly)
				return UIA_E_INVALIDOPERATION;
			if (!std::isfinite(Value) || Value < S.Range->Minimum || Value > S.Range->Maximum)
				return E_INVALIDARG;
			if (Value == S.Range->Value)
				return S_OK;
			return Provider_.DispatchCommand(B, TAccessibleOperation::SetRangeValue, Value);
		});
}
