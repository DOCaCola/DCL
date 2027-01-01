void TDesignSurface::OpenContextMenu(TComponentRef<TContextMenu> Source, TLogicalPoint SurfacePosition, TComponentRef<TMenuItem> Selected)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto State = Attachment_;
	if (!State || !State->Active || State->Retiring || State->Building || !Detail::TDesignAccess::Current(State))
		throw std::logic_error("Popup preview requires an active Design view.");
	if (!Source || Source.Get()->GetMode() != TCreationMode::Design)
		throw std::invalid_argument("Popup preview requires a live Design Context Menu.");
	CheckRelationship(*Source.Get());
	auto* Ancestor = static_cast<TComponent*>(Source.Get());
	while (Ancestor && Ancestor != State->Root.Get())
		Ancestor = Ancestor->GetOwner();
	if (Ancestor != State->Root.Get())
		throw std::invalid_argument("Popup preview requires the attached ownership graph.");
	if (Selected.GetIdentity())
	{
		if (!Selected || Selected.Get()->GetMode() != TCreationMode::Design)
			throw std::invalid_argument("Popup selection requires a live Design item.");
		auto* ItemAncestor = static_cast<TComponent*>(Selected.Get());
		while (ItemAncestor && ItemAncestor != Source.Get())
			ItemAncestor = ItemAncestor->GetOwner();
		if (ItemAncestor != Source.Get())
			throw std::invalid_argument("Popup selection requires a descendant of this popup.");
	}
	if (!Selected)
		for (std::size_t Index = 0; Index < Source.Get()->GetComponentCount(); ++Index)
		{
			auto& Item = static_cast<TMenuItem&>(Source.Get()->GetComponent(Index));
			if (Item.GetVisible())
			{
				Selected = TComponentRef<TMenuItem>(Item);
				break;
			}
		}
	TDesignMenuPreviewState Intent;
	Intent.Source = TComponentRef<TComponent>(*Source.Get());
	Intent.Selected = Selected;
	Intent.PopupPosition = SurfacePosition;
	for (TComponent* Item = Selected.Get(); Item && Item->GetClassIdentity().IsA(TMenuItem::StaticIdentity()); Item = Item->GetOwner())
		Intent.Path.emplace_back(static_cast<TMenuItem&>(*Item));
	std::reverse(Intent.Path.begin(), Intent.Path.end());
	RestoreMenuPreview(Intent);
}

TDesignMenuPreviewState TDesignSurface::CaptureMenuPreview() const
{
	GetContext().CheckThread();
	const auto State = Attachment_;
	if (!State || !State->Active || !Detail::TDesignAccess::Current(State))
		return {};
	const auto Menu = State->ActiveMenu();
	return Menu ? Menu->Request : TDesignMenuPreviewState{};
}

void TDesignSurface::RestoreMenuPreview(const TDesignMenuPreviewState& Intent)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto State = Attachment_;
	if (!State || !State->Active || State->Retiring || State->Building || !Detail::TDesignAccess::Current(State))
		throw std::logic_error("Menu preview restoration requires an active Design view.");
	auto Request = Detail::ReconcileMenuPreview(Intent, *State->Root.Get(), true);
	if (!Request.Source)
	{
		CloseContextMenu();
		if (const auto Main = State->Menu)
		{
			Main->Panels.clear();
			Main->Selected = Detail::MenuNoParent;
			Main->Request = {};
			Detail::TDesignAccess::PublishMenuPanels(State, Main, State->Epoch);
		}
		return;
	}
	const auto Generation = State->Generation;
	auto* Popup =
		Request.Source.Get()->GetClassIdentity().IsA(TContextMenu::StaticIdentity()) ? static_cast<TContextMenu*>(Request.Source.Get()) : nullptr;
	const auto Menu = Popup ? Detail::TDesignMenu::Prepare(*Popup, Handle_, *GetWindowDpi()) : State->Menu;
	if (!Menu || Menu->Source.GetIdentity() != Request.Source.GetIdentity())
		throw std::logic_error("Menu preview source is not installed.");
	if (Popup && Menu->Items.empty())
	{
		CloseContextMenu();
		return;
	}
	std::optional<POINT> Point;
	if (Popup)
	{
		const auto Pixel = SurfaceToPixels(Request.PopupPosition);
		Point = POINT{ Pixel.X, Pixel.Y };
	}
	auto Prepared = Menu->PreparePreview(Request, State->Root.Get()->GetHandle(), Handle_, Point);
	if (!Detail::TDesignAccess::Valid(State, Generation) || !Request.Source)
		throw std::logic_error("Menu preview preparation was superseded.");
	if (!Popup)
	{
		CloseContextMenu();
		Menu->InstallPreview(std::move(Prepared));
		Detail::TDesignAccess::PublishMenuPanels(State, Menu, State->Epoch);
		return;
	}
	Menu->InstallPreview(std::move(Prepared));
	Detail::TDesignAccess::ValidatePlaneUpdate(State, TDesignAdornmentUpdate::Rebind);
	auto Data = Detail::PrepareAdornment(State, {});
	if (!Data)
	{
		Detail::TDesignAccess::DropAdornment(State);
		return;
	}
	if (const auto Plane = State->Plane; Plane && Plane->Published)
	{
		Data->Count = Plane->Data.Count;
		Data->HasBinding = Plane->Data.HasBinding;
		Data->Cells = Plane->Data.Cells;
	}
	Detail::TDesignAccess::PublishPlane(State, *Data, TDesignAdornmentUpdate::Rebind, Menu, true);
}

void TDesignSurface::CloseContextMenu()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto State = Attachment_;
	if (!State || !State->Popup)
		return;
	if (!State->Active)
	{
		State->Popup.reset();
		return;
	}
	Detail::TDesignAccess::ValidatePlaneUpdate(State, TDesignAdornmentUpdate::Rebind);
	auto Data = Detail::PrepareAdornment(State, {});
	if (!Data)
	{
		Detail::TDesignAccess::DropAdornment(State);
		return;
	}
	if (const auto Plane = State->Plane; Plane && Plane->Published)
	{
		Data->Count = Plane->Data.Count;
		Data->HasBinding = Plane->Data.HasBinding;
		Data->Cells = Plane->Data.Cells;
	}
	Detail::TDesignAccess::PublishPlane(State, *Data, TDesignAdornmentUpdate::Rebind, {}, true);
}

TComponentRef<TContextMenu> TDesignSurface::GetOpenContextMenu() const
{
	GetContext().CheckThread();
	const auto State = Attachment_;
	if (!State || !State->Active || !State->Popup || !State->MenuSource(State->Popup))
		return {};
	return TComponentRef<TContextMenu>(*static_cast<TContextMenu*>(State->Popup->Source.Get()));
}
