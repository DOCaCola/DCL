#pragma once
#include <windows.h>
#include <system_error>

namespace Dcl::Detail
{
	// Function tables keep their System32 module loaded for the lifetime of their entry points.
	class TSystemLibrary
	{
	public:
		explicit TSystemLibrary(const wchar_t* Name)
			: Module_(LoadLibraryExW(Name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
		{
			if (!Module_)
				throw std::system_error(GetLastError(), std::system_category(), "Load Windows system library");
		}

		template<class Function>
		Function Get(const char* Name) const
		{
			const auto Address = GetProcAddress(Module_, Name);
			if (!Address)
				throw std::system_error(GetLastError(), std::system_category(), Name);
			return reinterpret_cast<Function>(Address);
		}

	private:
		HMODULE Module_;
	};
}
