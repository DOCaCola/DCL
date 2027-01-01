#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <system_error>

namespace Dcl::Detail
{
	// Sample at device pixel centers into a top-down premultiplied DIB. Transparent
	// pixels leave the destination intact, including a themed parent background.
	template<class TSample>
	void DrawGlyphPixels(HDC Target, const RECT& Bounds, TSample Sample)
	{
		RECT Clip{};
		GetClipBox(Target, &Clip);
		if (!IntersectRect(&Clip, &Clip, &Bounds))
			return;
		const int Width = Clip.right - Clip.left, Height = Clip.bottom - Clip.top;
		BITMAPINFO Info{};
		Info.bmiHeader = { sizeof(BITMAPINFOHEADER), Width, -Height, 1, 32, BI_RGB };
		void* Bits = nullptr;
		const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Bitmap(
			CreateDIBSection(Target, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0), &DeleteObject);
		if (!Bitmap)
			throw std::system_error(GetLastError(), std::system_category(), "Create glyph bitmap");
		const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(&DeleteDC)> Memory(CreateCompatibleDC(Target), &DeleteDC);
		if (!Memory)
			throw std::system_error(GetLastError(), std::system_category(), "Create glyph DC");
		auto* Pixel = static_cast<std::uint32_t*>(Bits);
		for (int Y = Clip.top; Y < Clip.bottom; ++Y)
		{
			for (int X = Clip.left; X < Clip.right; ++X)
				*Pixel++ = Sample(X + 0.5, Y + 0.5);
		}
		const auto Old = SelectObject(Memory.get(), Bitmap.get());
		GdiAlphaBlend(Target, Clip.left, Clip.top, Width, Height, Memory.get(), 0, 0, Width, Height, { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
		SelectObject(Memory.get(), Old);
	}

	inline std::uint32_t GlyphInk(COLORREF Color, unsigned Alpha)
	{
		return Alpha << 24 | ((GetRValue(Color) * Alpha + 127) / 255) << 16 | ((GetGValue(Color) * Alpha + 127) / 255) << 8 |
			(GetBValue(Color) * Alpha + 127) / 255;
	}

	void DrawRoundedGlyph(HDC Dc, const RECT& R, double Radius, COLORREF Face, COLORREF Edge, double EdgeWidth);
	void DrawTriangleGlyph(HDC Dc, POINT A, POINT B, POINT C, COLORREF Color);
	void DrawSymbolGlyph(HDC Dc, RECT R, wchar_t Symbol, int EmPixels, COLORREF Ink);
}
