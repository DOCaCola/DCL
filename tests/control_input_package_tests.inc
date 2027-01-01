void InputPackageIdentity()
{
	auto Profile = Load({ dcl_meter_package_test });
	const auto Set = Profile.GetComponents();
	const auto* Type = Set->GetRegistry().Find("TExampleMeter");
	CHECK(Type);
	const auto* Event = Type->FindEvent("OnMouseDown");
	CHECK(Event);
	CHECK(Event->GetSignature() == TEvent<const TMouseEventArgs&>::Signature());
	TUiContext Ui;
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto Meter = Set->GetRegistry().Create("TExampleMeter", TConstructionContext(Ui));
	unsigned Calls = 0;
	const TMouseEventArgs Args{ TMouseButton::X1, TShiftState::Control, { -8, 11 } };
	Event->Get(*Meter).As<const TMouseEventArgs&>().BindRuntime(*Root,
		[&](TComponent& Sender, const TMouseEventArgs& Value)
		{
			CHECK(&Sender == Meter.get() && &Value == &Args && Value.Button == TMouseButton::X1);
			CHECK((Value.Shift == TShiftState::Control && Value.ClientPosition == TPixelPoint{ -8, 11 }));
			++Calls;
		});
	Event->Get(*Meter).As<const TMouseEventArgs&>().Invoke(Args);
	CHECK(Calls == 1);
	const auto* Key = Type->FindEvent("OnKeyDown");
	const auto* Character = Type->FindEvent("OnKeyPress");
	CHECK(Key && Key->GetSignature() == TEvent<TKeyEventArgs&>::Signature());
	CHECK(Character && Character->GetSignature() == TEvent<TKeyPressArgs&>::Signature());
	TKeyEventArgs KeyArgs{ VK_F23, TShiftState::Alt };
	TKeyPressArgs CharacterArgs{ L'A' };
	Key->Get(*Meter).As<TKeyEventArgs&>().BindRuntime(*Root,
		[&](TComponent& Sender, TKeyEventArgs& Value)
		{
			CHECK(&Sender == Meter.get() && &Value == &KeyArgs);
			Value.Key = 0;
			++Calls;
		});
	Character->Get(*Meter).As<TKeyPressArgs&>().BindRuntime(*Root,
		[&](TComponent& Sender, TKeyPressArgs& Value)
		{
			CHECK(&Sender == Meter.get() && &Value == &CharacterArgs);
			Value.Character = L'B';
			++Calls;
		});
	Key->Get(*Meter).As<TKeyEventArgs&>().Invoke(KeyArgs);
	Character->Get(*Meter).As<TKeyPressArgs&>().Invoke(CharacterArgs);
	CHECK(KeyArgs.Key == 0 && CharacterArgs.Character == L'B' && Calls == 3);
	std::puts(
		"INPUT_PACKAGE signature=public_const_mouse,mutable_key,mutable_character ABI=17 old16=refused provider_dispatch=1 argument_identity=exact");
}
