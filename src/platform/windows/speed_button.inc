namespace Detail
{
	namespace
	{
		TSpeedButton* SpeedButtonOf(TControl& Control)
		{
			return Control.GetClassIdentity().IsA(TSpeedButton::StaticIdentity()) ? static_cast<TSpeedButton*>(&Control) : nullptr;
		}

		template<class F>
		void VisitSpeedGroup(const TWinControl* Parent, int Group, F&& Visit)
		{
			if (!Parent || Group <= 0)
				return;
			for (std::size_t I = 0; I < Parent->GetControlCount(); ++I)
				if (auto* Other = SpeedButtonOf(Parent->GetControl(I)); Other && Other->GetGroupIndex() == Group)
					Visit(*Other);
		}
	} // namespace

	struct TSpeedButtonState final : TCommandViewConsumer
	{
		TComponentRef<TSpeedButton> Self;
		std::shared_ptr<TNativeSession> Session;
		TComponentRef<TAction> Action;
		std::shared_ptr<TActionConsumerLink> Link;
		TEvent<> Change;
		std::wstring InstalledCaption;
		bool Flat = false, Down = false, AllowAllUp = false, InstalledDown = false, Dirty = false;
		std::optional<TCommandViewValues> RetiredAt;
		int Group = 0;
		std::uint64_t Revision = 0;

		explicit TSpeedButtonState(TSpeedButton& B)
			: Self(B)
			, Session(TNativeSession::Acquire(B.GetContext()))
			, Change(B)
		{
		}

		TSpeedButton* CommandControl() const noexcept override
		{
			return Self.Get();
		}

		bool UsesAction(TComponentId Id) const override
		{
			return Action.GetIdentity() == Id && Id;
		}

		bool RelatedCommands(const std::shared_ptr<TFormCommands>& C) const override
		{
			return Self && Action.GetIdentity() && ComponentCommandRoot(*Self.Get()) == C->Form.Get();
		}

		void ValidateActionList(const std::shared_ptr<TFormCommands>& C, TActionList* List) const override
		{
			if (RelatedCommands(C) && Action && (List || Self.Get()->GetMode() == TCreationMode::Design) &&
				!IncludesActionList(*C->Form.Get(), List, Action.Get()->GetActionList().Get()))
				throw std::invalid_argument("Speed button action belongs to a different action list.");
		}

		void ValidateActionValue(TAction& A, int, bool Checked, std::span<const TComponentRef<TAction>> Peers) const override
		{
			unsigned Count = 0;
			VisitSpeedGroup(Self.Get()->GetParent(), Group,
				[&](TSpeedButton& Other)
				{
					if ((Other.GetAction().GetIdentity() == A.GetIdentity()
								? Checked
								: !ActionWillUncheck(Peers, Other.GetAction()) && Other.Speed_->EffectiveDown()) &&
						++Count > 1)
						throw std::invalid_argument("Checked action conflicts with a speed button in the same group.");
				});
		}

		bool EffectiveDown() const
		{
			return Group && (Action.GetIdentity() ? (Action ? Action.Get()->GetChecked() : InstalledDown) : Down);
		}

		TCommandViewValues ActionClaim() const override
		{
			return CommandValues();
		}

		TCommandViewValues CommandValues() const override
		{
			const auto* Parent = Self ? Self.Get()->GetParent() : nullptr;
			return { Revision, Self ? TGraphicAccess::ParentGeneration(*Self.Get()) : 0, Parent ? Parent->GetHandle() : nullptr,
				Parent ? TNativeAccessibilityAccess::Generation(*Parent) : 0 };
		}

		const char* PreparationFailure() const noexcept override
		{
			return "Speed button command preparation was superseded.";
		}

		void ReserveCommand(const TPreparedCommandInvalidation&) override
		{
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Speed button command revision exhausted.");
		}

		void PrepareCommandRetirement(const TPreparedCommandInvalidation& Plan) override
		{
			if (Plan.InputMeaning && Self)
				TControlInputAccess::Retire(*Self.Get());
		}

		void InvalidateCommand(const TPreparedCommandInvalidation&, bool) override
		{
			++Revision;
			Dirty = true;
		}

		bool Retired() const
		{
			if (!RetiredAt)
				return false;
			const auto Now = CommandValues();
			return Now.Window == RetiredAt->Window && Now.Native == RetiredAt->Native && Now.Meaning == RetiredAt->Meaning;
		}

		bool HasCommandProjection(const std::shared_ptr<TFormCommands>& C) const override
		{
			return (Dirty || RetiredAt) && RelatedCommands(C);
		}

		void ProjectCommand(const std::shared_ptr<TFormCommands>& C, TCommandViewProjection Mode) override
		{
			if (!Self || (!Dirty && !RetiredAt) || (C && !RelatedCommands(C)))
				return;
			const auto Stamp = CommandValues();
			try
			{
				if (Action)
				{
					InstalledCaption = Action.Get()->GetCaption();
					InstalledDown = Action.Get()->GetChecked();
				}
				Self.Get()->Content_->Redraw();
				RetiredAt.reset();
				Dirty = false;
				TAccessibilityAccess::Changed(*Self.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			}
			catch (...)
			{
				if (Self && CommandValues() == Stamp)
					RetireCommandProjection();
				if (Mode != TCommandViewProjection::Prepared)
					throw;
				ReportCommandProjectionFailure(Session, std::current_exception(), TProjectionContext::Reporting, TDeferredFailureSource::Buttons);
			}
		}

		void RetireCommandProjection(const TPreparedCommandInvalidation* Plan = nullptr) noexcept override
		{
			auto* Button = Self.Get();
			if (!Button)
				return;
			const auto Stamp = CommandValues();
			if (Plan)
			{
				if (!Plan->Affects(*this))
					return;
				const auto Claim = std::find_if(Plan->Claims.begin(), Plan->Claims.end(),
					[&](const auto& Entry)
					{
						return Entry.Owner.lock().get() == this;
					});
				if (Claim == Plan->Claims.end() || Claim->Values.Window != Stamp.Window || Claim->Values.Native != Stamp.Native ||
					Claim->Values.Meaning != Stamp.Meaning)
					return;
			}
			RetiredAt = Stamp;
			TControlInputAccess::Retire(*Button);
			TGraphicAccess::AccessibleAdapter(*Button).reset();
			if (auto* Parent = Button->GetParent())
				TNativeAccessibilityAccess::RetireChildSource(*Parent, { TComponentRef<TComponent>(*Button), 0 });
		}

		bool BindingValid(TComponentRef<TAction> Candidate) const
		{
			auto* A = Candidate.Get();
			if (!A || A->GetMode() != Self.Get()->GetMode())
				return false;
			const auto List = A->GetActionList();
			if (!List)
				return false;
			auto* Root = ComponentCommandRoot(*Self.Get());
			return (!Root || Root->IsLoading() || IncludesActionList(*Root, Root->GetActionList().Get(), List.Get())) &&
				(Self.Get()->GetMode() == TCreationMode::Design || List.Get()->Find(A->GetActionId()).Get() == A);
		}

		static void Activate(TSpeedButton& Button);
		struct TGroupWrite;
		struct TActionWrite;

		struct TAppearanceWrite final : TPreparedPropertyWrite
		{
			std::shared_ptr<TSpeedButtonState> State;
			std::optional<std::wstring> Hint;
			std::optional<bool> Flat;
			TCommandViewValues Stamp;

			TAppearanceWrite(TSpeedButton& B, std::wstring Text)
				: State(B.Speed_)
				, Hint(std::move(Text))
				, Stamp(State->CommandValues())
			{
				TCommandAccess::Text(*Hint, false);
				State->ReserveCommand({});
			}

			TAppearanceWrite(TSpeedButton& B, bool Value)
				: State(B.Speed_)
				, Flat(Value)
				, Stamp(State->CommandValues())
			{
				State->ReserveCommand({});
			}

			bool IsCurrent() const override
			{
				return State->Self && Stamp == State->CommandValues();
			}

			void Publish() noexcept override
			{
				if (Hint)
					State->Self.Get()->LocalHint_.swap(*Hint);
				if (Flat)
					State->Flat = *Flat;
				++State->Revision;
			}

			void Complete() override
			{
				if (Flat)
					State->Self.Get()->Invalidate();
				else if (!State->Action.GetIdentity())
					TAccessibilityAccess::Changed(*State->Self.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
			}

			template<class T>
			static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
			{
				return std::make_unique<TAppearanceWrite>(DescriptorReceiver<TSpeedButton>(C), std::get<T>(V[0]));
			}
		};
	};
} // namespace Detail

namespace Detail
{
	struct TSpeedButtonState::TActionWrite final : TPreparedPropertyWrite
	{
		std::shared_ptr<TSpeedButtonState> State;
		TPreparedActionLink Link;
		TComponentRef<TAction> Candidate;
		TCommandViewValues Stamp;
		TActionViewValue ActionValue;

		explicit TActionWrite(TSpeedButton& B, TComponentRef<TAction> A)
			: State(B.Speed_)
			, Link(B, State->Link, State, A)
			, Candidate(A)
			, Stamp(State->CommandValues())
			, ActionValue(A)
		{
			if (A.GetIdentity() && !State->BindingValid(A))
				throw std::invalid_argument("Speed button requires a current action from its form.");
			if (A)
				B.CheckRelationship(*A.Get());
			const bool Selected = A ? A.Get()->GetChecked() : State->Down;
			if (Selected)
				VisitSpeedGroup(B.GetParent(), State->Group,
					[&](TSpeedButton& Other)
					{
						if (&Other != &B && Other.Speed_->EffectiveDown())
							throw std::invalid_argument("Speed button group already has a selected member.");
					});
			State->ReserveCommand({});
		}

		bool IsCurrent() const override
		{
			if (!State->Self || !Link.Current() || State->CommandValues() != Stamp || !ActionValue.Current() ||
				(Candidate && !State->BindingValid(Candidate)))
				return false;
			if (!(Candidate ? Candidate.Get()->GetChecked() : State->Down))
				return true;
			bool Available = true;
			VisitSpeedGroup(State->Self.Get()->GetParent(), State->Group,
				[&](TSpeedButton& Peer)
				{
					if (&Peer != State->Self.Get() && Peer.GetDown())
						Available = false;
				});
			return Available;
		}

		void Publish() noexcept override
		{
			State->Action = Candidate;
			Link.Publish();
			++State->Revision;
			State->Dirty = true;
		}

		void Complete() override
		{
			State->ProjectCommand({}, TCommandViewProjection::Runtime);
		}
	};

	struct TSpeedButtonState::TGroupWrite final : TPreparedPropertyWrite
	{
		struct TEntry
		{
			std::shared_ptr<TSpeedButtonState> State;
			int Group;
			bool Down, AllUp;
		};

		std::vector<TEntry> Members;
		std::vector<std::pair<std::shared_ptr<TSpeedButtonState>, TCommandViewValues>> Claims;
		TComponentRef<TSpeedButton> Target;
		int Destination;

		TGroupWrite(TSpeedButton& B, int Group, bool Down, bool AllUp, bool SpreadPolicy)
			: Target(B)
			, Destination(Group)
		{
			if (Group < 0 || (!Group && Down))
				throw std::invalid_argument("Down requires a positive speed button group.");
			const auto Add = [&](const std::shared_ptr<TSpeedButtonState>& S, int G, bool D, bool P)
			{
				Claims.emplace_back(S, S->CommandValues());
				if (S->Group == G && S->Down == D && S->AllowAllUp == P)
					return;
				S->ReserveCommand({});
				Members.push_back({ S, G, D, P });
			};
			const auto S = B.Speed_;
			const bool Effective = Group && (S->Action.GetIdentity() ? (S->Action ? S->Action.Get()->GetChecked() : S->InstalledDown) : Down);
			VisitSpeedGroup(B.GetParent(), Group,
				[&](TSpeedButton& Peer)
				{
					if (&Peer == &B)
						return;
					const auto P = Peer.Speed_;
					if (!SpreadPolicy && AllUp != P->AllowAllUp)
						throw std::invalid_argument("Group members must agree on AllowAllUp.");
					if (Effective && P->Action.GetIdentity() && P->EffectiveDown())
						throw std::invalid_argument("A bound speed button occupies the group.");
					Add(P, Group, Down || Effective ? false : P->Down, AllUp);
				});
			Add(S, Group, Down, AllUp);
		}

		bool IsCurrent() const override
		{
			auto* B = Target.Get();
			if (!B)
				return false;
			std::size_t Participants = 1;
			VisitSpeedGroup(B->GetParent(), Destination,
				[&](const TSpeedButton& Other)
				{
					if (&Other != B)
						++Participants;
				});
			return Participants == Claims.size() &&
				std::all_of(Claims.begin(), Claims.end(),
					[](const auto& Claim)
					{
						return Claim.first->Self && Claim.first->CommandValues() == Claim.second;
					});
		}

		void Publish() noexcept override
		{
			for (const auto& E : Members)
			{
				E.State->Group = E.Group;
				E.State->Down = E.Down;
				E.State->AllowAllUp = E.AllUp;
				++E.State->Revision;
			}
		}

		void Complete() override
		{
			for (const auto& E : Members)
				if (auto* B = E.State->Self.Get())
				{
					B->Invalidate();
					TAccessibilityAccess::Changed(*B, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
				}
		}
	};

	void ApplySpeedWrite(TUiContext& Ui, TPreparedPropertyWrite& Write)
	{
		if (!Write.IsCurrent())
			throw std::logic_error("Speed button edit was superseded.");
		TAccessiblePublicationBatch Batch(Ui);
		Write.Publish();
		Write.Complete();
	}

	void TSpeedButtonState::Activate(TSpeedButton& Button)
	{
		TDispatchScope Dispatch(Button.GetContext());
		const auto S = Button.Speed_;
		if (!Button.IsApplicationReady() || Button.GetMode() != TCreationMode::Runtime || !Button.GetVisible() || !Button.GetEnabled() ||
			!TControlInputAccess::Eligible(Button) || S->Retired())
			return;
		const auto A = S->Action;
		if (A.GetIdentity())
		{
			if (!A || !S->BindingValid(A))
				return;
			auto* Root = ComponentCommandRoot(Button);
			const auto Commands = Root ? TCommandAccess::State(*Root) : nullptr;
			if (!Commands)
				return;
			const auto Stamp = S->CommandValues();
			const auto Current = [&]
			{
				return S->Self && S->CommandValues() == Stamp && S->Action.Get() == A.Get() && S->BindingValid(A) && Button.GetEnabled();
			};
			A.Get()->GetActionList().Get()->ExecuteRequest(A.Get()->GetActionId(), true, Commands, Commands->Epoch, Current, {}, true, S->Self);
			return;
		}
		if (S->Group && (!S->Down || S->AllowAllUp))
		{
			bool Occupied = false;
			VisitSpeedGroup(Button.GetParent(), S->Group,
				[&](TSpeedButton& Peer)
				{
					if (&Peer != &Button && Peer.GetAction().GetIdentity() && Peer.Speed_->EffectiveDown())
						Occupied = true;
				});
			if (Occupied)
				return;
			Button.SetLocalDown(!S->Down);
			if (!S->Self)
				return;
			const auto Stamp = S->CommandValues();
			ApplicationCallback(
				[&]
				{
					S->Change.Invoke();
				});
			if (!S->Self || S->CommandValues() != Stamp || S->Action.GetIdentity() || !Button.GetEnabled())
				return;
		}
		ApplicationCallback(
			[&]
			{
				Button.GetOnClick().Invoke();
			});
	}

	void ActivateSpeedButton(TSpeedButton& Button)
	{
		TSpeedButtonState::Activate(Button);
	}
} // namespace Detail

TSpeedButton::TSpeedButton(TConstructionKey Key)
	: TGraphicControl(Key, TAccessibleRole::Button)
	, Content_(std::make_shared<Detail::TButtonContent>(*this))
	, Speed_(std::make_shared<Detail::TSpeedButtonState>(*this))
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 24, 24 });
	auto& Session = *Speed_->Session;
	if (Session.PumpRevision == UINT64_MAX)
		throw std::overflow_error("Command registration order exhausted.");
	Session.SingleCommandViews.emplace_back(Speed_);
	Speed_->RegistrationOrder = Session.PumpRevision++;
}

