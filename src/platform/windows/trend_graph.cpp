#include <dcl/windows_trend_graph.hpp>
#include <dcl/windows_accessibility.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include "trend_paint.hpp"
#include "../../core/accessibility_access.hpp"
#include "native_color.hpp"
#include "native_font_access.hpp"
#include "../../core/presentation_values.hpp"
#include "../../core/trend_values.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cfloat>
#include <utility>

namespace Dcl
{
	namespace
	{
		struct TDeleteGdi
		{
			void operator()(void* Object) const noexcept
			{
				DeleteObject(Object);
			}
		};

		using TGdiObject = std::unique_ptr<void, TDeleteGdi>;

		TGdiObject OwnedGdi(HGDIOBJ Object)
		{
			if (!Object)
				throw std::system_error(GetLastError(), std::system_category(), "Create graph drawing resource");
			return TGdiObject(Object);
		}

		struct TSeriesInk
		{
			COLORREF Line, Fill;
			int Width, Opacity;
			bool Filled, Dashed;
			bool operator==(const TSeriesInk&) const = default;
		};

		struct TTrendInks
		{
			COLORREF Background, Grid, Frame;
			std::vector<TSeriesInk> Series;
			bool operator==(const TTrendInks&) const = default;

			void Prepare(const TTrendStyle& Style, TDpi Dpi, const Detail::TNativeColorEnvironment& Environment)
			{
				Series.resize(Style.Series.size());
				const auto Color = [&](const TColorValue& V, TSystemColor Semantic)
				{
					return Detail::ProjectNativeColor(V, Semantic, Environment).Color;
				};
				Background = Color(Style.BackgroundColor, TSystemColor::Window);
				Grid = Color(Style.GridColor, TSystemColor::GrayText);
				Frame = Color(Style.FrameColor, TSystemColor::WindowText);
				for (std::size_t I = 0; I < Series.size(); ++I)
				{
					const auto& S = Style.Series[I];
					Series[I] = { Color(S.LineColor, TSystemColor::WindowText), Color(S.FillColor, TSystemColor::Window),
						std::max(1, LogicalToPixels(TLogicalSize{ S.LineWidth, 1 }, Dpi).Width), S.FillOpacity,
						S.Filled && S.FillOpacity > 0 && !Environment.HighContrast, S.LineStyle == TTrendLineStyle::Dashed };
				}
			}
		};

		struct TReferenceInk
		{
			double Percent = 0;
			COLORREF Line{}, Text{};
			std::wstring Label;
			Detail::TNativeFontLease Font;

			void Prepare(const TTrendStyle& Style, const Detail::TNativeColorEnvironment& Environment, Detail::TNativeFontLease LabelFont)
			{
				Percent = Style.ReferenceLine ? Style.ReferenceLine->Percent : 0;
				Font = std::move(LabelFont);
				if (!Visible())
					return;
				const auto& R = *Style.ReferenceLine;
				Line = Detail::ProjectNativeColor(R.LineColor, TSystemColor::GrayText, Environment).Color;
				Text = Detail::ProjectNativeColor(R.LabelColor, TSystemColor::WindowText, Environment).Color;
				Label = R.Label;
			}

			bool Visible() const noexcept
			{
				return Percent > 0 && Percent < 100;
			}

			RECT LineBounds(const RECT& Bounds, TDpi Dpi) const
			{
				const auto Inset = LogicalToPixels(TLogicalSize{ 1, 0 }, Dpi).Width;
				const auto Y = Bounds.top + static_cast<LONG>(std::floor((Bounds.bottom - 1 - Bounds.top) * (100 - Percent) / 100));
				return { Bounds.left + Inset, Y, Bounds.right - Inset, Y + 1 };
			}

			RECT LabelBounds(HDC Dc, const RECT& Bounds, LONG Y, TDpi Dpi) const
			{
				const auto Offset = [&](int Logical)
				{
					return LogicalToPixels(TLogicalSize{ Logical, Logical }, Dpi).Width;
				};
				SIZE Size{};
				if (!GetTextExtentPoint32W(Dc, Label.data(), static_cast<int>(Label.size()), &Size))
					throw std::system_error(GetLastError(), std::system_category(), "Measure trend reference label");
				const auto Right = Bounds.right - 1 - Offset(4);
				auto Top = Y - Offset(3) - Size.cy;
				if (Top <= Bounds.top)
					Top = Y + Offset(3);
				return { Right - Size.cx, Top, Right, Top + Size.cy };
			}

