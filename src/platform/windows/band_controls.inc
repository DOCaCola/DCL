namespace Detail
{
	struct TBandBackground
	{
		TImageCollection Picture;
		TDpi Dpi;
		TImageBitmaps Bits;

		TBandBackground(const TImageCollection& Value, TDpi Resolution)
			: Picture(Value)
			, Dpi(Resolution)
			, Bits(
				  [&]
				  {
					  const auto Pixels = LogicalToPixels(CanonicalPictureSize(Value), Resolution);
					  const auto& Entry = SelectImageVariant(Value.GetAsset(0), Pixels);
					  return ImageColorBitmap(ConsumerRaster(Entry, TImageColorDepth::Color24, Pixels).Data);
				  }())
		{
		}
	};

	struct TBandAccess
	{
		struct TUpdate
		{
			TCoolBar& Bar;

			explicit TUpdate(TCoolBar& Value)
				: Bar(Value)
			{
				Bar.Updating_ = true;
			}

			~TUpdate()
			{
				Bar.Updating_ = false;
			}
		};

		static std::size_t BandPosition(const TCoolBar& Bar, std::size_t Index)
		{
			const auto Count = Bar.GetComponentCount();
			for (std::size_t I = 0; I < Count; ++I)
				if (Bar.GetComponent(I).GetClassIdentity().IsA(TCoolBand::StaticIdentity()) && Index-- == 0)
					return I;
			throw std::out_of_range("Band index exceeds the collection.");
		}

		static DWORD Style(const TCoolBar& Bar)
		{
			return WS_CLIPSIBLINGS | WS_CLIPCHILDREN | CCS_NOPARENTALIGN | CCS_NORESIZE | CCS_NODIVIDER | RBS_VARHEIGHT | RBS_BANDBORDERS |
				(Bar.Vertical_ ? CCS_VERT : 0) | (Bar.FixedOrder_ ? RBS_FIXEDORDER : 0);
		}

		static TToolBar* BandToolbar(const TCoolBar& Bar, const TCoolBand& Band)
		{
			auto* Control = Band.Control_.Get();
			if (!Bar.ShowChevron_ || !Control || Control->GetParent() != &Bar || !Control->GetClassIdentity().IsA(TToolBar::StaticIdentity()))
				return nullptr;
			return static_cast<TToolBar*>(Control);
		}

		static void SetIdealSize(const TCoolBar& Bar, const TCoolBand& Band, REBARBANDINFOW& B)
		{
			B.fMask |= RBBIM_IDEALSIZE;
			B.fStyle &= ~RBBS_USECHEVRON;
			B.cxIdeal = 0;
			if (const auto* Toolbar = BandToolbar(Bar, Band); Toolbar && B.hwndChild)
			{
				const auto Size = TBarAccess::State(*Toolbar)->ContentSize;
				if (Size.Width > 0)
				{
					B.fStyle |= RBBS_USECHEVRON;
					B.cxIdeal = Size.Width;
				}
			}
		}

		static void UpdateWidths(TCoolBar& Bar)
		{
			if (!Bar.ShowChevron_ || Bar.Updating_ || !Bar.GetHandle())
				return;
			TUpdate Update(Bar);
			const auto Count = Bar.GetBandCount();
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto& Band = Bar.GetBand(I);
				if (!BandToolbar(Bar, Band))
					continue;
				REBARBANDINFOW B{ sizeof(B), RBBIM_STYLE | RBBIM_IDEALSIZE | RBBIM_CHILD | RBBIM_LPARAM };
				if (!SendMessageW(Bar.GetHandle(), RB_GETBANDINFOW, I, reinterpret_cast<LPARAM>(&B)) || B.lParam != reinterpret_cast<LPARAM>(&Band))
					continue;
				const auto Old = B.cxIdeal;
				SetIdealSize(Bar, Band, B);
				if (Old == B.cxIdeal)
					continue;
				B.fMask = RBBIM_IDEALSIZE | RBBIM_STYLE;
				if (!SendMessageW(Bar.GetHandle(), RB_SETBANDINFOW, I, reinterpret_cast<LPARAM>(&B)))
					NativeError("Update toolbar band width");
			}
		}

		static std::optional<RECT> Chevron(const TCoolBar& Bar, std::size_t I)
		{
			const auto& Band = Bar.GetBand(I);
			const auto* Toolbar = BandToolbar(Bar, Band);
			if (!Toolbar || !Band.Visible_ || !Toolbar->GetVisible() || !Bar.HandleAllocated())
				return {};
			REBARBANDINFOW B{ sizeof(B), RBBIM_CHILD | RBBIM_STYLE | RBBIM_CHEVRONLOCATION | RBBIM_CHEVRONSTATE };
			if (!SendMessageW(Bar.GetHandle(), RB_GETBANDINFOW, I, reinterpret_cast<LPARAM>(&B)) || !(B.fStyle & RBBS_USECHEVRON) ||
				B.hwndChild != Toolbar->GetHandle() || IsRectEmpty(&B.rcChevronLocation) || (B.uChevronState & STATE_SYSTEM_INVISIBLE))
				return {};
			return B.rcChevronLocation;
		}

		static std::optional<std::size_t> OverflowBand(const TToolBar& Toolbar)
		{
			const auto* Parent = Toolbar.GetParent();
			if (Parent && Parent->GetClassIdentity().IsA(TCoolBar::StaticIdentity()))
			{
				const auto& Bar = static_cast<const TCoolBar&>(*Parent);
				if (Bar.ShowChevron_)
					for (std::size_t I = 0, Count = Bar.GetBandCount(); I < Count; ++I)
						if (Bar.GetBand(I).Control_.Get() == &Toolbar && Chevron(Bar, I))
							return I;
			}
			return {};
		}

		static void Project(TCoolBar& Bar)
		{
			const HWND W = Bar.GetHandle();
			if (!W || Bar.Updating_)
				return;
			TUpdate Update(Bar);
			const auto Dpi = *Bar.GetWindowDpi();
			const auto Scale = [&](int V)
			{
				return LogicalToPixels(TLogicalSize{ V, 0 }, Dpi).Width;
			};
			const auto View = Bar.Images_ ? std::optional{ Bar.Images_.Get()->AcquireNativeView(Dpi) } : std::nullopt;
			REBARINFO Images{ sizeof(Images), RBIM_IMAGELIST, View ? View->GetHandle() : nullptr };
			SendMessageW(W, RB_SETBARINFO, 0, reinterpret_cast<LPARAM>(&Images));
			Bar.View_ = View;
			const auto Count = Bar.GetBandCount();
			auto NativeCount = static_cast<std::size_t>(SendMessageW(W, RB_GETBANDCOUNT, 0, 0));
			while (NativeCount > Count)
			{
				if (!SendMessageW(W, RB_DELETEBAND, --NativeCount, 0))
					NativeError("Remove rebar band");
			}
			Bar.Backgrounds_.resize(Count);
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto& Band = Bar.GetBand(I);
				REBARBANDINFOW B{};
				B.cbSize = sizeof(B);
				B.fMask = RBBIM_STYLE | RBBIM_TEXT | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_SIZE | RBBIM_IMAGE | RBBIM_COLORS | RBBIM_LPARAM;
				B.fStyle = (Band.Break_ ? RBBS_BREAK : 0) | (Band.FixedSize_ ? RBBS_FIXEDSIZE : RBBS_GRIPPERALWAYS) |
					(Band.Visible_ ? 0 : RBBS_HIDDEN) | RBBS_CHILDEDGE;
				B.lpText = const_cast<wchar_t*>(Bar.ShowText_ ? Band.Text_.c_str() : L"");
				B.hwndChild = Band.Control_ && Band.Control_.Get()->GetParent() == &Bar ? Band.Control_.Get()->GetHandle() : nullptr;
				SetIdealSize(Bar, Band, B);
				B.cx = Scale(Band.Width_);
				B.cxMinChild = Scale(Band.MinWidth_);
				B.cyMinChild = Scale(Band.MinHeight_);
				B.iImage = Band.ImageIndex_;
				auto Background = Bar.Backgrounds_[I];
				if (!Band.Bitmap_.GetCount())
					Background.reset();
				else if (!Background || Background->Picture != Band.Bitmap_ || Background->Dpi != Dpi)
					Background = std::make_shared<TBandBackground>(Band.Bitmap_, Dpi);
				B.fMask |= RBBIM_BACKGROUND;
				B.hbmBack = Background ? Background->Bits.Bitmap : nullptr;
				B.clrFore = ::Dcl::SystemColor(COLOR_BTNTEXT);
				auto Color = Band.BackgroundColor_;
				if (std::holds_alternative<TParentColor>(Color))
					Color = TNativeContentAccess::Resolve(Bar, false);
				if (const auto* Rgb = std::get_if<TRgbColor>(&Color))
					B.clrBack = RGB(Rgb->Red, Rgb->Green, Rgb->Blue);
				else
					B.clrBack = ::Dcl::SystemColor(NativeSystemColorIndex(std::get<TSystemColor>(Color)));
				B.fMask |= RBBIM_ID;
				B.wID = static_cast<UINT>(I);
				B.lParam = reinterpret_cast<LPARAM>(&Band);
				if (!SendMessageW(W, I < NativeCount ? RB_SETBANDINFOW : RB_INSERTBANDW, I, reinterpret_cast<LPARAM>(&B)))
					NativeError("Project rebar band");
				Bar.Backgrounds_[I] = std::move(Background);
				if (B.hwndChild && Bar.GetMode() == TCreationMode::Runtime && !Band.Control_.Get()->GetVisible())
					ShowWindow(B.hwndChild, SW_HIDE);
			}
		}

		// Paint only the native grabber strip. Leave captions, images and chevrons to the rebar.
		static void PaintGrips(TCoolBar& Bar, HDC Dc)
		{
			const auto Window = Bar.GetHandle();
			const auto Theme = ExistingSession(Bar.GetContext())->Themes.Prepare(*Bar.GetWindowDpi(), L"REBAR");
			if (!Theme)
				return;
			const bool Vertical = Bar.Vertical_;
			const auto Count = SendMessageW(Window, RB_GETBANDCOUNT, 0, 0);
			for (LRESULT I = 0; I < Count; ++I)
			{
				RECT Grip{};
				if (!SendMessageW(Window, RB_GETRECT, I, reinterpret_cast<LPARAM>(&Grip)) || !RectVisible(Dc, &Grip))
					continue;
				RBHITTESTINFO Hit{ Vertical ? POINT{ (Grip.left + Grip.right) / 2, Grip.top } : POINT{ Grip.left, (Grip.top + Grip.bottom) / 2 } };
				auto& Across = Vertical ? Hit.pt.y : Hit.pt.x;
				auto& End = Vertical ? Grip.bottom : Grip.right;
				while (Across < End && SendMessageW(Window, RB_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)) == I && (Hit.flags & RBHT_GRABBER))
					++Across;
				End = Across;
				if (!IsRectEmpty(&Grip) &&
					SUCCEEDED(DrawThemeBackground(Theme->GetHandle(), Dc, Vertical ? RP_GRIPPERVERT : RP_GRIPPER, 0, &Grip, nullptr)))
					ExcludeClipRect(Dc, Grip.left, Grip.top, Grip.right, Grip.bottom);
			}
		}

		static void PushChevron(TCoolBar& Bar, const NMREBARCHEVRON& Push)
		{
			if (Bar.Updating_ || Bar.GetMode() != TCreationMode::Runtime || Push.uBand >= Bar.GetBandCount() ||
				!TNativeAccessibilityAccess::InputAllowed(Bar))
				return;
			const auto& Band = Bar.GetBand(Push.uBand);
			auto* Toolbar = BandToolbar(Bar, Band);
			if (!Toolbar || !Toolbar->GetHandle() || !IsWindowEnabled(Toolbar->GetHandle()) || !Chevron(Bar, Push.uBand))
				return;
			auto Rect = Push.rc;
			MapWindowPoints(Bar.GetHandle(), Toolbar->GetHandle(), reinterpret_cast<POINT*>(&Rect), 2);
			if (const auto Overflow = TBarAccess::Overflow(*Toolbar, Rect))
				TBarAccess::ShowOverflow(*Toolbar, Toolbar->GetHandle(), *Overflow);
		}

		static void Notify(TCoolBar& Bar, const NMHDR& Header)
		{
			if (Bar.Updating_ || Bar.GetMode() != TCreationMode::Runtime || (Header.code != RBN_ENDDRAG && Header.code != RBN_LAYOUTCHANGED))
				return;
			const auto Count = Bar.GetBandCount();
			if (SendMessageW(Header.hwndFrom, RB_GETBANDCOUNT, 0, 0) != static_cast<LRESULT>(Count))
				return;
			bool Changed = false;
			{
				TUpdate Update(Bar);
				for (std::size_t I = 0; I < Count; ++I)
				{
					REBARBANDINFOW B{};
					B.cbSize = sizeof(B);
					B.fMask = RBBIM_LPARAM | RBBIM_SIZE | RBBIM_STYLE;
					if (!SendMessageW(Header.hwndFrom, RB_GETBANDINFOW, I, reinterpret_cast<LPARAM>(&B)))
						NativeError("Read rebar band");
					auto* Item = reinterpret_cast<TCoolBand*>(B.lParam);
					std::size_t At = I;
					while (At < Count && &Bar.GetBand(At) != Item)
						++At;
					if (At == Count)
						throw std::logic_error("The native band no longer belongs to this bar.");
					auto& Band = Bar.GetBand(At);
					if (&Bar.GetBand(I) != &Band)
					{
						Bar.MoveOwnedComponent(Band, BandPosition(Bar, I));
						Changed = true;
					}
					const int Width = PixelsToLogical(TPixelSize{ static_cast<int>(B.cx), 0 }, *Bar.GetWindowDpi()).Width;
					const bool Break = (B.fStyle & RBBS_BREAK) != 0;
					Changed |= Width != Band.Width_ || Break != Band.Break_;
					Band.Width_ = Width;
					Band.Break_ = Break;
				}
			}
			if (Changed || Header.code == RBN_ENDDRAG)
				ApplicationCallback(
					[&]
					{
						Bar.Change_.Invoke();
					});
		}

		template<class T>
		static auto* PositioningBar(T* Parent)
		{
			using TBar = std::conditional_t<std::is_const_v<T>, const TControlBar, TControlBar>;
			return Parent && Parent->GetClassIdentity().IsA(TControlBar::StaticIdentity()) ? static_cast<TBar*>(Parent) : nullptr;
		}

		static void Refresh(TCoolBand& Band)
		{
			if (auto* Bar = static_cast<TCoolBar*>(Band.GetOwner()))
				Project(*Bar);
		}

		static void Refresh(TCoolBar& Bar)
		{
			Project(Bar);
		}

		static void Refresh(TControlBar& Bar)
		{
			TLayoutAccess::ChangePublished(Bar);
			if (Bar.GetHandle())
				InvalidateRect(Bar.GetHandle(), nullptr, TRUE);
		}

		struct TControlWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TCoolBand> Band;
			TComponentRef<TCoolBar> Bar;
			TComponentRef<TWinControl> Before, After;
			TComponentRef<TCoolBand> Previous;

			TControlWrite(TCoolBand& Target, TComponentRef<TWinControl> Value)
				: Band(Target)
				, Before(Target.Control_)
				, After(Value)
			{
				if (auto* Owner = static_cast<TCoolBar*>(Target.GetOwner()))
					Bar = TComponentRef<TCoolBar>(*Owner);
				if (After.GetIdentity() && (!After || !Bar || After.Get()->GetParent() != Bar.Get()))
					throw std::invalid_argument("A band control must be a visual child of its bar.");
				Previous = FindPrevious();
			}

			TComponentRef<TCoolBand> FindPrevious() const
			{
				if (After && Bar)
				{
					for (std::size_t I = 0; I < Bar.Get()->GetBandCount(); ++I)
					{
						auto& Item = Bar.Get()->GetBand(I);
						if (&Item != Band.Get() && Item.Control_.Get() == After.Get())
							return TComponentRef<TCoolBand>(Item);
					}
				}
				return {};
			}

			bool IsCurrent() const override
			{
				return Band.Model() && Band.Model()->GetOwner() == Bar.Get() && Band.Model()->Control_.GetIdentity() == Before.GetIdentity() &&
					(!After.GetIdentity() || (After && Bar && After.Get()->GetParent() == Bar.Get())) &&
					FindPrevious().GetIdentity() == Previous.GetIdentity();
			}

			void Publish() noexcept override
			{
				if (Previous && Previous.Get()->Control_.Get() == After.Get())
					Previous.Get()->Control_ = {};
				Band.Model()->Control_ = After;
			}

			void Complete() override
			{
				if (Bar)
					Project(*Bar.Get());
			}
		};

		template<class C, auto Member>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<C>().*Member)>;
			TPropertyReceiver<C> Target;
			V Before, After;

			TWrite(C& Owner, V Value)
				: Target(Owner)
				, Before(Owner.*Member)
				, After(std::move(Value))
			{
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->*Member == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Target.Model()->*Member, After);
			}

			void Complete() override
			{
				if (!Target)
					return;
				if constexpr (std::same_as<C, TCoolBar>)
				{
					if ((Member == &C::FixedOrder_ || Member == &C::Vertical_) && Target.Get()->GetHandle())
					{
						Target.Get()->RecreateHandle();
						return;
					}
				}
				Refresh(*Target.Get());
			}

			static std::unique_ptr<TPreparedPropertyWrite> Prepare(
				TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
			{
				if constexpr (std::same_as<V, int>)
					return std::make_unique<TWrite>(DescriptorReceiver<C>(Owner), CheckedIntegerCast<int>(std::get<std::int64_t>(Values.front())));
				else if constexpr (std::same_as<V, TBarDrawingStyle>)
					return std::make_unique<TWrite>(DescriptorReceiver<C>(Owner), BarDrawingStyle(Values.front()));
				else
					return std::make_unique<TWrite>(DescriptorReceiver<C>(Owner), std::get<V>(Values.front()));
			}
		};

		template<class C, auto Member, class V>
		static void Set(C& Owner, V Value)
		{
			if (Owner.*Member == Value)
				return;
			TWrite<C, Member> Write(Owner, std::move(Value));
			Write.Publish();
			Write.Complete();
		}

		static std::optional<RECT> Grip(TControlBar& Bar, TControl& Child)
		{
			const auto B = Child.GetNativeBounds();
			if (!B || !Child.GetVisible())
				return {};
			const auto Dpi = *Bar.GetWindowDpi();
			const auto Found = std::ranges::find(Bar.GripWidths_, Child.GetIdentity(), &std::pair<TComponentId, int>::first);
			const auto Width = Found == Bar.GripWidths_.end() ? LogicalToPixels(TLogicalSize{ 9, 0 }, Dpi).Width : Found->second;
			return RECT{ B->Left - Width, B->Top, B->Left, B->Top + B->Height };
		}

		struct TGripHit
		{
			TControl& Child;
			TPixelPoint Offset;
		};

		static std::optional<TGripHit> GripAt(TControlBar& Bar, POINT Point)
		{
			for (std::size_t I = 0; I < Bar.GetControlCount(); ++I)
			{
				auto& Child = Bar.GetControl(I);
				const auto Bounds = Grip(Bar, Child);
				if (Bounds && PtInRect(&*Bounds, Point))
					return TGripHit{ Child, { Point.x - Bounds->left, Point.y - Bounds->top } };
			}
			return {};
		}

		static std::optional<POINT> GripCursorPoint(const TWinControl& Bar, HWND Window, WPARAM W, LPARAM L)
		{
			if (reinterpret_cast<HWND>(W) != Window || LOWORD(L) != HTCLIENT || Bar.GetCursor() != TCursor::Default)
				return {};
			const auto Position = GetMessagePos();
			POINT Point{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
			ScreenToClient(Window, &Point);
			return Point;
		}

		static std::optional<LRESULT> Message(TCoolBar& Bar, HWND Window, UINT Msg, WPARAM W, LPARAM L)
		{
			if (Msg != WM_SETCURSOR || Bar.GetMode() != TCreationMode::Runtime || Bar.GetFixedOrder())
				return {};
			if (const auto Point = GripCursorPoint(Bar, Window, W, L))
			{
				RBHITTESTINFO Hit{ *Point };
				if (SendMessageW(Window, RB_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)) >= 0 && (Hit.flags & RBHT_GRABBER))
				{
					::SetCursor(SystemCursor(TCursor::SizeAll));
					return TRUE;
				}
			}
			return {};
		}

		static std::optional<LRESULT> Message(TControlBar& Bar, HWND Window, UINT Msg, WPARAM W, LPARAM L)
		{
			if (Bar.GetMode() != TCreationMode::Runtime)
				return {};
			if (Msg == WM_SETCURSOR)
			{
				const auto Point = GripCursorPoint(Bar, Window, W, L);
				if (!Point || !GripAt(Bar, *Point))
					return {};
				::SetCursor(SystemCursor(TCursor::SizeAll));
				return TRUE;
			}
			const POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			if (Msg == WM_LBUTTONDOWN)
			{
				if (const auto Hit = GripAt(Bar, P))
				{
					Bar.Dragging_ = TComponentRef<TControl>(Hit->Child);
					Bar.DragOffset_ = Hit->Offset;
					Detail::CaptureGesture(Window);
					return 0;
				}
			}
			else if (Msg == WM_CAPTURECHANGED || Msg == WM_CANCELMODE)
			{
				Bar.Dragging_ = {};
			}
			else if ((Msg == WM_MOUSEMOVE || Msg == WM_LBUTTONUP) && Bar.Dragging_)
			{
				const auto Child = Bar.Dragging_;
				RECT Bounds{};
				GetClientRect(Window, &Bounds);
				if (Msg == WM_MOUSEMOVE && Bar.AutoDrag_ && !PtInRect(&Bounds, P))
				{
					auto Screen = P;
					ClientToScreen(Window, &Screen);
					Bar.Dragging_ = {};
					TDockingAccess::Begin(*Child.Get(), { Screen.x, Screen.y }, true, 0, true);
					return 0;
				}
				if (Msg == WM_LBUTTONUP)
				{
					Bar.Dragging_ = {};
					if (GetCapture() == Window)
						ReleaseCapture();
				}
				const auto Dpi = *Bar.GetWindowDpi();
				auto Position = PixelsToLogical(TPixelPoint{ P.x - Bar.DragOffset_.X, P.y - Bar.DragOffset_.Y }, Dpi);
				Position.X = std::max(0, Position.X - Bar.GetPadding().Left);
				Position.Y = std::max(0, Position.Y - Bar.GetPadding().Top);
				if (Bar.RowSnap_)
					Position.Y = static_cast<int>((std::int64_t{ Position.Y } + Bar.RowSize_ / 2) / Bar.RowSize_ * Bar.RowSize_);
				if (Position != Bar.GetBandPosition(*Child.Get()))
				{
					const TComponentRef<TControlBar> Self(Bar);
					TBandMoveArgs Args{ *Child.Get(), Position };
					ApplicationCallback(
						[&]
						{
							Bar.Move_.Invoke(Args);
						});
					if (Self && Child && Child.Get()->GetParent() == &Bar)
						Bar.SetBandPosition(*Child.Get(), Args.Position);
				}
				return 0;
			}
			return {};
		}
	};
}

