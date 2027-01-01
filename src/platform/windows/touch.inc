namespace Detail
{
	template<class C, auto Slot>
	std::unique_ptr<TPreparedPropertyWrite> PrepareGestureNumber(
		TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& Target = DescriptorReceiver<C>(O);
		return std::make_unique<TPreparedStoredField<int>>(Target, Target.*Slot, CheckedIntegerCast<int>(std::get<std::int64_t>(Values.front())));
	}

	template<int Low, int High>
	void GestureRange(const TPropertyValue& V)
	{
		const auto N = std::get<std::int64_t>(V);
		if (N < Low || N > High)
			throw std::invalid_argument("Gesture value is outside its supported range.");
	}

	void CheckGestureId(const TPropertyValue& V)
	{
		GestureRange<-512, 34>(V);
		if (!std::get<std::int64_t>(V))
			throw std::invalid_argument("A gesture assignment needs a gesture ID.");
	}

	struct TGestureAccess
	{
		static std::optional<LRESULT> InteractiveMessage(TWinControl&, HWND, UINT, LPARAM);

		template<auto Slot, auto Setter, int Max>
		static TPropertyDescriptor Mask(const char* Name, const wchar_t* Description, std::initializer_list<std::string_view> Names)
		{
			using E = std::remove_cvref_t<decltype(std::declval<TTouchManager>().*Slot)>;
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<TControl>(C).GetTouch().*Slot);
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					(DescriptorReceiver<TControl>(C).GetTouch().*Setter)(static_cast<E>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, GestureRange<0, Max>, nullptr,
				[](TComponent& C)
				{
					(void)DescriptorReceiver<TControl>(C);
				},
				Description, {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TPreparedStoredField<E>>(
						C, DescriptorReceiver<TControl>(C).GetTouch().*Slot, static_cast<E>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::NamedSet))
				.WithSetMembers(Names);
		}

		struct TTabletWrite : TPreparedPropertyWrite
		{
			TComponentRef<TControl> Control;
			TTabletOptions OldOptions, NewOptions;
			bool OldParent, NewParent;

			TTabletWrite(TControl& C, std::span<const TPropertyValue> V)
				: Control(C)
				, OldOptions(C.Touch.Tablet_)
				, NewOptions(static_cast<TTabletOptions>(std::get<std::int64_t>(V[0])))
				, OldParent(C.Touch.ParentTablet_)
				, NewParent(std::get<bool>(V[1]))
			{
			}

			bool IsCurrent() const override
			{
				return Control && Control.Get()->Touch.Tablet_ == OldOptions && Control.Get()->Touch.ParentTablet_ == OldParent;
			}

			void Publish() noexcept override
			{
				auto& T = Control.Get()->GetTouch();
				T.Tablet_ = NewOptions;
				T.ParentTablet_ = NewParent;
			}

			void Complete() override
			{
			}
		};

		static TPropertyGroupDescriptor TabletGroup()
		{
			return PreparedControlGroup<TTabletWrite, TControl>(
				"TabletSettings", std::array<std::string_view, 2>{ "TabletOptions", "ParentTabletOptions" }, [](std::span<const TPropertyValue>) {},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "TabletOptions") != Keys.end() && std::ranges::find(Keys, "ParentTabletOptions") == Keys.end())
						V[1] = false;
				});
		}

		static std::vector<TPropertyDescriptor> Properties(std::vector<TPropertyDescriptor> P)
		{
			using T = TTouchManager;
			P.push_back(Mask<&T::Interactive_, &T::SetInteractiveGestures, 31>("InteractiveGestures",
				L"Touch gestures: zoom, pan, rotate, two-finger tap and press-and-tap.", { "Zoom", "Pan", "Rotate", "TwoFingerTap", "PressAndTap" })
					.WithCompiledRead("GetTouch().GetInteractiveGestures")
					.WithCompiledWrite(TCompiledFormWrite::Operation));
			P.push_back(Mask<&T::Options_, &T::SetInteractiveGestureOptions, 31>("InteractiveGestureOptions",
				L"Single-finger pan axes, inertia, gutter and parent passthrough.",
				{ "PanSingleFingerHorizontal", "PanSingleFingerVertical", "PanInertia", "PanGutter", "ParentPassthrough" })
					.WithCompiledRead("GetTouch().GetInteractiveGestureOptions")
					.WithCompiledWrite(TCompiledFormWrite::Operation));
			P.push_back(Mask<&T::Tablet_, &T::SetTabletOptions, 511>("TabletOptions", L"Local pen feedback, touch and flick options.",
				{ "PressAndHold", "PenTapFeedback", "PenBarrelFeedback", "TouchUIForceOn", "TouchUIForceOff", "TouchSwitch", "Flicks",
					"SmoothScrolling", "FlickFallbackKeys" })
					.WithCompiledRead("GetTouch().GetLocalTabletOptions"));
			auto Receiver = +[](TComponent& C)
			{
				(void)DescriptorReceiver<TControl>(C);
			};
			P.emplace_back(
				"ParentTabletOptions", TValueKind::Boolean,
				+[](const TComponent& C) -> TPropertyValue
				{
					return DescriptorReceiver<TControl>(C).Touch.ParentTabletOptions;
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					DescriptorReceiver<TControl>(C).Touch.ParentTabletOptions = std::get<bool>(V);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Inherit tablet options from the visual parent.",
				std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TPreparedStoredField<bool>>(
						C, DescriptorReceiver<TControl>(C).GetTouch().ParentTablet_, std::get<bool>(V.front()));
				});
			std::move(P.back()).WithCompiledRead("GetTouch().GetParentTabletOptions");
			P.emplace_back(
				"GestureManager", TValueKind::ComponentReference,
				+[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(DescriptorReceiver<TControl>(C).Touch.GetGestureManager());
				},
				+[](TComponent& C, const TPropertyValue& V)
				{
					DescriptorReceiver<TControl>(C).Touch.SetGestureManager(StoredReferenceValue<TGestureManager>(V));
				},
				&TGestureManager::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Manager providing stroke gestures and actions for this control.", std::span<const TPropertyChoice>{},
				TReferenceLoadPhase::References, nullptr,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto Ref = StoredReferenceValue<TGestureManager>(V.front());
					ValidateStoredReference(C, Ref);
					return std::make_unique<TPreparedStoredField<TComponentRef<TGestureManager>>>(
						C, DescriptorReceiver<TControl>(C).GetTouch().Manager_, Ref);
				},
				std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
			std::move(P.back()).WithCompiledRead("GetTouch().GetGestureManager");
			std::move(P.back()).WithCompiledWrite(TCompiledFormWrite::Operation);
			return P;
		}
	};
} // namespace Detail

