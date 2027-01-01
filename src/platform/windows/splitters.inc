namespace Detail
{
	struct TSplitterIndicator : std::enable_shared_from_this<TSplitterIndicator>
	{
		explicit TSplitterIndicator(TCustomControl& Owner)
			: Self(Owner)
		{
		}

		TComponentRef<TCustomControl> Self;
		HWND Ghost = nullptr;
		HBRUSH PatternBrush = nullptr;
		TResizeStyle Style = TResizeStyle::Pattern;
		std::shared_ptr<TNativePaintLifetime> GhostPaintLifetime;
		RECT GhostBounds{};
		unsigned GhostPaints = 0;

		~TSplitterIndicator()
		{
			if (Ghost && !DestroyWindow(Ghost))
				FatalNativeCleanup();
			if (PatternBrush && !DeleteObject(PatternBrush))
				FatalNativeCleanup();
		}
	};

	struct TSplitterState
	{
		TComponentRef<TSplitter> Self;
		TComponentRef<TControl> Edge, Client;
		TComponentRef<TWinControl> Parent;
		std::shared_ptr<TSplitterIndicator> Indicator;
		TResizeStyle DragStyle = TResizeStyle::Line;
		int OriginalExtent = 0;
		bool AppliedLive = false;
		POINT Start{};
		int Original = 0, Requested = 0, Proposed = 0, Minimum = 0, Maximum = 0;
		std::uint64_t Revision = 0;
		std::uint64_t BindingRevision = 0;
		bool Active = false;

		explicit TSplitterState(TSplitter& C)
			: Self(C)
		{
		}
	};

	struct TSplitterAccess
	{
		struct TPaneWrite;
		static void ValidatePanes(TSplitter&, TComponentRef<TControl>, TComponentRef<TControl>);
		static void PublishPanes(TSplitter&, TComponentRef<TControl>, TComponentRef<TControl>) noexcept;
		static void CompletePanes(TSplitter&) noexcept;
		template<bool Edge>
		static std::unique_ptr<TPreparedPropertyWrite> PreparePane(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static bool Vertical(TAlign Align)
		{
			return Align == TAlign::Left || Align == TAlign::Right;
		}

		static bool Bound(const TSplitter& C)
		{
			const auto S = C.Split_;
			auto* Edge = S->Edge.Get();
			auto* Client = S->Client.Get();
			auto* Parent = C.GetParent();
			return Edge && Client && Parent && Edge != Client && Edge != &C && Client != &C && C.GetMode() == TCreationMode::Runtime &&
				Edge->GetMode() == C.GetMode() && Client->GetMode() == C.GetMode() && Edge->GetParent() == Parent && Client->GetParent() == Parent &&
				Edge->GetAlign() == C.GetAlign() && Client->GetAlign() == TAlign::Client && C.GetEnabled() && C.GetVisible() && Edge->GetVisible() &&
				Client->GetVisible() && Parent->GetLayoutStatus() == TLayoutStatus::Ready && !Parent->GetLayoutPending() && C.HandleAllocated() &&
				TCollectionAccess::InputActive(C) && Adjacent(C, *Edge, *Client);
		}

		static bool Adjacent(const TSplitter& C, const TControl& E, const TControl& R)
		{
			const auto EdgeBounds = E.GetNativeBounds(), ClientBounds = R.GetNativeBounds(), Bounds = C.GetNativeBounds();
			if (!EdgeBounds || !ClientBounds || !Bounds)
				return false;
			const auto Dpi = *C.GetWindowDpi();
			const bool HorizontalAxis = Vertical(C.GetAlign());
			const auto Interval = [&](const TControl& Control, TPixelBounds Box)
			{
				const auto Margin = TLayoutAccess::Margins(Control, Dpi);
				const std::int64_t Start = HorizontalAxis ? Box.Left : Box.Top;
				const auto Extent = HorizontalAxis ? Box.Width : Box.Height;
				return std::pair{ Start - (HorizontalAxis ? Margin.Left : Margin.Top),
					Start + Extent + (HorizontalAxis ? Margin.Right : Margin.Bottom) };
			};
			const auto Edge = Interval(E, *EdgeBounds);
			const auto Client = Interval(R, *ClientBounds);
			const auto Split = Interval(C, *Bounds);
			if (C.GetAlign() == TAlign::Left || C.GetAlign() == TAlign::Top)
				return Edge.second == Split.first && Split.second == Client.first;
			return Client.second == Split.first && Split.second == Edge.first;
		}

		static bool Limits(TSplitter& C)
		{
			auto S = C.Split_;
			auto& Edge = *S->Edge.Get();
			auto& Client = *S->Client.Get();
			const auto E = TLayoutAccess::OuterMinimum(Edge), R = TLayoutAccess::OuterMinimum(Client);
			const bool V = Vertical(C.GetAlign());
			const auto EdgeBounds = *Edge.GetNativeBounds(), ClientBounds = *Client.GetNativeBounds();
			S->Minimum = V ? E.cx : E.cy;
			const auto Extent = V ? EdgeBounds.Width : EdgeBounds.Height;
			S->Maximum =
				TLayoutAccess::Checked(static_cast<std::int64_t>(Extent) + (V ? ClientBounds.Width : ClientBounds.Height) - (V ? R.cx : R.cy));
			return S->Maximum >= S->Minimum;
		}

		static bool TrackingCurrent(TSplitter& C)
		{
			const auto S = C.Split_;
			if (!S->Parent || S->Parent.Get() != C.GetParent())
				return false;
			const auto Revision = C.GetParent()->NativeState_->Revision;
			if (S->Revision != Revision)
			{
				if (!Bound(C) || !Limits(C))
					return false;
				S->Proposed = std::clamp(S->Proposed, S->Minimum, S->Maximum);
				S->Revision = Revision;
			}
			return true;
		}

		static void Interval(TSplitter& C)
		{
			if (!Limits(C))
				throw std::logic_error("Splitter panes cannot satisfy their minima.");
			const auto S = C.Split_;
			auto& Edge = *S->Edge.Get();
			const bool V = Vertical(C.GetAlign());
			const auto EdgeBounds = *Edge.GetNativeBounds();
			S->Original = V ? EdgeBounds.Width : EdgeBounds.Height;
			S->Requested = S->Proposed = S->Original;
			const auto Geometry = std::get<TChildGeometry>(Edge.GetGeometry());
			S->OriginalExtent = *(V ? Geometry.Width : Geometry.Height);
			S->AppliedLive = false;
			S->DragStyle = C.GetResizeStyle();
		}

		static void PaintGhost(HWND W, HDC Dc, const RECT* Clip, TSplitterIndicator& S, TNativePaintLease Paint = {})
		{
			if (auto* C = S.Self.Get())
			{
				const auto Shared = S.shared_from_this();
				const auto Session = C->Session_;
				try
				{
					TDispatchScope Scope(C->GetContext());
					RECT R{};
					if (!Dc || !GetClientRect(W, &R))
						NativeError("Splitter ghost paint rectangle");
					if (S.Style == TResizeStyle::Pattern)
					{
						if (!S.PatternBrush)
						{
							constexpr WORD Bits[]{ 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa };
							const auto Bitmap = CreateBitmap(8, 8, 1, 1, Bits);
							if (!Bitmap)
								NativeError("Create splitter pattern");
							S.PatternBrush = CreatePatternBrush(Bitmap);
							DeleteObject(Bitmap);
							if (!S.PatternBrush)
								NativeError("Create splitter pattern brush");
						}
						TNativeDcState Colors(Dc, Paint);
						SetTextColor(Dc, ::Dcl::SystemColor(COLOR_WINDOWTEXT));
						SetBkColor(Dc, ::Dcl::SystemColor(COLOR_WINDOW));
						if (!FillRect(Dc, &R, S.PatternBrush))
							NativeError("Paint splitter pattern");
						return;
					}
					const auto View = TNativeThemeAccess::View(*C);
					if (!View)
						throw std::logic_error("The splitter theme presentation is unavailable.");
					TNativeColorDcState Colors(Dc, View->Text, View->Background, Paint);
					const auto Drawn = TCustomAccess::Background(*C, W, Dc, R, Clip ? *Clip : R, View, Paint);
					if (Drawn && (!Paint || (Paint->Current && IsWindowVisible(W))) && Shared->Self && Shared->Ghost == W &&
						!FrameRect(Dc, &R, ::Dcl::SystemColorBrush(COLOR_HIGHLIGHT)))
						NativeError("Splitter ghost frame");
				}
				catch (...)
				{
					Session->Report(std::current_exception());
				}
			}
		}

		static LRESULT CALLBACK GhostProcedure(HWND W, UINT M, WPARAM P, LPARAM L)
		{
			TModalPublicationCallback Publication(M);
			if (M == WM_NCCREATE)
				SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(L)->lpCreateParams));
			auto* S = reinterpret_cast<TSplitterIndicator*>(GetWindowLongPtrW(W, GWLP_USERDATA));
			if (M == WM_NCDESTROY)
			{
				if (S)
				{
					S->GhostPaintLifetime->Current = false;
					S->Ghost = nullptr;
				}
				SetWindowLongPtrW(W, GWLP_USERDATA, 0);
			}
			if (M == WM_NCHITTEST)
				return HTTRANSPARENT;
			if (M == WM_MOUSEACTIVATE)
				return MA_NOACTIVATE;
			if (M == WM_ERASEBKGND)
				return 1;
			if (M == WM_PRINTCLIENT && S)
			{
				if (!(L & PRF_CHECKVISIBLE) || IsWindowVisible(W))
					PaintGhost(W, reinterpret_cast<HDC>(P), nullptr, *S);
				return 0;
			}
			if (M == WM_PAINT && S)
			{
				++S->GhostPaints;
				const auto Lifetime = S->GhostPaintLifetime;
				TNativePaintScope Paint(W, Lifetime);
				if (!Lifetime->Current)
					return 0;
				PaintGhost(W, Paint.GetDc(), &Paint.GetClip(), *S, Lifetime);
				return 0;
			}
			return DefWindowProcW(W, M, P, L);
		}

		static void Feedback(TSplitter& C)
		{
			auto S = C.Split_;
			if (S->DragStyle != TResizeStyle::Line && S->DragStyle != TResizeStyle::Pattern)
				return;
			const auto B = *C.GetNativeBounds();
			const auto Align = C.GetAlign();
			const int Delta = (Align == TAlign::Left || Align == TAlign::Top) ? S->Proposed - S->Original : S->Original - S->Proposed;
			RECT R{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
			OffsetRect(&R, Vertical(Align) ? Delta : 0, Vertical(Align) ? 0 : Delta);
			ShowIndicator(S->Indicator, C, C.GetParent()->GetHandle(), R, S->DragStyle);
		}

		static void PaintStrip(HWND Parent, const RECT& Bounds)
		{
			if (!RedrawWindow(Parent, &Bounds, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN))
				NativeError("Paint exposed splitter strip");
		}

		static void ShowIndicator(std::shared_ptr<TSplitterIndicator>& Storage, TCustomControl& C, HWND Parent, RECT R, TResizeStyle Style)
		{
			if (!Storage)
				Storage = std::make_shared<TSplitterIndicator>(C);
			const auto S = Storage;
			S->Style = Style;
			const bool Visible = S->Ghost && (GetWindowLongPtrW(S->Ghost, GWL_STYLE) & WS_VISIBLE);
			const auto Previous = S->GhostBounds;
			if (Visible && EqualRect(&R, &Previous))
				return;
			if (!S->Ghost)
			{
				S->GhostPaintLifetime = std::make_shared<TNativePaintLifetime>();
				const auto& Class = C.Session_->AuxiliaryWindowClass(GhostProcedure, TWindowClassKind::Splitter);
				S->Ghost = CreateWindowExW(WS_EX_NOACTIVATE, Class.Name(), L"", WS_CHILD | WS_CLIPSIBLINGS, R.left, R.top, R.right - R.left,
					R.bottom - R.top, Parent, nullptr, Class.Module(), S.get());
				if (!S->Ghost)
					NativeError("Create splitter ghost");
			}
			S->GhostBounds = R;
			if (!SetWindowPos(S->Ghost, HWND_TOP, R.left, R.top, R.right - R.left, R.bottom - R.top, SWP_NOACTIVATE | SWP_SHOWWINDOW))
				NativeError("Position splitter ghost");
			if (Visible)
				PaintStrip(Parent, Previous);
			if (S->Ghost)
				UpdateWindow(S->Ghost);
		}

		static void HideIndicator(const std::shared_ptr<TSplitterIndicator>& Indicator)
		{
			if (Indicator && Indicator->Ghost && (GetWindowLongPtrW(Indicator->Ghost, GWL_STYLE) & WS_VISIBLE))
			{
				const auto Parent = ::GetParent(Indicator->Ghost);
				const auto Bounds = Indicator->GhostBounds;
				ShowWindow(Indicator->Ghost, SW_HIDE);
				PaintStrip(Parent, Bounds);
			}
		}

		static void Cancel(TSplitter& C)
		{
			auto S = C.Split_;
			S->Active = false;
			HideIndicator(S->Indicator);
			if (C.GetHandle() && GetCapture() == C.GetHandle() && !ReleaseCapture())
				NativeError("Release splitter capture");
			if (C.GetHandle())
				InvalidateRect(C.GetHandle(), nullptr, FALSE);
		}

		static bool Propose(TSplitter& C, int Pixels)
		{
			const auto S = C.Split_;
			S->Requested = Pixels;
			if (C.OnCanResize_.GetBindingKind() != TEventBindingKind::Empty)
			{
				const auto Dpi = *C.GetWindowDpi();
				const auto Logical = PixelsToLogical(TPixelSize{ Pixels, 0 }, Dpi).Width;
				int Extent = Logical;
				bool Allow = true;
				const auto Binding = S->BindingRevision;
				const auto Generation = C.NativeGeneration_;
				const auto Parent = C.GetParent();
				const auto Revision = Parent->NativeState_->Revision;
				const bool Dragging = S->Active;
				ApplicationCallback(
					[&]
					{
						C.OnCanResize_.Invoke(Extent, Allow);
					});
				if (!S->Self || S->BindingRevision != Binding || C.NativeGeneration_ != Generation || C.GetParent() != Parent ||
					Parent->NativeState_->Revision != Revision || S->Active != Dragging || !Bound(C) || !Allow)
					return false;
				if (Extent != Logical)
				{
					const int Maximum = PixelsToLogical(TPixelSize{ S->Maximum, 0 }, Dpi).Width;
					Pixels = LogicalToPixels(TLogicalSize{ std::clamp(Extent, 0, Maximum), 0 }, Dpi).Width;
				}
			}
			S->Proposed = std::clamp(Pixels, S->Minimum, S->Maximum);
			return true;
		}

		static void Apply(TSplitter& C, int Extent, bool Restore = false)
		{
			if (!Bound(C))
				return;
			const auto S = C.Split_;
			const auto Edge = S->Edge;
			const auto Binding = S->BindingRevision;
			const auto Parent = C.GetParent();
			const auto Generation = C.NativeGeneration_;
			const auto ActualExtent = [&]
			{
				const auto Bounds = *Edge.Get()->GetNativeBounds();
				return Vertical(C.GetAlign()) ? Bounds.Width : Bounds.Height;
			};
			const auto Current = [&]
			{
				return S->Self && Edge && Binding == S->BindingRevision && C.GetParent() == Parent && C.NativeGeneration_ == Generation && Bound(C);
			};
			const auto Divider = [&]
			{
				const auto Bounds = *C.GetNativeBounds();
				return RECT{ Bounds.Left, Bounds.Top, Bounds.Left + Bounds.Width, Bounds.Top + Bounds.Height };
			};
			const auto OldDivider = Divider();
			const int Before = ActualExtent();
			if (!Restore && Before == Extent)
			{
				if (!S->Active && S->DragStyle == TResizeStyle::Update)
					TLayoutAccess::PaintPending(Parent->GetHandle());
				return;
			}
			const int Logical = Restore ? S->OriginalExtent : PixelsToLogical(TPixelSize{ Extent, 0 }, *C.GetWindowDpi()).Width;
			if (S->Active)
				S->AppliedLive = true;
			{
				TLayoutAccess::TDragLayout Layout(*Parent);
				C.ApplyExtent(Logical);
			}
			if (!Current())
				return;
			if (S->Active)
				S->Revision = Parent->NativeState_->Revision;
			const int Applied = ActualExtent();
			if (S->Active)
			{
				// Both the divider and the newly exposed part of its neighbouring pane have their own windows.
				const auto NewDivider = Divider();
				RECT Damage{};
				UnionRect(&Damage, &OldDivider, &NewDivider);
				PaintStrip(Parent->GetHandle(), Damage);
			}
			else
				TLayoutAccess::PaintPending(Parent->GetHandle());
			// A pane's Paint handler can retire the splitter or change the layout again.
			if (Applied == Before || !Current() || ActualExtent() != Applied)
				return;
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					C.OnMoved_.Invoke();
				});
		}

		static void Finish(TSplitter& C, int Extent, bool Restore = false)
		{
			const auto S = C.Split_;
			const auto Binding = S->BindingRevision;
			Cancel(C);
			if (S->Self && S->BindingRevision == Binding)
				Apply(C, Extent, Restore);
		}
	};
}

