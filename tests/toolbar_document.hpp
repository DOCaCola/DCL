#pragma once
#include <dcl/windows_bars.hpp>
#include "main_menu_document.hpp"
#include "image_list_document.hpp"

namespace ToolbarFixture
{
	inline constexpr char Bar[] = "00000000000000000000000000000030", Local[] = "00000000000000000000000000000031",
						  Bound[] = "00000000000000000000000000000032", Separator[] = "00000000000000000000000000000033",
						  Button[] = "00000000000000000000000000000034", Images[] = "00000000000000000000000000000035";

	inline Dcl::TFormClassCatalog Catalog()
	{
		const std::array T{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TPanel::StaticClass(), &Dcl::TButton::StaticClass(),
			&Dcl::TLabel::StaticClass(), &Dcl::TTextEdit::StaticClass(), &Dcl::TComboBox::StaticClass(), &Dcl::TListBox::StaticClass(),
			&Dcl::TImageList::StaticClass(), &Dcl::TActionList::StaticClass(), &Dcl::TAction::StaticClass(), &Dcl::TMainMenu::StaticClass(),
			&Dcl::TContextMenu::StaticClass(), &Dcl::TMenuItem::StaticClass(), &Dcl::TToolBar::StaticClass(), &Dcl::TToolBarButton::StaticClass() };
		return Dcl::TFormClassCatalog(T);
	}

	inline Dcl::TFormDocument Document(bool Events = false)
	{
		auto D = MenuFixture::Document();
		auto& N = D.GetData().Nodes;
		N.front().Components.insert(N.front().Components.end(), { Bar, Button, Images });
		Dcl::TFormNode B;
		B.Id = Bar;
		B.Class = "TToolBar";
		B.Name = "Toolbar";
		B.HasParent = true;
		B.Parent = Dcl::TDocumentReference(D.GetData().Root);
		B.Components = { Local, Bound, Separator };
		B.Properties = { { "Images", Dcl::TDocumentReference(Images) }, { "ShowCaptions", true } };
		N.push_back(B);
		Dcl::TFormNode I;
		I.Id = Local;
		I.Class = "TToolBarButton";
		I.Name = "LocalTool";
		I.Properties = { { "Caption", std::string("Local tool") }, { "Hint", std::string("Local hint") }, { "ImageIndex", std::int64_t{ 0 } } };
		if (Events)
			I.Events = { { "OnClick", "LocalToolClick" } };
		N.push_back(I);
		I.Id = Bound;
		I.Name = "BoundTool";
		I.Properties = { { "Caption", std::string("Dormant tool") }, { "Hint", std::string("Dormant hint") }, { "Enabled", false },
			{ "ImageIndex", std::int64_t{ 2 } }, { "Action", Dcl::TDocumentReference(ActionFixture::First) } };
		if (Events)
			I.Events = { { "OnClick", "DormantToolClick" } };
		N.push_back(I);
		I.Id = Separator;
		I.Name = "Separator";
		I.Properties = { { "Style", std::int64_t{ 1 } } };
		I.Events.clear();
		N.push_back(I);
		Dcl::TFormNode Push;
		Push.Id = Button;
		Push.Class = "TButton";
		Push.Name = "LinkedButton";
		Push.HasParent = true;
		Push.Parent = Dcl::TDocumentReference(D.GetData().Root);
		Push.Properties = { { "Caption", std::string("Dormant button") }, { "Hint", std::string("Dormant button hint") }, { "Enabled", false },
			{ "Geometry", Dcl::TControlGeometry(Dcl::TChildGeometry{ { 50, 70 }, 80, 24 }) },
			{ "Action", Dcl::TDocumentReference(ActionFixture::First) } };
		if (Events)
			Push.Events = { { "OnClick", "DormantButtonClick" } };
		N.push_back(Push);
		Dcl::TFormNode Image;
		Image.Id = Images;
		Image.Class = "TImageList";
		Image.Name = "ToolbarImages";
		Image.Properties = { { "Images", ImageFixture::Collection() } };
		N.push_back(Image);
		for (auto& X : N)
			if (X.Id == ActionFixture::List)
				X.Properties.emplace_back("Images", Dcl::TDocumentReference(Images));
			else if (X.Id == ActionFixture::First)
				X.Properties.emplace_back("ImageIndex", std::int64_t{ 1 });
		D.GetData().ZOrder.front().Children = { Bar, Button };
		return D;
	}
}