void TSpeedButton::PrepareControlDisposal() noexcept
{
	Detail::TCommandLinkAccess::Detach(*Speed_);
	const auto Removed = std::erase_if(Speed_->Session->SingleCommandViews,
		[&](const auto& Weak)
		{
			const auto Owner = Weak.lock();
			return !Owner || Owner.get() == Speed_.get();
		});
	if (Removed)
		Detail::AdvancePumpRevision(*Speed_->Session);
	TGraphicControl::PrepareControlDisposal();
}

void TSpeedButton::Paint(TPaintCanvas& Canvas)
{
	Detail::TGraphicAccess::PaintSpeedButton(*this, Canvas);
}

const std::wstring& TSpeedButton::EffectiveCaption() const
{
	return Speed_->Action.GetIdentity() ? Speed_->InstalledCaption : TControl::EffectiveCaption();
}

bool TSpeedButton::EffectiveEnabled() const
{
	return !Speed_->Retired() &&
		(Speed_->Action.GetIdentity() ? Speed_->BindingValid(Speed_->Action) && Speed_->Action.Get()->GetEnabled() : GetLocalEnabled());
}

bool TSpeedButton::HasActionPresentation() const
{
	return Speed_->Action.GetIdentity() != 0;
}

TComponentRef<TAction> TSpeedButton::GetAction() const
{
	GetContext().CheckThread();
	return Speed_->Action;
}

