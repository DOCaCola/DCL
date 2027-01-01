#pragma once
#include "fixed_list_row.hpp"
#include "native_paint.hpp"
#include <string_view>
#include <vssym32.h>
#include <uxtheme.h>

namespace Dcl::Detail
{
	inline TFixedListRowMetrics MeasureCheckedRow(HDC Dc, TDpi Dpi, HFONT Font, HTHEME Theme)
	{
		TNativeDcState Saved(Dc, {});
		if (!SelectObject(Dc, Font))
			throw std::runtime_error("Could not measure list font.");
		TEXTMETRICW Text{};
		if (!GetTextMetricsW(Dc, &Text))
			throw std::runtime_error("Could not measure list text.");
		SIZE Glyph{};
		if (Theme)
		{
			if (FAILED(GetThemePartSize(Theme, Dc, BP_CHECKBOX, CBS_UNCHECKEDNORMAL, nullptr, TS_TRUE, &Glyph)))
				throw std::runtime_error("Could not measure list check box.");
		}
		else
		{
			Glyph = { GetSystemMetricsForDpi(SM_CXMENUCHECK, Dpi.Value), GetSystemMetricsForDpi(SM_CYMENUCHECK, Dpi.Value) };
		}
		return TFixedListRowMetrics::Measure(Dpi, Text.tmHeight, Glyph);
	}

	struct TFixedListRowColors
	{
		HBRUSH Background;
		COLORREF Text;
	};

	template<class TDrawArtwork>
	void DrawFixedListRow(const DRAWITEMSTRUCT& Item, const TFixedListRowMetrics& Metrics, HFONT Font, TFixedListRowColors Colors,
		std::wstring_view Label, TDrawArtwork DrawArtwork)
	{
		const auto Dc = Item.hDC;
		const auto& Bounds = Item.rcItem;
		if (IsRectEmpty(&Bounds))
			return;
		TNativeDcState Saved(Dc, {});
		if (IntersectClipRect(Dc, Bounds.left, Bounds.top, Bounds.right, Bounds.bottom) == ERROR)
			throw std::runtime_error("Could not clip list item.");
		if (!FillRect(Dc, &Bounds, Colors.Background))
			throw std::runtime_error("Could not fill list item.");
		if (Item.itemID != static_cast<UINT>(-1))
		{
			DrawArtwork(Dc, Metrics.ArtworkBounds(Bounds));
			RECT Text = Metrics.TextBounds(Bounds);
			if (!Label.empty() && !IsRectEmpty(&Text))
			{
				if (!SelectObject(Dc, Font) || !SetBkMode(Dc, TRANSPARENT) || SetTextColor(Dc, Colors.Text) == CLR_INVALID)
					throw std::runtime_error("Could not prepare list text.");
				if (!DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &Text,
						DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS))
					throw std::runtime_error("Could not draw list text.");
			}
		}
		if ((Item.itemState & ODS_FOCUS) && !(Item.itemState & ODS_NOFOCUSRECT) && !DrawFocusRect(Dc, &Bounds))
			throw std::runtime_error("Could not draw list focus.");
	}
} // namespace Dcl::Detail
