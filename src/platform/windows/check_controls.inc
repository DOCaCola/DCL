namespace Detail
{
	struct TRadioGroupState
	{
		explicit TRadioGroupState(TGroupBox& Group)
			: Owner(Group)
		{
		}

		virtual TCheckGroupState* Checks() noexcept
		{
			return nullptr;
		}

		TGroupBox& Owner;

		struct TAssociation : std::enable_shared_from_this<TAssociation>
		{
			TComponentRef<TGroupBox> Owner;
			TAccessiblePartId Part;
			std::shared_ptr<TNativeAccessibleOwnedWindow> Native;
			std::shared_ptr<const void> FontLease;

			TAssociation(TGroupBox& C, TAccessiblePartId P)
				: Owner(C)
				, Part(P)
			{
			}
		};

		struct TItem
		{
			TAccessiblePartId Part;
			std::shared_ptr<TAssociation> Association;
		};

		TStringList Items;
		std::optional<std::size_t> Index;
		int Columns = 1;
		bool Arranging = false;
		HWND RowsWindow = nullptr;
		std::vector<TItem> Parts;
	};

	struct TCheckGroupState : TRadioGroupState
	{
		using TRadioGroupState::TRadioGroupState;

		TCheckGroupState* Checks() noexcept override
		{
			return this;
		}

		TIndexSet Checked, Disabled;
	};

	std::shared_ptr<TRadioGroupState> TCheckAccess::ChoiceState(const TControl& C)
	{
		const auto* Window = C.WindowControl();
		return Window ? Window->ChoiceItems() : nullptr;
	}

	TGroupBox* TCheckAccess::ChoiceGroup(const TControl& C)
	{
		const auto State = ChoiceState(C);
		return State ? &State->Owner : nullptr;
	}

	TRadioButton* TCheckAccess::RadioMember(const TControl& C)
	{
		const auto* Window = C.WindowControl();
		if (!Window || !Window->Widget_ || !Window->Widget_->ButtonSource)
			return nullptr;
		const auto* Check = static_cast<const TButtonControl*>(Window)->ButtonCheck();
		return Check ? Check->Radio : nullptr;
	}

	bool TCheckAccess::CheckedControl(const TButtonControl& C) noexcept
	{
		return C.ButtonCheck() != nullptr;
	}

	void TCheckAccess::ValidateState(TCheckBoxState S)
	{
		if (S < TCheckBoxState::Unchecked || S > TCheckBoxState::Grayed)
			throw std::invalid_argument("Unknown check state.");
	}

	int TCheckAccess::LocalState(const TButtonControl& C)
	{
		const auto* Check = C.ButtonCheck();
		return Check ? static_cast<int>(Check->State) : -1;
	}

	int TCheckAccess::EffectiveState(const TButtonControl& C, TComponentRef<TAction> Action)
	{
		if (!CheckedControl(C))
			return -1;
		if (C.GetMode() == TCreationMode::Design || !Action.GetIdentity())
			return LocalState(C);
		if (Action)
			return Action.Get()->GetChecked() ? 1 : 0;
		return C.Widget_->InstalledButton.Check;
	}

	bool TCheckAccess::AutoCheck(const TButtonControl& C)
	{
		const auto* Check = C.ButtonCheck();
		return Check && Check->AutoCheck;
	}

	DWORD TCheckAccess::ButtonStyle(const TButtonControl& Button)
	{
		return Button.NativeButtonType() | (Button.WordWrap_ ? BS_MULTILINE : 0);
	}

	void TCheckAccess::ProjectState(TButtonControl& C, int Value, TNativePresentationMode Mode)
	{
		if (Value >= 0)
			ProjectCheckWindow(C, C.GetHandle(), Value, Mode);
	}

	void TCheckAccess::ProjectCheckWindow(TWinControl& C, HWND Child, int Value, TNativePresentationMode Mode)
	{
		const auto State = C.Widget_;
		const auto Generation = State->Generation;
		const auto Window = C.Handle_;
		const auto NativeGeneration = C.NativeGeneration_;
		std::shared_ptr<TRadioGroupState::TAssociation> Association;
		std::shared_ptr<TNativeAccessibleOwnedWindow> Native;
		if (const auto Group = ChoiceState(C))
		{
			const auto At = std::find_if(Group->Parts.begin(), Group->Parts.end(),
				[&](const auto& P)
				{
					return P.Association->Native && P.Association->Native->Window == Child;
				});
			if (At == Group->Parts.end())
				throw std::out_of_range("Radio native check target is unavailable.");
			Association = At->Association;
			Native = Association->Native;
		}
		const auto Require = [&]
		{
			TCallbackFailureScope::Check();
			auto* Current = State->Self.Get();
			const bool Valid = Current == &C && Current->Widget_ == State && State->Generation == Generation && Current->Handle_ == Window &&
				Current->NativeGeneration_ == NativeGeneration &&
				(!Association ||
					(Association->Native == Native && !Native->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire) &&
						::GetParent(Child) == Window));
			return NativePresentationCurrent(Valid, Mode, "Native check publication was superseded.");
		};
		TWidgetSuppression Suppress(State);
		if (!Require())
			return;
		WidgetFail(TWidgetFault::SelectRow);
		const auto Before = SendMessageW(Child, BM_GETCHECK, 0, 0);
		if (!Require())
			return;
		if (Before != Value)
		{
			SendMessageW(Child, BM_SETCHECK, static_cast<WPARAM>(Value), 0);
			if (!Require())
				return;
			const auto Actual = SendMessageW(Child, BM_GETCHECK, 0, 0);
			if (!Require())
				return;
			if (Actual != Value)
				throw std::runtime_error("Native check state did not match.");
		}
	}

	namespace
	{
		std::vector<TComponentRef<TRadioButton>> RadioMembers(const TWinControl* Parent)
		{
			std::vector<TComponentRef<TRadioButton>> Result;
			if (Parent)
				for (std::size_t I = Parent->GetControlCount(); I > 0; --I)
					if (auto* B = TCheckAccess::RadioMember(Parent->GetControl(I - 1)))
						Result.emplace_back(*B);
			return Result;
		}

		bool RadioActionState(const TRadioButton& C)
		{
			if (const auto A = C.GetAction(); A.GetIdentity())
				return A ? A.Get()->GetChecked() : C.GetChecked();
			return C.GetLocalChecked();
		}
	}

	void TCheckAccess::ValidateAction(const TButtonControl& C, TComponentRef<TAction> Candidate)
	{
		const auto* Radio = RadioMember(C);
		if (!Radio || !Radio->GetParent())
			return;
		unsigned Selected = 0;
		for (const auto& Ref : RadioMembers(Radio->GetParent()))
		{
			const auto& B = *Ref.Get();
			const bool Value =
				&B == Radio ? (Candidate.GetIdentity() ? Candidate && Candidate.Get()->GetChecked() : B.GetLocalChecked()) : RadioActionState(B);
			if (Value && ++Selected > 1)
				throw std::invalid_argument("Radio Actions require at most one checked sibling; clear the existing Action first.");
		}
	}

	void TCheckAccess::ValidateActionValue(const TButtonControl& C, TAction& A, bool Value, std::span<const TComponentRef<TAction>> Peers)
	{
		const auto* Radio = RadioMember(C);
		if (!Radio || !Radio->GetParent())
			return;
		unsigned Selected = 0;
		for (const auto& Ref : RadioMembers(Radio->GetParent()))
		{
			const auto& B = *Ref.Get();
			const auto Binding = B.GetAction();
			const bool Checked = Binding.GetIdentity() == A.GetIdentity() ? Value : !ActionWillUncheck(Peers, Binding) && RadioActionState(B);
			if (Checked && ++Selected > 1)
				throw std::invalid_argument("Radio Action check conflicts with a checked sibling.");
		}
	}

	void TCheckAccess::ValidateParent(const TControl& C, TWinControl* Parent)
	{
		const auto* Radio = RadioMember(C);
		if (!Radio || !Parent || Parent == C.GetParent())
			return;
		for (const auto& Ref : RadioMembers(Parent))
		{
			const auto& Other = *Ref.Get();
			if ((Radio->GetLocalChecked() && Other.GetLocalChecked()) || (RadioActionState(*Radio) && RadioActionState(Other)))
				throw std::invalid_argument("Clear the radio check before moving into a checked parent group.");
		}
	}

	bool TCheckAccess::HasRadios(const TWinControl& C)
	{
		for (std::size_t I = 0; I < C.GetControlCount(); ++I)
			if (RadioMember(C.GetControl(I)))
				return true;
		return false;
	}

	std::vector<TAccessibleReference> TCheckAccess::RadioSelection(const TWinControl& C)
	{
		std::vector<TAccessibleReference> Result;
		for (const auto& R : RadioMembers(&C))
			if (R.Get()->GetChecked())
				Result.push_back({ R, 0 });
		return Result;
	}

	void TCheckAccess::RefreshParent(TWinControl* Parent)
	{
		if (!Parent)
			return;
		const TComponentRef<TWinControl> Owner(*Parent);
		const auto Generation = ++Parent->NativeState_->RadioTabGeneration;
		const auto Members = RadioMembers(Parent);

		struct TMember
		{
			TComponentRef<TRadioButton> Ref;
			std::shared_ptr<TWidgetState> State;
			HWND Window;
			std::uint64_t Generation, Revision;
			bool Visible, Enabled, Checked, TabStop;
		};

		std::vector<TMember> Views;
		Views.reserve(Members.size());
		TComponentRef<TRadioButton> Entry;
		for (const auto& R : Members)
		{
			auto& B = *R.Get();
			Views.push_back({ R, B.Widget_, B.Handle_, B.Widget_->Generation, B.ParentRevision_, B.GetVisible(), B.GetEnabled(), B.GetChecked(),
				B.GetTabStop() });
			if (B.HandleAllocated() && B.GetVisible() && B.GetEnabled() && B.GetTabStop() &&
				(!Entry || B.GetChecked() || (!Entry.Get()->GetChecked() && B.GetTabOrder() < Entry.Get()->GetTabOrder())))
				Entry = R;
		}
		const auto Current = [&]
		{
			const auto* P = Owner.Get();
			if (!P || P->NativeState_->RadioTabGeneration != Generation)
				return false;
			std::size_t At = 0;
			for (std::size_t I = P->GetControlCount(); I > 0; --I)
				if (auto* B = RadioMember(P->GetControl(I - 1)))
				{
					if (At == Views.size())
						return false;
					const auto& V = Views[At++];
					if (V.Ref.Get() != B || B->Widget_ != V.State || B->Handle_ != V.Window || V.State->Generation != V.Generation ||
						B->ParentRevision_ != V.Revision || B->GetVisible() != V.Visible || B->GetEnabled() != V.Enabled ||
						B->GetChecked() != V.Checked || B->GetTabStop() != V.TabStop)
						return false;
				}
			return At == Views.size();
		};
		for (const auto& V : Views)
		{
			if (!Current())
				return;
			auto* B = V.Ref.Get();
			if (!V.Window)
				continue;
			const auto Before = GetWindowLongPtrW(V.Window, GWL_STYLE);
			const auto Next = B->GetMode() == TCreationMode::Runtime && Entry.Get() == B ? Before | WS_TABSTOP : Before & ~WS_TABSTOP;
			if (Before != Next)
			{
				SetLastError(0);
				if (!SetWindowLongPtrW(V.Window, GWL_STYLE, Next) && GetLastError())
					NativeError("Radio tab stop publication");
				if (!Current())
					return;
			}
		}
		if (Current())
			TAccessibilityAccess::Changed(*Owner.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	}

	struct TCheckAccess::TWrite final : TPreparedPropertyWrite
	{
		enum class TKind
		{
			State,
			AllowGrayed,
			AutoCheck
		};

		struct TEntry
		{
			TPropertyReceiver<TButtonControl> Control;
			std::shared_ptr<TWidgetState> State;
			TComponentRef<TAction> Action;
			HWND Window;
			std::uint64_t Generation, Meaning, Revision, Published = 0, Notification = 0;
			int Before, After;
			bool Effective, Changed = false, Active;

			explicit TEntry(TButtonControl& C)
				: Control(C)
				, State(C.Widget_)
				, Action(C.GetAction())
				, Window(C.Handle_)
				, Generation(State->Generation)
				, Meaning(State->InputMeaning)
				, Revision(State->ButtonCheckRevision)
				, Before(LocalState(C))
				, After(Before)
				, Effective(Action.GetIdentity() && (Action ? Action.Get()->GetChecked() : EffectiveState(C, Action) == 1))
				, Active(C.GetMode() == TCreationMode::Design || !C.HasActionPresentation())
			{
			}

			bool Current() const
			{
				const auto* C = Control.Model();
				return C && C->Widget_ == State && C->Handle_ == Window && State->Generation == Generation && State->InputMeaning == Meaning &&
					State->ButtonCheckRevision == Revision && LocalState(*C) == Before && C->GetAction().GetIdentity() == Action.GetIdentity() &&
					bool(Action.GetIdentity() && (Action ? Action.Get()->GetChecked() : EffectiveState(*C, Action) == 1)) == Effective;
			}
		};

		TPropertyReceiver<TButtonControl> Target;
		TComponentRef<TWinControl> Parent;
		std::vector<TComponentRef<TRadioButton>> Members;
		std::vector<TEntry> Entries;
		TKind Kind;
		int Value;
		bool OldFlag = false;

		TWrite(TButtonControl& C, TKind K, int V)
			: Target(C)
			, Parent(C.GetParent() ? TComponentRef<TWinControl>(*C.GetParent()) : TComponentRef<TWinControl>{})
			, Kind(K)
			, Value(V)
		{
			if (K == TKind::State)
			{
				if (!C.ButtonCheck()->Radio)
					ValidateState(static_cast<TCheckBoxState>(V));
				else if (V < 0 || V > 1)
					throw std::invalid_argument("Unknown radio state.");
			}
			else if (K == TKind::AllowGrayed)
				OldFlag = C.ButtonCheck()->AllowGrayed;
			else
				OldFlag = AutoCheck(C);
			if (auto* R = RadioMember(C))
			{
				Members = RadioMembers(R->GetParent());
				for (const auto& Ref : Members)
					Entries.emplace_back(*Ref.Get());
			}
			if (std::none_of(Entries.begin(), Entries.end(),
					[&](const auto& E)
					{
						return E.Control.Model() == &C;
					}))
				Entries.emplace_back(C);
			for (auto& E : Entries)
			{
				if (K == TKind::State)
				{
					if (E.Control.Model() == &C)
						E.After = V;
					else if (V == 1)
						E.After = 0;
					E.Changed = E.After != E.Before;
				}
				else
					E.Changed = E.Control.Model() == &C && OldFlag != bool(V);
				if (E.Changed)
				{
					if (E.State->ButtonCheckRevision == UINT64_MAX)
						throw std::overflow_error("Check-state revision exhausted.");
					if (E.Active)
						TWidgetAccess::Reserve(*E.State, 4, 3);
				}
			}
			if (RadioMember(C) && K == TKind::State)
			{
				unsigned Local = 0, Effective = 0;
				for (const auto& E : Entries)
				{
					if (E.After == 1 && ++Local > 1)
						throw std::invalid_argument("Radio local checks conflict.");
					const bool Checked = E.Action.GetIdentity() ? E.Effective : E.After == 1;
					if (Checked && ++Effective > 1)
						throw std::invalid_argument("Clear the bound sibling Action before checking this radio.");
				}
			}
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Model();
			if (!C || C->GetParent() != Parent.Get())
				return false;
			if (C->ButtonCheck()->Radio)
			{
				const auto Current = RadioMembers(C->GetParent());
				if (!std::ranges::equal(Members, Current,
						[](const auto& A, const auto& B)
						{
							return A.GetIdentity() == B.GetIdentity();
						}))
					return false;
			}
			if (Kind != TKind::State && (Kind == TKind::AllowGrayed ? C->ButtonCheck()->AllowGrayed : AutoCheck(*C)) != OldFlag)
				return false;
			return std::all_of(Entries.begin(), Entries.end(),
				[](const auto& E)
				{
					return E.Current();
				});
		}

		void Publish() noexcept override
		{
			for (auto& E : Entries)
				if (E.Changed)
				{
					auto& Check = *E.Control.Model()->ButtonCheck();
					if (Kind == TKind::State)
						Check.State = static_cast<TCheckBoxState>(E.After);
					else if (Kind == TKind::AllowGrayed)
						Check.AllowGrayed = bool(Value);
					else
						Check.AutoCheck = bool(Value);
					if (E.Active)
					{
						TWidgetAccess::Commit(*E.State, true);
						if (Kind == TKind::State)
							E.State->ButtonDirty = true;
					}
					++E.State->ButtonCheckRevision;
					E.Published = E.State->Generation;
					E.Notification = E.State->InputMeaning;
				}
		}

		void Complete() override
		{
			if (!Target)
				return;
			TCommandAccess::Publication(Target.Get()->GetContext(),
				[&]
				{
					try
					{
						for (int Pass = 0; Pass < 2; ++Pass)
							for (auto& E : Entries)
								if (E.Changed && E.Active && bool(E.After) == bool(Pass))
								{
									if (!E.Control)
										continue;
									TWidgetAccess::Require(E.State, E.Published, E.Window);
									TWidgetAccess::Purge(E.State, E.Window, E.Published);
									if (Kind == TKind::State)
										TButtonAccess::Project(
											*E.Control.Get(), TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
									if (E.Control)
										TAccessibilityAccess::Changed(
											*E.Control.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
								}
						if (Target && Target.Get()->ButtonCheck()->Radio)
							RefreshParent(Parent.Get());
					}
					catch (...)
					{
						for (const auto& E : Entries)
							if (E.Changed && E.Active && E.Control)
								TWidgetAccess::RemoveInconsistent(E.State, E.Published);
						throw;
					}
				});
		}

		void Notify()
		{
			if (Kind != TKind::State)
				return;
			for (int Pass = 0; Pass < 2; ++Pass)
				for (const auto& E : Entries)
					if (E.Changed && E.Active && (E.Control.Get() == Target.Get()) == bool(Pass))
					{
						auto* C = E.Control.Get();
						if (!C || E.State->InputMeaning != E.Notification || C->GetAction().GetIdentity() != E.Action.GetIdentity() ||
							LocalState(*C) != E.After)
							continue;
						ApplicationCallback(
							[&]
							{
								C->ButtonCheck()->Change.Invoke();
							});
					}
		}
	};

	void TCheckAccess::WriteState(TButtonControl& C, int Value)
	{
		C.CheckMutable();
		TWrite Write(C, TWrite::TKind::State, Value);
		if (!Write.IsCurrent())
			throw std::logic_error("Check-state preparation was superseded.");
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	void TCheckAccess::WriteAllowGrayed(TCheckBox& C, bool Value)
	{
		C.CheckMutable();
		if (C.Check_.AllowGrayed == Value)
			return;
		TWrite Write(C, TWrite::TKind::AllowGrayed, Value);
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	void TCheckAccess::WriteAutoCheck(TButtonControl& C, bool Value)
	{
		C.CheckMutable();
		if (AutoCheck(C) == Value)
			return;
		TWrite Write(C, TWrite::TKind::AutoCheck, Value);
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	std::unique_ptr<TPreparedPropertyWrite> TCheckAccess::PrepareState(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		if (const auto* Value = std::get_if<std::int64_t>(&V[0]))
			return std::make_unique<TWrite>(DescriptorReceiver<TCheckBox>(C), TWrite::TKind::State, static_cast<int>(*Value));
		return std::make_unique<TWrite>(DescriptorReceiver<TRadioButton>(C), TWrite::TKind::State, std::get<bool>(V[0]) ? 1 : 0);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCheckAccess::PrepareAllowGrayed(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TCheckBox>(C), TWrite::TKind::AllowGrayed, std::get<bool>(V[0]));
	}

	std::unique_ptr<TPreparedPropertyWrite> TCheckAccess::PrepareAutoCheck(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(DescriptorReceiver<TButtonControl>(C), TWrite::TKind::AutoCheck, std::get<bool>(V[0]));
	}

	std::optional<std::uint64_t> TCheckAccess::Activate(TButtonControl& C, std::optional<bool> RadioValue)
	{
		const auto State = C.Widget_;
		if (!CheckedControl(C) || !AutoCheck(C))
			return State->InputMeaning;
		int Next;
		if (const auto* Check = C.ButtonCheck(); !Check->Radio)
		{
			switch (Check->State)
			{
				case TCheckBoxState::Unchecked:
					Next = Check->AllowGrayed ? 2 : 1;
					break;
				case TCheckBoxState::Checked:
					Next = 0;
					break;
				case TCheckBoxState::Grayed:
					Next = 1;
					break;
				default:
					throw std::logic_error("Invalid check state.");
			}
		}
		else
		{
			Next = RadioValue.value_or(true) ? 1 : 0;
			if (Next)
				for (const auto& R : RadioMembers(C.GetParent()))
					if (R.Get() != &C && R.Get()->GetAction().GetIdentity() && RadioActionState(*R.Get()))
						return {};
		}
		TWrite Write(C, TWrite::TKind::State, Next);
		if (!Write.IsCurrent())
			return {};
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write.Publish();
		const auto Meaning = State->InputMeaning;
		Write.Complete();
		Write.Notify();
		return Meaning;
	}

	void TCheckAccess::SelectRadio(TRadioButton& C, TAccessibleOperation Operation)
	{
		TButtonAccess::Click(C, Operation == TAccessibleOperation::RemoveFromSelection ? std::optional<bool>(false) : std::nullopt);
	}
}

DWORD TCheckBox::NativeButtonType() const
{
	return BS_3STATE;
}

TCheckBox::TCheckBox(TConstructionKey K)
	: TButtonControl(K, TNativeKind::Button)
	, Check_(*this)
{
	SetBackgroundColor(TParentColor{});
	SetGeometry(TChildGeometry{ { 0, 0 }, 120, 24 });
}

TCheckBoxState TCheckBox::GetState() const
{
	GetContext().CheckThread();
	return static_cast<TCheckBoxState>(Detail::TCheckAccess::EffectiveState(*this, GetAction()));
}

void TCheckBox::SetState(TCheckBoxState V)
{
	TDispatchScope D(GetContext());
	CheckMutable();
	if (GetAction().GetIdentity())
		throw std::logic_error("Use LocalState to edit a bound checkbox's authored state.");
	SetLocalState(V);
}

TCheckBoxState TCheckBox::GetLocalState() const
{
	GetContext().CheckThread();
	return Check_.State;
}

void TCheckBox::SetLocalState(TCheckBoxState V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::ValidateState(V);
	Detail::TCheckAccess::WriteState(*this, static_cast<int>(V));
}

bool TCheckBox::GetChecked() const
{
	return GetState() == TCheckBoxState::Checked;
}

void TCheckBox::SetChecked(bool V)
{
	SetState(V ? TCheckBoxState::Checked : TCheckBoxState::Unchecked);
}

bool TCheckBox::GetAllowGrayed() const
{
	GetContext().CheckThread();
	return Check_.AllowGrayed;
}

void TCheckBox::SetAllowGrayed(bool V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::WriteAllowGrayed(*this, V);
}

bool TCheckBox::GetAutoCheck() const
{
	GetContext().CheckThread();
	return Check_.AutoCheck;
}

void TCheckBox::SetAutoCheck(bool V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::WriteAutoCheck(*this, V);
}

TEvent<>& TCheckBox::GetOnChange() noexcept
{
	return Check_.Change;
}

DWORD TToggleBox::NativeButtonType() const
{
	return BS_PUSHLIKE | BS_3STATE;
}

TToggleBox::TToggleBox(TConstructionKey Key)
	: TCheckBox(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 80, 25 });
}

const TClassIdentity& TToggleBox::StaticIdentity()
{
	static const TClassIdentity Identity("TToggleBox", &TCheckBox::StaticIdentity(),
		[]
		{
			auto Traits = TCheckBox::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 80, 25 };
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TToggleBox::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TCheckBox::StaticClass(), {}, {}, TClassConstruction::Concrete,
		{ { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, 25 } } } });
	return Type;
}

const TClassIdentity& TToggleBox::GetClassIdentity() const
{
	return StaticIdentity();
}

DWORD TRadioButton::NativeButtonType() const
{
	return BS_RADIOBUTTON;
}

TRadioButton::TRadioButton(TConstructionKey K)
	: TButtonControl(K, TNativeKind::Button)
	, Check_(*this, this)
{
	SetBackgroundColor(TParentColor{});
	SetGeometry(TChildGeometry{ { 0, 0 }, 120, 24 });
}

bool TRadioButton::GetChecked() const
{
	GetContext().CheckThread();
	return Detail::TCheckAccess::EffectiveState(*this, GetAction()) == 1;
}

void TRadioButton::SetChecked(bool V)
{
	TDispatchScope D(GetContext());
	CheckMutable();
	if (GetAction().GetIdentity())
		throw std::logic_error("Use LocalChecked to edit a bound radio's authored state.");
	SetLocalChecked(V);
}

bool TRadioButton::GetLocalChecked() const
{
	GetContext().CheckThread();
	return Check_.State == TCheckBoxState::Checked;
}

void TRadioButton::SetLocalChecked(bool V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::WriteState(*this, V ? 1 : 0);
}

bool TRadioButton::GetAutoCheck() const
{
	GetContext().CheckThread();
	return Check_.AutoCheck;
}

void TRadioButton::SetAutoCheck(bool V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::WriteAutoCheck(*this, V);
}

TEvent<>& TRadioButton::GetOnChange() noexcept
{
	return Check_.Change;
}

TGroupBox::TGroupBox(TConstructionKey K)
	: TGroupBox(K, TNativeKind::GroupBox)
{
}

TGroupBox::TGroupBox(TConstructionKey K, TNativeKind Kind)
	: TWinControl(K, Kind, TConstructionModes::RuntimeAndDesign)
{
	Detail::TControlInputAccess::ClientHit(*this);
	SetBackgroundColor(TParentColor{});
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
}

std::shared_ptr<Detail::TRadioGroupState> TRadioGroup::ChoiceItems() const
{
	return Group_;
}

TRadioGroup::TRadioGroup(TConstructionKey K)
	: TGroupBox(K, TNativeKind::RadioGroup)
	, Group_(std::make_shared<Detail::TRadioGroupState>(*this))
	, OnSelectionChange_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Composite);
}

