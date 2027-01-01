#pragma once
#include "test_support.hpp"
#include "native_callback.hpp"
#include "window_image_diagnostics.hpp"
#include "stock_command_scaling_oracle.hpp"
#include "../src/platform/windows/command_glyphs.hpp"
#include <dcl/windows_bars.hpp>
#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>

namespace DclTests::CommandGlyphOracle
{
	using namespace Dcl;

	struct TExpectedGlyph
	{
		Detail::TCommandGlyph Glyph;
		const char* File;
	};

	inline constexpr std::array ExpectedGlyphs{
#define DCL_COMMAND_GLYPH(Name, File) TExpectedGlyph{ Detail::TCommandGlyph::Name, File },
#include "../src/platform/windows/command_glyphs.def"
#undef DCL_COMMAND_GLYPH
	};

	inline std::uint32_t GlyphSourceDword(const std::vector<unsigned char>& Bytes, std::size_t Offset)
	{
		ImageRequire(Offset + 4 <= Bytes.size(), "Command ICO DWORD bounds");
		std::uint32_t Value;
		std::memcpy(&Value, Bytes.data() + Offset, 4);
		return Value;
	}

	struct TGlyphBitmap
	{
		int Width, Height;
		std::vector<std::uint32_t> Pixels;
	};

	inline TGlyphBitmap GlyphStoredBitmap(HBITMAP Bitmap, HDC Dc)
	{
		BITMAP Object{};
		ImageRequire(GetObjectW(Bitmap, sizeof(Object), &Object) == sizeof(Object), "Command image bitmap");
		TGlyphBitmap Result{ Object.bmWidth, Object.bmHeight,
			std::vector<std::uint32_t>(static_cast<std::size_t>(Object.bmWidth) * Object.bmHeight) };
		BITMAPINFO Format{};
		Format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Format.bmiHeader.biWidth = Object.bmWidth;
		Format.bmiHeader.biHeight = -Object.bmHeight;
		Format.bmiHeader.biPlanes = 1;
		Format.bmiHeader.biBitCount = 32;
		ImageRequire(GetDIBits(Dc, Bitmap, 0, Object.bmHeight, Result.Pixels.data(), &Format, DIB_RGB_COLORS) == Object.bmHeight,
			"Command image bitmap readback");
		return Result;
	}

	inline std::vector<unsigned char> GlyphSourceFile(const char* File)
	{
		const auto Path = std::filesystem::path(DCL_FIXTURES).parent_path().parent_path() / "src/platform/windows/resources/icons" / File;
		std::ifstream Input(Path, std::ios::binary);
		ImageRequire(Input.good(), "Command ICO source");
		return { std::istreambuf_iterator<char>(Input), {} };
	}

	inline std::size_t GlyphSourceFrame(const std::vector<unsigned char>& Bytes, int Side)
	{
		ImageRequire(Bytes.size() >= 6, "Command source directory");
		const unsigned Count = Bytes[4] | (static_cast<unsigned>(Bytes[5]) << 8);
		ImageRequire(Bytes.size() >= 6 + Count * 16, "Command source directory bounds");
		for (unsigned I = 0; I < Count; ++I)
		{
			const auto At = 6 + I * 16;
			const int Width = Bytes[At] ? Bytes[At] : 256, Height = Bytes[At + 1] ? Bytes[At + 1] : 256;
			if (Width != Side || Height != Side)
				continue;
			const auto Offset = GlyphSourceDword(Bytes, At + 12), Length = GlyphSourceDword(Bytes, At + 8);
			const auto Expected = 40 + Side * Side * 4 + ((Side + 31) / 32) * 4 * Side;
			ImageRequire(Offset <= Bytes.size() && Length <= Bytes.size() - Offset && Length == static_cast<unsigned>(Expected),
				"Command source frame bounds");
			ImageRequire(GlyphSourceDword(Bytes, Offset) == 40 && GlyphSourceDword(Bytes, Offset + 4) == static_cast<unsigned>(Side) &&
					GlyphSourceDword(Bytes, Offset + 8) == static_cast<unsigned>(Side * 2) && GlyphSourceDword(Bytes, Offset + 16) == BI_RGB,
				"Command source DIB");
			return Offset;
		}
		throw std::logic_error("Missing original command source frame.");
	}

