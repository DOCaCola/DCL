#pragma once
#include "PaintedControls.hpp"
#include "painted_controls_document.hpp"
#include "painted_memory_dc.hpp"

class TPaintedGeneratedForm : public Dcl::TForm
{
public:
	explicit TPaintedGeneratedForm(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_PaintedControls::Fields FormFields;
	unsigned PaintCalls = 0, Clicks = 0, ShapeClicks = 0, PictureDowns = 0;
#include "PaintedControls.handlers.inc"
};

inline void TPaintedGeneratedForm::Handle_Painted(Dcl::TComponent& Sender, Dcl::TPaintEventArgs& A)
{
	if (&Sender != FormFields.Field_Canvas.Get())
		throw std::runtime_error("Generated paint sender mismatch.");
	++PaintCalls;
	auto& Styles = *FormFields.Field_Styles.Get();
	A.Canvas.Rectangle(A.Canvas.GetBounds(), Styles.GetPen(), Styles.GetBrush());
}

inline void TPaintedGeneratedForm::Handle_EdgeClicked(Dcl::TComponent&)
{
	++Clicks;
}

inline void TPaintedGeneratedForm::Handle_ShapeClicked(Dcl::TComponent& Sender)
{
	if (&Sender != FormFields.Field_Shape.Get())
		throw std::runtime_error("Generated shape sender mismatch.");
	++ShapeClicks;
}

inline void TPaintedGeneratedForm::Handle_PictureDown(Dcl::TComponent& Sender, const Dcl::TMouseEventArgs&)
{
	if (&Sender != FormFields.Field_Picture.Get())
		throw std::runtime_error("Generated Picture sender mismatch.");
	++PictureDowns;
}

inline void VerifyPaintedGeneratedConsumer()
{
	using namespace Dcl;
	const auto Require = [](bool V)
	{
		if (!V)
			throw std::runtime_error("Painted generated consumer contract failed.");
	};
	TUiContext Ui;
	TApplication App(Ui);
	const auto Adapter = DclForm_PaintedControls::MakeAdapter<TPaintedGeneratedForm>();
	TFormLoadOptions O;
	O.Components = DclForm_PaintedControls::MakeComponentSet();
	const auto SourceDocument = Dcl::ReadForm(DclForm_PaintedControls::GetSource(), DclForm_PaintedControls::MakeComponentSet()->GetCatalog());
	auto Loaded = DclForm_PaintedControls::Load(Ui, { .RuntimeAdapter = &Adapter });
	auto& Root = dynamic_cast<TPaintedGeneratedForm&>(Loaded.GetRoot());
	auto& Paint = *Root.FormFields.Field_Canvas.Get();
	auto& Bevel = *Root.FormFields.Field_Edge.Get();
	auto& Styles = *Root.FormFields.Field_Styles.Get();
	Require(Styles.GetPen() == DclPaintedTests::Pen() && Styles.GetBrush() == DclPaintedTests::Brush());
	Require(Paint.GetParent() == &Root && Bevel.GetParent() == &Root && Root.GetControlCount() == 4);
	Root.Realize();
	DclTests::TPaintedMemoryDc Dc(800, 600);
	Dc.Fill(RGB(1, 2, 3));
	SendMessageW(Root.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	Require(Root.PaintCalls == 1 && !App.GetLastException() && !App.GetLastDeferredFailure());
	Bevel.GetOnClick().Invoke();
	Require(Root.Clicks == 1);
	auto& Shape = *Root.FormFields.Field_Shape.Get();
	auto& Image = *Root.FormFields.Field_Picture.Get();
	Require(Shape.GetShape() == TShapeKind::Circle && Shape.GetPen() == DclPaintedTests::Pen() && Shape.GetBrush() == DclPaintedTests::Brush());
	Require(Image.GetPicture() == DclShapeImageTests::Pixels() && Image.GetStretch() && Image.GetCenter() && Image.GetProportional() &&
		Image.GetTransparent() && !Image.GetAutoSize());
	const auto Click = [&](TControl& C)
	{
		const auto B = *C.GetNativeBounds();
		const auto P = MAKELPARAM(B.Left + B.Width / 2, B.Top + B.Height / 2);
		SendMessageW(Root.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, P);
		SendMessageW(Root.GetHandle(), WM_LBUTTONUP, 0, P);
	};
	Click(Shape);
	Click(Image);
	Require(Root.ShapeClicks == 1 && Root.PictureDowns == 1 && !GetCapture());
	const auto Captured = CaptureForm(Loaded, { .Components = O.Components });
	Require(Captured.GetDocument() == SourceDocument);
	Root.ReleaseHandle();
	O.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, WriteForm(Captured.GetDocument(), O.Components->GetCatalog()), O);
	auto& DPaint = *Design.GetReference<TPaintBox>(DclPaintedTests::PaintId).Get();
	auto& DBevel = *Design.GetReference<TBevel>(DclPaintedTests::BevelId).Get();
	Require(Design.GetSource() == SourceDocument && !Design.GetRoot().IsApplicationReady());
	Require(DPaint.GetOnPaint().GetBindingKind() == TEventBindingKind::Empty && DBevel.GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
	Require(Design.GetReference<TShape>(DclShapeImageTests::ShapeId).Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty &&
		Design.GetReference<TImage>(DclShapeImageTests::ImageId).Get()->GetOnMouseDown().GetBindingKind() == TEventBindingKind::Empty);
	std::puts(
		"PAINTED_GENERATED fields=5 shape_image=exact native_mouse=typed paint_signature=mutable_borrowed_canvas pen_brush=exact capture=exact design=empty");
}