namespace Detail
{
	class TCoolBarPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TCoolBarPeer(TCoolBar& Bar)
			: TWinControlAccessiblePeer(Bar, TAccessibleRole::Pane)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Part) const override
		{
			if (!Part)
				return TWinControlAccessiblePeer::GetPatterns(0);
			(void)Find(Part);
			return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke, TAccessiblePattern::ExpandCollapse };
		}

		std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
		{
			if (Part)
				return {};
			auto Result = TWinControlAccessiblePeer::Children(0);
			auto& B = Bar();
			if (B.GetShowChevron() && B.GetMode() == TCreationMode::Runtime)
				for (std::size_t I = 0, N = B.GetBandCount(); I < N; ++I)
					if (TBandAccess::Chevron(B, I))
						Result.push_back({ TComponentRef<TComponent>(B), B.GetBand(I).GetIdentity() });
			return Result;
		}

		std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
		{
			if (!Part)
				return TWinControlAccessiblePeer::Parent(0);
			return TAccessibleReference{ TComponentRef<TComponent>(Bar()), 0 };
		}

		std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
		{
			if (Part)
				return {};
			return TWinControlAccessiblePeer::Selection(0);
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
		{
			auto S = TWinControlAccessiblePeer::ReadState(0);
			if (!Part)
				return S;
			auto& B = Bar();
			auto [I, Rect] = Find(Part);
			const auto& Band = B.GetBand(I);
			const auto* Toolbar = TBandAccess::BandToolbar(B, Band);
			S.Role = TAccessibleRole::Button;
			S.Name = L"More buttons";
			if (!Band.GetText().empty())
				S.Name += L" " + std::wstring(Band.GetText());
			S.Focusable = S.Focused = false;
			S.Enabled = S.Enabled && Toolbar->GetEnabled();
			S.Expand = TBarAccess::State(*Toolbar)->OverflowPressed ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
			MapWindowPoints(B.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Rect), 2);
			S.Bounds = { double(Rect.left), double(Rect.top), double(Rect.right - Rect.left), double(Rect.bottom - Rect.top) };
			return S;
		}

		void Execute(const TAccessibleRequest& Request) override
		{
			if (!Request.Part)
				return TWinControlAccessiblePeer::Execute(Request);
			auto& B = Bar();
			const auto [I, Rect] = Find(Request.Part);
			const auto State = ReadState(Request.Part);
			if (Request.Operation == TAccessibleOperation::Collapse)
			{
				if (State.Expand == TAccessibleExpandState::Expanded)
					EndMenu();
				return;
			}
			if (Request.Operation != TAccessibleOperation::Invoke && Request.Operation != TAccessibleOperation::Expand)
				throw std::invalid_argument("Unsupported band button operation.");
			if (!State.Enabled || !TNativeAccessibilityAccess::InputAllowed(B))
				throw std::logic_error("The band button cannot accept input.");
			if (State.Expand != TAccessibleExpandState::Expanded)
				CallbackSendMessage(B.GetHandle(), RB_PUSHCHEVRON, I, 0);
		}

	private:
		TCoolBar& Bar() const
		{
			return static_cast<TCoolBar&>(GetControl(0));
		}

		std::pair<std::size_t, RECT> Find(TAccessiblePartId Part) const
		{
			auto& B = Bar();
			for (std::size_t I = 0, N = B.GetBandCount(); I < N; ++I)
				if (B.GetBand(I).GetIdentity() == Part)
					if (const auto Rect = TBandAccess::Chevron(B, I))
						return { I, *Rect };
			throw std::out_of_range("The band button is unavailable.");
		}
	};
}

