// Private application controller, included with shell helpers in this translation unit.
namespace
{
	TControl* PreviewVisual(TComponentRef<TComponent> Ref)
	{
		auto* Object = Ref.Get();
		return Object && Object->GetClassIdentity().IsA(TControl::StaticIdentity()) ? static_cast<TControl*>(Object) : nullptr;
	}

	const TGridPanel* GridParent(const TWinControl& Parent)
	{
		return Parent.GetClassIdentity().IsA(TGridPanel::StaticIdentity()) ? static_cast<const TGridPanel*>(&Parent) : nullptr;
	}

	POINT MapPoint(HWND From, HWND To, POINT P)
	{
		SetLastError(0);
		if (!MapWindowPoints(From, To, &P, 1) && GetLastError())
		{
			throw std::runtime_error("Cannot map preview coordinates.");
		}
		return P;
	}

	std::optional<TPixelRect> NativeRect(const TControl& Window, const TWinControl& Canvas, bool Client = false)
	{
		const auto R = Detail::TControlAccess::MeasureViewPixels(Window, Canvas, Client);
		if (!R)
			return {};
		return TPixelRect{ R->Left, R->Top, static_cast<std::int64_t>(R->Left) + R->Width, static_cast<std::int64_t>(R->Top) + R->Height };
	}

	Dcl::TPixelBounds PixelClip(TPixelRect Clip)
	{
		const auto Integer = [](std::int64_t Value)
		{
			if (Value < INT_MIN || Value > INT_MAX)
				throw std::out_of_range("Native Design clip exceeds the integer range.");
			return static_cast<int>(Value);
		};
		return { Integer(Clip.Left), Integer(Clip.Top), Integer(std::max<std::int64_t>(0, Clip.Right - Clip.Left)),
			Integer(std::max<std::int64_t>(0, Clip.Bottom - Clip.Top)) };
	}

	TAdornmentShape ClipAdornment(const TAdornmentShape& Source, TPixelRect Clip, const Detail::TAdornmentView& View)
	{
		auto Result = Source;
		Result.Count = 0;
		Result.GripCount = 0;
		for (std::size_t I = 0; I < Source.Count; ++I)
		{
			auto Cell = Source.Cells[I];
			if (Cell.PixelClip)
			{
				const auto& B = *Cell.PixelClip;
				Cell.PixelClip = PixelClip(
					Intersect(Clip, { B.Left, B.Top, static_cast<std::int64_t>(B.Left) + B.Width, static_cast<std::int64_t>(B.Top) + B.Height }));
			}
			else
				Cell.PixelClip = PixelClip(Clip);
			if (const auto P = Detail::ProjectAdornment(Cell, View, View.Generation))
			{
				Result.Cells[Result.Count] = Cell;
				Result.Projected[Result.Count++] = *P;
			}
		}
		for (std::size_t I = 0; I < Source.GripCount; ++I)
		{
			const auto Q = Intersect(Source.Grips[I].first, Clip);
			if (Q.Left < Q.Right && Q.Top < Q.Bottom)
				Result.Grips[Result.GripCount++] = { Q, Source.Grips[I].second };
		}
		for (std::size_t I = 0; I < Source.Outline.size(); ++I)
			Result.Outline[I] = Intersect(Source.Outline[I], Clip);
		return Result;
	}

	struct TVisualWork
	{
		bool& Busy;
		unsigned& Depth;
		bool Previous;

		TVisualWork(bool& B, unsigned& D)
			: Busy(B)
			, Depth(D)
			, Previous(B)
		{
			Busy = true;
			++Depth;
		}

		~TVisualWork()
		{
			--Depth;
			Busy = Previous;
		}
	};
}

void TDesignerShell::Advance(std::uint64_t& Serial)
{
	if (Serial == UINT64_MAX)
	{
		throw std::overflow_error("Designer operation serial exhausted.");
	}
	++Serial;
}

TDesignerShell::TCommandScope::TCommandScope(TDesignerShell& Value, bool Delivery)
	: Shell(Value)
	, Owner(!Value.CommandCompletionDepth_ && !Delivery && !Value.Busy_ && !Value.CompletingCommands_)
{
	++Value.CommandCompletionDepth_;
}

TDesignerShell::TCommandScope::~TCommandScope() noexcept
{
	if (auto* Live = Shell.Get(); Live && !--Live->CommandCompletionDepth_ && Owner)
		Live->CompleteCommand();
}

TDesignerShell::TWork::TWork(TDesignerShell& Value, bool ReadOnly)
	: Completion(Value, ReadOnly)
	, Shell(Value)
	, PreviousBusy(Value.Busy_)
{
	Shell.Busy_ = true;
}

void TDesignerShell::ProjectModalCommands(bool Entry)
{
	const auto Self = Self_;
	const auto Hook = std::exchange(ModalCommandUpdateHook_, nullptr);
	if (Hook)
		Hook(*this, true);
	try
	{
		if (Entry)
			Detail::TFormAccess::UpdateCommands(*this, Detail::TProjectionContext::Throwing);
		else
			Detail::TFormAccess::UpdateCommandsNoThrow(*this);
	}
	catch (...)
	{
		if (Hook && Self)
			Hook(*Self.Get(), false);
		throw;
	}
	if (Hook && Self)
		Hook(*Self.Get(), false);
	if (Self)
	{
		Self.Get()->StatusDirty_ = true;
		Self.Get()->DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				Self.Get()->RenderStatus();
			});
	}
}

TDesignerShell::TModalCommandScope::TModalCommandScope(TDesignerShell& Value)
	: Shell(Value)
{
	if (!Value.ModalCommandDepth_++)
	{
		try
		{
			Value.ProjectModalCommands(true);
		}
		catch (...)
		{
			Leave();
			throw;
		}
	}
}

TDesignerShell::TModalCommandScope::~TModalCommandScope() noexcept
{
	Leave();
}

void TDesignerShell::TModalCommandScope::Leave() noexcept
{
	if (auto* Live = Shell.Get(); Live && !--Live->ModalCommandDepth_)
	{
		Live->ProjectModalCommands(false);
		try
		{
			if (Shell)
			{
				Live->ScheduleQuestion();
				Live->ScheduleImageEditor();
			}
		}
		catch (...)
		{
			if (Shell)
				Detail::TFormAccess::ReportDeferred(*Shell.Get(), std::current_exception(), TDeferredFailureSource::Continuations);
		}
	}
}

