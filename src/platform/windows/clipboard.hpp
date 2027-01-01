#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <string>
#include <string_view>
#include <system_error>

struct IDataObject;

namespace Dcl::Detail
{
	class TClipboardError : public std::system_error
	{
	public:
		DCL_API TClipboardError(int Code, std::string_view Operation);
		DCL_API std::string_view GetOperation() const noexcept;

	private:
		std::string Operation_;
	};

	DCL_API UINT ClipboardFormat(std::wstring_view Name);
	DCL_API bool ClipboardAvailable(UINT Format);
	HRESULT ClipboardOleData(IDataObject** Data);
	DCL_API void ClipboardPublish(HWND Owner, UINT Format, std::string_view Bytes);
	DCL_API std::string ClipboardRead(HWND Owner, UINT Format, std::size_t MaxBytes);
	DCL_API void ClipboardListen(HWND Owner);
	DCL_API void ClipboardUnlisten(HWND Owner);
}
