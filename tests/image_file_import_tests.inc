#include "../src/platform/windows/image_dialog_test_access.hpp"
#include "image_file_fixtures.hpp"
#include <fstream>

namespace DclTests::Geometry
{
	namespace
	{
		void ImageFileImport()
		{
			namespace I = ImageFileFixtures;
			using A = Detail::TImageListDialogAccess;
			const auto Path = std::filesystem::temp_directory_path() / L"dcl-image-import-fixture.bin";

			struct TCleanup
			{
				std::filesystem::path Path;

				~TCleanup()
				{
					std::filesystem::remove(Path);
				}
			} Cleanup{ Path };

			const auto Read = [&](const I::TBytes& B, TBitmapAlphaMode Alpha = TBitmapAlphaMode::Opaque)
			{
				{
					std::ofstream File(Path, std::ios::binary);
					File.write(reinterpret_cast<const char*>(B.data()), B.size());
				}
				return A::ReadFile(Path, Alpha);
			};
			const auto Refused = [&](const I::TBytes& B, TImageErrorCode Code, TBitmapAlphaMode Alpha = TBitmapAlphaMode::Opaque)
			{
				try
				{
					(void)Read(B, Alpha);
				}
				catch (const TImageError& E)
				{
					return E.GetCode() == Code;
				}
				return false;
			};
			for (const auto Depth : { 24u, 32u })
				for (const bool TopDown : { false, true })
					for (const auto Header : { 40u, 108u, 124u })
					{
						for (const auto Alpha : { TBitmapAlphaMode::Opaque, TBitmapAlphaMode::Straight, TBitmapAlphaMode::Premultiplied })
						{
							const auto Bytes = I::Bitmap(3, 2, Depth, TopDown, Header, Header != 40 && Depth == 32);
							if (Depth != 32 && Alpha != TBitmapAlphaMode::Opaque)
							{
								CHECK(Refused(Bytes, TImageErrorCode::DepthMismatch, Alpha));
								continue;
							}
							const auto Asset = Read(Bytes, Alpha);
							CHECK(Asset.GetVariantCount() == 1);
							const auto Source = std::get<TBitmapImageView>(Asset.GetVariant(0).GetSource());
							CHECK(Source.Width == 3 && Source.Height == 2 && Source.Alpha == Alpha && !Source.Mask);
							const auto Channels = Alpha == TBitmapAlphaMode::Opaque ? 3 : 4;
							for (int Y = 0; Y < 2; ++Y)
								for (int X = 0; X < 3; ++X)
								{
									const auto At = (Y * 3 + X) * Channels;
									CHECK(Source.Pixels[At] == static_cast<std::byte>(30 + X));
									CHECK(Source.Pixels[At + 1] == static_cast<std::byte>(60 + Y));
									CHECK(Source.Pixels[At + 2] == static_cast<std::byte>(90 + X + Y));
									if (Channels == 4)
										CHECK(Source.Pixels[At + 3] == std::byte{ 128 });
								}
						}
					}
			for (const auto Depth : { 1u, 4u, 8u, 16u })
				for (const auto Header : { 40u, 108u, 124u })
				{
					const auto Asset = Read(I::Bitmap(3, 2, Depth, false, Header, Depth == 16));
					const auto Source = std::get<TBitmapImageView>(Asset.GetVariant(0).GetSource());
					for (int Y = 0; Y < 2; ++Y)
						for (int X = 0; X < 3; ++X)
						{
							const auto At = (Y * 3 + X) * 3;
							const bool High = (X + Y) % 2;
							const unsigned Mono = X == 0 && Y == 0 ? 255 : 0;
							CHECK(Source.Pixels[At] == static_cast<std::byte>(Depth == 1 ? Mono : Depth == 16 ? 0 : High ? 61 : 11));
							CHECK(Source.Pixels[At + 1] == static_cast<std::byte>(Depth == 1 ? Mono : Depth == 16 ? 255 : High ? 79 : 23));
							CHECK(Source.Pixels[At + 2] == static_cast<std::byte>(Depth == 1 ? Mono : Depth == 16 ? 0 : High ? 101 : 37));
						}
				}
			for (const auto Depth : { 1u, 4u, 8u, 16u, 24u, 32u })
				for (const auto Header : { 40u, 108u, 124u })
				{
					std::printf("IMAGE_ICON_IMPORT_OPERAND depth=%u header=%u width=3 height=2 compression=0 masks=0,0,0,0\n", Depth, Header);
					const I::TFrame F{ 3, 2, Depth, I::Dib(3, 2, Depth, true, false, Header) };
					const auto Asset = Read(I::Icon(std::span(&F, 1)));
					const auto& Entry = Asset.GetVariant(0);
					CHECK(Entry.GetWidth() == 3 && Entry.GetHeight() == 2);
					if (Depth == 1)
					{
						const auto S = std::get<TMonochromeIconView>(Entry.GetSource());
						CHECK(S.AndMask[0] == std::byte{ 128 } && S.XorMask[0] == std::byte{ 128 });
						CHECK(Entry.GetDestinationDependentPixelCount() == 1);
					}
					else
					{
						const auto S = std::get<TColorIconView>(Entry.GetSource());
						CHECK(S.AndMask[0] == std::byte{ 128 });
						if (Depth >= 24)
							CHECK(S.Pixels[0] == std::byte{ 30 } && S.Pixels[1] == std::byte{ 60 } && S.Pixels[2] == std::byte{ 90 });
						else if (Depth != 16)
							CHECK(S.Pixels[0] == std::byte{ 11 } && S.Pixels[1] == std::byte{ 23 } && S.Pixels[2] == std::byte{ 37 });
					}
				}
			for (const auto Header : { 40u, 108u, 124u })
			{
				std::printf("IMAGE_ICON_IMPORT_OPERAND depth=16 header=%u width=3 height=2 compression=3 masks=f800,7e0,1f,0\n", Header);
				const I::TFrame F{ 3, 2, 16, I::Dib(3, 2, 16, true, false, Header, true) };
				const auto Asset = Read(I::Icon(std::span(&F, 1)));
				const auto S = std::get<TColorIconView>(Asset.GetVariant(0).GetSource());
				CHECK(S.Pixels[0] == std::byte{ 0 } && S.Pixels[1] == std::byte{ 255 } && S.Pixels[2] == std::byte{ 0 });
				if (Header != 40)
				{
					auto WithAlpha = F;
					I::Put(WithAlpha.Bytes, 52, 0x8000);
					CHECK(Refused(I::Icon(std::span(&WithAlpha, 1)), TImageErrorCode::UnrepresentableSource));
				}
			}
			const auto Png = std::span(reinterpret_cast<const std::byte*>(PngFixtures::Transparent.data()), PngFixtures::Transparent.size());
			// A private ancillary chunk with a 256 KiB payload keeps the original pixels.
			I::TBytes LargePng(Png.begin(), Png.begin() + 33);
			for (auto B : { 0, 4, 0, 0, 114, 105, 77, 103 })
				LargePng.push_back(static_cast<std::byte>(B));
			LargePng.resize(LargePng.size() + 262144);
			for (int Shift : { 24, 16, 8, 0 })
				LargePng.push_back(static_cast<std::byte>((0xae9be0e8u >> Shift) & 255));
			LargePng.insert(LargePng.end(), Png.begin() + 33, Png.end());
			// A valid IHDR CRC for 1,000,000 square with only sixteen rows of data.
			I::TBytes FalseSize(Png.begin(), Png.end());
			I::Put(FalseSize, 16, 0x40420f00);
			I::Put(FalseSize, 20, 0x40420f00);
			I::Put(FalseSize, 29, 0x7d386d5c);
			CHECK(Refused(FalseSize, TImageErrorCode::InvalidCompressedData));
			const auto Chunks = PngFixtures::ManyChunks();
			const auto Span = std::as_bytes(std::span(Chunks));
			I::TBytes Split(Span.begin(), Span.end());
			const auto Chunked = Read(Split);
			CHECK(std::ranges::equal(std::get<TPngImageView>(Chunked.GetVariant(0).GetSource()).Png, Span));
			Split[Split.size() - 13] ^= std::byte{ 1 };
			CHECK(Refused(Split, TImageErrorCode::InvalidChecksum));
			const auto Imported = Read(LargePng);
			CHECK(std::ranges::equal(std::get<TPngImageView>(Imported.GetVariant(0).GetSource()).Png, LargePng));
			const std::array Frames{ I::TFrame{ 16, 16, 32, { Png.begin(), Png.end() } }, I::TFrame{ 256, 256, 24, I::Dib(256, 256, 24, true) } };
			const auto Asset = Read(I::Icon(Frames));
			CHECK(Asset.GetVariantCount() == 2);
			const auto Stored = std::get<TPngImageView>(Asset.GetVariant(0).GetSource());
			CHECK(std::ranges::equal(Stored.Png, Png));
			auto Bad = I::Bitmap(3, 2, 32, false, 124, true);
			I::Put(Bad, 14 + 112, 124);
			CHECK(Refused(Bad, TImageErrorCode::UnrepresentableSource));
			for (const auto Header : { 108u, 124u })
			{
				auto NoAlpha = I::Bitmap(3, 2, 32, false, Header, true);
				I::Put(NoAlpha, 14 + 52, 0);
				CHECK(Read(NoAlpha, TBitmapAlphaMode::Straight).GetVariant(0).GetKind() == TImageKind::Bitmap);
			}
			Bad = I::Bitmap(3, 2, 32, false, 108, true);
			I::Put(Bad, 14 + 40, 0xff);
			CHECK(Refused(Bad, TImageErrorCode::UnrepresentableSource));
			Bad = I::Bitmap(3, 2, 24);
			Bad.pop_back();
			CHECK(Refused(Bad, TImageErrorCode::InvalidStructure));
			Bad = I::Bitmap(3, 2, 24);
			I::Put(Bad, 14 + 16, 1);
			CHECK(Refused(Bad, TImageErrorCode::UnrepresentableSource));
			Bad = I::Bitmap(3, 2, 24);
			I::Put(Bad, 14 + 4, 257);
			CHECK(Refused(Bad, TImageErrorCode::InvalidStructure));
			Bad = I::Bitmap(3, 2, 8);
			I::Put(Bad, 14 + 32, 1);
			CHECK(Refused(Bad, TImageErrorCode::InvalidStructure));
			Bad = I::Icon(Frames);
			I::Put(Bad, 2, 2, 2);
			CHECK(Refused(Bad, TImageErrorCode::InvalidSignature));
			Bad = I::Icon(Frames);
			I::Put(Bad, 6 + 16 + 8, 0xffffffff);
			CHECK(Refused(Bad, TImageErrorCode::InvalidStructure));
			Bad = I::Bitmap(3, 2, 32);
			Bad[54 + 2] = std::byte{ 200 };
			CHECK(Refused(Bad, TImageErrorCode::InvalidStructure, TBitmapAlphaMode::Premultiplied));
			CHECK(Read(I::Bitmap(3000, 1000, 24)).GetVariant(0).GetWidth() == 3000);
			std::puts("IMAGE_FILE_IMPORT png_exact=1 icon_planes=1 bitmap_rows=1 explicit_alpha=1 palettes=1 v4_v5_bitfields=1 strict_ranges=1");
		}
	}
}
