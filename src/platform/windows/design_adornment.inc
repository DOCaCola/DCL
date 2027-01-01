// Private native role; included inside Detail after TDesignAccess.
namespace
{
	constexpr wchar_t AdornmentClass[] = L"Dcl.Native.DesignAdornment";

	struct TRegion
	{
		HRGN Handle = nullptr;

		explicit TRegion(HRGN Value)
			: Handle(Value)
		{
			if (!Handle)
			{
				NativeError("Design CreateRectRgn");
			}
		}

		~TRegion() noexcept
		{
			if (Handle && !DeleteObject(Handle))
			{
				FatalNativeCleanup();
			}
		}

		TRegion(const TRegion&) = delete;
		TRegion& operator=(const TRegion&) = delete;
	};

	HRGN AdornmentRegion(const TAdornmentData& Data, const std::shared_ptr<TDesignMenu>& Menu)
	{
		Fault(TDesignFault::RegionCreate);
		TRegion Result(CreateRectRgn(0, 0, 0, 0));
		for (std::size_t Index = 0; Index < Data.Count; ++Index)
		{
			const auto R = PixelBoundsToRect((*Data.Cells)[Index].Bounds);
			TRegion Cell(CreateRectRgn(R.left, R.top, R.right, R.bottom));
			Fault(TDesignFault::RegionUnion);
			if (CombineRgn(Result.Handle, Result.Handle, Cell.Handle, RGN_OR) == ERROR)
			{
				NativeError("Design CombineRgn");
			}
		}
		if (Menu)
			for (const auto& Panel : Menu->Panels)
			{
				RECT R{};
				if (!IntersectRect(&R, &Panel.Bounds, &Data.Viewport))
					continue;
				TRegion Cell(CreateRectRgn(R.left, R.top, R.right, R.bottom));
				if (CombineRgn(Result.Handle, Result.Handle, Cell.Handle, RGN_OR) == ERROR)
					NativeError("Design menu panel region");
			}
		const auto ResultHandle = Result.Handle;
		Result.Handle = nullptr;
		return ResultHandle;
	}

	std::optional<TAdornmentData> PrepareAdornment(const std::shared_ptr<TDesignAttachment>& State, std::span<const TDesignAdornmentCell> Cells)
	{
		for (const auto& Cell : Cells)
			ValidateAdornmentCell(Cell);
		const auto Generation = State->Generation;
		TAdornmentData Result;
		Result.HasBinding = !Cells.empty();
		auto Prepared = std::make_shared<std::vector<TProjectedAdornmentCell>>();
		Prepared->reserve(Cells.size());
		const auto Canvas = State->Surface.Get()->GetHandle();
		const auto Measured = TControlAccess::MeasureViewPixels(*State->Surface.Get(), *State->Surface.Get(), true);
		const auto Dpi = State->Surface.Get()->GetWindowDpi();
		const auto View = Measured && Dpi && TDesignAccess::Valid(State, Generation)
			? std::optional<TAdornmentView>{ { *Measured, *Dpi, Generation } }
			: std::nullopt;
		if (!View)
			return {};
		Result.Viewport = PixelBoundsToRect(View->Viewport);
		const auto Parent = ::GetParent(Canvas);
		if (!Parent)
		{
			throw std::logic_error("Design adornment requires a native Runtime parent.");
		}
		SetLastError(0);
		if (!MapWindowPoints(Canvas, Parent, &Result.Position, 1) && GetLastError())
		{
			NativeError("Design adornment MapWindowPoints");
		}
		for (const auto& Cell : Cells)
			if (const auto Projected = ProjectAdornment(Cell, View, State->Generation))
				Prepared->push_back(*Projected);
		Result.Count = Prepared->size();
		Result.Cells = std::move(Prepared);
		return Result;
	}

	void TransferRegion(HWND Window, TRegion& Region)
	{
		Fault(TDesignFault::RegionTransfer);
		if (!SetWindowRgn(Window, Region.Handle, FALSE))
		{
			NativeError("Design SetWindowRgn");
		}
		Region.Handle = nullptr; // Only a successful transfer belongs to Windows.
		Hook(RegionHook);
	}

