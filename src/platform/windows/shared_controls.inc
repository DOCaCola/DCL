namespace Detail
{
	namespace
	{
		constexpr const wchar_t* CursorNames[]{ L"Default", L"None", L"Arrow", L"I-beam", L"Wait", L"Cross", L"Up arrow", L"Size NW-SE",
			L"Size NE-SW", L"Size horizontal", L"Size vertical", L"Size all", L"Unavailable", L"Hand", L"Working", L"Help", L"Pin", L"Person" };
		constexpr const wchar_t* CursorSymbols[]{ L"Default", L"None", L"Arrow", L"IBeam", L"Wait", L"Cross", L"UpArrow", L"SizeNWSE", L"SizeNESW",
			L"SizeHorizontal", L"SizeVertical", L"SizeAll", L"Unavailable", L"Hand", L"Working", L"Help", L"Pin", L"Person" };

		void ValidateCursor(TCursor Value)
		{
			if (static_cast<unsigned>(Value) >= std::size(CursorNames))
				throw std::invalid_argument("Invalid cursor.");
		}

		HCURSOR SystemCursor(TCursor Value)
		{
			const LPCWSTR Ids[]{ IDC_ARROW, nullptr, IDC_ARROW, IDC_IBEAM, IDC_WAIT, IDC_CROSS, IDC_UPARROW, IDC_SIZENWSE, IDC_SIZENESW, IDC_SIZEWE,
				IDC_SIZENS, IDC_SIZEALL, IDC_NO, IDC_HAND, IDC_APPSTARTING, IDC_HELP, IDC_PIN, IDC_PERSON };
			return Value == TCursor::None ? nullptr : LoadCursorW(nullptr, Ids[static_cast<unsigned>(Value)]);
		}

		void EnsureApplicationEvents(TNativeSession& S)
		{
			if (S.ApplicationEventSender)
				return;
			S.ApplicationEventSender = MakeComponent<TComponent>(TConstructionContext(S.Context));
			S.OnHint.emplace(*S.ApplicationEventSender);
			S.OnColorModeChanged.emplace(*S.ApplicationEventSender);
			S.OnShowHint.emplace(*S.ApplicationEventSender);
		}

		void PublishAppHint(TNativeSession& S, std::wstring_view Value)
		{
			if (S.Hint == Value)
				return;
			S.Hint = Value;
			if (S.OnHint)
				S.OnHint->Invoke();
			S.ApplicationEvents.Publish(S, &TApplicationEvents::GetOnHint);
		}

		TPixelBounds HintClientBounds(const TControl& Control)
		{
			if (const auto* Window = TControlAccess::Window(Control))
			{
				RECT Client{};
				if (!GetClientRect(Window->GetHandle(), &Client))
					NativeError("Measure hint client area");
				return { 0, 0, Client.right, Client.bottom };
			}
			const auto Bounds = Control.GetNativeBounds().value();
			return { 0, 0, Bounds.Width, Bounds.Height };
		}

		TPixelPoint HintClientPoint(const TControl& Control, POINT Screen)
		{
			const auto* Window = TControlAccess::Window(Control);
			if (!ScreenToClient((Window ? Window : Control.GetParent())->GetHandle(), &Screen))
				NativeError("Map hint pointer");
			if (!Window)
			{
				const auto Bounds = Control.GetNativeBounds().value();
				Screen.x -= Bounds.Left;
				Screen.y -= Bounds.Top;
			}
			return { Screen.x, Screen.y };
		}

		bool ContainsHintPoint(const TPixelBounds& B, TPixelPoint P)
		{
			return P.X >= B.Left && P.Y >= B.Top && static_cast<int64_t>(P.X) - B.Left < B.Width && static_cast<int64_t>(P.Y) - B.Top < B.Height;
		}

		TPixelPoint HintWindowPosition(const TNativeSession& S)
		{
			if (S.HintArea->ScreenPosition)
				return *S.HintArea->ScreenPosition;
			return { S.HintPoint.x, S.HintPoint.y + MulDiv(18, GetDpiForWindow(S.HintSource), 96) };
		}

		using THintPhase = TNativeSession::THintPhase;

		void HideControlHint(TNativeSession& S) noexcept
		{
			if (S.HintTimer)
				S.Timers->Stop(std::exchange(S.HintTimer, 0));
			if (S.HintPhase == THintPhase::Visible && S.HintWindow)
			{
				TOOLINFOW Tool{ sizeof(Tool) };
				Tool.hwnd = S.HintSource;
				Tool.uId = 1;
				SendMessageW(S.HintWindow, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&Tool));
				SendMessageW(S.HintWindow, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&Tool));
			}
			S.HintPhase = THintPhase::Suppressed;
		}

		void ResetHintTarget(TNativeSession& S) noexcept
		{
			HideControlHint(S);
			S.HintPhase = THintPhase::Waiting;
			S.HintSource = nullptr;
			S.HintTarget = {};
			S.HintInput = {};
			S.HintArea.reset();
			++S.HintRevision;
		}

		void ClearControlHint(TNativeSession& S) noexcept
		{
			S.HintActive = false;
			ResetHintTarget(S);
		}

		void CancelHoverHint(TNativeSession& S)
		{
			if (S.HintSource)
			{
				ClearControlHint(S);
				PublishAppHint(S, {});
			}
		}

		void RefreshHintAtPointer(TNativeSession&, const TControl* Requester);

		void DisplayControlHint(TNativeSession& S, bool Updating)
		{
			const auto Revision = S.HintRevision;
			const auto Target = S.HintTarget;
			if (!Target || !Target.Get()->GetShowHint() || !TControlInputAccess::Eligible(*Target.Get()))
				return;
			const auto Tip = TScreenTipProvider::Resolve(*Target.Get());
			const std::wstring_view Text = S.HintArea->Text;
			std::wstring Short = Tip ? Tip->Body : std::wstring(SplitHint(Text).Short);
			bool Show = true;
			if (S.OnShowHint)
				S.OnShowHint->Invoke(Short, Show);
			if (Show && Target && Revision == S.HintRevision)
				S.ApplicationEvents.Publish(S, &TApplicationEvents::GetOnShowHint, Short, Show);
			if (!Target || Revision != S.HintRevision)
				return;
			if (!Show || Short.empty() || !Target.Get()->GetShowHint())
			{
				if (Updating)
					HideControlHint(S);
				return;
			}
			S.ShortHint = std::move(Short);
			S.HintPhase = THintPhase::Visible;
			if (IsWindowVisible(S.HintSource))
			{
				if (!S.HintWindow)
				{
					S.HintWindow = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, TOOLTIPS_CLASSW, nullptr,
						WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
					if (!S.HintWindow)
						NativeError("Create application hint window");
					AttachPassiveTip(S.HintWindow, &S.HintWindow);
				}
				TOOLINFOW Tool{ sizeof(Tool) };
				Tool.uFlags = TTF_TRACK | TTF_ABSOLUTE;
				Tool.hwnd = S.HintSource;
				Tool.uId = 1;
				Tool.lpszText = S.ShortHint.data();
				const auto Bounds = S.HintArea->ClientBounds;
				const auto Local = HintClientPoint(*Target.Get(), S.HintPoint);
				POINT Origin = S.HintPoint;
				if (!ScreenToClient(S.HintSource, &Origin))
					NativeError("Map hint tool bounds");
				const auto Left = Origin.x - Local.X + Bounds.Left, Top = Origin.y - Local.Y + Bounds.Top;
				Tool.rect = RECT{ Left, Top, Left + Bounds.Width, Top + Bounds.Height };
				if (!Updating && !SendMessageW(S.HintWindow, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&Tool)))
					NativeError("Register control hint");
				const auto* Title = Tip ? Tip->Title.c_str() : L"";
				SendMessageW(S.HintWindow, TTM_SETTITLEW, TTI_NONE, reinterpret_cast<LPARAM>(Title));
				if (!Updating)
					ApplyWindowColorMode(S.HintWindow);
				SetHintWrapWidth(S.HintWindow, S.HintArea->MaxWidth, TDpi(GetDpiForWindow(S.HintWindow)));
				if (Updating)
				{
					SendMessageW(S.HintWindow, TTM_NEWTOOLRECTW, 0, reinterpret_cast<LPARAM>(&Tool));
					SendMessageW(S.HintWindow, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&Tool));
					return;
				}
				const auto Position = HintWindowPosition(S);
				SendMessageW(S.HintWindow, TTM_TRACKPOSITION, 0, MAKELPARAM(Position.X, Position.Y));
				SendMessageW(S.HintWindow, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&Tool));
				if (Revision != S.HintRevision || !Target)
					return;
				S.HintActive = true;
			}
			if (Updating)
				return;
			S.HintTimer = S.Timers->Start({ TComponentRef<TComponent>(*Target.Get()),
											  [](TComponent&, TNativeSession& Session)
											  {
												  HideControlHint(Session);
											  } },
				S.HintHidePause);
		}

		void ShowControlHint(TNativeSession& S)
		{
			if (S.HintPhase != THintPhase::Waiting)
				return;
			if (S.HintTimer)
				S.Timers->Stop(std::exchange(S.HintTimer, 0));
			const auto Revision = S.HintRevision;
			RefreshHintAtPointer(S, nullptr);
			if (S.HintRevision == Revision)
			{
				S.HintPhase = THintPhase::Suppressed;
				DisplayControlHint(S, false);
			}
		}

		void AwaitControlHint(TNativeSession& S, TControl& Target)
		{
			const auto Delay = S.HintDelay;
			const auto Window = S.HintSource;
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_HOVER | TME_LEAVE, Window, static_cast<DWORD>(std::max(1, Delay)) };
			TrackMouseEvent(&Track);
			if (!Target.GetShowHint() || S.HintPhase != THintPhase::Waiting)
				return;
			if (!S.Timers)
				S.Timers = std::make_unique<TTimerService>(S);
			if (S.HintTimer)
				S.Timers->Stop(std::exchange(S.HintTimer, 0));
			if (S.HintActive && Delay == 0)
			{
				ShowControlHint(S);
				return;
			}
			TTimerClient Client{ TComponentRef<TComponent>(Target), [](TComponent&, TNativeSession& Session)
				{
					ShowControlHint(Session);
				} };
			S.HintTimer = Delay ? S.Timers->Start(Client, Delay) : S.Timers->Post(Client);
		}
	} // namespace

	void BeginMenuHelp(TForm& Form)
	{
		const auto Session = ExistingSession(Form.GetContext());
		if (Session->MenuHintOwner.Get() == &Form)
			return;
		const TComponentRef<TForm> Owner(Form);
		Session->MenuHintOwner = Owner;
		ClearControlHint(*Session);
		PublishAppHint(*Session, {});
		if (Owner)
			ApplicationCallback(
				[&]
				{
					Form.GetOnMenuStart().Invoke();
				});
	}

	void EndMenuHelp(TForm& Form)
	{
		const auto Session = ExistingSession(Form.GetContext());
		if (Session->MenuHintOwner.Get() != &Form)
			return;
		const auto Owner = Session->MenuHintOwner;
		Session->MenuHintOwner = {};
		PublishAppHint(*Session, {});
		if (Owner)
			ApplicationCallback(
				[&]
				{
					Form.GetOnMenuComplete().Invoke();
				});
	}

	void SelectMenuHelp(TNativeSession& Session, std::wstring_view Text)
	{
		PublishAppHint(Session, SplitHint(Text).Long);
	}

	struct TSharedControlAccess
	{
		using Layout = TLayoutAccess;
		using Kind = Layout::TWriteKind;

		template<Kind K>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareLayout(
			TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			return Layout::PrepareWrite(DescriptorReceiver<TControl>(C), K, Values);
		}

		template<auto Member>
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			auto& Control = DescriptorReceiver<TControl>(C);
			auto& Field = Control.*Member;
			using V = std::remove_reference_t<decltype(Field)>;
			if constexpr (std::is_enum_v<V>)
				return std::make_unique<TPreparedStoredField<V>>(C, Field, static_cast<V>(std::get<std::int64_t>(Values.front())));
			else
				return std::make_unique<TPreparedStoredField<V>>(C, Field, std::get<V>(Values.front()));
		}

		static void HintChanged(TComponent& Target)
		{
			auto& Control = static_cast<TControl&>(Target);
			TNativeAccessibilityAccess::UpdateAnnotations(Control);
			TAccessibilityAccess::Changed(Control, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		}

		static std::unique_ptr<TPreparedPropertyWrite> PrepareHint(
			TComponent& C, std::span<const TPropertyValue> Before, std::span<const TPropertyValue> After)
		{
			const auto& Type = C.GetClassIdentity();
			if (Type.IsA(TButtonControl::StaticIdentity()))
				return TButtonAccess::PrepareHintWrite(C, Before, After);
			if (Type.IsA(TSpeedButton::StaticIdentity()))
				return TSpeedButtonState::TAppearanceWrite::Prepare<std::wstring>(C, Before, After);
			auto& Control = DescriptorReceiver<TControl>(C);
			return std::make_unique<TPreparedStoredField<std::wstring, HintChanged>>(C, Control.LocalHint_, std::get<std::wstring>(After.front()));
		}

		static std::vector<TPropertyDescriptor> Properties(std::vector<TPropertyDescriptor> Result)
		{
			using C = TControl;
			constexpr auto P = TPropertyRole::PersistentValue;
			std::vector<TPropertyChoice> AnchorChoices, CursorChoices;
			for (int Bits = 0; Bits < 16; ++Bits)
			{
				std::wstring Label;
				const wchar_t* Edges[]{ L"Left", L"Top", L"Right", L"Bottom" };
				for (int I = 0; I < 4; ++I)
					if (Bits & (1 << I))
					{
						if (!Label.empty())
							Label += L", ";
						Label += Edges[I];
					}
				AnchorChoices.push_back({ std::int64_t{ Bits }, Bits ? Label : L"None" });
			}
			for (std::size_t I = 0; I < std::size(CursorNames); ++I)
				CursorChoices.push_back({ static_cast<std::int64_t>(I), CursorSymbols[I], CursorNames[I] });
			Result.push_back(TPropertyDescriptor(
				"Anchors", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<C>(O).GetAnchors());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).SetAnchors(static_cast<TAnchors>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				L"Parent edges to follow during resizing.", AnchorChoices, TReferenceLoadPhase::References, nullptr, PrepareLayout<Kind::Anchors>)
					.WithCategory(TPropertyCategory::Layout)
					.WithSetMembers({ "Left", "Top", "Right", "Bottom" }));
			Result.push_back(TPropertyDescriptor(
				"Cursor", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<C>(O).GetCursor());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).SetCursor(static_cast<TCursor>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				L"Pointer over the control.", CursorChoices, TReferenceLoadPhase::References, nullptr, Prepare<&C::Cursor_>)
					.WithCategory(TPropertyCategory::Appearance));
			Result.push_back(MakeProperty<C, std::int64_t, &C::GetMaxWidth, &C::SetMaxWidth>(
				"MaxWidth", nullptr, P, ValidateLayoutMinimum, L"Maximum logical width. Zero allows any width.", {}, PrepareLayout<Kind::MaxWidth>)
					.WithCategory(TPropertyCategory::Layout));
			Result.push_back(MakeProperty<C, std::int64_t, &C::GetMaxHeight, &C::SetMaxHeight>("MaxHeight", nullptr, P, ValidateLayoutMinimum,
				L"Maximum logical height. Zero allows any height.", {}, PrepareLayout<Kind::MaxHeight>)
					.WithCategory(TPropertyCategory::Layout));
			Result.push_back(MakeProperty<C, std::wstring, &C::GetLocalHint, &C::SetLocalHint>(
				"Hint", nullptr, P,
				[](const TPropertyValue& V)
				{
					TCommandAccess::Text(std::get<std::wstring>(V), false);
				},
				L"Short hover text, optionally followed by a vertical bar and a longer description.", {}, PrepareHint)
					.WithCompiledRead("GetLocalHint")
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior));
			Result.push_back(TPropertyDescriptor(
				"ShowHint", TValueKind::Boolean,
				[](const TComponent& O) -> TPropertyValue
				{
					return TCompiledFormReads::ShowHint(DescriptorReceiver<C>(O));
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).ShowHint_ = std::get<bool>(V);
				},
				nullptr, P, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				L"Local hint visibility when ParentShowHint is off.", {}, TReferenceLoadPhase::References, nullptr, Prepare<&C::ShowHint_>)
					.WithCompiledRead("Dcl::TCompiledFormReads::ShowHint")
					.WithCategory(TPropertyCategory::Behavior));
			Result.push_back(MakeProperty<C, bool, &C::GetParentShowHint, &C::SetParentShowHint>(
				"ParentShowHint", nullptr, P, nullptr, L"Use the visual parent's hint visibility.", {}, Prepare<&C::ParentShowHint_>)
					.WithCategory(TPropertyCategory::Behavior));
			return Result;
		}

		struct THintVisibilityWrite : TPreparedPropertyWrite
		{
			TComponentRef<TControl> Target;
			bool OldShow, OldParent, Show, Parent;

			THintVisibilityWrite(TControl& C, std::span<const TPropertyValue> V)
				: Target(C)
				, OldShow(C.ShowHint_)
				, OldParent(C.ParentShowHint_)
				, Show(std::get<bool>(V[0]))
				, Parent(std::get<bool>(V[1]))
			{
			}

			bool IsCurrent() const override
			{
				return Target && Target.Get()->ShowHint_ == OldShow && Target.Get()->ParentShowHint_ == OldParent;
			}

			void Publish() noexcept override
			{
				Target.Get()->ShowHint_ = Show;
				Target.Get()->ParentShowHint_ = Parent;
			}

			void Complete() override
			{
				if (auto Session = ExistingSession(Target.Get()->GetContext()))
					CancelAutomaticHint(*Session, *Target.Get());
			}
		};

		static TPropertyGroupDescriptor HintVisibility()
		{
			constexpr std::array<std::string_view, 2> Members{ "ShowHint", "ParentShowHint" };
			return PreparedControlGroup<THintVisibilityWrite, TControl>(
				"HintVisibility", Members, [](std::span<const TPropertyValue>) {},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> Values, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "ShowHint") != Keys.end() && std::ranges::find(Keys, "ParentShowHint") == Keys.end())
						Values[1] = false;
				});
		}

		static void ChangeLayout(TControl& C, Kind Property, int V)
		{
			auto Plan = Layout::PrepareChange(C);
			Plan.Install();
			Layout::PublishValue(C, Property, V);
			Layout::ChangeAlignment(C);
		}
		enum class THintQuery
		{
			Move,
			Hover,
			Refresh
		};

		static void UpdateHint(TWinControl& Input, TNativeSession& S, HWND Window, POINT Point, THintQuery Query)
		{
			if (S.MenuHintOwner)
				return;
			POINT Screen = Point;
			if (!ClientToScreen(Window, &Screen))
				NativeError("Map hint screen position");
			if (Window != Input.GetHandle())
			{
				Point = Screen;
				if (!ScreenToClient(Input.GetHandle(), &Point))
					NativeError("Map hint input position");
			}
			const bool SameInput = S.HintSource == Window;
			const bool Moved = !SameInput || Screen.x != S.HintPoint.x || Screen.y != S.HintPoint.y;
			const TComponentRef<TWinControl> Source(Input);
			TControl* Target = &Input;
			if (TGraphicAccess::HasChildren(Input))
			{
				if (const auto Hit = TGraphicAccess::HitTest(Input, { Point.x, Point.y }, false))
					Target = Hit.Get();
			}
			const auto* HitTarget = Target;
			TComponentRef<TAction> Action;
			const bool NewItem = Target->UpdateHintAction({ Point.x, Point.y }, Action);
			std::optional<TControlHint> Area;
			bool NativeTip = false;
			while (Target)
			{
				const auto Client = Target == &Input ? TPixelPoint{ Point.x, Point.y } : HintClientPoint(*Target, Screen);
				if (Target == &Input)
				{
					if (const auto& Owner = TNativeControlOwnerAccess::State(Input))
						Area = Owner->NativeHintAt(Client);
				}
				NativeTip = Area.has_value();
				const bool SameTip = NativeTip ? (S.HintPhase == THintPhase::Native && Area == S.HintArea) : S.HintPhase != THintPhase::Native;
				if (SameInput && SameTip && Target == S.HintTarget.Get() && !NewItem && Query != THintQuery::Refresh &&
					ContainsHintPoint(S.HintArea->ClientBounds, Client))
				{
					S.HintPoint = Screen;
					if (Query == THintQuery::Hover)
						ShowControlHint(S);
					else if (Moved && S.HintPhase == THintPhase::Waiting)
						AwaitControlHint(S, *Target);
					return;
				}
				if (!Target->HintAvailable())
				{
					Target = nullptr;
					break;
				}
				const TComponentRef<TControl> Live(*Target);
				const auto Revision = S.HintRevision;
				if (!NativeTip)
				{
					if (Target->GetShowHint())
						Area = Target->GetHintAt(Client);
					else if (Target == HitTarget && Action)
						Area = TControlHint{ std::wstring(Action.Get()->GetHint()), HintClientBounds(*Target) };
					else if (!Target->GetHint().empty())
						Area = TControlHint{ std::wstring(Target->GetHint()), HintClientBounds(*Target) };
				}
				if (!Live || !Source || Revision != S.HintRevision)
					return;
				if (!Area && TScreenTipProvider::Resolve(*Target))
					Area = TControlHint{ {}, HintClientBounds(*Target) };
				if (Area && ContainsHintPoint(Area->ClientBounds, Client))
					break;
				Area.reset();
				Target = Target->GetParent();
			}
			S.HintPoint = Screen;
			if (SameInput && !NewItem && Target == S.HintTarget.Get() && Area == S.HintArea && NativeTip == (S.HintPhase == THintPhase::Native))
				return;
			if (Query == THintQuery::Refresh && SameInput && !NewItem && !NativeTip && Area && Target == S.HintTarget.Get() &&
				(S.HintPhase == THintPhase::Visible || S.HintPhase == THintPhase::Suppressed) &&
				(!S.HintArea->Key || !Area->Key || S.HintArea->Key == Area->Key) &&
				ContainsHintPoint(S.HintArea->ClientBounds, HintClientPoint(*Target, Screen)))
			{
				S.HintArea = std::move(Area);
				const auto Revision = ++S.HintRevision;
				const std::wstring_view Hint = Target == HitTarget && Action ? Action.Get()->GetHint() : std::wstring_view(S.HintArea->Text);
				PublishAppHint(S, SplitHint(Hint).Long);
				if (Revision == S.HintRevision && S.HintPhase == THintPhase::Visible)
					DisplayControlHint(S, true);
				return;
			}
			if (Target && Target->GetShowHint())
				ResetHintTarget(S);
			else
				ClearControlHint(S);
			S.HintInput = Source;
			S.HintSource = Window;
			if (!Target)
			{
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window, 0 };
				TrackMouseEvent(&Track);
				PublishAppHint(S, {});
				return;
			}
			S.HintTarget = TComponentRef<TControl>(*Target);
			S.HintArea = std::move(Area);
			S.HintDelay = S.HintActive ? S.HintShortPause : S.HintPause;
			if (NativeTip)
			{
				S.HintPhase = THintPhase::Native;
				TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window, 0 };
				TrackMouseEvent(&Track);
				PublishAppHint(S, S.HintArea->Text);
				return;
			}
			const auto Revision = S.HintRevision;
			const std::wstring_view Hint = Target == HitTarget && Action ? Action.Get()->GetHint() : std::wstring_view(S.HintArea->Text);
			PublishAppHint(S, SplitHint(Hint).Long);
			if (S.HintRevision == Revision && S.HintTarget)
				AwaitControlHint(S, *S.HintTarget.Get());
		}

		static bool Message(TWinControl& C, TNativeSession& S, HWND Window, UINT Msg, WPARAM W, LPARAM L)
		{
			if (Msg == WM_SETCURSOR && LOWORD(L) == HTCLIENT)
			{
				if (reinterpret_cast<HWND>(W) != Window)
					return false;
				TControl* Source = &C;
				POINT P{};
				if (TGraphicAccess::HasChildren(C) && GetCursorPos(&P) && ScreenToClient(Window, &P))
				{
					if (const auto Hit = TGraphicAccess::HitTest(C, { P.x, P.y }, false))
						Source = Hit.Get();
				}
				auto Cursor = S.ScreenCursor;
				if (Cursor == TCursor::Default)
					Cursor = Source->GetCursor();
				if (Cursor == TCursor::Default && Source != &C)
					Cursor = C.GetCursor();
				if (Cursor == TCursor::Default)
					return false;
				::SetCursor(SystemCursor(Cursor));
				return true;
			}
			if (Msg == WM_MOUSELEAVE && S.HintSource == Window)
			{
				POINT NextPoint{};
				if (S.HintActive && GetCursorPos(&NextPoint))
				{
					const auto Next = WindowFromPoint(NextPoint);
					auto* Control = Next != Window ? TPopupAccess::Source(Next) : nullptr;
					RECT Client{};
					if (Control && &Control->GetContext() == &S.Context && TControlInputAccess::Eligible(*Control) &&
						ScreenToClient(Next, &NextPoint) && GetClientRect(Next, &Client) && PtInRect(&Client, NextPoint))
					{
						UpdateHint(*Control, S, Next, NextPoint, THintQuery::Move);
						return false;
					}
				}
				CancelHoverHint(S);
				return false;
			}
			if (Msg == WM_CANCELMODE || (Msg == WM_ACTIVATEAPP && !W) || CancelsHoverHint(Msg))
			{
				CancelHoverHint(S);
				return false;
			}
			if (Msg != WM_MOUSEMOVE && Msg != WM_MOUSEHOVER)
				return false;
			if (!TControlInputAccess::Eligible(C))
				return false;
			UpdateHint(C, S, Window, { GET_X_LPARAM(L), GET_Y_LPARAM(L) }, Msg == WM_MOUSEHOVER ? THintQuery::Hover : THintQuery::Move);
			return false;
		}
	};

	namespace
	{
		void RefreshHintAtPointer(TNativeSession& S, const TControl* Requester)
		{
			auto* Input = S.HintInput.Get();
			if (!Input)
				return;
			POINT Point = S.HintPoint;
			if (!ScreenToClient(S.HintSource, &Point))
				NativeError("Refresh hint pointer");
			if (Requester)
			{
				const TControl* Current = Input;
				if (TGraphicAccess::HasChildren(*Input))
				{
					const auto Client = HintClientPoint(*Input, S.HintPoint);
					if (const auto Hit = TGraphicAccess::HitTest(*Input, Client, false))
						Current = Hit.Get();
				}
				while (Current && Current != Requester)
					Current = Current->GetParent();
				if (!Current)
					return;
			}
			TSharedControlAccess::UpdateHint(*Input, S, S.HintSource, Point, TSharedControlAccess::THintQuery::Refresh);
		}
	} // namespace

	bool TControlInputAccess::SharedPointer(TWinControl& Control, HWND Window, UINT Message, WPARAM W, LPARAM L)
	{
		switch (Message)
		{
			case WM_MOUSEMOVE:
			case WM_MOUSEHOVER:
			case WM_MOUSELEAVE:
			case WM_CANCELMODE:
			case WM_ACTIVATEAPP:
			case WM_SETCURSOR:
				break;
			default:
				if (!CancelsHoverHint(Message))
					return false;
		}
		if (Control.GetMode() != TCreationMode::Runtime || !Control.IsApplicationReady())
			return false;
		return TSharedControlAccess::Message(Control, *Control.Session_, Window, Message, W, L);
	}
} // namespace Detail

