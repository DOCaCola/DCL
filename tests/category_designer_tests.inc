void DesignerCategories()
{
	TFixture F;
	const auto HostFile = Directory / L"Categories.dclForm";
	auto Group = F.Session().BeginEdit("Place category group");
	const auto GroupId = Group.Insert("TCategoryPanelGroup", F.Root(), F.Root(), "Categories", false);
	F.Session().Commit(std::move(Group));
	Access::Settle(*F.Shell);
	F.Select(GroupId);
	DesignerToolboxInput(*F.Shell, "TCategoryPanel");
	F.Pointer(GroupId, 12, 12);
	Access::Settle(*F.Shell);
	const auto Category = Access::Selected(*F.Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Category).Class == "TCategoryPanel");
	F.Type("Caption", L"Delivery");
	F.Commit();
	CHECK(F.Row("CollapsedImageIndex").Value == L"-1");
	F.Type("OnCollapse", L"HideDelivery");
	F.Commit();
	F.Type("OnExpand", L"ShowDelivery");
	F.Commit();
	F.Path(HostFile);
	F.Click(K::SaveAs);
	Open(F, HostFile);
	F.Select(Category);
	CHECK(F.Row("Caption").Value == L"Delivery");
	CHECK(F.Row("OnCollapse").Value == L"HideDelivery" && F.Row("OnExpand").Value == L"ShowDelivery");
	auto& Preview = *Access::Preview(*F.Shell).GetReference<TCategoryPanel>(Category).Get();
	CHECK(Preview.GetOnCollapse().GetBindingKind() == TEventBindingKind::Empty && Preview.GetOnExpand().GetBindingKind() == TEventBindingKind::Empty);
}
