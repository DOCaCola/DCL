#pragma once

#include "../src/platform/windows/accessibility_native.hpp"
#include "../src/core/accessibility_access.hpp"
#include <string_view>

namespace DclTests
{
	struct TAccessibilityFailureObservation
	{
		enum class TOrigin
		{
			Other,
			Setup,
			Collection,
			Comparison,
			Notification,
			Unknown
		};
		const char* Origin = "other";
		const void* BaselineBefore = nullptr;
		const void* BaselineAfter = nullptr;
		unsigned Failures = 0;
		HWND Window = nullptr;
		LRESULT Result = 0;
		const void* InitialBaseline = nullptr;
		const void* ComparisonBefore = nullptr;
		const void* ComparisonAfter = nullptr;
		unsigned Initializations = 0, Comparisons = 0, Raises = 0;
		const void* BindingAtFailure = nullptr;
		unsigned InitializationsAfterFailure = 0, ReturnsAfterFailure = 0, RaisesAfterFailure = 0;

		TOrigin Kind() const noexcept
		{
			const std::string_view Value(Origin);
			if (Value == "other")
				return TOrigin::Other;
			if (Value == "setup-failure")
				return TOrigin::Setup;
			if (Value == "publication-failure")
				return TOrigin::Collection;
			if (Value == "comparison-failure")
				return TOrigin::Comparison;
			if (Value == "notification-failure")
				return TOrigin::Notification;
			return TOrigin::Unknown;
		}

		void Clear() noexcept
		{
			Origin = "other";
			BaselineBefore = BaselineAfter = nullptr;
			Failures = 0;
			Window = nullptr;
			Result = 0;
			InitialBaseline = ComparisonBefore = ComparisonAfter = nullptr;
			Initializations = Comparisons = Raises = 0;
			BindingAtFailure = nullptr;
			InitializationsAfterFailure = ReturnsAfterFailure = RaisesAfterFailure = 0;
		}

		TAccessibilityFailureObservation() noexcept
		{
			Current = this;
			Previous = Dcl::Detail::TNativeAccessibilityTestAccess::Observe(Observe);
		}

		~TAccessibilityFailureObservation()
		{
			Dcl::Detail::TNativeAccessibilityTestAccess::Observe(Previous);
			Current = nullptr;
		}

		TAccessibilityFailureObservation(const TAccessibilityFailureObservation&) = delete;
		TAccessibilityFailureObservation& operator=(const TAccessibilityFailureObservation&) = delete;

	private:
		inline static TAccessibilityFailureObservation* Current = nullptr;
		Dcl::Detail::TNativeAccessibilityTestAccess::TObserver Previous = nullptr;

		static void Observe(const Dcl::Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
		{
			auto& S = *Current;
			const std::string_view Event(O.Event);
			if (Event == "setup-failure" || Event == "comparison-failure" || Event == "notification-failure" || Event == "disconnect-failure" ||
				(Event == "publication-failure" && !S.Failures))
			{
				++S.Failures;
				S.Origin = O.Event;
				S.BaselineBefore = O.BaselineBefore;
				S.BaselineAfter = O.BaselineAfter;
				S.Window = O.Window;
				S.Result = O.Result;
				S.BindingAtFailure = O.Canonical;
				S.InitializationsAfterFailure = S.ReturnsAfterFailure = S.RaisesAfterFailure = 0;
			}
			if (!S.Window || S.Window == O.Window)
			{
				if (Event == "initial-baseline")
				{
					++S.Initializations;
					S.InitialBaseline = O.BaselineAfter;
					if (S.Failures)
						++S.InitializationsAfterFailure;
				}
				if ((Event == "return" || Event == "client-return") && S.Failures)
					++S.ReturnsAfterFailure;
				if (Event == "comparison-begin")
				{
					++S.Comparisons;
					S.ComparisonBefore = O.BaselineBefore;
				}
				if (Event == "snapshot-complete")
					S.ComparisonAfter = O.BaselineAfter;
				if (Event == "property-raise" || Event == "structure-raise" || Event == "automation-raise")
				{
					++S.Raises;
					if (S.Failures)
						++S.RaisesAfterFailure;
				}
			}
			if (S.Previous)
				S.Previous(O);
		}
	};
}
