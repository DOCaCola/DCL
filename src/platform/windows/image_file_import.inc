namespace Detail
{
	namespace
	{
		std::span<const std::byte> ImageFileRange(std::span<const std::byte> Bytes, std::size_t Offset, std::size_t Count)
		{
			if (Offset > Bytes.size() || Count > Bytes.size() - Offset)
				PngError(TImageErrorCode::InvalidStructure, "Truncated image file range.");
			return Bytes.subspan(Offset, Count);
		}

		unsigned ImageFileWord(std::span<const std::byte> Bytes, std::size_t At)
		{
			const auto B = ImageFileRange(Bytes, At, 2);
			return PngByte(B[0]) | (PngByte(B[1]) << 8);
		}

		std::uint32_t ImageFileDword(std::span<const std::byte> Bytes, std::size_t At)
		{
			const auto B = ImageFileRange(Bytes, At, 4);
			return PngByte(B[0]) | (PngByte(B[1]) << 8) | (PngByte(B[2]) << 16) | (PngByte(B[3]) << 24);
		}

		bool ImageFilePng(std::span<const std::byte> Bytes)
		{
			constexpr std::array<unsigned, 8> Signature{ 137, 80, 78, 71, 13, 10, 26, 10 };
			return Bytes.size() >= Signature.size() &&
				std::equal(Signature.begin(), Signature.end(), Bytes.begin(),
					[](unsigned A, std::byte B)
					{
						return A == PngByte(B);
					});
		}

		struct TImageFileDib
		{
			TPixelSize Size;
			unsigned Depth;
			bool TopDown;
			std::size_t HeaderBytes, PixelOffset, Stride, ColorBytes, MaskOffset, MaskStride;
		};

		TImageFileDib ParseImageFileDib(std::span<const std::byte> Bytes, bool Icon, std::optional<std::size_t> PixelOffset = {})
		{
			const auto Header = ImageFileDword(Bytes, 0);
			if (Header != 40 && Header != 108 && Header != 124)
				PngError(TImageErrorCode::UnrepresentableSource, "Image DIB header must be INFO, V4 or V5.");
			ImageFileRange(Bytes, 0, Header);
			const auto W = static_cast<std::int32_t>(ImageFileDword(Bytes, 4)), H = static_cast<std::int32_t>(ImageFileDword(Bytes, 8));
			if (W < 1 || !H || H == INT32_MIN || (Icon && (H < 0 || H % 2)))
				PngError(TImageErrorCode::InvalidStructure, "Invalid image DIB dimensions.");
			const auto Height = Icon ? H / 2 : H < 0 ? -H : H;
			if (Icon && (W > 256 || Height > 256))
				PngError(TImageErrorCode::LimitExceeded, "Image DIB dimensions exceed 1..256.");
			if (ImageFileWord(Bytes, 12) != 1)
				PngError(TImageErrorCode::InvalidStructure, "Image DIB must have one plane.");
			const auto Depth = ImageFileWord(Bytes, 14);
			if (Depth != 1 && Depth != 4 && Depth != 8 && Depth != 16 && Depth != 24 && Depth != 32)
				PngError(TImageErrorCode::UnrepresentableSource, "Unsupported image DIB depth.");
			const auto Compression = ImageFileDword(Bytes, 16);
			if (Compression != BI_RGB && Compression != BI_BITFIELDS)
				PngError(TImageErrorCode::UnrepresentableSource, "Compressed image DIB is unsupported.");
			std::size_t Table = Header;
			if (Compression == BI_BITFIELDS)
			{
				if (Depth != 16 && Depth != 32)
					PngError(TImageErrorCode::UnrepresentableSource, "Unsupported bitfield depth.");
				const auto R = ImageFileDword(Bytes, 40), G = ImageFileDword(Bytes, 44), B = ImageFileDword(Bytes, 48);
				const auto A = Header >= 108 ? ImageFileDword(Bytes, 52) : 0;
				const bool Color32 = Depth == 32 && R == 0xff0000 && G == 0xff00 && B == 0xff && (A == 0 || A == 0xff000000);
				const bool Color16 = Depth == 16 && B == 0x1f && A == 0 && ((R == 0x7c00 && G == 0x3e0) || (R == 0xf800 && G == 0x7e0));
				if (!Color32 && !Color16)
					PngError(TImageErrorCode::UnrepresentableSource, "Unsupported image DIB channel masks.");
				if (Header == 40)
					Table += 12;
			}
			if (Header >= 108)
			{
				const auto Space = ImageFileDword(Bytes, 56);
				if (Space != LCS_sRGB && Space != LCS_WINDOWS_COLOR_SPACE)
					PngError(TImageErrorCode::UnrepresentableSource, "Image DIB color space is unsupported.");
			}
			if (Header == 124 && (ImageFileDword(Bytes, 112) || ImageFileDword(Bytes, 116)))
				PngError(TImageErrorCode::UnrepresentableSource, "Image DIB embedded or linked profile is unsupported.");
			const auto Used = ImageFileDword(Bytes, 32);
			const auto Colors = Depth <= 8 ? (Used ? Used : 1u << Depth) : Used;
			if ((Depth <= 8 && Colors > (1u << Depth)) || (Depth > 8 && Colors > 256))
				PngError(TImageErrorCode::InvalidStructure, "Invalid image DIB palette length.");
			Table += static_cast<std::size_t>(Colors) * 4;
			ImageFileRange(Bytes, 0, Table);
			const auto Offset = PixelOffset.value_or(Table);
			if (Offset < Table)
				PngError(TImageErrorCode::InvalidStructure, "Image pixels overlap the DIB header or palette.");
			const auto Stride = ((static_cast<std::size_t>(W) * Depth + 31) / 32) * 4;
			const auto ColorBytes = Stride * Height, MaskStride = ((static_cast<std::size_t>(W) + 31) / 32) * 4;
			ImageFileRange(Bytes, Offset, ColorBytes);
			const auto MaskOffset = Offset + ColorBytes;
			if (Icon)
				ImageFileRange(Bytes, MaskOffset, MaskStride * Height);
			const auto Declared = ImageFileDword(Bytes, 20);
			if (Declared && Declared != ColorBytes && (!Icon || Declared != ColorBytes + MaskStride * Height))
				PngError(TImageErrorCode::InvalidStructure, "Image DIB plane length disagrees with its dimensions.");
			return { { W, Height }, Depth, H < 0, Table, Offset, Stride, ColorBytes, MaskOffset, MaskStride };
		}

		struct TImageFileFrame
		{
			TPixelSize Size;
			unsigned Depth;
			std::size_t Offset, Bytes;
			bool Png;
			std::optional<TImageFileDib> Dib;
		};
		enum class TImageFileKind
		{
			Png,
			Icon,
			Bitmap
		};

		struct TImageFileInput
		{
			std::vector<std::byte> Bytes;
			TImageFileKind Kind;
			std::vector<TImageFileFrame> Frames;
		};

		TImageFileInput ParseImageFile(std::vector<std::byte> Bytes)
		{
			TImageFileInput Result{ std::move(Bytes), TImageFileKind::Png, {} };
			const std::span<const std::byte> Data = Result.Bytes;
			if (ImageFilePng(Data))
			{
				const auto Info = ScanPng(Data, std::nullopt);
				Result.Frames.push_back({ Info.Size, Info.Bits, 0, Data.size(), true, {} });
			}
			else if (Data.size() >= 2 && ImageFileWord(Data, 0) == 0x4d42)
			{
				Result.Kind = TImageFileKind::Bitmap;
				ImageFileRange(Data, 0, 14);
				if (ImageFileDword(Data, 2) != Data.size() || ImageFileDword(Data, 6))
					PngError(TImageErrorCode::InvalidStructure, "Invalid bitmap file header.");
				const auto Offset = ImageFileDword(Data, 10);
				if (Offset < 14)
					PngError(TImageErrorCode::InvalidStructure, "Invalid bitmap pixel offset.");
				const auto Dib = ParseImageFileDib(Data.subspan(14), false, Offset - 14);
				Result.Frames.push_back({ Dib.Size, Dib.Depth, 14, Data.size() - 14, false, Dib });
			}
			else
			{
				Result.Kind = TImageFileKind::Icon;
				if (ImageFileWord(Data, 0) != 0 || ImageFileWord(Data, 2) != 1)
					PngError(TImageErrorCode::InvalidSignature, "Image file is not PNG, ICO or BMP.");
				const auto Count = ImageFileWord(Data, 4);
				if (!Count)
					PngError(TImageErrorCode::InvalidStructure, "Icon directory is empty.");
				const auto DirectoryEnd = 6 + static_cast<std::size_t>(Count) * 16;
				ImageFileRange(Data, 0, DirectoryEnd);
				Result.Frames.reserve(Count);
				for (unsigned I = 0; I < Count; ++I)
				{
					const auto At = 6 + static_cast<std::size_t>(I) * 16;
					const auto W = PngByte(Data[At]), H = PngByte(Data[At + 1]);
					const TPixelSize Size{ W ? static_cast<int>(W) : 256, H ? static_cast<int>(H) : 256 };
					if (PngByte(Data[At + 3]) || ImageFileWord(Data, At + 4) > 1)
						PngError(TImageErrorCode::InvalidStructure, "Invalid icon directory entry.");
					const auto Length = ImageFileDword(Data, At + 8), Offset = ImageFileDword(Data, At + 12);
					if (Offset < DirectoryEnd || !Length)
						PngError(TImageErrorCode::InvalidStructure, "Invalid icon frame range.");
					const auto Frame = ImageFileRange(Data, Offset, Length);
					const bool Png = ImageFilePng(Frame);
					std::optional<TImageFileDib> Dib;
					unsigned Depth;
					if (Png)
					{
						const auto Info = ScanPng(Frame, Size);
						Depth = Info.Bits;
					}
					else
					{
						Dib = ParseImageFileDib(Frame, true);
						Depth = Dib->Depth;
						if (Dib->Size != Size)
							PngError(TImageErrorCode::SizeMismatch, "Icon directory and DIB dimensions disagree.");
					}
					const auto ListedDepth = ImageFileWord(Data, At + 6);
					if (ListedDepth && ListedDepth != Depth)
						PngError(TImageErrorCode::DepthMismatch, "Icon directory and frame depths disagree.");
					Result.Frames.push_back({ Size, Depth, Offset, Length, Png, Dib });
				}
			}
			return Result;
		}

		std::vector<std::byte> ImageFilePlane(
			std::span<const std::byte> Bytes, std::size_t Offset, std::size_t Stride, std::size_t Tight, int Height, bool TopDown)
		{
			std::vector<std::byte> Result(Tight * Height);
			for (int Y = 0; Y < Height; ++Y)
				std::copy_n(Bytes.data() + Offset + (TopDown ? Y : Height - 1 - Y) * Stride, Tight, Result.data() + Y * Tight);
			return Result;
		}

		std::vector<std::uint32_t> NativeIconResource(std::span<const std::byte> Bytes, const TImageFileDib& D)
		{
			const auto Header = ImageFileDword(Bytes, 0), Compression = ImageFileDword(Bytes, 16);
			const auto Masks = Compression == BI_BITFIELDS ? 12u : 0u;
			const auto SourceTable = Header + (Header == 40 ? Masks : 0);
			const auto Palette = D.HeaderBytes - SourceTable;
			const auto NativeTable = 40 + Masks + Palette, MaskBytes = D.MaskStride * D.Size.Height;
			const auto Length = NativeTable + D.ColorBytes + MaskBytes;
			std::vector<std::uint32_t> Resource((Length + 3) / 4);
			auto* Target = reinterpret_cast<std::byte*>(Resource.data());
			std::memcpy(Target, Bytes.data(), 40);
			auto& Info = *reinterpret_cast<BITMAPINFOHEADER*>(Target);
			Info.biSize = 40;
			Info.biSizeImage = static_cast<DWORD>(D.ColorBytes);
			if (Masks)
				std::memcpy(Target + 40, Bytes.data() + 40, Masks);
			std::memcpy(Target + 40 + Masks, Bytes.data() + SourceTable, Palette);
			std::memcpy(Target + NativeTable, Bytes.data() + D.PixelOffset, D.ColorBytes);
			std::memcpy(Target + NativeTable + D.ColorBytes, Bytes.data() + D.MaskOffset, MaskBytes);
			return Resource;
		}

		TImageEntry DecodeImageFileFrame(const TImageFileInput& Input, std::size_t Index, TBitmapAlphaMode Alpha)
		{
			const auto& F = Input.Frames.at(Index);
			const auto Bytes = std::span(Input.Bytes).subspan(F.Offset, F.Bytes);
			if (F.Png)
			{
				auto Entry = PngEntry(F.Size, Bytes);
				TImageAccess::VerifiedPng(Entry, TPngInfo{ F.Size, F.Depth });
				return Entry;
			}
			const auto& D = F.Dib.value();
			const auto W = D.Size.Width, H = D.Size.Height;
			if (Input.Kind == TImageFileKind::Bitmap && Alpha != TBitmapAlphaMode::Opaque && D.Depth != 32)
				PngError(TImageErrorCode::DepthMismatch, "Alpha bitmap import requires 32-bit source data.");
			if (D.Depth <= 8)
			{
				const auto Used = ImageFileDword(Bytes, 32), Colors = Used ? Used : 1u << D.Depth;
				for (int Y = 0; Y < H; ++Y)
					for (int X = 0; X < W; ++X)
					{
						const auto Byte =
							PngByte(Bytes[D.PixelOffset + static_cast<std::size_t>(Y) * D.Stride + static_cast<std::size_t>(X) * D.Depth / 8]);
						const auto PaletteIndex = (Byte >> (8 - D.Depth - (static_cast<std::size_t>(X) * D.Depth) % 8)) & ((1u << D.Depth) - 1);
						if (PaletteIndex >= Colors)
							PngError(TImageErrorCode::InvalidStructure, "Image pixel index exceeds its palette.");
					}
			}
			if (D.Depth == 24 || D.Depth == 32)
			{
				auto Pixels = ImageFilePlane(Bytes, D.PixelOffset, D.Stride, static_cast<std::size_t>(W) * (D.Depth / 8), H, D.TopDown);
				if (Input.Kind == TImageFileKind::Icon)
				{
					auto Mask = ImageFilePlane(Bytes, D.MaskOffset, D.MaskStride, (W + 7) / 8, H, false);
					if (W % 8)
						for (int Y = 0; Y < H; ++Y)
							Mask[static_cast<std::size_t>(Y) * ((W + 7) / 8) + (W + 7) / 8 - 1] &= static_cast<std::byte>(255u << (8 - W % 8));
					return TImageEntry(TColorIconView{ W, H, D.Depth == 24 ? TImagePixelFormat::Bgr24 : TImagePixelFormat::Bgra32, Pixels, Mask });
				}
				if (Alpha == TBitmapAlphaMode::Opaque && D.Depth == 32)
				{
					std::vector<std::byte> Opaque(static_cast<std::size_t>(W) * H * 3);
					for (std::size_t I = 0; I < Opaque.size() / 3; ++I)
						std::copy_n(Pixels.data() + I * 4, 3, Opaque.data() + I * 3);
					Pixels = std::move(Opaque);
				}
				return TImageEntry(TBitmapImageView{ W, H, Alpha, Pixels, {} });
			}
			if (Input.Kind == TImageFileKind::Icon)
			{
				auto Resource = NativeIconResource(Bytes, D);
				TResourceIcon Icon{ CreateIconFromResourceEx(
					reinterpret_cast<PBYTE>(Resource.data()), static_cast<DWORD>(Resource.size() * 4), TRUE, 0x00030000, W, H, LR_DEFAULTCOLOR) };
				if (!Icon.Handle)
					throw TImageError(TImageErrorCode::NativeProjectionFailed, "CreateIconFromResourceEx image import failed.",
						static_cast<std::int32_t>(GetLastError()));
				++ImageResourcesCreated[9];
				return SnapshotIcon(Icon.Handle, D.Size);
			}
			std::vector<std::uint32_t> Format((D.HeaderBytes + 3) / 4);
			std::memcpy(Format.data(), Bytes.data(), D.HeaderBytes);
			void* Address = nullptr;
			TImageMemoryDc Dc;
			TResourceBitmap Bitmap{ CreateDIBSection(
				Dc.Handle, reinterpret_cast<const BITMAPINFO*>(Format.data()), DIB_RGB_COLORS, &Address, nullptr, 0) };
			if (!Bitmap.Handle)
				throw TImageError(
					TImageErrorCode::NativeProjectionFailed, "CreateDIBSection image import failed.", static_cast<std::int32_t>(GetLastError()));
			++ImageResourcesCreated[10];
			const auto Actual = ImageBitmap(Bitmap.Handle);
			ImageDimensions(Actual, D.Size);
			ImageResult(Actual.bmWidthBytes > 0 && static_cast<std::size_t>(Actual.bmWidthBytes) == D.Stride, "Import DIB stride mismatch.");
			std::memcpy(Address, Bytes.data() + D.PixelOffset, D.ColorBytes);
			return SnapshotBitmap(Bitmap.Handle, nullptr, Alpha, D.Size);
		}

		std::vector<bool> RecommendedImageFrames(const TImageFileInput& Input)
		{
			std::map<std::pair<int, int>, std::size_t> Best;
			for (std::size_t I = 0; I < Input.Frames.size(); ++I)
			{
				const auto& F = Input.Frames[I];
				const auto Key = std::pair{ F.Size.Width, F.Size.Height };
				const auto Found = Best.find(Key);
				if (Found == Best.end())
					Best.emplace(Key, I);
				else if (Input.Frames[Found->second].Depth < F.Depth)
					Found->second = I;
			}
			std::vector<bool> Selected(Input.Frames.size());
			for (const auto& [Key, I] : Best)
				Selected[I] = true;
			return Selected;
		}

		std::wstring ImageFrameSelectionError(const TImageFileInput& Input, const std::vector<bool>& Selected)
		{
			std::set<std::pair<int, int>> Sizes;
			std::optional<TPixelSize> First;
			std::size_t Count = 0;
			for (std::size_t I = 0; I < Selected.size(); ++I)
				if (Selected[I])
				{
					++Count;
					const auto Size = Input.Frames[I].Size;
					if (!Sizes.emplace(Size.Width, Size.Height).second)
						return L"Duplicate size " + ImageDimensions(Size) + L"; deselect frames of this size.";
					if (First && First->Width * Size.Height != First->Height * Size.Width)
						return L"Different aspects: " + ImageDimensions(*First) + L" and " + ImageDimensions(Size) +
							L"; deselect conflicting frames.";
					First = Size;
				}
			if (!Count)
				return L"Select at least one frame.";
			return {};
		}

		TImageAsset DecodeImageFile(const TImageFileInput& Input, const std::vector<bool>& Selected, TBitmapAlphaMode Alpha)
		{
			const auto Error = ImageFrameSelectionError(Input, Selected);
			if (!Error.empty())
				throw std::invalid_argument("Image frame selection is invalid.");
			std::vector<TImageEntry> Frames;
			Frames.reserve(Selected.size());
			for (std::size_t I = 0; I < Selected.size(); ++I)
				if (Selected[I])
					Frames.push_back(DecodeImageFileFrame(Input, I, Alpha));
			return TImageAsset(Frames);
		}
	}
}
