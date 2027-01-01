#pragma once
#include <dcl/events.hpp>

namespace Dcl::Detail
{
	struct TEventBindingAccess
	{
		static void SetChanged(TEventBase& Event, void (*Callback)(TComponent&))
		{
			Event.SetBindingChanged(Callback);
		}

		static void SetChanging(TEventBase& Event, TEventBase::TBindingChanging Changing)
		{
			Event.SetBindingChanging(Changing);
		}
	};
}