TSplitter::TSplitter(TConstructionKey Key)
	: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
	, Split_(std::make_shared<Detail::TSplitterState>(*this))
	, OnCanResize_(*this)
	, OnMoved_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 5, 5 });
	Align = TAlign::Left;
	SetMinWidth(5);
	SetMinHeight(5);
}

TSplitter::~TSplitter() noexcept
{
	try
	{
		Detail::TSplitterAccess::Cancel(*this);
	}
	catch (...)
	{
		FatalNativeCleanup();
	}
}

void Detail::TSplitterAccess::ValidatePanes(TSplitter& Control, TComponentRef<TControl> Edge, TComponentRef<TControl> Client)
{
	auto* E = Edge.Get();
	auto* C = Client.Get();
	if ((Edge.GetIdentity() && !E) || (Client.GetIdentity() && !C) || (E && E == C) || E == &Control || C == &Control)
		throw std::invalid_argument("Splitter pane references must be live and distinct.");
	const auto Endpoint = [&](TControl* Pane, bool IsEdge)
	{
		if (!Pane)
			return;
		Control.CheckRelationship(*Pane);
		if (Pane->GetMode() != Control.GetMode())
			throw std::invalid_argument("Splitter pane modes must agree.");
		if (Control.GetParent() && Pane->GetParent() && Pane->GetParent() != Control.GetParent())
			throw std::invalid_argument("Splitter panes require the same visual parent.");
		if (Pane->GetAlign() != (IsEdge ? Control.GetAlign() : TAlign::Client))
			throw std::invalid_argument("Splitter pane alignment is incompatible.");
		if (IsEdge)
		{
			const auto& Extent = Pane->GetClassIdentity().GetTraits().Geometry;
			const auto Geometry = std::get<TChildGeometry>(Pane->GetGeometry());
			if (!Extent || !(Vertical(Control.GetAlign()) ? Geometry.Width : Geometry.Height))
				throw std::invalid_argument("Splitter edge extent must be persistently editable.");
		}
		if (Control.GetMode() == TCreationMode::Design)
		{
			const auto Root = ComponentCommandRoot(Control), Target = ComponentCommandRoot(*Pane);
			if (Root && Target && Root != Target)
				throw std::invalid_argument("Splitter panes require one Design document.");
		}
	};
	Endpoint(E, true);
	Endpoint(C, false);
	if (Control.GetHandle() && E && C && Control.GetParent() && E->GetParent() == Control.GetParent() && C->GetParent() == Control.GetParent() &&
		Control.GetVisible() && E->GetVisible() && C->GetVisible() && Control.GetParent()->GetLayoutStatus() == TLayoutStatus::Ready &&
		!Control.GetParent()->GetLayoutPending() && !Adjacent(Control, *E, *C))
		throw std::invalid_argument("Splitter panes must be adjacent to its two sides.");
	if (Control.Split_->BindingRevision == UINT64_MAX || Control.Widget_->Generation == UINT64_MAX)
		throw std::overflow_error("Splitter binding generation exhausted.");
}