			void DrawLabel(HDC Dc, const RECT& LabelRect) const
			{
				SetBkMode(Dc, TRANSPARENT);
				SetTextColor(Dc, Text);
				SetTextAlign(Dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
				if (!TextOutW(Dc, LabelRect.left, LabelRect.top, Label.data(), static_cast<int>(Label.size())))
					throw std::system_error(GetLastError(), std::system_category(), "Draw trend reference label");
			}

			void Draw(HDC Dc, const RECT& Bounds, TDpi Dpi) const
			{
				const Detail::TNativeDcState Saved(Dc);
				IntersectClipRect(Dc, Bounds.left, Bounds.top - LogicalToPixels(TLogicalSize{ 0, 4 }, Dpi).Height, Bounds.right, Bounds.bottom);
				const auto LineRect = LineBounds(Bounds, Dpi);
				SetDCBrushColor(Dc, Line);
				FillRect(Dc, &LineRect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				if (Label.empty())
					return;
				SelectObject(Dc, Font->GetHandle());
				DrawLabel(Dc, LabelBounds(Dc, Bounds, LineRect.top, Dpi));
			}
		};

#include "trend_raster.inc"
#include "trend_scroll_image.inc"

		class TBlendPixel
		{
		public:
			TBlendPixel()
			{
				BITMAPINFO Info{};
				Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				Info.bmiHeader.biWidth = Info.bmiHeader.biHeight = 1;
				Info.bmiHeader.biPlanes = 1;
				Info.bmiHeader.biBitCount = 32;
				void* Bits = nullptr;
				Pixel_ = OwnedGdi(CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0));
				Dc_ = CreateCompatibleDC(nullptr);
				if (!Dc_)
					throw std::system_error(GetLastError(), std::system_category(), "Create trend fill DC");
				if (!SelectObject(Dc_, Pixel_.get()))
				{
					const auto Error = GetLastError();
					DeleteDC(Dc_);
					throw std::system_error(Error, std::system_category(), "Select trend fill pixel");
				}
			}

			~TBlendPixel()
			{
				DeleteDC(Dc_);
			}

			static TBlendPixel& ForThread()
			{
				static thread_local TBlendPixel Pixel;
				return Pixel;
			}

			void Fill(HDC Target, std::span<POINT> Points, const TSeriesInk& Ink)
			{
				RECT Bounds{ Points.front().x, Points.front().y, Points.front().x, Points.front().y };
				for (auto P : Points)
				{
					Bounds.left = std::min(Bounds.left, P.x);
					Bounds.right = std::max(Bounds.right, P.x);
					Bounds.top = std::min(Bounds.top, P.y);
					Bounds.bottom = std::max(Bounds.bottom, P.y);
				}
				if (IsRectEmpty(&Bounds))
					return;
				// Change the solid source through GDI so pending blends and color changes stay ordered.
				if (Color_ != Ink.Fill)
				{
					if (!SetPixelV(Dc_, 0, 0, Ink.Fill))
						throw std::system_error(GetLastError(), std::system_category(), "Set trend fill color");
					Color_ = Ink.Fill;
				}
				const auto Count = static_cast<int>(Points.size());
				Mapped_.assign(Points.begin(), Points.end());
				if (!LPtoDP(Target, Mapped_.data(), Count))
					throw std::system_error(GetLastError(), std::system_category(), "Map trend fill polygon");
				const auto Region = OwnedGdi(CreatePolygonRgn(Mapped_.data(), Count, ALTERNATE));
				const Detail::TNativeDcState Saved(Target);
				if (ExtSelectClipRgn(Target, static_cast<HRGN>(Region.get()), RGN_AND) == ERROR ||
					!GdiAlphaBlend(Target, Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top, Dc_, 0, 0, 1, 1,
						{ AC_SRC_OVER, 0, static_cast<BYTE>(MulDiv(Ink.Opacity, 255, 100)), 0 }))
					throw std::system_error(GetLastError(), std::system_category(), "Blend trend fill");
			}

		private:
			std::vector<POINT> Mapped_;
			TGdiObject Pixel_;
			HDC Dc_;
			COLORREF Color_ = CLR_INVALID;
		};

		struct TPens
		{
			TTrendInks Inks;
			TGdiObject Background, Grid, Frame;
			std::vector<TGdiObject> Lines, Fills;

