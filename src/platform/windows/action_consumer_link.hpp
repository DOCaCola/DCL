#pragma once
#include "command_view_consumer.hpp"

namespace Dcl::Detail
{
	struct TActionConsumerLink
	{
		TComponentRef<TComponent> Binding;
		TComponentRef<TAction> Action;
		std::weak_ptr<TCommandViewConsumer> Owner;
		TActionConsumerLink *ActionPrevious = nullptr, *ActionNext = nullptr, *OwnerPrevious = nullptr, *OwnerNext = nullptr;
		// Registry storage survives public component invalidation until unlink.
		TAction* LinkedAction = nullptr;
		bool Linked = false;
		TActionConsumerLink(TComponent&, TComponentRef<TAction>, const std::shared_ptr<TCommandViewConsumer>&);
		~TActionConsumerLink() noexcept;
	};

	struct TCommandLinkAccess
	{
		static TActionConsumerLink* First(const TAction&) noexcept;
		static void Link(TActionConsumerLink&) noexcept;
		static void Unlink(TActionConsumerLink&) noexcept;
		static void Detach(TCommandViewConsumer&) noexcept;
		static void Detach(TAction&) noexcept;

		// Visitors inspect owner state without invoking application code.
		template<class F>
		static bool Visit(const TAction& A, F&& Visitor)
		{
			const TCommandViewConsumer* Previous = nullptr;
			for (auto* L = First(A); L; L = L->ActionNext)
				if (L->Binding)
					if (auto V = L->Owner.lock(); V && V->CommandControl() && V->UsesAction(A.GetIdentity()))
					{
						if (V.get() != Previous)
						{
							Previous = V.get();
							if (!Visitor(V))
								return false;
						}
					}
			return true;
		}
	};

	struct TPreparedActionLink
	{
		TComponentRef<TComponent> Binding;
		std::shared_ptr<TCommandViewConsumer> Owner;
		std::shared_ptr<TActionConsumerLink>* Slot;
		std::shared_ptr<TActionConsumerLink> Before, After;
		mutable bool Published = false;
		TPreparedActionLink(TComponent&, std::shared_ptr<TActionConsumerLink>&, const std::shared_ptr<TCommandViewConsumer>&, TComponentRef<TAction>);
		bool Current() const;
		void Publish() const noexcept;
	};
}
