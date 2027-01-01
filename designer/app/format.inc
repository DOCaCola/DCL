std::vector<TDesignerShell::TFormatTarget> TDesignerShell::FormatTargets() const
{
	std::vector<TFormatTarget> Targets;
	if (!Preview_ || !Canvas_->IsViewActive() || LayoutFailed_ || &PreviewOriginal_.GetDocument() != &Session_->GetSnapshot().GetDocument())
		return Targets;
	const auto Snapshot = Session_->GetSnapshot();
	const auto& Document = Snapshot.GetDocument();
	const auto Dpi = Canvas_->GetWindowDpi().value();
	for (const auto& Id : Session_->GetSelection())
	{
		const auto& N = Node(Document, Id);
		const auto* Type = Catalog_.Find(N.Class);
		if (N.Opaque || !Type || !Detail::HasConfiguredGeometry(*Type) || !N.HasParent || !N.Parent.Id || !HasActualPreview(Id))
			return {};
		if (!Targets.empty() && Node(Document, Targets.front().Id).Parent.Id != N.Parent.Id)
			return {};
		const auto Control = Preview_.GetReference<TControl>(Id);
		const auto Assigned = Control.Get()->GetNativeBounds();
		const auto Geometry = std::get<TControlGeometry>(Value(N, *Type, "Geometry"));
		const auto* Child = std::get_if<TChildGeometry>(&Geometry);
		if (!Child || !Assigned || Control.Get()->GetAlign() != TAlign::None)
			return {};
		const auto Size = PixelsToLogical(TPixelSize{ Assigned->Width, Assigned->Height }, Dpi);
		const TLogicalBounds Bounds{ Child->Position.X, Child->Position.Y, Child->Width.value_or(Size.Width), Child->Height.value_or(Size.Height) };
		Targets.push_back({ std::string(Id), *Child, Bounds });
	}
	return Targets;
}

bool TDesignerShell::CanFormat(TCommand Command) const
{
	const bool Center = Command == TCommand::CenterHorizontally || Command == TCommand::CenterVertically;
	return FormatTargets().size() >= (Center ? 1u : 2u);
}

// Align and size commands follow the primary (last selected) component; centering uses the common parent.
void TDesignerShell::ApplyFormat(TCommand Command)
{
	if (!CanFormat(Command))
		return;
	const auto Targets = FormatTargets();
	const auto& Reference = Targets.back().Bounds;
	const auto ParentId = *Node(Session_->GetSnapshot().GetDocument(), Targets.front().Id).Parent.Id;
	const auto Container = Preview_.GetReference<TWinControl>(ParentId);
	RECT ParentClient{};
	if (!GetClientRect(Container.Get()->GetHandle(), &ParentClient))
		throw std::system_error(GetLastError(), std::system_category(), "Parent client bounds");
	const auto Client = PixelsToLogical(TPixelSize{ ParentClient.right, ParentClient.bottom }, Container.Get()->GetWindowDpi().value());
	const char* EditName = "Format";
	switch (Command)
	{
		case TCommand::AlignLefts:
			EditName = "Align Lefts";
			break;
		case TCommand::AlignCenters:
			EditName = "Align Centers";
			break;
		case TCommand::AlignRights:
			EditName = "Align Rights";
			break;
		case TCommand::AlignTops:
			EditName = "Align Tops";
			break;
		case TCommand::AlignMiddles:
			EditName = "Align Middles";
			break;
		case TCommand::AlignBottoms:
			EditName = "Align Bottoms";
			break;
		case TCommand::SameWidth:
			EditName = "Make Same Width";
			break;
		case TCommand::SameHeight:
			EditName = "Make Same Height";
			break;
		case TCommand::SameSize:
			EditName = "Make Same Size";
			break;
		case TCommand::CenterHorizontally:
			EditName = "Center Horizontally";
			break;
		case TCommand::CenterVertically:
			EditName = "Center Vertically";
			break;
		default:
			break;
	}
	auto Edit = Session_->BeginEdit(EditName);
	bool Changed = false;
	for (const auto& Target : Targets)
	{
		auto Geometry = Target.Geometry;
		const auto& Bounds = Target.Bounds;
		const bool Width = Command == TCommand::SameWidth || Command == TCommand::SameSize;
		const bool Height = Command == TCommand::SameHeight || Command == TCommand::SameSize;
		if (Command == TCommand::AlignLefts)
			Geometry.Position.X = Reference.Left;
		if (Command == TCommand::AlignCenters)
			Geometry.Position.X = Reference.Left + (Reference.Width - Bounds.Width) / 2;
		if (Command == TCommand::AlignRights)
			Geometry.Position.X = Reference.Left + Reference.Width - Bounds.Width;
		if (Command == TCommand::AlignTops)
			Geometry.Position.Y = Reference.Top;
		if (Command == TCommand::AlignMiddles)
			Geometry.Position.Y = Reference.Top + (Reference.Height - Bounds.Height) / 2;
		if (Command == TCommand::AlignBottoms)
			Geometry.Position.Y = Reference.Top + Reference.Height - Bounds.Height;
		if (Width && Geometry.Width)
			Geometry.Width = Reference.Width;
		if (Height && Geometry.Height)
			Geometry.Height = Reference.Height;
		if (Command == TCommand::CenterHorizontally)
			Geometry.Position.X = (Client.Width - Bounds.Width) / 2;
		if (Command == TCommand::CenterVertically)
			Geometry.Position.Y = (Client.Height - Bounds.Height) / 2;
		if (Geometry == Target.Geometry)
			continue;
		Edit.SetProperties(Target.Id, std::array{ TFormProperty("Geometry", TControlGeometry{ Geometry }) });
		Changed = true;
	}
	if (!Changed)
	{
		Status(L"The selection already has this layout.");
		return;
	}
	Session_->Commit(std::move(Edit));
}

void TDesignerShell::ShowAbout()
{
	MessageDialog_->Caption = L"About";
	MessageDialog_->Title = L"Direct Component Library Designer";
	MessageDialog_->Text = L"Visual form designer for native Windows applications built with the Direct Component Library.\n"
						   L"Component package ABI " +
		std::to_wstring(DCL_PACKAGE_ABI_REVISION) + L".";
	MessageDialog_->MainIcon = TTaskDialogIcon::Information;
	{
		TModalCommandScope Modal(*this);
		MessageDialog_->Execute(*this);
	}
	CheckLive();
}
