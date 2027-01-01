#pragma once
#include <cstdio>
#include "NativeRanges.hpp"
#include "native_range_document.hpp"

class TNativeRangeGeneratedForm : public Dcl::TForm
{
public:
	explicit TNativeRangeGeneratedForm(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_NativeRanges::Fields FormFields;
	unsigned Calls = 0;
#include "NativeRanges.handlers.inc"
};

inline void TNativeRangeGeneratedForm::Handle_TrackChanged(Dcl::TComponent&)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_BuddyChanged(Dcl::TComponent&)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_BuddyAccepted(Dcl::TComponent&)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_BuddyCanceled(Dcl::TComponent&)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_SpinChanging(Dcl::TComponent&, Dcl::TUpDownChangingArgs& A)
{
	++Calls;
	A.Allow = false;
}

inline void TNativeRangeGeneratedForm::Handle_SpinClick(Dcl::TComponent&, Dcl::TUpDownDirection)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_BarChanged(Dcl::TComponent&)
{
	++Calls;
}

inline void TNativeRangeGeneratedForm::Handle_BarScroll(Dcl::TComponent&, Dcl::TScrollBarScrollArgs& A)
{
	++Calls;
	A.Position = A.Previous;
}

inline void VerifyNativeRangeGeneratedConsumer()
{
	using namespace Dcl;
	const auto Require = [](bool V)
	{
		if (!V)
			throw std::runtime_error("Native range generated consumer contract failed.");
	};
	TUiContext Ui;
	const auto Adapter = DclForm_NativeRanges::MakeAdapter<TNativeRangeGeneratedForm>();
	TFormLoadOptions O;
	O.Components = DclForm_NativeRanges::MakeComponentSet();
	const auto SourceDocument = Dcl::ReadForm(DclForm_NativeRanges::GetSource(), DclForm_NativeRanges::MakeComponentSet()->GetCatalog());
	auto Loaded = DclForm_NativeRanges::Load(Ui, { .RuntimeAdapter = &Adapter });
	auto& Root = dynamic_cast<TNativeRangeGeneratedForm&>(Loaded.GetRoot());
	auto& F = Root.FormFields;
	Require(F.Field_Track && F.Field_Progress && F.Field_Buddy && F.Field_Bar && F.Field_Spin);
	Require(F.Field_Spin.Get()->GetAssociate().Get() == F.Field_Buddy.Get() && F.Field_Spin.Get()->GetIncrement() == 2);
	F.Field_Track.Get()->GetOnChange().Invoke();
	TUpDownChangingArgs Args{ 0, 2, TUpDownDirection::Up };
	F.Field_Spin.Get()->GetOnChanging().Invoke(Args);
	Require(!Args.Allow && Args.Previous == 0 && Args.Proposed == 2 && Args.Direction == TUpDownDirection::Up);
	F.Field_Spin.Get()->GetOnClick().Invoke(TUpDownDirection::Down);
	Require(Root.Calls == 3);
	Require(F.Field_Bar.Get()->GetKind() == TScrollBarKind::Vertical && F.Field_Bar.Get()->GetPageSize() == 10);
	TScrollBarScrollArgs Scroll{ TScrollCode::Track, 50, 80 };
	F.Field_Bar.Get()->GetOnScroll().Invoke(Scroll);
	F.Field_Bar.Get()->GetOnChange().Invoke();
	Require(Root.Calls == 5 && Scroll.Position == 50);
	const auto Captured = CaptureForm(Loaded);
	Require(Captured.GetDocument() == SourceDocument);
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, WriteForm(Captured.GetDocument(), O.Components->GetCatalog()), O);
	Require(Design.GetSource() == SourceDocument && !Design.GetRoot().IsApplicationReady());
	for (const auto& N : Design.GetSource().GetData().Nodes)
		for (const auto& E : N.Events)
		{
			auto& C = *Design.GetReference(N.Id).Get();
			Require(O.Components->Describe(C).FindEvent(E.Name)->Get(C).GetBindingKind() == TEventBindingKind::Empty);
		}
	std::puts("NATIVE_RANGES_GENERATED fields=5 signatures=notify,changing,direction,scroll capture=exact design=empty");
}