TStringList TRadioGroup::GetItems() const
{
	GetContext().CheckThread();
	return Group_->Items;
}

std::optional<std::size_t> TRadioGroup::GetItemIndex() const
{
	GetContext().CheckThread();
	return Group_->Index;
}

int TRadioGroup::GetColumns() const
{
	GetContext().CheckThread();
	return Group_->Columns;
}

void TRadioGroup::SetItems(std::span<const std::wstring_view> V, std::optional<std::size_t> I)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::ApplyGroup(*this, TStringList(V), I, Group_->Columns);
}

void TRadioGroup::SetItemIndex(std::optional<std::size_t> I)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::ApplyGroup(*this, Group_->Items, I, Group_->Columns);
}

void TRadioGroup::SetColumns(int V)
{
	TDispatchScope D(GetContext());
	Detail::TCheckAccess::ApplyGroup(*this, Group_->Items, Group_->Index, V);
}

TEvent<>& TRadioGroup::GetOnSelectionChange() noexcept
{
	return OnSelectionChange_;
}

TEvent<>& TRadioGroup::GetOnClick() noexcept
{
	return TControl::GetOnClick();
}

std::optional<TContentColorDefaults> TCheckBox::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

std::optional<TContentColorDefaults> TRadioButton::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

std::optional<TContentColorDefaults> TGroupBox::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

