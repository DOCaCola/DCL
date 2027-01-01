HRESULT TNativeProvider::DispatchCommand(TNativeBinding& B, TAccessibleOperation Operation, TAccessibleArgument Argument)
{
	auto& C = *B.Owner.Get();
	if (C.GetMode() != TCreationMode::Runtime)
		return UIA_E_INVALIDOPERATION;
	auto& Commands = TNativeAccessibilityAccess::Queue(*B.Input.Get());
	if (!Commands)
		Commands = std::make_shared<TNativeAccessibilityQueue>(B.Session);
	try
	{
		Commands->Dispatch(C, B.Presentation, { B.SemanticPart, Operation, std::move(Argument) });
	}
	catch (const std::out_of_range&)
	{
		return UIA_E_ELEMENTNOTAVAILABLE;
	}
	catch (const std::invalid_argument&)
	{
		return E_INVALIDARG;
	}
	catch (const std::logic_error&)
	{
		return UIA_E_INVALIDOPERATION;
	}
	return S_OK;
}

bool ValidAccessibleValueText(std::wstring_view Text)
{
	if (Text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)() - 1))
		return false;
	for (std::size_t I = 0; I < Text.size(); ++I)
	{
		const auto C = Text[I];
		if (!C)
			return false;
		if (C >= 0xd800 && C <= 0xdbff)
		{
			if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
				return false;
		}
		else if (C >= 0xdc00 && C <= 0xdfff)
			return false;
	}
	return true;
}

HRESULT TNativeProvider::WriteValue(std::wstring_view Text)
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Value))
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			if (S.ReadOnly)
				return UIA_E_INVALIDOPERATION;
			if (!ValidAccessibleValueText(Text))
				return E_INVALIDARG;
			return DispatchCommand(B, TAccessibleOperation::SetValue, std::wstring(Text));
		});
}

HRESULT TNativeProvider::get_IsReadOnly(BOOL* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = FALSE;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Value))
				return UIA_E_NOTSUPPORTED;
			*Out = S.ReadOnly;
			return S_OK;
		});
}

std::optional<TAccessibleScrollAmount> ScrollFromProtocol(ScrollAmount Amount)
{
	switch (Amount)
	{
		case ScrollAmount_LargeDecrement:
			return TAccessibleScrollAmount::LargeDecrement;
		case ScrollAmount_SmallDecrement:
			return TAccessibleScrollAmount::SmallDecrement;
		case ScrollAmount_NoAmount:
			return TAccessibleScrollAmount::None;
		case ScrollAmount_LargeIncrement:
			return TAccessibleScrollAmount::LargeIncrement;
		case ScrollAmount_SmallIncrement:
			return TAccessibleScrollAmount::SmallIncrement;
		default:
			return {};
	}
}

HRESULT TNativeProvider::Scroll(ScrollAmount Horizontal, ScrollAmount Vertical)
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Scroll) || !S.Scroll)
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			const auto H = ScrollFromProtocol(Horizontal), V = ScrollFromProtocol(Vertical);
			if (!H || !V)
				return E_INVALIDARG;
			if ((*H != TAccessibleScrollAmount::None && !S.Scroll->HorizontalScrollable) ||
				(*V != TAccessibleScrollAmount::None && !S.Scroll->VerticalScrollable))
				return UIA_E_INVALIDOPERATION;
			if (*H == TAccessibleScrollAmount::None && *V == TAccessibleScrollAmount::None)
				return S_OK;
			return DispatchCommand(B, TAccessibleOperation::Scroll, TAccessibleScrollRequest{ *H, *V });
		});
}

HRESULT TNativeProvider::SetScrollPercent(double Horizontal, double Vertical)
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Scroll) || !S.Scroll)
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			const auto Valid = [](double N)
			{
				return std::isfinite(N) && (N == -1 || (N >= 0 && N <= 100));
			};
			if (!Valid(Horizontal) || !Valid(Vertical))
				return E_INVALIDARG;
			if ((Horizontal != -1 && !S.Scroll->HorizontalScrollable) || (Vertical != -1 && !S.Scroll->VerticalScrollable))
				return UIA_E_INVALIDOPERATION;
			if (Horizontal == -1 && Vertical == -1)
				return S_OK;
			return DispatchCommand(B, TAccessibleOperation::SetScrollPercent, TAccessibleScrollPercent{ Horizontal, Vertical });
		});
}

HRESULT TNativeProvider::ScrollIntoView()
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::ScrollItem))
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			return DispatchCommand(B, TAccessibleOperation::ScrollIntoView);
		});
}

template<class O, class V>
HRESULT TNativeProvider::ReadScroll(O* Out, V TAccessibleScroll::* Member)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = O{};
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::Scroll) || !S.Scroll)
				return UIA_E_NOTSUPPORTED;
			*Out = static_cast<O>((*S.Scroll).*Member);
			return S_OK;
		});
}

HRESULT TNativeProvider::get_CurrentView(int* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = 0;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::MultipleView) || !S.Views)
				return UIA_E_NOTSUPPORTED;
			*Out = S.Views->Current.Value;
			return S_OK;
		});
}

HRESULT TNativeProvider::GetSupportedViews(SAFEARRAY** Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::MultipleView) || !S.Views)
				return UIA_E_NOTSUPPORTED;
			const auto& Views = S.Views->Supported;
			if (Views.size() > static_cast<std::size_t>(std::numeric_limits<LONG>::max()))
				throw std::length_error("Accessible view count exceeds the COM array index range.");
			auto Array = SafeArrayCreateVector(VT_I4, 0, static_cast<ULONG>(Views.size()));
			if (!Array)
				return E_OUTOFMEMORY;
			for (LONG I = 0; I < static_cast<LONG>(Views.size()); ++I)
			{
				LONG Value = Views[static_cast<std::size_t>(I)].Id.Value;
				const auto Code = SafeArrayPutElement(Array, &I, &Value);
				if (FAILED(Code))
				{
					SafeArrayDestroy(Array);
					return Code;
				}
			}
			*Out = Array;
			return S_OK;
		});
}

