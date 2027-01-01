void PaintedPlanning()
{
	const auto D = DclPaintedTests::Document();
	const auto Components = DclPaintedTests::Components();
	const auto Header = Render(D, "PaintedControls", *Components),
			   Methods = Render(D, "PaintedControls", *Components, OutputKind::HandlerDeclarations);
	CHECK(
		Header == Render(D, "PaintedControls", *Components) && Methods == Render(D, "PaintedControls", *Components, OutputKind::HandlerDeclarations));
	CHECK(Header.find("#include <dcl/windows_graphics.hpp>") != Header.npos);
	CHECK(Header.find("#include <paint_value_document.hpp>") != Header.npos);
	CHECK(Header.find("DCL_PACKAGE_ABI_REVISION == 188u") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_Painted, Dcl::TPaintEventArgs&>") != Header.npos);
	CHECK(Methods.find("void Handle_Painted(Dcl::TComponent&, Dcl::TPaintEventArgs&);") != Methods.npos);
	CHECK(Methods.find("void Handle_EdgeClicked(Dcl::TComponent&);") != Methods.npos);
	CHECK(Methods.find("void Handle_ShapeClicked(Dcl::TComponent&);") != Methods.npos);
	CHECK(Methods.find("void Handle_PictureDown(Dcl::TComponent&, const Dcl::TMouseEventArgs&);") != Methods.npos);
	CHECK(Header.find("Dcl::TShape") != Header.npos && Header.find("Dcl::TImage") != Header.npos);
	CHECK(!std::is_copy_constructible_v<Dcl::TPaintCanvas> && !std::is_move_constructible_v<Dcl::TPaintCanvas>);
	CHECK(Dcl::TEventCppType<Dcl::TPaintEventArgs>::Name == "Dcl::TPaintEventArgs");
	auto Bad = D;
	Bad.GetData().Nodes[2].Events[0].Symbol = "Painted";
	CHECK(Throws<Error>(
		[&]
		{
			Render(Bad, "PaintedControls", *Components);
		}));
	std::puts(
		"PAINTED_BINDING_PLAN fields=5 shape_image=typed typed_paint=mutable_canvas noncopyable=1 includes=public style_values=embedded deterministic=1 signature_collision=refused ABI=17");
}