			explicit TPens(const TTrendInks& Key)
				: Inks(Key)
				, Lines(Key.Series.size())
				, Fills(Key.Series.size())
			{
				Background = OwnedGdi(CreateSolidBrush(Key.Background));
				Grid = OwnedGdi(CreateSolidBrush(Key.Grid));
				Frame = OwnedGdi(CreateSolidBrush(Key.Frame));
				for (std::size_t I = 0; I < Key.Series.size(); ++I)
				{
					const auto& Ink = Key.Series[I];
					LOGBRUSH Brush{ BS_SOLID, Ink.Line, 0 };
					const auto Pattern = Ink.Dashed ? PS_DASH : PS_SOLID;
					Lines[I] = OwnedGdi(ExtCreatePen(PS_GEOMETRIC | PS_ENDCAP_FLAT | PS_JOIN_ROUND | Pattern, Ink.Width, &Brush, 0, nullptr));
					if (Ink.Filled && Ink.Opacity == 100)
						Fills[I] = OwnedGdi(CreateSolidBrush(Ink.Fill));
				}
			}
		};

		template<class Emit>
		void GridLines(const RECT& Plot, const TTrendHistory& History, const TTrendStyle& Style, Emit Rect)
		{
			const int Width = Plot.right - Plot.left - 1;
			const int Height = Plot.bottom - Plot.top - 1;
			const int Rows = std::min(Style.GridRows, Height);
			for (int I = 1; I < Rows; ++I)
			{
				const int Y = Plot.top + MulDiv(I, Height, Rows);
				Rect(RECT{ Plot.left, Y, Plot.right, Y + 1 });
			}
			if (!Style.GridSpacingSamples || !Width)
				return;
			const int Slots = Style.VisibleSamples - 1;
			const auto Spacing = Style.GridSpacingSamples;
			const std::int64_t Phase = Style.ScrollGrid ? History.Version() % Spacing : 0;
			for (std::int64_t Age = Phase; Age <= Slots;)
			{
				const auto Pixel = (Age * Width + Slots / 2) / Slots;
				const int X = Plot.right - 1 - static_cast<int>(Pixel);
				Rect(RECT{ X, Plot.top, X + 1, Plot.bottom });
				// Skip sample positions which round to the same device pixel.
				const auto Next = ((Pixel + 1) * Slots - Slots / 2 + Width - 1) / Width;
				Age += std::max<std::int64_t>(1, (Next - Age + Spacing - 1) / Spacing) * Spacing;
			}
		}

		struct TSeriesPath
		{
			std::size_t Series, Start, Count;
		};

		void PrepareSeriesPaths(const RECT& Plot, const TTrendHistory& History, const TTrendStyle& Style, double Maximum, std::vector<POINT>& Points,
			std::vector<TSeriesPath>& Paths)
		{
			const auto Slots = static_cast<std::size_t>(Style.VisibleSamples);
			const auto Count = std::min(History.Count(), Slots);
			Points.clear();
			Paths.clear();
			Points.reserve(std::min(Slots, History.Capacity()) + 2);
			const double Min = Style.Scale.Minimum;
			const bool WideRange = !std::isfinite(Maximum - Min);
			const auto Y = [&](double V)
			{
				V = std::clamp(V, Min, Maximum);
				const auto Ratio = WideRange ? (V / 2 - Min / 2) / (Maximum / 2 - Min / 2) : (V - Min) / (Maximum - Min);
				return Plot.bottom - 1 - std::lround(Ratio * (Plot.bottom - Plot.top - 1));
			};
			for (std::size_t S = 0; S < std::min(Style.Series.size(), History.SeriesCount()); ++S)
			{
				auto Start = Points.size();
				const auto Draw = [&]
				{
					if (Points.size() == Start)
						return;
					// Native polygons and polylines exclude their right end. One step past the
					// last sample makes line and fill cover its column.
					Points.push_back({ Points.back().x + 1, Points.back().y });
					Paths.push_back({ S, Start, Points.size() - Start });
					Points.push_back({ Points.back().x, Plot.bottom });
					Points.push_back({ Points[Start].x, Plot.bottom });
					Start = Points.size();
				};
				for (std::size_t I = 0; I < Count; ++I)
				{
					const auto V = History.Sample(S, History.Count() - Count + I);
					if (std::isfinite(V))
					{
						const int X = Plot.right - 1 - MulDiv(static_cast<int>(Count - 1 - I), Plot.right - Plot.left - 1, Style.VisibleSamples - 1);
						Points.push_back({ X, Y(V) });
					}
					else
						Draw();
				}
				Draw();
			}
		}

		const TTrendHistory& EmptyHistory()
		{
			static const TTrendHistory History(1, 2);
			return History;
		}