TDesignerShell::TWork::~TWork() noexcept
{
	Shell.Busy_ = PreviousBusy;
}

void TDesignerShell::CompleteCommand() noexcept
{
	const auto Self = Self_;
	if (!Self)
		return;
	CompletingCommands_ = true;

	struct TCompletion
	{
		TComponentRef<TDesignerShell> Shell;

		~TCompletion()
		{
			if (Shell)
				Shell.Get()->CompletingCommands_ = false;
		}
	} Completion{ Self };

	try
	{
		FlushModelChanges();
	}
	catch (...)
	{
		if (Self)
			Self.Get()->ProjectionFailure(std::current_exception());
	}
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				if (Self.Get()->SelectionStatusDirty_)
					Self.Get()->UpdateSelectionStatus();
			});
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				if (Self.Get()->DescriptionDirty_)
					Self.Get()->DescribeProperty();
			});
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Adornments,
			[&]
			{
				Self.Get()->DrainAdornment();
			});
	if (Self)
		Detail::TFormAccess::UpdateCommandsNoThrow(*Self.Get());
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Continuations,
			[&]
			{
				Self.Get()->ScheduleQuestion();
			});
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Continuations,
			[&]
			{
				Self.Get()->ScheduleImageEditor();
			});
	if (Self)
		Self.Get()->DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				Self.Get()->RenderStatus();
			});
	if (Self)
		Self.Get()->SignalProbeReady();
}

void TDesignerShell::Attempt()
{
	const bool Restore = Gesture_.has_value() || Completing_ || ToolDrag_;
	Advance(CommandSerial_);
	CancelGesture();
	if (DescriptionSplitter_->GetIsResizing())
		DescriptionSplitter_->CancelResize();
	if (Restore && !Busy_ && !NativeAdornmentWork_)
		DeferredProjection(TDeferredFailureSource::Adornments,
			[&]
			{
				QueueAdornment();
			});
}

void TDesignerShell::CancelGesture()
{
	Advance(GestureSerial_);
	const bool Restore = Gesture_.has_value() || Completing_ || ToolDrag_;
	Gesture_.reset(); // Idle and no draft before native release/callbacks.
	ToolDrag_ = false;
	if (Restore)
	{
		RestorePending_ = true;
	}
	auto Canvas = Dcl::TComponentRef<TCanvas>(*Canvas_);
	if (Restore && Canvas && Canvas.Get()->HandleAllocated())
	{
		Canvas.Get()->EndCapture();
	}
}

TDesignerShell::TScene TDesignerShell::PrepareScene() const
{
	return PrepareScene(Display_);
}

TDesignerShell::TScene TDesignerShell::PrepareScene(const TPresentation& Presentation) const
{
	TPresentation Frame;
	Frame.Snapshot = Presentation.Snapshot;
	Frame.SelectedId = Presentation.SelectedId;
	Frame.Targets = Presentation.Targets;
	const auto Primary = PrepareMemberScene(Frame, Frame.SelectedId);
	auto S = Primary;
	S.Marks.reserve(Frame.Targets.size());
	const bool Available =
		Preview_ && Canvas_->IsViewActive() && PreviewOriginal_ && &PreviewOriginal_.GetDocument() == &Frame.Snapshot.GetDocument();
	for (const auto& Id : Frame.Targets)
	{
		const auto Member = Id == Frame.SelectedId ? Primary : PrepareMemberScene(Frame, Id);
		TSelectionMark Mark;
		Mark.Id = Id;
		Mark.Primary = Id == Frame.SelectedId;
		Mark.Control = Member.Selected;
		Mark.Rectangle = Member.Rectangle;
		Mark.Clip = S.Viewport;
		bool ProjectedVisible = static_cast<bool>(Mark.Control);
		if (!Mark.Control)
			Mark.Badge = Available ? L"Nonvisual" : L"Preview unavailable";
		else
		{
			auto* Control = Mark.Control.Get();
			for (auto* Ancestor = Control; Ancestor; Ancestor = Ancestor->GetParent())
			{
				if (Detail::TControlAccess::IsWindowed(*Ancestor)
						? !(GetWindowLongPtrW(static_cast<TWinControl*>(Ancestor)->GetHandle(), GWL_STYLE) & WS_VISIBLE)
						: !(Ancestor->GetMode() == TCreationMode::Design || Ancestor->GetVisible()))
				{
					ProjectedVisible = false;
					Mark.Badge = (Ancestor->GetClassIdentity().IsA(TTabSheet::StaticIdentity()) ? L"Inactive page: " : L"Hidden: ") +
						Wide(Ancestor->GetName());
					break;
				}
				if (Ancestor != Control)
				{
					const auto Clip = NativeRect(*Ancestor, *Canvas_, true);
					if (!Clip)
					{
						ProjectedVisible = false;
						Mark.Badge = L"Preview unavailable";
						break;
					}
					Mark.Clip = Intersect(Mark.Clip, *Clip);
				}
				if (Ancestor == &Preview_.GetRoot())
					break;
			}
			if (Mark.Badge.empty() && Member.AdornmentView)
			{
				const auto R = Intersect(Mark.Rectangle, Mark.Clip);
				if (R.Left != Mark.Rectangle.Left || R.Top != Mark.Rectangle.Top || R.Right != Mark.Rectangle.Right ||
					R.Bottom != Mark.Rectangle.Bottom)
					Mark.Badge = L"Clipped · Reveal";
				Mark.Shape = Mark.Primary
					? ClipAdornment(Member.Shape, Mark.Clip, *Member.AdornmentView)
					: ClipAdornment(OutlineAdornment(Member.Rectangle, *Member.AdornmentView, ::Dcl::SystemColor(COLOR_HIGHLIGHT)), Mark.Clip,
						  *Member.AdornmentView);
			}
		}
		if (Mark.Primary)
		{
			S.Shape = Mark.Shape;
			S.Clip = Mark.Clip;
			const auto Body = Intersect(Mark.Rectangle, Mark.Clip);
			if (!ProjectedVisible || (Mark.Shape.Count == 0 && (Body.Left >= Body.Right || Body.Top >= Body.Bottom)))
				S.Eligible = false;
		}
		S.Cells.insert(S.Cells.end(), Mark.Shape.Cells.begin(), Mark.Shape.Cells.begin() + Mark.Shape.Count);
		S.Marks.push_back(std::move(Mark));
	}
	return S;
}