void Detail::TSplitterAccess::PublishPanes(TSplitter& C, TComponentRef<TControl> Edge, TComponentRef<TControl> Client) noexcept
{
	C.Split_->Edge = Edge;
	C.Split_->Client = Client;
	++C.Split_->BindingRevision;
	++C.Widget_->Generation;
}

void Detail::TSplitterAccess::CompletePanes(TSplitter& C) noexcept
{
	TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
	const auto Session = C.Session_;
	const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
	const auto Retirement =
		TDeferredAccess::Capture(Root ? static_cast<TWinControl&>(*Root.Get()) : static_cast<TWinControl&>(C), TDeferredFailureSource::Layout);
	try
	{
		TWidgetAccess::Purge(C.Widget_, C.Handle_, C.Widget_->Generation);
		Cancel(C);
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		TDeferredAccess::Retire(Retirement);
		ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Layout);
	}
}

void TSplitter::SetPanes(TComponentRef<TControl> Edge, TComponentRef<TControl> Client)
{
	Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Layout);
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TSplitterAccess::ValidatePanes(*this, Edge, Client);
	Detail::TSplitterAccess::PublishPanes(*this, Edge, Client);
	Detail::TSplitterAccess::CompletePanes(*this);
}

#include "splitter_property_writes.inc"

void TSplitter::SetEdgePane(TComponentRef<TControl> Edge)
{
	SetPanes(Edge, GetClientPane());
}