	std::shared_ptr<TDesignEpoch> PrepareEpoch(const std::shared_ptr<TDesignAttachment>& State)
	{
		if (State->Generation >= std::numeric_limits<std::uint64_t>::max() - 1)
		{
			throw std::overflow_error("Design native generation exhausted.");
		}
		auto Result = std::make_shared<TDesignEpoch>(State->Controls.size(), State->Epoch->Canvas, State->Generation + 1);
		std::copy(State->Epoch->Windows.begin(), State->Epoch->Windows.end(), Result->Windows.begin());
		std::copy(State->Epoch->ListWindows.begin(), State->Epoch->ListWindows.end(), Result->ListWindows.begin());
		Result->NestedWindows = State->Epoch->NestedWindows;
		Result->Windows.back() = nullptr;
		return Result;
	}
}

void TDesignPlane::Close() noexcept
{
	Published = false;
	if (Window && !DestroyWindow(Window))
	{
		FatalNativeCleanup();
	}
}

bool TDesignAccess::InvalidateBackdrop(const std::shared_ptr<TDesignAttachment>& State) noexcept
{
	auto* Surface = State->Surface.Get();
	if (!Surface || Surface->Attachment_ != State || !Surface->Handle_)
	{
		return true;
	}
	// The canvas excludes the plane from drawing. Changed/removed cells expose
	// canvas, preview client and frame pixels that must enter their update regions.
	// Schedule ordinary painting after publication; do not dispatch paint here.
	return RedrawWindow(Surface->Handle_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN) != FALSE;
}

namespace
{
	bool SamePlane(const TAdornmentData& Previous, const TAdornmentData& Next)
	{
		return Previous.Position.x == Next.Position.x && Previous.Position.y == Next.Position.y &&
			EqualRect(&Previous.Viewport, &Next.Viewport) != FALSE;
	}
}

void TDesignAccess::DropAdornment(const std::shared_ptr<TDesignAttachment>& State) noexcept
{
	auto Plane = std::move(State->Plane);
	if (Plane)
	{
		Plane->Close();
		if (!InvalidateBackdrop(State))
		{
			FatalNativeCleanup();
		}
	}
}

void TDesignAccess::Basis(TWinControl& Control, bool Force) const
{
	auto State = Control.Design_;
	if (Control.GetClassIdentity().IsA(TDesignSurface::StaticIdentity()))
		State = static_cast<TDesignSurface&>(Control).Attachment_;
	if (!State || State->Building || (!Force && !State->Plane && !State->Captured && !State->AdornmentWork))
	{
		return;
	}
	if (State->Retiring)
	{
		throw std::logic_error("Design geometry changed during retirement.");
	}
	if (State->ReadsHeld && !State->RetainedUpdate.expired())
	{
		DropAdornment(State);
		return;
	}
	auto Epoch = PrepareEpoch(State);
	const auto Generation = Epoch->Generation;
	Retire(State, nullptr, false, true);
	Require(State, Generation);
	State->Epoch = std::move(Epoch);
}

