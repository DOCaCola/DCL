#pragma once
#include <windows.h>

namespace DclTests
{
	struct TDesktopBoundaryState
	{
		HWND Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
	};

	inline bool RunnerDesktopPreserved(const TDesktopBoundaryState& Before, const TDesktopBoundaryState& After) noexcept
	{
		return Before.Focus == After.Focus && Before.Active == After.Active && Before.Capture == After.Capture;
	}

	class TDesktopBoundary
	{
	public:
		explicit TDesktopBoundary(const char*, int = -1) noexcept
		{
		}

		TDesktopBoundaryState Observe() const noexcept
		{
			return {};
		}

		bool UnchangedFocus() const noexcept
		{
			const auto After = Observe();
			return Before_.Focus == After.Focus;
		}

		bool Unchanged() const noexcept
		{
			const auto After = Observe();
			return Before_.Focus == After.Focus && Before_.Active == After.Active && Before_.Capture == After.Capture;
		}

	private:
		TDesktopBoundaryState Before_;
	};
}
