#pragma once
#include "ControlInput.hpp"

class TControlInputGeneratedForm : public Dcl::TForm
{
public:
	explicit TControlInputGeneratedForm(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_ControlInput::Fields FormFields;
	unsigned Calls = 0;
	Dcl::TMouseButton Button = Dcl::TMouseButton::Left;
	Dcl::TPixelPoint Position{};
#include "ControlInput.handlers.inc"
};

inline void TControlInputGeneratedForm::Handle_KeyDown(Dcl::TComponent&, Dcl::TKeyEventArgs& A)
{
	++Calls;
	A.Key = 0;
}

inline void TControlInputGeneratedForm::Handle_KeyUp(Dcl::TComponent&, Dcl::TKeyEventArgs& A)
{
	++Calls;
	A.Key = VK_F24;
}

inline void TControlInputGeneratedForm::Handle_KeyPress(Dcl::TComponent&, Dcl::TKeyPressArgs& A)
{
	++Calls;
	A.Character = L'Z';
}

inline void TControlInputGeneratedForm::Handle_FocusEnter(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_FocusExit(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_Click(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_Double(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_Enter(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_Leave(Dcl::TComponent&)
{
	++Calls;
}

inline void TControlInputGeneratedForm::Handle_MouseDown(Dcl::TComponent&, const Dcl::TMouseEventArgs& A)
{
	++Calls;
	Button = A.Button;
	Position = A.ClientPosition;
}

inline void TControlInputGeneratedForm::Handle_MouseUp(Dcl::TComponent&, const Dcl::TMouseEventArgs& A)
{
	++Calls;
	Button = A.Button;
	Position = A.ClientPosition;
}

inline void TControlInputGeneratedForm::Handle_MouseMove(Dcl::TComponent&, const Dcl::TMouseMoveArgs& A)
{
	++Calls;
	Position = A.ClientPosition;
}

inline void VerifyControlInputGeneratedConsumer()
{
	using namespace Dcl;
	const auto Require = [](bool V)
	{
		if (!V)
			throw std::runtime_error("Control input generated consumer contract failed.");
	};
	TUiContext Ui;
	const auto Adapter = DclForm_ControlInput::MakeAdapter<TControlInputGeneratedForm>();
	TFormLoadOptions O;
	O.Components = DclForm_ControlInput::MakeComponentSet();
	const auto SourceDocument = Dcl::ReadForm(DclForm_ControlInput::GetSource(), DclForm_ControlInput::MakeComponentSet()->GetCatalog());
	auto Loaded = DclForm_ControlInput::Load(Ui, { .RuntimeAdapter = &Adapter });
	auto& Root = dynamic_cast<TControlInputGeneratedForm&>(Loaded.GetRoot());
	Require(Root.GetActiveControl().Get() == Root.FormFields.Field_Memo.Get());
	auto& P = *Root.FormFields.Field_Panel.Get();
	const TMouseEventArgs Mouse{ TMouseButton::X2, TShiftState::Control, { -9, 17 } };
	const TMouseMoveArgs Move{ TShiftState::Shift, { -31, -7 } };
	P.GetOnMouseDown().Invoke(Mouse);
	Require(Root.Button == TMouseButton::X2 && Root.Position == Mouse.ClientPosition);
	P.GetOnMouseMove().Invoke(Move);
	Require(Root.Position == Move.ClientPosition);
	P.GetOnMouseUp().Invoke(Mouse);
	P.GetOnClick().Invoke();
	P.GetOnDblClick().Invoke();
	P.GetOnMouseEnter().Invoke();
	P.GetOnMouseLeave().Invoke();
	Require(Root.Calls == 7 && Root.GetKeyPreview());
	TKeyEventArgs Key{ VK_F23, TShiftState::Control };
	TKeyPressArgs Character{ L'a' };
	Root.GetOnKeyDown().Invoke(Key);
	Require(Key.Key == 0);
	Root.GetOnKeyUp().Invoke(Key);
	Require(Key.Key == VK_F24);
	Root.GetOnKeyPress().Invoke(Character);
	Require(Character.Character == L'Z');
	P.GetOnEnter().Invoke();
	P.GetOnExit().Invoke();
	Require(Root.Calls == 12);
	THandlerTable<TControlInputGeneratedForm> Overloads(Root);
	Overloads.Register<&TControlInputGeneratedForm::Handle_MouseDown>("SharedPointer");
	Overloads.Register<&TControlInputGeneratedForm::Handle_MouseMove>("SharedPointer");
	TEvent<const TMouseEventArgs&> Down(P);
	TEvent<const TMouseMoveArgs&> Movement(P);
	TEvent<> Wrong(P);
	Down.BindNamed(Overloads, "SharedPointer");
	Movement.BindNamed(Overloads, "SharedPointer");
	Down.Invoke(Mouse);
	Movement.Invoke(Move);
	Require(Root.Calls == 14 && Root.Position == Move.ClientPosition);
	bool Refused = false;
	try
	{
		Wrong.BindNamed(Overloads, "SharedPointer");
	}
	catch (const std::invalid_argument&)
	{
		Refused = true;
	}
	Require(Refused && Wrong.GetBindingKind() == TEventBindingKind::Empty);
	for (TCustomPopupEdit* Face :
		std::array<TCustomPopupEdit*, 3>{ Root.FormFields.Field_Topics.Get(), Root.FormFields.Field_Lookup.Get(), Root.FormFields.Field_Memo.Get() })
	{
		const auto Before = Root.Calls;
		Face->GetOnEnter().Invoke();
		Face->GetOnMouseDown().Invoke(Mouse);
		Key.Key = VK_F23;
		Face->GetOnKeyDown().Invoke(Key);
		Face->GetOnExit().Invoke();
		Require(Root.Calls == Before + 4 && Root.Position == Mouse.ClientPosition && Key.Key == 0);
	}
	const auto Captured = CaptureForm(Loaded);
	Require(Captured.GetDocument() == SourceDocument);
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, WriteForm(Captured.GetDocument(), O.Components->GetCatalog()), O);
	Require(Design.GetSource() == SourceDocument && !Design.GetRoot().IsApplicationReady() && !Design.GetRoot().HandleAllocated());
	for (const auto& N : Design.GetSource().GetData().Nodes)
		for (const auto& E : N.Events)
		{
			auto& C = *Design.GetReference(N.Id).Get();
			Require(Dcl::GetBuiltinFormComponents()->Describe(C).FindEvent(E.Name)->Get(C).GetBindingKind() == TEventBindingKind::Empty);
		}
	std::puts("CONTROL_INPUT_GENERATED fields=4 signatures=notify,const_mouse,const_move,mutable_key,mutable_character capture=exact design=empty");
}
