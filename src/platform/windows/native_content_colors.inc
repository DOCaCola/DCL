std::optional<int> TPanel::GetResizeEdgeWidth() const
{
	if (FullRepaint_ || (ShowCaption_ && !GetCaption().empty()))
		return {};
	return TPanel::ContentInsets().left;
}

namespace Detail
{
	TContentColorMetadata ParentBackgroundMetadata(std::optional<TContentColorDefaults> Profile)
	{
		auto Colors = MakeContentColorMetadata(Profile);
		for (auto& Default : Colors.Defaults)
		{
			if (Default.Name == "BackgroundColor")
				Default.Value = TColorValue{ TParentColor{} };
		}
		return Colors;
	}

	TNativeColorConsumer::TNativeColorConsumer(TWinControl& C)
		: Session(C.Session_)
		, Entry(C.NativeContent_ ? C.NativeContent_->Current : nullptr)
		, Previous(Session->ColorConsumers)
	{
		Session->ColorConsumers = this;
	}

	TNativeColorConsumer::~TNativeColorConsumer() noexcept
	{
		Session->ColorConsumers = Previous;
	}

	bool TNativeContentAccess::MessageCurrent(const TWinControl& C, HWND Window, const TNativeColorConsumer& Frame)
	{
		return Frame.Message && Frame.Entry && Frame.Entry->Control.Get() == &C && Frame.Entry->Window == Window &&
			Frame.Entry->NativeGeneration == C.NativeGeneration_ && C.Handle_ == Window && C.NativeContent_ == Frame.Message->State;
	}

	LRESULT TNativeContentAccess::SendColor(TWinControl& C, const TNativeContentColors& View, UINT Message, COLORREF Color)
	{
		for (auto* Frame = C.Session_->ColorConsumers; Frame; Frame = Frame->Previous)
			if (MessageCurrent(C, View.Window, *Frame) && !Frame->Message->Forwarded && Frame->Message->Message == Message)
				return 0;
		TNativeColorConsumer Frame(C);
		Frame.Message = TNativeColorMessage{ C.NativeContent_, Message, 0, Color };
		return CallbackSendMessage(View.Window, Message, 0, static_cast<LPARAM>(Color));
	}

	TNativeColorConsumer* TNativeContentAccess::ObserveColor(TWinControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L)
	{
		for (auto* Frame = C.Session_->ColorConsumers; Frame; Frame = Frame->Previous)
			if (MessageCurrent(C, Window, *Frame))
			{
				auto& Token = *Frame->Message;
				if (!Token.Consumed && Token.Message == Message && Token.Selector == W && Token.Requested == static_cast<COLORREF>(L))
				{
					Token.Consumed = true;
					return Frame;
				}
			}
		return nullptr;
	}

	LRESULT TNativeContentAccess::ColorDefault(
		TWinControl& C, HWND Window, UINT Message, WPARAM W, LPARAM L, bool Subclass, TNativeColorConsumer& Frame)
	{
		auto& Token = *Frame.Message;
		if (MessageCurrent(C, Window, Frame) && Token.Consumed && !Token.Forwarded && Token.Message == Message && Token.Selector == W &&
			Token.Requested == static_cast<COLORREF>(L))
		{
			Token.Forwarded = true;
			const auto View = C.NativeContent_->Current;
			const bool Text = Message == TVM_SETTEXTCOLOR || Message == LVM_SETTEXTCOLOR;
			L = static_cast<LPARAM>((Text ? View->Text : View->Background)->GetProjection().Color);
		}
		return C.DefaultWindowMessage(Window, Message, W, L, Subclass);
	}

	std::optional<TContentColorDefaults> TNativeContentAccess::Profile(const TControl& C, TNativePresentationMode Mode)
	{
		if (const auto* Window = TControlAccess::Window(C); Window && TControlAccess::IsCellEditor(*Window))
			return TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		const TComponentRef<TControl> Self(const_cast<TControl&>(C));
		const bool Complete = C.IsConstructionComplete();
		auto Result = ApplicationCallback(
			[&]
			{
				return C.GetContentColorDefaults();
			});
		if (!NativePresentationCurrent(!Complete || static_cast<bool>(Self), Mode, "The content-color capability source was disposed."))
			return {};
		if (Result)
		{
			(void)NativeSystemColorIndex(Result->Background);
			(void)NativeSystemColorIndex(Result->Text);
		}
		return Result;
	}

	TColorValue TNativeContentAccess::Requested(const TControl& C, bool Text)
	{
		const auto Defaults = Profile(C, TNativePresentationMode::Strict);
		if (!Defaults)
			throw std::logic_error("This control does not publish content colors.");
		return RequestedValue(C, Text, *Defaults);
	}

	TColorValue TNativeContentAccess::RequestedValue(const TControl& C, bool Text, const TContentColorDefaults& Defaults)
	{
		if (C.ContentColors_)
			return Text ? C.ContentColors_->Text : C.ContentColors_->Background;
		return Text ? Defaults.Text : Defaults.Background;
	}

	void TNativeContentAccess::Source(const TControl& C, TPreparedNativeContent& Plan)
	{
		const auto [At, Added] = Plan.SourceIndex.try_emplace(C.GetIdentity(), Plan.Sources.size());
		const auto Index = At->second;
		if (Added)
			Plan.Sources.push_back({ TComponentRef<TControl>(const_cast<TControl&>(C)), C.ColorRevision_, C.ParentRevision_ });
		if (Plan.CollectingSources &&
			std::find(Plan.CollectingSources->begin(), Plan.CollectingSources->end(), Index) == Plan.CollectingSources->end())
			Plan.CollectingSources->push_back(Index);
	}

	TColorValue TNativeContentAccess::Resolve(const TControl& C, bool Text, TPreparedNativeContent* Plan)
	{
		const auto Defaults = Profile(C, TNativePresentationMode::Strict);
		if (!Defaults)
			throw std::logic_error("This control does not publish content colors.");
		return ResolveKnown(C, Text, *Defaults, Plan);
	}