std::unique_ptr<TAccessiblePeer> TCoolBar::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TCoolBarPeer>(*this);
}

bool TCoolBar::ArrangeHostedChildren(Detail::THostedLayout&)
{
	Detail::TBandAccess::UpdateWidths(*this);
	return true;
}

TCoolBand::TCoolBand(TConstructionKey Key)
	: TComponent(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TCoolBar::StaticIdentity());
		  })
{
}

void TCoolBar::ChildDetached(TControl& Child) noexcept
{
	for (std::size_t I = 0; I < GetBandCount(); ++I)
	{
		auto& Band = GetBand(I);
		if (Band.Control_.GetIdentity() != Child.GetIdentity())
			continue;
		Band.Control_ = {};
		try
		{
			Detail::TBandAccess::Project(*this);
		}
		catch (...)
		{
			Detail::ReportCommandProjectionFailure(
				ExistingSession(GetContext()), std::current_exception(), Detail::TProjectionContext::Reporting, TDeferredFailureSource::Layout);
		}
		break;
	}
}

bool TCoolBar::PresentsChild(const TWinControl& Child) const
{
	for (std::size_t I = 0; I < GetBandCount(); ++I)
	{
		const auto& Band = GetBand(I);
		if (Band.GetControl().Get() == &Child)
			return Band.GetVisible();
	}
	return true;
}

