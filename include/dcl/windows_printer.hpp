#pragma once
#include <dcl/api.hpp>
#include <dcl/string_list.hpp>
#include <windows.h>
#include <filesystem>
#include <memory>

namespace Dcl
{
	namespace Detail
	{
		struct TPrinterAccess;
	}
	enum class TPrinterOrientation
	{
		Portrait,
		Landscape
	};

	class TPrinter
	{
	public:
		DCL_API TPrinter();
		DCL_API ~TPrinter();
		TPrinter(const TPrinter&) = delete;
		TPrinter& operator=(const TPrinter&) = delete;
		DCL_API TStringList GetPrinters() const;
		DCL_API int GetPrinterIndex() const;
		DCL_API void SetPrinterIndex(int);
		DCL_API TPrinterOrientation GetOrientation() const;
		DCL_API void SetOrientation(TPrinterOrientation);
		DCL_API int GetCopies() const;
		DCL_API void SetCopies(int);
		DCL_API std::wstring GetTitle() const;
		DCL_API void SetTitle(std::wstring_view);
		DCL_API HDC GetCanvas();
		DCL_API int GetPageWidth();
		DCL_API int GetPageHeight();
		DCL_API bool GetPrinting() const;
		DCL_API void BeginDoc(const std::filesystem::path& Output = {});
		DCL_API void NewPage();
		DCL_API void EndDoc();
		DCL_API void Abort();
		__declspec(property(get = GetPrinters)) TStringList Printers;
		__declspec(property(get = GetPrinterIndex, put = SetPrinterIndex)) int PrinterIndex;
		__declspec(property(get = GetOrientation, put = SetOrientation)) TPrinterOrientation Orientation;
		__declspec(property(get = GetCopies, put = SetCopies)) int Copies;
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring Title;
		__declspec(property(get = GetCanvas)) HDC Canvas;
		__declspec(property(get = GetPageWidth)) int PageWidth;
		__declspec(property(get = GetPageHeight)) int PageHeight;

	private:
		friend struct Detail::TPrinterAccess;
		struct TState;
		std::unique_ptr<TState> State_;
	};

	DCL_API TPrinter& Printer();
}
