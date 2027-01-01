#pragma once
#include <dcl/windows_bars.hpp>
#include <dcl/persistence.hpp>

namespace StatusFixture
{
	inline constexpr char Root[] = "00000000000000000000000000000001";
	inline constexpr char Bar[] = "00000000000000000000000000000002";

	inline Dcl::TFormClassCatalog Catalog()
	{
		const std::array Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TStatusBar::StaticClass() };
		return Dcl::TFormClassCatalog(Types);
	}

	inline Dcl::TFormDocument Document(bool Events = false)
	{
		Dcl::TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = Root;
		Dcl::TFormNode F;
		F.Id = Root;
		F.Class = "TForm";
		F.Name = "StatusForm";
		F.HasParent = true;
		F.Components = { Bar };
		F.Properties = { { "Visible", false }, { "Geometry", Dcl::TControlGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } }) } };
		Dcl::TFormNode S;
		S.Id = Bar;
		S.Class = "TStatusBar";
		S.Name = "StatusBar";
		S.HasParent = true;
		S.Parent = Dcl::TDocumentReference(Root);
		S.Properties = { { "Panels",
			Dcl::TFormStatusBarPanelCollection(std::array{
				Dcl::TFormStatusBarPanel{ "Ready", 120 }, Dcl::TFormStatusBarPanel{ "Warning", -1, Dcl::TStatusBarPanelKind::Warning } }) } };
		if (Events)
			S.Events = { { "OnPanelDoubleClick", "PanelActivated" } };
		Data.Nodes = { F, S };
		Data.ZOrder.emplace_back(Root).Children = { Bar };
		Data.ZOrder.emplace_back(Bar);
		return D;
	}
}
