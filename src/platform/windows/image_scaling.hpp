#pragma once
#include <dcl/geometry.hpp>
#include <dcl/image_collection.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <intrin.h>
#include <cstring>

namespace Dcl::Detail
{
	namespace ImageScaling
	{

		struct TTap
		{
			int Index;
			std::uint64_t Weight;
		};

		struct TRange
		{
			std::size_t Begin, End;
		};

		struct TAxis
		{
			std::uint64_t Denominator;
			std::vector<TTap> Taps;
			std::vector<TRange> Ranges;

			TAxis(int Source, std::int64_t Target)
			{
				Denominator = Source > Target ? Source : Source == Target ? 1 : 2ll * Target;
				Taps.reserve(static_cast<std::size_t>(Source) + 2ull * Target);
				Ranges.reserve(Target);
				for (std::int64_t J = 0; J < Target; ++J)
				{
					const auto Begin = Taps.size();
					if (Source > Target)
					{
						const auto Left = J * Source, Right = (J + 1) * Source;
						for (int I = static_cast<int>(Left / Target); I * Target < Right; ++I)
							Taps.push_back({ I, static_cast<std::uint64_t>(std::min(Right, (I + 1) * Target) - std::max(Left, I * Target)) });
					}
					else if (Source == Target)
						Taps.push_back({ static_cast<int>(J), 1 });
					else
					{
						const auto Numerator = (2 * J + 1) * Source - Target, Divisor = 2ll * Target;
						int Lower = static_cast<int>(Numerator / Divisor);
						auto Remainder = Numerator % Divisor;
						if (Remainder < 0)
						{
							--Lower;
							Remainder += Divisor;
						}
						Taps.push_back({ std::clamp(Lower, 0, Source - 1), static_cast<std::uint64_t>(Divisor - Remainder) });
						if (Remainder)
							Taps.push_back({ std::clamp(Lower + 1, 0, Source - 1), static_cast<std::uint64_t>(Remainder) });
					}
					Ranges.push_back({ Begin, Taps.size() });
				}
			}
		};
	}

	inline const TImageEntry& SelectImageVariant(const TImageAsset& Asset, TPixelSize Target)
	{
		if (Target.Width < 1 || Target.Height < 1)
			throw TImageError(TImageErrorCode::LimitExceeded, "Image projection dimensions exceed their bounds.");
		// Canonical order and the common aspect ratio make the first covering
		// source the exact match when present, otherwise the smallest cover.
		for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
		{
			const auto& Variant = Asset.GetVariant(I);
			if (Variant.GetWidth() >= Target.Width && Variant.GetHeight() >= Target.Height)
				return Variant;
		}
		return Asset.GetVariant(Asset.GetVariantCount() - 1);
	}

	namespace ImageScaling
	{
		// In extreme aspect ratios the product of the two axes fits in 64 bits
		// but multiplying it by an 8-bit channel needs another word.
		struct TWide
		{
			std::uint64_t Low{}, High{};

			void Add(std::uint64_t Value, std::uint64_t Weight)
			{
				std::uint64_t Carry;
				const auto Term = _umul128(Weight, Value, &Carry);
				Low += Term;
				High += Carry + (Low < Term);
			}

			std::byte Rounded(std::uint64_t Divisor)
			{
				Add(1, Divisor / 2);
				std::uint64_t Remainder;
				return static_cast<std::byte>(_udiv128(High, Low, Divisor, &Remainder));
			}
		};

		struct TSum
		{
			std::uint64_t Value{};

			void Add(std::uint64_t Channel, std::uint64_t Weight)
			{
				Value += Channel * Weight;
			}

			std::byte Rounded(std::uint64_t Divisor) const
			{
				return static_cast<std::byte>((Value + Divisor / 2) / Divisor);
			}
		};

