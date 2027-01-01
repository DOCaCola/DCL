#pragma once
#include <memory>

namespace Dcl::Detail
{
	struct TFormCommands;

	struct TPopupTrackParticipant
	{
		virtual ~TPopupTrackParticipant() = default;
		virtual void MenuLoop(const std::shared_ptr<TFormCommands>&, bool) = 0;
	};
}
