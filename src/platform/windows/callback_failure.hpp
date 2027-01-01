#pragma once
#include <dcl/api.hpp>
#include <exception>
#include <dcl/windows_deferred_failure.hpp>
#include <functional>
#include <type_traits>
#include <utility>

namespace Dcl::Detail
{
	enum class TProjectionContext
	{
		Throwing,
		Reporting
	};

	// Retain application origin independently of the framework projection's error route.
	class TApplicationFailureScope
	{
	public:
		explicit TApplicationFailureScope(bool Barrier = false) noexcept
			: Previous_(Current())
			, Barrier_(Barrier)
		{
			Current() = this;
		}

		TApplicationFailureScope(void* Observer, void (*Before)(void*) noexcept, void (*After)(void*) noexcept) noexcept
			: Previous_(Current())
			, Barrier_(false)
			, Observer_(Observer)
			, Before_(Before)
			, After_(After)
		{
			Current() = this;
		}

		~TApplicationFailureScope() noexcept
		{
			Current() = Previous_;
		}

		TApplicationFailureScope(const TApplicationFailureScope&) = delete;

		static std::exception_ptr CurrentError() noexcept
		{
			for (auto* Frame = Current(); Frame && !Frame->Barrier_; Frame = Frame->Previous_)
				if (Frame->Error_)
					return Frame->Error_;
			return {};
		}

		class TObservation
		{
		public:
			TObservation() noexcept
			{
				for (auto* F = Current(); F && !F->Barrier_; F = F->Previous_)
					if (F->Before_)
					{
						Frame_ = F;
						F->Before_(F->Observer_);
						break;
					}
			}

			~TObservation() noexcept
			{
				if (Frame_)
					Frame_->After_(Frame_->Observer_);
			}

		private:
			TApplicationFailureScope* Frame_ = nullptr;
		};

		static void Capture(std::exception_ptr Error) noexcept
		{
			for (auto* Frame = Current(); Frame && !Frame->Barrier_; Frame = Frame->Previous_)
				if (!Frame->Error_)
					Frame->Error_ = Error;
		}

	private:
		DCL_API static TApplicationFailureScope*& Current() noexcept;
		TApplicationFailureScope* Previous_;
		bool Barrier_;
		std::exception_ptr Error_;
		void* Observer_ = nullptr;
		void (*Before_)(void*) noexcept = nullptr;
		void (*After_)(void*) noexcept = nullptr;
	};

	struct TFrameworkCallbackFailure
	{
		std::exception_ptr Error;
	};

	template<class F>
	decltype(auto) FrameworkCallback(F&& Call)
	{
		try
		{
			return std::forward<F>(Call)();
		}
		catch (...)
		{
			throw TFrameworkCallbackFailure{ std::current_exception() };
		}
	}

	template<class F>
	decltype(auto) ApplicationCallbackBody(F&& Call)
	{
		try
		{
			return std::forward<F>(Call)();
		}
		catch (const TFrameworkCallbackFailure& Failure)
		{
			std::rethrow_exception(Failure.Error);
		}
		catch (...)
		{
			TApplicationFailureScope::Capture(std::current_exception());
			throw;
		}
	}

	template<class F>
	decltype(auto) ApplicationCallback(F&& Call)
	{
		TApplicationFailureScope::TObservation Observation;
		return ApplicationCallbackBody(std::forward<F>(Call));
	}

	// Native input implementations can change focus and editor state as default handling does.
	// Their application events retain the ordinary callback observation boundary.
	template<class F>
	decltype(auto) NativeInputCallback(F&& Call)
	{
		return ApplicationCallbackBody(std::forward<F>(Call));
	}

	class TProjectionFailureScope
	{
	public:
		explicit TProjectionFailureScope(TDeferredFailureSource Source, bool Barrier = false) noexcept
			: Previous_(Current())
			, Source_(Source)
			, Barrier_(Barrier)
			, Applications_(Barrier)
		{
			Current() = this;
		}

		~TProjectionFailureScope() noexcept
		{
			Current() = Previous_;
		}

		TProjectionFailureScope(const TProjectionFailureScope&) = delete;