void TSpeedButton::SetAction(TComponentRef<TAction> Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TSpeedButtonState::TActionWrite Write(*this, Value);
	Detail::ApplySpeedWrite(GetContext(), Write);
}

std::wstring_view TSpeedButton::GetHint() const
{
	GetContext().CheckThread();
	if (Speed_->Action.GetIdentity())
		return Speed_->Action ? Speed_->Action.Get()->GetHint() : std::wstring_view{};
	return GetLocalHint();
}

void TSpeedButton::SetHint(std::wstring_view V)
{
	CheckMutable();
	if (HasActionPresentation())
		throw std::logic_error("The speed button hint is supplied by its action.");
	SetLocalHint(V);
}

void TSpeedButton::SetLocalHint(std::wstring_view V)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TSpeedButtonState::TAppearanceWrite Write(*this, std::wstring(V));
	Detail::ApplySpeedWrite(GetContext(), Write);
}

bool TSpeedButton::GetFlat() const
{
	GetContext().CheckThread();
	return Speed_->Flat;
}

void TSpeedButton::SetFlat(bool V)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TSpeedButtonState::TAppearanceWrite Write(*this, V);
	Detail::ApplySpeedWrite(GetContext(), Write);
}

int TSpeedButton::GetGroupIndex() const
{
	GetContext().CheckThread();
	return Speed_->Group;
}