TDesignerShell::TScene TDesignerShell::PrepareMemberScene(const TPresentation& Presentation, std::string_view Id) const
{
	TScene S;
	S.Snapshot = Presentation.Snapshot;
	S.Id = Id;
	S.DocumentSerial = DocumentSerial_;
	S.SelectionSerial = SelectionSerial_;
	S.ContentRevision = StatusContentRevision_;
	S.SelectionRevision = StatusSelectionRevision_;
	S.SessionSerial = SessionSerial_;
	if (!Preview_ || !Canvas_->IsViewActive() || !PreviewOriginal_ || &PreviewOriginal_.GetDocument() != &Presentation.Snapshot.GetDocument())
		return S;
	S.Canvas = TComponentRef<TCanvas>(*Canvas_);
	S.RootControl = TComponentRef<TWinControl>(Preview_.GetRoot());
	S.NativeGeneration = Canvas_->GetViewGeneration();
	const auto Dpi = Canvas_->GetWindowDpi();
	const auto View = NativeRect(*Canvas_, *Canvas_, true);
	if (!Dpi || !View || Canvas_->GetViewGeneration() != S.NativeGeneration)
		return S;
	S.AdornmentView = Detail::TAdornmentView{ PixelClip(*View), *Dpi, S.NativeGeneration };
	const auto OriginPixels = LogicalToPixels(Canvas_->GetViewOrigin(), *Dpi);
	S.ViewOrigin = { OriginPixels.X, OriginPixels.Y };
	S.Viewport = *View;
	if (S.Id.empty())
		return S;
	const auto& N = Node(S.Snapshot.GetDocument(), S.Id);
	S.Root = S.Id == S.Snapshot.GetDocument().GetData().Root;
	if (auto* Control = PreviewVisual(PreviewReference(S.Id)))
	{
		S.Selected = TComponentRef<TControl>(*Control);
	}
	if (!HasActualPreview(S.Id))
	{
		if (S.Selected)
		{
			const auto Rectangle = NativeRect(*S.Selected.Get(), *Canvas_);
			if (!Rectangle)
				return S;
			S.Fixed = true;
			S.Rectangle = *Rectangle;
			S.Shape = OutlineAdornment(S.Rectangle, *S.AdornmentView, ::Dcl::SystemColor(COLOR_HIGHLIGHT));
		}
		return S;
	}
	if (N.Class == "TTreeNode")
	{
		S.Selected = Preview_.GetReference<TTreeNode>(S.Id).Get()->GetTreeView();
		if (!S.Selected)
			return S;
		const auto Rectangle = NativeRect(*S.Selected.Get(), *Canvas_);
		if (!Rectangle)
			return S;
		S.Fixed = true;
		S.Rectangle = *Rectangle;
		S.Shape = OutlineAdornment(S.Rectangle, *S.AdornmentView, ::Dcl::SystemColor(COLOR_HIGHLIGHT));
		return S;
	}
	if (N.Class == "TToolBarButton")
	{
		S.ToolbarItem = Preview_.GetReference<TToolBarButton>(S.Id);
		if (S.ToolbarItem)
			if (auto* Bar = static_cast<TToolBar*>(S.ToolbarItem.Get()->GetOwner()))
				S.Selected = TComponentRef<TWinControl>(*Bar);
		if (!S.Selected)
			return S;
		auto& Bar = static_cast<TToolBar&>(*S.Selected.Get());
		std::size_t I = 0;
		while (I < Bar.GetItemCount() && &Bar.GetItem(I) != S.ToolbarItem.Get())
			++I;
		const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetItemRect(I).value());
		const auto Origin = MapPoint(Bar.GetHandle(), Canvas_->GetHandle(), { R.left, R.top });
		S.Rectangle = { Origin.x, Origin.y, Origin.x + R.right - R.left, Origin.y + R.bottom - R.top };
		S.Fixed = true;
		S.Shape = OutlineAdornment(S.Rectangle, *S.AdornmentView, ::Dcl::SystemColor(COLOR_HIGHLIGHT));
		return S;
	}
	if (!S.Selected)
	{
		return S;
	}
	const auto& Type = Detail::RequireEditingClass(Catalog_, N, "read component metadata");
	if (!Detail::HasConfiguredGeometry(Type))
	{
		const auto Rectangle = NativeRect(*S.Selected.Get(), *Canvas_);
		if (!Rectangle)
			return S;
		S.Fixed = true;
		S.Rectangle = *Rectangle;
		S.Shape = OutlineAdornment(S.Rectangle, *S.AdornmentView, ::Dcl::SystemColor(COLOR_HIGHLIGHT));
		return S;
	}
	const auto* Property = Type.FindProperty("Geometry");
	const bool Writable = Property && !Property->IsReadOnly() && Property->GetRole() == TPropertyRole::PersistentValue;
	const auto Geometry = std::get<TControlGeometry>(Value(N, Type, "Geometry"));
	S.Bounds = AuthoredGestureBounds(Geometry);
	if (const auto* Child = std::get_if<TChildGeometry>(&Geometry))
		S.Axes = { Writable, Writable && Child->Width.has_value(), Writable && Child->Height.has_value(), Writable, Writable };
	else
		S.Axes = { false, Writable, Writable, false, false };
	S.HeightKind = Detail::MeasuredHeightRule(*S.Selected.Get());
	S.Align = S.Selected.Get()->GetAlign();
	S.LayoutRevision = Detail::LayoutRevision(*S.Selected.Get());
	if (S.Root)
	{
		const auto* Host = S.Selected.Get()->GetParent();
		S.Basis = Host ? MapPoint(Host->GetHandle(), Canvas_->GetHandle(), { 0, 0 }) : S.ViewOrigin;
	}
	else
	{
		S.ParentId = *N.Parent.Id;
		S.Parent = Preview_.GetReference<TWinControl>(S.ParentId);
		if (!S.Parent || S.Selected.Get()->GetParent() != S.Parent.Get())
		{
			throw std::runtime_error("Preview visual Parent is unavailable.");
		}
		if (S.Parent.Get()->GetClassIdentity().GetTraits().Layout.ManagesChildren)
		{
			if (GridParent(*S.Parent.Get()))
			{
				S.Axes.Width = S.Axes.Width && (S.Align == TAlign::None || S.Align == TAlign::Left || S.Align == TAlign::Right);
				S.Axes.Height = S.Axes.Height && (S.Align == TAlign::None || S.Align == TAlign::Top || S.Align == TAlign::Bottom);
			}
			if (S.Selected.Get()->GetClassIdentity().IsA(TCategoryPanel::StaticIdentity()))
			{
				const auto* Panel = static_cast<const TCategoryPanel*>(S.Selected.Get());
				S.Axes.Width = false;
				if (Panel->GetCollapsed())
					S.Axes.Height = false;
			}
			S.Axes.Left = false;
			S.Axes.Top = false;
			S.Align = TAlign::None;
		}
		S.Basis = MapPoint(S.Parent.Get()->GetHandle(), Canvas_->GetHandle(), { 0, 0 });
		S.ParentRevision = Detail::LayoutRevision(*S.Parent.Get());
	}
	const auto AssignedPixels = S.Selected.Get()->GetNativeBounds();
	if (!AssignedPixels)
		return S;
	const auto Assigned = *AssignedPixels;
	const auto L = static_cast<std::int64_t>(S.Basis.x) + (S.Root ? 0 : Assigned.Left);
	const auto T = static_cast<std::int64_t>(S.Basis.y) + (S.Root ? 0 : Assigned.Top);
	S.Rectangle = { L, T, L + Assigned.Width, T + Assigned.Height };
	const auto Actual = NativeRect(*S.Selected.Get(), *Canvas_);
	if (!Actual)
		return S;
	if (Actual->Left != L || Actual->Top != T || Actual->Right != S.Rectangle.Right || Actual->Bottom != S.Rectangle.Bottom)
		throw std::runtime_error("Preview geometry differs from assigned bounds; use Retry preview.");
	S.Eligible =
		Presentation.Targets.size() == 1 && GeometryLayoutReady(S.Root, S.Align, S.Parent ? S.Parent.Get()->GetLayoutStatus() : TLayoutStatus::Ready);
	constexpr std::array Roles{ TGrip::Move, TGrip::N, TGrip::E, TGrip::S, TGrip::W, TGrip::SE };
	const bool Editable = std::any_of(Roles.begin(), Roles.end(),
		[&](TGrip G)
		{
			return AllowsGrip(G, S.Root, S.Align, S.HeightKind, true, S.Axes);
		});
	S.Fixed = !Editable;
	S.Eligible = S.Eligible && Editable;
	if (S.Rectangle.Right < 0 || S.Rectangle.Bottom < 0 || (Assigned.Width && S.Rectangle.Right == 0) ||
		(Assigned.Height && S.Rectangle.Bottom == 0) || L >= S.Viewport.Right || T >= S.Viewport.Bottom)
		S.Eligible = false;
	S.Shape =
		Adornment(S.Rectangle, *S.AdornmentView, S.Root, ::Dcl::SystemColor(COLOR_HIGHLIGHT), TGrip::None, S.Align, S.HeightKind, S.Eligible, S.Axes);
	return S;
}