void TSplitter::SetClientPane(TComponentRef<TControl> Client)
{
	SetPanes(GetEdgePane(), Client);
}

TComponentRef<TControl> TSplitter::GetEdgePane() const
{
	GetContext().CheckThread();
	return Split_->Edge;
}

TComponentRef<TControl> TSplitter::GetClientPane() const
{
	GetContext().CheckThread();
	return Split_->Client;
}

bool TSplitter::GetIsResizing() const
{
	GetContext().CheckThread();
	return Split_->Active;
}

std::optional<int> TSplitter::GetProposedExtent() const
{
	GetContext().CheckThread();
	return Split_->Active ? std::optional(PixelsToLogical(TPixelSize{ Split_->Proposed, 0 }, *GetWindowDpi()).Width) : std::nullopt;
}

void TSplitter::CancelResize()
{
	TDispatchScope Scope(GetContext());
	if (Split_->Active && Split_->AppliedLive)
		Detail::TSplitterAccess::Finish(*this, Split_->Original, true);
	else
		Detail::TSplitterAccess::Cancel(*this);
}

TResizeStyle TSplitter::GetResizeStyle() const
{
	GetContext().CheckThread();
	return ResizeStyle_;
}

void TSplitter::SetResizeStyle(TResizeStyle Value)
{
	CheckMutable();
	if (Value < TResizeStyle::None || Value > TResizeStyle::Pattern)
		throw std::invalid_argument("Invalid splitter resize style.");
	ResizeStyle_ = Value;
}

