#pragma once
#include <dcl/forms.hpp>
#include <dcl/windows_graphics.hpp>
#include "paint_value_document.hpp"
#include "shape_image_document.hpp"

namespace DclPaintedTests
{
	inline constexpr char RootId[] = "00000000000000000000000000000001";
	inline constexpr char PaintId[] = "00000000000000000000000000000002";
	inline constexpr char BevelId[] = "00000000000000000000000000000003";
	inline constexpr char StyleId[] = "00000000000000000000000000000004";

	inline auto Components()
	{
		return Dcl::CreateFullFormComponentSet(std::array{
			Dcl::MakeFormComponentRegistration<DclTests::PaintValues::TPaintData>("DclTests::PaintValues::TPaintData", "paint_value_document.hpp") });
	}

	inline Dcl::TPenValue Pen()
	{
		return { Dcl::TRgbColor{ 11, 22, 33 }, 2, Dcl::TPenStyle::DashDot, Dcl::TPenMode::ExclusiveOr };
	}

	inline Dcl::TBrushValue Brush()
	{
		return { Dcl::TRgbColor{ 44, 55, 66 }, Dcl::TBrushStyle::Cross };
	}

	inline Dcl::TFormDocument Document()
	{
		using namespace Dcl;
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = RootId;
		TFormNode Root;
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "PaintedControls";
		Root.HasParent = true;
		Root.Components = { PaintId, BevelId, StyleId, DclShapeImageTests::ShapeId, DclShapeImageTests::ImageId };
		Root.Properties = { { "Visible", false } };
		Data.Nodes.push_back(Root);
		TFormNode Paint;
		Paint.Id = PaintId;
		Paint.Class = "TPaintBox";
		Paint.Name = "Canvas";
		Paint.HasParent = true;
		Paint.Parent = TDocumentReference(RootId);
		Paint.Properties = { { "Geometry", TControlGeometry{ TChildGeometry{ { 10, 10 }, 100, 80 } } } };
		Paint.Events = { { "OnPaint", "Painted" } };
		Data.Nodes.push_back(Paint);
		TFormNode Bevel;
		Bevel.Id = BevelId;
		Bevel.Class = "TBevel";
		Bevel.Name = "Edge";
		Bevel.HasParent = true;
		Bevel.Parent = TDocumentReference(RootId);
		Bevel.Properties = { { "Geometry", TControlGeometry{ TChildGeometry{ { 120, 10 }, 50, 80 } } }, { "Shape", std::int64_t{ 1 } },
			{ "Style", std::int64_t{ 1 } } };
		Bevel.Events = { { "OnClick", "EdgeClicked" } };
		Data.Nodes.push_back(Bevel);
		TFormNode Style;
		Style.Id = StyleId;
		Style.Class = "TPaintData";
		Style.Name = "Styles";
		Style.Properties = { { "Pen", Pen() }, { "Brush", Brush() } };
		Data.Nodes.push_back(Style);
		TFormNode Shape;
		Shape.Id = DclShapeImageTests::ShapeId;
		Shape.Class = "TShape";
		Shape.Name = "Shape";
		Shape.HasParent = true;
		Shape.Parent = TDocumentReference(RootId);
		Shape.Properties = { { "Geometry", TControlGeometry{ TChildGeometry{ { 10, 110 }, 50, 40 } } }, { "Shape", std::int64_t{ 5 } },
			{ "Pen", Pen() }, { "Brush", Brush() } };
		Shape.Events = { { "OnClick", "ShapeClicked" } };
		Data.Nodes.push_back(Shape);
		TFormNode Image;
		Image.Id = DclShapeImageTests::ImageId;
		Image.Class = "TImage";
		Image.Name = "Picture";
		Image.HasParent = true;
		Image.Parent = TDocumentReference(RootId);
		Image.Properties = { { "Geometry", TControlGeometry{ TChildGeometry{ { 70, 110 }, 60, 30 } } }, { "Picture", DclShapeImageTests::Pixels() },
			{ "Stretch", true }, { "Center", true }, { "Proportional", true }, { "Transparent", true }, { "AutoSize", false } };
		Image.Events = { { "OnMouseDown", "PictureDown" } };
		Data.Nodes.push_back(Image);
		Data.ZOrder.emplace_back(RootId);
		Data.ZOrder.back().Children = { PaintId, BevelId, Shape.Id, Image.Id };
		return NormalizeForm(D, Components()->GetCatalog());
	}
}