TTouchManager::TTouchManager(TControl& Owner)
	: Owner_(Owner)
	, Event_(Owner)
{
}

TInteractiveGestures TTouchManager::GetInteractiveGestures() const
{
	Owner_.GetContext().CheckThread();
	return Interactive_;
}

void TTouchManager::SetInteractiveGestures(TInteractiveGestures Value)
{
	Owner_.GetContext().CheckThread();
	Detail::GestureRange<0, 31>(static_cast<std::int64_t>(Value));
	Interactive_ = Value;
}

TInteractiveGestureOptions TTouchManager::GetInteractiveGestureOptions() const
{
	Owner_.GetContext().CheckThread();
	return Options_;
}

void TTouchManager::SetInteractiveGestureOptions(TInteractiveGestureOptions Value)
{
	Owner_.GetContext().CheckThread();
	Detail::GestureRange<0, 31>(static_cast<std::int64_t>(Value));
	Options_ = Value;
}

TTabletOptions TTouchManager::GetTabletOptions() const
{
	Owner_.GetContext().CheckThread();
	if (ParentTablet_ && Owner_.GetParent())
		return Owner_.GetParent()->GetTouch().GetTabletOptions();
	return Tablet_;
}

TTabletOptions TTouchManager::GetLocalTabletOptions() const
{
	Owner_.GetContext().CheckThread();
	return Tablet_;
}

void TTouchManager::SetTabletOptions(TTabletOptions Value)
{
	Owner_.GetContext().CheckThread();
	Detail::GestureRange<0, 511>(static_cast<std::int64_t>(Value));
	ParentTablet_ = false;
	Tablet_ = Value;
}

bool TTouchManager::GetParentTabletOptions() const
{
	Owner_.GetContext().CheckThread();
	return ParentTablet_;
}

void TTouchManager::SetParentTabletOptions(bool Value)
{
	Owner_.GetContext().CheckThread();
	ParentTablet_ = Value;
}

TComponentRef<TGestureManager> TTouchManager::GetGestureManager() const
{
	Owner_.GetContext().CheckThread();
	return Manager_;
}

void TTouchManager::SetGestureManager(TComponentRef<TGestureManager> Value)
{
	Owner_.GetContext().CheckThread();
	Detail::ValidateStoredReference(Owner_, Value);
	Manager_ = Value;
}

