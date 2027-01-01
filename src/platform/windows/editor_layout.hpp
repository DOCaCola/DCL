#pragma once
#include <dcl/windows_bars.hpp>
#include "owned_forms_access.hpp"
#include <system_error>

namespace Dcl::Detail
{
	class TCommandEditorToolBar final : public TToolBar
	{
	public:
		explicit TCommandEditorToolBar(TConstructionKey Key)
			: TToolBar(Key)
		{
			SetTabStop(true);
		}

	protected:
		TPixelSize GetContentMinimumPixelSize() const override
		{
			if (!HandleAllocated())
				return {};
			SIZE Content{};
			if (!SendMessageW(GetHandle(), TB_GETMAXSIZE, 0, reinterpret_cast<LPARAM>(&Content)))
				throw std::runtime_error("Editor toolbar content extent is unavailable.");
			if (Content.cx < 0)
				throw std::runtime_error("Editor toolbar content width is invalid.");
			return { Content.cx, 0 };
		}
	};

	inline void SizeEditorForCommands(TForm& Editor, TToolBar& Tools)
	{
		const TComponentRef<TForm> Self(Editor);
		Tools.AutoSize();
		if (Self)
			TFormAccess::ReapplyGeometry(Editor);
	}

	inline void PlaceEditorInOwnerWorkArea(TForm& Editor)
	{
		const auto Bounds = Detail::TFormAccess::Placement(Editor, *Editor.GetNativeBounds());
		if (!SetWindowPos(Editor.GetHandle(), nullptr, Bounds.Left, Bounds.Top, Bounds.Width, Bounds.Height, SWP_NOZORDER | SWP_NOACTIVATE))
			throw std::system_error(GetLastError(), std::system_category(), "Editor placement");
	}
}
