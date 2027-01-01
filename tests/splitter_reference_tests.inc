void SplitterInteractionInvalidation()
{
	TSplitterFixture F(TConstructionMode::Runtime(), TAlign::Left);
	auto& S = *F.Split;
	const auto E = TComponentRef<TControl>(*F.Edge), C = TComponentRef<TControl>(*F.Client);
	const auto Before = F.Edge->GetGeometry();
	NativeSendMessage(S.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
	CHECK(S.GetIsResizing() && GetCapture() == S.GetHandle());
	S.SetEdgePane({});
	CHECK(!S.GetIsResizing() && GetCapture() != S.GetHandle() && F.Edge->GetGeometry() == Before && !F.Moved);
	S.SetPanes(E, C);
	NativeSendMessage(S.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
	CHECK(S.GetIsResizing());
	{
		auto Geometry = std::get<Dcl::TChildGeometry>(F.Parent->GetGeometry());
		Geometry.Width = 380;
		F.Parent->SetGeometry(Geometry);
	}
	CHECK(S.GetIsResizing() && GetCapture() == S.GetHandle());
	NativeSendMessage(S.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(1000, 20));
	NativeSendMessage(S.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(1000, 20));
	CHECK(!S.GetIsResizing() && GetCapture() != S.GetHandle() && F.Moved == 1);
	CHECK(std::abs(F.Client->GetNativeBounds()->Width - MulDiv(70, GetDpiForWindow(S.GetHandle()), 96)) <= 1);
	F.Edge->SetGeometry(Before);
	F.Moved = 0;
	const auto Applies = S.Applies;
	S.Before = [&]
	{
		S.SetPanes({}, {});
	};
	NativeSendMessage(S.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
	CHECK(S.Applies == Applies && F.Edge->GetGeometry() == Before && !F.Moved);
	S.Before = {};
	CHECK(!F.App.GetLastException());
	std::printf(
		"7M_INTERACTION_INVALIDATION active_ref_clear_cancels=1 resized_limits=1 hook_rebinding_refuses_stale_commit=1 configuration_preserved=1\n");
}
