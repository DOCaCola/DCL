#pragma once

#include <cstdio>
#include <exception>
#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>

namespace DclTests
{

	extern unsigned Checks;
	extern unsigned Failures;

	class TScenarioFailure : public std::exception
	{
	};

	void Check(bool Result, const char* Expression, int Line) noexcept;
	void ReportFailure(const char* Boundary, std::exception_ptr Error) noexcept;

	template<class T, class Component>
	T& RequireComponent(Component& Parent, std::string_view Name)
	{
		auto* Found = Parent.FindComponent(Name);
		if (!Found)
			throw std::logic_error("Missing test component: " + std::string(Name));
		auto* Typed = dynamic_cast<T*>(Found);
		if (!Typed)
			throw std::logic_error("Test component has a different type: " + std::string(Name));
		return *Typed;
	}

	template<class E, class F>
	bool Throws(F&& Function)
	{
		try
		{
			Function();
		}
		catch (const E&)
		{
			return true;
		}
		catch (...)
		{
			return false;
		}
		return false;
	}

	template<class F>
	void Run(const char* Name, F&& Function)
	{
		std::printf("RUN: %s\n", Name);
		std::fflush(stdout);
		const auto Before = Failures;
		try
		{
			Function();
		}
		catch (const TScenarioFailure&)
		{
			throw;
		}
		catch (...)
		{
			++Failures;
			ReportFailure(Name, std::current_exception());
		}
		if (Before != Failures)
		{
			throw TScenarioFailure{};
		}
	}

} // namespace DclTests

#define CHECK(Expression) ::DclTests::Check(static_cast<bool>(Expression), #Expression, __LINE__)