void TCoolBar::ValidateChildParent(const TControl& Child, TWinControl* Parent) const
{
	if (Parent == this && !Detail::TControlAccess::IsWindowed(Child))
		throw std::invalid_argument("A cool bar hosts windowed controls.");
}

TCoolBar::TCoolBar(TConstructionKey Key)
	: TPanel(Key, TNativeKind::CoolBar)
	, Change_(*this)
{
	Detail::TControlInputAccess::SetClickCapture(*this, Detail::TClickCapture::NativeGesture);
	InitializeShowCaption(false);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 50 });
	SetAlign(TAlign::Top);
}

void TControlBar::PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const
{
	Placement.BandPosition = Child.BandPosition_;
}

TControlBar::TControlBar(TConstructionKey Key)
	: TPanel(Key)
	, Move_(*this)
	, Info_(*this)
	, Paint_(*this)
{
	InitializeShowCaption(false);
	SetDockSite(true);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 52 });
}

TEvent<>& TCoolBar::GetOnChange() noexcept
{
	return Change_;
}

TEvent<TBandInfoArgs&>& TControlBar::GetOnBandInfo() noexcept
{
	return Info_;
}

TEvent<TBandMoveArgs&>& TControlBar::GetOnBandMove() noexcept
{
	return Move_;
}