TAnchors TControl::GetAnchors() const
{
	GetContext().CheckThread();
	return Anchors_;
}

void TControl::SetAnchors(TAnchors Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (static_cast<unsigned>(Value) > 15)
		throw std::invalid_argument("Invalid anchors.");
	if (Anchors_ == Value)
		return;
	Detail::TSharedControlAccess::ChangeLayout(*this, Detail::TLayoutAccess::TWriteKind::Anchors, static_cast<int>(Value));
}

int TControl::GetMaxWidth() const
{
	GetContext().CheckThread();
	return MaxWidth_;
}

void TControl::SetMaxWidth(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateSize(Value);
	if (MaxWidth_ == Value)
		return;
	Detail::TSharedControlAccess::ChangeLayout(*this, Detail::TLayoutAccess::TWriteKind::MaxWidth, static_cast<int>(Value));
}

int TControl::GetMaxHeight() const
{
	GetContext().CheckThread();
	return MaxHeight_;
}

void TControl::SetMaxHeight(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ValidateSize(Value);
	if (MaxHeight_ == Value)
		return;
	Detail::TSharedControlAccess::ChangeLayout(*this, Detail::TLayoutAccess::TWriteKind::MaxHeight, static_cast<int>(Value));
}

TCursor TControl::GetCursor() const
{
	GetContext().CheckThread();
	return Cursor_;
}

