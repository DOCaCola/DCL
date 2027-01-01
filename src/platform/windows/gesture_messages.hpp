#pragma once
#include <dcl/windows_touch.hpp>
#include <windows.h>

namespace Dcl::Detail
{
	inline TGestureEventInfo DecodeGesture(const GESTUREINFO& G, TGesturePoint Client)
	{
		TGestureEventInfo Result;
		Result.GestureID = 256 + static_cast<int>(G.dwID);
		Result.Location = Client;
		Result.Flags = static_cast<TGestureFlags>(G.dwFlags & (GF_BEGIN | GF_INERTIA | GF_END));
		if (G.dwID == GID_ZOOM || G.dwID == GID_PAN || G.dwID == GID_TWOFINGERTAP)
			Result.Distance = static_cast<unsigned>(G.ullArguments);
		if (G.dwID == GID_PAN)
		{
			DWORD Vector = static_cast<DWORD>(G.ullArguments >> 32);
			Result.InertiaVector = { static_cast<short>(LOWORD(Vector)), static_cast<short>(HIWORD(Vector)) };
		}
		if (G.dwID == GID_ROTATE)
			Result.Angle = GID_ROTATE_ANGLE_FROM_ARGUMENT(LOWORD(G.ullArguments));
		if (G.dwID == GID_PRESSANDTAP)
			Result.TapLocation = { Client.X + static_cast<short>(LOWORD(G.ullArguments)), Client.Y + static_cast<short>(HIWORD(G.ullArguments)) };
		return Result;
	}
} // namespace Dcl::Detail
