#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>

namespace DclDesigner
{
	struct TComponentPresentation
	{
		std::string_view ClassName;
		std::wstring_view DisplayName, Category;
		unsigned CategoryOrder;
		std::string_view NameSeed;
		unsigned IconResource;
		std::wstring_view PlacementCaption;
		bool ToolboxPlaceable = true, TrayItem = true;
		HINSTANCE ResourceModule = nullptr;
		std::vector<std::wstring> Tags{}, Keywords{};
	};
}