bool TDesignerShell::ValidScene(const TScene& S) const
{
	if (!Self_ || !Session_ || !Preview_ || !S.Canvas || !S.RootControl || !S.Selected || !GeometryFrameCurrent(S) ||
		Session_->GetSelection().size() != 1 || Session_->GetSelection().front() != S.Id || DocumentSerial_ != S.DocumentSerial ||
		SelectionSerial_ != S.SelectionSerial || Display_.SelectedId != S.Id || &Session_->GetSnapshot().GetDocument() != &S.Snapshot.GetDocument() ||
		!S.Canvas.Get()->IsViewActive() || S.Canvas.Get()->GetViewGeneration() != S.NativeGeneration || S.RootControl.Get() != &Preview_.GetRoot())
	{
		return false;
	}
	if (S.LayoutRevision && Detail::LayoutRevision(*S.Selected.Get()) != S.LayoutRevision)
		return false;
	if (S.Parent && Detail::LayoutRevision(*S.Parent.Get()) != S.ParentRevision)
		return false;
	const auto Dpi = S.Canvas.Get()->GetWindowDpi();
	if (!Dpi || !S.AdornmentView || *Dpi != S.AdornmentView->Dpi)
		return false;
	const auto Origin = LogicalToPixels(S.Canvas.Get()->GetViewOrigin(), *Dpi);
	if (Origin.X != S.ViewOrigin.x || Origin.Y != S.ViewOrigin.y)
	{
		return false;
	}
	const auto View = NativeRect(*S.Canvas.Get(), *S.Canvas.Get(), true);
	if (!View || View->Right != S.Viewport.Right || View->Bottom != S.Viewport.Bottom)
	{
		return false;
	}
	if (S.Fixed)
	{
		auto Actual = NativeRect(*S.Selected.Get(), *S.Canvas.Get());
		if (!Actual)
			return false;
		auto R = *Actual;
		if (S.ToolbarItem)
		{
			auto* Bar = static_cast<TToolBar*>(S.ToolbarItem.Get()->GetOwner());
			if (!Bar || S.Selected.Get() != Bar)
				return false;
			std::size_t I = 0;
			while (I < Bar->GetItemCount() && &Bar->GetItem(I) != S.ToolbarItem.Get())
				++I;
			if (I == Bar->GetItemCount())
				return false;
			const auto Cell = Dcl::Detail::PixelBoundsToRect(Bar->GetItemRect(I).value());
			const auto P = MapPoint(Bar->GetHandle(), S.Canvas.Get()->GetHandle(), { Cell.left, Cell.top });
			R = { P.x, P.y, P.x + Cell.right - Cell.left, P.y + Cell.bottom - Cell.top };
		}
		return R.Left == S.Rectangle.Left && R.Top == S.Rectangle.Top && R.Right == S.Rectangle.Right && R.Bottom == S.Rectangle.Bottom;
	}
	if (!S.Root)
	{
		if (!S.Parent || S.Selected.Get()->GetParent() != S.Parent.Get())
		{
			return false;
		}
		const auto Basis = MapPoint(S.Parent.Get()->GetHandle(), S.Canvas.Get()->GetHandle(), { 0, 0 });
		if (Basis.x != S.Basis.x || Basis.y != S.Basis.y)
		{
			return false;
		}
	}
	const auto Actual = NativeRect(*S.Selected.Get(), *S.Canvas.Get());
	if (!Actual)
		return false;
	auto R = *Actual;
	return R.Left == S.Rectangle.Left && R.Top == S.Rectangle.Top && R.Right == S.Rectangle.Right && R.Bottom == S.Rectangle.Bottom;
}