TGestureBinding::TGestureBinding(TConstructionKey Key)
	: TComponent(Key,
		  [](const TComponent& O)
		  {
			  return O.GetClassIdentity().IsA(TGestureManager::StaticIdentity());
		  })
{
}

const TClassIdentity& TGestureBinding::StaticIdentity()
{
	static const TClassIdentity Id("TGestureBinding", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TGestureBinding::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TControl> TGestureBinding::GetControl() const
{
	return Control_;
}

TComponentRef<TAction> TGestureBinding::GetAction() const
{
	return Action_;
}

int TGestureBinding::GetGestureID() const
{
	return Id_;
}

void TGestureBinding::SetControl(TComponentRef<TControl> V)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, V);
	Control_ = V;
}

void TGestureBinding::SetAction(TComponentRef<TAction> V)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, V);
	Action_ = V;
}

void TGestureBinding::SetGestureID(int V)
{
	CheckMutable();
	Detail::CheckGestureId(std::int64_t{ V });
	Id_ = V;
}

const TClassDescriptor& TGestureBinding::StaticClass()
{
	using C = TGestureBinding;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ Detail::StoredReferenceProperty<C, TControl, &C::GetControl, &C::SetControl,
			  [](C& B) -> auto&
			  {
				  return B.Control_;
			  }>("Control", L"Control receiving the gesture."),
			Detail::StoredReferenceProperty<C, TAction, &C::GetAction, &C::SetAction,
				[](C& B) -> auto&
				{
					return B.Action_;
				}>("Action", L"Action executed for an unhandled gesture."),
			MakeProperty<C, std::int64_t, &C::GetGestureID, &C::SetGestureID>("GestureID", nullptr, TPropertyRole::PersistentValue,
				Detail::CheckGestureId, L"Standard or custom gesture identifier.", {}, Detail::PrepareGestureNumber<C, &C::Id_>) },
		{}, TClassConstruction::Concrete,
		{ { "Control", TComponentRef<TComponent>{} }, { "Action", TComponentRef<TComponent>{} }, { "GestureID", std::int64_t{ 1 } } }, {}, {},
		[](const TClassDescriptor& Owner)
		{
			if (!Owner.IsA(TGestureManager::StaticIdentity()))
				throw std::invalid_argument("A gesture assignment requires a gesture manager owner.");
		});
	return Type;
}

const TClassIdentity& TGestureManager::StaticIdentity()
{
	static const TClassIdentity Id("TGestureManager", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TGestureManager::GetClassIdentity() const
{
	return StaticIdentity();
}

TGestureDefinitions TGestureManager::GetCustomGestures() const
{
	return Definitions_;
}

int TGestureManager::GetSensitivity() const
{
	return Sensitivity_;
}

void TGestureManager::SetCustomGestures(const TGestureDefinitions& V)
{
	CheckMutable();
	ValidateGestureDefinitions(V);
	if (Definitions_ == V)
		return;
	Definitions_ = V;
	Detail::GestureManagerChanged(*this);
}

void TGestureManager::SetSensitivity(int V)
{
	CheckMutable();
	Detail::GestureRange<1, 100>(std::int64_t{ V });
	Sensitivity_ = V;
}

namespace Detail
{
	void GestureAssignments(const TComponentGraphNode& N, const TComponentGraphView& Graph)
	{
		const auto& Definitions = std::get<TGestureDefinitions>(N.GetValue("CustomGestures", "GestureAssignments"));
		std::set<std::pair<std::string_view, int>> Assigned;
		for (auto Id : N.Children)
			Graph.CheckRule(
				[&]
				{
					const auto& B = Graph.Find(Id);
					if (!B.RequireClass("GestureAssignments").IsA(TGestureBinding::StaticIdentity()))
						throw TComponentGraphError(TComponentGraphErrorKind::Ownership, B.Id, "owner", "Gesture managers own gesture assignments.");
					const auto G = static_cast<int>(std::get<std::int64_t>(B.GetValue("GestureID", "GestureAssignments")));
					if (G < 0 && std::ranges::find(Definitions.GetValues(), G, &TGestureDefinition::GestureID) == Definitions.GetValues().end())
						throw TComponentGraphError(TComponentGraphErrorKind::Property, B.Id, "GestureID", "Unknown custom gesture in assignment.");
					const auto Target = B.GetReference("Control", "GestureAssignments");
					if (Target && !Assigned.emplace(*Target, G).second)
						throw TComponentGraphError(TComponentGraphErrorKind::Property, B.Id, "GestureID", "Duplicate gesture for this control.");
				});
	}
} // namespace Detail

const TClassDescriptor& TGestureManager::StaticClass()
{
	using C = TGestureManager;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ MakeProperty<C, TGestureDefinitions, &C::GetCustomGestures, &C::SetCustomGestures>("CustomGestures", nullptr,
			  TPropertyRole::PersistentValue, nullptr, L"Recorded gesture paths and their recognition tolerances.", {},
			  [](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			  {
				  return std::make_unique<Detail::TPreparedStoredField<TGestureDefinitions, Detail::GestureManagerChanged>>(
					  O, Detail::DescriptorReceiver<C>(O).Definitions_, std::get<TGestureDefinitions>(V.front()));
			  })
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::GestureDefinitions)),
			MakeProperty<C, std::int64_t, &C::GetSensitivity, &C::SetSensitivity>("Sensitivity", nullptr, TPropertyRole::PersistentValue,
				Detail::GestureRange<1, 100>, L"Stroke matching sensitivity from 1 to 100.", {}, Detail::PrepareGestureNumber<C, &C::Sensitivity_>)
				.WithCategory(TPropertyCategory::Behavior) },
		{}, TClassConstruction::Concrete, { { "CustomGestures", TGestureDefinitions{} }, { "Sensitivity", std::int64_t{ 80 } } }, {}, {}, nullptr,
		nullptr, Detail::GestureAssignments);
	return Type;
}

