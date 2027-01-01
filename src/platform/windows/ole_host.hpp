#pragma once
#include <dcl/windows_ole.hpp>

namespace Dcl::Detail
{
	std::shared_ptr<void> RetainMainMenuProjection(TForm&);

	struct TEmbeddedFrame
	{
		static constexpr wchar_t Property[] = L"Dcl.OleInPlaceFrame";

		static TEmbeddedFrame* Get(HWND W) noexcept
		{
			return static_cast<TEmbeddedFrame*>(GetPropW(W, Property));
		}

		virtual void ReleaseMenu() = 0;
		virtual bool UsesMenu(HWND, HMENU) const = 0;
		virtual void UpdateMenuItem(HMENU, UINT, const MENUITEMINFOW&) = 0;
		virtual void AdjustClient(RECT&) const = 0;
		virtual void Resized() = 0;
		virtual bool TranslateKey(MSG&) = 0;

		static bool RouteKey(HWND Form, MSG& M)
		{
			if (M.message < WM_KEYFIRST || M.message > WM_KEYLAST)
				return false;
			for (HWND W = M.hwnd; W && W != Form; W = GetParent(W))
				if (auto* Frame = Get(W))
					return Frame->TranslateKey(M);
			if (auto* Frame = Get(Form))
				return Frame->TranslateKey(M);
			return false;
		}
	};
}