HRESULT TNativeProvider::GetViewName(int Id, BSTR* Out)
{
	if (!Out)
		return E_INVALIDARG;
	*Out = nullptr;
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::MultipleView) || !S.Views)
				return UIA_E_NOTSUPPORTED;
			const auto& Views = S.Views->Supported;
			const auto Found = std::find_if(Views.begin(), Views.end(),
				[&](const auto& V)
				{
					return V.Id.Value == Id;
				});
			if (Found == Views.end())
				return E_INVALIDARG;
			return CopyAccessibleText(Found->Name, Out);
		});
}

HRESULT TNativeProvider::SetCurrentView(int Id)
{
	return Call(false,
		[&](TNativeBinding& B) -> HRESULT
		{
			const auto S = B.Read();
			if (!S.Patterns.Contains(TAccessiblePattern::MultipleView) || !S.Views)
				return UIA_E_NOTSUPPORTED;
			if (!S.Enabled)
				return UIA_E_ELEMENTNOTENABLED;
			const auto& Views = S.Views->Supported;
			if (std::none_of(Views.begin(), Views.end(),
					[&](const auto& V)
					{
						return V.Id.Value == Id;
					}))
				return E_INVALIDARG;
			return DispatchCommand(B, TAccessibleOperation::SetCurrentView, TAccessibleViewId{ Id });
		});
}

std::optional<TAccessiblePattern> CommandPattern(TAccessibleOperation Operation)
{
	switch (Operation)
	{
		case TAccessibleOperation::Invoke:
			return TAccessiblePattern::Invoke;
		case TAccessibleOperation::Toggle:
			return TAccessiblePattern::Toggle;
		case TAccessibleOperation::SetValue:
			return TAccessiblePattern::Value;
		case TAccessibleOperation::SetRangeValue:
			return TAccessiblePattern::RangeValue;
		case TAccessibleOperation::Scroll:
		case TAccessibleOperation::SetScrollPercent:
			return TAccessiblePattern::Scroll;
		case TAccessibleOperation::Select:
		case TAccessibleOperation::AddToSelection:
		case TAccessibleOperation::RemoveFromSelection:
			return TAccessiblePattern::SelectionItem;
		case TAccessibleOperation::ScrollIntoView:
			return TAccessiblePattern::ScrollItem;
		case TAccessibleOperation::Realize:
			return TAccessiblePattern::VirtualizedItem;
		case TAccessibleOperation::SetCurrentView:
			return TAccessiblePattern::MultipleView;
		case TAccessibleOperation::Expand:
		case TAccessibleOperation::Collapse:
			return TAccessiblePattern::ExpandCollapse;
		default:
			return {};
	}
}

bool CommandEligible(TNativeBinding& B, const TAccessibleSnapshot& S, const TAccessibleRequest& R)
{
	if (R.Operation == TAccessibleOperation::FocusInternal)
	{
		const auto Source = B.Source();
		return S.Enabled && S.Focusable && Source->Adapter->FocusAllowed(*Source, B.SemanticPart);
	}
	const auto Pattern = CommandPattern(R.Operation);
	if (!S.Enabled || !Pattern || !S.Patterns.Contains(*Pattern))
		return false;
	if (R.Operation == TAccessibleOperation::Toggle)
		return S.Toggle.has_value();
	if (R.Operation == TAccessibleOperation::SetValue)
		return !S.ReadOnly;
	if (R.Operation == TAccessibleOperation::SetRangeValue)
	{
		if (!S.Range || S.Range->ReadOnly)
			return false;
		const auto Value = std::get<double>(R.Argument);
		return std::isfinite(Value) && Value >= S.Range->Minimum && Value <= S.Range->Maximum;
	}
	if (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse)
		return S.Expand && S.Expand != TAccessibleExpandState::Leaf &&
			S.Expand != (R.Operation == TAccessibleOperation::Expand ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed);
	if (R.Operation == TAccessibleOperation::SetCurrentView)
	{
		if (!S.Views)
			return false;
		const auto Id = std::get<TAccessibleViewId>(R.Argument);
		return std::any_of(S.Views->Supported.begin(), S.Views->Supported.end(),
			[&](const auto& V)
			{
				return V.Id == Id;
			});
	}
	if (R.Operation == TAccessibleOperation::Select || R.Operation == TAccessibleOperation::AddToSelection ||
		R.Operation == TAccessibleOperation::RemoveFromSelection)
		return SelectionEligible(B, S, R.Operation);
	if (R.Operation == TAccessibleOperation::Scroll)
	{
		if (!S.Scroll)
			return false;
		const auto& A = std::get<TAccessibleScrollRequest>(R.Argument);
		return (A.Horizontal == TAccessibleScrollAmount::None || S.Scroll->HorizontalScrollable) &&
			(A.Vertical == TAccessibleScrollAmount::None || S.Scroll->VerticalScrollable);
	}
	if (R.Operation == TAccessibleOperation::SetScrollPercent)
	{
		if (!S.Scroll)
			return false;
		const auto& P = std::get<TAccessibleScrollPercent>(R.Argument);
		return (P.Horizontal == -1 || S.Scroll->HorizontalScrollable) && (P.Vertical == -1 || S.Scroll->VerticalScrollable);
	}
	return true;
}