	TColorValue TNativeContentAccess::ResolveKnown(const TControl& C, bool Text, const TContentColorDefaults& Defaults, TPreparedNativeContent* Plan)
	{
		const TColorValue Default = Text ? Defaults.Text : Defaults.Background;
		for (auto* Current = &C; Current;)
		{
			if (Plan)
				Source(*Current, *Plan);
			const auto ProfileValue = Profile(*Current, Plan ? Plan->Mode : TNativePresentationMode::Strict);
			if (!ProfileValue)
				return Default;
			const auto Value = Plan && Current == Plan->Target.Get() && Plan->Proposed ? (Text ? Plan->Proposed->Text : Plan->Proposed->Background)
																					   : RequestedValue(*Current, Text, *ProfileValue);
			if (!std::holds_alternative<TParentColor>(Value))
				return Value;
			Current = Plan && Current == Plan->Reparent.Get() ? Plan->Parent.Get() : Current->Parent_;
		}
		return Default;
	}

	std::shared_ptr<TNativeContentColors> TNativeContentAccess::PrepareColor(TWinControl& C, TPreparedNativeContent& Plan)
	{
		const auto Defaults = Profile(C, Plan.Mode);
		if (!Defaults)
			return {};
		Source(C, Plan);
		auto View = std::make_shared<TNativeContentColors>();
		View->Defaults = *Defaults;
		View->ResolvedBackground = ResolveKnown(C, false, *Defaults, &Plan);
		View->ResolvedText = ResolveKnown(C, true, *Defaults, &Plan);
		const bool DarkView = DarkModeEnabled() && !C.Session_->Colors.GetEnvironment().HighContrast &&
			(C.Kind_ == TWinControl::TNativeKind::ListView || C.Kind_ == TWinControl::TNativeKind::TreeView || TControlAccess::IsCellEditor(C));
		const auto ViewColor = [DarkView](const TColorValue& Value, TSystemColor Role, COLORREF Ink) -> TColorValue
		{
			if (DarkView && Value == TColorValue{ Role })
				return TRgbColor{ GetRValue(Ink), GetGValue(Ink), GetBValue(Ink) };
			return Value;
		};
		View->Background =
			C.Session_->Colors.Prepare(ViewColor(View->ResolvedBackground, TSystemColor::Window, DarkViewBackground), Defaults->Background);
		View->Text = C.Session_->Colors.Prepare(ViewColor(View->ResolvedText, TSystemColor::WindowText, DarkViewText), Defaults->Text);
		View->DisabledText = C.Session_->Colors.Prepare(TSystemColor::GrayText, TSystemColor::GrayText);
		View->Control = TComponentRef<TWinControl>(C);
		View->Window = C.Handle_;
		View->NativeGeneration = C.NativeGeneration_;
		View->Epoch = C.Session_->Colors.GetEpoch();
		if (!C.NativeContent_)
			C.NativeContent_ = std::make_shared<TNativeContentState>();
		return View;
	}

	std::shared_ptr<TNativeContentColors> TNativeContentAccess::Candidate(const TPreparedNativeContent* Plan, const TWinControl& C)
	{
		if (!Plan)
			return {};
		const auto At = Plan->EntryIndex.find(C.GetIdentity());
		return At == Plan->EntryIndex.end() ? nullptr : Plan->Entries[At->second].Next;
	}

	std::shared_ptr<const TNativeContentColors> TNativeContentAccess::View(const TWinControl& C)
	{
		return C.NativeContent_ ? C.NativeContent_->Current : nullptr;
	}

	unsigned TNativeContentAccess::ConsumerCount(const TWinControl& C)
	{
		unsigned Count = 0;
		for (auto* Frame = C.Session_->ColorConsumers; Frame; Frame = Frame->Previous)
			++Count;
		return Count;
	}

	bool TNativeContentAccess::SourceCurrent(const TPreparedNativeContent& Plan, const TPreparedNativeContent::TSource& S)
	{
		const auto* C = S.Control.Get();
		return C && C->ColorRevision_ == S.ColorRevision + (Plan.Published && C == Plan.Target.Get() ? 1 : 0) &&
			C->ParentRevision_ == S.ParentRevision + (Plan.ParentPublished && C == Plan.Reparent.Get() ? 1 : 0);
	}

	void TNativeContentAccess::SourcesCurrent(const TPreparedNativeContent& Plan)
	{
		for (const auto& S : Plan.Sources)
			if (!SourceCurrent(Plan, S))
				throw std::logic_error("The prepared content-color source changed.");
		if (Plan.ParentPublished && (!Plan.Reparent || Plan.Reparent.Get()->Parent_ != Plan.Parent.Get()))
			throw std::logic_error("The prepared content-color parent changed.");
	}

	bool TNativeContentAccess::EntryCurrent(const TPreparedNativeContent& Plan, const TPreparedNativeContent::TEntry& E)
	{
		const auto* C = E.Control.Get();
		if (!C || !E.Next || C->Handle_ != E.Window || C->NativeGeneration_ != E.NativeGeneration || C->NativeContent_ != E.State ||
			E.State->Current != (E.Published ? E.Next : E.Previous) || C->Session_->Colors.GetEpoch() != E.Next->Epoch)
			return false;
		return std::all_of(E.Sources.begin(), E.Sources.end(),
			[&](auto I)
			{
				return SourceCurrent(Plan, Plan.Sources[I]);
			});
	}

	void TNativeContentAccess::Require(const std::shared_ptr<TPreparedNativeContent>& Plan)
	{
		if (!Plan)
			return;
		SourcesCurrent(*Plan);
		for (const auto& E : Plan->Entries)
		{
			auto* C = E.Control.Get();
			if (!C || C->Handle_ != E.Window || C->NativeGeneration_ != E.NativeGeneration || C->NativeContent_->Current != E.Previous ||
				C->Session_->Colors.GetEpoch() != E.Next->Epoch)
				throw std::logic_error("The prepared native content colors were superseded.");
		}
		TNativeThemeAccess::Require(Plan->Themes);
	}

	void TNativeContentAccess::ReserveConsumers(TNativeSession& Session, std::size_t Count)
	{
		for (auto* Frame = Session.ColorConsumers; Frame; Frame = Frame->Previous)
			ReserveAppendCapacity(Frame->Published, Count);
	}