namespace Detail
{
	constexpr std::array<std::string_view, 3> RadioGroupMembers{ "Items", "ItemIndex", "Columns" };

	void TCheckAccess::ValidateGroup(std::span<const TPropertyValue> V)
	{
		const auto& Items = std::get<TStringList>(V[0]);
		ValidateListItems(Items.GetValues());
		const auto Index = std::get<std::int64_t>(V[1]), Columns = std::get<std::int64_t>(V[2]);
		if (Index < -1 || (Index >= 0 && static_cast<std::uint64_t>(Index) >= Items.GetCount()))
			throw std::out_of_range("Radio group selection is outside its Items.");
		if (Columns < 1 || Columns > 16)
			throw std::out_of_range("Radio group Columns must be in 1..16.");
	}

	void TCheckAccess::PatchGroup(std::span<const TPropertyValue> Before, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied)
	{
		const auto Has = [&](std::string_view Name)
		{
			return std::find(Supplied.begin(), Supplied.end(), Name) != Supplied.end();
		};
		if (Has("Items") && !Has("ItemIndex") && std::get<TStringList>(Before[0]) != std::get<TStringList>(V[0]))
			V[1] = std::int64_t{ -1 };
	}

	void ValidateCheckedGroup(std::span<const TPropertyValue> V)
	{
		const auto& Items = std::get<TStringList>(V[0]);
		ValidateListItems(Items.GetValues());
		TCheckedItemSets{ std::get<TIndexSet>(V[1]), {}, std::get<TIndexSet>(V[3]) }.Validate(Items.GetCount());
		const auto Columns = std::get<std::int64_t>(V[2]);
		if (Columns < 1 || Columns > 16)
			throw std::out_of_range("Columns must be in 1..16.");
	}

	struct TCheckAccess::TGroupWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TGroupBox> Target;
		std::shared_ptr<TRadioGroupState> Group;
		std::shared_ptr<TWidgetState> Widget;
		HWND Window;
		std::uint64_t Generation, Published = 0, PublishedMeaning = 0;
		TStringList Items;
		std::optional<std::size_t> Index;
		int Columns;
		bool Replace, Changed;
		TIndexSet Checked, Disabled;
		std::vector<TRadioGroupState::TItem> Parts;
		std::vector<TAccessiblePartId> Ids;

