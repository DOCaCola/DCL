#pragma once
#include <windows.h>

namespace DclTests
{
	void InstallTestTerminationCapture() noexcept;
	[[noreturn]] void TestTerminationCaptureProof() noexcept;
	void GripPixelFailure(
		HWND Plane, HWND Canvas, POINT Point, COLORREF WindowImagePixel, HRESULT Flush, HDC RootImage, const RECT& ImageBounds) noexcept;
	void ChildProcessFailure(HANDLE Process, DWORD Pid, DWORD Thread, const wchar_t* Stage) noexcept;
}
