namespace Detail
{
	namespace
	{
		class TGraphicPaintDc
		{
		public:
			TGraphicPaintDc(HWND Window, HDC Supplied)
				: Window_(Window)
				, Dc_(Supplied)
			{
				if (!Dc_)
				{
					Dc_ = BeginPaint(Window_, &Paint_);
					Owned_ = true;
					if (!Dc_)
						NativeError("Begin graphic parent paint");
				}
			}

			~TGraphicPaintDc() noexcept
			{
				if (Owned_)
					EndPaint(Window_, &Paint_);
			}

			HDC Get() const noexcept
			{
				return Dc_;
			}

			RECT Update(const RECT& Client) const noexcept
			{
				return Owned_ ? Paint_.rcPaint : Client;
			}

		private:
			HWND Window_;
			HDC Dc_;
			PAINTSTRUCT Paint_{};
			bool Owned_ = false;
		};

		class TGraphicBuffer
		{
		public:
			TGraphicBuffer(HDC Target, const RECT& Clip)
				: Dc_(CreateCompatibleDC(Target))
			{
				if (!Dc_)
					NativeError("Create graphic composition DC");
				try
				{
					const auto Width = Clip.right - Clip.left, Height = Clip.bottom - Clip.top;
					if (Width <= 0 || Height <= 0)
						throw std::out_of_range("Graphic composition requires a nonempty clip.");
					BITMAPINFO Info{};
					Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
					Info.bmiHeader.biWidth = Width;
					Info.bmiHeader.biHeight = -Height;
					Info.bmiHeader.biPlanes = 1;
					Info.bmiHeader.biBitCount = 32;
					Info.bmiHeader.biCompression = BI_RGB;
					void* Pixels = nullptr;
					Bitmap_ = CreateDIBSection(Target, &Info, DIB_RGB_COLORS, &Pixels, nullptr, 0);
					if (!Bitmap_)
						NativeError("Create graphic composition bitmap");
					Previous_ = SelectObject(Dc_, Bitmap_);
					if (!Previous_ || Previous_ == HGDI_ERROR)
						NativeError("Select graphic composition bitmap");
					if (!SetViewportOrgEx(Dc_, -Clip.left, -Clip.top, nullptr) ||
						IntersectClipRect(Dc_, Clip.left, Clip.top, Clip.right, Clip.bottom) == ERROR)
						NativeError("Set graphic composition bounds");
				}
				catch (...)
				{
					Release();
					throw;
				}
			}

			~TGraphicBuffer() noexcept
			{
				Release();
			}

			HDC Get() const noexcept
			{
				return Dc_;
			}

		private:
			void Release() noexcept
			{
				if (Previous_ && Previous_ != HGDI_ERROR)
					if (!SelectObject(Dc_, Previous_))
						FatalNativeCleanup();
				if (Bitmap_ && !DeleteObject(Bitmap_))
					FatalNativeCleanup();
				if (Dc_ && !DeleteDC(Dc_))
					FatalNativeCleanup();
				Dc_ = nullptr;
				Bitmap_ = nullptr;
				Previous_ = nullptr;
			}

			HDC Dc_ = nullptr;
			HBITMAP Bitmap_ = nullptr;
			HGDIOBJ Previous_ = nullptr;
		};
	}

