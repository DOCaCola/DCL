namespace
{
	bool ChangesWidth(TGrip Grip)
	{
		return Grip == TGrip::W || Grip == TGrip::E || Grip == TGrip::NW || Grip == TGrip::NE || Grip == TGrip::SW || Grip == TGrip::SE;
	}

	bool ChangesHeight(TGrip Grip)
	{
		return Grip == TGrip::N || Grip == TGrip::S || Grip == TGrip::NW || Grip == TGrip::NE || Grip == TGrip::SW || Grip == TGrip::SE;
	}

}

bool TDesignerShell::GeometryFrameCurrent(const TScene& Scene) const
{
	return Self_ && Session_ && Preview_ && Scene.Canvas && Scene.RootControl && Scene.Selected && Scene.SessionSerial == SessionSerial_ &&
		Scene.DocumentSerial == DocumentSerial_ && Scene.SelectionSerial == SelectionSerial_ && Scene.ContentRevision == StatusContentRevision_ &&
		Scene.SelectionRevision == StatusSelectionRevision_ && &Scene.Snapshot.GetDocument() == &Session_->GetSnapshot().GetDocument() &&
		Scene.RootControl.Get() == &Preview_.GetRoot() && Scene.Canvas.Get()->IsViewActive() &&
		Scene.NativeGeneration == Scene.Canvas.Get()->GetViewGeneration() && Scene.AdornmentView &&
		Scene.AdornmentView->Generation == Scene.NativeGeneration &&
		(!Scene.LayoutRevision || Scene.LayoutRevision == Detail::LayoutRevision(*Scene.Selected.Get())) &&
		(!Scene.Parent || Scene.ParentRevision == Detail::LayoutRevision(*Scene.Parent.Get()));
}

TDesignerShell::TGeometryProposal TDesignerShell::ProposeGeometry(
	const TScene& Scene, TGrip Grip, std::int64_t DX, std::int64_t DY, const TGeometryGrid& Grid) const
{
	if (!GeometryFrameCurrent(Scene))
		throw TObsolete{};
	const auto& Source = Node(Scene.Snapshot.GetDocument(), Scene.Id);
	const auto& Type = Detail::RequireEditingClass(Catalog_, Source, "plan geometry");
	if (Source.Opaque || !HasActualPreview(Scene.Id) || !Detail::HasConfiguredGeometry(Type) ||
		!AllowsGrip(Grip, Scene.Root, Scene.Align, Scene.HeightKind, true, Scene.Axes) ||
		!GeometryLayoutReady(Scene.Root, Scene.Align, Scene.Parent ? Scene.Parent.Get()->GetLayoutStatus() : TLayoutStatus::Ready))
		throw std::invalid_argument("The selected component cannot change geometry on this axis.");
	auto Assigned = Scene.Bounds;
	if (!Scene.Root && Scene.Align != TAlign::None)
	{
		const auto Current = PixelsToLogical(
			Detail::TScrollingAccess::UnprojectChild(*Scene.Selected.Get(), *Scene.Selected.Get()->GetNativeBounds(), Scene.AdornmentView->Dpi),
			Scene.AdornmentView->Dpi);
		Assigned.Left = Current.Left;
		Assigned.Top = Current.Top;
		Assigned.Width = Current.Width;
		Assigned.Height = Current.Height;
	}
	const auto Next = CalculateBounds(Assigned, Grip, DX, DY, Scene.Root, Grid);
	auto Bounds = Scene.Bounds;
	if (Grip == TGrip::Move)
	{
		Bounds.Left = Next.Left;
		Bounds.Top = Next.Top;
	}
	if (ChangesWidth(Grip))
	{
		Bounds.Width = Next.Width;
		if (!Scene.Root && Scene.Align == TAlign::None)
			Bounds.Left = Next.Left;
	}
	if (ChangesHeight(Grip))
	{
		Bounds.Height = Next.Height;
		if (!Scene.Root && Scene.Align == TAlign::None)
			Bounds.Top = Next.Top;
	}
	const auto Geometry = WithGestureBounds(Scene.Selected.Get()->GetGeometry(), Bounds);
	auto Native =
		Detail::MeasuredBounds(*Scene.Selected.Get(), Detail::ProjectControlGeometry(*Scene.Selected.Get(), Geometry, Scene.AdornmentView->Dpi));
	if (Scene.Root)
	{
		Native.Left = 0;
		Native.Top = 0;
	}
	return { Scene, Grip, Bounds, Native };
}

