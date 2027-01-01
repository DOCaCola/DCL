#pragma once
#include <windows.h>

namespace DclTests
{
	inline DWORD WaitWithTestMessages(HANDLE Event, DWORD Milliseconds)
	{
		const auto Result = MsgWaitForMultipleObjectsEx(1, &Event, Milliseconds, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
		if (Result == WAIT_OBJECT_0 || Result == WAIT_OBJECT_0 + 1 || Result == WAIT_TIMEOUT)
		{
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&Message);
				DispatchMessageW(&Message);
			}
		}
		return Result;
	}
}