		TGroupWrite(TGroupBox& C, std::span<const TPropertyValue> V, const TCheckedItemDraft* Draft = nullptr)
			: Target(C)
			, Group(ChoiceState(C))
			, Widget(C.Widget_)
			, Window(C.Handle_)
			, Generation(Widget->Generation)
			, Items(std::get<TStringList>(V[0]))
			, Columns(static_cast<int>(std::get<std::int64_t>(V[2])))
			, Replace(Draft || Items != Group->Items)
			, Changed(Replace || Columns != Group->Columns)
		{
			if (auto* Check = Group->Checks())
			{
				ValidateCheckedGroup(V);
				Checked = std::get<TIndexSet>(V[1]);
				Disabled = std::get<TIndexSet>(V[3]);
				Changed = Changed || Checked != Check->Checked || Disabled != Check->Disabled;
			}
			else
			{
				ValidateGroup(V);
				const auto Selected = std::get<std::int64_t>(V[1]);
				if (Selected >= 0)
					Index = static_cast<std::size_t>(Selected);
				Changed = Changed || Index != Group->Index;
			}
			if (!Changed)
				return;
			TWidgetAccess::Reserve(*Widget, 4, 3);
			if (Replace)
			{
				Parts.reserve(Items.GetCount());
				Ids.reserve(Items.GetCount());
				for (std::size_t I = 0; I < Items.GetCount(); ++I)
				{
					const auto Previous = Draft ? Draft->Row(I).OriginalIndex : std::nullopt;
					const auto Part = Previous ? Group->Parts.at(*Previous).Part : TAccessibilityAccess::NewPartId(C);
					Ids.push_back(Part);
					Parts.push_back({ Part, std::make_shared<TRadioGroupState::TAssociation>(C, Part) });
				}
			}
		}

		bool IsCurrent() const override
		{
			return Target.Model() && ChoiceState(*Target.Model()) == Group && Target.Model()->Handle_ == Window && Widget->Generation == Generation;
		}

		void Publish() noexcept override
		{
			if (!Changed)
				return;
			bool Meaning = Replace || Index != Group->Index;
			if (auto* Check = Group->Checks())
			{
				Meaning = Meaning || Checked != Check->Checked || Disabled != Check->Disabled;
				Check->Checked = Checked;
				Check->Disabled = Disabled;
			}
			Group->Items = Items;
			Group->Index = Index;
			Group->Columns = Columns;
			TWidgetAccess::Commit(*Widget, Meaning);
			Published = Widget->Generation;
			PublishedMeaning = Widget->InputMeaning;
			if (Replace)
			{
				Group->RowsWindow = nullptr;
				Group->Parts.swap(Parts);
				Widget->NestedInputWindows.reset();
				TNativeAccessibilityAccess::RetireMissingParts(*Target.Model(), Ids);
			}
		}

