#pragma once
#include <filesystem>
#include <stdexcept>
#include <windows.h>

namespace Dcl::Detail
{
	inline constexpr wchar_t FormExtension[] = L".dclForm";

	inline std::filesystem::path CanonicalFormPath(std::filesystem::path Path)
	{
		const auto Extension = Path.extension().native();
		if (Extension != FormExtension)
		{
			if (Extension.size() != std::size(FormExtension) - 1 ||
				CompareStringOrdinal(Extension.data(), static_cast<int>(Extension.size()), FormExtension, -1, TRUE) != CSTR_EQUAL)
				throw std::invalid_argument("Expected a .dclForm file extension.");
			Path.replace_extension(FormExtension);
		}
		return Path;
	}
}