	void TNativeContentAccess::Publish(const std::shared_ptr<TPreparedNativeContent>& Plan) noexcept
	{
		if (!Plan)
			return;
		for (auto& E : Plan->Entries)
		{
			if (Plan->Mode == TNativePresentationMode::Live && !EntryCurrent(*Plan, E))
			{
				E.Superseded = true;
				continue;
			}
			auto& C = *E.Control.Get();
			C.NativeContent_->Current = E.Next;
			E.Published = true;
			for (auto* Frame = C.Session_->ColorConsumers; Frame; Frame = Frame->Previous)
				Frame->Published.push_back(E.Next);
		}
		TNativeThemeAccess::Publish(Plan->Themes);
	}

	bool TNativeContentAccess::Current(const TWinControl& C, const std::shared_ptr<TNativeContentColors>& View)
	{
		return View && View->Control && View->Control.Get() == &C && C.NativeContent_ && C.NativeContent_->Current == View &&
			C.Handle_ == View->Window && C.NativeGeneration_ == View->NativeGeneration;
	}

	bool TNativeContentAccess::Current(const TWinControl& C, const TNativeContentColors& View)
	{
		return C.NativeContent_ && C.NativeContent_->Current.get() == &View && C.Handle_ == View.Window &&
			C.NativeGeneration_ == View.NativeGeneration;
	}

	TNativePresentationMode TNativeContentAccess::DeliveryMode(const TWinControl& C, const TNativeContentColors& View)
	{
		auto Mode = TNativePresentationMode::Strict;
		for (auto* Frame = C.Session_->ColorConsumers; Frame; Frame = Frame->Previous)
			if (Frame->Delivery && Frame->Entry.get() == &View)
			{
				Mode = TNativePresentationMode::Live;
				break;
			}
		return Mode;
	}

	bool TNativeContentAccess::DeliveryCurrent(bool Current, TNativePresentationMode Mode, const char* Message)
	{
		TCallbackFailureScope::Check();
		return NativePresentationCurrent(Current, Mode, Message);
	}

	bool TNativeContentAccess::Complete(const std::shared_ptr<TPreparedNativeContent>& Plan)
	{
		if (!Plan)
			return true;
		bool Completed = true;
		for (auto& E : Plan->Entries)
		{
			if (Plan->Mode == TNativePresentationMode::Live && (E.Superseded || !EntryCurrent(*Plan, E)))
			{
				E.Superseded = true;
				Completed = false;
				continue;
			}
			auto* C = E.Control.Get();
			if (!C || !Current(*C, E.Next))
				throw std::logic_error("The native content-color completion was superseded.");
			std::optional<TNativeColorConsumer> Delivery;
			if (Plan->Mode == TNativePresentationMode::Live)
			{
				Delivery.emplace(*C);
				Delivery->Delivery = true;
			}
			C->ApplyNativeContentColors(*E.Next);
			if (Plan->Mode == TNativePresentationMode::Strict)
			{
				SourcesCurrent(*Plan);
				if (!E.Control || !Current(*E.Control.Get(), E.Next))
					throw std::logic_error("Native content-color delivery was superseded.");
			}
			else if (!EntryCurrent(*Plan, E))
			{
				E.Superseded = true;
				Completed = false;
				continue;
			}
			if (!RedrawWindow(E.Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN))
				NativeError("Content-color invalidation");
		}
		return TNativeThemeAccess::Complete(Plan->Themes) && Completed;
	}

	void TNativeContentAccess::Add(TControl& C, TPreparedNativeContent& Plan)
	{
		std::vector<std::size_t> Dependencies;
		auto* Previous = Plan.CollectingSources;

		struct TCollect
		{
			TPreparedNativeContent& Plan;
			std::vector<std::size_t>* Previous;

			~TCollect()
			{
				Plan.CollectingSources = Previous;
			}
		} Collection{ Plan, Previous };

		Plan.CollectingSources = &Dependencies;
		Source(C, Plan);
		if (auto* W = C.WindowControl())
		{
			const TComponentRef<TWinControl> Self(*W);
			const auto Window = W->Handle_;
			const auto Generation = W->NativeGeneration_;
			const auto State = W->NativeContent_;
			const auto PreviousView = State ? State->Current : nullptr;
			if (auto View = PrepareColor(*W, Plan))
			{
				Plan.EntryIndex.emplace(Self.GetIdentity(), Plan.Entries.size());
				Plan.Entries.push_back(
					{ Self, PreviousView, std::move(View), State ? State : W->NativeContent_, Window, Generation, std::move(Dependencies) });
			}
		}
	}

	std::shared_ptr<TPreparedNativeContent> TNativeContentAccess::PrepareViews(
		std::span<const TComponentRef<TWinControl>> Controls, TDpi Dpi, TForm& Root, const std::shared_ptr<TPreparedNativeFontViews>& Fonts)
	{
		auto Plan = std::make_shared<TPreparedNativeContent>(TNativePresentationMode::Strict);
		Plan->Epoch = Root.Session_->Colors.GetEpoch();
		for (const auto& Ref : Controls)
		{
			auto* C = Ref.Get();
			if (!C)
				throw std::logic_error("The Design content-color source was disposed.");
			Add(*C, *Plan);
		}
		Plan->Themes = TNativeThemeAccess::PrepareViews(Controls, Dpi, Root, Fonts, Plan.get());
		ReserveConsumers(*Root.Session_, Plan->Entries.size());
		Require(Plan);
		return Plan;
	}

	std::shared_ptr<TPreparedNativeContent> TNativeContentAccess::PrepareRefresh(
		std::span<const TComponentRef<TWinControl>> Controls, TDpi Dpi, TForm& Root, TNativePresentationMode Mode)
	{
		auto Plan = std::make_shared<TPreparedNativeContent>(Mode);
		Plan->Epoch = Root.Session_->Colors.GetEpoch();
		for (const auto& Ref : Controls)
		{
			auto* C = Ref.Get();
			if (!NativePresentationCurrent(C != nullptr, Mode, "The native content-color source was disposed."))
				continue;
			Add(*C, *Plan);
		}
		Plan->Themes = TNativeThemeAccess::PrepareRefresh(Controls, Dpi, Root, Mode, Plan.get());
		ReserveConsumers(*Root.Session_, Plan->Entries.size());
		if (Mode == TNativePresentationMode::Strict)
			Require(Plan);
		return Plan;
	}

