namespace Detail
{
	const wchar_t* TBarState::NativeClass() const noexcept
	{
		return Toolbar ? TOOLBARCLASSNAMEW : STATUSCLASSNAMEW;
	}

	DWORD ToolbarAlignmentStyle(TAlign Align)
	{
		if (VerticalToolbar(Align))
			return CCS_VERT;
		return Align == TAlign::Client ? TBSTYLE_WRAPABLE : 0;
	}

	void TBarState::AlignmentChanged()
	{
		if (Toolbar && Window)
		{
			auto& Bar = *ToolbarControl();
			const auto Style = static_cast<DWORD>(GetWindowLongW(Window, GWL_STYLE));
			// A style change alone leaves the previous button positions and wrap flags in the native bar.
			if ((Style & (CCS_VERT | TBSTYLE_WRAPABLE)) != ToolbarAlignmentStyle(Bar.GetAlign()))
				Bar.RecreateHandle();
		}
	}

	DWORD TBarState::NativeStyle() const noexcept
	{
		if (!Toolbar)
			return CCS_NOPARENTALIGN | CCS_NORESIZE | CCS_BOTTOM;
		// A toolbar has no native divider line above its buttons in either
		// drawing style; its parent's layout separates it from its neighbors.
		return TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TOOLTIPS | CCS_NOPARENTALIGN | CCS_NORESIZE | CCS_NODIVIDER |
			ToolbarAlignmentStyle(ToolbarControl()->GetAlign());
	}

	void TBarState::Created(TWinControl& C)
	{
		TBarAccess::Created(C);
	}

	void TBarState::Release(TWinControl& C)
	{
		TBarAccess::Release(C);
	}

	void TBarState::Destroyed(TWinControl& C)
	{
		TBarAccess::Destroyed(C);
	}

	bool TBarState::Message(TWinControl& C, HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& R, TNativeFontDelivery F)
	{
		return TBarAccess::Message(C, H, M, W, L, R, F);
	}

	bool TBarState::NotifyParent(TWinControl& C, UINT M, WPARAM W, LPARAM L, LRESULT& R)
	{
		return TBarAccess::NotifyParent(C, M, W, L, R);
	}

	void TBarState::ReserveInput(TWinControl& C, unsigned Count, bool Meaning)
	{
		TBarAccess::ReserveAdvance(TBarAccess::State(C), Count, Meaning);
	}

	void TBarState::PrepareRetirement(TWinControl& C)
	{
		TBarAccess::PrepareRetirement(TBarAccess::State(C));
	}

	void TBarState::Retire(TWinControl& C, bool Native, bool Meaning)
	{
		TBarAccess::Retire(TBarAccess::State(C), Native, Meaning);
	}

	bool TBarState::IsMeasured(const TWinControl&) const
	{
		return true;
	}

	void TBarState::VerifyBounds(TWinControl& C, TPixelBounds B)
	{
		TBarAccess::VerifyBounds(C, B);
	}

	void TBarState::MenuLoop(const std::shared_ptr<TFormCommands>& Commands, bool Enter)
	{
		TBarAccess::ToolbarLoop(*this, Commands, Enter);
	}

}

namespace Detail
{
	std::optional<RECT> TBarState::PopupAnchor() const
	{
		if (auto* Bar = ToolbarControl())
			return TBarAccess::PopupAnchor(*Bar);
		return {};
	}
}