TEvent<TBandPaintArgs&>& TControlBar::GetOnBandPaint() noexcept
{
	return Paint_;
}

TLogicalPoint TControlBar::GetBandPosition(const TControl& Child) const
{
	if (Child.GetParent() != this)
		throw std::invalid_argument("The control must be a child of this control bar.");
	return Child.BandPosition_;
}

void TControlBar::SetBandPosition(TControl& Child, TLogicalPoint Position)
{
	CheckMutable();
	if (Position.X < -1 || Position.Y < -1)
		throw std::invalid_argument("Invalid band coordinates.");
	if (GetBandPosition(Child) == Position)
		return;
	auto Plan = Detail::TLayoutAccess::PrepareChange(Child);
	Plan.Install();
	Child.BandPosition_ = Position;
	Detail::TBandAccess::Refresh(*this);
}

TWinControl::TResizeRedraw TControlBar::GetResizeRedraw() const noexcept
{
	// Bands can be clipped or displaced horizontally. Their rows stay at
	// their authored heights when the tray grows vertically.
	const bool Framed = DrawingStyle_ == TBarDrawingStyle::Normal &&
		(GetBevelOuter() != TPanelBevel::None || GetBevelInner() != TPanelBevel::None || (GetShowCaption() && !GetCaption().empty()));
	return { true, Framed || Paint_.GetBindingKind() != TEventBindingKind::Empty };
}