void TSpeedButton::SetGroupIndex(int G)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Speed_->Group == G)
		return;
	Detail::TSpeedButtonState::TGroupWrite Write(*this, G, G && Speed_->Down, Speed_->AllowAllUp, false);
	Detail::ApplySpeedWrite(GetContext(), Write);
}

bool TSpeedButton::GetDown() const
{
	GetContext().CheckThread();
	return Speed_->EffectiveDown();
}

void TSpeedButton::SetDown(bool V)
{
	CheckMutable();
	if (HasActionPresentation())
		throw std::logic_error("The speed button state is supplied by its action.");
	SetLocalDown(V);
}

bool TSpeedButton::GetLocalDown() const
{
	GetContext().CheckThread();
	return Speed_->Down;
}

void TSpeedButton::SetLocalDown(bool V)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (V == Speed_->Down || (!V && !Speed_->AllowAllUp))
		return;
	Detail::TSpeedButtonState::TGroupWrite Write(*this, Speed_->Group, V, Speed_->AllowAllUp, false);
	Detail::ApplySpeedWrite(GetContext(), Write);
}

bool TSpeedButton::GetAllowAllUp() const
{
	GetContext().CheckThread();
	return Speed_->AllowAllUp;
}

void TSpeedButton::SetAllowAllUp(bool V)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TSpeedButtonState::TGroupWrite Write(*this, Speed_->Group, Speed_->Down, V, true);
	Detail::ApplySpeedWrite(GetContext(), Write);
}

