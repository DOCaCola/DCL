struct TCommandGraphSnapshot
{
	TFormDocument Document;
	std::vector<std::tuple<std::string, std::string, TEventBindingKind, std::string, std::string>> Events;
	bool operator==(const TCommandGraphSnapshot&) const = default;
};

std::string MutationDocumentId(const TLoadedForm& Loaded, TComponentRef<TComponent> Ref)
{
	if (!Ref.GetIdentity())
		return {};
	auto* Target = Ref.Get();
	if (!Target || !Target->IsConstructionComplete())
		throw std::logic_error("Mutation snapshot has an inactive reference.");
	for (const auto& Node : Loaded.GetSource().GetData().Nodes)
		if (Loaded.GetReference(Node.Id).Get() == Target)
			return Node.Id;
	throw std::logic_error("Mutation snapshot has a component outside the source graph.");
}

TCommandGraphSnapshot MutationGraphSnapshot(const TLoadedForm& Loaded)
{
	if (Loaded.GetRoot().GetMode() == TCreationMode::Runtime)
		return { CaptureForm(Loaded).GetDocument(), {} };
	TCommandGraphSnapshot Snapshot{ Loaded.GetSource(), {} };
	auto& Data = Snapshot.Document.GetData();
	Data.ZOrder.clear();
	for (auto& Node : Data.Nodes)
	{
		auto Ref = Loaded.GetReference(Node.Id);
		auto* Value = Ref.Get();
		if (!Value)
			throw std::logic_error("Mutation snapshot has an inactive component.");
		const auto& Type = GetBuiltinFormComponents()->Describe(*Value);
		Node.Class = Type.GetName();
		Node.Name = Value->GetName();
		Node.Properties.clear();
		Node.Events.clear();
		Node.Components.clear();
		for (std::size_t I = 0; I < Value->GetComponentCount(); ++I)
			Node.Components.push_back(MutationDocumentId(Loaded, TComponentRef<TComponent>(Value->GetComponent(I))));
		for (const auto* Descriptor : Type.GetEffectiveProperties())
		{
			const auto& Property = *Descriptor;
			if (Property.GetRole() != TPropertyRole::PersistentValue)
				continue;
			const auto Scalar = Property.Get(*Value);
			Property.Validate(Scalar);
			if (Property.GetKind() == TValueKind::ComponentReference)
			{
				const auto Target = std::get<TComponentRef<TComponent>>(Scalar);
				if (Target)
					Property.ValidateReferenceType(GetBuiltinFormComponents()->Describe(*Target.Get()));
				const auto Id = MutationDocumentId(Loaded, Target);
				Node.Properties.emplace_back(Property.GetName(), Id.empty() ? TDocumentReference{} : TDocumentReference(Id));
			}
			else
				Node.Properties.emplace_back(Property.GetName(), Detail::ConvertPropertyValue(Scalar));
		}
		for (auto* Declaring = &Type; Declaring; Declaring = Declaring->GetBase())
		{
			for (const auto& Event : Declaring->GetDeclaredEvents())
			{
				auto& Slot = Event.Get(*Value);
				const auto Kind = Slot.GetBindingKind();
				if (Kind != TEventBindingKind::Empty && Kind != TEventBindingKind::Named)
					throw std::logic_error("Mutation snapshot has an unsupported event binding.");
				Snapshot.Events.emplace_back(
					Node.Id, std::string(Event.GetName()), Kind, std::string(Slot.GetSymbol()), MutationDocumentId(Loaded, Slot.GetReceiver()));
				if (Kind == TEventBindingKind::Named)
					Node.Events.emplace_back(Event.GetName(), Slot.GetSymbol());
			}
		}
		Node.HasParent = false;
		Node.Parent = TDocumentReference{};
		if (auto* Control = dynamic_cast<TControl*>(Value))
		{
			Node.HasParent = true;
			if (auto* Parent = Control->GetParent())
				Node.Parent = TDocumentReference(MutationDocumentId(Loaded, TComponentRef<TComponent>(*Parent)));
		}
		if (auto* Container = dynamic_cast<TWinControl*>(Value); Container && Type.GetVisualCapabilities().AcceptsChildren)
		{
			auto& Order = Data.ZOrder.emplace_back(Node.Id);
			for (std::size_t I = 0; I < Container->GetControlCount(); ++I)
				Order.Children.push_back(MutationDocumentId(Loaded, TComponentRef<TComponent>(Container->GetControl(I))));
		}
	}
	Snapshot.Document = NormalizeForm(Snapshot.Document, PopupFixture::Catalog());
	return Snapshot;
}
enum class TMutationFamily
{
	ActionCaption,
	ActionHint,
	ActionShortcut,
	ActionImage,
	ActionEnabled,
	ActionChecked,
	ListImages,
	MenuCaption,
	MenuAction,
	ToolbarCaption,
	ToolbarAction,
	ToolbarImages,
	ToolbarCaptions,
	DropDownMenu,
	ButtonAction,
	ButtonHint,
	FormActions,
	FormMenu
};
constexpr std::array MutationNames{ "action-caption", "action-hint", "action-shortcut", "action-image", "action-enabled", "action-checked",
	"list-images", "menu-caption", "menu-action", "toolbar-caption", "toolbar-action", "toolbar-images", "toolbar-captions", "dropdown-menu",
	"button-action", "button-hint", "form-actions", "form-menu" };