		const TTrendHistory& DesignHistory()
		{
			static const auto History = []
			{
				TTrendHistory Data(4);
				for (int I = 0; I < 60; ++I)
				{
					std::array<float, 4> Values;
					for (std::size_t S = 0; S < Values.size(); ++S)
						Values[S] = static_cast<float>(45 + 20 * std::sin(I * .21 + S) + 10 * std::sin(I * .73 + 2 * S));
					Data.Push(Values);
				}
				return Data;
			}();
			return History;
		}
	}

	struct TTrendRenderer::TCache
	{
		TTrendRaster Raster;

		struct TSlot
		{
			std::unique_ptr<TTrendScrollImage> Scroll;
			std::unique_ptr<Detail::TCustomPaintBitmap> Reference;
			SIZE ReferenceSize{};
		};

		std::vector<TSlot> Slots;
		std::shared_ptr<Detail::TCustomPaintBitmap> Image;
		std::size_t ImageIndex = 0;
		TReferenceInk Reference;
		std::vector<Detail::TNativeFontLease> Fonts;

		Detail::TNativeFontLease LabelFont(const TTrendStyle& Style)
		{
			const auto& R = Style.ReferenceLine;
			if (!R || R->Percent <= 0 || R->Percent >= 100 || R->Label.empty())
				return {};
			for (const auto& Font : Fonts)
				if (Font->GetDpi() == Dpi && Font->GetRequested() == Style.Font)
					return Font;
			return Fonts.emplace_back(std::make_shared<Detail::TNativeFontResource>(Style.Font, Dpi, 0));
		}

		TTrendInks Inks;
		std::vector<TPens> Pens;
		std::vector<POINT> Points;
		std::vector<TSeriesPath> Paths;
		Detail::TNativeColorEnvironment Environment;
		HDC Dc = nullptr;
		RECT Device{};
		TDpi Dpi{ 96 };
		TTrendRendering Mode{};
	};

	TTrendRenderer::TTrendRenderer() = default;
	TTrendRenderer::~TTrendRenderer() = default;

	void TTrendRenderer::Reset() noexcept
	{
		Cache_.reset();
	}

	TTrendRenderer::TBatch::TBatch(std::shared_ptr<TCache> Cache)
		: Cache_(std::move(Cache))
	{
	}

	TTrendRenderer::TBatch TTrendRenderer::Begin(HDC Dc, const RECT& Device, TTrendRendering Mode, TDpi Dpi)
	{
		return Begin(Dc, Device, Mode, Dpi, Detail::CurrentNativeColorEnvironment());
	}

	TTrendRenderer::TBatch TTrendRenderer::Begin(HDC Dc, const RECT& Device, TTrendRendering Mode, TDpi Dpi,
		const Detail::TNativeColorEnvironment& Environment, std::shared_ptr<Detail::TCustomPaintBitmap> Image)
	{
		if (!Dc)
			throw std::invalid_argument("A trend batch requires a device context.");
		if (Mode != TTrendRendering::Aliased && Mode != TTrendRendering::Antialiased)
			throw std::invalid_argument("Unknown trend rendering mode.");
		if (!Cache_)
			Cache_ = std::make_shared<TCache>();
		auto& Cache = *Cache_;
		if (Cache.Dc)
			throw std::logic_error("A trend batch is already open on this renderer.");
		Cache.ImageIndex = 0;
		Cache.Environment = Environment;
		Cache.Device = Device;
		Cache.Dpi = Dpi;
		Cache.Mode = Mode;
		Cache.Dc = Dc;
		Cache.Image = std::move(Image);
		return TBatch(Cache_);
	}

	TTrendRenderer::TBatch::~TBatch()
	{
		End();
	}

	void TTrendRenderer::TBatch::End()
	{
		if (Cache_)
		{
			auto Cache = std::exchange(Cache_, nullptr);
			Cache->Slots.resize(std::min(Cache->ImageIndex, Cache->Slots.size()));
			Cache->Dc = nullptr;
			Cache->Image.reset();
		}
	}

	void TTrendRenderer::Paint(HDC Dc, const RECT& Bounds, const TTrendHistory& History, const TTrendStyle& Style, TDpi Dpi)
	{
		auto Batch = Begin(Dc, Bounds, Style.Rendering, Dpi);
		Batch.Paint(Bounds, History, Style);
		Batch.End();
	}

	void Detail::TTrendPaintAccess::Paint(TTrendRenderer& Renderer, HDC Dc, const RECT& Bounds, const TTrendHistory& History,
		const TTrendStyle& Style, TDpi Dpi, const TNativeColorEnvironment& Environment)
	{
		auto Batch = Renderer.Begin(Dc, Bounds, Style.Rendering, Dpi, Environment);
		Batch.Paint(Bounds, History, Style);
		Batch.End();
	}