	void TNativeContentAccess::Preparing(TWinControl& C)
	{
		if (C.Design_ && C.Design_->Building)
			return;
		if (!Profile(C, TNativePresentationMode::Strict))
			return;
		if (!C.NativeContent_)
			C.NativeContent_ = std::make_shared<TNativeContentState>();
		if (auto Carried = std::exchange(C.NativeContent_->Carried, {}))
		{
			if (Carried->Defaults != Profile(C, TNativePresentationMode::Strict) || Carried->ResolvedBackground != Resolve(C, false) ||
				Carried->ResolvedText != Resolve(C, true) || Carried->Epoch != C.Session_->Colors.GetEpoch())
				throw std::logic_error("The prepared reparent colors changed before native creation.");
			C.NativeContent_->Pending = std::move(Carried);
		}
		else
		{
			TPreparedNativeContent Plan(TNativePresentationMode::Strict);
			C.NativeContent_->Pending = PrepareColor(C, Plan);
			SourcesCurrent(Plan);
		}
	}

	void TNativeContentAccess::Created(TWinControl& C)
	{
		if (!Profile(C, TNativePresentationMode::Strict))
			return;
		std::shared_ptr<TNativeContentColors> View;
		if (C.Design_ && C.Design_->Building)
			View = Candidate(C.Design_->PreparedContent.get(), C);
		else if (C.NativeContent_)
			View = C.NativeContent_->Pending;
		if (!View || View->Defaults != Profile(C, TNativePresentationMode::Strict) || View->Epoch != C.Session_->Colors.GetEpoch() ||
			View->ResolvedBackground != Resolve(C, false) || View->ResolvedText != Resolve(C, true))
			throw std::logic_error("The prepared content colors differ from the native creation source.");
		View->Window = C.Handle_;
		View->NativeGeneration = C.NativeGeneration_;
		C.NativeContent_->Current = View;
		C.NativeContent_->Pending.reset();
		C.ApplyNativeContentColors(*View);
	}

	void TNativeContentAccess::Retire(TWinControl& C) noexcept
	{
		if (C.NativeContent_)
		{
			C.NativeContent_->Current.reset();
			C.NativeContent_->Pending.reset();
			C.NativeContent_->Carried.reset();
		}
	}

	bool TNativeContentAccess::ControlColor(TWinControl& Parent, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (Message != WM_CTLCOLORSTATIC && Message != WM_CTLCOLORBTN && Message != WM_CTLCOLOREDIT && Message != WM_CTLCOLORLISTBOX)
			return false;
		const auto Window = reinterpret_cast<HWND>(L);
		auto* C = Parent.NotificationSource(Window);
		// Compound editors own a native EDIT, not another DCL control.
		if (!C && Message == WM_CTLCOLOREDIT && TControlAccess::IsCellEditor(Parent) && IsChild(Parent.GetHandle(), Window))
			C = &Parent;
		if (!C)
			for (const auto& Weak : Parent.Session_->Widgets)
				if (auto State = Weak.lock())
					if (Window == State->Editor || Window == State->Popup)
						if (auto* Owner = State->Self.Get(); Owner && Owner->NativeContent_ && Owner->Handle_ && Owner->Session_ == Parent.Session_)
						{
							C = Owner;
							break;
						}
		if (!C || !C->NativeContent_)
			return false;
		const auto View = C->NativeContent_->Current;
		if (!Current(*C, View))
			return false;
		const auto Dc = reinterpret_cast<HDC>(W);
		const auto Text = C->GetEnabled() && IsWindowEnabled(Window) ? View->Text : View->DisabledText;
		const auto Ink = DarkModeEnabled() && C->Kind_ == TWinControl::TNativeKind::LinkLabel && Text == View->Text &&
				View->ResolvedText == TColorValue{ TSystemColor::ControlText }
			? SystemColor(COLOR_HOTLIGHT)
			: Text->GetProjection().Color;
		if (::SetTextColor(Dc, Ink) == CLR_INVALID)
			NativeError("Native content text color");
		// An animation fills its own frame buffer with the returned brush, so it gets the theme-drawn surface as a solid color.
		if (Message == WM_CTLCOLORSTATIC && Window == C->Handle_ && C->Kind_ == TWinControl::TNativeKind::Animate && InheritsThemedSurface(*C))
		{
			const COLORREF Surface = SurfaceColor(Window);
			View->Surface = C->Session_->Colors.Prepare(
				TColorValue{ TRgbColor{ GetRValue(Surface), GetGValue(Surface), GetBValue(Surface) } }, View->Defaults.Background);
			if (SetBkColor(Dc, Surface) == CLR_INVALID)
				NativeError("Native content background color");
			Result = reinterpret_cast<LRESULT>(View->Surface->GetHandle());
			return true;
		}
		// A solid inherited color cannot reproduce a theme-drawn surface behind a label, check box or button.
		if ((Message == WM_CTLCOLORSTATIC || Message == WM_CTLCOLORBTN) && Window == C->Handle_ && InheritsThemedSurface(*C) &&
			SUCCEEDED(DrawThemeParentBackground(Window, Dc, nullptr)))
		{
			SetBkMode(Dc, TRANSPARENT);
			Result = reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
			return true;
		}
		// A read-only or disabled edit asks for the static color. Without an authored background it shows the control face.
		wchar_t Class[8]{};
		if (Message == WM_CTLCOLORSTATIC && GetClassNameW(Window, Class, 8) && !_wcsicmp(Class, WC_EDITW) &&
			RequestedValue(*C, false, View->Defaults) == TColorValue{ View->Defaults.Background })
		{
			if (SetBkColor(Dc, SystemColor(COLOR_BTNFACE)) == CLR_INVALID)
				NativeError("Native content background color");
			Result = reinterpret_cast<LRESULT>(SystemColorBrush(COLOR_BTNFACE));
			return true;
		}
		if (SetBkColor(Dc, View->Background->GetProjection().Color) == CLR_INVALID)
			NativeError("Native content background color");
		Result = reinterpret_cast<LRESULT>(View->Background->GetHandle());
		return true;
	}