namespace
{
	TGestureBinding* GestureBindingFor(TGestureManager& Manager, TControl& Control, int Id, bool RequireAction)
	{
		for (std::size_t I = 0; I < Manager.GetComponentCount(); ++I)
		{
			auto& Child = Manager.GetComponent(I);
			if (!Child.GetClassIdentity().IsA(TGestureBinding::StaticIdentity()))
				continue;
			auto& Binding = static_cast<TGestureBinding&>(Child);
			if (Binding.GetControl().Get() == &Control && Binding.GetGestureID() == Id && (!RequireAction || Binding.GetAction()))
				return &Binding;
		}
		return nullptr;
	}
}

TGestureBinding& TGestureManager::AssignGesture(TControl& Control, int Id, TAction* Action)
{
	CheckMutable();
	Detail::CheckGestureId(std::int64_t{ Id });
	if (Id < 0 && std::ranges::find(Definitions_.GetValues(), Id, &TGestureDefinition::GestureID) == Definitions_.GetValues().end())
		throw std::invalid_argument("The custom gesture is absent from the manager.");
	TComponentRef<TAction> Ref;
	if (Action)
		Ref = TComponentRef<TAction>(*Action);
	Detail::ValidateStoredReference(*this, Ref);
	Control.Touch.SetGestureManager(TComponentRef<TGestureManager>(*this));
	if (auto* Existing = GestureBindingFor(*this, Control, Id, false))
	{
		Existing->SetAction(Ref);
		return *Existing;
	}
	auto& B = Create<TGestureBinding>();
	B.SetControl(TComponentRef<TControl>(Control));
	B.SetGestureID(Id);
	B.SetAction(Ref);
	return B;
}

bool TGestureManager::Dispatch(TControl& C, const TGestureEventInfo& Info)
{
	if (C.GetMode() != TCreationMode::Runtime || C.Touch.GetGestureManager().Get() != this)
		return false;
	const TComponentRef<TGestureManager> Self(*this);
	const TComponentRef<TControl> Source(C);
	bool Handled = false;
	C.GetOnGesture().Invoke(Info, Handled);
	if (Handled || !Self || !Source)
		return true;
	if (C.Touch.GetGestureManager().Get() != this)
		return false;
	if (auto* Binding = GestureBindingFor(*this, C, Info.GestureID, true))
		return Binding->GetAction().Get()->Execute();
	return false;
}

bool TGestureManager::ProcessStroke(TControl& C, std::span<const TGesturePoint> Path)
{
	const int Id = Recognize(C, Path);
	return Id && Dispatch(C, { Id, Path.back() });
}

namespace Detail
{
	namespace
	{
		TControl& GestureHit(TWinControl& Window, POINT P)
		{
			if (TGraphicAccess::HasChildren(Window))
			{
				if (auto Hit = TGraphicAccess::HitTest(Window, { P.x, P.y }, true))
					return *Hit.Get();
			}
			return Window;
		}