void TControl::SetCursor(TCursor Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::ValidateCursor(Value);
	Cursor_ = Value;
}

bool TControl::GetShowHint() const
{
	GetContext().CheckThread();
	return ParentShowHint_ && Parent_ ? Parent_->GetShowHint() : ShowHint_;
}

void TControl::SetShowHint(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ShowHint_ = Value;
	ParentShowHint_ = false;
	if (auto Session = ExistingSession(GetContext()))
		Detail::CancelAutomaticHint(*Session, *this);
}

bool TControl::GetParentShowHint() const
{
	GetContext().CheckThread();
	return ParentShowHint_;
}

void TControl::SetParentShowHint(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	ParentShowHint_ = Value;
	if (auto Session = ExistingSession(GetContext()))
		Detail::CancelAutomaticHint(*Session, *this);
}

std::optional<TControlHint> TControl::GetHintAt(TPixelPoint) const
{
	const auto Text = GetHint();
	if (Text.empty())
		return std::nullopt;
	return TControlHint{ std::wstring(Text), Detail::HintClientBounds(*this) };
}

void TControl::RefreshHint()
{
	TDispatchScope Dispatch(GetContext());
	if (const auto Session = ExistingSession(GetContext()))
		Detail::RefreshHintAtPointer(*Session, this);
}

