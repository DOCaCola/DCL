// Included inside Detail. A request owns its observation across synchronous native callbacks.
struct TFormGeometryRequest
{
	TDispatchScope Dispatch;
	TComponentRef<TForm> Form;
	TFormGeometryRequest** Slot;
	TFormGeometryRequest* Previous;
	TNativeGeometryReceipt Receipt;
	TPixelSize Before;
	std::optional<TPixelSize> Changed;
	bool Entered = false, Selected = false, Superseded = false;

	TFormGeometryRequest(TForm& Target, TFormGeometryRequest*& Active, TNativeGeometryReceipt Value, TPixelSize Actual)
		: Dispatch(Target.GetContext())
		, Form(Target)
		, Slot(&Active)
		, Previous(Active)
		, Receipt(Value)
		, Before(Actual)
	{
		Active = this;
	}

	~TFormGeometryRequest()
	{
		if (Form && *Slot == this)
			*Slot = TFormAccess::NativeGeneration(*Form.Get()) == Receipt.Identity.Generation ? Previous : nullptr;
	}
};

namespace
{
	thread_local void (*GeometryReceiptObserver)(const TNativeGeometryReceipt&) noexcept = nullptr;
	thread_local void (*ExternalGeometryObserver)(TFormTestAccess::TExternalGeometryEvent) noexcept = nullptr;

	void ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent Event) noexcept
	{
		if (ExternalGeometryObserver)
			ExternalGeometryObserver(Event);
	}

	TPixelSize MeasuredOuterExtent(HWND Window)
	{
		RECT R{};
		if (!GetWindowRect(Window, &R))
			NativeError("Native form request readback");
		const auto W = static_cast<std::int64_t>(R.right) - R.left, H = static_cast<std::int64_t>(R.bottom) - R.top;
		if (W < 0 || H < 0 || W > INT_MAX || H > INT_MAX)
			throw std::out_of_range("Native form request exceeds the extent range.");
		return { static_cast<int>(W), static_cast<int>(H) };
	}
}

void TFormTestAccess::GeometryReceipts(void (*Observer)(const TNativeGeometryReceipt&) noexcept)
{
	GeometryReceiptObserver = Observer;
}

void TFormTestAccess::ExternalGeometry(void (*Observer)(TExternalGeometryEvent) noexcept)
{
	ExternalGeometryObserver = Observer;
}

std::optional<TNativeGeometryReceipt> TFormAccess::SetNativeBounds(TForm& Form, TPixelBounds Bounds, UINT Flags)
{
	const auto Window = Form.Handle_;
	const auto Dpi = Form.GetWindowDpi().value();
	auto& State = Form.NativePresentation_;
	TCommandAccess::Advance(State.GeometryRequestSerial);
	const TNativeGeometryIdentity Identity{ reinterpret_cast<std::uintptr_t>(Window), Form.NativeGeneration_, State.GeometryRequestSerial,
		Form.GeometryRevision_, Dpi };
	TFormGeometryRequest Request(Form, State.GeometryRequest,
		{ Identity, { Bounds.Width, Bounds.Height }, { Bounds.Width, Bounds.Height }, TNativeGeometrySource::Entry }, MeasuredOuterExtent(Window));
	if (!CallbackNative(
			[&]
			{
				return SetWindowPos(Window, nullptr, Bounds.Left, Bounds.Top, Bounds.Width, Bounds.Height, Flags);
			}))
		NativeError("Set native form bounds");
	if (!Request.Form || Form.Handle_ != Window || Form.NativeGeneration_ != Identity.Generation || State.GeometryRequestSerial != Identity.Request ||
		Form.GeometryRevision_ != Identity.GeometryRevision || Form.GetWindowDpi() != std::optional<TDpi>(Dpi) || Request.Superseded ||
		!Request.Selected)
		return {};
	const auto Actual = MeasuredOuterExtent(Window);
	if (Actual != Request.Receipt.Accepted || (Request.Changed && *Request.Changed != Actual))
		return {};
	// An unchanged native rectangle need not send WINDOWPOSCHANGED. Both real
	// measurements must then agree with this request's observed changing value.
	if (!Request.Changed && Request.Before != Actual)
		return {};
	if (GeometryReceiptObserver)
		GeometryReceiptObserver(Request.Receipt);
	return Request.Receipt;
}