void TSpeedButton::ValidateVisualParent(TWinControl* Parent) const
{
	TControl::ValidateVisualParent(Parent);
	if (Parent == GetParent())
		return;
	if (Speed_->Action)
	{
		auto* Root = Detail::ComponentCommandRoot(*this, this, Parent);
		if (Root && !Root->IsLoading() &&
			!Detail::IncludesActionList(*Root, Root->GetActionList().Get(), Speed_->Action.Get()->GetActionList().Get()))
			throw std::invalid_argument("Speed button action belongs to a different destination form.");
	}
	Detail::VisitSpeedGroup(Parent, Speed_->Group,
		[&](TSpeedButton& Peer)
		{
			if (Peer.GetAllowAllUp() != Speed_->AllowAllUp || (Peer.GetLocalDown() && Speed_->Down) || (Peer.GetDown() && GetDown()))
				throw std::invalid_argument("Speed button conflicts with its destination group.");
		});
}

TEvent<>& TSpeedButton::GetOnChange() noexcept
{
	return Speed_->Change;
}

std::shared_ptr<Detail::TPreparedImageClient> TSpeedButton::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return Content_->PrepareRemap(Change);
}

const TClassIdentity& TSpeedButton::StaticIdentity()
{
	static const TClassIdentity I("TSpeedButton", &TGraphicControl::StaticIdentity(),
		[]
		{
			auto Traits = TGraphicControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 24, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return I;
}

const TClassIdentity& TSpeedButton::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TImageList> TSpeedButton::GetImages() const
{
	GetContext().CheckThread();
	return Content_->Images;
}

void TSpeedButton::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	Content_->Set(Value, Content_->Index, Content_->Layout, Content_->Margin, Content_->Spacing);
}

int TSpeedButton::GetImageIndex() const
{
	GetContext().CheckThread();
	return Content_->Index;
}

void TSpeedButton::SetImageIndex(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Value, Content_->Layout, Content_->Margin, Content_->Spacing);
}

