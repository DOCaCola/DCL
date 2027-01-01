#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>
#include <iterator>
#include <variant>
#include <concepts>
#include <type_traits>

namespace Dcl
{
	class TImageAsset;

	namespace Detail
	{
		struct TImageAccess;
		TImageAsset PicturePreview(const TImageAsset& Asset);
	}

	enum class TImageErrorCode
	{
		InvalidBase64,
		LimitExceeded,
		InvalidSignature,
		InvalidStructure,
		InvalidChecksum,
		UnsupportedPngProfile,
		SizeMismatch,
		DepthMismatch,
		DecodeFailed,
		NativeProjectionFailed,
		UnrepresentableSource,
		Superseded,
		InvalidCompressedData,
		ProfileReadOnly
	};

	class TImageError : public std::runtime_error
	{
	public:
		TImageError(TImageErrorCode Code, std::string Message, std::optional<std::int32_t> Native = {})
			: std::runtime_error(std::move(Message))
			, Code_(Code)
			, Native_(Native)
		{
		}

		TImageErrorCode GetCode() const noexcept
		{
			return Code_;
		}

		std::optional<std::int32_t> GetNativeCode() const noexcept
		{
			return Native_;
		}

	private:
		TImageErrorCode Code_;
		std::optional<std::int32_t> Native_;
	};
	enum class TImageKind
	{
		Png,
		ColorIcon,
		MonochromeIcon,
		Bitmap
	};
	enum class TImagePixelFormat
	{
		Bgr24,
		Bgra32
	};
	enum class TBitmapAlphaMode
	{
		Opaque,
		Straight,
		Premultiplied
	};

	struct TPngImageView
	{
		int Width, Height;
		std::span<const std::byte> Png;
	};

	struct TColorIconView
	{
		int Width, Height;
		TImagePixelFormat Format;
		std::span<const std::byte> Pixels, AndMask;
	};

	struct TMonochromeIconView
	{
		int Width, Height;
		std::span<const std::byte> AndMask, XorMask;
	};

	struct TBitmapImageView
	{
		int Width, Height;
		TBitmapAlphaMode Alpha;
		std::span<const std::byte> Pixels;
		std::optional<std::span<const std::byte>> Mask;
	};

	using TImageSourceView = std::variant<TPngImageView, TColorIconView, TMonochromeIconView, TBitmapImageView>;

	class TImageEntry
	{
		using TBytes = std::vector<std::byte>;

		struct TPng
		{
			TBytes Png;
			bool operator==(const TPng&) const = default;
		};

		struct TColorIcon
		{
			TImagePixelFormat Format;
			TBytes Pixels, AndMask;
			bool operator==(const TColorIcon&) const = default;
		};

		struct TMonochromeIcon
		{
			TBytes AndMask, XorMask;
			bool operator==(const TMonochromeIcon&) const = default;
		};

		struct TBitmap
		{
			TBitmapAlphaMode Alpha;
			TBytes Pixels;
			std::optional<TBytes> Mask;
			bool operator==(const TBitmap&) const = default;
		};

		struct TStorage
		{
			int Width, Height;
			std::variant<TPng, TColorIcon, TMonochromeIcon, TBitmap> Source;
			bool operator==(const TStorage&) const = default;
		};

		[[noreturn]] static void Invalid(const char* Text)
		{
			throw TImageError(TImageErrorCode::InvalidStructure, Text);
		}

		friend struct Detail::TImageAccess;

		// Copies of an entry share its immutable bytes and their verification.
		struct TSharedStorage : TStorage
		{
			explicit TSharedStorage(TStorage&& Value)
				: TStorage(std::move(Value))
			{
			}

			mutable std::once_flag Verified;
		};

		static TBytes Copy(std::span<const std::byte> Bytes)
		{
			return { Bytes.begin(), Bytes.end() };
		}

		static void Plane(std::span<const std::byte> Data, int Width, int Height)
		{
			const auto Stride = (static_cast<std::size_t>(Width) + 7) / 8;
			if (Data.size() != Stride * Height)
				Invalid("Image mask length does not match dimensions.");
			if (Width % 8)
				for (int Y = 0; Y < Height; ++Y)
					if (std::to_integer<unsigned>(Data[Y * Stride + Stride - 1]) & ((1u << (8 - Width % 8)) - 1))
						Invalid("Unused image mask bits must be zero.");
		}

		static void Pixels(std::span<const std::byte> Data, int Width, int Height, unsigned Channels)
		{
			if (Data.size() != static_cast<std::size_t>(Width) * Height * Channels)
				Invalid("Image color length does not match dimensions.");
		}