void TFormAccess::ObserveGeometry(TForm& Form, HWND Window, const WINDOWPOS& Position, TGeometryObservation Phase)
{
	auto& State = Form.NativePresentation_;
	auto* Request = State.GeometryRequest;
	if (!Request)
	{
		if (Phase == TGeometryObservation::Entry)
			TCommandAccess::Advance(State.GeometryRequestSerial);
		return;
	}
	if (Request->Receipt.Identity.Window != reinterpret_cast<std::uintptr_t>(Window) ||
		Request->Receipt.Identity.Generation != Form.NativeGeneration_ || Request->Receipt.Identity.Request != State.GeometryRequestSerial)
		return;
	const TPixelSize Size{ Position.cx, Position.cy };
	if (Phase == TGeometryObservation::Entry)
	{
		if (Request->Entered)
			Request->Superseded = true;
		Request->Entered = true;
	}
	else if (Phase == TGeometryObservation::Changed)
		Request->Changed = Size;
	else if (Request->Entered)
	{
		Request->Receipt.Accepted = Size;
		Request->Receipt.Source =
			Phase == TGeometryObservation::DefaultProcessing ? TNativeGeometrySource::DefaultProcessing : TNativeGeometrySource::Entry;
		Request->Selected = true;
	}
}

std::optional<TFormAccess::TExternalGeometry> TFormAccess::BeginExternalGeometry(TForm& Form, const WINDOWPOS& Position)
{
	ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent::Classified);
	if ((Position.flags & (SWP_NOMOVE | SWP_NOSIZE)) == (SWP_NOMOVE | SWP_NOSIZE) || Form.GetMode() != TCreationMode::Runtime || Form.Design_ ||
		Form.Creating_ || Form.ApplyingBounds_ || Form.Suppressed_ || Form.NativePresentation_.GeometryRequest || !Form.IsApplicationReady() ||
		!Form.Endpoint_ || Form.Endpoint_->UserGeometryActive || Form.Endpoint_->NonRestored || Form.Endpoint_->RestoreGeometryPending ||
		Form.Presentation_->Transition || PresentationDeliveryHeld(Form) || IsIconic(Form.Handle_) || IsZoomed(Form.Handle_))
	{
		ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent::Refused);
		return {};
	}
	return TExternalGeometry{ { reinterpret_cast<std::uintptr_t>(Form.Handle_), Form.NativeGeneration_,
								  Form.NativePresentation_.GeometryRequestSerial, Form.GeometryRevision_, *Form.GetWindowDpi() },
		!(Position.flags & SWP_NOMOVE), !(Position.flags & SWP_NOSIZE) };
}

void TFormAccess::CompleteExternalGeometry(TForm& Form, const TExternalGeometry& Request)
{
	ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent::Completed);
	const auto& Identity = Request.Identity;
	if (reinterpret_cast<std::uintptr_t>(Form.Handle_) != Identity.Window || Form.NativeGeneration_ != Identity.Generation ||
		Form.NativePresentation_.GeometryRequestSerial != Identity.Request || Form.GeometryRevision_ != Identity.GeometryRevision ||
		Form.GetWindowDpi() != std::optional<TDpi>(Identity.Dpi))
	{
		ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent::Refused);
		return;
	}
	WINDOWPOS Position{};
	Position.flags = (Request.Moved ? 0 : SWP_NOMOVE) | (Request.Sized ? 0 : SWP_NOSIZE);
	if (!BeginExternalGeometry(Form, Position))
		return;
	const auto Before = Form.GeometryRevision_;
	CaptureNativeGeometry(Form, Request.Moved, Request.Sized);
	if (Form.GeometryRevision_ != Before)
		ObserveExternalGeometry(TFormTestAccess::TExternalGeometryEvent::Adopted);
}

void TFormAccess::CaptureNativeGeometry(TForm& Form, bool Moved, bool Sized)
{
	auto Geometry = std::get<TFormGeometry>(Form.Geometry_);
	if (Moved)
	{
		RECT Outer{};
		if (!GetWindowRect(Form.Handle_, &Outer))
			NativeError("Completed native form position");
		Geometry.DesktopPosition = { Outer.left, Outer.top };
	}
	if (Sized)
	{
		RECT Client{};
		if (!FormClientRect(Form.Handle_, &Client))
			NativeError("Completed native form client size");
		Geometry.ClientSize = PixelsToLogical(TPixelSize{ Client.right, Client.bottom }, *Form.GetWindowDpi());
	}
	TControl::ValidateGeometry(Geometry);
	if (Form.Geometry_ != TControlGeometry(Geometry))
	{
		if (Form.GeometryRevision_ == UINT64_MAX)
			throw std::overflow_error("Control geometry revision exhausted.");
		TLayoutAccess::PublishGeometry(Form, Geometry);
	}
	Form.NativeBounds_ = *Form.GetNativeBounds();
}