		static void Destroy(TGroupBox& C, std::vector<TRadioGroupState::TItem>& Parts)
		{
			const auto Window = C.Handle_;
			const auto Lifetime = TNativeAccessibilityAccess::WindowState(C);
			const auto Current = [&]
			{
				return C.Handle_ == Window && TNativeAccessibilityAccess::WindowState(C) == Lifetime &&
					(!Lifetime || !Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire));
			};
			for (auto& P : Parts)
				if (const auto Native = P.Association->Native)
				{
					TNativeAccessibilityAccess::DestroyingOwned(C, Native);
					if (!Current())
						return;
					if (P.Association->Native != Native || Native->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
						continue;
					TNativeAccessibilityAccess::PresentOwned(C, Native, false);
					if (!Current())
						return;
					if (P.Association->Native != Native || Native->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
						continue;
					if (!DestroyWindow(Native->Window))
						FatalNativeCleanup();
					if (P.Association->Native == Native)
						P.Association->Native.reset();
					if (!Current())
						return;
				}
		}

		void Complete() override
		{
			if (!Changed || !Target)
				return;
			auto& C = *Target.Get();
			try
			{
				TWidgetAccess::Require(Widget, Published, Window);
				TWidgetAccess::Purge(Widget, Window, Published);
				if (Replace)
					Destroy(C, Parts);
				TWidgetAccess::Require(Widget, Published, Window);
				if (Window)
				{
					if (Replace)
						Created(C);
					else
						Arrange(C);
				}
				if (Target)
					TAccessibilityAccess::Changed(*Target.Get(),
						std::array{ TAccessibleChange{ 0,
							Replace               ? TAccessibleChangeKind::Structure
								: Group->Checks() ? TAccessibleChangeKind::State
												  : TAccessibleChangeKind::Selection } });
			}
			catch (...)
			{
				TWidgetAccess::RemoveInconsistent(Widget, Published);
				throw;
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCheckAccess::PrepareGroup(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TGroupWrite>(DescriptorReceiver<TRadioGroup>(C), V);
	}

	std::uint64_t TCheckAccess::ApplyGroup(TRadioGroup& C, const TStringList& Items, std::optional<std::size_t> Index, int Columns)
	{
		C.CheckMutable();
		if (Index && *Index > static_cast<std::uint64_t>(INT64_MAX))
			throw std::out_of_range("Radio group index is invalid.");
		const std::array<TPropertyValue, 3> V{ Items, Index ? static_cast<std::int64_t>(*Index) : std::int64_t{ -1 }, std::int64_t{ Columns } };
		TGroupWrite Write(C, V);
		if (!Write.IsCurrent())
			throw std::logic_error("Radio group preparation was superseded.");
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		Write.Publish();
		Write.Complete();
		return Write.Changed ? Write.PublishedMeaning : C.Widget_->InputMeaning;
	}

	void TCheckAccess::Release(TWinControl& Control)
	{
		auto* C = ChoiceGroup(Control);
		if (!C)
			return;
		TWidgetSuppression Suppress(C->Widget_);
		ChoiceState(*C)->RowsWindow = nullptr;
		C->Widget_->NestedInputWindows.reset();
		TGroupWrite::Destroy(*C, ChoiceState(*C)->Parts);
	}

	std::vector<TAccessiblePartId> TCheckAccess::GroupParts(const TGroupBox& C)
	{
		C.GetContext().CheckThread();
		std::vector<TAccessiblePartId> Result;
		Result.reserve(ChoiceState(C)->Parts.size());
		for (const auto& P : ChoiceState(C)->Parts)
			Result.push_back(P.Part);
		return Result;
	}

	std::optional<std::size_t> TCheckAccess::GroupIndex(const TGroupBox& C, TAccessiblePartId Part)
	{
		C.GetContext().CheckThread();
		const auto& Parts = ChoiceState(C)->Parts;
		const auto At = std::find_if(Parts.begin(), Parts.end(),
			[&](const auto& P)
			{
				return P.Part == Part;
			});
		return At == Parts.end() ? std::nullopt : std::optional<std::size_t>(At - Parts.begin());
	}

	std::shared_ptr<TNativeAccessibleOwnedWindow> TCheckAccess::GroupWindow(const TGroupBox& C, TAccessiblePartId Part)
	{
		if (!C.Handle_ || ChoiceState(C)->RowsWindow != C.Handle_)
			return {};
		const auto Index = GroupIndex(C, Part);
		if (!Index)
			return {};
		return ChoiceState(C)->Parts[*Index].Association->Native;
	}

	namespace
	{
		constexpr UINT_PTR RadioItemSubclass = 0x44434c52;
	}

	void TCheckAccess::Created(TWinControl& Control)
	{
		auto* C = ChoiceGroup(Control);
		if (!C)
			return;
		const auto G = ChoiceState(*C);
		const auto S = C->Widget_;
		const auto Window = C->Handle_;
		const auto Generation = S->Generation;
		auto Windows = std::make_shared<std::vector<HWND>>();
		Windows->reserve(G->Parts.size());
		TWidgetSuppression Suppress(S);
		G->RowsWindow = nullptr;
		try
		{
			for (std::size_t I = 0; I < G->Parts.size(); ++I)
			{
				auto Association = G->Parts[I].Association;
				WidgetFail(TWidgetFault::AddRow);
				const auto Child = CreateWindowExW(0, L"BUTTON", G->Items.GetItem(I).data(), WS_CHILD | (G->Checks() ? BS_CHECKBOX : BS_RADIOBUTTON),
					0, 0, 0, 0, Window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(I + 1)), GetModuleHandleW(nullptr), nullptr);
				TWidgetAccess::Require(S, Generation, Window);
				if (!Child)
					NativeError("Radio group item creation");
				Association->Native = std::make_shared<TNativeAccessibleOwnedWindow>(Child, false);
				if (!SetModalPublicationSubclass<ItemProcedure>(Child, RadioItemSubclass, reinterpret_cast<DWORD_PTR>(Association.get())))
				{
					const auto Error = GetLastError();
					if (!DestroyWindow(Child))
						FatalNativeCleanup();
					Association->Native.reset();
					throw std::system_error(static_cast<int>(Error), std::system_category(), "Radio group item association");
				}
				TWidgetAccess::Require(S, Generation, Window);
				Windows->push_back(Child);
				TControlInputAccess::AddInputWindow(*C, Child);
			}
			Arrange(*C, true);
			TWidgetAccess::Require(S, Generation, Window);
			for (const auto& P : G->Parts)
			{
				const auto Native = P.Association->Native;
				TNativeAccessibilityAccess::PresentOwned(*C, Native, true);
				TWidgetAccess::Require(S, Generation, Window);
				if (!SetWindowPos(Native->Window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW))
					NativeError("Radio group item visibility");
				TWidgetAccess::Require(S, Generation, Window);
			}
			S->NestedInputWindows = std::move(Windows);
			G->RowsWindow = Window;
			if (C->Design_)
				C->Design_->Projection.CreatedNested(*C, S->NestedInputWindows);
		}
		catch (...)
		{
			if (S->Generation == Generation)
				TGroupWrite::Destroy(*C, G->Parts);
			throw;
		}
	}

	void TCheckAccess::Arrange(TGroupBox& C, bool Preparing)
	{
		const auto G = ChoiceState(C);
		if (!C.Handle_ || G->Arranging || (C.Creating_ && !Preparing && G->RowsWindow != C.Handle_))
			return;
		G->Arranging = true;

		struct TArrangement
		{
			bool& V;

			~TArrangement()
			{
				V = false;
			}
		} Work{ G->Arranging };

		const auto S = C.Widget_;
		const auto Window = C.Handle_;
		const auto Generation = S->Generation;
		TWidgetSuppression Suppress(S);
		RECT Client{};
		if (!GetClientRect(Window, &Client))
			NativeError("Radio group client bounds");
		const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
		TWidgetAccess::Require(S, Generation, Window);
		Client = ContentRectangle(C, Client);
		TWidgetAccess::Require(S, Generation, Window);
		const auto Count = G->Parts.size();
		if (!Count)
			return;
		const auto* Check = G->Checks();
		std::optional<std::size_t> Entry;
		if (C.GetMode() == TCreationMode::Runtime && C.GetEnabled() && C.GetVisible())
			Entry = G->Index.value_or(0);
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto Association = G->Parts[I].Association;
			const auto Native = Association->Native;
			if (!Native)
				throw std::runtime_error("Radio group native items are incomplete.");
			const auto Child = Native->Window;
			const auto Bounds = ChoiceGroupItemBounds(Client, G->Columns, Count, I);
			const auto Style = GetWindowLongPtrW(Child, GWL_STYLE);
			const bool Tab = Check ? Entry.has_value() && !Check->Disabled.Contains(I) : Entry == I;
			const auto Desired = Tab ? Style | WS_TABSTOP : Style & ~WS_TABSTOP;
			if (Style != Desired)
			{
				SetLastError(0);
				if (!SetWindowLongPtrW(Child, GWL_STYLE, Desired) && GetLastError())
					NativeError("Radio group tab stop");
				TWidgetAccess::Require(S, Generation, Window);
			}
			if (reinterpret_cast<HFONT>(SendMessageW(Child, WM_GETFONT, 0, 0)) != Font)
			{
				SendMessageW(Child, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
				TWidgetAccess::Require(S, Generation, Window);
			}
			const bool Enabled = C.GetMode() == TCreationMode::Design || (C.GetEnabled() && (!Check || !Check->Disabled.Contains(I)));
			SetNativeEnabledIfChanged(Child, Enabled);
			TWidgetAccess::Require(S, Generation, Window);

			if (!SetWindowPos(
					Child, nullptr, Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top, SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Radio group item layout");
			TWidgetAccess::Require(S, Generation, Window);
			RECT Actual{};
			if (!GetWindowRect(Child, &Actual))
				NativeError("Radio group item bounds readback");
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, Window, reinterpret_cast<POINT*>(&Actual), 2) && GetLastError())
				NativeError("Radio group item bounds mapping");
			TWidgetAccess::Require(S, Generation, Window);
			if (!EqualRect(&Actual, &Bounds))
				throw std::runtime_error("Radio group item bounds did not match.");
		}
		const auto IsChecked = [&](std::size_t I)
		{
			return Check ? Check->Checked.Contains(I) : G->Index == I;
		};
		for (int Pass = 0; Pass < 2; ++Pass)
			for (std::size_t I = 0; I < Count; ++I)
				if (IsChecked(I) == bool(Pass))
					ProjectCheckWindow(C, G->Parts[I].Association->Native->Window, IsChecked(I) ? BST_CHECKED : BST_UNCHECKED);
	}

	bool TCheckAccess::Arranging(const TGroupBox& C)
	{
		return ChoiceState(C)->Arranging;
	}

	void TCheckAccess::GroupInput(TGroupBox& C, std::optional<std::size_t> Index, TGroupInputReason Reason)
	{
		const TComponentRef<TGroupBox> Self(C);
		const auto G = ChoiceState(C);
		const auto S = C.Widget_;
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		const auto InputRevision = C.Input_->Revision;
		const auto Eligible = [&]
		{
			return Self && C.Input_->Revision == InputRevision && TControlInputAccess::Continue(C) && C.GetMode() == TCreationMode::Runtime &&
				C.IsApplicationReady() && C.Widget_ == S && ChoiceState(C) == G && Window && C.Handle_ == Window && C.NativeGeneration_ == Native &&
				G->RowsWindow == Window && !S->Suppression && C.GetEnabled() && IsWindowEnabled(Window) && TCollectionAccess::InputActive(C) &&
				TFormAccess::Input(C);
		};
		if (!Eligible())
			return;
		if (Reason == TGroupInputReason::Activation && !TControlInputAccess::NativeClick(C))
			return;
		if (Index && *Index >= G->Items.GetCount())
			throw std::out_of_range("Radio group item is unavailable.");
		const auto InputEpoch = C.Input_->Epoch;
		const auto InputFocus = GetFocus();
		if (auto* Check = G->Checks())
		{
			if (!Index || Check->Disabled.Contains(*Index))
				return;
			std::vector<std::size_t> Values(Check->Checked.GetValues().begin(), Check->Checked.GetValues().end());
			if (!std::erase(Values, *Index))
				Values.push_back(*Index);
			const auto Meaning = S->InputMeaning + 1;
			auto& Target = static_cast<TCheckGroup&>(C);
			ApplyCheckedGroup(Target, G->Items, TIndexSet(Values), Check->Disabled, G->Columns);
			const auto Current = [&]
			{
				return Eligible() && C.Input_->Epoch == InputEpoch && GetFocus() == InputFocus && S->InputMeaning == Meaning;
			};
			if (Current())
				ApplicationCallback(
					[&]
					{
						Target.GetOnItemClick().Invoke(static_cast<int>(*Index));
					});
			if (Current())
				ApplicationCallback(
					[&]
					{
						C.GetOnClick().Invoke();
					});
			return;
		}
		auto& Radio = static_cast<TRadioGroup&>(C);
		const auto Items = G->Items;
		const bool Changed = Index != G->Index;
		const auto Meaning = Changed ? ApplyGroup(Radio, Items, Index, G->Columns) : S->InputMeaning;
		const auto Current = [&]
		{
			return Eligible() && C.Input_->Epoch == InputEpoch && GetFocus() == InputFocus && S->InputMeaning == Meaning && G->Items == Items &&
				G->Index == Index;
		};
		if (!Current())
			return;
		if (Changed)
			ApplicationCallback(
				[&]
				{
					Radio.OnSelectionChange_.Invoke();
				});
		if (Reason == TGroupInputReason::Activation && Current())
			ApplicationCallback(
				[&]
				{
					C.GetOnClick().Invoke();
				});
	}

	void TCheckAccess::GroupFocus(TGroupBox& C, std::size_t Index)
	{
		if (Index >= ChoiceState(C)->Parts.size())
			throw std::out_of_range("Radio group focus item is unavailable.");
		if (const auto* Check = ChoiceState(C)->Checks(); Check && Check->Disabled.Contains(Index))
			throw std::logic_error("Disabled item cannot receive focus.");
		const auto Native = GroupWindow(C, ChoiceState(C)->Parts[Index].Part);
		if (!Native || !Native->Presented)
			throw std::out_of_range("Radio group native item is unavailable.");
		TWidgetSuppression Suppress(C.Widget_);
		TFormAccess::Focus(C, Native->Window);
	}

	void TCheckAccess::EligibilityChanged(TControl& C)
	{
		if (RadioMember(C))
			RefreshParent(C.GetParent());
		if (auto* G = ChoiceGroup(C))
			Arrange(*G);
	}

	template<bool HiddenOwner>
	void TCheckAccess::Arrow(TRadioButton& C, bool Previous)
	{
		const auto Window = C.Handle_;
		if (C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady() || !Window || C.Suppressed_ || C.Widget_->Suppression ||
			!C.GetVisible() || !C.GetEnabled() || !IsWindowEnabled(Window) || (!HiddenOwner && GetFocus() != Window) ||
			!TCollectionAccess::InputActive(C) || !TFormAccess::Input(C))
			return;
		const auto Parent = C.GetParent();
		const auto Members = RadioMembers(Parent);
		const auto At = std::find_if(Members.begin(), Members.end(),
			[&](const auto& R)
			{
				return R.Get() == &C;
			});
		if (At == Members.end())
			return;
		const auto Start = static_cast<std::size_t>(At - Members.begin());
		const auto Source = C.Widget_;
		const auto Meaning = Source->InputMeaning;
		const auto Native = C.NativeGeneration_;
		for (std::size_t Offset = 1; Offset < Members.size(); ++Offset)
		{
			const auto Index = Previous ? (Start + Members.size() - Offset) % Members.size() : (Start + Offset) % Members.size();
			auto* Target = Members[Index].Get();
			if (!Target || !Target->HandleAllocated() || !Target->GetEnabled() || !Target->GetVisible())
				continue;
			const auto TargetWindow = Target->Handle_;
			const auto TargetNative = Target->NativeGeneration_;
			const auto TargetMeaning = Target->Widget_->InputMeaning;
			if constexpr (!HiddenOwner)
			{
				TWidgetSuppression Suppress(Target->Widget_);
				TFormAccess::Focus(*Target, TargetWindow);
			}
			Target = Members[Index].Get();
			if (Source->Self && Source->InputMeaning == Meaning && C.NativeGeneration_ == Native && C.GetParent() == Parent && Target &&
				Target->GetParent() == Parent && Target->Handle_ == TargetWindow && Target->NativeGeneration_ == TargetNative &&
				Target->Widget_->InputMeaning == TargetMeaning && (HiddenOwner || GetFocus() == TargetWindow))
				TButtonAccess::Click(*Target);
			return;
		}
	}

	template<bool HiddenOwner>
	void TCheckAccess::Arrow(TGroupBox& C, TAccessiblePartId Part, bool Previous)
	{
		const TComponentRef<TGroupBox> Self(C);
		const auto State = C.Widget_;
		const auto Native = GroupWindow(C, Part);
		if (!Native || !Native->Presented)
			return;
		const auto Window = Native->Window;
		if (C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady() || C.Suppressed_ || State->Suppression || !C.GetVisible() ||
			!C.GetEnabled() || !IsWindowEnabled(Window) || ::GetParent(Window) != C.Handle_ || (!HiddenOwner && GetFocus() != Window) ||
			!TCollectionAccess::InputActive(C) || !TFormAccess::Input(C))
			return;
		const auto Current = GroupIndex(C, Part);
		if (!Current)
			return;
		const auto Group = ChoiceState(C);
		const auto Count = Group->Items.GetCount();
		const auto Next = Previous ? (*Current + Count - 1) % Count : (*Current + 1) % Count;
		const auto TargetPart = Group->Parts[Next].Part;
		const auto TargetNative = GroupWindow(C, TargetPart);
		const auto Meaning = State->InputMeaning;
		if constexpr (!HiddenOwner)
			GroupFocus(C, Next);
		if (Self && State->InputMeaning == Meaning && GroupWindow(C, Part) == Native && GroupWindow(C, TargetPart) == TargetNative &&
			(HiddenOwner || GetFocus() == TargetNative->Window))
			GroupInput(C, Next, TGroupInputReason::Activation);
	}

	bool TCheckAccess::Message(TRadioButton& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (M == WM_SETFOCUS)
		{
			TWidgetSuppression Suppress(C.Widget_);
			Result = DefSubclassProc(Window, M, W, L);
			return true;
		}
		if (M == WM_GETDLGCODE && C.GetMode() == TCreationMode::Runtime)
		{
			Result = DefSubclassProc(Window, M, W, L) | DLGC_WANTARROWS;
			return true;
		}
		if (M == WM_KEYDOWN && (W == VK_LEFT || W == VK_UP || W == VK_RIGHT || W == VK_DOWN) && !(GetKeyState(VK_CONTROL) & 0x8000) &&
			!(GetKeyState(VK_MENU) & 0x8000))
		{
			Result = 0;
			Arrow<false>(C, W == VK_LEFT || W == VK_UP);
			return true;
		}
		return false;
	}

	bool TCheckAccess::SetGroupFont(TGroupBox& C, WPARAM W, LPARAM L, LRESULT& Result, TNativeFontDelivery Font)
	{
		const auto Window = C.GetHandle();
		const TComponentRef<TWinControl> Self(C);
		const auto Native = C.NativeGeneration_;
		Result = TNativeFontAccess::Default(C, Window, WM_SETFONT, W, L, true, Font);
		if (Self && C.Handle_ == Window && C.NativeGeneration_ == Native && !C.Creating_)
		{
			TLayoutAccess::Request(C, Font.Managed == nullptr);
			TLayoutAccess::Flush(C);
		}
		return true;
	}

	bool TCheckAccess::Message(TGroupBox& C, HWND Window, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		if (!ChoiceState(C))
			return false;
		if (M == WM_ENABLE)
		{
			if (ChoiceState(C)->RowsWindow == Window)
				Arrange(C);
			return false;
		}
		if (M == WM_COMMAND && L && (HIWORD(W) == BN_CLICKED || HIWORD(W) == BN_DBLCLK))
		{
			const auto Child = reinterpret_cast<HWND>(L);
			const auto G = ChoiceState(C);
			const auto At = std::find_if(G->Parts.begin(), G->Parts.end(),
				[&](const auto& P)
				{
					return P.Association->Native && P.Association->Native->Window == Child;
				});
			if (At == G->Parts.end())
				return false;
			Result = 0;
			const auto Index = static_cast<std::size_t>(At - G->Parts.begin());
			if (::GetParent(Child) == Window && static_cast<unsigned>(GetDlgCtrlID(Child)) == LOWORD(W) && LOWORD(W) == Index + 1)
			{
				if (HIWORD(W) == BN_DBLCLK)
					TControlInputAccess::NativeDoubleClick(C);
				else
					GroupInput(C, Index, TGroupInputReason::Activation);
			}
			return true;
		}
		if ((M == WM_CTLCOLORSTATIC || M == WM_CTLCOLORBTN) && L)
		{
			const auto Child = reinterpret_cast<HWND>(L);
			if (std::none_of(ChoiceState(C)->Parts.begin(), ChoiceState(C)->Parts.end(),
					[&](const auto& P)
					{
						return P.Association->Native && P.Association->Native->Window == Child;
					}))
				return false;
			const auto View = TNativeContentAccess::View(C);
			if (!View || !TNativeContentAccess::Current(C, *View))
				return false;
			const auto Dc = reinterpret_cast<HDC>(W);
			const auto Text = C.GetEnabled() && IsWindowEnabled(Child) ? View->Text : View->DisabledText;
			if (::SetTextColor(Dc, Text->GetProjection().Color) == CLR_INVALID ||
				SetBkColor(Dc, View->Background->GetProjection().Color) == CLR_INVALID)
				NativeError("Radio group item content colors");
			Result = reinterpret_cast<LRESULT>(View->Background->GetHandle());
			return true;
		}
		return false;
	}

	LRESULT CALLBACK TCheckAccess::ItemProcedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		const auto A = reinterpret_cast<TRadioGroupState::TAssociation*>(Data)->shared_from_this();
		const auto Native = A->Native;
		const auto FontLease = A->FontLease;
		auto* C = A->Owner.Get();
		if (!C)
		{
			if (M == WM_GETOBJECT)
				return 0;
			if (M == WM_NCDESTROY)
			{
				if (!RemoveModalPublicationSubclass<ItemProcedure>(Window, RadioItemSubclass))
					FatalNativeCleanup();
				if (Native)
					TNativeAccessibilityAccess::DestroyedOwned(Native);
				if (A->Native == Native)
				{
					A->Native.reset();
					A->FontLease.reset();
				}
			}
			return DefSubclassProc(Window, M, W, L);
		}
		const auto Session = C->Session_;
		const auto State = C->Widget_;
		try
		{
			TDispatchScope Scope(C->GetContext());
			TAccessiblePublicationBatch Publication(C->GetContext());
			if (M == WM_GETOBJECT)
			{
				if (const auto Value = TNativeAccessibilityAccess::Expose(*C, Window, W, L))
					return *Value;
				return 0;
			}
			if (M == WM_KILLFOCUS)
				TNativeAccessibilityAccess::FocusLost(*C);
			if (M == WM_DESTROY && Native)
			{
				TNativeAccessibilityAccess::DestroyingOwned(*C, Native);
				if (!A->Owner || Native->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
					return 0;
				TNativeAccessibilityAccess::PresentOwned(*C, Native, false);
			}
			if (!TFormAccess::PrepareInput(*C, Window, M, W, L))
				return 0;

			struct TMouseCookie
			{
				decltype(A) Association;
				decltype(Native) View;
				HWND Window;
				std::uint64_t Revision;
			};

			const TMouseCookie MouseCookie{ A, Native, Window, Native ? Native->Revision : 0 };
			const auto MouseCurrent = +[](const void* Value) -> bool
			{
				const auto& K = *static_cast<const TMouseCookie*>(Value);
				auto* Owner = K.Association->Owner.Get();
				return Owner && K.View && K.Association->Native == K.View && K.View->Window == K.Window &&
					!K.View->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire) && K.View->Revision == K.Revision &&
					ChoiceState(*Owner)->RowsWindow == Owner->Handle_ && ::GetParent(K.Window) == Owner->Handle_;
			};
			const auto InputNative = C->NativeGeneration_;
			if (TControlInputAccess::SharedPointer(*C, Window, M, W, L))
				return TRUE;
			if (!A->Owner)
				return 0;
			TControlInputFrame Input(*C, Window, M, W, L, &MouseCookie, MouseCurrent);
			if (!A->Owner || C->NativeGeneration_ != InputNative)
				return 0;
			if (!Input.Before(W))
				return 0;
			TNativeColorConsumer Colors(*C);
			LRESULT Design = 0;
			if (M != WM_NCDESTROY)
			{
				if (TWidgetAccess::DispatchStale(*Session, Window, M, W, L))
					return 0;
				if (C->Design_ && C->Design_->Projection.Message(*C, Window, M, W, L, Design))
					return Design;
				if ((WidgetUserInput(M) || M == BM_CLICK || M == BM_SETCHECK || M == BM_SETSTATE) && !State->Suppression &&
					C->GetMode() == TCreationMode::Design)
					return 0;
				if ((WidgetUserInput(M) || M == BM_CLICK) && (!TCollectionAccess::InputActive(*C) || !TFormAccess::Input(*C)))
					return 0;
				if (M == WM_GETDLGCODE && !ChoiceState(*C)->Checks())
				{
					return DefSubclassProc(Window, M, W, L) | DLGC_WANTARROWS;
				}
				if (M == WM_SETFOCUS)
				{
					TWidgetSuppression Suppress(State);
					const auto Result = DefSubclassProc(Window, M, W, L);
					if (A->Owner)
						TNativeAccessibilityAccess::SourceChanged(*A->Owner.Get(), TAccessibleChangeKind::State);
					Input.After();
					return Result;
				}
				if (M == WM_KEYDOWN && (W == VK_LEFT || W == VK_UP || W == VK_RIGHT || W == VK_DOWN) && !(GetKeyState(VK_CONTROL) & 0x8000) &&
					!(GetKeyState(VK_MENU) & 0x8000))
				{
					if (!ChoiceState(*C)->Checks())
					{
						Arrow<false>(*C, A->Part, W == VK_LEFT || W == VK_UP);
						return 0;
					}
				}
			}
			std::shared_ptr<const void> NextFont;
			if (M == WM_SETFONT)
				NextFont = std::shared_ptr<const void>(Session->Fonts.FindOwned(reinterpret_cast<HFONT>(W)), reinterpret_cast<HFONT>(W));
			const auto Result = DefSubclassProc(Window, M, W, L);
			if (M == WM_NCDESTROY)
				if (auto* Owner = A->Owner.Get())
					TControlInputAccess::RemoveInputWindow(*Owner, Window);
			if (M == WM_NCDESTROY)
			{
				if (!RemoveModalPublicationSubclass<ItemProcedure>(Window, RadioItemSubclass))
					FatalNativeCleanup();
				if (Native)
					TNativeAccessibilityAccess::DestroyedOwned(Native);
				if (A->Native == Native)
				{
					A->Native.reset();
					A->FontLease.reset();
				}
				if (auto* Owner = A->Owner.Get(); Owner && ChoiceState(*Owner)->RowsWindow == Owner->Handle_)
				{
					ChoiceState(*Owner)->RowsWindow = nullptr;
					TWidgetAccess::Advance(*State, true);
				}
			}
			else if (A->Native == Native)
			{
				if (M == WM_SETFONT)
					A->FontLease = std::move(NextFont);
				if ((M == WM_KILLFOCUS || M == WM_SETFOCUS) && A->Owner)
					TNativeAccessibilityAccess::SourceChanged(*A->Owner.Get(), TAccessibleChangeKind::State);
			}
			Input.After();
			return Result;
		}
		catch (...)
		{
			if (auto* Owner = A->Owner.Get())
				TControlInputAccess::Retire(*Owner);
			Session->Report(std::current_exception());
			return 0;
		}
	}
}

namespace Detail
{
	TComponentRef<TWinControl> TCheckAccess::GroupMnemonicTarget(const TGroupBox& C, std::span<const TComponentRef<TWinControl>> Order)
	{
		if (const auto State = ChoiceState(C))
		{
			if (C.HandleAllocated() && State->RowsWindow == C.Handle_ && !State->Parts.empty())
				return TComponentRef<TWinControl>(*const_cast<TGroupBox*>(&C));
			return {};
		}
		const auto At = std::find_if(Order.begin(), Order.end(),
			[&](const auto& R)
			{
				return R.Get() == &C;
			});
		if (At == Order.end())
			return {};
		for (auto I = At + 1; I != Order.end(); ++I)
			if (auto* Child = I->Get())
			{
				bool Inside = false;
				for (auto* P = Child->GetParent(); P; P = P->GetParent())
					if (P == &C)
					{
						Inside = true;
						break;
					}
				if (!Inside)
					break;
				if (MnemonicTabStop(*Child))
					return *I;
				if (const auto Group = ChoiceState(*Child); Group && Group->RowsWindow == Child->Handle_ && !Group->Parts.empty())
					return *I;
			}
		return {};
	}

