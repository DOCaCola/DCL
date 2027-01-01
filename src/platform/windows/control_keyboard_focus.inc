namespace
{
	TShiftState KeyShift(bool AltContext) noexcept
	{
		TShiftState Value = TShiftState::None;
		for (const auto& [Key, Flag] : std::array{
				 std::pair{ VK_SHIFT, TShiftState::Shift }, std::pair{ VK_CONTROL, TShiftState::Control }, std::pair{ VK_MENU, TShiftState::Alt } })
			if (GetKeyState(Key) & 0x8000)
				Value = Value | Flag;
		if (AltContext)
			Value = Value | TShiftState::Alt;
		return Value;
	}
}

bool TControlInputFrame::Before(WPARAM& Value)
{
	// Sent keys bypass the application pump, including keys sent to an inner editor.
	if (KeyMessage && (ConsumeGestureEscape(Message, Value, Repeat) || (Transport && DragModifier(*Transport.Get()->Session_, Message, Value))))
		return false;
	if (Relevant && Wheel)
		return BeforeWheel();
	if (!Relevant || !KeyMessage)
		return true;
	if (!Current())
		return false;
	NativePhase = false;
	const bool Character = Message == WM_CHAR || Message == WM_SYSCHAR;
	const bool Down = Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN;
	const auto Mask = Character ? InputKeyPress : Down ? InputKeyDown : InputKeyUp;
	TKeyEventArgs Key{ static_cast<std::uint16_t>(Value), KeyShift(AltContext) };
	TKeyPressArgs CharacterArgs{ static_cast<wchar_t>(Value) };
	const auto Deliver = [&](TWinControl& Receiver)
	{
		auto& State = *Receiver.Input_;
		if (Receiver.GetClassIdentity().GetTraits().InputEvents & Mask)
		{
			if (Character)
				ApplicationCallback(
					[&]
					{
						State.KeyPress.Invoke(CharacterArgs);
					});
			else if (Down)
				ApplicationCallback(
					[&]
					{
						State.KeyDown.Invoke(Key);
					});
			else
				ApplicationCallback(
					[&]
					{
						State.KeyUp.Invoke(Key);
					});
		}
	};
	if (auto* Form = TControlAccess::Form(*Root.Get()); Form && Form != Source.Get() && Form->GetKeyPreview())
	{
		Deliver(*Form);
		if (!Current() || (Character ? !CharacterArgs.Character : !Key.Key))
			return false;
	}
	Deliver(static_cast<TWinControl&>(*Source.Get()));
	if (!Current() || (Character ? !CharacterArgs.Character : !Key.Key))
		return false;
	Value = Character ? static_cast<WPARAM>(CharacterArgs.Character) : static_cast<WPARAM>(Key.Key);
	NativePhase = true;
	return true;
}

void TControlInputAccess::Focus(TWinControl& Receiver, UINT Message, WPARAM Related, std::uint64_t Before)
{
	const auto RootOf = [](TWinControl* C)
	{
		while (C->Parent_)
			C = C->Parent_;
		return C;
	};
	auto* const Root = RootOf(&Receiver);
	if (Root->Input_->FocusRevision != Before)
		return;
	const auto Session = Receiver.Session_;
	auto* Next = Message == WM_SETFOCUS ? &Receiver : TFormAccess::InputControl(reinterpret_cast<HWND>(Related));
	if (Message == WM_KILLFOCUS)
		for (const auto& Weak : Session->Widgets)
			if (const auto State = Weak.lock())
				if (auto* Owner = State->Self.Get();
					Owner && std::ranges::find(Owner->Input_->InputWindows, reinterpret_cast<HWND>(Related)) != Owner->Input_->InputWindows.end())
				{
					Next = Owner;
					break;
				}
	// Focus leaving the physical Form keeps its remembered path without events.
	if (Message == WM_KILLFOCUS && (Next == &Receiver || !Next || RootOf(Next) != Root))
		return;
	const auto Current = [](const TControlFocusEntry& E)
	{
		auto* C = E.Source.Get();
		return C && C->NativeGeneration_ == E.Native && C->ParentRevision_ == E.Parent && Eligible(*C);
	};
	auto& Path = Root->Input_->FocusPath;
	auto Invalid = std::find_if(Path.begin(), Path.end(),
		[&](const auto& E)
		{
			return !Current(E);
		});
	Path.erase(Invalid, Path.end());
	if (Message == WM_KILLFOCUS && (Path.empty() || Path.back().Source.Get() != &Receiver))
		return;
	std::vector<TControlFocusEntry> Desired;
	for (auto* C = Next; C; C = C->Parent_)
	{
		if (!Eligible(*C))
		{
			Desired.clear();
			break;
		}
		Desired.push_back({ TComponentRef<TWinControl>(*C), C->NativeGeneration_, C->ParentRevision_ });
	}
	std::reverse(Desired.begin(), Desired.end());
	std::size_t Common = 0;
	while (Common < Desired.size() && Common < Path.size() && Desired[Common].Source.GetIdentity() == Path[Common].Source.GetIdentity())
		++Common;
	const auto Serial = ++Root->Input_->FocusRevision;
	const TComponentRef<TWinControl> Scope(*Root);
	const auto Unchanged = [&]
	{
		return Scope.Get() == Root && Root->Input_->FocusRevision == Serial;
	};
	const auto Notify = [&](const TControlFocusEntry& Entry, bool Enter)
	{
		if (!Current(Entry))
			return false;
		auto* C = Entry.Source.Get();
		auto& Event = Enter ? C->Input_->Enter : C->Input_->Exit;
		if (!(C->GetClassIdentity().GetTraits().InputEvents & (Enter ? InputEnter : InputExit)))
			return true;
		UINT NativeMessage = WM_NULL;
		TControlInputFrame Frame(*C, C->Handle_, NativeMessage, 0, 0, nullptr, nullptr, true);
		if (!Frame.Current())
			return false;
		Frame.NativePhase = false;
		ApplicationCallback(
			[&]
			{
				Event.Invoke();
			});
		return Unchanged() && Frame.Current() && Current(Entry);
	};
	while (Path.size() > Common)
	{
		auto Entry = Path.back();
		Path.pop_back();
		if (!Notify(Entry, false) || !Unchanged())
			return;
	}
	if (Message == WM_KILLFOCUS)
		return;
	for (std::size_t I = Common; I < Desired.size(); ++I)
	{
		if (!Unchanged() || !Current(Desired[I]))
			return;
		Path.push_back(Desired[I]);
		if (!Notify(Desired[I], true))
			return;
	}
	if (!Unchanged() ||
		std::any_of(Desired.begin(), Desired.end(),
			[&](const auto& E)
			{
				return !Current(E);
			}))
		return;
	if (!Desired.empty() && TScrollingAccess::HasScrollableAncestor(*Desired.back().Source.Get()))
	{
		TFormAccess::RevealFocus(*Desired.back().Source.Get());
		if (!Unchanged() ||
			std::any_of(Desired.begin(), Desired.end(),
				[&](const auto& E)
				{
					return !Current(E);
				}))
			return;
	}
}
