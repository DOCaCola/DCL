namespace Detail
{
	namespace
	{
		std::array<std::atomic<std::uint64_t>, 11> ImageResourcesCreated{}, ImageResourcesReleased{};

		[[noreturn]] void PngError(TImageErrorCode Code, const char* Message)
		{
			throw TImageError(Code, Message);
		}

		void PngResult(HRESULT Result, const char* Operation)
		{
			if (FAILED(Result))
				throw TImageError(TImageErrorCode::DecodeFailed, Operation, Result);
		}

		struct TPngApartment
		{
			bool Initialized = false;

			TPngApartment()
			{
				APTTYPE Type;
				APTTYPEQUALIFIER Qualifier;
				const auto Result = CoGetApartmentType(&Type, &Qualifier);
				if (Result == CO_E_NOTINITIALIZED)
				{
					PngResult(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "WIC COM initialization failed.");
					Initialized = true;
					++ImageResourcesCreated[0];
				}
				else
					PngResult(Result, "WIC COM apartment query failed.");
			}

			~TPngApartment()
			{
				if (Initialized)
				{
					CoUninitialize();
					++ImageResourcesReleased[0];
				}
			}
		};

		template<class T, unsigned Index>
		struct TPngCom
		{
			T* Value = nullptr;
			TPngCom() = default;
			TPngCom(const TPngCom&) = delete;
			TPngCom& operator=(const TPngCom&) = delete;

			~TPngCom()
			{
				if (Value)
				{
					Value->Release();
					++ImageResourcesReleased[Index];
				}
			}

			void Acquired()
			{
				++ImageResourcesCreated[Index];
			}
		};

		unsigned PngByte(std::byte B)
		{
			return std::to_integer<unsigned>(B);
		}

		std::uint32_t PngInteger(std::span<const std::byte> B, std::size_t Offset)
		{
			return (PngByte(B[Offset]) << 24) | (PngByte(B[Offset + 1]) << 16) | (PngByte(B[Offset + 2]) << 8) | PngByte(B[Offset + 3]);
		}

		std::uint32_t PngCrc(std::span<const std::byte> Bytes)
		{
			std::uint32_t Crc = UINT32_MAX;
			for (const auto B : Bytes)
			{
				Crc ^= PngByte(B);
				for (unsigned Bit = 0; Bit < 8; ++Bit)
					Crc = (Crc >> 1) ^ ((Crc & 1) ? 0xedb88320u : 0);
			}
			return ~Crc;
		}

		struct TPngInfo
		{
			TPixelSize Size;
			unsigned Bits;
		};

		TPngInfo ScanPng(std::span<const std::byte> Png, std::optional<TPixelSize> Expected)
		{
			if (Png.size() > UINT32_MAX)
				PngError(TImageErrorCode::LimitExceeded, "PNG exceeds the WIC memory stream size.");
			constexpr std::array<unsigned, 8> Signature{ 137, 80, 78, 71, 13, 10, 26, 10 };
			if (Png.size() < 8 ||
				!std::equal(Signature.begin(), Signature.end(), Png.begin(),
					[](unsigned A, std::byte B)
					{
						return A == PngByte(B);
					}))
				PngError(TImageErrorCode::InvalidSignature, "Invalid PNG signature.");
			bool Header = false, Data = false, DataEnded = false, End = false, Palette = false;
			unsigned Bits = 0;
			TPixelSize Size{};
			for (std::size_t Offset = 8; Offset < Png.size();)
			{
				if (Png.size() - Offset < 12)
					PngError(TImageErrorCode::InvalidStructure, "Truncated PNG chunk.");
				const auto Length = PngInteger(Png, Offset);
				if (Length > INT_MAX || Length > Png.size() - Offset - 12)
					PngError(TImageErrorCode::InvalidStructure, "Truncated PNG payload.");
				std::array<char, 4> Type{};
				for (unsigned I = 0; I < 4; ++I)
				{
					Type[I] = static_cast<char>(PngByte(Png[Offset + 4 + I]));
					if (!((Type[I] >= 'A' && Type[I] <= 'Z') || (Type[I] >= 'a' && Type[I] <= 'z')))
						PngError(TImageErrorCode::InvalidStructure, "Invalid PNG chunk type.");
				}
				if (Type[2] >= 'a')
					PngError(TImageErrorCode::InvalidStructure, "Invalid PNG reserved chunk bit.");
				const std::string_view Kind(Type.data(), Type.size());
				const auto Payload = Offset + 8;
				if (PngCrc(Png.subspan(Offset + 4, Length + 4)) != PngInteger(Png, Payload + Length))
					PngError(TImageErrorCode::InvalidChecksum, "PNG chunk CRC mismatch.");
				if (!Header && Kind != "IHDR")
					PngError(TImageErrorCode::InvalidStructure, "PNG must start with IHDR.");
				if (Kind == "IHDR")
				{
					if (Header || Length != 13)
						PngError(TImageErrorCode::InvalidStructure, "Invalid PNG IHDR.");
					const auto Width = PngInteger(Png, Payload), Height = PngInteger(Png, Payload + 4);
					if (!Width || !Height || Width > INT_MAX || Height > INT_MAX)
						PngError(TImageErrorCode::LimitExceeded, "Invalid PNG dimensions.");
					Size = { static_cast<int>(Width), static_cast<int>(Height) };
					if (Expected && Size != *Expected)
						PngError(TImageErrorCode::SizeMismatch, "PNG dimensions do not match image list.");
					const auto Channels = PngByte(Png[Payload + 9]);
					if (PngByte(Png[Payload + 8]) != 8 || (Channels != 2 && Channels != 6))
						PngError(TImageErrorCode::UnsupportedPngProfile, "PNG requires RGB8 or RGBA8.");
					Bits = Channels == 2 ? 24 : 32;
					if (PngByte(Png[Payload + 10]) || PngByte(Png[Payload + 11]) || PngByte(Png[Payload + 12]) > 1)
						PngError(TImageErrorCode::InvalidStructure, "Invalid PNG compression/filter/interlace.");
					Header = true;
				}
				else if (Kind == "IDAT")
				{
					if (DataEnded)
						PngError(TImageErrorCode::InvalidStructure, "PNG IDAT chunks must be consecutive.");
					Data = true;
				}
				else
				{
					if (Data)
						DataEnded = true;
					if (Kind == "IEND")
					{
						if (!Data || Length || Payload + 4 != Png.size())
							PngError(TImageErrorCode::InvalidStructure, "Invalid PNG IEND/trailing bytes.");
						End = true;
					}
					else if (Kind == "PLTE")
					{
						if (Palette || Data || !Length || Length > 768 || Length % 3)
							PngError(TImageErrorCode::InvalidStructure, "Invalid PNG palette suggestion.");
						Palette = true;
					}
					else if (Kind == "tRNS" || Kind == "acTL" || Kind == "fcTL" || Kind == "fdAT")
						PngError(TImageErrorCode::UnsupportedPngProfile, "PNG transparency/animation profile is unsupported.");
					else if (!(Type[0] & 32))
						PngError(TImageErrorCode::InvalidStructure, "Unknown critical PNG chunk.");
				}
				Offset = Payload + Length + 4;
			}
			if (!End)
				PngError(TImageErrorCode::InvalidStructure, "PNG is missing IEND.");
			return { Size, Bits };
		}

#include "png_compressed.inc"

		template<typename F>
		void WithPngFrame(std::span<const std::byte> Png, TPngInfo Info, F&& Read)
		{
			const auto Size = Info.Size;
			const auto Bits = Info.Bits;
			if (static_cast<std::uint64_t>(Size.Width) * (Bits / 8) > UINT32_MAX)
				PngError(TImageErrorCode::LimitExceeded, "PNG row exceeds the WIC stride.");
			TPngApartment Apartment;
			TPngCom<IWICImagingFactory, 1> Factory;
			PngResult(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Factory.Value)),
				"WIC factory creation failed.");
			Factory.Acquired();
			TPngCom<IWICStream, 2> Stream;
			PngResult(Factory.Value->CreateStream(&Stream.Value), "WIC stream creation failed.");
			Stream.Acquired();
			PngResult(Stream.Value->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<std::byte*>(Png.data())), static_cast<DWORD>(Png.size())),
				"WIC memory stream initialization failed.");
			TPngCom<IWICBitmapDecoder, 3> Decoder;
			PngResult(CoCreateInstance(CLSID_WICPngDecoder, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Decoder.Value)),
				"WIC PNG decoder creation failed.");
			Decoder.Acquired();
			PngResult(Decoder.Value->Initialize(Stream.Value, WICDecodeMetadataCacheOnDemand), "WIC PNG initialization failed.");
			GUID Container{};
			UINT Frames = 0;
			PngResult(Decoder.Value->GetContainerFormat(&Container), "WIC container readback failed.");
			PngResult(Decoder.Value->GetFrameCount(&Frames), "WIC frame count failed.");
			if (Container != GUID_ContainerFormatPng || Frames != 1)
				PngError(TImageErrorCode::InvalidStructure, "WIC PNG container/frame mismatch.");
			TPngCom<IWICBitmapFrameDecode, 4> Frame;
			PngResult(Decoder.Value->GetFrame(0, &Frame.Value), "WIC frame acquisition failed.");
			Frame.Acquired();
			UINT Width = 0, Height = 0;
			WICPixelFormatGUID Format{};
			PngResult(Frame.Value->GetSize(&Width, &Height), "WIC image size failed.");
			PngResult(Frame.Value->GetPixelFormat(&Format), "WIC pixel format failed.");
			if (Width != static_cast<unsigned>(Size.Width) || Height != static_cast<unsigned>(Size.Height))
				PngError(TImageErrorCode::SizeMismatch, "WIC dimensions do not match PNG header.");
			if (Format != (Bits == 24 ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA))
				PngError(TImageErrorCode::DepthMismatch, "WIC output depth does not match PNG profile.");
			Read(*Frame.Value);
		}

		TDecodedImageReceipt DecodeScannedPng(std::span<const std::byte> Png, TPngInfo Info)
		{
			TDecodedImageReceipt Result{ Info.Size, Info.Bits, {} };
			WithPngFrame(Png, Info,
				[&](IWICBitmapFrameDecode& Frame)
				{
					const auto Stride = static_cast<std::size_t>(Info.Size.Width) * (Info.Bits / 8);
					const auto Bytes = Stride * Info.Size.Height;
					if (Bytes > UINT32_MAX)
						PngError(TImageErrorCode::LimitExceeded, "PNG exceeds a single WIC transfer.");
					Result.Pixels.resize(Bytes);
					PngResult(
						Frame.CopyPixels(nullptr, static_cast<UINT>(Stride), static_cast<UINT>(Bytes), reinterpret_cast<BYTE*>(Result.Pixels.data())),
						"WIC complete pixel decode failed.");
				});
			return Result;
		}

		TDecodedImageReceipt DecodePng(std::span<const std::byte> Png, TPixelSize Size)
		{
			const auto Info = ScanPng(Png, Size);
			VerifyPngData(Png, Size, Info.Bits);
			return DecodeScannedPng(Png, Info);
		}

		struct TImageBitmaps
		{
			HBITMAP Bitmap = nullptr, Mask = nullptr;
			TImageBitmaps() = default;
			TImageBitmaps(const TImageBitmaps&) = delete;
			TImageBitmaps& operator=(const TImageBitmaps&) = delete;

			TImageBitmaps(TImageBitmaps&& Other) noexcept
				: Bitmap(std::exchange(Other.Bitmap, nullptr))
				, Mask(std::exchange(Other.Mask, nullptr))
			{
			}

			~TImageBitmaps()
			{
				if (Bitmap)
				{
					if (!DeleteObject(Bitmap))
						FatalNativeCleanup();
					++ImageResourcesReleased[5];
				}
				if (Mask)
				{
					if (!DeleteObject(Mask))
						FatalNativeCleanup();
					++ImageResourcesReleased[6];
				}
			}
		};

	}

	TImageResourceCounts TImageTestAccess::Counts()
	{
		TImageResourceCounts Result{};
		for (unsigned I = 0; I < Result.Resources.size(); ++I)
			Result.Resources[I] = { ImageResourcesCreated[I].load(), ImageResourcesReleased[I].load() };
		return Result;
	}

	TDecodedImageReceipt TImageTestAccess::Decode(std::span<const std::byte> Png, TPixelSize Size)
	{
		return DecodePng(Png, Size);
	}
}