bool TControlBar::EraseNativeContentBackground(HDC Dc)
{
	const auto Dpi = *GetWindowDpi();
	const bool Flat = DrawingStyle_ == TBarDrawingStyle::Flat;
	if (Flat)
		Detail::TNativeContentAccess::FillBackground(*this, Dc);
	else
		TPanel::EraseNativeContentBackground(Dc);
	const auto Theme = ExistingSession(GetContext())->Themes.Prepare(Dpi, L"REBAR");
	for (std::size_t I = 0; I < GetControlCount(); ++I)
	{
		auto& Child = GetControl(I);
		const auto R = Detail::TBandAccess::Grip(*this, Child);
		if (!R)
			continue;
		TBandPaintArgs Args{ Child, Dc, *R };
		Detail::TCanvasDcScope Save(Dc);
		if (GetMode() == TCreationMode::Runtime)
			Detail::ApplicationCallback(
				[&]
				{
					Paint_.Invoke(Args);
				});
		if (!Args.DrawDefault)
			continue;
		if (Flat)
		{
			Detail::PaintToolbarGrip(Dc, Args.Grip, Detail::DockPalette().CommandBar.ToolbarDefault.Grip, Dpi);
		}
		else if (Theme)
			DrawThemeBackground(Theme->GetHandle(), Dc, RP_GRIPPER, 0, &Args.Grip, nullptr);
		else
			DrawEdge(Dc, &Args.Grip, EDGE_RAISED, BF_RECT);
	}
	return true;
}

