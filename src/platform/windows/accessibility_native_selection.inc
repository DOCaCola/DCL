HRESULT TNativeProvider::GetSelection(SAFEARRAY** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto Selected = B.Selection();
			auto Array = SafeArrayCreateVector(VT_UNKNOWN, 0, static_cast<ULONG>(Selected.size()));
			if (!Array)
				return E_OUTOFMEMORY;
			try
			{
				for (LONG I = 0; I < static_cast<LONG>(Selected.size()); ++I)
				{
					const auto Provider = ExposedReference(Selected[I], B);
					CheckProtocol(SafeArrayPutElement(Array, &I, static_cast<IRawElementProviderSimple*>(Provider.Get())),
						"SafeArrayPutElement accessible selection");
				}
			}
			catch (...)
			{
				SafeArrayDestroy(Array);
				throw;
			}
			*Out = Array;
			return S_OK;
		});
}

HRESULT TNativeProvider::get_CanSelectMultiple(BOOL* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = FALSE;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Selection))
				return UIA_E_NOTSUPPORTED;
			*Out = S.SelectionPolicy.Multiple ? TRUE : FALSE;
			return S_OK;
		});
}

HRESULT TNativeProvider::get_IsSelectionRequired(BOOL* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = FALSE;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Selection))
				return UIA_E_NOTSUPPORTED;
			*Out = S.SelectionPolicy.Required ? TRUE : FALSE;
			return S_OK;
		});
}

HRESULT TNativeProvider::get_IsSelected(BOOL* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = FALSE;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::SelectionItem))
				return UIA_E_NOTSUPPORTED;
			*Out = S.Selected ? TRUE : FALSE;
			return S_OK;
		});
}

HRESULT TNativeProvider::get_SelectionContainer(IRawElementProviderSimple** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			if (!B.Patterns().Contains(TAccessiblePattern::SelectionItem))
				return UIA_E_NOTSUPPORTED;
			const auto Container = B.SelectionContainer();
			*Out = static_cast<IRawElementProviderSimple*>(Container->Provider.Get());
			(*Out)->AddRef();
			return S_OK;
		});
}

HRESULT TNativeProvider::SelectItem(TAccessibleOperation Operation)
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto Source = B.Source();
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::SelectionItem))
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			try
			{
				Operation = Source->Adapter->SelectionOperation(Operation);
			}
			catch (const std::invalid_argument&)
			{
				throw;
			}
			catch (const std::out_of_range&)
			{
				throw;
			}
			catch (const std::logic_error&)
			{
				return UIA_E_INVALIDOPERATION;
			}
			if (!SelectionEligible(B, S, Operation))
				return UIA_E_INVALIDOPERATION;
			if (Operation == TAccessibleOperation::AddToSelection && S.Selected)
				return S_OK;
			if (Operation == TAccessibleOperation::RemoveFromSelection && !S.Selected)
				return S_OK;
			if (Operation == TAccessibleOperation::Select && S.Selected)
			{
				const auto Container = B.SelectionContainer();
				if (!Container->Read().SelectionPolicy.BulkRevision && Container->Selection().size() == 1)
					return S_OK;
			}
			return DispatchCommand(B, Operation);
		});
}

HRESULT TNativeProvider::Select()
{
	return SelectItem(TAccessibleOperation::Select);
}

HRESULT TNativeProvider::AddToSelection()
{
	return SelectItem(TAccessibleOperation::AddToSelection);
}

HRESULT TNativeProvider::RemoveFromSelection()
{
	return SelectItem(TAccessibleOperation::RemoveFromSelection);
}
