#pragma once
#include <dcl/trend_history.hpp>

namespace Dcl::Detail
{
	void ValidateTrendSeries(const TTrendSeries&);
	void ValidateTrendReferenceLine(const TOptionalTrendReferenceLine&);
	void ValidateTrendScale(const TTrendScale&);
	void ValidateTrendColor(const TColorValue&);
}