TButtonLayout TSpeedButton::GetLayout() const
{
	GetContext().CheckThread();
	return Content_->Layout;
}

void TSpeedButton::SetLayout(TButtonLayout Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Value, Content_->Margin, Content_->Spacing);
}

int TSpeedButton::GetMargin() const
{
	GetContext().CheckThread();
	return Content_->Margin;
}

void TSpeedButton::SetMargin(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Content_->Layout, Value, Content_->Spacing);
}

int TSpeedButton::GetSpacing() const
{
	GetContext().CheckThread();
	return Content_->Spacing;
}

void TSpeedButton::SetSpacing(int Value)
{
	CheckMutable();
	Content_->Set(Content_->Images, Content_->Index, Content_->Layout, Content_->Margin, Value);
}

namespace Detail
{
	std::uint64_t TGraphicAccess::CommandRevision(const TSpeedButton& Button)
	{
		return Button.Speed_->Revision;
	}

	bool TGraphicAccess::Available(const TGraphicControl& C)
	{
		return !C.GetClassIdentity().IsA(TSpeedButton::StaticIdentity()) || !static_cast<const TSpeedButton&>(C).Speed_->Retired();
	}

	void TGraphicAccess::PaintSpeedButton(TSpeedButton& B, TPaintCanvas& Canvas)
	{
		auto& Data = *Canvas.State_;
		(void)Data.Check();
		const auto Bounds = B.GetNativeBounds();
		if (!Bounds || B.Speed_->Retired())
			return;
		const bool Hot = B.Input_->Inside;
		const int State = !B.GetEnabled() ? PBS_DISABLED : B.GetDown() || (B.Input_->Pressed && Hot) ? PBS_PRESSED : Hot ? PBS_HOT : PBS_NORMAL;
		B.Content_->Paint(
			Data.Dc, { 0, 0, Bounds->Width, Bounds->Height }, Data.Dpi, B.GetAction(), B.GetCaption(), State, B.GetFlat(), false, false, false);
		(void)Data.Check();
	}

