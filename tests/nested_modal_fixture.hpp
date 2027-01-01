#pragma once
#include "test_support.hpp"
#include <cstdlib>

namespace DclTests
{
	class TModalInvalidationFailureBoundary
	{
	public:
		TModalInvalidationFailureBoundary()
			: Previous_(std::set_terminate(+[]() noexcept
				  {
					  if (const auto Error = std::current_exception())
						  ReportFailure("nested modal invalidation noexcept observer", Error);
					  else
						  std::fputs("FAIL nested modal invalidation: terminate without an exception\n", stderr);
					  std::fflush(nullptr);
					  std::_Exit(197);
				  }))
		{
		}

		~TModalInvalidationFailureBoundary()
		{
			std::set_terminate(Previous_);
		}

	private:
		std::terminate_handler Previous_;
	};
}
