#pragma once
#include <dcl/api.hpp>
#include <dcl/component.hpp>
#include <cstddef>
#include <exception>
#include <functional>
#include <new>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <span>
#include <memory>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Dcl
{
	enum class TEventBindingKind
	{
		Empty,
		Runtime,
		Named
	};

	struct TEventCppParameter
	{
		std::string Type, Header;
		bool operator==(const TEventCppParameter&) const = default;
	};

	// Specialize for public argument types used by generated form handlers.
	template<class T>
	struct TEventCppType
	{
	};

#define DCL_EVENT_CPP_TYPE(T)                                                                                                                        \
	template<>                                                                                                                                       \
	struct TEventCppType<T>                                                                                                                          \
	{                                                                                                                                                \
		static constexpr std::string_view Name = #T, Header = "";                                                                                    \
	};
	DCL_EVENT_CPP_TYPE(bool)
	DCL_EVENT_CPP_TYPE(char)
	DCL_EVENT_CPP_TYPE(wchar_t)
	DCL_EVENT_CPP_TYPE(char16_t)
	DCL_EVENT_CPP_TYPE(char32_t)
	DCL_EVENT_CPP_TYPE(signed char)
	DCL_EVENT_CPP_TYPE(unsigned char)
	DCL_EVENT_CPP_TYPE(short)
	DCL_EVENT_CPP_TYPE(unsigned short)
	DCL_EVENT_CPP_TYPE(int)
	DCL_EVENT_CPP_TYPE(unsigned int)
	DCL_EVENT_CPP_TYPE(long)
	DCL_EVENT_CPP_TYPE(unsigned long)
	DCL_EVENT_CPP_TYPE(long long)
	DCL_EVENT_CPP_TYPE(unsigned long long)
	DCL_EVENT_CPP_TYPE(float)
	DCL_EVENT_CPP_TYPE(double)
	DCL_EVENT_CPP_TYPE(long double)
#undef DCL_EVENT_CPP_TYPE
	template<class... Args>
	class TEventImpl;

	namespace Detail
	{
		struct TEventParameter
		{
			std::string_view Name, Header;
			bool Constant, Reference;
		};
	}

	class TEventSignature
	{
	public:
		DCL_API std::string_view GetIdentity() const noexcept;
		DCL_API std::span<const TEventCppParameter> GetParameters() const noexcept;
		DCL_API bool operator==(const TEventSignature&) const noexcept;

	private:
		template<class...>
		friend class TEventImpl;
		DCL_API TEventSignature(std::string_view Identity, std::initializer_list<Detail::TEventParameter> Parameters);
		struct TStorage;
		std::shared_ptr<const TStorage> Storage_;
	};

	namespace Detail
	{
		struct TEventBindingAccess;
	}

	template<>
	struct TEventCppType<std::wstring>
	{
		static constexpr std::string_view Name = "std::wstring", Header = "string";
	};

	template<>
	struct TEventCppType<std::exception_ptr>
	{
		static constexpr std::string_view Name = "std::exception_ptr", Header = "exception";
	};

	namespace Detail
	{
		template<class T>
		using TEventArgument = std::conditional_t<std::is_reference_v<T>, T, std::remove_cv_t<T>>;
	}
	template<class... Args>
	using TEvent = TEventImpl<Detail::TEventArgument<Args>...>;

	namespace Detail
	{
		template<class T>
		constexpr bool EventArgumentAllowed = !std::is_rvalue_reference_v<T> && !std::is_volatile_v<std::remove_reference_t<T>> &&
			(std::is_lvalue_reference_v<T> || std::is_trivially_copyable_v<T>);

		template<class>
		struct TEventSignatureTag
		{
		};

		template<class A>
		constexpr TEventParameter EventCppParameter()
		{
			using T = std::remove_cvref_t<A>;
			if constexpr (requires {
							  TEventCppType<T>::Name;
							  TEventCppType<T>::Header;
						  })
			{
				return { TEventCppType<T>::Name, TEventCppType<T>::Header, std::is_const_v<std::remove_reference_t<A>>,
					std::is_lvalue_reference_v<A> };
			}
			else
				return {};
		}

		template<class>
		struct TEventMethod
		{
			static constexpr bool Valid = false;
		};

		template<class C, class... A>
		struct TEventMethod<void (C::*)(TComponent&, A...)>
		{
			static constexpr bool Valid = (EventArgumentAllowed<A> && ...);
			using Event = TEvent<TEventArgument<A>...>;
			using Owner = C;
		};

		template<class C, class... A>
		struct TEventMethod<void (C::*)(TComponent&, A...) const> : TEventMethod<void (C::*)(TComponent&, A...)>
		{
		};

		template<class C, class... A>
		struct TEventMethod<void (C::*)(TComponent&, A...) noexcept> : TEventMethod<void (C::*)(TComponent&, A...)>
		{
		};

		template<class C, class... A>
		struct TEventMethod<void (C::*)(TComponent&, A...) const noexcept> : TEventMethod<void (C::*)(TComponent&, A...)>
		{
		};

		template<class F, class... A>
		constexpr bool IsEventCallable()
		{
			using Fn = std::remove_cvref_t<F>;
			if constexpr (std::same_as<Fn, void (*)(TComponent&, A...)> || std::same_as<Fn, void (*)(TComponent&, A...) noexcept>)
				return true;
			else if constexpr (requires { &Fn::operator(); })
			{
				using M = TEventMethod<decltype(&Fn::operator())>;
				if constexpr (M::Valid)
					return std::same_as<typename M::Event, TEvent<A...>>;
			}
			return false;
		}

		// One binding per installed handler. Dispatch shares it with any nested invocation.
		struct TEventBinding
		{
			using TInvoke = void (*)(void*, TComponent&, void*);
			using TCapture = void (*)(TEventBinding&, void*);
			const TComponentRef<TComponent> Receiver;
			const TEventSignature Signature;
			const TEventBindingKind Kind;
			const std::string Symbol;

			TEventBinding(TComponentRef<TComponent>, TEventSignature, TInvoke, void*, TEventBindingKind, std::string_view);
			TEventBinding(const TEventBinding&) = delete;
			TEventBinding& operator=(const TEventBinding&) = delete;
			~TEventBinding();

			void Invoke(TComponent& Sender, void* Frame) const
			{
				Code_(Data_, Sender, Frame);
			}

		private:
			template<class...>
			friend class Dcl::TEventImpl;

			// Members borrow the receiver's address. A runtime callable lives in the binding
			// or in typed storage if its size or alignment exceeds the inline slot.
			const TInvoke Code_;
			void* Data_;
			void (*Destroy_)(void*) noexcept = nullptr;
			alignas(void*) std::byte Storage_[24];

			template<class F>
			void Capture(F&& Source)
			{
				using Fn = std::remove_cvref_t<F>;
				if constexpr (sizeof(Fn) <= sizeof(Storage_) && alignof(Fn) <= alignof(void*))
				{
					Data_ = ::new (static_cast<void*>(Storage_)) Fn(std::forward<F>(Source));
					if constexpr (!std::is_trivially_destructible_v<Fn>)
					{
						Destroy_ = [](void* P) noexcept
						{
							std::destroy_at(static_cast<Fn*>(P));
						};
					}
				}
				else
				{
					auto Free = [](Fn* P) noexcept
					{
						std::allocator<Fn>{}.deallocate(P, 1);
					};
					std::unique_ptr<Fn, decltype(Free)> Memory(std::allocator<Fn>{}.allocate(1), Free);
					std::construct_at(Memory.get(), std::forward<F>(Source));
					Data_ = Memory.release();
					Destroy_ = [](void* P) noexcept
					{
						auto* Value = static_cast<Fn*>(P);
						std::destroy_at(Value);
						std::allocator<Fn>{}.deallocate(Value, 1);
					};
				}
			}
		};
	}
	template<class R, auto Method, class... A>
	concept TEventMember = std::derived_from<R, TComponent> && Detail::TEventMethod<decltype(Method)>::Valid &&
		std::same_as<typename Detail::TEventMethod<decltype(Method)>::Event, TEvent<Detail::TEventArgument<A>...>> &&
		std::is_invocable_v<decltype(Method), R&, TComponent&, A...> && (Method != nullptr);
	template<class T>
	class THandlerTable;

	class TEventBase
	{
	public:
		using TSourceValidator = void (*)(const TComponent&);
		DCL_API ~TEventBase();
		TEventBase(const TEventBase&) = delete;
		TEventBase& operator=(const TEventBase&) = delete;
		TEventBase(TEventBase&&) = delete;
		TEventBase& operator=(TEventBase&&) = delete;

		template<class R>
			requires std::derived_from<R, TComponent>
		void BindNamed(const THandlerTable<R>& Table, std::string_view Symbol)
		{
			BindSymbol(Table.Bindings_, Symbol);
		}

		template<class... A>
		TEvent<A...>& As()
		{
			if (!(GetSignature() == TEvent<A...>::Signature()))
				throw std::invalid_argument("Incompatible typed event access.");
			return static_cast<TEvent<A...>&>(*this);
		}

		DCL_API void Clear();
		DCL_API const TEventSignature& GetSignature() const noexcept;
		DCL_API TEventBindingKind GetBindingKind() const;
		DCL_API std::string_view GetSymbol() const;
		DCL_API TComponentRef<TComponent> GetReceiver() const;

	protected:
		DCL_API TEventBase(TComponent&, TEventSignature, TSourceValidator);
		DCL_API TUiContext& Context() const noexcept;
		DCL_API TComponentRef<TComponent> SourceReference() const;
		DCL_API TComponentRef<TComponent> PrepareReceiver(TComponent&) const;
		DCL_API void CommitBinding(const TComponentRef<TComponent>&, std::shared_ptr<const Detail::TEventBinding>);
		DCL_API void Dispatch(void* Frame);

	private:
		friend struct Detail::TEventBindingAccess;
		template<class...>
		friend class TEventImpl;
		DCL_API void BindHandler(TComponent&, const TEventSignature&, Detail::TEventBinding::TInvoke, void*, Detail::TEventBinding::TCapture);
		DCL_API void BindSymbol(const Detail::THandlerBindings&, std::string_view);

		using TBindingChanging = void (*)(TComponent&, TComponent*);
		DCL_API void SetBindingChanged(void (*Callback)(TComponent&));
		DCL_API void SetBindingChanging(TBindingChanging);
		DCL_API void CheckSourceMutable() const;
		struct TStorage;
		std::unique_ptr<TStorage> Storage_;
	};

	template<class... Args>
	class TEventImpl final : public TEventBase
	{
		static_assert((Detail::EventArgumentAllowed<Args> && ...));
		using TFrame = std::tuple<Detail::TEventArgument<Args>...>;

	public:
		using TSignatureType = void(TComponent&, Detail::TEventArgument<Args>...);

		static const TEventSignature& Signature()
		{
			static const TEventSignature Value(
				typeid(Detail::TEventSignatureTag<TSignatureType>).raw_name(), { Detail::EventCppParameter<Detail::TEventArgument<Args>>()... });
			return Value;
		}

		explicit TEventImpl(TComponent& Source, TSourceValidator Validator = nullptr)
			: TEventBase(Source, Signature(), Validator)
		{
		}

		template<auto Method, class R>
			requires TEventMember<R, Method, Args...>
		void Bind(R& Receiver)
		{
			BindHandler(Receiver, Signature(), &CallMember<Method, R>, std::addressof(Receiver), nullptr);
		}

		template<class R, class F>
			requires(std::derived_from<R, TComponent> && Detail::IsEventCallable<F, Detail::TEventArgument<Args>...>() &&
				std::copy_constructible<std::remove_cvref_t<F>>)
		void BindRuntime(R& Receiver, F&& Callback)
		{
			using Fn = std::remove_cvref_t<F>;
			// Borrow the typed pointer only for the synchronous capture, preserving cv and value category.
			auto* Source = std::addressof(Callback);
			auto Code = &Call<Fn>;
			if constexpr (std::is_pointer_v<Fn> || std::same_as<Fn, std::function<TSignatureType>>)
			{
				if (!Callback)
					Code = nullptr;
			}
			BindHandler(Receiver, Signature(), Code, &Source,
				[](Detail::TEventBinding& Binding, void* Data)
				{
					Binding.Capture(std::forward<F>(**static_cast<decltype(Source)*>(Data)));
				});
		}

		void Invoke(Detail::TEventArgument<Args>... Values)
		{
			TFrame Frame(Values...);
			Dispatch(std::addressof(Frame));
		}

	private:
		template<class>
		friend class THandlerTable;

		template<class F>
		static void Call(void* Data, TComponent& Sender, void* Frame)
		{
			std::apply(
				[&](auto&... Values)
				{
					(*static_cast<F*>(Data))(Sender, Values...);
				},
				*static_cast<TFrame*>(Frame));
		}

		template<auto Method, class R>
		static void CallMember(void* Data, TComponent& Sender, void* Frame)
		{
			std::apply(
				[&](auto&... Values)
				{
					std::invoke(Method, *static_cast<R*>(Data), Sender, Values...);
				},
				*static_cast<TFrame*>(Frame));
		}
	};

	namespace Detail
	{
		struct THandlerBindings
		{
			TUiContext& Context;
			TComponentRef<TComponent> Receiver;
			std::vector<std::shared_ptr<const TEventBinding>> Entries;

			DCL_API TComponent* Prepare(std::string_view, const TEventSignature&) const;
			DCL_API void Add(std::string_view, const TEventSignature&, TEventBinding::TInvoke, void*);
		};
	}

	template<class T>
	class THandlerTable
	{
		static_assert(std::derived_from<T, TComponent>);

	public:
		explicit THandlerTable(T& Receiver)
			: Bindings_{ Receiver.GetContext(), TComponentRef<TComponent>(Receiver), {} }
		{
			Bindings_.Context.CheckThread();
		}

		TComponentRef<TComponent> GetReceiver() const
		{
			Bindings_.Context.CheckThread();
			return Bindings_.Receiver;
		}

		template<auto Method>
			requires(std::derived_from<T, TComponent> && Detail::TEventMethod<decltype(Method)>::Valid &&
				std::is_convertible_v<T*, typename Detail::TEventMethod<decltype(Method)>::Owner*> && (Method != nullptr))
		void Register(std::string_view Symbol)
		{
			using Event = typename Detail::TEventMethod<decltype(Method)>::Event;
			const auto& Signature = Event::Signature();
			auto* Receiver = static_cast<T*>(Bindings_.Prepare(Symbol, Signature));
			Bindings_.Add(Symbol, Signature, &Event::template CallMember<Method, T>, Receiver);
		}

	private:
		friend class TEventBase;
		Detail::THandlerBindings Bindings_;
	};

	class TFormHandlerResolver
	{
	public:
		virtual ~TFormHandlerResolver() noexcept = default;
		virtual TComponentRef<TComponent> GetReceiver() const = 0;
		virtual void Bind(TEventBase&, std::string_view) const = 0;
	};

	template<class T>
	class TTypedFormHandlerResolver final : public TFormHandlerResolver
	{
	public:
		explicit TTypedFormHandlerResolver(T& Receiver)
			: Table_(Receiver)
		{
		}

		THandlerTable<T>& GetTable() noexcept
		{
			return Table_;
		}

		TComponentRef<TComponent> GetReceiver() const override
		{
			return Table_.GetReceiver();
		}

		void Bind(TEventBase& Event, std::string_view Symbol) const override
		{
			Event.BindNamed(Table_, Symbol);
		}

	private:
		THandlerTable<T> Table_;
	};
}
