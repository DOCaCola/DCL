#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TPumpFrame;

	struct TDeferredRetirementScope
	{
		TNativeSession& Session;
		DCL_API explicit TDeferredRetirementScope(TNativeSession&) noexcept;
		DCL_API ~TDeferredRetirementScope() noexcept;
		TDeferredRetirementScope(const TDeferredRetirementScope&) = delete;
	};

	struct TViewRetirement
	{
		TComponentRef<TWinControl> Control;
		HWND Window;
		std::uint64_t NativeGeneration;
		TDeferredFailureSource Source;
		bool Published, Command;
	};

	struct TDeferredAccess
	{
		DCL_API static TViewRetirement Capture(TWinControl&, TDeferredFailureSource);
		DCL_API static void Retire(const TViewRetirement&) noexcept;

		template<class F>
		static decltype(auto) ProjectCommandView(TWinControl& C, TDeferredFailureSource Source, F&& Project)
		{
			const auto View = Capture(C, Source);
			try
			{
				return std::forward<F>(Project)();
			}
			catch (...)
			{
				Retire(View);
				throw;
			}
		}

		DCL_API static void Retire(TWinControl&, TDeferredFailureSource) noexcept;
		DCL_API static bool PrepareRetry(TWinControl&);
		DCL_API static bool HasUnavailableView(TForm&, TDeferredFailureSource);
		DCL_API static void Recover(TNativeSession&, TPumpFrame&);
	};
}
