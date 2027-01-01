#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Dcl
{
	namespace Detail
	{
		struct TNativeSession;
	}

	class TClipboard
	{
	public:
		DCL_API bool ContainsText() const;
		DCL_API std::wstring GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;
		DCL_API void Clear();
		DCL_API UINT RegisterFormat(std::wstring_view Name) const;
		DCL_API bool ContainsFormat(UINT Format) const;
		DCL_API std::optional<std::vector<std::byte>> GetData(UINT Format) const;
		DCL_API void SetData(UINT Format, std::span<const std::byte> Bytes);

	private:
		friend struct Detail::TNativeSession;

		explicit TClipboard(Detail::TNativeSession& Session)
			: Session_(Session)
		{
		}

		TClipboard(const TClipboard&) = delete;
		TClipboard& operator=(const TClipboard&) = delete;
		HWND OwnerWindow() const;
		Detail::TNativeSession& Session_;
	};
}