	inline std::size_t CheckCommandSources(const TImageAsset& Asset, const char* File)
	{
		const auto Bytes = GlyphSourceFile(File);
		CHECK(Asset.GetVariantCount() == 3);
		std::size_t SourceBytes = 0;
		for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
		{
			const int Side = std::array{ 16, 24, 32 }[I];
			const auto Offset = GlyphSourceFrame(Bytes, Side);
			const auto& Entry = Asset.GetVariant(I);
			CHECK(Entry.GetWidth() == Side && Entry.GetHeight() == Side);
			const auto Source = std::get<TColorIconView>(Entry.GetSource());
			CHECK(Source.Format == TImagePixelFormat::Bgra32);
			const auto Stride = ((Side + 31) / 32) * 4, Tight = (Side + 7) / 8;
			for (int Y = 0; Y < Side; ++Y)
			{
				const auto Color = Offset + 40 + static_cast<std::size_t>(Side - 1 - Y) * Side * 4;
				const auto Mask = Offset + 40 + Side * Side * 4 + static_cast<std::size_t>(Side - 1 - Y) * Stride;
				CHECK(std::equal(Source.Pixels.begin() + Y * Side * 4, Source.Pixels.begin() + (Y + 1) * Side * 4,
					reinterpret_cast<const std::byte*>(Bytes.data() + Color)));
				CHECK(std::equal(Source.AndMask.begin() + Y * Tight, Source.AndMask.begin() + (Y + 1) * Tight,
					reinterpret_cast<const std::byte*>(Bytes.data() + Mask)));
			}
			SourceBytes += Entry.GetSourceBytes();
		}
		return SourceBytes;
	}

	inline void CheckCommandGlyph(TImageList& Images, int Index, const char* File, TDpi Dpi = TDpi(96))
	{
		const auto Bytes = GlyphSourceFile(File);
		const auto Side = LogicalToPixels(Images.GetDisplaySize(), Dpi).Width;
		const auto Offset = GlyphSourceFrame(Bytes, Side);
		const auto Stride = ((Side + 31) / 32) * 4;
		const auto View = Images.AcquireNativeView(Dpi);
		CHECK(View.GetPixelSize() == (TPixelSize{ Side, Side }));
		IMAGEINFO Info{};
		ImageRequire(ImageList_GetImageInfo(View.GetHandle(), Index, &Info) != FALSE, "Command native slot");
		TImageBitmap Drawn(Side, Side);
		const auto Color = GlyphStoredBitmap(Info.hbmImage, Drawn.Dc), Mask = GlyphStoredBitmap(Info.hbmMask, Drawn.Dc);
		constexpr std::uint32_t Background = 0x0035465a;
		std::fill_n(Drawn.Pixels, Side * Side, Background);
		ImageRequire(ImageList_Draw(View.GetHandle(), Index, Drawn.Dc, 0, 0, ILD_TRANSPARENT) != FALSE, "Command native render");
		ImageRequire(GdiFlush() != FALSE, "Command render flush");
		unsigned Mismatches = 0;
		for (int Y = 0; Y < Side; ++Y)
			for (int X = 0; X < Side; ++X)
			{
				const auto Source = GlyphSourceDword(Bytes, Offset + 40 + 4 * ((Side - 1 - Y) * Side + X)), Alpha = Source >> 24;
				std::uint32_t Expected = Alpha << 24;
				for (unsigned Shift : { 0u, 8u, 16u })
					Expected |= ((((Source >> Shift) & 255) * Alpha + 128) / 255) << Shift;
				const auto Stored = Color.Pixels[(Info.rcImage.top + Y) * Color.Width + Info.rcImage.left + X];
				const bool SourceMask = (Bytes[Offset + 40 + Side * Side * 4 + (Side - 1 - Y) * Stride + X / 8] & (0x80u >> (X % 8))) != 0;
				const bool StoredMask = (Mask.Pixels[(Info.rcImage.top + Y) * Mask.Width + Info.rcImage.left + X] & 0xffffff) != 0;
				const auto Render = Drawn.Pixels[Y * Side + X] & 0xffffff;
				const bool Good = Stored == Expected && SourceMask == StoredMask && (Alpha != 0 || Render == Background) &&
					(Alpha != 255 || Render == (Source & 0xffffff));
				if (!Good && Mismatches++ < 4)
					std::printf("COMMAND_GLYPH_PIXEL file=%s dpi=%u x=%d y=%d source=%08x expected=%08x stored=%08x masks=%d/%d render=%06x\n", File,
						Dpi.GetValue(), X, Y, Source, Expected, Stored, SourceMask, StoredMask, Render);
				CHECK(Good);
			}
		if (Mismatches)
			throw TScenarioFailure{};
	}