	// Theme-drawn surfaces: a tab sheet body, the pane of a themed native tab control,
	// and every container that inherits its background from one of them.
	bool TNativeContentAccess::ThemedSurface(const TWinControl& C)
	{
		if (C.Kind_ == TWinControl::TNativeKind::StatusBar)
			return C.Handle_ != nullptr;
		if (C.Custom_)
		{
			const auto Theme = TNativeThemeAccess::View(static_cast<const TCustomControl&>(C));
			if (Theme && Theme->Declaration.Element)
				return Theme->UseTheme && Theme->Theme && !Theme->Undefined;
		}
		if (C.Kind_ == TWinControl::TNativeKind::TabControl)
			return C.Handle_ && !DarkModeEnabled() && GetWindowTheme(C.Handle_);
		return InheritsThemedSurface(C);
	}

	bool TNativeContentAccess::InheritsThemedSurface(const TWinControl& C)
	{
		if (!C.Parent_)
			return false;
		if (C.ContentColors_)
			return std::holds_alternative<TParentColor>(C.ContentColors_->Background) && ThemedSurface(*C.Parent_);
		// An unpainted container between the page and its children also passes the page surface through.
		if (!C.Custom_ || C.Custom_->PaintStyle == TCustomPaintStyle::Opaque || !C.GetClassIdentity().GetTraits().Visual.AcceptsChildren)
			return false;
		const auto Theme = TNativeThemeAccess::View(static_cast<const TCustomControl&>(C));
		return Theme && !Theme->Declaration.Profile && !Theme->Declaration.Element && ThemedSurface(*C.Parent_);
	}

