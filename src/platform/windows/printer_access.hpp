#pragma once
#include <dcl/windows_printer.hpp>
#include <vector>

namespace Dcl::Detail
{
	struct TPrinterAccess
	{
		static void Select(TPrinter&, std::wstring, const DEVMODEW&);
		static std::wstring Device(const TPrinter&);
		static std::vector<BYTE> Mode(const TPrinter&);
	};
} // namespace Dcl::Detail