	namespace
	{
		constexpr std::array<std::string_view, 3> SpeedFields{ "GroupIndex", "Down", "AllowAllUp" };

		void ValidateSpeedTuple(std::span<const TPropertyValue> V)
		{
			const auto Group = std::get<std::int64_t>(V[0]);
			if (Group < 0 || Group > INT_MAX || (!Group && std::get<bool>(V[1])))
				throw std::invalid_argument("Invalid speed button group or Down state.");
		}

		void PatchSpeedTuple(std::span<const TPropertyValue> Old, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied)
		{
			if (Supplied.size() != 1)
				return;
			if (Supplied[0] == "GroupIndex" && !std::get<std::int64_t>(V[0]))
				V[1] = false;
			if (Supplied[0] == "Down" && std::get<bool>(Old[1]) && !std::get<bool>(Old[2]))
				V[1] = true;
		}

		void ValidateSpeedGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
		{
			G.CheckRule(
				[&]
				{
					ValidateLinkedControlGraph(N, G);
				});
			G.CheckRule(
				[&]
				{
					TButtonContent::ValidateGraph(N, G);
				});
			const auto Group = std::get<std::int64_t>(N.GetValue("GroupIndex", "SpeedGroup"));
			if (!Group || !N.Parent)
				return;
			const bool Local = std::get<bool>(N.GetValue("Down", "SpeedGroup"));
			const bool AllUp = std::get<bool>(N.GetValue("AllowAllUp", "SpeedGroup"));
			const auto Effective = [&](const TComponentGraphNode& Node)
			{
				const auto A = Node.GetReference("Action", "SpeedGroup");
				return std::get<bool>(A ? G.Find(*A).GetValue("Checked", "SpeedGroup") : Node.GetValue("Down", "SpeedGroup"));
			};
			for (const auto Id : G.Find(*N.Parent).VisualChildren)
			{
				if (Id == N.Id)
					continue;
				G.CheckRule(
					[&]
					{
						const auto& Peer = G.Find(Id);
						if (!Peer.RequireClass("SpeedGroup").IsA(TSpeedButton::StaticIdentity()) ||
							std::get<std::int64_t>(Peer.GetValue("GroupIndex", "SpeedGroup")) != Group)
							return;
						if (AllUp != std::get<bool>(Peer.GetValue("AllowAllUp", "SpeedGroup")) ||
							(Local && std::get<bool>(Peer.GetValue("Down", "SpeedGroup"))) || (Effective(N) && Effective(Peer)))
							throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "GroupIndex",
								"Speed button group has conflicting selection or AllowAllUp policy.");
					});
			}
		}
	} // namespace
} // namespace Detail

