#pragma once
#include <dcl/persistence.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	inline bool IsPageSheet(std::string_view Type)
	{
		return Type == "TRibbonPage" || Type == "TCard" || Type == "TPage" || Type == "TTabSheet";
	}

	inline bool IsPageStack(std::string_view Type)
	{
		return Type == "TRibbon" || Type == "TCardPanel" || Type == "TNotebook" || Type == "TTabbedNotebook" || Type == "TPageControl";
	}

	inline const char* ActivePageProperty(std::string_view Type)
	{
		return Type == "TCardPanel" ? "ActiveCard" : "ActivePage";
	}

	inline const char* SheetClass(std::string_view Type)
	{
		if (Type == "TRibbon")
			return "TRibbonPage";
		if (Type == "TCardPanel")
			return "TCard";
		return (Type == "TNotebook" || Type == "TTabbedNotebook") ? "TPage" : "TTabSheet";
	}

	inline bool InSheetSubtree(const TFormDocument& Document, std::string_view Id)
	{
		std::vector<std::string_view> Members;
		for (const auto& N : Document.GetData().Nodes)
			if (Detail::IsPageSheet(N.Class))
				Members.push_back(N.Id);
		for (std::size_t I = 0; I < Members.size(); ++I)
			for (const auto& N : Document.GetData().Nodes)
				if (N.Parent.Id && *N.Parent.Id == Members[I] && std::find(Members.begin(), Members.end(), N.Id) == Members.end())
					Members.push_back(N.Id);
		return std::find(Members.begin(), Members.end(), Id) != Members.end();
	}
}