std::string TDesignerShell::HitVisual(POINT Point) const
{
	const auto View = NativeRect(*Canvas_, *Canvas_, true);
	if (!View || !View->Contains(Point))
	{
		return {};
	}
	const auto& Data = Session_->GetSnapshot().GetDocument().GetData();
	const auto Hit = [&](auto&& Recurse, const std::string& Id, TPixelRect Clip) -> std::string
	{
		auto* Visual = PreviewVisual(PreviewReference(Id));
		if (!Visual)
			return {};
		auto Control = TComponentRef<TControl>(*Visual);
		if (!Control || !Control.Get()->GetNativeBounds())
		{
			return {};
		}
		const auto& Source = Node(Session_->GetSnapshot().GetDocument(), Id);
		if ((Source.Opaque || !Detail::HasConfiguredGeometry(Detail::RequireEditingClass(Catalog_, Source, "read component metadata"))) &&
			!Control.Get()->GetVisible())
			return {};
		const auto Actual = NativeRect(*Control.Get(), *Canvas_);
		if (!Actual)
			return {};
		const auto R = Intersect(*Actual, Clip);
		if (!R.Contains(Point))
		{
			return {};
		}
		const auto& VisualType = Visual->GetClassIdentity();
		if (VisualType.IsA(TPageControl::StaticIdentity()) && static_cast<TPageControl*>(Visual)->HasPageTabs())
		{
			auto* Pages = static_cast<TPageControl*>(Visual);
			TCHITTESTINFO Hit{ MapPoint(Canvas_->GetHandle(), Pages->GetHandle(), Point), 0 };
			const auto Index = SendMessageW(Pages->GetHandle(), TCM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
			TCITEMW Item{};
			Item.mask = TCIF_PARAM;
			if (Index >= 0 && SendMessageW(Pages->GetHandle(), TCM_GETITEMW, static_cast<WPARAM>(Index), reinterpret_cast<LPARAM>(&Item)))
				for (const auto& N : Data.Nodes)
					if (Detail::IsPageSheet(N.Class) && HasActualPreview(N.Id) &&
						Preview_.GetReference<TTabSheet>(N.Id).GetIdentity() == static_cast<TComponentId>(Item.lParam))
						return N.Id;
		}
		const auto Client = NativeRect(*Control.Get(), *Canvas_, true);
		if (!Client)
			return {};
		const auto ChildClip = Intersect(Clip, *Client);
		for (const auto& Order : Data.ZOrder)
			if (Order.Container == Id)
			{
				for (bool Windowless : { false, true })
					for (auto I = Order.Children.rbegin(); I != Order.Children.rend(); ++I)
					{
						const auto& Child = Node(Session_->GetSnapshot().GetDocument(), *I);
						const auto* Type = Catalog_.Find(Child.Class);
						if ((Type && Type->GetVisualCapabilities().Windowless) != Windowless)
							continue;
						auto Found = Recurse(Recurse, *I, ChildClip);
						if (!Found.empty())
						{
							return Found;
						}
					}
			}
		if (VisualType.IsA(TToolBar::StaticIdentity()))
		{
			auto* Bar = static_cast<TToolBar*>(Visual);
			const auto P = MapPoint(Canvas_->GetHandle(), Bar->GetHandle(), Point);
			for (std::size_t I = 0; I < Bar->GetItemCount(); ++I)
			{
				const auto Cell = Dcl::Detail::PixelBoundsToRect(Bar->GetItemRect(I).value());
				if (PtInRect(&Cell, P))
				{
					for (const auto& Item : Data.Nodes)
						if (Item.Class == "TToolBarButton" && HasActualPreview(Item.Id) &&
							Preview_.GetReference<TToolBarButton>(Item.Id).Get() == &Bar->GetItem(I))
							return Item.Id;
				}
			}
		}
		return Id;
	};
	return Hit(Hit, Data.Root, *View);
}

void TDesignerShell::AdornmentFailure(std::wstring_view Message)
{
	CancelArmed();
	Scene_ = {};
	AdornmentError_ = L"Selection handles unavailable: " + std::wstring(Message) + L" Use Retry preview.";
	RestorePending_ = false;
	CancelGesture();
	RestorePending_ = false;
	try
	{
		if (Canvas_->IsViewActive() && IsWindowVisible(Canvas_->GetHandle()) && IsWindowEnabled(Canvas_->GetHandle()))
		{
			TVisualWork Native(Busy_, NativeAdornmentWork_);
			Canvas_->Adorn({}, TDesignAdornmentUpdate::Rebind);
			CheckLive();
		}
	}
	catch (const std::runtime_error&)
	{
		Canvas_->SuspendView();
		CheckLive();
	}
	Status(AdornmentError_);
	UpdatePreviewState();
}

void TDesignerShell::RestoreAdornment()
{
	Scene_ = {};
	if (!Preview_ || !Canvas_->IsViewActive() || !IsWindowVisible(Canvas_->GetHandle()) || !IsWindowEnabled(Canvas_->GetHandle()))
	{
		return;
	}
	const auto Command = CommandSerial_;
	try
	{
		auto S = PrepareScene();
		if (S.DocumentSerial != DocumentSerial_ || S.SelectionSerial != SelectionSerial_ || S.SessionSerial != SessionSerial_ ||
			S.ContentRevision != StatusContentRevision_ || S.SelectionRevision != StatusSelectionRevision_ ||
			S.NativeGeneration != Canvas_->GetViewGeneration())
		{
			QueueAdornment();
			return;
		}
		if (!ArmedClass_.empty() || QuestionPhase_ != TQuestionPhase::Idle)
		{
			S.Shape = {};
			S.Cells.clear();
			S.Eligible = false;
		}
		{
			TVisualWork Native(Busy_, NativeAdornmentWork_);
			// A toolbox drag keeps an empty plane for its placement feedback.
			const auto Update = S.Cells.empty() && ((S.Eligible && S.Shape.Movable) || ToolDrag_) ? TDesignAdornmentUpdate::RebindEmpty
																								  : TDesignAdornmentUpdate::Rebind;
			Canvas_->Adorn(S.Cells, Update);
		}
		CheckLive();
		if (Command != CommandSerial_ || S.DocumentSerial != DocumentSerial_ || S.SelectionSerial != SelectionSerial_ ||
			S.SessionSerial != SessionSerial_ || S.ContentRevision != StatusContentRevision_ || S.SelectionRevision != StatusSelectionRevision_)
		{
			QueueAdornment();
			return;
		}
		S.NativeGeneration = Canvas_->GetViewGeneration();
		if (S.AdornmentView)
			S.AdornmentView->Generation = S.NativeGeneration;
		SyncBrowserMarks(Display_, &S);
		CheckLive();
		Scene_ = std::move(S);
		const bool HadError = !AdornmentError_.empty();
		AdornmentError_.clear();
		if (HadError)
		{
			UpdatePreviewState();
			Status(L"Selection handles restored.");
		}
		SyncCanvasScroll();
	}
	catch (...)
	{
		Scene_ = {};
		RestorePending_ = true;
		throw;
	}
}

void TDesignerShell::DrainAdornment()
{
	if (Busy_ || NativeAdornmentWork_ || RestoreQueued_ || LayoutPending_ || Sizing_ || !Self_)
	{
		return;
	}
	if (RestorePending_)
	{
		RestorePending_ = false;
		try
		{
			RestoreAdornment();
		}
		catch (...)
		{
			RestorePending_ = true;
			throw;
		}
	}
	if (std::exchange(TabPending_, false) && Self_)
	{
		if (auto Next = GetNextDlgTabItem(GetHandle(), Canvas_->GetHandle(), TabPrevious_))
		{
			Detail::TFormAccess::Focus(*this, Next);
		}
	}
}

void TDesignerShell::QueueAdornment()
{
	RestorePending_ = true;
	if (!RestoreQueued_ && !RecoveringDeferred_)
	{
		if (!PostMessageW(GetHandle(), RestoreAdornmentMessage, 0, 0))
		{
			throw std::runtime_error("Cannot queue selection display restoration.");
		}
		RestoreQueued_ = true;
	}
}

void TDesignerShell::BeginGesture(POINT Point, TGrip Grip)
{
	if (!AllowsGrip(Grip, Scene_.Root, Scene_.Align, Scene_.HeightKind, Scene_.Eligible, Scene_.Axes) || !Scene_.Eligible ||
		!AdornmentError_.empty() || !ValidScene(Scene_))
	{
		return;
	}
	Advance(GestureSerial_);
	TGesture G{ Session_->BeginEdit(Grip == TGrip::Move ? "Move component" : "Resize component"), Scene_, Point, Grip, GestureSerial_, CommandSerial_,
		GeometryGrid() };
	const auto Serial = G.Serial;
	Gesture_.emplace(std::move(G));
	Canvas_->BeginCapture();
	CheckLive();
	if (!Gesture_ || Gesture_->Serial != Serial || !ValidScene(Gesture_->Scene) || GetCapture() != Canvas_->GetHandle())
	{
		CancelGesture();
	}
}

void TDesignerShell::NudgeSelection(UINT Key, bool Large)
{
	if (GetFocus() != Canvas_->GetHandle() || GetNativePopupActive() || GetDialogActive() || !ArmedClass_.empty() || Gesture_ || HasPendingProperty())
		return;
	const auto Snapshot = Session_->GetSnapshot();
	const auto Targets = Session_->GetSelection();
	if (Targets.empty())
		return;
	if (Targets.size() == 1 && HasActualPreview(Targets.front()))
	{
		const auto Id = Targets.front();
		auto* Child = PreviewVisual(PreviewReference(Id));
		auto* Container = Child ? Child->GetParent() : nullptr;
		if (Container && Container->GetClassIdentity().GetTraits().Layout.ManagesChildren)
		{
			const auto& NodeId = *Node(Snapshot.GetDocument(), Id).Parent.Id;
			auto Edit = Session_->BeginEdit("Move panel child");
			const auto Direction = Detail::TControlAccess::ChildOrderDirection(*Container);
			if (Direction.X || Direction.Y)
			{
				const auto Step = Direction.X * ((Key == VK_RIGHT) - (Key == VK_LEFT)) + Direction.Y * ((Key == VK_DOWN) - (Key == VK_UP));
				if (!Step)
					return;
				const bool Forward = Step > 0;
				std::size_t I = 0;
				while (&Container->GetControl(I) != Child)
					++I;
				if ((Forward && I + 1 == Container->GetControlCount()) || (!Forward && I == 0))
					return;
				Edit.SetParent(Id, NodeId, Forward ? I + 1 : I - 1);
			}
			else if (auto* Grid = GridParent(*Container))
			{
				auto Cell = Grid->GetCell(*Child);
				Cell.Column += (Key == VK_RIGHT) - (Key == VK_LEFT);
				Cell.Row += (Key == VK_DOWN) - (Key == VK_UP);
				const Detail::TGridDimensions Size{ static_cast<int>(Grid->GetColumnCollection().GetCount()),
					static_cast<int>(Grid->GetRowCollection().GetCount()) };
				if (!Size.Contains(Cell))
					return;
				for (std::size_t I = 0; I < Grid->GetControlCount(); ++I)
				{
					const auto& Other = Grid->GetControl(I);
					if (&Other != Child && Detail::CellsOverlap(Grid->GetCell(Other), Cell))
						return;
				}
				Edit.SetProperties(
					Id, std::array{ TFormProperty("Column", std::int64_t{ Cell.Column }), TFormProperty("Row", std::int64_t{ Cell.Row }) });
			}
			Attempt();
			Session_->Commit(std::move(Edit));
			return;
		}
	}
	const auto Delta = Large ? 10 : 1;
	const int DX = Key == VK_LEFT ? -Delta : Key == VK_RIGHT ? Delta : 0, DY = Key == VK_UP ? -Delta : Key == VK_DOWN ? Delta : 0;
	for (const auto& Id : Targets)
	{
		const auto& Item = Node(Snapshot.GetDocument(), Id);
		if (Id == Snapshot.GetDocument().GetData().Root || Item.Opaque || !HasActualPreview(Id) || !Item.HasParent || !Item.Parent.Id ||
			!Detail::HasConfiguredGeometry(Detail::RequireEditingClass(Catalog_, Item, "read component metadata")))
			return;
		auto Control = Preview_.GetReference<TControl>(Id);
		if (Control.Get()->GetParent()->GetClassIdentity().GetTraits().Layout.ManagesChildren || Control.Get()->GetAlign() != TAlign::None ||
			!GeometryLayoutReady(false, Control.Get()->GetAlign(), Control.Get()->GetParent()->GetLayoutStatus()))
			return;
		auto Ancestor = Item.Parent.Id;
		while (Ancestor)
		{
			if (std::find(Targets.begin(), Targets.end(), *Ancestor) != Targets.end())
				return;
			Ancestor = Node(Snapshot.GetDocument(), *Ancestor).Parent.Id;
		}
		auto Bounds = std::get<TChildGeometry>(Control.Get()->GetGeometry());
		const auto NextLeft = static_cast<std::int64_t>(Bounds.Position.X) + DX, NextTop = static_cast<std::int64_t>(Bounds.Position.Y) + DY;
		if (NextLeft < INT_MIN || NextLeft > INT_MAX || NextTop < INT_MIN || NextTop > INT_MAX)
			return;
		Bounds.Position = { static_cast<int>(NextLeft), static_cast<int>(NextTop) };
		try
		{
			TControl::ValidateGeometry(Bounds);
		}
		catch (const std::out_of_range&)
		{
			return;
		}
	}
	Attempt();
	auto Edit = Session_->BeginEdit("Nudge components");
	for (const auto& Id : Targets)
	{
		const auto& Item = Node(Snapshot.GetDocument(), Id);
		const auto& Type = Detail::RequireEditingClass(Catalog_, Item, "read component metadata");
		auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Item, Type, "Geometry")));
		Geometry.Position.X += DX;
		Geometry.Position.Y += DY;
		Edit.SetProperties(Id, std::array{ TFormProperty("Geometry", TControlGeometry{ Geometry }) });
	}
	if (Session_->Commit(std::move(Edit)))
		Status(L"Selection moved as one edit.");
}