	std::optional<LRESULT> TGraphicAccess::Compose(TWinControl& Parent, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass)
	{
		if (!HasChildren(Parent))
			return {};
		const auto State = Parent.NativeState_->Graphics;
		if (Message == WM_PRINTCLIENT && !WParam)
			throw std::invalid_argument("Print-client requires a borrowed DC.");
		if (State->Composing)
		{
			if (State->BackgroundDc && (Message == WM_ERASEBKGND || Message == WM_PRINTCLIENT) &&
				reinterpret_cast<HDC>(WParam) == State->BackgroundDc)
				return {};
			if (Message == WM_ERASEBKGND)
				return 1;
			if (Message == WM_PRINTCLIENT)
				return 0;
			if (Message == WM_PAINT)
			{
				RECT Requested{};
				const bool HasUpdate = GetUpdateRect(Window, &Requested, FALSE) != FALSE;
				TGraphicPaintDc Pending(Window, nullptr);
				const auto Update = HasUpdate ? Requested : Pending.Update(RECT{});
				if (!IsRectEmpty(&Update))
				{
					if (State->DeferredPaint)
					{
						RECT Combined{};
						UnionRect(&Combined, &State->DeferredUpdate, &Update);
						State->DeferredUpdate = Combined;
					}
					else
						State->DeferredUpdate = Update;
					State->DeferredPaint = true;
				}
				return 0;
			}
			return {};
		}
		if (Message == WM_ERASEBKGND)
			return 1;
		if (Message != WM_PAINT && Message != WM_PRINTCLIENT)
			return {};
		if (Parent.Creating_ || !Parent.NativePublished_ || !Parent.IsReady() || Parent.Suppressed_)
			return {};
		RECT Client{};
		if (!GetClientRect(Window, &Client))
			NativeError("Graphic parent client bounds");

		TGraphicPaintDc Paint(Window, Message == WM_PRINTCLIENT ? reinterpret_cast<HDC>(WParam) : nullptr);
		RECT Update{};
		const auto Requested = Paint.Update(Client);
		if (!IntersectRect(&Update, &Client, &Requested))
			return 0;
		RECT TargetClip{};
		const auto ClipKind = GetClipBox(Paint.Get(), &TargetClip);
		if (ClipKind == ERROR)
			NativeError("Read graphic target clip");
		if (ClipKind == NULLREGION)
			return 0;
		RECT VisibleUpdate{};
		if (!IntersectRect(&VisibleUpdate, &Update, &TargetClip))
			return 0;
		Update = VisibleUpdate;
		const TComponentRef<TWinControl> Self(Parent);
		const auto Native = Parent.NativeGeneration_, Revision = State->Revision, Layout = Parent.NativeState_->Revision;
		const auto ProjectionDpi = Parent.GetWindowDpi();
		const auto Current = [&]
		{
			return Self && Self.Get()->Handle_ == Window && Self.Get()->NativeGeneration_ == Native && State->Revision == Revision &&
				Self.Get()->NativeState_->Revision == Layout && Self.Get()->GetWindowDpi() == ProjectionDpi;
		};
		std::vector<TComponentRef<TGraphicControl>> Children;
		for (auto* C : Parent.Controls_)
			if (auto* Graphic = C->GraphicControl())
				Children.emplace_back(*Graphic);
		State->Composing = true;

		struct TComposeScope
		{
			std::shared_ptr<TGraphicParentState> State;
			TComponentRef<TWinControl> Parent;
			HWND Window;
			std::uint64_t Native;

			~TComposeScope() noexcept
			{
				State->Composing = false;
				const bool Pending = std::exchange(State->DeferredPaint, false);
				if (!Pending)
					return;
				if (auto* C = Parent.Get(); C && C->Handle_)
				{
					const auto* Bounds = C->Handle_ == Window && C->NativeGeneration_ == Native ? &State->DeferredUpdate : nullptr;
					if (!InvalidateRect(C->Handle_, Bounds, FALSE))
					{
						try
						{
							NativeError("Reschedule deferred graphic paint");
						}
						catch (...)
						{
							C->Session_->Report(std::current_exception());
						}
					}
				}
			}
		} Scope{ State, Self, Window, Native };

		TGraphicBuffer Buffer(Paint.Get(), Update);
		// These calls use the parent's existing background/native client implementation.
		{
			TCanvasDcScope Dc(Buffer.Get());
			State->BackgroundDc = Buffer.Get();

			struct TBackgroundScope
			{
				std::shared_ptr<TGraphicParentState> State;

				~TBackgroundScope()
				{
					State->BackgroundDc = nullptr;
				}
			} Background{ State };

			if (Subclass || Parent.Custom_ || !TNativeContentAccess::PaintClient(Parent, Buffer.Get()))
			{
				Parent.ProcessMessage(Window, WM_ERASEBKGND, reinterpret_cast<WPARAM>(Buffer.Get()), 0, Subclass);
				if (!Current())
					return 0;
				Parent.ProcessMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Buffer.Get()), PRF_CLIENT, Subclass);
			}
			if (!Current())
				return 0;
		}
		const auto Dpi = *ProjectionDpi;
		for (auto* Child : Parent.Controls_)
			if (auto* NativeChild = Child->WindowControl();
				NativeChild && NativeChild->Handle_ && (GetWindowLongPtrW(NativeChild->Handle_, GWL_STYLE) & WS_VISIBLE))
			{
				const auto B = NativeChild->NativeBounds_;
				if (ExcludeClipRect(Buffer.Get(), B.Left, B.Top, B.Left + B.Width, B.Top + B.Height) == ERROR)
					NativeError("Clip native sibling from graphic layer");
			}
		for (const auto& Child : Children)
		{
			if (!Current())
				return 0;
			auto* C = Child.Get();
			if (!C || C->Parent_ != Self.Get() || ((!C->Visible_ || !TDockProjection::IsShown(*C)) && C->GetMode() != TCreationMode::Design))
				continue;
			const auto GraphicState = C->Graphic_;
			if (GraphicState->Painting)
				continue;
			const auto B = C->NativeBounds_;
			const RECT Bounds{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
			RECT Clipped{};
			if (!IntersectRect(&Clipped, &Bounds, &Update) || !RectVisible(Paint.Get(), &Bounds) || !RectVisible(Buffer.Get(), &Bounds))
				continue;
			TCanvasDcScope Dc(Buffer.Get());
			if (IntersectClipRect(Buffer.Get(), Bounds.left, Bounds.top, Bounds.right, Bounds.bottom) == ERROR ||
				!OffsetViewportOrgEx(Buffer.Get(), B.Left, B.Top, nullptr))
				NativeError("Clip graphic child");
			const auto Local = LogicalPaintBounds(TPixelBounds{ 0, 0, B.Width, B.Height }, Dpi);
			const auto LocalUpdate = LogicalPaintBounds(
				TPixelBounds{ Clipped.left - B.Left, Clipped.top - B.Top, Clipped.right - Clipped.left, Clipped.bottom - Clipped.top }, Dpi);
			TPaintCanvasState Data{ Buffer.Get(), *C, Dpi, Local, LocalUpdate, Parent.Session_->Fonts, Parent.Session_->Colors.GetEnvironment() };
			TPaintCanvas Canvas(Data);
			GraphicState->Painting = true;

			struct TPaintScope
			{
				std::shared_ptr<TGraphicState> State;

				~TPaintScope()
				{
					State->Painting = false;
				}
			} Active{ GraphicState };

			PaintView(GraphicState->FailedPaint, TNativeFontAccess::PaintLifetime(Parent), *Parent.Session_, Window, Buffer.Get(),
				RECT{ 0, 0, B.Width, B.Height },
				[&]
				{
					ApplicationCallback(
						[&]
						{
							C->Paint(Canvas);
						});
				});
		}
		if (!Current())
			return 0;
		{
			TCanvasDcScope Output(Paint.Get());
			// Printed clients supply the background under native child windows as well.
			if (Message == WM_PAINT)
			{
				for (auto* C : Parent.Controls_)
				{
					auto* Child = C->WindowControl();
					if (!Child || !Child->Handle_ || !(GetWindowLongPtrW(Child->Handle_, GWL_STYLE) & WS_VISIBLE))
						continue;
					const auto B = Child->NativeBounds_;
					if (ExcludeClipRect(Paint.Get(), B.Left, B.Top, B.Left + B.Width, B.Top + B.Height) == ERROR)
						NativeError("Exclude native sibling from graphic composition");
				}
			}
			if (!BitBlt(Paint.Get(), Update.left, Update.top, Update.right - Update.left, Update.bottom - Update.top, Buffer.Get(), Update.left,
					Update.top, SRCCOPY))
				NativeError("Publish graphic composition");
		}
		if (Message == WM_PRINTCLIENT && (LParam & PRF_CHILDREN))
		{
			std::vector<TComponentRef<TWinControl>> NativeChildren;
			for (auto* C : Parent.Controls_)
				if (auto* N = C->WindowControl())
					NativeChildren.emplace_back(*N);
			for (const auto& Child : NativeChildren)
			{
				if (!Current())
					return 0;
				auto* C = Child.Get();
				if (!C || C->Parent_ != Self.Get() || !C->Handle_ || !(GetWindowLongPtrW(C->Handle_, GWL_STYLE) & WS_VISIBLE))
					continue;
				const auto B = C->NativeBounds_;
				TCanvasDcScope Dc(Paint.Get());
				if (IntersectClipRect(Paint.Get(), B.Left, B.Top, B.Left + B.Width, B.Top + B.Height) == ERROR ||
					!OffsetViewportOrgEx(Paint.Get(), B.Left, B.Top, nullptr))
					NativeError("Clip printed native child");
				CallbackSendMessage(
					C->Handle_, WM_PRINT, reinterpret_cast<WPARAM>(Paint.Get()), PRF_CLIENT | PRF_NONCLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
			}
		}
		return 0;
	}
}
