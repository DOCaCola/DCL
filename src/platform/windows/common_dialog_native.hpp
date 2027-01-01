#pragma once
#include <dcl/windows_common_dialogs.hpp>
#include <dlgs.h>
#include <array>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Dcl::Detail
{
	HRESULT ShowNativeTaskDialog(const TASKDIALOGCONFIG&, int& Button, int& Radio, BOOL& Verified);
	void SetTaskDialogThemeWindow(HWND);
	void ApplyTaskDialogTheme(HWND);

	class TPicturePreview
	{
	public:
		HBITMAP Get() const noexcept
		{
			return Image_.get();
		}

		template<class TLoad>
		bool Select(const wchar_t* Path, SIZE Size, UINT Dpi, TLoad Load)
		{
			WIN32_FILE_ATTRIBUTE_DATA File{};
			if (!*Path || Size.cx <= 0 || Size.cy <= 0 || !GetFileAttributesExW(Path, GetFileExInfoStandard, &File) ||
				(File.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				const bool HadImage = Image_ != nullptr;
				Image_.reset();
				return HadImage;
			}
			if (Image_ && FileName_ == Path && Size_.cx == Size.cx && Size_.cy == Size.cy && Dpi_ == Dpi &&
				File_.nFileSizeHigh == File.nFileSizeHigh && File_.nFileSizeLow == File.nFileSizeLow &&
				CompareFileTime(&File_.ftLastWriteTime, &File.ftLastWriteTime) == 0 &&
				CompareFileTime(&File_.ftCreationTime, &File.ftCreationTime) == 0)
			{
				return false;
			}
			FileName_ = Path;
			Size_ = Size;
			Dpi_ = Dpi;
			File_ = File;
			Image_.reset(Load(Path, Size));
			return true;
		}

	private:
		std::wstring FileName_;
		SIZE Size_{};
		UINT Dpi_ = 0;
		WIN32_FILE_ATTRIBUTE_DATA File_{};
		std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> Image_{ nullptr, DeleteObject };
	};

	struct TDialogAccess
	{
		TComponentRef<TCommonDialog> Dialog;
		TComponentRef<TForm> Owner;
		std::exception_ptr Error;
		HWND Window = nullptr, Extra = nullptr;
		TPicturePreview Preview;
		bool Picture = false;
		TComponentRef<TOpenTextFileDialog> Encoding;

		TDialogAccess(TCommonDialog& D, TForm& F)
			: Dialog(D)
			, Owner(F)
		{
		}

		void Shown(HWND);
		void Closed();
		bool File(TOpenDialog&, bool Save);
		bool File(TOpenPictureDialog&, bool Save);
		bool File(TOpenTextFileDialog&, bool Save);
		bool Font(TFontDialog&);
		bool Color(TColorDialog&);
		bool Print(TPrintDialog*);
		bool Page(TPageSetupDialog&);
		bool Task(TTaskDialog&);
		bool Find(TFindDialog&, const std::wstring* Replacement);
		void PreviewFile(HWND);

		template<class F>
		LRESULT Callback(F&& Call, LRESULT Refused = 0) noexcept
		{
			try
			{
				return Dialog && Owner ? Call() : Refused;
			}
			catch (...)
			{
				Error = std::current_exception();
				if (Window)
					PostMessageW(Window, WM_CLOSE, 0, 0);
				return Refused;
			}
		}

		static DCL_API UINT_PTR CALLBACK FileHook(HWND, UINT, WPARAM, LPARAM);
		template<class T>
		static UINT_PTR CALLBACK Hook(HWND, UINT, WPARAM, LPARAM);
		static DCL_API DWORD FileFlags(const TOpenDialog&);
		static DCL_API TStringList FileNames(std::span<const wchar_t>, bool Multiple);
	};

	struct TFindWindow : std::enable_shared_from_this<TFindWindow>
	{
		TDialogAccess Access;
		FINDREPLACEW Native{ sizeof(Native) };
		std::array<wchar_t, 32768> Search{}, Replace{};
		HWND Parent, Window = nullptr;
		UINT Message;
		DCL_API TFindWindow(TFindDialog&, TForm&);
		DCL_API ~TFindWindow();
		DCL_API void Attach();
		static LRESULT CALLBACK OwnerProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
	};
} // namespace Dcl::Detail