	std::optional<TAccessiblePartId> TCheckAccess::MatchMnemonic(const TGroupBox& C, wchar_t Key)
	{
		const auto G = ChoiceState(C);
		if (!G || C.GetMode() != TCreationMode::Runtime || !C.GetEnabled() || !C.GetVisible() || !C.Handle_ || G->RowsWindow != C.Handle_)
			return {};
		Key = TFormMnemonicAccess::NormalizeCaptionKey(Key);
		for (std::size_t I = 0; I < G->Parts.size(); ++I)
		{
			const auto& Native = G->Parts[I].Association->Native;
			if (Native && Native->Presented && IsWindowEnabled(Native->Window) &&
				TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(G->Items.GetItem(I)).Mnemonic) == Key)
				return G->Parts[I].Part;
		}
		return {};
	}

	void TCheckAccess::ExecuteMnemonic(TGroupBox& C, TAccessiblePartId Part)
	{
		const auto Index = GroupIndex(C, Part);
		if (!Index)
			return;
		const TComponentRef<TGroupBox> Self(C);
		const auto S = C.Widget_;
		const auto Meaning = S->InputMeaning;
		const auto Native = GroupWindow(C, Part);
		if (!Native || !Native->Presented)
			return;
		GroupFocus(C, *Index);
		if (Self && S->InputMeaning == Meaning && GroupWindow(C, Part) == Native)
			GroupInput(C, *Index, TGroupInputReason::Activation);
	}
}

