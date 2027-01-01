void BarOwnerReflection()
{
	TFixture F;
	auto& Item = F.Item();
	F.Realize();
	auto Other = MakeComponent<TForm>(TConstructionContext(F.Ui));
	Other->Visible = false;
	Other->Realize();
	const auto Window = F.Toolbar.GetHandle();
	const auto Id = Item.GetNativeCommandId();
	CHECK(Id && Id != F.Toolbar.GetControlId());
	NativeSendMessage(Other->GetHandle(), WM_COMMAND, MAKEWPARAM(Id, 0), reinterpret_cast<LPARAM>(Window));
	CHECK(F.Calls == 0 && F.Attempts == 0);
	NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(Id, 0), reinterpret_cast<LPARAM>(Window));
	CHECK(F.Calls == 1 && F.Attempts == 1);
	unsigned Hot = 0;
	F.Toolbar.GetOnHotItemChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Hot;
		});
	NMTBHOTITEM Notice{};
	Notice.hdr = { Window, static_cast<UINT_PTR>(F.Toolbar.GetControlId() + 1), TBN_HOTITEMCHANGE };
	Notice.idNew = Id;
	Notice.dwFlags = HICF_ENTERING;
	NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, Notice.hdr.idFrom, reinterpret_cast<LPARAM>(&Notice));
	CHECK(Hot == 0);
	Notice.hdr.idFrom = F.Toolbar.GetControlId();
	NativeSendMessage(Other->GetHandle(), WM_NOTIFY, Notice.hdr.idFrom, reinterpret_cast<LPARAM>(&Notice));
	CHECK(Hot == 0);
	NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, Notice.hdr.idFrom, reinterpret_cast<LPARAM>(&Notice));
	CHECK(Hot == 1);
	F.Toolbar.ReleaseHandle();
	CHECK(!IsWindow(Window));
	NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(Id, 0), reinterpret_cast<LPARAM>(Window));
	CHECK(F.Calls == 1 && F.Attempts == 1 && !F.App.GetLastException());
	std::printf("BAR_OWNER_REFLECTION item_id_differs=1 wrong_parent_quiet=1 notify_id_checked=1 stale_window_quiet=1 callbacks=1\n");
}
