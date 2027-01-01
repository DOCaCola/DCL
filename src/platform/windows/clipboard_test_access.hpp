#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <ole2.h>

namespace Dcl::Detail
{
	// Private, non-installed boundary: isolation and failure/reentrant cases cannot
	// be established by native content readback without overwriting the user's clipboard.
	struct TClipboardApi
	{
		decltype(&::RegisterClipboardFormatW) Register = &::RegisterClipboardFormatW;
		decltype(&::IsClipboardFormatAvailable) Available = &::IsClipboardFormatAvailable;
		decltype(&::OpenClipboard) Open = &::OpenClipboard;
		decltype(&::EmptyClipboard) Empty = &::EmptyClipboard;
		decltype(&::SetClipboardData) Set = &::SetClipboardData;
		decltype(&::GetClipboardData) Get = &::GetClipboardData;
		decltype(&::OleGetClipboard) GetOle = &::OleGetClipboard;
		decltype(&::CloseClipboard) Close = &::CloseClipboard;
		decltype(&::AddClipboardFormatListener) Listen = &::AddClipboardFormatListener;
		decltype(&::RemoveClipboardFormatListener) Unlisten = &::RemoveClipboardFormatListener;
		decltype(&::GlobalAlloc) Allocate = &::GlobalAlloc;
		decltype(&::GlobalLock) Lock = &::GlobalLock;
		decltype(&::GlobalUnlock) Unlock = &::GlobalUnlock;
		decltype(&::GlobalSize) Size = &::GlobalSize;
		decltype(&::GlobalFree) Free = &::GlobalFree;
	};

	struct TClipboardTestAccess
	{
		DCL_API static void Install(const TClipboardApi* Api);
		DCL_API static void ForbidNative(bool Value);
	};
}