	// The parent's theme-drawn background at the center of the window's client area.
	COLORREF TNativeContentAccess::SurfaceColor(HWND Window)
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		const POINT Center{ Client.right / 2, Client.bottom / 2 };
		const HDC Screen = GetDC(Window);
		const HDC Memory = CreateCompatibleDC(Screen);
		const HBITMAP Pixel = CreateCompatibleBitmap(Screen, 1, 1);
		ReleaseDC(Window, Screen);
		if (!Memory || !Pixel)
		{
			DeleteObject(Pixel);
			DeleteDC(Memory);
			NativeError("Sample themed surface");
		}
		const HGDIOBJ Previous = SelectObject(Memory, Pixel);
		SetViewportOrgEx(Memory, -Center.x, -Center.y, nullptr);
		DrawThemeParentBackground(Window, Memory, nullptr);
		const COLORREF Color = GetPixel(Memory, Center.x, Center.y);
		SelectObject(Memory, Previous);
		DeleteObject(Pixel);
		DeleteDC(Memory);
		return Color;
	}

	void TNativeContentAccess::InvalidateResizedClient(TWinControl& Control, SIZE Previous, SIZE Next)
	{
		const auto Axes = Control.GetResizeRedraw();
		const bool Width = Axes.Horizontal && Previous.cx != Next.cx;
		const bool Height = Axes.Vertical && Previous.cy != Next.cy;
		if (!Width && !Height)
			return;

		const auto Invalidate = [&](const RECT* Area)
		{
			if (!RedrawWindow(Control.Handle_, Area, nullptr, RDW_INVALIDATE | RDW_NOERASE | RDW_NOCHILDREN))
				NativeError("Invalidate resized client");
		};
		const auto Band = Control.GetResizeEdgeWidth();
		if (!Band)
		{
			Invalidate(nullptr);
			return;
		}
		// Windows damages newly exposed pixels. Also erase the previous bevel
		// on growth or draw its new position when the panel shrinks.
		if (!*Band)
			return;
		if (Width)
		{
			const RECT Edge{ std::max(0L, std::min(Previous.cx, Next.cx) - *Band), 0, Next.cx, Next.cy };
			Invalidate(&Edge);
		}
		if (Height)
		{
			const RECT Edge{ 0, std::max(0L, std::min(Previous.cy, Next.cy) - *Band), Next.cx, Next.cy };
			Invalidate(&Edge);
		}
	}

	bool TNativeContentAccess::PaintClient(TWinControl& Control, HDC Dc)
	{
		if (const auto* Dock = TDockProjection::Get(Control); Dock && Dock->Paint(Control, Dc))
			return true;
		if (!Control.EraseNativeContentBackground(Dc))
			return false;
		if (Control.Design_)
			Control.Design_->Projection.PaintGrid(Control, Dc, {});
		return true;
	}

	bool TNativeContentAccess::FillBackground(TWinControl& C, HDC Dc)
	{
		const auto View = C.NativeContent_ ? C.NativeContent_->Current : nullptr;
		if (!Current(C, View))
			return false;
		RECT Bounds{};
		if (!GetClientRect(C.Handle_, &Bounds))
			NativeError("Content background bounds");
		if (InheritsThemedSurface(C))
		{
			if (const auto Result = DrawThemeParentBackground(C.Handle_, Dc, &Bounds); FAILED(Result))
				throw std::system_error(Result, std::system_category(), "DrawThemeParentBackground");
			return true;
		}
		if (!FillRect(Dc, &Bounds, View->Background->GetHandle()))
			NativeError("Content background fill");
		return true;
	}

	// A framework window without colors of its own shows its parent's background.
	void TNativeContentAccess::PaintParentBackground(const TWinControl& C, HDC Dc, const RECT& Area)
	{
		if (!C.Parent_)
		{
			if (!FillRect(Dc, &Area, SystemColorBrush(COLOR_BTNFACE)))
				NativeError("Window background fill");
			return;
		}
		if (const auto Result = DrawThemeParentBackground(C.Handle_, Dc, &Area); FAILED(Result))
			throw std::system_error(Result, std::system_category(), "DrawThemeParentBackground");
	}

	void TNativeContentAccess::PaintGroupBox(TGroupBox& Group, HDC Dc)
	{
		RECT Frame{};
		if (!GetClientRect(Group.Handle_, &Frame))
			NativeError("Group box bounds");
		const auto Caption = Group.GetCaption();
		const int Length = static_cast<int>(Caption.size());
		TCanvasDcScope Save(Dc);
		const auto Font = TNativeFontAccess::Select(Group, Dc);
		TEXTMETRICW Metrics{};
		if (!GetTextMetricsW(Dc, &Metrics))
			NativeError("Group box caption metrics");
		Frame.top += Metrics.tmHeight / 2;
		const auto Theme = GetWindowTheme(Group.Handle_);
		const int State = Group.GetEnabled() ? GBS_NORMAL : GBS_DISABLED;
		UINT Flags = DT_SINGLELINE;
		if (SendMessageW(Group.Handle_, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL)
			Flags |= DT_HIDEPREFIX;
		RECT Text{};
		DrawTextW(Dc, Caption.data(), Length, &Text, Flags | DT_CALCRECT);
		const auto Dpi = *Group.GetWindowDpi();
		OffsetRect(&Text, LogicalToPixels(TLogicalSize{ 8, 0 }, Dpi).Width, 0);
		{
			TCanvasDcScope FrameDc(Dc);
			if (Length)
			{
				RECT Gap = Text;
				InflateRect(&Gap, LogicalToPixels(TLogicalSize{ 2, 0 }, Dpi).Width, 0);
				ExcludeClipRect(Dc, Gap.left, Gap.top, Gap.right, Gap.bottom);
			}
			if (Theme)
			{
				DTBGOPTS Options{ sizeof(Options), DTBG_OMITCONTENT };
				DrawThemeBackgroundEx(Theme, Dc, BP_GROUPBOX, State, &Frame, &Options);
			}
			else
			{
				DrawEdge(Dc, &Frame, EDGE_ETCHED, BF_RECT);
			}
		}
		if (!Length)
			return;
		const auto View = Group.NativeContent_->Current;
		const auto Ink = (Group.GetEnabled() ? View->Text : View->DisabledText)->GetProjection().Color;
		if (Theme)
		{
			DTTOPTS Options{ sizeof(Options), DTT_TEXTCOLOR };
			Options.crText = Ink;
			DrawThemeTextEx(Theme, Dc, BP_GROUPBOX, State, Caption.data(), Length, Flags, &Text, &Options);
		}
		else
		{
			SetBkMode(Dc, TRANSPARENT);
			::SetTextColor(Dc, Ink);
			DrawTextW(Dc, Caption.data(), Length, &Text, Flags);
		}
	}

	// Draws the panel edges and its caption over the filled background.
	void TNativeContentAccess::PaintPanel(TPanel& Panel, HDC Dc)
	{
		const auto Dpi = *Panel.GetWindowDpi();
		RECT Bounds{};
		if (!GetClientRect(Panel.Handle_, &Bounds))
			NativeError("Panel frame bounds");
		const int Width = LogicalToPixels(TLogicalSize{ Panel.BevelWidth_, 0 }, Dpi).Width;
		const auto Edge = [&](TPanelBevel Bevel)
		{
			if (Bevel == TPanelBevel::None)
				return;
			const bool Raised = Bevel == TPanelBevel::Raised;
			const auto Light = ::Dcl::SystemColorBrush(Raised ? COLOR_BTNHIGHLIGHT : COLOR_BTNSHADOW);
			const auto Dark = ::Dcl::SystemColorBrush(Raised ? COLOR_BTNSHADOW : COLOR_BTNHIGHLIGHT);
			for (int Line = 0; Line < Width && !IsRectEmpty(&Bounds); ++Line)
			{
				const RECT Top{ Bounds.left, Bounds.top, Bounds.right, Bounds.top + 1 };
				const RECT Left{ Bounds.left, Bounds.top, Bounds.left + 1, Bounds.bottom };
				const RECT Bottom{ Bounds.left, Bounds.bottom - 1, Bounds.right, Bounds.bottom };
				const RECT Right{ Bounds.right - 1, Bounds.top, Bounds.right, Bounds.bottom };
				if (!FillRect(Dc, &Top, Light) || !FillRect(Dc, &Left, Light) || !FillRect(Dc, &Bottom, Dark) || !FillRect(Dc, &Right, Dark))
					NativeError("Panel bevel");
				InflateRect(&Bounds, -1, -1);
			}
		};
		Edge(Panel.BevelOuter_);
		Edge(Panel.BevelInner_);
		const auto Caption = Panel.GetCaption();
		if (!Panel.ShowCaption_ || Caption.empty())
			return;
		const auto View = Panel.NativeContent_->Current;
		const auto& Text = Panel.GetEnabled() ? View->Text : View->DisabledText;
		const auto Font = ExistingSession(Panel.GetContext())->Fonts.Prepare(TNativeFontAccess::Resolve(Panel), Dpi);
		TCanvasDcScope Save(Dc);
		CanvasSelect(Dc, Font->GetHandle());
		SetBkMode(Dc, TRANSPARENT);
		if (::SetTextColor(Dc, Text->GetProjection().Color) == CLR_INVALID)
			NativeError("Panel caption color");
		const auto Vertical = Panel.VerticalAlignment_ == TTextLayout::Center ? DT_VCENTER
			: Panel.VerticalAlignment_ == TTextLayout::Bottom                 ? DT_BOTTOM
																			  : DT_TOP;
		DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Bounds,
			DT_SINGLELINE | CaptionAlignment(Panel.Alignment_) | Vertical | DT_EXPANDTABS | DT_END_ELLIPSIS);
	}

	std::shared_ptr<TPreparedNativeContent> TNativeContentAccess::PrepareParent(TControl& C, TWinControl* Parent)
	{
		const auto Realized = [](auto&& Self, TControl& Item) -> bool
		{
			auto* W = Item.WindowControl();
			return W &&
				(W->Handle_ ||
					std::any_of(W->Controls_.begin(), W->Controls_.end(),
						[&](auto* Child)
						{
							return Self(Self, *Child);
						}));
		};
		if (!Realized(Realized, C))
			return {};
		auto Plan = std::make_shared<TPreparedNativeContent>(TNativePresentationMode::Strict);
		Plan->Reparent = TComponentRef<TControl>(C);
		if (Parent)
			Plan->Parent = TComponentRef<TWinControl>(*Parent);
		const auto Visit = [&](auto&& Self, TControl& Item) -> void
		{
			Add(Item, *Plan);
			if (auto* W = Item.WindowControl())
				for (auto* Child : W->Controls_)
					Self(Self, *Child);
		};
		Visit(Visit, C);
		SourcesCurrent(*Plan);
		return Plan;
	}

	void TNativeContentAccess::ParentPublished(const std::shared_ptr<TPreparedNativeContent>& Plan)
	{
		if (!Plan)
			return;
		Plan->ParentPublished = true;
		SourcesCurrent(*Plan);
		for (const auto& E : Plan->Entries)
			if (auto* C = E.Control.Get())
				C->NativeContent_->Carried = E.Next;
	}

	struct TNativeContentAccess::TWrite final : TPreparedPropertyWrite
	{
		std::shared_ptr<TPreparedNativeContent> Plan = std::make_shared<TPreparedNativeContent>(TNativePresentationMode::Strict);
		TComponentRef<TForm> Root;
		bool ModelOnly;

		explicit TWrite(TControl& C, const TRequestedContentColors& Value)
			: ModelOnly(!PresentationTreeConstructed(C))
		{
			ValidateColorValue(Value.Background);
			ValidateColorValue(Value.Text);
			if (C.ColorRevision_ == UINT64_MAX)
				throw std::overflow_error("Content-color revision exhausted.");
			Plan->Target = TComponentRef<TControl>(C);
			Plan->Proposed = Value;
			Plan->Requested = std::make_unique<TRequestedContentColors>(Value);
			if (ModelOnly)
			{
				Source(C, *Plan);
				return;
			}
			const bool BackgroundChanged = Requested(C, false) != Value.Background, TextChanged = Requested(C, true) != Value.Text;
			const auto Visit = [&](auto&& Self, TControl& Item, bool Target, bool Background, bool Text) -> void
			{
				if (!Target)
				{
					if (!Item.IsConstructionComplete() || !Profile(Item, TNativePresentationMode::Strict))
						return;
					Background = Background && std::holds_alternative<TParentColor>(Requested(Item, false));
					Text = Text && std::holds_alternative<TParentColor>(Requested(Item, true));
					if (!Background && !Text)
						return;
				}
				Source(Item, *Plan);
				if (auto* W = Item.WindowControl())
				{
					if (W->Handle_)
					{
						Add(Item, *Plan);
						if (!Root)
							if (auto* Form = TFormAccess::DpiRoot(*W))
								Root = TComponentRef<TForm>(*Form);
					}
					for (auto* Child : W->Controls_)
						Self(Self, *Child, false, Background, Text);
				}
			};
			Visit(Visit, C, true, BackgroundChanged, TextChanged);
			if (Root)
			{
				std::vector<TComponentRef<TWinControl>> Controls;
				Controls.reserve(Plan->Entries.size());
				for (const auto& E : Plan->Entries)
					Controls.push_back(E.Control);
				Plan->Themes = TNativeThemeAccess::PrepareRefresh(
					Controls, *Root.Get()->GetWindowDpi(), *Root.Get(), TNativePresentationMode::Strict, Plan.get(), false);
				ReserveConsumers(*Root.Get()->Session_, Plan->Entries.size());
			}
			Require(Plan);
		}

		bool IsCurrent() const override
		{
			try
			{
				Require(Plan);
				return !ModelOnly || !PresentationTreeConstructed(*Plan->Target.Get());
			}
			catch (const std::logic_error&)
			{
				return false;
			}
		}

		void Publish() noexcept override
		{
			auto& C = *Plan->Target.Get();
			C.ContentColors_.swap(Plan->Requested);
			++C.ColorRevision_;
			Plan->Published = true;
			Plan->Mode = TNativePresentationMode::Live;
			if (Plan->Themes)
				Plan->Themes->Mode = TNativePresentationMode::Live;
		}

		void Complete() override
		{
			if (ModelOnly)
				return;
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			std::optional<TViewRetirement> Retirement;
			if (Root)
				Retirement = TDeferredAccess::Capture(*Root.Get(), TDeferredFailureSource::ControlViews);
			try
			{
				TNativeContentAccess::Publish(Plan);
				if (!TNativeContentAccess::Complete(Plan))
					return;
				if (auto* Target = Plan->Target.Get())
					TGraphicAccess::PresentationChanged(*Target);
				if (Root)
				{
					const auto NativeGeneration = Root.Get()->NativeGeneration_;
					const auto Generation = TFormAccess::AdvancePresentation(*Root.Get(), TPresentationChangeFlags::Colors);
					if (Generation)
						for (const auto& E : Plan->Entries)
						{
							if (!EntryCurrent(*Plan, E))
								continue;
							const TPresentationChange Change{ TPresentationChangeFlags::Colors, *E.Control.Get()->GetWindowDpi(), *Generation };
							ApplicationCallback(
								[&]
								{
									E.Control.Get()->PresentationChanged(Change);
								});
							if (!Root || Root.Get()->NativeGeneration_ != NativeGeneration || Root.Get()->Presentation_->Generation != *Generation)
								return;
							if (!EntryCurrent(*Plan, E))
								return;
						}
				}
				TCallbackFailureScope::Check();
			}
			catch (...)
			{
				if (Retirement)
					TDeferredAccess::Retire(*Retirement);
				throw;
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TNativeContentAccess::PrepareWrite(TControl& C, bool Text, const TColorValue& V)
	{
		TRequestedContentColors Value{ Requested(C, false), Requested(C, true) };
		(Text ? Value.Text : Value.Background) = V;
		return PreparePair(C, Value);
	}

	std::unique_ptr<TPreparedPropertyWrite> TNativeContentAccess::PreparePair(TControl& C, const TRequestedContentColors& Value)
	{
		return std::make_unique<TWrite>(C, Value);
	}

	void TNativeContentAccess::Set(TControl& C, bool Text, const TColorValue& Value)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		TRequestedContentColors Pair{ Requested(C, false), Requested(C, true) };
		(Text ? Pair.Text : Pair.Background) = Value;
		SetPair(C, Pair);
	}

	void TNativeContentAccess::SetPair(TControl& C, const TRequestedContentColors& Value)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		ValidateColorValue(Value.Background);
		ValidateColorValue(Value.Text);
		if (Requested(C, false) == Value.Background && Requested(C, true) == Value.Text)
			return;
		if (!C.IsConstructionComplete())
		{
			auto RequestedValues = std::make_unique<TRequestedContentColors>(Value);
			C.ContentColors_.swap(RequestedValues);
			++C.ColorRevision_;
			return;
		}
		auto Write = PreparePair(C, Value);
		if (!Write->IsCurrent())
			throw std::logic_error("The content-color source changed during preparation.");
		Write->Publish();
		Write->Complete();
	}

	std::shared_ptr<const TNativeContentColors> TNativeContentTestAccess::View(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		return TNativeContentAccess::View(C);
	}

	unsigned TNativeContentTestAccess::ConsumerCount(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		return TNativeContentAccess::ConsumerCount(C);
	}

	std::unique_ptr<TPreparedPropertyWrite> TNativeContentTestAccess::Prepare(TControl& C, bool Text, const TColorValue& V)
	{
		return TNativeContentAccess::PrepareWrite(C, Text, V);
	}

	std::shared_ptr<const void> TNativeContentTestAccess::PrepareParent(TControl& C, TWinControl* Parent)
	{
		return TNativeContentAccess::PrepareParent(C, Parent);
	}
}

