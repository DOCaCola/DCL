#pragma once
#include <dcl/api.hpp>
#include "image_projection_info.hpp"
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	struct TImageListDialogAccess
	{
		DCL_API static std::exception_ptr Error(const TImageListDialog&);
		DCL_API static bool Pending(const TImageListDialog&);
		static constexpr UINT OpenedMessage = WM_APP + 0xDF3;
		DCL_API static void Visibility(int);
		DCL_API static int Visibility();
		DCL_API static void Opened(void (*Actor)(TImageListDialog&));
		DCL_API static TListView& Grid(TImageListDialog&);
		DCL_API static TToolBar& Toolbar(TImageListDialog&);
		DCL_API static TLabel& Help(TImageListDialog&);
		DCL_API static TLabel& StatusControl(TImageListDialog&);
		DCL_API static TButton& Ok(TImageListDialog&);
		DCL_API static TButton& Cancel(TImageListDialog&);
		DCL_API static TButton& None(TImageListDialog&);
		DCL_API static void Import(TImageListDialog&, const std::filesystem::path&, bool Replace = false);
		DCL_API static void Remove(TImageListDialog&);
		DCL_API static void Move(TImageListDialog&, int);
		DCL_API static std::wstring_view Status(TImageListDialog&);
		DCL_API static TImageListEditValue Draft(const TImageListDialog&);
		DCL_API static TListView& Variants(TImageListDialog&);
		DCL_API static TToolBar& HistoryToolbar(TImageListDialog&);
		DCL_API static TToolBar& VariantToolbar(TImageListDialog&);
		DCL_API static TToolBar& ProfileToolbar(TImageListDialog&);
		DCL_API static TTextEdit& ProfileField(TImageListDialog&, std::size_t);
		DCL_API static TComboBox& Depth(TImageListDialog&);
		DCL_API static TWinControl& PreviewControl(TImageListDialog&, std::size_t);
		DCL_API static std::optional<TImageProjectionInfo> PreviewInfo(TImageListDialog&, std::size_t);
		DCL_API static std::optional<TNativeImageView> PreviewView(TImageListDialog&, std::size_t);
		DCL_API static void ImportVariant(TImageListDialog&, const std::filesystem::path&, bool Replace = false);
		DCL_API static void History(TImageListDialog&, bool Redo = false);
		DCL_API static std::array<std::size_t, 2> HistoryPosition(const TImageListDialog&);
		DCL_API static TImageAsset ReadFile(const std::filesystem::path&, TBitmapAlphaMode = TBitmapAlphaMode::Opaque);
		DCL_API static void IconFramesOpened(void (*)(TForm&));
		DCL_API static TComboBox& ImportAlpha(TImageListDialog&);

		static void Submit(TImageListDialog& D, const TImageListEditValue& Value)
		{
			D.AcceptValue(Value);
		}
	};
}
