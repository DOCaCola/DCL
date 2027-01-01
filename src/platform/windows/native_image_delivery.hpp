#pragma once
#include <dcl/windows.hpp>
#include <commctrl.h>
#include <memory>

namespace Dcl::Detail
{
	struct TTreeState;
	struct TListViewState;
	struct TWidgetState;
	struct TImageProjection;

	template<class TState, class TRequest = HIMAGELIST>
	class TNativeImageDeliveryToken
	{
	public:
		TNativeImageDeliveryToken(TWinControl& C, HWND Window, std::uint64_t Generation, std::shared_ptr<TState> Owner, UINT Message, WPARAM Selector,
			TRequest Requested, std::shared_ptr<TImageProjection> Value)
			: State(std::move(Owner))
			, Desired(std::move(Value))
			, Previous_(Current_)
			, Control_(C)
			, Window_(Window)
			, Generation_(Generation)
			, Message_(Message)
			, Selector_(Selector)
			, Requested_(Requested)
		{
			Current_ = this;
		}

		~TNativeImageDeliveryToken()
		{
			Current_ = Previous_;
		}

		static bool Pending(const TWinControl& C, HWND Window, std::uint64_t Generation, const std::shared_ptr<TState>& Owner, WPARAM Selector)
		{
			for (auto* T = Current_; T; T = T->Previous_)
				if (!T->Forwarded_ && T->Matches(C, Window, Generation, Owner) && T->Selector_ == Selector)
					return true;
			return false;
		}

		static TNativeImageDeliveryToken* Consume(TWinControl& C, HWND Window, std::uint64_t Generation, const std::shared_ptr<TState>& Owner,
			UINT Message, WPARAM Selector, LPARAM Requested)
		{
			auto* T = Current_;
			if (!T || T->Consumed_ || !T->Matches(C, Window, Generation, Owner) || T->Message_ != Message || T->Selector_ != Selector ||
				T->Requested_ != reinterpret_cast<TRequest>(Requested))
				return nullptr;
			T->Consumed_ = true;
			return T;
		}

		bool Forward(TWinControl& C, HWND Window, std::uint64_t Generation, const std::shared_ptr<TState>& Owner, UINT Message, WPARAM Selector,
			LPARAM Requested)
		{
			if (!Consumed_ || Forwarded_ || !Matches(C, Window, Generation, Owner) || Message_ != Message || Selector_ != Selector ||
				Requested_ != reinterpret_cast<TRequest>(Requested))
				return false;
			Forwarded_ = true;
			return true;
		}

		const std::shared_ptr<TState> State;
		std::shared_ptr<TImageProjection> Desired;

		static bool Publish(TWinControl& C, HWND Window, std::uint64_t Generation, const std::shared_ptr<TState>& Owner, WPARAM Selector,
			const std::shared_ptr<TImageProjection>& Value) noexcept
		{
			for (auto* T = Current_; T; T = T->Previous_)
				if (!T->Forwarded_ && T->Matches(C, Window, Generation, Owner) && T->Selector_ == Selector)
				{
					T->Desired = Value;
					return true;
				}
			return false;
		}

	private:
		bool Matches(const TWinControl& C, HWND Window, std::uint64_t Generation, const std::shared_ptr<TState>& Owner) const
		{
			return Control_.Get() == &C && Window_ == Window && Generation_ == Generation && State == Owner;
		}

		static inline thread_local TNativeImageDeliveryToken* Current_ = nullptr;
		TNativeImageDeliveryToken* Previous_;
		TComponentRef<TWinControl> Control_;
		HWND Window_;
		std::uint64_t Generation_;
		UINT Message_;
		WPARAM Selector_;
		TRequest Requested_;
		bool Consumed_ = false, Forwarded_ = false;
	};

	using TTreeImageDelivery = TNativeImageDeliveryToken<TTreeState>;
	using TListImageDelivery = TNativeImageDeliveryToken<TListViewState>;
	using TButtonImageDelivery = TNativeImageDeliveryToken<TWidgetState, const BUTTON_IMAGELIST*>;

	struct TNativeOwnerImageDelivery
	{
		void* Token = nullptr;
		LRESULT (*Forward)(void*, TWinControl&, HWND, UINT, WPARAM, LPARAM, bool) = nullptr;
	};

	struct TNativeImageDelivery
	{
		TTreeImageDelivery* Tree = nullptr;
		TListImageDelivery* List = nullptr;
		TNativeOwnerImageDelivery Owner;
		TButtonImageDelivery* Button = nullptr;
	};
}