void TDesignAccess::Restack(TWinControl& Parent) const
{
	const auto State = Parent.Session_->Design.lock();
	if (!State || !State->Plane || !State->Plane->Published || !Current(State))
	{
		return;
	}
	const auto Plane = State->Plane;
	const auto Window = Plane->Window;
	const auto ParentWindow = Parent.Handle_;
	if (::GetParent(Window) != ParentWindow)
	{
		return;
	}
	const auto Generation = State->Generation;
	Fault(TDesignFault::PlaneRestack);
	if (!SetWindowPos(Window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
	{
		NativeError("Design plane restack");
	}
	if (!Valid(State, Generation) || State->Plane != Plane || !Plane->Published || Plane->Window != Window || ::GetParent(Window) != ParentWindow)
	{
		throw std::logic_error("Design plane changed during native ordering.");
	}
}

void TDesignAccess::SetAdornment(
	const std::shared_ptr<TDesignAttachment>& State, std::span<const TDesignAdornmentCell> Cells, TDesignAdornmentUpdate Update)
{
	if (!State || !Current(State) || !State->Active || State->Building || State->Retiring)
	{
		throw std::logic_error("Adornment requires an active, stable Design view.");
	}
	const auto Canvas = State->Surface.Get()->GetHandle();
	if (!IsWindowVisible(Canvas) || !IsWindowEnabled(Canvas))
	{
		throw std::logic_error("Adornment requires a visible enabled canvas.");
	}
	ValidatePlaneUpdate(State, Update);
	if (Update == TDesignAdornmentUpdate::RebindEmpty && !Cells.empty())
		throw std::invalid_argument("Empty adornment binding requires an empty cell span.");
	auto Data = PrepareAdornment(State, Cells);
	if (!Data)
	{
		DropAdornment(State);
		return;
	}
	if (Update != TDesignAdornmentUpdate::Rebind)
		Data->HasBinding = true;
	PublishPlane(State, *Data, Update);
}

void TDesignAccess::PublishMenuPanels(
	const std::shared_ptr<TDesignAttachment>& State, const std::shared_ptr<TDesignMenu>& Menu, const std::shared_ptr<TDesignEpoch>& Epoch)
{
	if (!Current(State) || !State->Active || State->Building || State->Retiring || State->ActiveMenu() != Menu || !Menu->Source ||
		State->Epoch != Epoch || Epoch->Generation != State->Generation || !State->MenuSource(Menu))
		throw std::logic_error("Menu panels require the active matching Design source and epoch.");
	const auto Canvas = State->Surface.Get()->GetHandle();
	if (!IsWindowEnabled(Canvas) || ::GetParent(State->Root.Get()->GetHandle()) != Canvas)
		throw std::logic_error("Menu panels require a realized enabled owned canvas.");
	ValidatePlaneUpdate(State, TDesignAdornmentUpdate::Rebind);
	auto Data = PrepareAdornment(State, {});
	if (!Data)
	{
		DropAdornment(State);
		return;
	}
	if (const auto Plane = State->Plane; Plane && Plane->Published)
	{
		Data->Count = Plane->Data.Count;
		Data->HasBinding = Plane->Data.HasBinding;
		Data->Cells = Plane->Data.Cells;
	}
	PublishPlane(State, *Data, TDesignAdornmentUpdate::Rebind, Menu);
}

void TDesignAccess::ValidatePlaneUpdate(const std::shared_ptr<TDesignAttachment>& State, TDesignAdornmentUpdate Update)
{
	if (Update != TDesignAdornmentUpdate::Rebind && Update != TDesignAdornmentUpdate::Feedback && Update != TDesignAdornmentUpdate::RebindEmpty)
	{
		throw std::invalid_argument("Invalid Design adornment update.");
	}
	const bool Feedback = Update == TDesignAdornmentUpdate::Feedback;
	const auto Previous = State->Plane;
	if (Feedback && (!Previous || !Previous->Published || !State->Captured || GetCapture() != State->Surface.Get()->GetHandle()))
	{
		throw std::logic_error("Adornment feedback requires an existing binding and canvas capture.");
	}
	if (State->UpdateSerial == std::numeric_limits<std::uint64_t>::max())
	{
		throw std::overflow_error("Design adornment update serial exhausted.");
	}
}

void TDesignAccess::PublishPlane(const std::shared_ptr<TDesignAttachment>& State, TAdornmentData Data, TDesignAdornmentUpdate Update,
	const std::shared_ptr<TDesignMenu>& Menu, bool ReplacePopup)
{
	const bool Feedback = Update == TDesignAdornmentUpdate::Feedback;
	const auto Previous = State->Plane;
	const auto OldPopup = State->Popup, OldMain = State->Menu;
	const auto RenderMenu = ReplacePopup ? (Menu ? Menu : State->Menu) : State->ActiveMenu();
	bool PopupPublished = false;
	TRegion Region(AdornmentRegion(Data, RenderMenu));
	auto Epoch = Feedback ? State->Epoch : PrepareEpoch(State);
	auto Plane = Feedback ? Previous : (!Data.HasBinding && (!RenderMenu || RenderMenu->Panels.empty()) ? nullptr : std::make_shared<TDesignPlane>());
	const auto OriginalGeneration = State->Generation;
	const auto Serial = ++State->UpdateSerial;

	struct TWorkScope
	{
		TDesignAttachment& State;

		explicit TWorkScope(TDesignAttachment& Value)
			: State(Value)
		{
			++State.AdornmentWork;
		}

		~TWorkScope()
		{
			--State.AdornmentWork;
		}
	} Work(*State);

	auto Generation = OriginalGeneration;
	const auto Fresh = [&]
	{
		return Valid(State, Generation) && State->Active && !State->Retiring && State->UpdateSerial == Serial &&
			(ReplacePopup ? (State->Menu == OldMain && State->Popup == (PopupPublished ? Menu : OldPopup) && (!Menu || State->MenuSource(Menu)))
						  : (!Menu || (State->ActiveMenu() == Menu && State->MenuSource(Menu)))) &&
			(!Feedback || (State->Plane == Plane && Plane->Published && State->Captured && GetCapture() == State->Surface.Get()->GetHandle()));
	};
	bool Retired = false;
	try
	{
		if (!Feedback)
		{
			if (Plane)
			{
				const auto Session = State->Session.lock();
				const auto& Class = Session->AuxiliaryWindowClass(&PlaneProcedure, TWindowClassKind::Adornment);
				Plane->State = State;
				Fault(TDesignFault::PlaneCreate);
				const auto Parent = ::GetParent(State->Surface.Get()->GetHandle());
				const auto Window = CreateWindowExW(0, AdornmentClass, L"", WS_CHILD | WS_CLIPSIBLINGS, Data.Position.x, Data.Position.y,
					Data.Viewport.right, Data.Viewport.bottom, Parent, nullptr, Class.Module(), Plane.get());
				if (Plane->CreationError)
				{
					std::rethrow_exception(Plane->CreationError);
				}
				if (!Window)
				{
					NativeError("Design plane CreateWindowExW");
				}
				if (!Fresh())
				{
					throw std::logic_error("Adornment superseded during preparation.");
				}
			}
			Generation = Epoch->Generation;
			Retired = true;
			Retire(State, nullptr, false, true);
			if (!Fresh())
			{
				throw std::logic_error("Adornment superseded during retirement.");
			}
			State->Epoch = Epoch;
			if (ReplacePopup)
			{
				State->Popup = Menu;
				PopupPublished = true;
				if (Menu && State->Menu)
				{
					State->Menu->Panels.clear();
					State->Menu->Selected = MenuNoParent;
					State->Menu->Request = {};
				}
			}
		}
		if (!Plane)
		{
			return;
		} // Empty Rebind still retired the old input epoch.
		// A feedback step in place repaints only the canvas pixels it uncovers:
		// the old cells minus the new ones. The plane paints every pixel it keeps
		// or newly covers itself, so the preview controls below do not repaint.
		std::optional<TRegion> Uncovered;
		if (Feedback && SamePlane(Plane->Data, Data))
		{
			Uncovered.emplace(AdornmentRegion(Plane->Data, RenderMenu));
			if (CombineRgn(Uncovered->Handle, Uncovered->Handle, Region.Handle, RGN_DIFF) == ERROR)
			{
				NativeError("Design uncovered region");
			}
		}
		TransferRegion(Plane->Window, Region);
		if (!Fresh())
		{
			throw std::logic_error("Adornment superseded during region publication.");
		}
		Fault(TDesignFault::PlanePosition);
		if (!SetWindowPos(Plane->Window, HWND_TOP, Data.Position.x, Data.Position.y, Data.Viewport.right, Data.Viewport.bottom, SWP_NOACTIVATE))
		{
			NativeError("Design plane SetWindowPos");
		}
		if (!Fresh())
		{
			throw std::logic_error("Adornment superseded during geometry publication.");
		}
		Plane->Data = Data;
		if (!Feedback)
		{
			State->Plane = Plane;
			State->Epoch->Windows.back() = Plane->Window;
			Plane->Published = true;
			ShowWindow(Plane->Window, SW_SHOWNOACTIVATE);
			if (!Fresh() || State->Plane != Plane)
			{
				throw std::logic_error("Adornment superseded while showing.");
			}
		}
		const auto Canvas = State->Surface.Get()->GetHandle();
		const bool Backdrop = Uncovered
			? RedrawWindow(Canvas, nullptr, Uncovered->Handle, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN) != FALSE
			: InvalidateBackdrop(State);
		if (!Backdrop || !InvalidateRect(Plane->Window, nullptr, FALSE))
		{
			NativeError("Design adornment repaint publication");
		}
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (State->UpdateSerial == Serial)
		{
			if (Feedback || Retired)
			{
				DropAdornment(State);
			}
			if (Feedback)
			{
				Cancel(State);
			}
		}
		else if (Feedback && Current(State) && State->Plane == Plane && Plane->Published && Plane->Window)
		{
			// SetWindowRgn dispatches native messages. A nested completed Feedback owns
			// the cells; repair any outer native region completion from that owned data.
			try
			{
				while (Current(State) && State->Plane == Plane && Plane->Published && Plane->Window)
				{
					const auto CurrentSerial = State->UpdateSerial;
					const auto CurrentData = Plane->Data;
					TRegion CurrentRegion(AdornmentRegion(CurrentData, State->ActiveMenu()));
					TransferRegion(Plane->Window, CurrentRegion);
					if (State->UpdateSerial != CurrentSerial)
					{
						continue;
					}
					if (State->Plane == Plane && Plane->Published && (!InvalidateBackdrop(State) || !InvalidateRect(Plane->Window, nullptr, FALSE)))
					{
						NativeError("Design adornment repaint publication");
					}
					break;
				}
			}
			catch (...)
			{
				if (State->Plane == Plane)
				{
					DropAdornment(State);
					Cancel(State);
				}
				throw;
			}
		}
		std::rethrow_exception(Error);
	}
}

LRESULT CALLBACK TDesignAccess::PlaneProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
	TModalPublicationCallback Publication(Message);
	auto* Raw = reinterpret_cast<TDesignPlane*>(GetWindowLongPtrW(Window, GWLP_USERDATA));
	if (Message == WM_NCCREATE)
	{
		Raw = static_cast<TDesignPlane*>(reinterpret_cast<CREATESTRUCTW*>(LParam)->lpCreateParams);
	}
	if (!Raw)
	{
		return DefWindowProcW(Window, Message, WParam, LParam);
	}
	const auto State = Raw->State.lock();
	const auto Session = State ? State->Session.lock() : nullptr;
	// Retain a published association across callbacks/disposal. Prepared roles are
	// retained by their creating call, never borrowed from a component's storage.
	const auto Retained = State ? State->Plane : nullptr;
	if (Message == WM_NCDESTROY)
	{
		Raw->PaintLifetime->Current = false;
		Raw->Published = false;
		Raw->Window = nullptr;
		SetLastError(0);
		if (!SetWindowLongPtrW(Window, GWLP_USERDATA, 0) && GetLastError())
		{
			FatalNativeCleanup();
		}
		if (State && Retained.get() == Raw && !State->Retiring)
		{
			DropAdornment(State);
			try
			{
				Cancel(State);
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
		}
		return DefWindowProcW(Window, Message, WParam, LParam);
	}
	TProjectionFailureScope Projection(TDeferredFailureSource::Adornments);
	try
	{
		TDispatchScope Dispatch(Session->Context);
		if (Message == WM_NCCREATE)
		{
			Fault(TDesignFault::PlaneAssociation);
			SetLastError(0);
			if (!SetWindowLongPtrW(Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Raw)) && GetLastError())
			{
				NativeError("Design plane association");
			}
			Raw->Window = Window;
			return TRUE;
		}
		if (Message == WM_ERASEBKGND)
		{
			return 1;
		}
		const auto RenderPlane = [&](HDC Dc, TNativePaintLease Paint = {})
		{
			Fault(TDesignFault::PlanePaint);
			TNativeDcState Saved(Dc, Paint);
			if (Raw->Published)
			{
				const auto Brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
				if (!Brush)
				{
					NativeError("Design plane stock brush");
				}
				if (const auto Menu = State->ActiveMenu(); Menu && State->MenuSource(Menu))
					Menu->Paint(Dc, true, Paint);
				for (std::size_t Index = 0; Index < Raw->Data.Count; ++Index)
				{
					const auto& Cell = (*Raw->Data.Cells)[Index];
					const auto Rectangle = PixelBoundsToRect(Cell.Bounds);
					if (SetDCBrushColor(Dc, Cell.Color) == CLR_INVALID || !FillRect(Dc, &Rectangle, Brush))
					{
						NativeError("Design plane FillRect");
					}
				}
			}
		};
		if (Message == WM_PRINTCLIENT)
		{
			RenderPlane(reinterpret_cast<HDC>(WParam));
			return 0;
		}
		if (Message == WM_PAINT)
		{
			const auto Lifetime = Raw->PaintLifetime;
			TNativePaintScope Paint(Window, Lifetime);
			if (!Lifetime->Current)
				return 0;
			RenderPlane(Paint.GetDc(), Lifetime);
			return 0;
		}
		if (Message == WM_GETDLGCODE)
		{
			return DLGC_WANTALLKEYS | DLGC_WANTTAB;
		}
		if (Message == WM_MOUSEACTIVATE)
		{
			return MA_NOACTIVATE;
		}
		if (Message == WM_SETFOCUS)
		{
			if (Current(State))
			{
				TFormAccess::Focus(*State->Surface.Get(), State->Surface.Get()->GetHandle());
			}
			return 0;
		}
		if (InputMessage(Message) || Message == WM_COMMAND || Message == WM_NOTIFY)
		{
			LRESULT Result = 0;
			if (Raw->Published && State->Plane.get() == Raw)
			{
				Input(State, {}, Window, Message, WParam, LParam, Result);
			}
			return Result;
		}
		return DefWindowProcW(Window, Message, WParam, LParam);
	}
	catch (...)
	{
		if (!Raw->Published && Message == WM_NCCREATE)
		{
			Raw->CreationError = std::current_exception();
		}
		else if (Message == WM_PAINT || Message == WM_PRINTCLIENT)
		{
			const auto Error = std::current_exception();
			if (!TCallbackFailureScope::Capture(Error))
			{
				State->AdornmentFailed = true;
				State->Active = false;
				State->Epoch.reset();
				DropAdornment(State);
				try
				{
					Cancel(State);
				}
				catch (...)
				{
					FatalNativeCleanup();
				}
				Session->ReportDeferred(Error, TDeferredFailureSource::Adornments);
			}
		}
		else
		{
			Session->Report(std::current_exception());
		}
		return Message == WM_NCCREATE ? FALSE : 0;
	}
}

std::size_t TDesignTestAccess::AdornmentCells(TDesignSurface& Surface, std::span<TProjectedAdornmentCell> Cells)
{
	const auto State = Surface.Attachment_;
	const auto Plane = State ? State->Plane : nullptr;
	if (!Plane || !Plane->Published)
		return 0;
	if (Cells.size() < Plane->Data.Count)
		throw std::out_of_range("Adornment readback span is too small.");
	if (Plane->Data.Count)
		std::copy_n(Plane->Data.Cells->begin(), Plane->Data.Count, Cells.begin());
	return Plane->Data.Count;
}
