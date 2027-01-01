#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <commctrl.h>

namespace Dcl::Detail
{
#ifdef DCL_RUNTIME_INSTRUMENTED
	struct TDragImageCounts
	{
		unsigned Enters, Moves, Hides, Shows, Leaves;
	};

	DCL_API TDragImageCounts& DragImageCounts();
#endif

	// The lock window and the coordinate space stay fixed for the entire drag.
	// A null window tracks across controls in screen coordinates.
	class TDragImage final
	{
		enum class TPhase
		{
			Idle,
			Started,
			Visible,
			Hidden
		};
		TPhase Phase_ = TPhase::Idle;
		HWND Window_ = nullptr;

	public:
		TDragImage() = default;
		TDragImage(const TDragImage&) = delete;
		TDragImage& operator=(const TDragImage&) = delete;

		~TDragImage()
		{
			End();
		}

		explicit operator bool() const
		{
			return Phase_ != TPhase::Idle;
		}

		bool Shown() const
		{
			return Phase_ == TPhase::Visible;
		}

		bool Begin(HIMAGELIST Image, HWND Window, int HotX, int HotY)
		{
			if (!ImageList_BeginDrag(Image, 0, HotX, HotY))
				return false;
			Phase_ = TPhase::Started;
			Window_ = Window;
			return true;
		}

		void Move(POINT Position)
		{
			if (Phase_ == TPhase::Started)
			{
#ifdef DCL_RUNTIME_INSTRUMENTED
				++DragImageCounts().Enters;
#endif
				if (ImageList_DragEnter(Window_, Position.x, Position.y))
					Phase_ = TPhase::Visible;
			}
			else if (Phase_ == TPhase::Visible)
			{
#ifdef DCL_RUNTIME_INSTRUMENTED
				++DragImageCounts().Moves;
#endif
				ImageList_DragMove(Position.x, Position.y);
			}
		}

		void End()
		{
			if (Phase_ == TPhase::Idle)
				return;
			if (Phase_ != TPhase::Started)
			{
#ifdef DCL_RUNTIME_INSTRUMENTED
				++DragImageCounts().Leaves;
#endif
				ImageList_DragLeave(Window_);
			}
			Phase_ = TPhase::Idle;
			ImageList_EndDrag();
		}

		// Nested paints share the same pause. A synchronous paint can cancel the drag.
		class TPaint final
		{
			TDragImage* Image_;

		public:
			explicit TPaint(TDragImage& Image)
				: Image_(Image.Phase_ == TPhase::Visible ? &Image : nullptr)
			{
				if (Image_)
				{
#ifdef DCL_RUNTIME_INSTRUMENTED
					++DragImageCounts().Hides;
#endif
					Image_->Phase_ = TPhase::Hidden;
					ImageList_DragShowNolock(FALSE);
				}
			}

			TPaint(const TPaint&) = delete;
			TPaint& operator=(const TPaint&) = delete;

			~TPaint()
			{
				if (Image_ && Image_->Phase_ == TPhase::Hidden)
				{
#ifdef DCL_RUNTIME_INSTRUMENTED
					++DragImageCounts().Shows;
#endif
					Image_->Phase_ = TPhase::Visible;
					ImageList_DragShowNolock(TRUE);
				}
			}
		};
	};
}