void TCoolBar::PresentationChanged(const TPresentationChange& Change)
{
	TPanel::PresentationChanged(Change);
	Detail::TBandAccess::Project(*this);
}

void TCoolBar::ApplyNativeContentColors(const Detail::TNativeContentColors&)
{
	Detail::TBandAccess::Project(*this);
}

TCoolBand& TCoolBar::AddBand()
{
	return Create<TCoolBand>();
}

std::size_t TCoolBar::GetBandCount() const
{
	const auto Count = GetComponentCount();
	std::size_t Bands = 0;
	for (std::size_t I = 0; I < Count; ++I)
		if (GetComponent(I).GetClassIdentity().IsA(TCoolBand::StaticIdentity()))
			++Bands;
	return Bands;
}

TCoolBand& TCoolBar::GetBand(std::size_t Index) const
{
	return static_cast<TCoolBand&>(GetComponent(Detail::TBandAccess::BandPosition(*this, Index)));
}

void TCoolBar::MoveBand(std::size_t From, std::size_t To)
{
	if (From == To)
		return;
	MoveOwnedComponent(GetBand(From), Detail::TBandAccess::BandPosition(*this, To));
	// Move the native band with its child. Reassigning the child between slots hides it and drops keyboard focus.
	if (HandleAllocated() && !Updating_)
	{
		Detail::TBandAccess::TUpdate Update(*this);
		if (!SendMessageW(GetHandle(), RB_MOVEBAND, From, To))
			NativeError("Move rebar band");
	}
	Detail::TBandAccess::Project(*this);
	if (GetMode() == TCreationMode::Runtime)
		Change_.Invoke();
}

void TCoolBar::PrepareOwnedComponentAdoption(TComponent& Child)
{
	if (!Child.GetClassIdentity().IsA(TCoolBand::StaticIdentity()) && !Child.GetClassIdentity().IsA(TWinControl::StaticIdentity()))
		throw std::invalid_argument("A cool bar owns bands and windowed controls.");
}

std::unique_ptr<TComponent::TPreparedOwnershipChange> TCoolBar::PrepareOwnershipChange(const TOwnershipChange& Change)
{
	if (Change.Source == this && Change.Destination == this)
		return {};
	return TPanel::PrepareOwnershipChange(Change);
}

void TCoolBar::OwnedComponentAdded(TComponent& Child) noexcept
{
	if (!Child.GetClassIdentity().IsA(TCoolBand::StaticIdentity()))
		return;
	try
	{
		Detail::TBandAccess::Project(*this);
	}
	catch (...)
	{
		Detail::ReportCommandProjectionFailure(
			ExistingSession(GetContext()), std::current_exception(), Detail::TProjectionContext::Reporting, TDeferredFailureSource::Layout);
	}
}

void TCoolBar::OwnedComponentRemoved(TComponent& Child) noexcept
{
	OwnedComponentAdded(Child);
}

void TCoolBand::SetControl(TComponentRef<TWinControl> Value)
{
	CheckMutable();
	if (Control_.GetIdentity() == Value.GetIdentity())
		return;
	if (Value.GetIdentity() && !Value)
		throw std::invalid_argument("Band control expired.");
	if (Value)
	{
		auto* Bar = static_cast<TCoolBar*>(GetOwner());
		if (!Bar)
			throw std::invalid_argument("A band needs a cool bar owner before assigning a control.");
		CheckRelationship(*Value.Get());
		if (Value.Get()->GetParent() != Bar)
			Value.Get()->SetParent(Bar);
	}
	Detail::TBandAccess::TControlWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

namespace Detail
{
	struct TCoolImagesWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TCoolBar> Bar;
		TComponentRef<TImageList> Before, After;
		TImageMembershipWrite Membership;

		TCoolImagesWrite(TCoolBar& Owner, TComponentRef<TImageList> Images)
			: Bar(Owner)
			, Before(Owner.GetImages())
			, After(Images)
		{
			if (Images.GetIdentity() && (!Images || Images.Get()->GetMode() != Owner.GetMode() || &Images.Get()->GetContext() != &Owner.GetContext()))
				throw std::invalid_argument("Band images require a live image list in the same context and mode.");
			Membership.Bind(Bar.PublishedRef(), std::array{ Before }, std::array{ After });
		}

		bool IsCurrent() const override
		{
			return Bar.Model() && Bar.Model()->GetImages().GetIdentity() == Before.GetIdentity() && Membership.Current();
		}

		void Publish() noexcept override
		{
			Membership.Publish();
			Bar.Model()->Images_ = After;
		}

		void Complete() override
		{
			if (Bar)
				TBandAccess::Project(*Bar.Get());
		}
	};
}

void TCoolBar::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TCoolImagesWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

std::shared_ptr<Detail::TPreparedImageClient> TCoolBar::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};

	struct TRefresh final : Detail::TPreparedImageClient
	{
		TComponentRef<TCoolBar> Bar;
		TComponentRef<TImageList> Images;

		explicit TRefresh(TCoolBar& Owner)
			: Bar(Owner)
			, Images(Owner.GetImages())
		{
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Bar && Bar.Get()->GetImages().Get() == Images.Get();
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
		}

		void Complete() override
		{
			if (Bar)
				Detail::TBandAccess::Project(*Bar.Get());
		}
	};

	return std::make_shared<TRefresh>(*this);
}

void TCoolBand::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("A cool band cannot own components.");
}

struct TControlBar::TPositionWrite final : TPreparedPropertyWrite
{
	TComponentRef<TControlBar> Bar;
	TComponentRef<TControl> Child;
	TLogicalPoint Before, After;
	Detail::TLayoutAccess::TPreparedChange Layout;