std::wstring_view TControl::GetHint() const
{
	GetContext().CheckThread();
	return GetLocalHint();
}

void TControl::SetHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	SetLocalHint(Value);
}

std::wstring_view TControl::GetLocalHint() const
{
	GetContext().CheckThread();
	return LocalHint_;
}

void TControl::SetLocalHint(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	if (LocalHint_ == Value)
		return;
	LocalHint_ = Value;
	Detail::TSharedControlAccess::HintChanged(*this);
}

int TApplication::GetHintPause() const
{
	Context_.CheckThread();
	return Session_->HintPause;
}

void TApplication::SetHintPause(int Value)
{
	Context_.CheckThread();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	Session_->HintPause = Value;
}

int TApplication::GetHintHidePause() const
{
	Context_.CheckThread();
	return Session_->HintHidePause;
}

void TApplication::SetHintHidePause(int Value)
{
	Context_.CheckThread();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	Session_->HintHidePause = Value;
}

int TApplication::GetHintShortPause() const
{
	Context_.CheckThread();
	return Session_->HintShortPause;
}

void TApplication::SetHintShortPause(int Value)
{
	Context_.CheckThread();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	Session_->HintShortPause = Value;
}

std::wstring_view TApplication::GetHint() const
{
	Context_.CheckThread();
	return Session_->Hint;
}