	TTrendImage::TTrendImage() = default;
	TTrendImage::~TTrendImage() = default;

	bool TTrendImage::Resize(TPixelSize Size)
	{
		if (Size.Width < 0 || Size.Height < 0)
			throw std::invalid_argument("Trend image dimensions must be nonnegative.");
		if (!Size.Width || !Size.Height)
			Size = {};
		if (Size == Size_)
			return false;
		auto Next = Size.Width ? std::make_shared<Detail::TCustomPaintBitmap>(nullptr, Size.Width, Size.Height) : nullptr;
		Reset();
		Size_ = Size;
		Bitmap_ = std::move(Next);
		if (Bitmap_)
			std::fill_n(Bitmap_->Pixels(), static_cast<std::size_t>(Size.Width) * Size.Height, 0u);
		return true;
	}

	void TTrendImage::Reset() noexcept
	{
		Renderer_.Reset();
		Bitmap_.reset();
		Size_ = {};
	}

	void TTrendImage::Clear(COLORREF Background)
	{
		if (!Bitmap_)
			return;
		if (Renderer_.Cache_ && Renderer_.Cache_->Dc)
			throw std::logic_error("End the trend batch before clearing its image.");
		Renderer_.Reset();
		GdiFlush();
		std::fill_n(Bitmap_->Pixels(), static_cast<std::size_t>(Size_.Width) * Size_.Height, TrendPixel(Background));
	}

	TTrendRenderer::TBatch TTrendImage::Begin(TTrendRendering Mode, TDpi Dpi)
	{
		if (!Bitmap_)
			throw std::logic_error("Size the trend image before beginning a batch.");
		// The previous presentation can still be reading the DIB on this thread.
		GdiFlush();
		return Renderer_.Begin(Bitmap_->GetDc(), { 0, 0, Size_.Width, Size_.Height }, Mode, Dpi, Detail::CurrentNativeColorEnvironment(), Bitmap_);
	}

	void TTrendImage::Present(HDC Destination, const RECT& Update) const
	{
		RECT Area{};
		const RECT Bounds{ 0, 0, Size_.Width, Size_.Height };
		if (!IntersectRect(&Area, &Bounds, &Update))
			return;
		if (Renderer_.Cache_ && Renderer_.Cache_->Dc)
			throw std::logic_error("End the trend batch before presenting its image.");
		if (!BitBlt(Destination, Area.left, Area.top, Area.right - Area.left, Area.bottom - Area.top, Bitmap_->GetDc(), Area.left, Area.top, SRCCOPY))
			throw std::system_error(GetLastError(), std::system_category(), "Present trend image");
	}