	public:
		explicit TImageEntry(const TImageSourceView& Source)
		{
			auto Data = std::visit(
				[](const auto& S) -> TStorage
				{
					if (S.Width < 1 || S.Height < 1)
						Invalid("Image dimensions must be positive.");
					using T = std::decay_t<decltype(S)>;
					if constexpr (std::same_as<T, TPngImageView>)
					{
						return { S.Width, S.Height, TPng{ Copy(S.Png) } };
					}
					else if constexpr (std::same_as<T, TColorIconView>)
					{
						if (S.Format != TImagePixelFormat::Bgr24 && S.Format != TImagePixelFormat::Bgra32)
							Invalid("Unknown icon color format.");
						Pixels(S.Pixels, S.Width, S.Height, S.Format == TImagePixelFormat::Bgr24 ? 3 : 4);
						Plane(S.AndMask, S.Width, S.Height);
						return { S.Width, S.Height, TColorIcon{ S.Format, Copy(S.Pixels), Copy(S.AndMask) } };
					}
					else if constexpr (std::same_as<T, TMonochromeIconView>)
					{
						Plane(S.AndMask, S.Width, S.Height);
						Plane(S.XorMask, S.Width, S.Height);
						return { S.Width, S.Height, TMonochromeIcon{ Copy(S.AndMask), Copy(S.XorMask) } };
					}
					else
					{
						if (S.Alpha != TBitmapAlphaMode::Opaque && S.Alpha != TBitmapAlphaMode::Straight &&
							S.Alpha != TBitmapAlphaMode::Premultiplied)
							Invalid("Unknown bitmap alpha mode.");
						Pixels(S.Pixels, S.Width, S.Height, S.Alpha == TBitmapAlphaMode::Opaque ? 3 : 4);
						if (S.Mask)
							Plane(*S.Mask, S.Width, S.Height);
						if (S.Alpha == TBitmapAlphaMode::Premultiplied)
							for (std::size_t I = 0; I < S.Pixels.size(); I += 4)
								for (unsigned C = 0; C < 3; ++C)
									if (S.Pixels[I + C] > S.Pixels[I + 3])
										Invalid("Premultiplied image channel exceeds alpha.");
						return { S.Width, S.Height,
							TBitmap{ S.Alpha, Copy(S.Pixels), S.Mask ? std::optional<TBytes>(Copy(*S.Mask)) : std::nullopt } };
					}
				},
				Source);
			Value_ = std::make_shared<const TSharedStorage>(std::move(Data));
		}

		int GetWidth() const noexcept
		{
			return Value_->Width;
		}

		int GetHeight() const noexcept
		{
			return Value_->Height;
		}

		TImageKind GetKind() const noexcept
		{
			return static_cast<TImageKind>(Value_->Source.index());
		}

		TImageSourceView GetSource() const
		{
			return std::visit(
				[&](const auto& S) -> TImageSourceView
				{
					using T = std::decay_t<decltype(S)>;
					const auto W = GetWidth(), H = GetHeight();
					if constexpr (std::same_as<T, TPng>)
						return TPngImageView{ W, H, S.Png };
					else if constexpr (std::same_as<T, TColorIcon>)
						return TColorIconView{ W, H, S.Format, S.Pixels, S.AndMask };
					else if constexpr (std::same_as<T, TMonochromeIcon>)
						return TMonochromeIconView{ W, H, S.AndMask, S.XorMask };
					else
						return TBitmapImageView{ W, H, S.Alpha, S.Pixels,
							S.Mask ? std::optional<std::span<const std::byte>>(*S.Mask) : std::nullopt };
				},
				Value_->Source);
		}

		std::size_t GetSourceBytes() const noexcept
		{
			return std::visit(
				[](const auto& S) -> std::size_t
				{
					using T = std::decay_t<decltype(S)>;
					if constexpr (std::same_as<T, TPng>)
						return S.Png.size();
					else if constexpr (std::same_as<T, TColorIcon>)
						return S.Pixels.size() + S.AndMask.size();
					else if constexpr (std::same_as<T, TMonochromeIcon>)
						return S.AndMask.size() + S.XorMask.size();
					else
						return S.Pixels.size() + (S.Mask ? S.Mask->size() : 0);
				},
				Value_->Source);
		}

		std::size_t GetDecodedBytes() const noexcept
		{
			const auto Masks = std::visit(
				[](const auto& S) -> std::size_t
				{
					using T = std::decay_t<decltype(S)>;
					if constexpr (std::same_as<T, TPng>)
						return 0;
					else if constexpr (std::same_as<T, TColorIcon>)
						return S.AndMask.size();
					else if constexpr (std::same_as<T, TMonochromeIcon>)
						return S.AndMask.size() + S.XorMask.size();
					else
						return S.Mask ? S.Mask->size() : 0;
				},
				Value_->Source);
			return static_cast<std::size_t>(GetWidth()) * GetHeight() * 4 + Masks;
		}