TDesignerShell::TGeometryPlan TDesignerShell::PrepareGeometry(const TDocumentEdit& Base, std::span<const TGeometryProposal> Proposals) const
{
	auto Edit = Base.Fork();
	std::vector<TPixelBounds> Assigned, Projected;
	std::vector<TControlGeometry> Geometries;
	Assigned.reserve(Proposals.size());
	Projected.reserve(Proposals.size());
	Geometries.reserve(Proposals.size());

	struct TGroup
	{
		TComponentRef<TWinControl> Parent;
		std::vector<Detail::TLayoutBoundsProposal> Changes;
		std::vector<std::size_t> Indices;
	};

	std::vector<TGroup> Groups;
	for (std::size_t I = 0; I < Proposals.size(); ++I)
	{
		const auto& Proposal = Proposals[I];
		const auto& Scene = Proposal.Scene;
		if (!GeometryFrameCurrent(Scene))
			throw TObsolete{};
		auto& Control = *Scene.Selected.Get();
		const auto Geometry = WithGestureBounds(Control.GetGeometry(), Proposal.Bounds);
		Geometries.push_back(Geometry);
		if ((ChangesWidth(Proposal.Grip) && Proposal.Bounds.Width < Control.GetMinWidth()) ||
			(ChangesHeight(Proposal.Grip) && Proposal.Bounds.Height < Control.GetMinHeight()))
			throw std::out_of_range("Resize would be below the component's configured minimum.");
		if ((ChangesWidth(Proposal.Grip) && Control.MaxWidth && Proposal.Bounds.Width > Control.MaxWidth) ||
			(ChangesHeight(Proposal.Grip) && Control.MaxHeight && Proposal.Bounds.Height > Control.MaxHeight))
			throw std::out_of_range("Resize would exceed the configured maximum.");
		auto Native = Detail::ProjectControlGeometry(Control, Geometry, Scene.AdornmentView->Dpi);
		if (Scene.Root)
		{
			Native.Left = 0;
			Native.Top = 0;
		}
		Projected.push_back(Native);
		Assigned.push_back(Detail::MeasuredBounds(Control, Native));
		if (!Scene.Root && Scene.Align != TAlign::None)
		{
			auto Group = std::find_if(Groups.begin(), Groups.end(),
				[&](const auto& G)
				{
					return G.Parent.GetIdentity() == Scene.Parent.GetIdentity();
				});
			if (Group == Groups.end())
			{
				Groups.push_back({ Scene.Parent, {}, {} });
				Group = Groups.end() - 1;
			}
			Group->Changes.push_back({ TComponentRef<TControl>(Control), Geometry, Proposal.Resize });
			Group->Indices.push_back(I);
		}
	}
	for (const auto& Group : Groups)
	{
		for (const auto Index : Group.Indices)
			if (!GeometryFrameCurrent(Proposals[Index].Scene))
				throw TObsolete{};
		const auto Layout = Detail::PreviewLayoutBounds(*Group.Parent.Get(), Group.Changes);
		for (std::size_t I = 0; I < Layout.size(); ++I)
		{
			const auto Index = Group.Indices[I];
			Assigned[Index] = Layout[I].Assigned;
			Projected[Index] = Layout[I].Projected;
			Geometries[Index] = Layout[I].Geometry;
		}
	}
	for (std::size_t I = 0; I < Proposals.size(); ++I)
	{
		if (!GeometryFrameCurrent(Proposals[I].Scene))
			throw TObsolete{};
		Edit.SetProperties(Proposals[I].Scene.Id, std::array{ TFormProperty("Geometry", Geometries[I]) });
	}
	(void)Edit.Validate();
	for (std::size_t I = 0; I < Proposals.size(); ++I)
	{
		const auto& Proposal = Proposals[I];
		if (!GeometryFrameCurrent(Proposal.Scene))
			throw TObsolete{};
		if ((ChangesWidth(Proposal.Grip) && Assigned[I].Width != Projected[I].Width) ||
			(ChangesHeight(Proposal.Grip) && Assigned[I].Height != Projected[I].Height))
			throw std::out_of_range("Resize cannot fit the current layout or intrinsic size minimum.");
	}
	return { std::move(Edit), std::move(Assigned) };
}

