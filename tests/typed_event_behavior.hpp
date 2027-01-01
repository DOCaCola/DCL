#pragma once
#include "TypedEvents.hpp"
#include "typed_event_document.hpp"

class TTypedGeneratedForm : public Dcl::TForm
{
public:
	explicit TTypedGeneratedForm(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_TypedEvents::Fields FormFields;
	unsigned Calls = 0;
#include "TypedEvents.handlers.inc"
};

inline void TTypedGeneratedForm::Handle_OnNotify(Dcl::TComponent&)
{
	++Calls;
}

inline void TTypedGeneratedForm::Handle_OnChanging(Dcl::TComponent&, DclTestEvents::TChangingArgs& A)
{
	++Calls;
	A.Allow = false;
}

inline void TTypedGeneratedForm::Handle_OnClick(Dcl::TComponent&, DclTestEvents::TDirection)
{
	++Calls;
}

inline void TTypedGeneratedForm::Handle_OnKey(Dcl::TComponent&, DclTestEvents::TKeyArgs& A)
{
	++Calls;
	A.Key = 0;
}

inline void TTypedGeneratedForm::Handle_OnPress(Dcl::TComponent&, DclTestEvents::TKeyPressArgs& A)
{
	++Calls;
	A.Character = 0;
}

inline void TTypedGeneratedForm::Handle_OnMouse(Dcl::TComponent&, const DclTestEvents::TMouseArgs&)
{
	++Calls;
}

inline void TTypedGeneratedForm::Handle_OnClose(Dcl::TComponent&, DclTestEvents::TCloseQueryArgs& A)
{
	++Calls;
	A.CanClose = false;
}

inline void TTypedGeneratedForm::Handle_OnPair(Dcl::TComponent&, DclTestEvents::TDirection, DclTestEvents::TCloseQueryArgs& A)
{
	++Calls;
	A.CanClose = false;
}

inline void VerifyTypedGeneratedConsumer()
{
	const auto Require = [](bool Value)
	{
		if (!Value)
			throw std::runtime_error("Typed generated consumer contract failed.");
	};
	Dcl::TUiContext Ui;
	const auto Adapter = DclForm_TypedEvents::MakeAdapter<TTypedGeneratedForm>();
	Dcl::TFormLoadOptions O;
	O.Components = DclForm_TypedEvents::MakeComponentSet();
	const auto SourceDocument = Dcl::ReadForm(DclForm_TypedEvents::GetSource(), DclForm_TypedEvents::MakeComponentSet()->GetCatalog());
	auto Loaded = DclForm_TypedEvents::Load(Ui, { .RuntimeAdapter = &Adapter });
	auto& R = dynamic_cast<TTypedGeneratedForm&>(Loaded.GetRoot());
	auto& E = *R.FormFields.Field_Events.Get();
	DclTestEvents::Fire(E);
	Require(R.Calls == 8);
	DclTestEvents::TCloseQueryArgs Q;
	E.Close.Invoke(Q);
	Require(!Q.CanClose && R.Calls == 9);
	Dcl::TFormCaptureOptions CO;
	CO.Components = O.Components;
	const auto Captured = Dcl::CaptureForm(Loaded, CO);
	Require(Captured.GetDocument() == SourceDocument);
	O.Mode = Dcl::TConstructionMode::Design();
	auto Design = Dcl::LoadForm(Ui, Dcl::WriteForm(Captured.GetDocument(), O.Components->GetCatalog()), O);
	auto& Inert = *Design.GetReference<DclTestEvents::TEventComponent>(DclTestEvents::EventId).Get();
	DclTestEvents::Fire(Inert);
	for (const auto& Event : Inert.StaticClass().GetDeclaredEvents())
		Require(Event.Get(Inert).GetBindingKind() == Dcl::TEventBindingKind::Empty);
	Require(Design.GetSource() == SourceDocument);
}