TEvent<>& TSplitter::GetOnMoved() noexcept
{
	return OnMoved_;
}

void TSplitter::BeginResize()
{
}

void TSplitter::ApplyExtent(int Value)
{
	auto Edge = Split_->Edge;
	auto Geometry = std::get<TChildGeometry>(Edge.Get()->GetGeometry());
	if (Detail::TSplitterAccess::Vertical(GetAlign()))
		Geometry.Width = Value;
	else
		Geometry.Height = Value;
	Edge.Get()->SetGeometry(Geometry);
}

void TSplitter::Paint(HDC Dc, const RECT&)
{
	if (GetFocus() == GetHandle())
	{
		RECT R{};
		if (!GetClientRect(GetHandle(), &R))
			NativeError("Splitter focus rectangle");
		DrawFocusRect(Dc, &R);
	}
}

std::optional<TThemeElement> TSplitter::GetThemeElement() const
{
	return TThemeElement{ L"REBAR", Detail::TSplitterAccess::Vertical(GetAlign()) ? RP_SPLITTERVERT : RP_SPLITTER };
}

int TSplitter::GetThemeState() const
{
	return GetIsResizing() ? SPLITS_PRESSED : GetFocus() == GetHandle() ? SPLITS_HOT : SPLITS_NORMAL;
}