void MutationSetup(TLoadedForm& Loaded, TMutationFamily Family)
{
	if (Family == TMutationFamily::ButtonHint)
		Loaded.GetReference<TButton>(ToolbarFixture::Button).Get()->SetAction({});
	if (Family == TMutationFamily::FormActions)
	{
		Loaded.GetReference<TMenuItem>(MenuFixture::Item).Get()->SetAction({});
		Loaded.GetReference<TMenuItem>(PopupFixture::Bound).Get()->SetAction({});
		Loaded.GetReference<TToolBarButton>(ToolbarFixture::Bound).Get()->SetAction({});
		Loaded.GetReference<TButton>(ToolbarFixture::Button).Get()->SetAction({});
	}
}

void ApplyMutation(TLoadedForm& Loaded, TMutationFamily Family)
{
	auto& Action = *Loaded.GetReference<TAction>(ActionFixture::First).Get();
	auto& List = *Loaded.GetReference<TActionList>(ActionFixture::List).Get();
	auto& Toolbar = *Loaded.GetReference<TToolBar>(ToolbarFixture::Bar).Get();
	auto& Button = *Loaded.GetReference<TButton>(ToolbarFixture::Button).Get();
	switch (Family)
	{
		case TMutationFamily::ActionCaption:
			Action.SetCaption(L"Changed action caption");
			break;
		case TMutationFamily::ActionHint:
			Action.SetHint(L"Changed action hint");
			break;
		case TMutationFamily::ActionShortcut:
			Action.SetShortcut(TShortcut{ 'Z', true, true });
			break;
		case TMutationFamily::ActionImage:
			Action.SetImageIndex(0);
			break;
		case TMutationFamily::ActionEnabled:
			Action.SetEnabled(false);
			break;
		case TMutationFamily::ActionChecked:
			Action.SetChecked(true);
			break;
		case TMutationFamily::ListImages:
			List.SetImages({});
			break;
		case TMutationFamily::MenuCaption:
			Loaded.GetReference<TMenuItem>(MenuFixture::Submenu).Get()->SetLocalCaption(L"Changed submenu caption");
			break;
		case TMutationFamily::MenuAction:
			Loaded.GetReference<TMenuItem>(Loaded.GetRoot().GetMode() == TCreationMode::Design ? PopupFixture::Bound : MenuFixture::Item)
				.Get()
				->SetAction({});
			break;
		case TMutationFamily::ToolbarCaption:
			Loaded.GetReference<TToolBarButton>(ToolbarFixture::Local).Get()->SetLocalCaption(L"Changed toolbar caption");
			break;
		case TMutationFamily::ToolbarAction:
			Loaded.GetReference<TToolBarButton>(ToolbarFixture::Bound).Get()->SetAction({});
			break;
		case TMutationFamily::ToolbarImages:
			Toolbar.SetImages({});
			break;
		case TMutationFamily::ToolbarCaptions:
			Toolbar.SetShowCaptions(false);
			break;
		case TMutationFamily::DropDownMenu:
			Loaded.GetReference<TToolBarButton>(ToolbarFixture::Local).Get()->SetDropDownMenu(Loaded.GetReference<TContextMenu>(PopupFixture::Other));
			break;
		case TMutationFamily::ButtonAction:
			Button.SetAction({});
			break;
		case TMutationFamily::ButtonHint:
			Button.SetLocalHint(L"Changed local button hint");
			break;
		case TMutationFamily::FormActions:
			Loaded.GetRoot().SetActionList({});
			break;
		case TMutationFamily::FormMenu:
			Loaded.GetRoot().SetMainMenu({});
			break;
	}
}

void CommandNativePublishedFailure()
{
	const auto Source = NormalizeForm(PopupFixture::Document(), PopupFixture::Catalog());
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Source, Options);
		Loaded.GetRoot().Realize();
		auto Toolbar = Loaded.GetReference<TToolBar>(ToolbarFixture::Bar);
		const auto RootWindow = Loaded.GetRoot().GetHandle();
		CHECK(Toolbar.Get()->GetShowCaptions() && Toolbar.Get()->HandleAllocated());
		Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
		Toolbar.Get()->SetShowCaptions(false);
		const auto Error = App.GetLastException();
		CHECK(Error &&
			Throws<std::runtime_error>(
				[&]
				{
					std::rethrow_exception(Error);
				}));
		Callbacks.ExpectReported(Error);
		CHECK(!Toolbar.Get()->GetShowCaptions() && !Toolbar.Get()->HandleAllocated());
		Toolbar.Get()->Rebuild();
		CHECK(Toolbar.Get()->HandleAllocated() && !Toolbar.Get()->GetShowCaptions());
		CHECK(Loaded.GetRoot().GetHandle() == RootWindow && !IsWindowVisible(RootWindow));
	}
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Loaded = LoadForm(Ui, Source);
	Loaded.GetRoot().Realize();
	auto Menu = Loaded.GetReference<TMainMenu>(MenuFixture::Menu);
	auto Item = Loaded.GetReference<TMenuItem>(MenuFixture::Submenu);
	const auto RootWindow = Loaded.GetRoot().GetHandle();
	Detail::TCommandTestAccess::Fail(Detail::TCommandFault::MenuDraw);
	Item.Get()->SetLocalCaption(L"Published native failure");
	const auto Error = App.GetLastException();
	CHECK(Error &&
		Throws<std::system_error>(
			[&]
			{
				std::rethrow_exception(Error);
			}));
	Callbacks.ExpectReported(Error);
	CHECK(Item.Get()->GetLocalCaption() == L"Published native failure" && !Menu.Get()->GetHandle() && !GetMenu(RootWindow));
	Item.Get()->SetLocalCaption(L"Recovered native projection");
	CHECK(Menu.Get()->GetHandle() && GetMenu(RootWindow) == Menu.Get()->GetHandle());
	CHECK(Item.Get()->GetLocalCaption() == L"Recovered native projection" && Loaded.GetRoot().GetHandle() == RootWindow &&
		!IsWindowVisible(RootWindow));
}
