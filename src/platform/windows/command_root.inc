namespace Detail
{
	TForm* ParentForm(const TWinControl& Control)
	{
		TWinControl* Parent = Control.GetParent();
		while (Parent)
		{
			if (auto* Root = TControlAccess::Form(*Parent))
				return Root;
			Parent = Parent->GetParent();
		}
		return nullptr;
	}

	TForm* ComponentCommandRoot(const TControl& Source, const TControl* Override, TWinControl* Parent)
	{
		return ComponentCommandRoot(Source, &Source, Override, Parent);
	}

	TForm* ComponentCommandRoot(const TComponent& Source, const TControl* Visual, const TControl* Override, TWinControl* Parent)
	{
		if (Source.GetMode() == TCreationMode::Design)
		{
			for (auto* Ancestor = &Source; Ancestor; Ancestor = Ancestor->GetOwner())
				if (Ancestor->GetClassIdentity().IsA(TForm::StaticIdentity()))
					return static_cast<TForm*>(const_cast<TComponent*>(Ancestor));
			return nullptr;
		}
		auto* Control = const_cast<TControl*>(Visual);
		while (Control)
		{
			if (auto* Window = TControlAccess::Window(*Control))
				if (auto* Form = TControlAccess::Form(*Window))
					return TFormAccess::CommandRoot(*Form);
			Control = Control == Override ? Parent : Control->GetParent();
		}
		return nullptr;
	}

	bool ModuleCommand(const TComponent& Component)
	{
		for (auto* C = Component.GetOwner(); C; C = C->GetOwner())
			if (C->GetClassIdentity().IsA(TDataModule::StaticIdentity()))
				return true;
		return false;
	}

	const TControl* CommandDocument(const TComponent& Component)
	{
		for (auto* C = &Component; C; C = C->GetOwner())
			if (C->GetClassIdentity().IsA(TFrame::StaticIdentity()) || C->GetClassIdentity().IsA(TForm::StaticIdentity()))
				return static_cast<const TControl*>(C);
		return nullptr;
	}

	TForm* FrameCommandRoot(const TActionList& List, const TControl* Moving, TWinControl* Parent)
	{
		const auto* Document = CommandDocument(List);
		return Document && Document->GetClassIdentity().IsA(TFrame::StaticIdentity()) ? ComponentCommandRoot(*Document, Moving, Parent) : nullptr;
	}

	bool IncludesActionList(const TForm& Root, const TActionList* FormActions, const TActionList* List)
	{
		return List && (List == FormActions || ModuleCommand(*List) || FrameCommandRoot(*List) == &Root);
	}

	bool ValidControlAction(const TControl& Control, const TAction& Action)
	{
		const auto List = Action.GetActionList();
		if (!List || Action.GetMode() != Control.GetMode())
			return false;
		if (Control.GetMode() == TCreationMode::Runtime && List.Get()->Find(Action.GetActionId()).Get() != &Action)
			return false;
		const auto* Root = ComponentCommandRoot(Control);
		return !Root || (Control.GetMode() == TCreationMode::Design && Root->IsLoading()) ||
			IncludesActionList(*Root, Root->GetActionList().Get(), List.Get());
	}
}