	void TTrendRenderer::TBatch::Paint(const RECT& Bounds, const TTrendHistory& History, const TTrendStyle& Style)
	{
		const auto& Cache = Cache_;
		if (!Cache)
			throw std::logic_error("The trend batch is closed.");
		if (Style.Rendering != Cache->Mode)
			throw std::invalid_argument("Graph rendering must match the trend batch.");
		const auto& Device = Cache->Device;
		if (Bounds.left < Device.left || Bounds.right > Device.right || Bounds.top < Device.top || Bounds.bottom > Device.bottom)
			throw std::invalid_argument("Graph bounds must be inside the trend batch.");
		Detail::ValidateTrendSeries(Style.Series);
		Detail::ValidateTrendReferenceLine(Style.ReferenceLine);
		if (Style.GridRows < 0 || Style.GridSpacingSamples < 0)
			throw std::invalid_argument("Grid settings cannot be negative.");
		const auto Maximum = TrendScaleMaximum(History, Style);
		if (IsRectEmpty(&Bounds))
			return;
		Cache->Inks.Prepare(Style, Cache->Dpi, Cache->Environment);
		const auto& Inks = Cache->Inks;
		const auto Dc = Cache->Dc;
		auto& Reference = Cache->Reference;
		Reference.Prepare(Style, Cache->Environment, Cache->LabelFont(Style));
		const bool Smooth = Cache->Mode == TTrendRendering::Antialiased;
		const TPens* Pens = nullptr;
		if (!Smooth || !Cache->Image)
		{
			const auto Match = std::ranges::find(Cache->Pens, Inks, &TPens::Inks);
			Pens = Match == Cache->Pens.end() ? &Cache->Pens.emplace_back(Inks) : &*Match;
		}
		RECT Plot = Bounds;
		if (Style.ShowFrame)
			InflateRect(&Plot, -1, -1);
		const bool Raster = !IsRectEmpty(&Plot) && (Smooth || TTrendRaster::ComposesAliased(Dc, Inks));
		RECT Area{};
		if (Raster)
		{
			RECT Clip = Device;
			if (!Cache->Image && GetClipBox(Dc, &Clip) == ERROR)
				throw std::system_error(GetLastError(), std::system_category(), "Read trend raster clip");
			IntersectRect(&Area, &Clip, &Plot);
		}
		const auto Index = Cache->ImageIndex++;
		if (Index >= Cache->Slots.size())
			Cache->Slots.resize(Index + 1);
		auto& Slot = Cache->Slots[Index];
		if (Cache->Image)
		{
			for (auto& Other : Cache->Slots)
			{
				if (&Other != &Slot && Other.Scroll)
					Other.Scroll->Overwritten(Bounds);
			}
		}
		auto* Surface = Cache->Image.get();
		if (Raster && Reference.Visible() && !Surface && !IsRectEmpty(&Area))
		{
			const SIZE Size{ Area.right - Area.left, Area.bottom - Area.top };
			if (!Slot.Reference || Size.cx != Slot.ReferenceSize.cx || Size.cy != Slot.ReferenceSize.cy)
			{
				Slot.Reference = std::make_unique<Detail::TCustomPaintBitmap>(Dc, Size.cx, Size.cy);
				Slot.ReferenceSize = Size;
			}
			Surface = Slot.Reference.get();
		}
		else
			Slot.Reference.reset();
		TTrendPixelBuffer SurfacePixels{};
		if (Surface && Raster && !IsRectEmpty(&Area))
		{
			// Complete pending GDI access before moving or composing pixels in this surface.
			if (!Cache->Image || !Smooth)
				GdiFlush();
			SurfacePixels = { Surface->Pixels(), Surface->Stride() };
			if (Cache->Image)
				SurfacePixels.Data += static_cast<std::size_t>(Area.top) * SurfacePixels.Stride + Area.left;
		}
		const auto Draw = [&](TTrendPixelBuffer Pixels, TTrendRaster::TColumns Columns)
		{
			if (Raster)
			{
				if (IsRectEmpty(&Area))
					return;
				Cache->Raster.Begin(Area, Inks, Reference.Visible(), Pixels, Columns);
			}
			else if (Pens)
				FillRect(Dc, &Bounds, static_cast<HBRUSH>(Pens->Background.get()));
			if (IsRectEmpty(&Plot))
				return;
			std::optional<Detail::TNativeDcState> Saved;
			if (!Smooth)
				Saved.emplace(Dc);
			GridLines(Plot, History, Style,
				[&](const RECT& R)
				{
					if (Raster)
						Cache->Raster.GridLine(R);
					else
						FillRect(Dc, &R, static_cast<HBRUSH>(Pens->Grid.get()));
				});
			if (Reference.Visible())
			{
				if (Raster)
					Cache->Raster.DrawReference(*Surface, Bounds, Reference, Cache->Dpi, Cache->Image != nullptr);
				else
					Reference.Draw(Dc, Bounds, Cache->Dpi);
			}
			if (!Smooth)
			{
				IntersectClipRect(Dc, Plot.left, Plot.top, Plot.right, Plot.bottom);
				SetBkMode(Dc, TRANSPARENT);
			}
			PrepareSeriesPaths(Plot, History, Style, Maximum, Cache->Points, Cache->Paths);
			for (const auto& [S, Start, Count] : Cache->Paths)
			{
				const auto& Ink = Inks.Series[S];
				if (!Ink.Filled)
					continue;
				auto PolygonPoints = std::span(Cache->Points).subspan(Start, Count + 2);
				if (Smooth)
					Cache->Raster.SmoothFill(PolygonPoints, Ink);
				else if (Raster)
					Cache->Raster.Fill(PolygonPoints, Ink);
				else if (Ink.Opacity < 100)
					TBlendPixel::ForThread().Fill(Dc, PolygonPoints, Ink);
				else
				{
					SelectObject(Dc, GetStockObject(NULL_PEN));
					SelectObject(Dc, Pens->Fills[S].get());
					Polygon(Dc, PolygonPoints.data(), static_cast<int>(PolygonPoints.size()));
				}
			}
			if (Raster && !Smooth && !Cache->Image)
				Cache->Raster.Present(Dc, Surface);
			for (const auto& [S, Start, Count] : Cache->Paths)
			{
				auto Line = std::span(Cache->Points).subspan(Start, Count);
				if (Smooth)
					Cache->Raster.SmoothLine(Line, Inks.Series[S]);
				else
				{
					SelectObject(Dc, Pens->Lines[S].get());
					Polyline(Dc, Line.data(), static_cast<int>(Count));
				}
			}
			if (Smooth && !Cache->Image)
				Cache->Raster.Present(Dc, Surface);
		};
		// A fixed label can overhang its measured advance. Redraw it with its background and overlying series.
		if ((!Reference.Visible() || Reference.Label.empty()) &&
			TTrendScrollImage::Eligible(Cache->Image != nullptr, Dc, Area, Plot, Style, History, Inks))
		{
			if (!Slot.Scroll)
				Slot.Scroll = std::make_unique<TTrendScrollImage>();
			Slot.Scroll->Paint(Plot, Style, History, Maximum, Cache->Dpi, Cache->Environment, Inks, SurfacePixels, Draw);
		}
		else
		{
			Slot.Scroll.reset();
			Draw(SurfacePixels, {});
		}
		if (Style.ShowFrame)
		{
			if (Cache->Image && Smooth)
			{
				const auto Stride = Surface->Stride();
				auto* Row = Surface->Pixels() + static_cast<std::size_t>(Bounds.top) * Stride + Bounds.left;
				const auto Width = Bounds.right - Bounds.left;
				const auto Color = TrendPixel(Inks.Frame);
				std::fill_n(Row, Width, Color);
				for (auto Y = Bounds.top + 1; Y < Bounds.bottom - 1; ++Y)
				{
					Row += Stride;
					Row[0] = Row[Width - 1] = Color;
				}
				if (Bounds.bottom > Bounds.top + 1)
					std::fill_n(Row + Stride, Width, Color);
			}
			else
				FrameRect(Dc, &Bounds, static_cast<HBRUSH>(Pens->Frame.get()));
		}
	}

