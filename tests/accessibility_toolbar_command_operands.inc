bool ToolbarCommandCode(const char* Operation, HRESULT Actual, HRESULT Expected)
{
	std::printf("ACCESSIBILITY_TOOLBAR_COMMAND_CODE operation=%s hr=%08lx expected=%08lx\n", Operation, static_cast<unsigned long>(Actual),
		static_cast<unsigned long>(Expected));
	return Actual == Expected;
}

void ToolbarBoundCommandOperands(TToolBar& Bar, TToolBarButton& Bound, TAction& Action, IRawElementProviderSimple& Held, IToggleProvider& Toggle,
	const Detail::TToolbarAccessibleRead& Before, unsigned Attempts, unsigned Calls)
{
	using Access = Detail::TToolbarAccessibilityAccess;
	const auto Read = Access::Capture(Bar);
	const auto Native = Detail::TBarTestAccess::NativeState(Read.Window);
	std::size_t Index = 0;
	while (Index < Read.Members->Items.size() && Read.Members->Items[Index].Item.Get() != &Bound)
		++Index;
	const auto BeforeToken = Index < Before.Members->Items.size() ? Before.Members->Items[Index].Identity.get() : nullptr;
	const auto Token = Index < Read.Members->Items.size() ? Read.Members->Items[Index].Identity.get() : nullptr;
	bool ItemRead = false, ItemEnabled = false, ItemChecked = false;
	try
	{
		const auto Item = Access::Item(Read, Index);
		ItemRead = true;
		ItemEnabled = Item.Enabled;
		ItemChecked = Item.Checked;
	}
	catch (const std::exception& E)
	{
		std::printf("ACCESSIBILITY_TOOLBAR_BOUND_ITEM_ERROR what=[%s]\n", E.what());
	}
	VARIANT Name{};
	const auto NameCode = Held.GetPropertyValue(UIA_NamePropertyId, &Name);
	VariantClear(&Name);
	ToggleState State = ToggleState_Indeterminate;
	const auto StateCode = Toggle.get_ToggleState(&State);
	std::printf(
		"ACCESSIBILITY_TOOLBAR_BOUND_CURRENT window=%p/%p native=%llu/%llu meaning=%llu/%llu generation=%llu/%llu current=%d before_current=%d members=%p/%p installed=%p/%p token=%p/%p index=%zu kind=%u busy=%d menu_loop=%d guarded_item=%d item_enabled=%d item_checked=%d held_name_hr=%08lx held_toggle_hr=%08lx held_toggle=%d action_enabled=%d action_checked=%d attempts=%u calls=%u domains=%zu projection_known=%d working=%d suppressed=%d window_matches=%d prepared_view=%p prepared_entries=%p published_entries=%p prepared_revision=%llu command_revision=%llu\n",
		Before.Window, Read.Window, static_cast<unsigned long long>(Before.Native), static_cast<unsigned long long>(Read.Native),
		static_cast<unsigned long long>(Before.Meaning), static_cast<unsigned long long>(Read.Meaning),
		static_cast<unsigned long long>(Before.Generation), static_cast<unsigned long long>(Read.Generation), Access::Current(Read),
		Access::Current(Before), Before.Members.get(), Read.Members.get(), Before.Installed.get(), Read.Installed.get(), BeforeToken, Token, Index,
		Index < Read.Members->Items.size() ? static_cast<unsigned>(Read.Members->Items[Index].Kind) : 99u, Read.TrackBusy, Read.MenuLoop, ItemRead,
		ItemEnabled, ItemChecked, static_cast<unsigned long>(NameCode), static_cast<unsigned long>(StateCode), static_cast<int>(State),
		Action.GetEnabled(), Action.GetChecked(), Attempts, Calls, Detail::TNativeAccessibilityTestAccess::DomainCount(Bound), Native.Known,
		Native.Working, Native.Suppressed, Native.NativeWindowMatches, Native.PreparedView, Native.PreparedEntries, Native.PublishedEntries,
		static_cast<unsigned long long>(Native.PreparedCommandRevision), static_cast<unsigned long long>(Native.CurrentCommandRevision));
}
