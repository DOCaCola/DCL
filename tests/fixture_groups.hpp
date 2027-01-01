#pragma once
#include <vector>

namespace DclTests
{
	class TFixtureGroups
	{
	public:
		static void Register(void (*Release)())
		{
			Releases().push_back(Release);
		}

		static void ReleaseAll()
		{
			for (const auto Release : Releases())
				Release();
		}

	private:
		static std::vector<void (*)()>& Releases()
		{
			static std::vector<void (*)()> Value;
			return Value;
		}
	};

	class TFixtureRunScope
	{
	public:
		~TFixtureRunScope() noexcept
		{
			try
			{
				TFixtureGroups::ReleaseAll();
			}
			catch (...)
			{
				std::terminate();
			}
		}
	};
}
