void SplitterProjectionPreparation()
{
	TSplitterFixture F(TConstructionMode::Design(), TAlign::Left);
	const auto E = TComponentRef<TControl>(*F.Edge), C = TComponentRef<TControl>(*F.Client);
	const auto Configured = F.Edge->GetGeometry();
	const auto Logical = [&]
	{
		CHECK(F.Split->GetEdgePane().GetIdentity() == E.GetIdentity() && F.Split->GetClientPane().GetIdentity() == C.GetIdentity() &&
			F.Edge->GetGeometry() == Configured && !F.Split->GetIsResizing() && !F.Split->Begins && !F.Split->Applies && !F.Moved);
	};
	F.Surface->Detach();
	Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Interception);
	CHECK(Throws<std::system_error>(
		[&]
		{
			F.Surface->Attach(*F.Root);
		}));
	CHECK(!F.Surface->GetAttachedForm() && !F.Root->HandleAllocated() && !F.Split->HandleAllocated());
	Logical();
	F.Surface->Attach(*F.Root);
	Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Create);
	CHECK(Throws<std::system_error>(
		[&]
		{
			F.Surface->RefreshView();
		}));
	CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated());
	Logical();
	F.Surface->RefreshView();
	CHECK(F.Surface->IsViewActive() && GetParent(F.Split->GetHandle()) == F.Parent->GetHandle());
	CHECK(!F.App.GetLastException());
}
