#include "glyph_raster.hpp"

namespace Dcl::Detail
{
	namespace
	{
		// The system icon font: Segoe Fluent Icons on Windows 11, Segoe MDL2 Assets
		// on Windows 10, where the newer font is not installed.
		const wchar_t* SymbolFontFace()
		{
			static const wchar_t* const Face = []
			{
				LOGFONTW Request{};
				Request.lfCharSet = DEFAULT_CHARSET;
				wcscpy_s(Request.lfFaceName, L"Segoe Fluent Icons");
				bool Installed = false;
				const HDC Screen = GetDC(nullptr);
				EnumFontFamiliesExW(
					Screen, &Request,
					[](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM Found) -> int
					{
						*reinterpret_cast<bool*>(Found) = true;
						return 0;
					},
					reinterpret_cast<LPARAM>(&Installed), 0);
				ReleaseDC(nullptr, Screen);
				return Installed ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
			}();
			return Face;
		}

	}

	void DrawSymbolGlyph(HDC Dc, RECT R, wchar_t Symbol, int EmPixels, COLORREF Ink)
	{
		LOGFONTW Face{};
		Face.lfHeight = -EmPixels;
		Face.lfCharSet = DEFAULT_CHARSET;
		Face.lfQuality = ANTIALIASED_QUALITY;
		wcscpy_s(Face.lfFaceName, SymbolFontFace());
		const std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> Font(CreateFontIndirectW(&Face), &DeleteObject);
		const int Saved = SaveDC(Dc);
		SelectObject(Dc, Font.get());
		::SetTextColor(Dc, Ink);
		SetBkMode(Dc, TRANSPARENT);
		SetTextAlign(Dc, TA_LEFT | TA_TOP);
		DrawTextW(Dc, &Symbol, 1, &R, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		RestoreDC(Dc, Saved);
	}

	void DrawRoundedGlyph(HDC Dc, const RECT& R, double Radius, COLORREF Face, COLORREF Edge, double EdgeWidth)
	{
		const double HalfW = (R.right - R.left) * 0.5, HalfH = (R.bottom - R.top) * 0.5;
		Radius = std::min({ Radius, HalfW, HalfH });
		DrawGlyphPixels(Dc, R,
			[&](double X, double Y)
			{
				const double Dx = std::abs(X - R.left - HalfW) - (HalfW - Radius);
				const double Dy = std::abs(Y - R.top - HalfH) - (HalfH - Radius);
				const double Distance = std::hypot(std::max(0.0, Dx), std::max(0.0, Dy)) + std::min(0.0, std::max(Dx, Dy)) - Radius;
				const auto Coverage = [](double D)
				{
					return static_cast<unsigned>(std::lround(255 * std::clamp(0.5 - D, 0.0, 1.0)));
				};
				const auto Outer = Coverage(Distance), Inner = Coverage(Distance + EdgeWidth);
				// These areas are disjoint. Combine their colors before rounding to premultiplied bytes.
				const auto Channel = [&](unsigned Fill, unsigned Border)
				{
					return (Fill * Inner + Border * (Outer - Inner) + 127) / 255;
				};
				return Outer << 24 | Channel(GetRValue(Face), GetRValue(Edge)) << 16 | Channel(GetGValue(Face), GetGValue(Edge)) << 8 |
					Channel(GetBValue(Face), GetBValue(Edge));
			});
	}

	void DrawTriangleGlyph(HDC Dc, POINT A, POINT B, POINT C, COLORREF Color)
	{
		const RECT R{ std::min({ A.x, B.x, C.x }), std::min({ A.y, B.y, C.y }), std::max({ A.x, B.x, C.x }) + 1, std::max({ A.y, B.y, C.y }) + 1 };
		const long Area = (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x);
		if (!Area)
			return;
		const auto Edge = [&](POINT P, POINT Q)
		{
			const double Dx = Q.x - P.x, Dy = Q.y - P.y;
			const double Scale = (Area > 0 ? 1 : -1) / std::hypot(Dx, Dy);
			return [=](double X, double Y)
			{
				return Scale * (Dx * (Y - P.y - 0.5) - Dy * (X - P.x - 0.5));
			};
		};
		const auto AB = Edge(A, B), BC = Edge(B, C), CA = Edge(C, A);
		DrawGlyphPixels(Dc, R,
			[&](double X, double Y)
			{
				const double D = std::min({ AB(X, Y), BC(X, Y), CA(X, Y) });
				return GlyphInk(Color, static_cast<unsigned>(std::lround(255 * std::clamp(D + 0.5, 0.0, 1.0))));
			});
	}
}