		TGesturePoint GestureClient(TControl& Target, POINT Screen)
		{
			auto* Native = TControlAccess::Window(Target);
			ScreenToClient((Native ? Native : Target.GetParent())->GetHandle(), &Screen);
			if (!Native)
			{
				const auto Bounds = Target.GetNativeBounds().value();
				Screen.x -= Bounds.Left;
				Screen.y -= Bounds.Top;
			}
			return { Screen.x, Screen.y };
		}

		TControl* InteractiveReceiver(TControl& Hit, unsigned Flag)
		{
			for (auto* C = &Hit; C; C = C->GetParent())
			{
				if (static_cast<unsigned>(C->GetTouch().GetInteractiveGestures()) & Flag)
					return C;
				if (!(static_cast<unsigned>(C->GetTouch().GetInteractiveGestureOptions()) & 16))
					break;
			}
			return nullptr;
		}

		void ConfigureGestures(HWND Window, TControl& Hit)
		{
			std::array<GESTURECONFIG, 5> Config{};
			for (unsigned I = 0; I < Config.size(); ++I)
			{
				auto& G = Config[I];
				G.dwID = GID_ZOOM + I;
				auto* Target = InteractiveReceiver(Hit, 1u << I);
				G.dwWant = Target ? 1 : 0;
				G.dwBlock = Target ? 0 : 1;
				if (Target && G.dwID == GID_PAN)
				{
					const auto Options = static_cast<unsigned>(Target->GetTouch().GetInteractiveGestureOptions());
					constexpr DWORD Bits[]{ GC_PAN_WITH_SINGLE_FINGER_HORIZONTALLY, GC_PAN_WITH_SINGLE_FINGER_VERTICALLY, GC_PAN_WITH_INERTIA,
						GC_PAN_WITH_GUTTER };
					for (unsigned J = 0; J < std::size(Bits); ++J)
						((Options & (1u << J)) ? G.dwWant : G.dwBlock) |= Bits[J];
				}
			}
			if (!SetGestureConfig(Window, 0, static_cast<UINT>(Config.size()), Config.data(), sizeof(GESTURECONFIG)))
				NativeError("Configure interactive gestures");
		}
	} // namespace

	std::optional<LRESULT> TGestureAccess::InteractiveMessage(TWinControl& C, HWND Window, UINT Msg, LPARAM L)
	{
		auto& T = C.GetTouch();
		if (Msg == WM_GESTURENOTIFY)
		{
			const auto& G = *reinterpret_cast<const GESTURENOTIFYSTRUCT*>(L);
			POINT P{ G.ptsLocation.x, G.ptsLocation.y };
			ScreenToClient(Window, &P);
			auto& Target = GestureHit(C, P);
			T.InteractiveTarget_ = TComponentRef<TControl>(Target);
			ConfigureGestures(Window, Target);
			return 0;
		}
		if (Msg == WM_GESTURE)
		{
			auto Handle = reinterpret_cast<HGESTUREINFO>(L);
			GESTUREINFO G{ sizeof(G) };
			if (!GetGestureInfo(Handle, &G))
				return {};
			if (G.dwID == GID_END)
				T.InteractiveTarget_ = {};
			if (G.dwID < GID_ZOOM || G.dwID > GID_PRESSANDTAP || !T.InteractiveTarget_)
				return {};
			auto* Target = InteractiveReceiver(*T.InteractiveTarget_.Get(), 1u << (G.dwID - GID_ZOOM));
			if (!Target)
				return {};

			struct TRelease
			{
				HGESTUREINFO Handle;

				~TRelease()
				{
					if (Handle)
						CloseGestureInfoHandle(Handle);
				}
			} Release{ Handle };

			const auto Info = DecodeGesture(G, GestureClient(*Target, { G.ptsLocation.x, G.ptsLocation.y }));
			const TComponentRef<TWinControl> Source(C);
			bool Handled = false;
			Target->GetOnGesture().Invoke(Info, Handled);
			if (Handled || !Source || Source.Get()->GetHandle() != Window)
				return 0;
			Release.Handle = nullptr;
			return {};
		}
		if (Msg == WM_TABLET_QUERYSYSTEMGESTURESTATUS)
		{
			POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			ScreenToClient(Window, &P);
			auto Options = static_cast<unsigned>(GestureHit(C, P).GetTouch().GetTabletOptions());
			constexpr DWORD Disable[]{ TABLET_DISABLE_PRESSANDHOLD, TABLET_DISABLE_PENTAPFEEDBACK, TABLET_DISABLE_PENBARRELFEEDBACK,
				TABLET_DISABLE_TOUCHUIFORCEON, TABLET_DISABLE_TOUCHUIFORCEOFF, TABLET_DISABLE_TOUCHSWITCH, TABLET_DISABLE_FLICKS,
				TABLET_DISABLE_SMOOTHSCROLLING, TABLET_DISABLE_FLICKFALLBACKKEYS };
			DWORD Result = 0;
			for (unsigned I = 0; I < std::size(Disable); ++I)
				if (!(Options & (1u << I)))
					Result |= Disable[I];
			return Result;
		}
		return {};
	}