bool TSplitter::Input(const TCustomInput& Input)
{
	if (GetMode() != TCreationMode::Runtime)
		return false;
	const TComponentRef<TSplitter> Self(*this);
	const auto S = Split_;
	if (Input.Kind == TCustomInputKind::KeyDown && Input.Key == VK_ESCAPE)
	{
		const bool Active = S->Active;
		CancelResize();
		return Active;
	}
	if (!GetEnabled() || !GetVisible() || !Detail::TSplitterAccess::Bound(*this))
		return false;
	const bool Vertical = Detail::TSplitterAccess::Vertical(GetAlign());
	if (Input.Kind == TCustomInputKind::KeyDown && !Input.Control && !Input.Alt &&
		(Input.Key == VK_HOME || Input.Key == VK_END ||
			(Vertical ? (Input.Key == VK_LEFT || Input.Key == VK_RIGHT) : (Input.Key == VK_UP || Input.Key == VK_DOWN))))
	{
		CancelResize();
		if (!Self)
			return true;
		const auto Binding = S->BindingRevision;
		BeginResize();
		if (!Self || Binding != S->BindingRevision || !Detail::TSplitterAccess::Bound(*this))
			return true;
		Detail::TSplitterAccess::Interval(*this);
		int Value = S->Original;
		if (Input.Key == VK_HOME)
			Value = S->Minimum;
		else if (Input.Key == VK_END)
			Value = S->Maximum;
		else
		{
			int Step = (Input.Key == VK_LEFT || Input.Key == VK_UP) ? -1 : 1;
			if (GetAlign() == TAlign::Right || GetAlign() == TAlign::Bottom)
				Step = -Step;
			const auto Dpi = *GetWindowDpi();
			const auto Logical = PixelsToLogical(TPixelSize{ Value, 0 }, Dpi).Width;
			const auto Next =
				Detail::TLayoutAccess::Checked(std::max<std::int64_t>(0, static_cast<std::int64_t>(Logical) + Step * (Input.Shift ? 10 : 1)));
			Value = LogicalToPixels(TLogicalSize{ Next, 0 }, Dpi).Width;
			Value = std::clamp(Value, S->Minimum, S->Maximum);
		}
		if (Detail::TSplitterAccess::Propose(*this, Value))
			Detail::TSplitterAccess::Finish(*this, S->Proposed);
		return true;
	}
	if (Input.Kind == TCustomInputKind::PointerDown && Input.Button == TPointerButton::Left)
	{
		CancelResize();
		if (!Self)
			return true;
		const auto Binding = S->BindingRevision;
		BeginResize();
		if (!Self || Binding != S->BindingRevision || !Detail::TSplitterAccess::Bound(*this))
			return true;
		Detail::TSplitterAccess::Interval(*this);
		S->Parent = TComponentRef<TWinControl>(*GetParent());
		S->Revision = GetParent()->NativeState_->Revision;
		S->Start = { Input.ClientPosition.X, Input.ClientPosition.Y };
		MapWindowPoints(GetHandle(), GetParent()->GetHandle(), &S->Start, 1);
		S->Active = true;
		try
		{
			Detail::TFormAccess::Focus(*this, GetHandle());
			if (!Self)
				return true;
			Detail::CaptureGesture(GetHandle());
			if (GetCapture() != GetHandle())
				throw std::runtime_error("Splitter capture unavailable.");
			Invalidate();
			Detail::TSplitterAccess::Feedback(*this);
		}
		catch (...)
		{
			if (Self)
				CancelResize();
			throw;
		}
		return true;
	}
	if (S->Active)
	{
		if (!Detail::TSplitterAccess::TrackingCurrent(*this))
		{
			CancelResize();
			return true;
		}
		if (Input.Kind == TCustomInputKind::PointerMove || Input.Kind == TCustomInputKind::PointerUp)
		{
			POINT P{ Input.ClientPosition.X, Input.ClientPosition.Y };
			MapWindowPoints(GetHandle(), GetParent()->GetHandle(), &P, 1);
			std::int64_t Delta = Vertical ? P.x - S->Start.x : P.y - S->Start.y;
			if (GetAlign() == TAlign::Right || GetAlign() == TAlign::Bottom)
				Delta = -Delta;
			const int Request = static_cast<int>(std::clamp(
				static_cast<std::int64_t>(S->Original) + Delta, static_cast<std::int64_t>(S->Minimum), static_cast<std::int64_t>(S->Maximum)));
			if (Input.Kind == TCustomInputKind::PointerUp)
			{
				// Only a new release position needs another decision. A veto retains the last accepted extent.
				if (Request != S->Requested)
					Detail::TSplitterAccess::Propose(*this, Request);
				if (Self && S->Active)
				{
					if (!Detail::TSplitterAccess::TrackingCurrent(*this))
						CancelResize();
					else
						Detail::TSplitterAccess::Finish(*this, S->Proposed);
				}
				return true;
			}
			if (!Detail::TSplitterAccess::Propose(*this, Request))
				return true;
			if (S->DragStyle == TResizeStyle::Update)
				Detail::TSplitterAccess::Apply(*this, S->Proposed);
			else
				Detail::TSplitterAccess::Feedback(*this);
			return true;
		}
	}
	return false;
}