	inline void CheckScaledCommandGlyph(TImageList& Images, int Index)
	{
		const auto View = Images.AcquireNativeView(TDpi(120));
		CHECK(View.GetPixelSize() == (TPixelSize{ 20, 20 }));
		IMAGEINFO Info{};
		ImageRequire(ImageList_GetImageInfo(View.GetHandle(), Index, &Info) != FALSE, "Scaled command slot");
		TImageBitmap Drawn(20, 20);
		const auto Color = GlyphStoredBitmap(Info.hbmImage, Drawn.Dc), Mask = GlyphStoredBitmap(Info.hbmMask, Drawn.Dc);
		for (unsigned Y = 0; Y < 20; ++Y)
			for (unsigned X = 0; X < 20; ++X)
			{
				const auto At = (Y * 20 + X) * 4;
				const auto* P = StockCommandScalingOracle::Expected + At;
				const std::uint32_t Expected = P[0] | (static_cast<std::uint32_t>(P[1]) << 8) | (static_cast<std::uint32_t>(P[2]) << 16) |
					(static_cast<std::uint32_t>(P[3]) << 24);
				CHECK(Color.Pixels[(Info.rcImage.top + Y) * Color.Width + Info.rcImage.left + X] == Expected);
				CHECK(((Mask.Pixels[(Info.rcImage.top + Y) * Mask.Width + Info.rcImage.left + X] & 0xffffff) != 0) == (P[3] == 0));
			}
	}

	struct TToolbarGlyph
	{
		std::size_t Item;
		int Image;
		const char* File;
	};

	inline void CheckToolbar(TToolBar& Tools, std::initializer_list<TToolbarGlyph> Expected)
	{
		const auto Images = Tools.GetImages();
		ImageRequire(Images && Tools.GetHandle(), "Toolbar command images are realized");
		CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Tools.GetHandle(), TB_GETIMAGELIST, 0, 0)) ==
			Images.Get()->AcquireNativeView(*Tools.GetWindowDpi()).GetHandle());
		std::size_t Commands = 0;
		for (std::size_t I = 0; I < Tools.GetItemCount(); ++I)
			if (Tools.GetItem(I).GetStyle() != TToolBarButtonStyle::Separator)
				++Commands;
		CHECK(Commands == Expected.size());
		for (const auto& E : Expected)
		{
			const auto& Item = Tools.GetItem(E.Item);
			TBBUTTON Native{};
			ImageRequire(
				NativeSendMessage(Tools.GetHandle(), TB_GETBUTTON, E.Item, reinterpret_cast<LPARAM>(&Native)) != 0, "Toolbar native command slot");
			CHECK(Item.GetStyle() != TToolBarButtonStyle::Separator && Item.GetImageIndex() == E.Image && Native.iBitmap == E.Image);
			CHECK(Native.idCommand == Item.GetNativeCommandId());
			CHECK(((Native.fsState & TBSTATE_ENABLED) != 0) == Item.GetEnabled());
			CHECK(((Native.fsState & TBSTATE_CHECKED) != 0) == Item.GetChecked());
			CheckCommandGlyph(*Images.Get(), E.Image, E.File);
		}
		std::printf("7S_TOOLBAR_GLYPHS toolbar=%.*s commands=%zu native_binding=exact indices=exact state=exact pixels=exact\n",
			static_cast<int>(Tools.GetName().size()), Tools.GetName().data(), Commands);
	}
}