	struct TTrendGraph::TBitmap
	{
		TTrendImage Image;
		TDpi Dpi{ 96 };
		std::uint64_t Version = 0;
	};

#ifdef DCL_RUNTIME_INSTRUMENTED
	std::size_t Detail::TTrendPaintAccess::CreatedDibs()
	{
		return TCustomPaintBitmap::CreatedDibs;
	}

	std::size_t Detail::TTrendPaintAccess::RetainedPixels(const TTrendRenderer& Renderer)
	{
		if (!Renderer.Cache_)
			return 0;
		auto Bytes = Renderer.Cache_->Raster.PixelBytes();
		for (const auto& Slot : Renderer.Cache_->Slots)
		{
			if (Slot.Scroll)
				Bytes += Slot.Scroll->PixelBytes();
			if (Slot.Reference)
				Bytes += static_cast<std::size_t>(Slot.ReferenceSize.cx) * Slot.ReferenceSize.cy * sizeof(DWORD);
		}
		return Bytes;
	}

	std::size_t Detail::TTrendPaintAccess::RetainedPixels(const TTrendImage& Image)
	{
		return static_cast<std::size_t>(Image.Size_.Width) * Image.Size_.Height * sizeof(DWORD) + RetainedPixels(Image.Renderer_);
	}

	std::size_t Detail::TTrendPaintAccess::RetainedPixels(const TTrendGraph& Graph)
	{
		return Graph.Bitmap_ ? RetainedPixels(Graph.Bitmap_->Image) : 0;
	}

	bool Detail::TTrendPaintAccess::HasScrollImage(const TTrendRenderer& Renderer)
	{
		return Renderer.Cache_ && !Renderer.Cache_->Slots.empty() && Renderer.Cache_->Slots.front().Scroll &&
			Renderer.Cache_->Slots.front().Scroll->HasReusableColumns();
	}

	HBITMAP Detail::TTrendPaintAccess::ReferenceBitmap(const TTrendRenderer& Renderer, std::size_t Index)
	{
		const auto& Slots = Renderer.Cache_->Slots;
		if (Index >= Slots.size() || !Slots[Index].Reference)
			return nullptr;
		return static_cast<HBITMAP>(GetCurrentObject(Slots[Index].Reference->GetDc(), OBJ_BITMAP));
	}
#endif