namespace Detail
{
	template<bool Edge>
	TPropertyDescriptor SplitterPaneProperty()
	{
		return TPropertyDescriptor(
			Edge ? "EdgePane" : "ClientPane", TValueKind::ComponentReference,
			[](const TComponent& C) -> TPropertyValue
			{
				const auto& Split = DescriptorReceiver<TSplitter>(C);
				return TComponentRef<TComponent>(Edge ? Split.GetEdgePane() : Split.GetClientPane());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				auto& Split = DescriptorReceiver<TSplitter>(C);
				const auto Value = StoredReferenceValue<TControl>(V);
				if constexpr (Edge)
					Split.SetEdgePane(Value);
				else
					Split.SetClientPane(Value);
			},
			&TControl::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TSplitter>(C);
			},
			Edge ? L"Sibling edge pane; empty is incomplete configuration." : L"Sibling Client pane; empty is incomplete configuration.", {},
			TReferenceLoadPhase::References, nullptr, TSplitterAccess::PreparePane<Edge>)
			.WithCategory(TPropertyCategory::Layout);
	}

	void ValidateSplitterGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto Edge = N.GetReference("EdgePane", "SplitterGraph"), Client = N.GetReference("ClientPane", "SplitterGraph");
		const auto Align = std::get<std::int64_t>(N.GetValue("Align", "SplitterGraph"));
		const auto Check = [&](std::optional<std::string_view> Ref, bool IsEdge)
		{
			if (!Ref)
				return;
			const auto Field = IsEdge ? "EdgePane" : "ClientPane";
			const auto& Pane = G.Find(*Ref);
			if (Pane.Id == N.Id || (Edge && Client && Edge == Client))
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, Field, "Splitter pane identities must be distinct.");
			const bool Boundary = !G.Root && !N.Parent && !Pane.Parent;
			if (!Boundary && (!N.Parent || Pane.Parent != N.Parent))
				throw TComponentGraphError(
					TComponentGraphErrorKind::Reference, N.Id, Field, "Splitter panes require the same nonempty visual parent.");
			G.CheckRule(
				[&]
				{
					if (G.Root && MenuGraphForm(N, G) != MenuGraphForm(Pane, G))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, N.Id, Field, "Splitter panes require the same document form.");
				});
			const auto Required = IsEdge ? Align : static_cast<std::int64_t>(TAlign::Client);
			if (!Pane.RequireClass("SplitterGraph").FindProperty("Align") ||
				std::get<std::int64_t>(Pane.GetValue("Align", "SplitterGraph")) != Required)
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, Field, "Splitter pane alignment is incompatible.");
			if (IsEdge)
			{
				const auto* Extent = Pane.RequireClass("SplitterGraph").FindProperty("Geometry");
				const auto& Geometry = std::get<TControlGeometry>(Pane.GetValue("Geometry", "SplitterGraph"));
				const auto* Child = std::get_if<TChildGeometry>(&Geometry);
				const bool Horizontal = Align == static_cast<std::int64_t>(TAlign::Left) || Align == static_cast<std::int64_t>(TAlign::Right);
				if (!Extent || Extent->GetRole() != TPropertyRole::PersistentValue || !Child || !(Horizontal ? Child->Width : Child->Height))
					throw TComponentGraphError(
						TComponentGraphErrorKind::Reference, N.Id, Field, "Splitter edge extent must be persistently editable.");
			}
		};
		G.CheckRule(
			[&]
			{
				Check(Edge, true);
			});
		G.CheckRule(
			[&]
			{
				Check(Client, false);
			});
		if (!Edge || !Client || !N.Parent || !std::get<bool>(N.GetValue("Visible", "SplitterGraph")) ||
			!std::get<bool>(G.Find(*Edge).GetValue("Visible", "SplitterGraph")) ||
			!std::get<bool>(G.Find(*Client).GetValue("Visible", "SplitterGraph")))
			return;
		std::vector<const TComponentGraphNode*> Ordered;
		for (const auto Id : G.Find(*N.Parent).VisualChildren)
		{
			const auto& Child = G.Find(Id);
			if (!Child.IsClassAvailable())
			{
				G.Defer(Child, "SplitterOrder");
				continue;
			}
			if (Child.RequireClass("SplitterGraph").FindProperty("Align") && std::get<bool>(Child.GetValue("Visible", "SplitterGraph")) &&
				std::get<std::int64_t>(Child.GetValue("Align", "SplitterGraph")) == Align)
				Ordered.push_back(&Child);
		}
		std::stable_sort(Ordered.begin(), Ordered.end(),
			[](const auto* A, const auto* B)
			{
				return std::get<std::int64_t>(A->GetValue("LayoutOrder", "SplitterGraph")) <
					std::get<std::int64_t>(B->GetValue("LayoutOrder", "SplitterGraph"));
			});
		if (Ordered.size() < 2 || Ordered.back()->Id != N.Id || Ordered[Ordered.size() - 2]->Id != *Edge)
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, "EdgePane", "Edge must precede the last participating splitter on its edge.");
	}
}