	TPositionWrite(TControlBar& Parent, TControl& Target, TLogicalPoint Position)
		: Bar(Parent)
		, Child(Target)
		, Before(Parent.GetBandPosition(Target))
		, After(Position)
		, Layout(Detail::TLayoutAccess::PrepareChange(Target))
	{
	}

	bool IsCurrent() const override
	{
		return Bar && Child && Child.Get()->GetParent() == Bar.Get() && Child.Get()->BandPosition_ == Before && Layout.IsCurrent();
	}

	void Publish() noexcept override
	{
		Layout.Install();
		Child.Get()->BandPosition_ = After;
	}

	void Complete() override
	{
		if (Bar)
			Detail::TBandAccess::Refresh(*Bar.Get());
	}
};

std::vector<TPropertyAssignment> TControlBar::SaveChildPlacement(const TControl& Child) const
{
	const auto Position = GetBandPosition(Child);
	return { { "BandLeft", std::int64_t{ Position.X } }, { "BandTop", std::int64_t{ Position.Y } } };
}

void TControlBar::RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement)
{
	SetBandPosition(
		Child, { static_cast<int>(std::get<std::int64_t>(Placement[0].Value)), static_cast<int>(std::get<std::int64_t>(Placement[1].Value)) });
}

const TClassDescriptor& TControlBar::ChildPlacement()
{
	static const TClassIdentity Identity("TControlBarPlacement", nullptr);
	static const TClassDescriptor Type = []
	{
		auto Coordinate = []<int TLogicalPoint::* Field>(std::string_view Name)
		{
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TControl>(C).BandPosition_.*Field };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& Child = Detail::DescriptorReceiver<TControl>(C);
					auto Position = Child.BandPosition_;
					Position.*Field = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V));
					if (auto* Bar = Detail::TBandAccess::PositioningBar(Child.GetParent()))
						Bar->SetBandPosition(Child, Position);
					else if (Child.IsLoading() && !Child.GetParent())
						Child.BandPosition_ = Position;
					else
						throw std::invalid_argument("Band position requires a control bar parent.");
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					if (Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V)) < -1)
						throw std::out_of_range("Invalid band position.");
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TControl>(C);
				},
				L"Band position in logical units, or -1 to use the child geometry.", {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Child = Detail::DescriptorReceiver<TControl>(C);
					auto* Bar = Detail::TBandAccess::PositioningBar(Child.GetParent());
					if (!Bar)
						throw std::invalid_argument("Band position requires a control bar parent.");
					auto Position = Bar->GetBandPosition(Child);
					Position.*Field = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(Values.front()));
					return std::make_unique<TPositionWrite>(*Bar, Child, Position);
				})
				.WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(Name))
				.WithCompiledWrite(TCompiledFormWrite::Operation)
				.WithCategory(TPropertyCategory::Layout);
		};
		return TClassDescriptor(Identity, nullptr,
			{ Coordinate.template operator()<&TLogicalPoint::X>("BandLeft"), Coordinate.template operator()<&TLogicalPoint::Y>("BandTop") }, {},
			TClassConstruction::Abstract, { { "BandLeft", std::int64_t{ -1 } }, { "BandTop", std::int64_t{ -1 } } });
	}();
	return Type;
}

#include "band_validation.inc"
DCL_BEGIN_COLD_CODE
#include "band_metadata.inc"
DCL_END_COLD_CODE

bool TCoolBar::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == NM_CUSTOMDRAW && Detail::DarkModeEnabled())
	{
		const auto& Draw = *reinterpret_cast<NMCUSTOMDRAW*>(LParam);
		if (Draw.dwDrawStage == CDDS_PREPAINT)
			Detail::TBandAccess::PaintGrips(*this, Draw.hdc);
		Result = CDRF_DODEFAULT;
		return true;
	}
	if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == RBN_CHEVRONPUSHED)
	{
		Result = 0;
		Detail::TBandAccess::PushChevron(*this, *reinterpret_cast<NMREBARCHEVRON*>(LParam));
		return true;
	}
	if (Message == WM_NOTIFY)
		Detail::TBandAccess::Notify(*this, *reinterpret_cast<NMHDR*>(LParam));
	return TPanel::ReflectedQuery(Message, WParam, LParam, Result);
}

bool TCoolBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (const auto Handled = Detail::TBandAccess::Message(*this, GetHandle(), Message, WParam, LParam))
	{
		Result = *Handled;
		return true;
	}

	return TPanel::NativeMessage(Message, WParam, LParam, Result);
}

bool TControlBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (const auto Handled = Detail::TBandAccess::Message(*this, GetHandle(), Message, WParam, LParam))
	{
		Result = *Handled;
		return true;
	}

	return TPanel::NativeMessage(Message, WParam, LParam, Result);
}

int TCompiledFormReads::BandLeft(const TControl& Child)
{
	return static_cast<int>(Child.BandPosition_.X);
}

int TCompiledFormReads::BandTop(const TControl& Child)
{
	return static_cast<int>(Child.BandPosition_.Y);
}

void TCompiledFormWrites::BandLeft(TControl& Child, std::int64_t Value)
{
	Child.BandPosition_.X = Detail::CheckedIntegerCast<int>(Value);
}

void TCompiledFormWrites::BandTop(TControl& Child, std::int64_t Value)
{
	Child.BandPosition_.Y = Detail::CheckedIntegerCast<int>(Value);
}