		std::size_t GetDestinationDependentPixelCount() const noexcept
		{
			const auto Bit = [&](const TBytes& Bytes, int X, int Y)
			{
				return (std::to_integer<unsigned>(Bytes[static_cast<std::size_t>(Y) * ((static_cast<std::size_t>(GetWidth()) + 7) / 8) + X / 8]) >>
						   (7 - X % 8)) &
					1u;
			};
			return std::visit(
				[&](const auto& S) -> std::size_t
				{
					using T = std::decay_t<decltype(S)>;
					std::size_t Count = 0;
					if constexpr (std::same_as<T, TColorIcon> || std::same_as<T, TMonochromeIcon>)
					{
						if constexpr (std::same_as<T, TColorIcon>)
							if (S.Format == TImagePixelFormat::Bgra32)
								for (std::size_t I = 3; I < S.Pixels.size(); I += 4)
									if (S.Pixels[I] != std::byte{ 0 })
										return 0;
						for (int Y = 0; Y < GetHeight(); ++Y)
							for (int X = 0; X < GetWidth(); ++X)
								if (Bit(S.AndMask, X, Y))
								{
									if constexpr (std::same_as<T, TMonochromeIcon>)
										Count += Bit(S.XorMask, X, Y);
									else
									{
										const auto Offset =
											(static_cast<std::size_t>(Y) * GetWidth() + X) * (S.Format == TImagePixelFormat::Bgr24 ? 3 : 4);
										Count += (S.Pixels[Offset] != std::byte{ 0 } || S.Pixels[Offset + 1] != std::byte{ 0 } ||
											S.Pixels[Offset + 2] != std::byte{ 0 });
									}
								}
					}
					return Count;
				},
				Value_->Source);
		}

		bool operator==(const TImageEntry& Other) const
		{
			return Value_ == Other.Value_ || *Value_ == *Other.Value_;
		}

	private:
		std::shared_ptr<const TSharedStorage> Value_;
	};

	class TImageAsset
	{
	public:
		explicit TImageAsset(const TImageEntry& Variant)
			: TImageAsset(std::span(&Variant, 1))
		{
		}

		explicit TImageAsset(std::span<const TImageEntry> Variants)
		{
			if (Variants.empty())
				throw TImageError(TImageErrorCode::InvalidStructure, "Image asset requires a source variant.");
			const auto Width = Variants.front().GetWidth(), Height = Variants.front().GetHeight();
			for (const auto& Variant : Variants)
				if (std::int64_t{ Variant.GetWidth() } * Height != std::int64_t{ Width } * Variant.GetHeight())
					throw TImageError(TImageErrorCode::SizeMismatch, "Image asset variants must share an aspect ratio.");
			std::vector<TImageEntry> Ordered(Variants.begin(), Variants.end());
			std::ranges::sort(Ordered,
				[](const auto& A, const auto& B)
				{
					const auto AreaA = std::int64_t{ A.GetWidth() } * A.GetHeight(), AreaB = std::int64_t{ B.GetWidth() } * B.GetHeight();
					return AreaA != AreaB ? AreaA < AreaB : A.GetWidth() < B.GetWidth();
				});
			for (std::size_t I = 1; I < Ordered.size(); ++I)
				if (Ordered[I - 1].GetWidth() == Ordered[I].GetWidth() && Ordered[I - 1].GetHeight() == Ordered[I].GetHeight())
					throw TImageError(TImageErrorCode::InvalidStructure, "Image asset has duplicate source dimensions.");
			Variants_ = std::make_shared<const TSharedVariants>(std::move(Ordered));
		}

		std::size_t GetVariantCount() const noexcept
		{
			return Variants_->Entries.size();
		}

		const TImageEntry& GetVariant(std::size_t Index) const
		{
			return Variants_->Entries.at(Index);
		}

		bool operator==(const TImageAsset& Other) const
		{
			return Variants_ == Other.Variants_ || Variants_->Entries == Other.Variants_->Entries;
		}

	private:
		friend TImageAsset Detail::PicturePreview(const TImageAsset&);

		struct TSharedVariants
		{
			explicit TSharedVariants(std::vector<TImageEntry>&& Value)
				: Entries(std::move(Value))
			{
			}

			std::vector<TImageEntry> Entries;
			mutable std::once_flag PreviewReady;
			mutable std::shared_ptr<const TImageAsset> Preview;
		};

		std::shared_ptr<const TSharedVariants> Variants_;
	};

	class TImageCollection
	{
	public:
		TImageCollection() = default;

		explicit TImageCollection(std::span<const TImageAsset> Images)
		{
			if (!Images.empty())
				Values_ = std::make_shared<const std::vector<TImageAsset>>(Images.begin(), Images.end());
		}

		template<std::forward_iterator I>
		TImageCollection(I Begin, I End)
		{
			if (Begin != End)
				Values_ = std::make_shared<const std::vector<TImageAsset>>(Begin, End);
		}

		std::size_t GetCount() const noexcept
		{
			return Values_ ? Values_->size() : 0;
		}

		const TImageAsset& GetAsset(std::size_t Index) const
		{
			if (!Values_)
				throw std::out_of_range("Image collection is empty.");
			return Values_->at(Index);
		}

		bool operator==(const TImageCollection& Other) const
		{
			return Values_ == Other.Values_ || (GetCount() == Other.GetCount() && (!GetCount() || *Values_ == *Other.Values_));
		}

	private:
		std::shared_ptr<const std::vector<TImageAsset>> Values_;
	};
}