const TClassDescriptor& TSpeedButton::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		auto Props = TButtonContent::Properties<TSpeedButton>();
		const auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& C)
		{
			(void)DescriptorReceiver<TSpeedButton>(C);
		};
		Props.emplace_back(
			"Action", TValueKind::ComponentReference,
			+[](const TComponent& C) -> TPropertyValue
			{
				return TComponentRef<TComponent>(DescriptorReceiver<TSpeedButton>(C).GetAction());
			},
			+[](TComponent& C, const TPropertyValue& V)
			{
				DescriptorReceiver<TSpeedButton>(C).SetAction(StoredReferenceValue<TAction>(V));
			},
			&TAction::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Action supplying the command, caption, hint, image and grouped check state.",
			std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
			+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<TSpeedButtonState::TActionWrite>(DescriptorReceiver<TSpeedButton>(C), StoredReferenceValue<TAction>(V[0]));
			});
		Props.push_back(MakeProperty<TSpeedButton, bool, &TSpeedButton::GetFlat, &TSpeedButton::SetFlat>(
			"Flat", nullptr, P, nullptr, L"Leave the idle button frame transparent.", {}, TSpeedButtonState::TAppearanceWrite::Prepare<bool>)
				.WithCategory(TPropertyCategory::Appearance));
		Props.push_back(MakeProperty<TSpeedButton, std::int64_t, &TSpeedButton::GetGroupIndex, &TSpeedButton::SetGroupIndex>(
			"GroupIndex", nullptr, P, nullptr, L"Positive groups are exclusive within their visual parent.")
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<TSpeedButton, bool, &TSpeedButton::GetLocalDown, &TSpeedButton::SetLocalDown>(
			"Down", nullptr, P, nullptr, L"Local pressed state of a grouped button.")
				.WithCompiledRead("GetLocalDown")
				.WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<TSpeedButton, bool, &TSpeedButton::GetAllowAllUp, &TSpeedButton::SetAllowAllUp>(
			"AllowAllUp", nullptr, P, nullptr, L"Allow the selected member to release when clicked.")
				.WithCategory(TPropertyCategory::Behavior));
		const auto Prepare =
			+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
		{
			auto& B = DescriptorReceiver<TSpeedButton>(C);
			return std::make_unique<TSpeedButtonState::TGroupWrite>(B, CheckedIntegerCast<int>(std::get<std::int64_t>(V[0])), std::get<bool>(V[1]),
				std::get<bool>(V[2]), B.GetAllowAllUp() != std::get<bool>(V[2]));
		};
		const auto Apply = +[](TComponent& C, std::span<const TPropertyValue> V)
		{
			auto& B = DescriptorReceiver<TSpeedButton>(C);
			TSpeedButtonState::TGroupWrite W(B, CheckedIntegerCast<int>(std::get<std::int64_t>(V[0])), std::get<bool>(V[1]), std::get<bool>(V[2]),
				B.GetAllowAllUp() != std::get<bool>(V[2]));
			ApplySpeedWrite(B.GetContext(), W);
		};
		const std::array Events{ MakeEvent<TSpeedButton, &TSpeedButton::GetOnChange>(
			"OnChange", L"After a user selection is published and before the click.")
				.WithCategory(TPropertyCategory::Behavior) };
		return TClassDescriptor(StaticIdentity(), &TGraphicControl::StaticClass(), std::move(Props),
			ControlInputEvents<TSpeedButton,
				InputClick | InputDoubleClick | InputMouseDown | InputMouseUp | InputMouseMove | InputMouseEnter | InputMouseLeave>(Events),
			TClassConstruction::Concrete,
			{ { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 24, 24 } } }, { "Images", TComponentRef<TComponent>{} },
				{ "ImageIndex", std::int64_t{ -1 } }, { "Layout", std::string("Left") }, { "Margin", std::int64_t{ -1 } },
				{ "Spacing", std::int64_t{ 4 } }, { "GroupIndex", std::int64_t{ 0 } }, { "Flat", false }, { "Down", false }, { "AllowAllUp", false },
				{ "Action", TComponentRef<TComponent>{} } },
			{ TPropertyGroupDescriptor(
				"SpeedGroup", SpeedFields, ValidateSpeedTuple, Apply, Receiver, PatchSpeedTuple, TPropertyGroupLoadPhase::BeforeOwnership, Prepare) },
			std::nullopt, nullptr, nullptr, ValidateSpeedGraph);
	}();
	return Type;
}

void TCompiledFormWrites::SpeedGroup(TSpeedButton& Control, std::int64_t GroupIndex, bool Down, bool AllowAllUp)
{
	using namespace Detail;
	TSpeedButtonState::TGroupWrite Write(Control, static_cast<int>(GroupIndex), Down, AllowAllUp, Control.GetAllowAllUp() != AllowAllUp);
	ApplySpeedWrite(Control.GetContext(), Write);
}
