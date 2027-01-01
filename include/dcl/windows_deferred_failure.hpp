#pragma once
#include <dcl/api.hpp>
#include <dcl/events.hpp>
#include <exception>
#include <optional>

namespace Dcl
{
	enum class TDeferredFailureSource
	{
		CommandViews,
		Accelerators,
		Menus,
		ToolBars,
		Buttons,
		ControlViews,
		Status,
		Adornments,
		Layout,
		EditorPreview,
		Continuations
	};

	struct TDeferredFailure
	{
		std::exception_ptr Exception;
		TDeferredFailureSource Source;
	};

	namespace Detail
	{
		struct TNativeSession;

		struct TDeferredFailureBinding
		{
			const TComponentRef<TComponent> Receiver;
			const std::function<void(std::exception_ptr, TDeferredFailureSource)> Callback;
		};

		template<class F>
		struct TExactDeferredFailureMethod : std::false_type
		{
		};

		template<class R>
		struct TExactDeferredFailureMethod<void (R::*)(std::exception_ptr, TDeferredFailureSource)> : std::true_type
		{
		};

		template<class R>
		struct TExactDeferredFailureMethod<void (R::*)(std::exception_ptr, TDeferredFailureSource) const> : std::true_type
		{
		};

		template<class R>
		struct TExactDeferredFailureMethod<void (R::*)(std::exception_ptr, TDeferredFailureSource) noexcept> : std::true_type
		{
		};

		template<class R>
		struct TExactDeferredFailureMethod<void (R::*)(std::exception_ptr, TDeferredFailureSource) const noexcept> : std::true_type
		{
		};

		template<class F>
		constexpr bool IsDeferredFailureCallable()
		{
			if constexpr (std::same_as<F, void (*)(std::exception_ptr, TDeferredFailureSource)> ||
				std::same_as<F, void (*)(std::exception_ptr, TDeferredFailureSource) noexcept>)
				return true;
			else if constexpr (requires { &F::operator(); })
				return TExactDeferredFailureMethod<decltype(&F::operator())>::value;
			else
				return false;
		}
	}

	class TDeferredFailureEvent
	{
	public:
		TDeferredFailureEvent(const TDeferredFailureEvent&) = delete;
		TDeferredFailureEvent& operator=(const TDeferredFailureEvent&) = delete;
		TDeferredFailureEvent(TDeferredFailureEvent&&) = delete;
		TDeferredFailureEvent& operator=(TDeferredFailureEvent&&) = delete;

		template<auto Method, class R>
			requires std::derived_from<R, TComponent> && Detail::TExactDeferredFailureMethod<decltype(Method)>::value &&
			std::is_invocable_v<decltype(Method), R&, std::exception_ptr, TDeferredFailureSource> && (Method != nullptr)
		void Bind(R& Receiver)
		{
			TDispatchScope Scope(Context_);
			const auto Target = PrepareReceiver(Receiver);
			auto Binding = std::make_shared<const Detail::TDeferredFailureBinding>(Target,
				[Address = std::addressof(Receiver)](std::exception_ptr Error, TDeferredFailureSource Source)
				{
					std::invoke(Method, *Address, std::move(Error), Source);
				});
			CommitBinding(std::move(Binding));
		}

		template<class R, class F>
			requires std::derived_from<R, TComponent> && (Detail::IsDeferredFailureCallable<std::remove_cvref_t<F>>()) &&
			std::copy_constructible<std::remove_cvref_t<F>>
		void BindRuntime(R& Receiver, F&& Callback)
		{
			TDispatchScope Scope(Context_);
			const auto Target = PrepareReceiver(Receiver);
			auto Binding = std::make_shared<const Detail::TDeferredFailureBinding>(
				Target, std::function<void(std::exception_ptr, TDeferredFailureSource)>(std::forward<F>(Callback)));
			CommitBinding(std::move(Binding));
		}

		DCL_API void Clear();
		DCL_API TEventBindingKind GetBindingKind() const;
		DCL_API TComponentRef<TComponent> GetReceiver() const;

	private:
		friend struct Detail::TNativeSession;

		explicit TDeferredFailureEvent(TUiContext& Context)
			: Context_(Context)
		{
		}

		DCL_API TComponentRef<TComponent> PrepareReceiver(TComponent&) const;
		DCL_API void CommitBinding(std::shared_ptr<const Detail::TDeferredFailureBinding>);
		DCL_API std::shared_ptr<const Detail::TDeferredFailureBinding> Acquire() const;
		TUiContext& Context_;
		std::shared_ptr<const Detail::TDeferredFailureBinding> Binding_;
	};
}