wchar_t TGroupBox::CaptionMnemonic() const
{
	return Detail::ParseCaption(GetCaption()).Mnemonic;
}

TComponentRef<TWinControl> TGroupBox::MnemonicTarget(std::span<const TComponentRef<TWinControl>> Order) const
{
	return Detail::TCheckAccess::GroupMnemonicTarget(*this, Order);
}

void TGroupBox::ExecuteMnemonic(TWinControl& Target)
{
	const auto Group = Detail::TCheckAccess::ChoiceState(Target);
	if (!Group)
	{
		Detail::TFormAccess::Focus(Target, Target.GetHandle());
		return;
	}
	const auto* Checks = Group->Checks();
	for (auto I = Group->Index.value_or(0); I < Group->Items.GetCount(); ++I)
	{
		if (!Checks || !Checks->Disabled.Contains(I))
		{
			Detail::TCheckAccess::GroupFocus(Group->Owner, I);
			break;
		}
	}
}

void TRadioGroup::Resize(TPixelSize)
{
}

void TRadioGroup::SizeNativeIntrinsic()
{
	Detail::TCheckAccess::Arrange(*this);
}

void TRadioGroup::ProjectNativeIntrinsic()
{
	Detail::TCheckAccess::Arrange(*this);
}

bool TRadioGroup::NativeIntrinsicLayoutActive() const
{
	return Detail::TCheckAccess::Arranging(*this);
}

bool TRadioGroup::NativeIntrinsicClientDependent() const
{
	return true;
}

void TGroupBox::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	Detail::TLayoutAccess::RequestProjection(*this);
	Detail::TLayoutAccess::Flush(*this);
}

namespace Detail
{
	void TCheckAccess::ValidateGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		if (!N.Parent)
			return;
		unsigned Local = 0, Effective = 0;
		for (const auto Id : G.Find(*N.Parent).VisualChildren)
			G.CheckRule(
				[&]
				{
					const auto& Child = G.Find(Id);
					if (!Child.RequireClass("RadioGroupChecks").IsA(TRadioButton::StaticIdentity()))
						return;
					const bool Checked = std::get<bool>(Child.GetValue("Checked", "RadioGroupChecks"));
					if (Checked && ++Local > 1)
						throw TComponentGraphError(
							TComponentGraphErrorKind::Property, Child.Id, "Checked", "An immediate parent radio group has multiple authored checks.");
					const auto Action = Child.GetReference("Action", "RadioGroupChecks");
					const bool Value = Action ? std::get<bool>(G.Find(*Action).GetValue("Checked", "RadioGroupChecks")) : Checked;
					if (Value && ++Effective > 1)
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, Child.Id, "Action", "Radio Actions conflict with a checked sibling.");
				});
	}

	constexpr auto CheckColors = TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

const TClassIdentity& TCheckBox::StaticIdentity()
{
	static const TClassIdentity I("TCheckBox", &TButtonControl::StaticIdentity(),
		[]
		{
			auto Traits = TButtonControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 120, 24 };
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TCheckBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Unchecked" }, TPropertyChoice{ std::int64_t{ 1 }, L"Checked" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Grayed" } };
		const std::array Properties{ TPropertyDescriptor(
										 "State", TValueKind::Integer,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return static_cast<std::int64_t>(Detail::DescriptorReceiver<TCheckBox>(C).GetLocalState());
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 Detail::DescriptorReceiver<TCheckBox>(C).SetLocalState(
												 static_cast<TCheckBoxState>(std::get<std::int64_t>(V)));
										 },
										 nullptr, TPropertyRole::PersistentValue,
										 [](const TPropertyValue& V)
										 {
											 const auto I = std::get<std::int64_t>(V);
											 if (I < 0 || I > 2)
												 throw std::out_of_range("Unknown check state.");
										 },
										 nullptr,
										 [](TComponent& C)
										 {
											 (void)Detail::DescriptorReceiver<TCheckBox>(C);
										 },
										 L"Authored state. A Runtime Action supplies effective Checked without changing this value.", Choices,
										 TReferenceLoadPhase::References, nullptr, Detail::TCheckAccess::PrepareState)
										 .WithCompiledRead("GetLocalState")
										 .WithCompiledWrite(TCompiledFormWrite::Setter)
										 .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TCheckBox, bool, &TCheckBox::GetChecked, &TCheckBox::SetChecked>("Checked").WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TCheckBox, bool, &TCheckBox::GetAllowGrayed, &TCheckBox::SetAllowGrayed>("AllowGrayed", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"Include Grayed in user activation; an authored Grayed state remains legal.", {},
				Detail::TCheckAccess::PrepareAllowGrayed)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TCheckBox, bool, &TCheckBox::GetAutoCheck, &TCheckBox::SetAutoCheck>("AutoCheck", nullptr, TPropertyRole::PersistentValue,
				nullptr, L"Change unbound control state before OnClick. Linked Actions own their Checked state.", {},
				Detail::TCheckAccess::PrepareAutoCheck)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 4> Defaults{ { { "State", std::int64_t{ 0 } }, { "AllowGrayed", false }, { "AutoCheck", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 120, 24 } } } } };
		const std::array Events{ MakeEvent<TCheckBox, &TCheckBox::GetOnChange>(
			"OnChange", L"After control-owned user or accessibility state changes. Programmatic writes and Action projection are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };
		auto Colors = Detail::ParentBackgroundMetadata(Detail::CheckColors);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TButtonControl::StaticClass(), std::move(Colors.Properties),
			std::vector(Events.begin(), Events.end()), TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups));
	}();
	return Type;
}

const TClassIdentity& TCheckBox::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TRadioButton::RefreshTabGroup(TWinControl* Parent) const
{
	Detail::TCheckAccess::RefreshParent(Parent);
	return true;
}

const TClassIdentity& TRadioButton::StaticIdentity()
{
	static const TClassIdentity I("TRadioButton", &TButtonControl::StaticIdentity(),
		[]
		{
			auto Traits = TButtonControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 120, 24 };
			Traits.InputEvents |= Dcl::Detail::InputDoubleClick;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TRadioButton::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const std::array Properties{ MakeProperty<TRadioButton, bool, &TRadioButton::GetLocalChecked, &TRadioButton::SetLocalChecked>("Checked",
										 nullptr, TPropertyRole::PersistentValue, nullptr,
										 L"Authored check within the immediate visual parent radio group.", {}, Detail::TCheckAccess::PrepareState)
										 .WithCompiledRead("GetLocalChecked")
										 .WithCompiledWrite(TCompiledFormWrite::Setter)
										 .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TRadioButton, bool, &TRadioButton::GetAutoCheck, &TRadioButton::SetAutoCheck>("AutoCheck", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"Select an unbound radio before OnClick. Linked Actions own their Checked state.", {},
				Detail::TCheckAccess::PrepareAutoCheck)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 3> Defaults{ { { "Checked", false }, { "AutoCheck", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 120, 24 } } } } };
		const std::array Events{ MakeEvent<TRadioButton, &TRadioButton::GetOnChange>(
			"OnChange", L"After control-owned user or accessibility check changes. Programmatic writes and Action projection are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };
		auto Colors = Detail::ParentBackgroundMetadata(Detail::CheckColors);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TButtonControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TRadioButton, Detail::InputDoubleClick>(Events), TClassConstruction::Concrete, std::move(Colors.Defaults),
			std::move(Colors.Groups), std::nullopt, nullptr, nullptr, Detail::TCheckAccess::ValidateGraph);
	}();
	return Type;
}