TDesignerShell::TGeometryPlan TDesignerShell::PrepareReparent(
	const TScene& Scene, const TDocumentEdit& Base, std::string_view Target, POINT Corner, POINT Pointer) const
{
	const auto& Document = Scene.Snapshot.GetDocument();
	const auto& Moved = Node(Document, Scene.Id);
	const auto& Type = Detail::RequireEditingClass(Catalog_, Moved, "move component");
	Type.ValidateVisualParent(Detail::RequireEditingClass(Catalog_, Node(Document, Target), "move component"));
	const auto& Container = *Preview_.GetReference<TWinControl>(Target).Get();
	const auto Position = DropPosition(Container, Corner);
	const auto Local = MapPoint(Canvas_->GetHandle(), Container.GetHandle(), Pointer);
	const auto Slot = DropSlot(Container, TPixelPoint{ Local.x, Local.y });
	auto Edit = Base.Fork();
	Edit.SetParent(Scene.Id, Target, Slot.Index);
	auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(Value(Moved, Type, "Geometry")));
	Geometry.Position = Position;
	TControl::ValidateGeometry(Geometry);
	Edit.SetProperties(Scene.Id, std::array{ TFormProperty("Geometry", TControlGeometry{ Geometry }) });
	ClaimGridCell(Edit, Target, Scene.Id, Slot.Cell);
	Detail::AdoptChildren(Edit, Catalog_, std::array{ Scene.Id });
	(void)Edit.Validate();
	// The feedback rectangle is relative to the old parent's basis.
	const auto Origin = ContentCanvasPoint(Container, Position);
	auto Assigned = *Scene.Selected.Get()->GetNativeBounds();
	Assigned.Left = static_cast<int>(Origin.x - Scene.Basis.x);
	Assigned.Top = static_cast<int>(Origin.y - Scene.Basis.y);
	return { std::move(Edit), { Assigned } };
}

