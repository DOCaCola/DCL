namespace Detail
{
	namespace
	{
		bool MnemonicEntry(const TWinControl& C)
		{
			if (C.GetMode() != TCreationMode::Runtime || !C.IsApplicationReady() || !C.HandleAllocated())
				return false;
			const auto Style = GetWindowLongPtrW(C.GetHandle(), GWL_STYLE);
			return (Style & WS_VISIBLE) && !(Style & WS_DISABLED);
		}

		bool MnemonicTabStop(const TWinControl& C)
		{
			return MnemonicEntry(C) && (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_TABSTOP);
		}

		const TWinControl& MnemonicRoot(const TWinControl& C)
		{
			auto* Root = &C;
			while (Root->GetParent())
				Root = Root->GetParent();
			return *Root;
		}

		struct TSpeedMnemonic
		{
			std::size_t Position;
			TComponentRef<TSpeedButton> Button;
		};

		void AppendMnemonicSequence(const TWinControl& Parent, TFormMnemonicAccess::TSequence& Result, std::vector<TSpeedMnemonic>* Speed = nullptr)
		{
			// ApplyZOrder inserts each stored child at HWND_TOP.
			for (auto I = Parent.GetControlCount(); I > 0; --I)
			{
				auto& Visual = Parent.GetControl(I - 1);
				if (Speed)
					if (auto* B = SpeedButtonOf(Visual); B && B->IsApplicationReady() && B->GetVisible() && B->GetEnabled())
						Speed->push_back({ Result.size(), TComponentRef<TSpeedButton>(*B) });
				auto* Child = TControlAccess::Window(Visual);
				if (!Child || !MnemonicEntry(*Child))
					continue;
				Result.emplace_back(*Child);
				if (GetWindowLongPtrW(Child->GetHandle(), GWL_EXSTYLE) & WS_EX_CONTROLPARENT)
					AppendMnemonicSequence(*Child, Result, Speed);
			}
		}
	}

	TFormMnemonicAccess::TSequence TFormMnemonicAccess::Sequence(const TWinControl& C)
	{
		TSequence Result;
		const auto& Root = MnemonicRoot(C);
		if (Root.GetMode() == TCreationMode::Runtime && Root.HandleAllocated())
			AppendMnemonicSequence(Root, Result);
		return Result;
	}

	wchar_t TFormMnemonicAccess::NormalizeCaptionKey(wchar_t Key)
	{
		if (Key)
			CharUpperBuffW(&Key, 1);
		return Key;
	}

	wchar_t TFormMnemonicAccess::CaptionKey(const TWinControl& C)
	{
		if (C.GetMode() != TCreationMode::Runtime || !C.GetParent())
			return 0;
		return NormalizeCaptionKey(C.CaptionMnemonic());
	}

	TComponentRef<TWinControl> TFormMnemonicAccess::Target(const TWinControl& C)
	{
		const auto Order = Sequence(C);
		if (std::none_of(Order.begin(), Order.end(),
				[&](const auto& Entry)
				{
					return Entry.Get() == &C;
				}))
			return {};
		return C.MnemonicTarget(Order);
	}

	wchar_t TFormMnemonicAccess::AccessKey(const TWinControl& C)
	{
		if (const auto Own = CaptionKey(C))
			return Own;
		const auto Order = Sequence(C);
		for (const auto& Entry : Order)
			if (auto* Owner = Entry.Get())
			{
				if (Owner == &C)
					continue;
				const auto Key = CaptionKey(*Owner);
				if (Key && Owner->MnemonicTarget(Order).Get() == &C)
					return Key;
			}
		return 0;
	}

	bool TFormMnemonicAccess::Dispatch(TForm& Form, wchar_t Key)
	{
		// Native default processing must not focus a hidden or inactive Form either.
		if (!IsWindowVisible(Form.GetHandle()) || GetActiveWindow() != Form.GetHandle() || !TFormAccess::Input(Form))
			return true;
		return DispatchCandidates<false>(Form, Key);
	}

	template<bool HiddenOwner>
	bool TFormMnemonicAccess::DispatchCandidates(TForm& Form, wchar_t Key)
	{
		Key = NormalizeCaptionKey(Key);
		if (!Key)
			return false;
		const auto Showing = [&](const TWinControl& C)
		{
			if constexpr (!HiddenOwner)
				return IsWindowVisible(C.GetHandle()) != FALSE;
			else
			{
				for (auto* Node = &C; Node != &Form; Node = Node->GetParent())
					if (!Node || !Node->HandleAllocated() || !(GetWindowLongPtrW(Node->GetHandle(), GWL_STYLE) & WS_VISIBLE))
						return false;
				return true;
			}
		};
		const auto Active = [&]
		{
			if constexpr (HiddenOwner)
				return true;
			else
				return GetActiveWindow() == Form.GetHandle();
		};
		const TComponentRef<TForm> Root(Form);
		const auto RootWindow = Form.Handle_;
		const auto RootNative = Form.NativeGeneration_;
		const auto Input = Form.Endpoint_->InputGeneration;
		TSequence Order;
		std::vector<TSpeedMnemonic> Speed;
		AppendMnemonicSequence(Form, Order, &Speed);
		auto NextSpeed = Speed.begin();
		for (std::size_t Position = 0; Position <= Order.size(); ++Position)
		{
			while (NextSpeed != Speed.end() && NextSpeed->Position == Position)
			{
				auto* B = (NextSpeed++)->Button.Get();
				if (B && B->GetParent() && Showing(*B->GetParent()) && Active() && TFormAccess::Input(*B->GetParent()) &&
					TControlInputAccess::Eligible(*B) && NormalizeCaptionKey(ParseCaption(B->GetCaption()).Mnemonic) == Key)
				{
					ActivateSpeedButton(*B);
					return true;
				}
			}
			if (Position == Order.size())
				break;
			const auto& Entry = Order[Position];
			auto* Owner = Entry.Get();
			if (!Owner)
				continue;
			std::optional<std::uint16_t> Toolbar;
			std::optional<TAccessiblePartId> RadioItem;
			if (Owner->GetClassIdentity().IsA(TToolBar::StaticIdentity()))
			{
				Toolbar = TBarAccess::MatchMnemonic(static_cast<TToolBar&>(*Owner), Key);
				if (!Toolbar)
					continue;
			}
			else if (auto* Group = TCheckAccess::ChoiceGroup(*Owner); Group && CaptionKey(*Owner) != Key)
			{
				RadioItem = TCheckAccess::MatchMnemonic(*Group, Key);
				if (!RadioItem)
					continue;
			}
			else if (CaptionKey(*Owner) != Key)
				continue;
			const auto Target = Toolbar || RadioItem ? Entry : Owner->MnemonicTarget(Order);
			auto* Control = Target.Get();
			if (!Control)
				continue;
			const auto OwnerWindow = Owner->Handle_, TargetWindow = Control->Handle_;
			const auto OwnerNative = Owner->NativeGeneration_, TargetNative = Control->NativeGeneration_;
			const auto OwnerParent = Owner->GetParent(), TargetParent = Control->GetParent();
			const auto OwnerParentRevision = Owner->ParentRevision_, TargetParentRevision = Control->ParentRevision_;
			const auto Current = [&]
			{
				Owner = Entry.Get();
				Control = Target.Get();
				return Root && Root.Get()->Handle_ == RootWindow && Root.Get()->NativeGeneration_ == RootNative &&
					Root.Get()->Endpoint_->InputGeneration == Input && Owner && Control && Owner->Handle_ == OwnerWindow &&
					Control->Handle_ == TargetWindow && Owner->NativeGeneration_ == OwnerNative && Control->NativeGeneration_ == TargetNative &&
					Owner->GetParent() == OwnerParent && Control->GetParent() == TargetParent && Owner->ParentRevision_ == OwnerParentRevision &&
					Control->ParentRevision_ == TargetParentRevision && TFormAccess::Physical(*Owner) == &Form &&
					TFormAccess::Physical(*Control) == &Form && Showing(*Owner) && Showing(*Control) && IsWindowEnabled(OwnerWindow) &&
					IsWindowEnabled(TargetWindow) && Active() && TFormAccess::Input(*Owner) && TFormAccess::Input(*Control);
			};
			if (!Current())
				continue;
			if (Toolbar)
				TBarAccess::Request(static_cast<TToolBar&>(*Owner), *Toolbar, false);
			else if (RadioItem)
				TCheckAccess::ExecuteMnemonic(static_cast<TGroupBox&>(*Owner), *RadioItem);
			else
				Owner->ExecuteMnemonic(*Control);
			return true;
		}
		return false;
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	bool TBarTestAccess::DispatchMnemonic(TForm& Form, wchar_t Key)
	{
		TDispatchScope Dispatch(Form.GetContext());
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		if (!TFormAccess::Input(Form))
			return true;
		const auto Result = TFormMnemonicAccess::DispatchCandidates<true>(Form, Key);
		TCallbackFailureScope::Check();
		return Result;
	}
#endif
}

wchar_t TWinControl::CaptionMnemonic() const
{
	return 0;
}

TComponentRef<TWinControl> TWinControl::MnemonicTarget(std::span<const TComponentRef<TWinControl>>) const
{
	const bool Eligible = Detail::TCheckAccess::RadioMember(*this) ? Detail::MnemonicEntry(*this) && GetTabStop() : Detail::MnemonicTabStop(*this);
	return Eligible ? TComponentRef<TWinControl>(*const_cast<TWinControl*>(this)) : TComponentRef<TWinControl>{};
}

void TWinControl::ExecuteMnemonic(TWinControl& Target)
{
	Detail::TFormAccess::Focus(Target, Target.GetHandle());
}

wchar_t TButtonControl::CaptionMnemonic() const
{
	return Detail::ParseCaption(HandleAllocated() ? Detail::NativeAccessibleButtonRead(*this).Caption : GetCaption()).Mnemonic;
}

void TButtonControl::ExecuteMnemonic(TWinControl&)
{
	if (!Detail::TCheckAccess::CheckedControl(*this))
	{
		Detail::TButtonAccess::DialogClick(*this);
		return;
	}
	Detail::TCheckAccess::ExecuteControlMnemonic(*this);
}

wchar_t TLabel::CaptionMnemonic() const
{
	if (!ShowAccelChar_)
		return 0;
	return Detail::ParseCaption(GetCaption()).Mnemonic;
}

TComponentRef<TWinControl> TLabel::GetFocusControl() const
{
	GetContext().CheckThread();
	return FocusControl_;
}

void TLabel::SetFocusControl(TComponentRef<TWinControl> Value)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, Value);
	if (Value.GetIdentity() == FocusControl_.GetIdentity())
		return;
	FocusControl_ = Value;
	FocusControlChanged(*this);
}

void TLabel::FocusControlChanged(TComponent& Owner)
{
	auto& Label = static_cast<TLabel&>(Owner);
	Detail::NativeAccessibleDialogChanged(Label);
}

HWND TLabel::MnemonicWindow() const
{
	auto* Form = Detail::TFormAccess::Physical(*this);
	if (!Form)
		return nullptr;
	if (auto* Target = FocusControl_.Get())
	{
		for (auto* Node = Target; Node != Form; Node = Node->GetParent())
		{
			if (!Node || !Detail::MnemonicEntry(*Node))
				return nullptr;
		}
		return Target->GetHandle();
	}
	return Detail::TFormAccess::NextTabStop(*Form, GetHandle(), false);
}

TComponentRef<TWinControl> TLabel::MnemonicTarget(std::span<const TComponentRef<TWinControl>>) const
{
	if (auto* Target = Detail::TFormAccess::InputControl(MnemonicWindow()))
		return TComponentRef<TWinControl>(*Target);
	return {};
}

void TLabel::ExecuteMnemonic(TWinControl& Target)
{
	Detail::TFormAccess::Focus(Target, MnemonicWindow());
}