const TClassIdentity& TRadioButton::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TGroupBox::StaticIdentity()
{
	static const TClassIdentity I("TGroupBox", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 100 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit;
			return Traits;
		}());
	return I;
}

const TClassDescriptor& TGroupBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const std::array<TPropertyDescriptor, 0> Own{};
		const std::array<TPropertyAssignment, 1> OwnDefaults{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 100 } } } } };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		auto Colors = Detail::ParentBackgroundMetadata(Detail::CheckColors);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TGroupBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit>(),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, true, false }, nullptr,
			nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TGroupBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TRadioGroup::StaticIdentity()
{
	static const TClassIdentity I("TRadioGroup", &TGroupBox::StaticIdentity(),
		[]
		{
			auto Traits = TGroupBox::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, false, false };
			Traits.HostsNativeChildren = true;
			return Traits;
		}());
	return I;
}

void TCompiledFormWrites::RadioData(TRadioGroup& Control, const TStringList& Items, std::int64_t Index, std::int64_t Columns)
{
	const auto I = Index;
	Detail::TCheckAccess::ApplyGroup(
		Control, Items, I < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(I)), static_cast<int>(Columns));
}

const TClassDescriptor& TRadioGroup::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TRadioGroup>(C);
		};
		const std::array Properties{ TPropertyDescriptor(
										 "Items", TValueKind::Utf16StringList,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return Detail::DescriptorReceiver<TRadioGroup>(C).GetItems();
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 const auto& Items = std::get<TStringList>(V);
											 std::vector<std::wstring_view> Views;
											 Views.reserve(Items.GetCount());
											 for (const auto& Item : Items.GetValues())
												 Views.push_back(Item);
											 Detail::DescriptorReceiver<TRadioGroup>(C).SetItems(Views);
										 },
										 nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
										 .WithCategory(TPropertyCategory::Data)
										 .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			TPropertyDescriptor(
				"ItemIndex", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto I = Detail::DescriptorReceiver<TRadioGroup>(C).GetItemIndex();
					return I ? static_cast<std::int64_t>(*I) : std::int64_t{ -1 };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1 || (I >= 0 && !std::in_range<std::size_t>(I)))
						throw std::out_of_range("Radio group index is invalid.");
					Detail::DescriptorReceiver<TRadioGroup>(C).SetItemIndex(
						I < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(I)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Live selected item, or -1 for no selection. Programmatic writes are quiet.")
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Columns", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TRadioGroup>(C).GetColumns() };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < 1 || I > 16)
						throw std::out_of_range("Radio group Columns must be in 1..16.");
					Detail::DescriptorReceiver<TRadioGroup>(C).SetColumns(static_cast<int>(I));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
				.WithCategory(TPropertyCategory::Data) };
		const std::array<TPropertyAssignment, 3> Defaults{ { { "Items", TStringList{} }, { "ItemIndex", std::int64_t{ -1 } },
			{ "Columns", std::int64_t{ 1 } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"RadioData", Detail::RadioGroupMembers, Detail::TCheckAccess::ValidateGroup,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				TCompiledFormWrites::RadioData(Detail::DescriptorReceiver<TRadioGroup>(C), std::get<TStringList>(V[0]), std::get<std::int64_t>(V[1]),
					std::get<std::int64_t>(V[2]));
			},
			Receiver, Detail::TCheckAccess::PatchGroup, TPropertyGroupLoadPhase::Ordinary, Detail::TCheckAccess::PrepareGroup) };
		const std::array Events{ MakeEvent<TRadioGroup, &TRadioGroup::GetOnSelectionChange>("OnSelectionChange",
			L"After user or accessibility selection actually changes ItemIndex, before ordinary activation. Programmatic writes are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };
		return TClassDescriptor(StaticIdentity(), &TGroupBox::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			std::vector(Events.begin(), Events.end()), TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()),
			std::vector(Groups.begin(), Groups.end()), TVisualCapabilities{ true, false, false });
	}();
	return Type;
}

const TClassIdentity& TRadioGroup::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	void TCheckAccess::ExecuteControlMnemonic(TButtonControl& C)
	{
		const TComponentRef<TButtonControl> Self(C);
		const auto S = C.Widget_;
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		const auto Meaning = S->InputMeaning;
		{
			TWidgetSuppression Suppress(S);
			TFormAccess::Focus(C, Window);
		}
		if (Self && C.Handle_ == Window && C.NativeGeneration_ == Native && S->InputMeaning == Meaning)
			TButtonAccess::Click(C);
	}
}
#ifdef DCL_RUNTIME_INSTRUMENTED
namespace Detail
{
	void TCheckTestAccess::Arrow(TRadioButton& C, bool Previous)
	{
		TDispatchScope Dispatch(C.GetContext());
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		TCheckAccess::Arrow<true>(C, Previous);
		TCallbackFailureScope::Check();
	}

	void TCheckTestAccess::Arrow(TRadioGroup& C, TAccessiblePartId Part, bool Previous)
	{
		TDispatchScope Dispatch(C.GetContext());
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		TCheckAccess::Arrow<true>(C, Part, Previous);
		TCallbackFailureScope::Check();
	}

	std::pair<std::uint64_t, std::uint64_t> TCheckTestAccess::Generations(const TWinControl& C)
	{
		const auto S = TWidgetAccess::State(C);
		return { S->Generation, S->InputMeaning };
	}

	void TCheckTestAccess::SetGenerations(TWinControl& C, std::uint64_t Content, std::uint64_t Meaning)
	{
		const auto S = TWidgetAccess::State(C);
		S->Generation = Content;
		S->InputMeaning = Meaning;
	}

	std::vector<TAccessiblePartId> TCheckTestAccess::Parts(const TRadioGroup& C)
	{
		return TCheckAccess::GroupParts(C);
	}
}
#endif
RECT TPanel::ContentInsets() const
{
	const int Edges = (GetBevelOuter() != TPanelBevel::None) + (GetBevelInner() != TPanelBevel::None);
	if (!Edges)
		return {};
	const auto Dpi = *Detail::TLayoutAccess::ProjectionDpi(*this);
	const int Inset = Edges * LogicalToPixels(TLogicalSize{ GetBevelWidth(), 0 }, Dpi).Width;
	return { Inset, Inset, Inset, Inset };
}

RECT TGroupBox::ContentInsets() const
{
	return Detail::TCheckAccess::GroupInsets(*this);
}

namespace Detail
{
	RECT TCheckAccess::GroupInsets(const TGroupBox& C)
	{
		const auto Dpi = TLayoutAccess::ProjectionDpi(C);
		if (!Dpi)
			throw std::logic_error("GroupBox content metrics require an actual window DPI.");

		struct TMetrics
		{
			HDC Dc = CreateCompatibleDC(nullptr);

			TMetrics()
			{
				if (!Dc)
					NativeError("GroupBox content metrics DC");
			}

			~TMetrics()
			{
				if (!DeleteDC(Dc))
					FatalNativeCleanup();
			}
		} Metrics;

		TEXTMETRICW Text{};
		const auto Read = [&]
		{
			if (!GetTextMetricsW(Metrics.Dc, &Text))
				NativeError("GroupBox content font metrics");
		};
		if (C.NativeFont_)
		{
			const auto Font = TNativeFontAccess::Select(C, Metrics.Dc);
			Read();
		}
		else
		{
			const auto Lease = C.Session_->Fonts.Prepare(TNativeFontAccess::Resolve(C), *Dpi);
			const TNativeFontSelection Font(Metrics.Dc, Lease);
			Read();
		}
		const auto Edge = LogicalToPixels(TLogicalSize{ 2, 2 }, *Dpi);
		return { Edge.Width, TLayoutAccess::Checked(static_cast<std::int64_t>(Text.tmHeight) + Edge.Height), Edge.Width, Edge.Height };
	}

	RECT TCheckAccess::ContentRectangle(const TWinControl& C, RECT R)
	{
		const auto Insets = C.ContentInsets();
		R.left = std::min(R.right, static_cast<LONG>(TLayoutAccess::Checked(static_cast<std::int64_t>(R.left) + Insets.left)));
		R.top = std::min(R.bottom, static_cast<LONG>(TLayoutAccess::Checked(static_cast<std::int64_t>(R.top) + Insets.top)));
		R.right = std::max(R.left, R.right - Insets.right);
		R.bottom = std::max(R.top, R.bottom - Insets.bottom);
		return R;
	}

	SIZE TCheckAccess::ContentMinimum(const TWinControl& C, SIZE Size)
	{
		const auto Insets = C.ContentInsets();
		return { TLayoutAccess::Checked(static_cast<std::int64_t>(Size.cx) + Insets.left + Insets.right),
			TLayoutAccess::Checked(static_cast<std::int64_t>(Size.cy) + Insets.top + Insets.bottom) };
	}
}

bool TGroupBox::NativeSetFont(WPARAM WParam, LPARAM LParam, LRESULT& Result, const Detail::TNativeFontDelivery& Delivery)
{
	return Detail::TCheckAccess::SetGroupFont(*this, WParam, LParam, Result, Delivery);
}

bool TGroupBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_PRINT)
	{
		Result = DefWindowProcW(GetHandle(), Message, WParam, LParam);
		return true;
	}
	if (Detail::TCheckAccess::Message(*this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TRadioButton::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TCheckAccess::Message(*this, GetHandle(), Message, WParam, LParam, Result))
		return true;
	return TButtonControl::NativeMessage(Message, WParam, LParam, Result);
}
