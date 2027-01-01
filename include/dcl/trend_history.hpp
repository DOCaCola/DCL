#pragma once
#include <dcl/api.hpp>
#include <dcl/color.hpp>
#include <dcl/font.hpp>
#include <optional>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Dcl
{
	class TTrendHistory
	{
	public:
		DCL_API explicit TTrendHistory(std::size_t SeriesCount, std::size_t Capacity = 60);
		TTrendHistory(const TTrendHistory&) = default;
		DCL_API TTrendHistory& operator=(const TTrendHistory&);
		DCL_API void Push(std::span<const float> Values);
		DCL_API float Sample(std::size_t Series, std::size_t Index) const;

		std::size_t Count() const noexcept
		{
			return Count_;
		}

		std::size_t Capacity() const noexcept
		{
			return Samples_.size() / SeriesCount_;
		}

		std::size_t SeriesCount() const noexcept
		{
			return SeriesCount_;
		}

		std::uint64_t Version() const noexcept
		{
			return Version_;
		}

	private:
		std::size_t SeriesCount_, Count_ = 0, Next_ = 0;
		std::uint64_t Version_ = 0;
		std::vector<float> Samples_;
	};
	enum class TTrendLineStyle
	{
		Solid,
		Dashed
	};

	struct TTrendSeriesStyle
	{
		TColorValue LineColor = TSystemColor::WindowText, FillColor = TSystemColor::Light;
		bool Filled = false;
		TTrendLineStyle LineStyle = TTrendLineStyle::Solid;
		int LineWidth = 1;
		int FillOpacity = 100;
		bool operator==(const TTrendSeriesStyle&) const = default;
	};

	using TTrendSeries = std::vector<TTrendSeriesStyle>;
	enum class TTrendScaleMode
	{
		Fixed,
		Automatic
	};

	struct TTrendScale
	{
		TTrendScaleMode Mode = TTrendScaleMode::Fixed;
		double Minimum = 0, Maximum = 100;
		bool operator==(const TTrendScale&) const = default;
	};

	struct TTrendReferenceLine
	{
		double Percent = 50;
		TColorValue LineColor = TSystemColor::GrayText;
		std::wstring Label;
		TColorValue LabelColor = TSystemColor::WindowText;
		bool operator==(const TTrendReferenceLine&) const = default;
	};

	using TOptionalTrendReferenceLine = std::optional<TTrendReferenceLine>;
	// Aliased draws one-pixel stair steps. Antialiased weights the pixels along lines and fill edges by their coverage.
	enum class TTrendRendering
	{
		Aliased,
		Antialiased
	};

	struct TTrendStyle
	{
		TTrendSeries Series{ TTrendSeriesStyle{} };
		TTrendScale Scale;
		int GridRows = 4, GridSpacingSamples = 10;
		bool ScrollGrid = true;
		TColorValue BackgroundColor = TSystemColor::Window, GridColor = TSystemColor::Light, FrameColor = TSystemColor::GrayText;
		bool ShowFrame = true;
		int VisibleSamples = 60;
		TTrendRendering Rendering = TTrendRendering::Antialiased;
		TOptionalTrendReferenceLine ReferenceLine;
		TFontValue Font = TSystemMessageFont{};
		bool operator==(const TTrendStyle&) const = default;
	};

	DCL_API double TrendScaleMaximum(const TTrendHistory& History, const TTrendStyle& Style);
}