	struct TStrokeInput
	{
		static const TStrokeInput* Get(const TUiContext& Context) noexcept
		{
			return Context.StrokeInput_;
		}

		void Install(TUiContext& Context) const noexcept
		{
			Context.StrokeInput_ = this;
		}

		virtual void MouseMessage(TWinControl&, HWND, UINT, WPARAM, LPARAM) const = 0;
	};

	struct TGestureStroke
	{
		TComponentRef<TControl> TargetControl;
		std::vector<TGesturePoint> Points;

		class TInput final : public TStrokeInput
		{
			void MouseMessage(TWinControl& Host, HWND Window, UINT Message, WPARAM Keys, LPARAM Position) const override
			{
				auto& Stroke = Host.GetTouch().Stroke_;
				switch (Message)
				{
					case WM_LBUTTONDOWN:
					{
						Stroke.reset();
						auto& Target = GestureHit(Host, { GET_X_LPARAM(Position), GET_Y_LPARAM(Position) });
						if (!Target.GetTouch().GetGestureManager())
							return;
						Stroke = std::make_shared<TGestureStroke>();
						Stroke->TargetControl = TComponentRef<TControl>(Target);
						break;
					}
					case WM_CANCELMODE:
					case WM_CAPTURECHANGED:
					case WM_NCDESTROY:
						Stroke.reset();
						return;
					case WM_MOUSEMOVE:
						if (!(Keys & MK_LBUTTON))
							return;
						break;
					case WM_LBUTTONUP:
						break;
					default:
						return;
				}
				if (!Stroke || !Stroke->TargetControl)
					return;
				auto& Target = *Stroke->TargetControl.Get();
				POINT P{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
				ClientToScreen(Window, &P);
				const auto Point = GestureClient(Target, P);
				if (Stroke->Points.empty() || Stroke->Points.back() != Point)
					Stroke->Points.push_back(Point);
				if (Message == WM_LBUTTONUP)
				{
					const auto Completed = std::move(Stroke);
					if (auto* Manager = Target.GetTouch().GetGestureManager().Get())
						Manager->ProcessStroke(Target, Completed->Points);
				}
			}
		};
	};
} // namespace Detail

TGestureManager::TGestureManager(TConstructionKey Key)
	: TComponent(Key)
{
	static const Detail::TGestureStroke::TInput Input;
	Input.Install(GetContext());
}

std::optional<LRESULT> TTouchManager::NativeMessage(TWinControl& Host, HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
	switch (Message)
	{
		case WM_GESTURENOTIFY:
		case WM_GESTURE:
		case WM_TABLET_QUERYSYSTEMGESTURESTATUS:
			return Detail::TGestureAccess::InteractiveMessage(Host, Window, Message, LParam);
		case WM_LBUTTONDOWN:
		case WM_MOUSEMOVE:
		case WM_LBUTTONUP:
		case WM_CAPTURECHANGED:
		case WM_CANCELMODE:
		case WM_NCDESTROY:
			if (const auto* Input = Detail::TStrokeInput::Get(Host.GetContext()))
				Input->MouseMessage(Host, Window, Message, WParam, LParam);
			break;
	}
	return {};
}

void TCompiledFormWrites::TabletSettings(TControl& Control, std::int64_t TabletOptions, bool ParentTabletOptions)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ TabletOptions, ParentTabletOptions };
	TGestureAccess::TTabletWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::InteractiveGestures(TControl& Control, std::int64_t Value)
{
	Control.GetTouch().SetInteractiveGestures(static_cast<TInteractiveGestures>(Value));
}

void TCompiledFormWrites::InteractiveGestureOptions(TControl& Control, std::int64_t Value)
{
	Control.GetTouch().SetInteractiveGestureOptions(static_cast<TInteractiveGestureOptions>(Value));
}

void TCompiledFormWrites::GestureManager(TControl& Control, TGestureManager& Manager)
{
	Control.GetTouch().SetGestureManager(TComponentRef<TGestureManager>(Manager));
}
