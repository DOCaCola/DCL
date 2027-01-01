#pragma once
#include "color_mode.hpp"
#include "glyph_raster.hpp"
#include "native_theme.hpp"
#include <vssym32.h>

namespace Dcl::Detail
{
	class TTreeGlyphPainter
	{
	public:
		void Prepare(TNativeThemePool& Themes, TDpi Dpi)
		{
			const bool Dark = DarkModeEnabled();
			if (Dpi_ == Dpi.GetValue() && Epoch_ == Themes.GetEpoch() && Dark_ == Dark)
				return;
			Theme_ = Themes.Prepare(Dpi, Dark ? L"DarkMode_Explorer::TreeView" : L"Explorer::TreeView", TNativeThemeLookup::OptionalExact);
			Dpi_ = Dpi.GetValue();
			Epoch_ = Themes.GetEpoch();
			Dark_ = Dark;
		}

		void Draw(HDC Dc, const RECT& Bounds, const RECT& Damage, bool Expanded, bool Hot, COLORREF Ink) const
		{
			if (Theme_)
			{
				const auto Handle = Theme_->GetHandle();
				const int Part = Hot ? TVP_HOTGLYPH : TVP_GLYPH;
				const int State = Hot ? int(Expanded ? HGLPS_OPENED : HGLPS_CLOSED) : int(Expanded ? GLPS_OPENED : GLPS_CLOSED);
				SIZE Size{};
				if (SUCCEEDED(GetThemePartSize(Handle, Dc, Part, State, nullptr, TS_TRUE, &Size)))
				{
					const int X = (Bounds.left + Bounds.right - Size.cx) / 2;
					const int Y = (Bounds.top + Bounds.bottom - Size.cy) / 2;
					const RECT Box{ X, Y, X + Size.cx, Y + Size.cy };
					if (SUCCEEDED(DrawThemeBackground(Handle, Dc, Part, State, &Box, &Damage)))
						return;
				}
			}
			DrawSymbolGlyph(Dc, Bounds, Expanded ? L'\xE70D' : L'\xE76C', MulDiv(11, Dpi_, 96), Ink);
		}

	private:
		TNativeThemeLease Theme_;
		UINT Dpi_ = 0;
		std::uint64_t Epoch_ = 0;
		bool Dark_ = false;
	};
}
