class TChangingSubmenu final : public TMenuItem
{
public:
	explicit TChangingSubmenu(TConstructionKey Key)
		: TMenuItem(Key, TMenuItemKind::Submenu)
	{
	}

protected:
	void PrepareOwnedComponentAdoption(TComponent& Child) override
	{
		TMenuItem::PrepareOwnedComponentAdoption(Child);
		SetKind(TMenuItemKind::Command);
	}
};

void MenuAdmission(TFixture& F)
{
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	using Access = Detail::TCommandTestAccess;
	auto Parent = MakeComponent<TChangingSubmenu>(TConstructionContext(F.Ui));
	auto Child = Registry.Create("TMenuItem", TConstructionContext(F.Ui));
	const auto ChildId = Child->GetIdentity();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Parent->Adopt(std::move(Child));
		}));
	CHECK(Child && Child->GetIdentity() == ChildId && !Child->GetOwner() && Parent->GetKind() == TMenuItemKind::Command &&
		!Parent->GetComponentCount());
	auto Menu = Registry.Create("TMainMenu", TConstructionContext(F.Ui));
	auto& Root = dynamic_cast<TMainMenu&>(*Menu);
	auto Wrong = MakeComponent<TComponent>(TConstructionContext(F.Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Root.Adopt(std::move(Wrong));
		}));
	CHECK(Wrong && !Root.GetComponentCount());
	auto& Sub = Root.Create<TMenuItem>(TMenuItemKind::Submenu);
	auto& Item = Sub.Create<TMenuItem>();
	Item.SetLocalPresentation(TMenuItemKind::Command, L"Local", false, true);
	Item.SetAction(TComponentRef<TAction>(F.Action));
	CHECK(Item.GetLocalCaption() == L"Local" && Item.GetCaption() == L"&Invoke" && Item.GetEnabled() && !Item.GetChecked());
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Item.SetCaption(L"old setter");
		}));
	Item.SetLocalCaption(L"Latent");
	Item.SetLocalEnabled(true);
	Item.SetLocalChecked(false);
	CHECK(Item.GetCaption() == L"&Invoke" && Item.GetLocalCaption() == L"Latent");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Item.SetKind(TMenuItemKind::Submenu);
		}));
	CHECK(Item.GetKind() == TMenuItemKind::Command && Item.GetAction().Get() == &F.Action);
	Item.SetAction({});
	CHECK(Item.GetCaption() == L"Latent" && Item.GetEnabled() && !Item.GetChecked());
	Item.SetKind(TMenuItemKind::Submenu);
	CHECK(Item.GetKind() == TMenuItemKind::Submenu);
	Item.SetAction({});
	auto Orphan = Registry.Create("TMenuItem", TConstructionContext(F.Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Form->Adopt(std::move(Orphan));
		}));
	CHECK(Orphan && !Orphan->GetOwner());
	auto Host = MakeComponent<TForm>(TConstructionContext(F.Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Host->SetMainMenu(TComponentRef<TMainMenu>(F.Menu));
		}));
	const auto Before = Access::Counts();
	Host->SetMainMenu(TComponentRef<TMainMenu>(Root));
	CHECK(Host->GetMainMenu().Get() == &Root && Root.GetForm().Get() == Host.get() && !Root.GetHandle());
	Host->SetMainMenu({});
	CHECK(Access::Counts().MenusCreated == Before.MenusCreated);
}
