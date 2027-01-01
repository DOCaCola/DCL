#pragma once
#include <dcl/windows.hpp>
#include "test_support.hpp"
#include <typeinfo>

namespace DclTests
{
	class TNativeCallbackScope
	{
	public:
		explicit TNativeCallbackScope(std::string_view ExpectedFailure = {})
			: ExpectedFailure_(ExpectedFailure)
		{
		}

		~TNativeCallbackScope()
		{
			CheckCompletion("native callback scope completion");
			Exit();
		}

		TNativeCallbackScope(const TNativeCallbackScope&) = delete;
		TNativeCallbackScope& operator=(const TNativeCallbackScope&) = delete;

		void Enter(Dcl::TApplication& App)
		{
			App_ = &App;
			Next_ = Current_;
			Current_ = this;
		}

		void ExpectReported(std::exception_ptr Error) noexcept
		{
			ExpectedError_ = Error;
		}

		void Exit() noexcept
		{
			auto** Link = &Current_;
			while (*Link && *Link != this)
				Link = &(*Link)->Next_;
			if (*Link)
				*Link = Next_;
			App_ = nullptr;
		}

		void CheckCompletion(const char* Actor) noexcept
		{
			if (!Reported_ && App_ && App_->GetLastException() && !IsExpected(App_->GetLastException()))
			{
				Print(Actor, 0, App_->GetLastException());
				Reported_ = true;
				++Failures;
			}
		}

		static void Check(const char* Actor, UINT Message = 0)
		{
			for (auto* Scope = Current_; Scope; Scope = Scope->Next_)
				if (Scope->App_)
					if (auto Error = Scope->App_->GetLastException(); Error && !Scope->IsExpected(Error))
					{
						if (!Scope->Reported_)
						{
							Print(Actor, Message, Error);
							++Failures;
							for (auto* Same = Current_; Same; Same = Same->Next_)
								if (Same->App_ && Same->App_->GetLastException() == Error)
									Same->Reported_ = true;
						}
						throw TScenarioFailure{};
					}
		}

	private:
		bool IsExpected(std::exception_ptr Error) const noexcept
		{
			if (ExpectedError_ && Error == ExpectedError_)
				return true;
			if (ExpectedFailure_.empty())
				return false;
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::runtime_error& E)
			{
				return typeid(E) == typeid(std::runtime_error) && E.what() == ExpectedFailure_;
			}
			catch (...)
			{
				return false;
			}
		}

		static void Print(const char* Actor, UINT Message, std::exception_ptr Error) noexcept
		{
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::exception& E)
			{
				std::fprintf(stderr, "CALLBACK_FAILURE actor=%s message=%u type=%s what=%s\n", Actor, Message, typeid(E).name(), E.what());
			}
			catch (...)
			{
				std::fprintf(stderr, "CALLBACK_FAILURE actor=%s message=%u type=nonstandard\n", Actor, Message);
			}
		}

		Dcl::TApplication* App_ = nullptr;
		TNativeCallbackScope* Next_ = nullptr;
		std::string_view ExpectedFailure_;
		std::exception_ptr ExpectedError_;
		bool Reported_ = false;
		inline static thread_local TNativeCallbackScope* Current_ = nullptr;
	};

	class TNativeActorBoundary
	{
	public:
		explicit TNativeActorBoundary(const char* Actor)
			: Actor_(Actor)
			, Previous_(Current_)
		{
			TNativeCallbackScope::Check(Actor_);
			Current_ = Actor_;
		}

		~TNativeActorBoundary() noexcept(false)
		{
			Current_ = Previous_;
			if (!std::uncaught_exceptions())
				TNativeCallbackScope::Check(Actor_);
		}

		static const char* CurrentActor()
		{
			return Current_;
		}

	private:
		const char* Actor_;
		const char* Previous_;
		inline static thread_local const char* Current_ = "native message";
	};

	inline LRESULT NativeSendMessage(HWND Window, UINT Message, WPARAM W, LPARAM L)
	{
		TNativeCallbackScope::Check(TNativeActorBoundary::CurrentActor(), Message);
		const auto Result = ::SendMessageW(Window, Message, W, L);
		TNativeCallbackScope::Check(TNativeActorBoundary::CurrentActor(), Message);
		return Result;
	}
}
