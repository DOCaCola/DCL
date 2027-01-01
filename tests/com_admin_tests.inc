void ComAdminCatalogScenario()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "CatalogForm";
	auto& Catalog = Root.Create<TCOMAdminCatalog>();
	Catalog.Name = "Catalog";
	auto Applications = Catalog.GetCollection(L"Applications");
	Applications.Populate();
	CHECK(Applications.GetName() == L"Applications");
	if (Applications.Count > 0)
	{
		auto Item = Applications.GetItem(0);
		CHECK(!Item.GetKey().AsString().empty() && Item.GetName().AsString() == Item.GetValue(L"Name").AsString());
	}
	const auto Document = WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	auto Loaded = LoadForm(Root.GetContext(), Document);
	CHECK(dynamic_cast<TCOMAdminCatalog*>(Loaded.GetRoot().FindComponent("Catalog")) != nullptr);
}