TEvent<>& TApplication::GetOnHint()
{
	Context_.CheckThread();
	Detail::EnsureApplicationEvents(*Session_);
	return *Session_->OnHint;
}

TEvent<std::wstring&, bool&>& TApplication::GetOnShowHint()
{
	Context_.CheckThread();
	Detail::EnsureApplicationEvents(*Session_);
	return *Session_->OnShowHint;
}

TScreen& TApplication::GetScreen() const
{
	Context_.CheckThread();
	return Session_->Screen;
}

TCursor TScreen::GetCursor() const
{
	Session_.Context.CheckThread();
	return Session_.ScreenCursor;
}

void TScreen::SetCursor(TCursor Value)
{
	Session_.Context.CheckThread();
	Detail::ValidateCursor(Value);
	if (Session_.ScreenCursor == Value)
		return;
	if (Session_.ScreenCursor == TCursor::Default)
		Session_.CursorBeforeOverride = ::GetCursor();
	Session_.ScreenCursor = Value;
	if (Value != TCursor::Default)
	{
		::SetCursor(Detail::SystemCursor(Value));
		return;
	}
	::SetCursor(std::exchange(Session_.CursorBeforeOverride, nullptr));
	POINT P{};
	if (GetCursorPos(&P))
	{
		const auto Window = WindowFromPoint(P);
		if (Window && GetWindowThreadProcessId(Window, nullptr) == Session_.ThreadId)
			if (auto* Control = Detail::TPopupAccess::Source(Window); Control && &Control->GetContext() == &Session_.Context)
				SendMessageW(Window, WM_SETCURSOR, reinterpret_cast<WPARAM>(Window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
	}
}

void TCompiledFormWrites::HintVisibility(TControl& Control, bool ShowHint, bool ParentShowHint)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ ShowHint, ParentShowHint };
	TSharedControlAccess::THintVisibilityWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

bool TCompiledFormReads::ShowHint(const TControl& Control)
{
	Control.GetContext().CheckThread();
	return Control.ShowHint_;
}