TPixelRect TDesignerShell::ContentClip(const TWinControl& Container, TPixelRect Viewport) const
{
	auto Clip = Viewport;
	for (const TWinControl* Ancestor = &Container; Ancestor; Ancestor = Ancestor->GetParent())
	{
		if (const auto Client = NativeRect(*Ancestor, *Canvas_, true))
			Clip = Intersect(Clip, *Client);
		if (Ancestor == &Preview_.GetRoot())
			break;
	}
	return Clip;
}

void TDesignerShell::GesturePointer(const TDesignInput& Input)
{
	if (!Gesture_)
	{
		return;
	}
	if (!ValidScene(Gesture_->Scene) || Gesture_->Command != CommandSerial_ || Input.Generation != Gesture_->Scene.NativeGeneration ||
		GetCapture() != Canvas_->GetHandle())
	{
		CancelGesture();
		return;
	}
	const auto Serial = Gesture_->Serial;
	const auto Point = MapPoint(HWND_DESKTOP, Canvas_->GetHandle(), { Input.ScreenPosition.X, Input.ScreenPosition.Y });
	const auto DX = static_cast<std::int64_t>(Point.x) - Gesture_->Anchor.x;
	const auto DY = static_cast<std::int64_t>(Point.y) - Gesture_->Anchor.y;
	const auto Threshold = LogicalToPixels(TLogicalSize{ 4, 4 }, Canvas_->GetWindowDpi().value());
	Gesture_->Crossed = Gesture_->Crossed || DX >= Threshold.Width || DX <= -Threshold.Width || DY >= Threshold.Height || DY <= -Threshold.Height;
	const auto Scene = Gesture_->Scene;
	std::optional<TGeometryPlan> Plan;
	auto Assigned = *Scene.Selected.Get()->GetNativeBounds();
	if (Scene.Root)
	{
		Assigned.Left = 0;
		Assigned.Top = 0;
	}
	std::wstring Refusal;
	std::string DropTarget;
	bool Reparent = false;
	try
	{
		const auto Delta = Dcl::Detail::DragDelta({ Gesture_->Anchor.x, Gesture_->Anchor.y }, { Point.x, Point.y }, Canvas_->GetWindowDpi().value());
		// A moved component drops into the container under the pointer.
		if (Gesture_->Grip == TGrip::Move && !Scene.Root)
		{
			const auto& Class = Node(Scene.Snapshot.GetDocument(), Scene.Id).Class;
			DropTarget = DropContainer(Point, Class, Scene.Id);
			Reparent = !DropTarget.empty() && DropTarget != Scene.ParentId;
		}
		if (Reparent)
		{
			const POINT Corner{ static_cast<LONG>(Scene.Rectangle.Left + DX), static_cast<LONG>(Scene.Rectangle.Top + DY) };
			Plan.emplace(PrepareReparent(Scene, Gesture_->Draft, DropTarget, Corner, Point));
		}
		else if (Gesture_->Grip == TGrip::Move && Scene.Parent && Scene.Parent.Get()->GetClassIdentity().GetTraits().Layout.ManagesChildren)
		{
			auto Draft = Gesture_->Draft.Fork();
			const auto Local = MapPoint(Canvas_->GetHandle(), Scene.Parent.Get()->GetHandle(), Point);
			const TPixelPoint Target{ Local.x, Local.y };
			const auto& LayoutParent = *Scene.Parent.Get();
			if (const auto Index = Detail::TControlAccess::ChildInsertionIndex(LayoutParent, Target, Scene.Selected.Get()))
			{
				Draft.SetParent(Scene.Id, Scene.ParentId, *Index);
				const auto Bounds = LayoutParent.GetControl(*Index).GetNativeBounds().value();
				Assigned.Left = Bounds.Left;
				Assigned.Top = Bounds.Top;
			}
			else if (auto* Grid = GridParent(LayoutParent))
			{
				auto Cell = Grid->CellAt(Target);
				Draft.SetProperties(
					Scene.Id, std::array{ TFormProperty("Column", std::int64_t{ Cell.Column }), TFormProperty("Row", std::int64_t{ Cell.Row }) });
				const auto Bounds = Grid->CellBounds(Cell);
				Assigned.Left = Bounds.Left;
				Assigned.Top = Bounds.Top;
			}
			(void)Draft.Validate();
			Plan.emplace(TGeometryPlan{ std::move(Draft), { Assigned } });
		}
		else
		{
			const std::array Proposals{ ProposeGeometry(Scene, Gesture_->Grip, Delta.X, Delta.Y, Gesture_->Grid) };
			Plan.emplace(PrepareGeometry(Gesture_->Draft, Proposals));
		}
		Assigned = Plan->Assigned.front();
	}
	catch (const std::out_of_range&)
	{
		Refusal = ErrorText(std::current_exception());
	}
	catch (const std::invalid_argument&)
	{
		Refusal = ErrorText(std::current_exception());
	}
	catch (const TFormError& Error)
	{
		Refusal = Diagnostic(Error);
	}
	if (!Gesture_ || Gesture_->Serial != Serial || !ValidScene(Scene))
	{
		CancelGesture();
		return;
	}
	const bool Valid = Plan.has_value();
	if (Input.Kind == TDesignInputKind::PointerMove)
	{
		if (!Gesture_->Crossed)
		{
			return;
		}
		const auto S = Gesture_->Scene;
		const auto L = static_cast<std::int64_t>(S.Basis.x) + Assigned.Left, T = static_cast<std::int64_t>(S.Basis.y) + Assigned.Top;
		// A drop into another container outlines that container and clips the
		// feedback to its content, where the component will appear.
		auto Clip = S.Clip;
		std::vector<Detail::TDesignAdornmentCell> Cells(0);
		if (Reparent)
		{
			const auto& Container = *Preview_.GetReference<TWinControl>(DropTarget).Get();
			Clip = ContentClip(Container, S.Viewport);
			if (const auto Client = NativeRect(Container, *Canvas_, true))
			{
				const auto Highlight =
					ClipAdornment(OutlineAdornment(*Client, *S.AdornmentView, ::Dcl::SystemColor(COLOR_HOTLIGHT)), S.Viewport, *S.AdornmentView);
				Cells.insert(Cells.end(), Highlight.Cells.begin(), Highlight.Cells.begin() + Highlight.Count);
			}
		}
		// The full grip set follows the outline, so the feedback shows the
		// selection as it will look after the release.
		const COLORREF Outline = Valid                       ? ::Dcl::SystemColor(COLOR_HIGHLIGHT)
			: TApplication(GetContext()).IsDarkModeEnabled() ? RGB(255, 110, 110)
															 : RGB(210, 35, 35);
		const auto Shape = ClipAdornment(Adornment({ L, T, L + Assigned.Width, T + Assigned.Height }, *S.AdornmentView, S.Root, Outline, TGrip::None,
											 S.Align, S.HeightKind, true, S.Axes),
			Clip, *S.AdornmentView);
		Cells.insert(Cells.end(), Shape.Cells.begin(), Shape.Cells.begin() + Shape.Count);
		{
			TVisualWork Native(Busy_, NativeAdornmentWork_);
			Canvas_->Adorn(Cells, TDesignAdornmentUpdate::Feedback);
		}
		CheckLive();
		if (!Gesture_ || Gesture_->Serial != Serial || GestureSerial_ != Serial || !ValidScene(S))
		{
			return;
		}
		if (!Valid)
			Status(L"Resize refused: " + Refusal + L" Release cancels.");
		else if (Reparent)
			Status(L"Move into " + Wide(Node(S.Snapshot.GetDocument(), DropTarget).Name) + L"; release to commit, Escape to cancel.");
		else
			Status(L"Move/resize preview; release to commit, Escape to cancel.");
		return;
	}
	auto G = std::move(*Gesture_);
	Gesture_.reset();
	Completing_ = true;

	struct TComplete
	{
		bool& Flag;

		~TComplete()
		{
			Flag = false;
		}
	} Completion{ Completing_ };

	Advance(GestureSerial_);
	const auto CompletionSerial = GestureSerial_;
	RestorePending_ = true;
	Canvas_->EndCapture();
	CheckLive();
	if (GestureSerial_ != CompletionSerial || CommandSerial_ != G.Command || !ValidScene(G.Scene))
	{
		return;
	}
	if (!G.Crossed || !Valid)
	{
		Status(Valid ? L"Gesture finished without changes." : L"Resize cancelled: " + Refusal);
		return;
	}
	// No native callback between the final token check and model publication.
	if (Session_->Commit(std::move(Plan->Edit)))
	{
		Status(L"Bounds committed as one edit.");
	}
	else
		Status(L"Gesture finished without changes.");
}