TColorValue TControl::GetBackgroundColor() const
{
	GetContext().CheckThread();
	return Detail::TNativeContentAccess::Requested(*this, false);
}

TColorValue TControl::GetTextColor() const
{
	GetContext().CheckThread();
	return Detail::TNativeContentAccess::Requested(*this, true);
}

void TControl::SetBackgroundColor(const TColorValue& V)
{
	Detail::TNativeContentAccess::Set(*this, false, V);
}

void TControl::SetTextColor(const TColorValue& V)
{
	Detail::TNativeContentAccess::Set(*this, true, V);
}

TPropertyDescriptor TControl::ContentColorProperty(bool Text, std::shared_ptr<const TPropertyPresentation> Presentation)
{
	const auto PrepareBackground = +[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return Detail::TNativeContentAccess::PrepareWrite(Detail::DescriptorReceiver<TControl>(C), false, std::get<TColorValue>(V[0]));
	};
	const auto PrepareText = +[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return Detail::TNativeContentAccess::PrepareWrite(Detail::DescriptorReceiver<TControl>(C), true, std::get<TColorValue>(V[0]));
	};
	const auto Validate = +[](const TPropertyValue& V)
	{
		Detail::ValidateColorValue(std::get<TColorValue>(V));
	};
	if (Text)
		return MakeProperty<TControl, TColorValue, &TControl::GetTextColor, &TControl::SetTextColor>(
			"TextColor", nullptr, TPropertyRole::PersistentValue, Validate, L"Content text color.", {}, PrepareText)
			.WithCompiledRead("Dcl::TCompiledFormReads::TextColor")
			.WithCategory(TPropertyCategory::Appearance)
			.WithPresentation(std::move(Presentation));
	return MakeProperty<TControl, TColorValue, &TControl::GetBackgroundColor, &TControl::SetBackgroundColor>(
		"BackgroundColor", nullptr, TPropertyRole::PersistentValue, Validate, L"Content background color.", {}, PrepareBackground)
		.WithCompiledRead("Dcl::TCompiledFormReads::BackgroundColor")
		.WithCategory(TPropertyCategory::Appearance)
		.WithPresentation(std::move(Presentation));
}