		static TDeferredFailureSource CurrentSource(TDeferredFailureSource Source) noexcept
		{
			if (!Current() || Current()->Barrier_)
				return Source;
			if (Current()->Cause_)
				return *Current()->Cause_;
			return Source == TDeferredFailureSource::CommandViews ? Current()->Source_ : Source;
		}

		static bool WasReported() noexcept
		{
			return Current() && !Current()->Barrier_ && Current()->Reported_;
		}

		static void Reported() noexcept
		{
			for (auto* Frame = Current(); Frame && !Frame->Barrier_; Frame = Frame->Previous_)
				Frame->Reported_ = true;
		}

		static void Capture(TDeferredFailureSource Source) noexcept
		{
			for (auto* Frame = Current(); Frame && !Frame->Barrier_; Frame = Frame->Previous_)
				if (!Frame->Cause_)
					Frame->Cause_ = Source;
		}

	private:
		DCL_API static TProjectionFailureScope*& Current() noexcept;
		TProjectionFailureScope* Previous_;
		TDeferredFailureSource Source_;
		bool Barrier_;
		std::optional<TDeferredFailureSource> Cause_;
		TApplicationFailureScope Applications_;
		bool Reported_ = false;
	};

	template<class F>
	decltype(auto) ProjectionSource(TDeferredFailureSource Source, F&& Call)
	{
		try
		{
			return std::forward<F>(Call)();
		}
		catch (...)
		{
			TProjectionFailureScope::Capture(Source);
			throw;
		}
	}

	// A caller owns synchronous callbacks; a nested message loop starts a new boundary.
	class TCallbackFailureScope
	{
	public:
		explicit TCallbackFailureScope(TProjectionContext Context) noexcept
			: Previous_(Current())
			, Context_(Context)
		{
			Current() = this;
		}

		~TCallbackFailureScope() noexcept
		{
			Current() = Previous_;
		}

		TCallbackFailureScope(const TCallbackFailureScope&) = delete;

		static bool HasCaller() noexcept
		{
			return Current() && !Current()->Barrier_;
		}

		static bool Capture(std::exception_ptr Error) noexcept
		{
			if (!Current() || Current()->Barrier_)
				return false;
			if (!Current()->Error_)
				Current()->Error_ = std::move(Error);
			return true;
		}

		static bool CaptureCaller(std::exception_ptr Error) noexcept
		{
			for (auto* Frame = Current(); Frame && !Frame->Barrier_; Frame = Frame->Previous_)
				if (Frame->Context_ == TProjectionContext::Throwing)
				{
					if (!Frame->Error_)
						Frame->Error_ = std::move(Error);
					return true;
				}
			return false;
		}

		static void Check()
		{
			if (Current() && !Current()->Barrier_ && Current()->Error_)
				std::rethrow_exception(std::exchange(Current()->Error_, {}));
		}

	protected:
		TCallbackFailureScope() noexcept
			: Previous_(Current())
			, Context_(TProjectionContext::Reporting)
			, Barrier_(true)
		{
			Current() = this;
		}

	private:
		DCL_API static TCallbackFailureScope*& Current() noexcept;
		TCallbackFailureScope* Previous_;
		TProjectionContext Context_;
		bool Barrier_ = false;
		std::exception_ptr Error_;
	};

	class TCallbackLoopBarrier final : public TCallbackFailureScope
	{
	public:
		TCallbackLoopBarrier() noexcept = default;

	private:
		TApplicationFailureScope ApplicationBarrier_{ true };
		TProjectionFailureScope ProjectionBarrier_{ TDeferredFailureSource::CommandViews, true };
	};

	template<class F>
	decltype(auto) CallbackNative(F&& Call)
	{
		if constexpr (std::is_void_v<std::invoke_result_t<F>>)
		{
			std::forward<F>(Call)();
			TCallbackFailureScope::Check();
		}
		else
		{
			auto Result = std::forward<F>(Call)();
			TCallbackFailureScope::Check();
			return Result;
		}
	}

	inline LRESULT CallbackSendMessage(HWND W, UINT M, WPARAM A = 0, LPARAM B = 0)
	{
		return CallbackNative(
			[&]
			{
				return SendMessageW(W, M, A, B);
			});
	}
}
