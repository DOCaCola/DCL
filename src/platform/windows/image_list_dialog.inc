namespace Detail
{
	namespace
	{
		constexpr UINT ImageDialogOpened = TImageListDialogAccess::OpenedMessage;
		constexpr UINT_PTR ImageDialogObserver = 0xDCF3;
		thread_local int ImageDialogVisibility = SW_SHOWNORMAL;
		thread_local void (*ImageDialogActor)(TImageListDialog&) = nullptr;

		LRESULT CALLBACK ImageDialogMessage(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
		{
			auto& Dialog = *reinterpret_cast<TImageListDialog*>(P);
			if (M == ImageDialogOpened)
			{
				try
				{
					if (auto Actor = std::exchange(ImageDialogActor, nullptr))
						Actor(Dialog);
				}
				catch (...)
				{
					TCollectionAccess::Report(Dialog, std::current_exception());
				}
				return 0;
			}
			if (M == WM_NCDESTROY && !::Dcl::Detail::RemoveModalPublicationSubclass<ImageDialogMessage>(W, Id))
				FatalNativeCleanup();
			return DefSubclassProc(W, M, A, B);
		}

		std::vector<std::byte> ReadImageFile(const std::filesystem::path& Path)
		{
			std::ifstream Stream(Path, std::ios::binary | std::ios::ate);
			if (!Stream)
				throw TImageError(TImageErrorCode::DecodeFailed, "The image file could not be opened.");
			const auto End = Stream.tellg();
			if (End < 0)
				throw TImageError(TImageErrorCode::DecodeFailed, "The image file length could not be read.");
			std::vector<std::byte> Bytes(static_cast<std::size_t>(End));
			Stream.seekg(0);
			if (!Stream.read(reinterpret_cast<char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size())) ||
				Stream.peek() != std::char_traits<char>::eof())
				throw TImageError(TImageErrorCode::DecodeFailed, "The image file changed or could not be read completely.");
			return Bytes;
		}
	}
}

#include "image_dialog_preview.inc"
#include "image_file_import.inc"
#include "image_icon_frames.inc"
#include "image_dialog_state.inc"
#include "image_dialog_model.inc"
#include "image_dialog_ui.inc"
