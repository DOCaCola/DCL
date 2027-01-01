#include "test_support.hpp"
#include "desktop_policy.hpp"
#include "scoped_keyboard_state.hpp"
#include <dcl/windows.hpp>
#include "../src/platform/windows/callback_failure.hpp"
#include <typeinfo>
#include <system_error>

namespace DclTests
{
	unsigned Checks = 0;
	unsigned Failures = 0;

	namespace
	{
		void ReportCause(const char* Boundary, std::exception_ptr Error, unsigned Depth) noexcept
		{
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const Dcl::Detail::TFrameworkCallbackFailure& Failure)
			{
				std::fprintf(stderr, "EXCEPTION_CAUSE boundary=%s depth=%u type=%s\n", Boundary, Depth, typeid(Failure).name());
				ReportCause(Boundary, Failure.Error, Depth + 1);
			}
			catch (const std::exception& Failure)
			{
				std::fprintf(
					stderr, "EXCEPTION_CAUSE boundary=%s depth=%u type=%s what=%s\n", Boundary, Depth, typeid(Failure).name(), Failure.what());
				if (const auto* System = dynamic_cast<const std::system_error*>(&Failure))
					std::fprintf(stderr, "EXCEPTION_CODE boundary=%s depth=%u decimal=%d hex=%08lx category=%s%c", Boundary, Depth,
						System->code().value(), static_cast<unsigned long>(System->code().value()), System->code().category().name(), 10);
				if (const auto* Nested = dynamic_cast<const std::nested_exception*>(&Failure))
					if (const auto Cause = Nested->nested_ptr())
						ReportCause(Boundary, Cause, Depth + 1);
			}
			catch (...)
			{
				std::fprintf(stderr, "EXCEPTION_CAUSE boundary=%s depth=%u nonstandard=1\n", Boundary, Depth);
			}
		}
	}

	void ReportFailure(const char* Boundary, std::exception_ptr Error) noexcept
	{
		std::fprintf(stderr, "FAIL %s: unexpected exception\n", Boundary);
		ReportCause(Boundary, std::move(Error), 0);
	}

	void Check(bool Result, const char* Expression, int Line) noexcept
	{
		++Checks;
		if (!Result)
		{
			++Failures;
			std::fprintf(stderr, "FAIL line %d: %s\n", Line, Expression);
		}
	}
} // namespace DclTests