void TCompiledFormWrites::ContentColors(TControl& Control, const TColorValue& Background, const TColorValue& Text)
{
	Detail::TNativeContentAccess::SetPair(Control, { Background, Text });
}

TPropertyGroupDescriptor TControl::ContentColorGroup()
{
	constexpr std::array<std::string_view, 2> Members{ "BackgroundColor", "TextColor" };
	return TPropertyGroupDescriptor{ "ContentColors", Members,
		+[](std::span<const TPropertyValue> V)
		{
			Detail::ValidateColorValue(std::get<TColorValue>(V[0]));
			Detail::ValidateColorValue(std::get<TColorValue>(V[1]));
		},
		+[](TComponent& C, std::span<const TPropertyValue> V)
		{
			TCompiledFormWrites::ContentColors(Detail::DescriptorReceiver<TControl>(C), std::get<TColorValue>(V[0]), std::get<TColorValue>(V[1]));
		},
		+[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TControl>(C);
		},
		nullptr, TPropertyGroupLoadPhase::Ordinary,
		+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return Detail::TNativeContentAccess::PreparePair(
				Detail::DescriptorReceiver<TControl>(C), { std::get<TColorValue>(V[0]), std::get<TColorValue>(V[1]) });
		} };
}

void TWinControl::ApplyNativeContentColors(const Detail::TNativeContentColors&)
{
}

bool TWinControl::EraseNativeContentBackground(HDC)
{
	return false;
}

std::optional<TContentColorDefaults> TForm::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

std::optional<TContentColorDefaults> TPanel::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

std::optional<TContentColorDefaults> TLabel::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

bool TForm::EraseNativeContentBackground(HDC Dc)
{
	return Detail::TNativeContentAccess::FillBackground(*this, Dc);
}

bool TGroupBox::EraseNativeContentBackground(HDC Dc)
{
	if (!Detail::TNativeContentAccess::FillBackground(*this, Dc))
		return false;
	Detail::TNativeContentAccess::PaintGroupBox(*this, Dc);
	return true;
}

bool TPanel::EraseNativeContentBackground(HDC Dc)
{
	if (!Detail::TNativeContentAccess::FillBackground(*this, Dc))
		return false;
	Detail::TNativeContentAccess::PaintPanel(*this, Dc);
	return true;
}

std::optional<TContentColorDefaults> TListBox::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

std::optional<TContentColorDefaults> TComboBox::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

TColorValue TCompiledFormReads::TextColor(const TControl& C)
{
	return C.GetTextColor();
}

TColorValue TCompiledFormReads::BackgroundColor(const TControl& C)
{
	return C.GetBackgroundColor();
}