TDesignerShell::TSelectionGeometryPlan TDesignerShell::PrepareSelectionResize(UINT Key) const
{
	const auto Snapshot = Session_->GetSnapshot();
	const std::vector<std::string> Targets(Session_->GetSelection().begin(), Session_->GetSelection().end());
	if (Targets.empty())
		throw std::invalid_argument("Select components to resize.");
	const bool Horizontal = Key == VK_LEFT || Key == VK_RIGHT;
	const int Direction = Key == VK_LEFT || Key == VK_UP ? -1 : 1;
	const auto Grid = GeometryGrid();
	TPresentation Presentation;
	Presentation.Snapshot = Snapshot;
	Presentation.Targets = Targets;
	Presentation.SelectedId = Targets.back();
	auto Base = Session_->BeginEdit("Resize components");
	std::vector<TGeometryProposal> Proposals;
	Proposals.reserve(Targets.size());
	for (const auto& Id : Targets)
	{
		const auto& Item = Node(Snapshot.GetDocument(), Id);
		if (Id == Snapshot.GetDocument().GetData().Root || Item.Opaque || !HasActualPreview(Id) || !Item.HasParent ||
			!Detail::HasConfiguredGeometry(Detail::RequireEditingClass(Catalog_, Item, "resize selection")))
			throw std::invalid_argument("Resize requires known visual components with configurable bounds.");
	}
	for (const auto& Id : Targets)
	{
		const auto& Item = Node(Snapshot.GetDocument(), Id);
		auto Ancestor = Item.Parent.Id;
		bool Carried = false;
		while (Ancestor)
		{
			if (std::find(Targets.begin(), Targets.end(), *Ancestor) != Targets.end())
			{
				Carried = true;
				break;
			}
			Ancestor = Node(Snapshot.GetDocument(), *Ancestor).Parent.Id;
		}
		if (Carried)
			continue;
		auto Scene = PrepareMemberScene(Presentation, Id);
		if (!GeometryFrameCurrent(Scene))
			throw TObsolete{};
		const bool Near = Horizontal ? Scene.Align == TAlign::Right : Scene.Align == TAlign::Bottom;
		const auto Grip = Horizontal ? (Near ? TGrip::W : TGrip::E) : (Near ? TGrip::N : TGrip::S);
		if (Scene.Align != TAlign::None)
		{
			auto Proposal = ProposeGeometry(Scene, Grip, 0, 0, TGeometryGrid{});
			Proposal.Resize.emplace(Direction, Grid);
			Proposals.push_back(std::move(Proposal));
			continue;
		}
		const auto Bounds = Scene.Bounds;
		const auto Edge = Horizontal ? (Near ? Bounds.Left : static_cast<std::int64_t>(Bounds.Left) + Bounds.Width)
									 : (Near ? Bounds.Top : static_cast<std::int64_t>(Bounds.Top) + Bounds.Height);
		const auto Next = NextGridCoordinate(Edge, Near ? -Direction : Direction, Grid);
		const auto Delta = Next - Edge;
		// The moving edge has already advanced to the next line, so it needs no second snap.
		Proposals.push_back(ProposeGeometry(Scene, Grip, Horizontal ? Delta : 0, Horizontal ? 0 : Delta, TGeometryGrid{}));
	}
	auto Plan = PrepareGeometry(Base, Proposals);
	if (!std::ranges::equal(Session_->GetSelection(), Targets))
		throw TObsolete{};
	return { std::move(Plan), std::move(Proposals), Targets };
}

void TDesignerShell::ResizeSelection(UINT Key)
{
	if (GetFocus() != Canvas_->GetHandle() || GetNativePopupActive() || GetDialogActive() || !ArmedClass_.empty() || Gesture_ ||
		HasPendingProperty() || Session_->GetSelection().empty())
		return;
	auto Plan = PrepareSelectionResize(Key);
	Attempt();
	for (const auto& Proposal : Plan.Proposals)
		if (!GeometryFrameCurrent(Proposal.Scene))
			throw TObsolete{};
	if (!std::ranges::equal(Session_->GetSelection(), Plan.Selection))
		throw TObsolete{};
	if (Session_->Commit(std::move(Plan.Geometry.Edit)))
		Status(L"Selection resized as one edit.");
}
