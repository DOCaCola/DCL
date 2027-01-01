#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TPopupConsumerOperations
	{
		const TControl* (*Visual)(TComponent&);
		void (*PrepareMeaning)(TComponent&);
		void (*PublishMeaning)(TComponent&) noexcept;
		void (*PopupDisposed)(TComponent&);
	};

	struct TPopupConsumer
	{
		TComponentRef<TComponent> Source;
		const TPopupConsumerOperations* Operations;

		TComponent* Get() const noexcept
		{
			return Source.Get();
		}

		auto GetIdentity() const noexcept
		{
			return Source.GetIdentity();
		}

		explicit operator bool() const noexcept
		{
			return static_cast<bool>(Source);
		}

		const TControl* Visual() const
		{
			return Operations->Visual(*Source.Get());
		}
	};

	using TPopupConsumers = std::vector<TPopupConsumer>;
}
