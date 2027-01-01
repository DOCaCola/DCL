#pragma once
#include <dcl/windows_color_mode.hpp>
#include <filesystem>

namespace DclDesigner
{
	Dcl::TColorMode LoadDesignerColorMode(const std::filesystem::path& Path = {});
	void SaveDesignerColorMode(Dcl::TColorMode, const std::filesystem::path& Path = {});
}
