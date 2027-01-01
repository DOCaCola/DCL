#pragma once
#include <dcl/component_packages.hpp>

namespace Dcl::Detail
{
	struct TOwnedComponentPresentation
	{
		std::string ClassName, NameSeed;
		std::wstring DisplayName, Category, PlacementCaption;
		unsigned CategoryOrder, IconResource;
		bool ToolboxPlaceable, TrayItem;
		HINSTANCE Module;
		std::vector<std::wstring> Tags, Keywords;

		explicit TOwnedComponentPresentation(const DclDesigner::TComponentPresentation& P, HINSTANCE Owner)
			: ClassName(P.ClassName)
			, NameSeed(P.NameSeed)
			, DisplayName(P.DisplayName)
			, Category(P.Category)
			, PlacementCaption(P.PlacementCaption)
			, CategoryOrder(P.CategoryOrder)
			, IconResource(P.IconResource)
			, ToolboxPlaceable(P.ToolboxPlaceable)
			, TrayItem(P.TrayItem)
			, Module(Owner)
			, Tags(P.Tags)
			, Keywords(P.Keywords)
		{
		}

		DclDesigner::TComponentPresentation View() const
		{
			return { ClassName, DisplayName, Category, CategoryOrder, NameSeed, IconResource, PlacementCaption, ToolboxPlaceable, TrayItem, Module,
				Tags, Keywords };
		}
	};

	struct TComponentModules
	{
		std::vector<TComponentPackageInfo> Packages;
		std::vector<TOwnedComponentPresentation> Presentation;
	};

	struct TComponentPackageAccess
	{
		static std::weak_ptr<const void> Lifetime(const TFormClassCatalog& Catalog)
		{
			return Catalog.Modules_;
		}

		static void Retain(TFormComponentSet& Set, std::shared_ptr<const TComponentModules> Modules)
		{
			Set.Registry_.Modules_ = Modules;
			Set.Catalog_->Modules_ = std::move(Modules);
		}
	};
}