const Dcl::TClassIdentity& TSplitter::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TSplitter", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 30, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 5, 5 };
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TSplitter::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array<TPropertyChoice, 4> Styles{ { { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Line" },
			{ std::int64_t{ 2 }, L"Update" }, { std::int64_t{ 3 }, L"Pattern" } } };
		const std::array Own{ Detail::SplitterPaneProperty<true>(), Detail::SplitterPaneProperty<false>(),
			TPropertyDescriptor(
				"ResizeStyle", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TSplitter>(C).GetResizeStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TSplitter>(C).SetResizeStyle(static_cast<TResizeStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto Value = std::get<std::int64_t>(V);
					if (Value < 0 || Value > 3)
						throw std::invalid_argument("Invalid splitter resize style.");
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TSplitter>(C);
				},
				L"Feedback shown while dragging the splitter. Update resizes the panes as you drag.", Styles, TReferenceLoadPhase::References,
				nullptr,
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Splitter = Detail::DescriptorReceiver<TSplitter>(C);
					return std::make_unique<Detail::TPreparedStoredField<TResizeStyle>>(
						Splitter, Splitter.ResizeStyle_, static_cast<TResizeStyle>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::Layout) };
		const auto Properties = Detail::WithLayoutProperties<30>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<30>(
			std::array{ TPropertyAssignment{ "TabStop", true }, TPropertyAssignment{ "ResizeStyle", static_cast<std::int64_t>(TResizeStyle::Line) },
				TPropertyAssignment{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 5, 5 } } },
				TPropertyAssignment{ "EdgePane", TComponentRef<TComponent>{} }, TPropertyAssignment{ "ClientPane", TComponentRef<TComponent>{} } },
			TAlign::Left, 5, 5);
		const std::array Events{ MakeEvent<TSplitter, &TSplitter::GetOnCanResize>(
									 "OnCanResize", L"Adjust the proposed logical edge size or set Allow to false to reject the move.")
									 .WithCategory(TPropertyCategory::Layout),
			MakeEvent<TSplitter, &TSplitter::GetOnMoved>(
				"OnMoved", L"Occurs after the splitter changes the pane size, including live resizing and restoration on cancel.")
				.WithCategory(TPropertyCategory::Layout) };
		const std::array<std::string_view, 1> Withheld{ "Caption" };

		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), {},
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, Detail::ValidateSplitterGraph, Withheld, Detail::SplitterLayout);
	}();
	return Type;
}

const wchar_t* TSplitter::NativeCreationText() const
{
	return L"";
}

void TSplitter::ApplyCaption(const std::wstring&)
{
}

const TClassIdentity& TSplitter::GetClassIdentity() const
{
	return StaticIdentity();
}

std::weak_ptr<const void> Detail::TLayoutTestAccess::SplitterStorage(const TSplitter& C)
{
	C.GetContext().CheckThread();
	return C.Split_;
}

Detail::TLayoutObservation Detail::TLayoutTestAccess::Observe(const TWinControl& C)
{
	C.GetContext().CheckThread();
	TLayoutObservation R{ C.NativeState_->Revision, nullptr, {}, 0, 0 };
	if (C.Custom_)
	{
		R.ThemePaints = C.Custom_->ThemePaints;
		R.SystemPaints = C.Custom_->SystemPaints;
	}

	return R;
}

Detail::TLayoutObservation Detail::TLayoutTestAccess::Observe(const TSplitter& C)
{
	auto R = Observe(static_cast<const TWinControl&>(C));
	if (const auto& Indicator = C.Split_->Indicator)
	{
		R.Ghost = Indicator->Ghost;
		R.GhostBounds = Indicator->GhostBounds;
		R.GhostPaints = Indicator->GhostPaints;
	}
	return R;
}

UINT TSplitter::GetDialogCode() const
{
	return DLGC_WANTARROWS | (GetIsResizing() ? DLGC_WANTALLKEYS : 0);
}

HCURSOR TSplitter::GetClientCursor() const
{
	const auto GripCursor = LoadCursorW(nullptr, (GetAlign() == TAlign::Left || GetAlign() == TAlign::Right) ? IDC_SIZEWE : IDC_SIZENS);
	if (!GripCursor)
		NativeError("Load splitter cursor");
	return GripCursor;
}

void TSplitter::CancelInteraction()
{
	CancelResize();
}

void TSplitter::ReleaseInteraction()
{
	Detail::TSplitterAccess::Cancel(*this);
}

void TSplitter::ValidateAlign(TAlign Value) const
{
	if (Value == TAlign::None || Value == TAlign::Client)
		throw std::invalid_argument("Splitter alignment requires an edge.");
}
