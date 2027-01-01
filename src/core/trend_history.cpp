#include <dcl/trend_history.hpp>
#include "trend_values.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace Dcl
{
	TTrendHistory::TTrendHistory(std::size_t SeriesCount, std::size_t Capacity)
		: SeriesCount_(SeriesCount)
	{
		if (SeriesCount < 1 || Capacity < 2)
			throw std::invalid_argument("Trend history requires at least one series and at least two sample slots.");
		if (Capacity > Samples_.max_size() / SeriesCount)
			throw std::length_error("Trend history is too large.");
		Samples_.resize(SeriesCount * Capacity);
	}

	TTrendHistory& TTrendHistory::operator=(const TTrendHistory& Other)
	{
		if (this != &Other)
		{
			Samples_ = Other.Samples_;
			SeriesCount_ = Other.SeriesCount_;
			Count_ = Other.Count_;
			Next_ = Other.Next_;
			Version_ = Other.Version_;
		}
		return *this;
	}

	void TTrendHistory::Push(std::span<const float> Values)
	{
		if (Values.size() != SeriesCount_)
			throw std::invalid_argument("Sample must contain one value per trend series.");
		std::ranges::copy(Values, Samples_.begin() + Next_ * SeriesCount_);
		Next_ = (Next_ + 1) % Capacity();
		Count_ = std::min(Count_ + 1, Capacity());
		++Version_;
	}

	float TTrendHistory::Sample(std::size_t Series, std::size_t Index) const
	{
		if (Series >= SeriesCount_ || Index >= Count_)
			throw std::out_of_range("Trend sample index is out of range.");
		const auto Slot = Count_ == Capacity() ? (Next_ + Index) % Capacity() : Index;
		return Samples_[Slot * SeriesCount_ + Series];
	}

	void Detail::ValidateTrendReferenceLine(const TOptionalTrendReferenceLine& Value)
	{
		if (!Value)
			return;
		if (!std::isfinite(Value->Percent))
			throw std::invalid_argument("Reference percent must be finite.");
		ValidateTrendColor(Value->LineColor);
		ValidateTrendColor(Value->LabelColor);
	}

	void Detail::ValidateTrendScale(const TTrendScale& S)
	{
		if (!std::isfinite(S.Minimum) || !std::isfinite(S.Maximum) || S.Minimum >= S.Maximum ||
			(S.Mode != TTrendScaleMode::Fixed && S.Mode != TTrendScaleMode::Automatic) ||
			(S.Mode == TTrendScaleMode::Automatic && (S.Maximum <= 0 || S.Maximum > 1e308)))
			throw std::invalid_argument("Enter finite, increasing scale limits and a positive automatic scale floor.");
	}

	void Detail::ValidateTrendSeries(const TTrendSeries& Series)
	{
		for (const auto& S : Series)
		{
			ValidateTrendColor(S.LineColor);
			ValidateTrendColor(S.FillColor);
			if (S.FillOpacity < 0 || S.FillOpacity > 100)
				throw std::invalid_argument("Fill opacity must be between 0 and 100 percent.");
			if (S.LineWidth < 1 || (S.LineStyle != TTrendLineStyle::Solid && S.LineStyle != TTrendLineStyle::Dashed))
				throw std::invalid_argument("A series requires a positive line width and a valid line style.");
		}
	}

	void Detail::ValidateTrendColor(const TColorValue& V)
	{
		if (const auto* Role = std::get_if<TSystemColor>(&V); Role && (*Role < TSystemColor::Window || *Role > TSystemColor::Light))
			throw std::invalid_argument("Unknown trend system color.");
		if (std::holds_alternative<TParentColor>(V))
			throw std::invalid_argument("Choose a system color or RGB color for the graph.");
	}

	double TrendScaleMaximum(const TTrendHistory& History, const TTrendStyle& Style)
	{
		Detail::ValidateTrendScale(Style.Scale);
		if (Style.VisibleSamples < 2)
			throw std::invalid_argument("A trend graph needs at least two visible sample slots.");
		double Peak = Style.Scale.Maximum;
		if (Style.Scale.Mode == TTrendScaleMode::Fixed)
			return Peak;
		const auto Count = std::min(History.Count(), static_cast<std::size_t>(Style.VisibleSamples));
		for (std::size_t I = History.Count() - Count; I < History.Count(); ++I)
		{
			for (std::size_t S = 0; S < std::min(History.SeriesCount(), Style.Series.size()); ++S)
			{
				const double Value = History.Sample(S, I);
				if (std::isfinite(Value))
					Peak = std::max(Peak, Value);
			}
		}
		const int Exponent = static_cast<int>(std::floor(std::log10(Peak)));
		// Start one decade earlier because log10 may round up near a power of ten.
		for (int E = Exponent - 1;; ++E)
		{
			for (double Factor : { 1., 2., 5. })
			{
				const double Step = E < -308 ? (Factor * std::pow(10., E + 308)) * 1e-308 : Factor * std::pow(10., E);
				if (Step >= Peak)
					return Step;
			}
		}
	}
}