		// Read source rows monotonically, retaining only the two horizontally
		// filtered rows that can straddle the next sample. Round only once.
		template<typename T, typename F>
		void Filter(const TAxis& X, const TAxis& Y, std::span<std::byte> Output, F& Read)
		{
			const auto Divisor = X.Denominator * Y.Denominator;
			const auto Stride = X.Ranges.size() * 4;
			std::vector<T> Sum(Stride);
			std::array<std::vector<std::uint64_t>, 2> Rows;
			int Last = -1;
			for (const auto& Range : Y.Ranges)
			{
				std::fill(Sum.begin(), Sum.end(), T{});
				for (auto V = Range.Begin; V != Range.End; ++V)
				{
					const auto [Index, Weight] = Y.Taps[V];
					auto& Row = Rows[Index % 2];
					if (Index > Last)
					{
						const auto Pixels = Read(Index);
						Row.resize(Stride);
						std::size_t To = 0;
						for (const auto& Columns : X.Ranges)
						{
							const auto First = X.Taps[Columns.Begin];
							const auto LastTap = X.Taps[Columns.End - 1];
							const auto Left = static_cast<std::size_t>(First.Index) * 4;
							const auto Right = static_cast<std::size_t>(LastTap.Index) * 4;
							// Only the two edge pixels can be partially covered. All
							// interior pixels have the same weight (the target width).
							std::uint64_t Interior[4]{};
							for (auto From = Left + 4; From < Right; From += 4)
								for (unsigned C = 0; C < 4; ++C)
									Interior[C] += std::to_integer<unsigned>(Pixels[From + C]);
							for (unsigned C = 0; C < 4; ++C)
							{
								Row[To + C] = std::to_integer<unsigned>(Pixels[Left + C]) * First.Weight + Interior[C] * X.Ranges.size();
								if (Columns.End - Columns.Begin > 1)
									Row[To + C] += std::to_integer<unsigned>(Pixels[Right + C]) * LastTap.Weight;
							}
							To += 4;
						}
						Last = Index;
					}
					for (std::size_t C = 0; C < Stride; ++C)
						Sum[C].Add(Weight, Row[C]);
				}
				for (std::size_t C = 0; C < Stride; C += 4)
				{
					Output[C + 3] = Sum[C + 3].Rounded(Divisor);
					for (unsigned K = 0; K < 3; ++K)
						Output[C + K] = Output[C + 3] == std::byte{} ? std::byte{} : Sum[C + K].Rounded(Divisor);
				}
				Output = Output.subspan(Stride);
			}
		}

		template<typename F>
		void ScaleRows(TPixelSize Source, TPixelSize Target, std::span<std::byte> Output, F&& Read)
		{
			if (Source == Target)
			{
				for (int Y = 0; Y < Source.Height; ++Y)
				{
					const auto Row = Read(Y);
					std::memcpy(Output.data(), Row.data(), Row.size());
					Output = Output.subspan(Row.size());
				}
				return;
			}
			const TAxis X(Source.Width, Target.Width), Y(Source.Height, Target.Height);
			if (X.Denominator * Y.Denominator <= UINT64_MAX / 256)
				Filter<TSum>(X, Y, Output, Read);
			else
				Filter<TWide>(X, Y, Output, Read);
		}
	}

	inline std::vector<std::byte> ScaleImagePixels(std::span<const std::byte> Pixels, TPixelSize Source, TPixelSize Target)
	{
		if (Source.Width < 1 || Source.Height < 1 || Target.Width < 1 || Target.Height < 1)
			throw TImageError(TImageErrorCode::LimitExceeded, "Image scaling requires positive dimensions.");
		const auto Stride = static_cast<std::size_t>(Source.Width) * 4;
		if (Pixels.size() != Stride * Source.Height)
			throw TImageError(TImageErrorCode::InvalidStructure, "Image scaling requires tight BGRA pixels.");
		std::vector<std::byte> Result(static_cast<std::size_t>(Target.Width) * Target.Height * 4);
		ImageScaling::ScaleRows(Source, Target, Result,
			[&](int Y)
			{
				return Pixels.subspan(Y * Stride, Stride);
			});
		return Result;
	}
} // namespace Dcl::Detail
