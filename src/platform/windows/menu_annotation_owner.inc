static bool Annotate(const std::shared_ptr<TNativeMenu>& Native, const std::shared_ptr<TFormCommands>& Commands, const std::function<bool()>& Current,
	bool* Changed = nullptr)
{
	if (Native->Annotations.Applying)
	{
		Native->Annotations.Pending = true;
		return false;
	}
	Native->Annotations.Applying = true;

	struct TWork
	{
		bool& Flag;

		~TWork()
		{
			Flag = false;
		}
	} Work{ Native->Annotations.Applying };

	do
	{
		Native->Annotations.Pending = false;
		std::vector<TMenuAnnotationValues> Values;
		Values.reserve(Native->Annotations.Slots.size());
		std::vector<std::uint64_t> Revisions;
		Revisions.reserve(Native->Annotations.Slots.size());
		for (const auto& Slot : Native->Annotations.Slots)
		{
			auto* Item = Slot.Item.Get();
			if (!Item)
				throw std::logic_error("Menu annotation item retired.");
			const auto& Authored = Item->Accessibility_;
			TMenuAnnotationValues V;
			if (Slot.Kind != TMenuItemKind::Submenu)
			{
				if (const auto* Name = std::get_if<TExplicitAccessibleText>(&Authored.Name))
				{
					auto NativeName = Slot.Caption;
					if (!Slot.Shortcut.empty())
						NativeName += L"	" + Slot.Shortcut;
					if (Name->Text != NativeName)
						V.Name = Name->Text;
				}
				else if (!Slot.Shortcut.empty())
					V.Name = Slot.Caption;
				if (const auto* Description = std::get_if<TExplicitAccessibleText>(&Authored.Description); Description && !Description->Text.empty())
				{
					V.Description = Description->Text;
					V.FullDescription = Description->Text;
				}
				const auto EffectiveRole = Authored.Role == TAccessibleRole::Auto
					? (Slot.Kind == TMenuItemKind::Separator ? ROLE_SYSTEM_SEPARATOR : ROLE_SYSTEM_MENUITEM)
					: AccessibleLegacyRole(Authored.Role);
				if (EffectiveRole != Slot.NativeRole)
					V.Role = EffectiveRole;
				if (!Slot.Shortcut.empty())
					V.Accelerator = Slot.Shortcut;
			}
			Values.push_back(std::move(V));
			Revisions.push_back(Authored.Revision);
		}
		const auto Valid = [&]
		{
			if (!Current())
				return false;
			for (std::size_t I = 0; I < Revisions.size(); ++I)
			{
				const auto* Item = Native->Annotations.Slots[I].Item.Get();
				if (!Item || Item->Accessibility_.Revision != Revisions[I])
					return false;
			}
			return true;
		};
		if (!Valid())
			return false;
		bool Different = false;
		for (std::size_t I = 0; I < Values.size(); ++I)
		{
			const auto& Slot = Native->Annotations.Slots[I];
			if (!(Values[I] == Slot.Applied) || Slot.Registered != (Values[I].Mask() != 0))
				Different = true;
		}
		if (!Different && !Native->Annotations.Pending)
			return Valid();
		if (Changed)
			*Changed = true;
		const auto Session = Commands->Session.lock();
		const auto Completed = Native->Annotations.Apply(Values, Valid);
		if (Completed && !Native->Annotations.Pending)
			return true;
	}
	while (Native->Annotations.Pending && Current());
	return false;
}

static void MenuAuthoredChanged(TMenuItem& Item)
{
	Publication(Item.GetContext(),
		[&]
		{
			if (Item.GetMode() == TCreationMode::Design)
				return;
			const auto Menu = MenuState(Item);
			if (!Menu || !Menu->Form || !Menu->Native || Menu->Dirty || !Menu->ContentPending.expired() || Menu->Failed || Menu->Unavailable)
				return;
			const auto Commands = State(*Menu->Form.Get());
			const auto Native = Menu->Native;
			const auto Form = Menu->Form;
			const auto Epoch = Commands->Epoch, Revision = Commands->Revision;
			const auto Current = [&]
			{
				return Form && Menu->Source && Menu->Form.Get() == Form.Get() && Menu->Native == Native && Commands->Epoch == Epoch &&
					Commands->Revision == Revision && !Menu->Dirty && Menu->ContentPending.expired() && !Menu->Failed && !Menu->Unavailable;
			};
			const auto Session = Commands->Session.lock();
			TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
			try
			{
				TCallbackFailureScope Callbacks(TProjectionContext::Reporting);
				bool Changed = false;
				if (Annotate(Native, Commands, Current, &Changed) && Current())
				{
					if (Changed)
						DCL_MENU_PRESENT_COUNT(AnnotationOnly);
					else
						DCL_MENU_PRESENT_COUNT(Equal);
				}
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Menus);
				if (Current())
				{
					Menu->Failed = true;
					Commands->Failed = true;
					Commands->Pending = false;
					Commands->Accelerators.reset();
					Commands->AcceleratorsDirty = true;
					try
					{
						ReleaseMenu(Menu);
					}
					catch (...)
					{
						FatalNativeCleanup();
					}
					if (!Session->DeferredRecoveryDepth)
						Commands->RecoveryAllowed = true;
				}
			}
		});
}

static void WindowDestroying(TForm& Form) noexcept
{
	if (Form.UseOwnerCommands_)
		return;
	const auto Commands = Form.Commands_;
	if (Commands && Commands->Main && Commands->Main->Native)
		Commands->Main->Native->Annotations.Clear();
}