	TTrendGraph::TTrendGraph(TConstructionKey Key)
		: TCustomControl(Key, TCustomPaintStyle::Opaque, TCustomPaintBuffering::Direct)
		, OnScaleChange_(*this)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 240, 100 });
	}

	TTrendGraph::~TTrendGraph() noexcept = default;

	const TClassIdentity& TTrendGraph::StaticIdentity()
	{
		static const TClassIdentity Identity("TTrendGraph", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, false, false, false, false };
				Traits.Layout = { 63, true, true, true, false };
				Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 100 };
				return Traits;
			}());
		return Identity;
	}

	const TClassIdentity& TTrendGraph::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TTrendHistory& TTrendGraph::DisplayHistory() const
	{
		if (History_)
			return *History_;
		return GetMode() == TCreationMode::Design ? DesignHistory() : EmptyHistory();
	}

	void TTrendGraph::SetHistory(std::shared_ptr<const TTrendHistory> History)
	{
		CheckMutable();
		Dirty_ = Dirty_ || History_.get() != History.get();
		History_ = std::move(History);
		HistoryChanged();
	}

	void TTrendGraph::HistoryChanged()
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		const double Next = TrendScaleMaximum(DisplayHistory(), Style_);
		const bool Changed = Next != Maximum_;
		Maximum_ = Next;
		if (HandleAllocated() && IsWindowVisible(GetHandle()) && (Dirty_ || !Bitmap_ || Bitmap_->Version != DisplayHistory().Version()))
			Invalidate();
		if (Changed)
			OnScaleChange_.Invoke(Next);
	}

	void TTrendGraph::StyleChanged()
	{
		Dirty_ = true;
		if (Bitmap_)
			Bitmap_->Image.Renderer_.Reset();
		HistoryChanged();
	}

	TEvent<double>& TTrendGraph::GetOnScaleChange() noexcept
	{
		return OnScaleChange_;
	}

	double TTrendGraph::GetEffectiveMaximum() const
	{
		GetContext().CheckThread();
		return Maximum_;
	}

	void TTrendGraph::ReleaseHiddenPaintResources() noexcept
	{
		Bitmap_.reset();
	}

	void TTrendGraph::NativeHandleDestroyed()
	{
		ReleaseHiddenPaintResources();
		TCustomControl::NativeHandleDestroyed();
	}

	void TTrendGraph::PresentationChanged(const TPresentationChange&)
	{
		Bitmap_.reset();
		if (HandleAllocated() && IsWindowVisible(GetHandle()))
			Invalidate();
	}

	void TTrendGraph::Paint(HDC Dc, const RECT& Update)
	{
		RECT Bounds{};
		GetClientRect(GetHandle(), &Bounds);
		if (IsRectEmpty(&Bounds))
			return;
		// Printing a hidden control borrows an image for this call only.
		std::unique_ptr<TBitmap> PrintImage;
		auto& Bitmap = IsWindowVisible(GetHandle()) ? Bitmap_ : PrintImage;
		const auto Dpi = GetWindowDpi().value();
		if (!Bitmap)
			Bitmap = std::make_unique<TBitmap>();
		if (Bitmap->Image.Resize({ Bounds.right, Bounds.bottom }) || Bitmap->Dpi != Dpi)
		{
			Bitmap->Dpi = Dpi;
			Dirty_ = true;
		}
		const auto& History = DisplayHistory();
		if (Dirty_ || Bitmap->Version != History.Version())
		{
			if (Style_.ReferenceLine)
				Style_.Font = Detail::TNativeFontAccess::Resolve(*this);
			Bitmap->Image.Begin(Style_.Rendering, Dpi).Paint(Bounds, History, Style_);
			Bitmap->Version = History.Version();
			Dirty_ = false;
		}
		Bitmap->Image.Present(Dc, Update);
	}

	TAccessibleText TTrendGraph::GetAccessibleValue() const
	{
		GetContext().CheckThread();
		return AccessibleValue_;
	}

	void TTrendGraph::SetAccessibleValue(const TAccessibleText& V)
	{
		CheckMutable();
		Detail::ValidateAccessibleText(V);
		if (AccessibleValue_ == V)
			return;
		AccessibleValue_ = V;
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
	}

	class TTrendGraph::TPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TPeer(TTrendGraph& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::Image)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
			Patterns.Add(TAccessiblePattern::Value);
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
		{
			auto Result = TWinControlAccessiblePeer::ReadState(Part);
			const auto& C = static_cast<TTrendGraph&>(GetControl(Part));
			if (const auto* Text = std::get_if<TExplicitAccessibleText>(&C.AccessibleValue_))
				Result.Value = Text->Text;
			Result.ReadOnly = true;
			return Result;
		}
	};

	std::unique_ptr<TAccessiblePeer> TTrendGraph::CreateAccessibilityPeer()
	{
		return Detail::TAccessibilityAccess::MakeStockPeer<TPeer>(*this);
	}

#include "prepared_stored_field.inc"
#include "trend_properties.inc"
}
