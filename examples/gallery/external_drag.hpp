#pragma once
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace Gallery
{
	// Drags data from another program for the page checks. It calls the drop target that a control has registered with Windows, as
	// the system does for a drag from Explorer, and never touches the real pointer.
	class TExternalDrag
	{
	public:
		TExternalDrag()
		{
			Check(SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(&data)));
		}

		void OfferText(std::wstring_view text)
		{
			const std::wstring terminated(text);
			Offer(CF_UNICODETEXT, terminated.c_str(), (terminated.size() + 1) * sizeof(wchar_t));
		}

		void OfferFiles(const std::vector<std::wstring>& paths)
		{
			std::wstring names;
			for (const auto& path : paths)
				names += path + L'\0';
			names += L'\0';
			DROPFILES header{};
			header.pFiles = sizeof(header);
			header.fWide = TRUE;
			std::vector<std::byte> bytes(sizeof(header) + names.size() * sizeof(wchar_t));
			std::memcpy(bytes.data(), &header, sizeof(header));
			std::memcpy(bytes.data() + sizeof(header), names.data(), names.size() * sizeof(wchar_t));
			Offer(CF_HDROP, bytes.data(), bytes.size());
		}

		void Offer(UINT format, const void* bytes, std::size_t size)
		{
			FORMATETC description{ static_cast<CLIPFORMAT>(format), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
			STGMEDIUM medium{};
			medium.tymed = TYMED_HGLOBAL;
			medium.hGlobal = GlobalAlloc(GMEM_MOVEABLE, size);
			if (!medium.hGlobal)
				throw std::bad_alloc();
			std::memcpy(GlobalLock(medium.hGlobal), bytes, size);
			GlobalUnlock(medium.hGlobal);
			Check(data->SetData(&description, &medium, TRUE));
		}

		// Windows keeps the registered drop target as a property of the window.
		static bool Receives(HWND window)
		{
			return GetPropW(window, L"OleDropTargetInterface") != nullptr;
		}

		// Moves the data onto the center of the window and returns the effect the control answers with.
		DWORD Enter(HWND window)
		{
			if (!Receives(window))
				throw std::logic_error("The control is not registered for drops");
			target = static_cast<IDropTarget*>(GetPropW(window, L"OleDropTargetInterface"));
			RECT bounds{};
			GetWindowRect(window, &bounds);
			point = { (bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2 };
			auto effect = Offered;
			Check(target->DragEnter(data.Get(), MK_LBUTTON, point, &effect));
			return effect;
		}

		DWORD Over()
		{
			auto effect = Offered;
			Check(target->DragOver(MK_LBUTTON, point, &effect));
			return effect;
		}

		void Leave()
		{
			Check(target->DragLeave());
		}

		DWORD Drop()
		{
			auto effect = Offered;
			Check(target->Drop(data.Get(), 0, point, &effect));
			return effect;
		}

	private:
		static constexpr DWORD Offered = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
		Microsoft::WRL::ComPtr<IDataObject> data;
		Microsoft::WRL::ComPtr<IDropTarget> target;
		POINTL point{};

		static void Check(HRESULT result)
		{
			if (FAILED(result))
				throw std::system_error(result, std::system_category(), "Drag from another program");
		}
	};
}
