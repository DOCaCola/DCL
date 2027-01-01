#pragma once
#include <array>
#include <span>
#include <string_view>

namespace Gallery
{
	// Search and source data of one Gallery page, generated at build time by dcl_gallery_page_index.
	struct TPageIndex
	{
		std::wstring_view Category, Title, Description;
		std::string_view Name;
		std::span<const std::wstring_view> Terms, Tags;
		// The Example view and its linked frames as indented form text, split into pieces that fit the compiler's literal limits.
		std::span<const std::string_view> FormSource;
	};
}
