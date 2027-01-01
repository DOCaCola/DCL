#pragma once
#include <dcl/list_view_data.hpp>

namespace Dcl
{
	struct TComboExItem
	{
		std::wstring Caption;
		int ImageIndex = -1, SelectedImageIndex = -1, OverlayImageIndex = -1, Indent = 0;
		bool operator==(const TComboExItem&) const = default;
	};

	using TComboExItems = Detail::TListRecords<TComboExItem>;
} // namespace Dcl
