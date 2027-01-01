#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <stdexcept>

namespace Dcl
{
	enum class TWindowHostingErrorCode
	{
		DpiAwareness
	};

	class TWindowHostingError final : public std::runtime_error
	{
	public:
		DCL_API explicit TWindowHostingError(DPI_AWARENESS_CONTEXT ActualContext);

		TWindowHostingErrorCode GetCode() const noexcept
		{
			return TWindowHostingErrorCode::DpiAwareness;
		}

		DPI_AWARENESS_CONTEXT GetActualContext() const noexcept
		{
			return ActualContext_;
		}

	private:
		DPI_AWARENESS_CONTEXT ActualContext_;
	};
} // namespace Dcl
