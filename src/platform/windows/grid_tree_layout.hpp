#pragma once
#include <algorithm>
#include <cstdint>
#include <windows.h>

namespace Dcl::Detail
{
	// The next level's branch runs through the centre of this level's icon.
	struct TGridTreeLayout
	{
		int Step, Padding, Gap, Radius, TextInset;

		TGridTreeLayout(UINT Dpi, int ImageWidth)
			: Step(std::max(MulDiv(18, Dpi, 96), ImageWidth + MulDiv(3, Dpi, 96)))
			, Padding(ImageWidth ? Step / 2 - ImageWidth / 2 : 0)
			, Gap(MulDiv(2, Dpi, 96))
			, Radius(MulDiv(5, Dpi, 96))
			// Leave room for the selection edge, the keyboard cue and one clear pixel.
			, TextInset(ImageWidth ? 0 : std::max(0, GetSystemMetricsForDpi(SM_CXFOCUSBORDER, Dpi) + 2 - Gap))
		{
		}

		int SlotEnd(int Level) const
		{
			return static_cast<int>(std::min<std::int64_t>(INT_MAX, std::int64_t(Step) * (Level + 1) + Padding));
		}

		int Leading(int Level) const
		{
			return static_cast<int>(std::min<std::int64_t>(INT_MAX, std::int64_t(SlotEnd(Level)) + TextInset));
		}

		int ContentLeft(int Left, int Level) const
		{
			return static_cast<int>(std::min<std::int64_t>(INT_MAX, std::int64_t(Left) + Leading(Level)));
		}

		RECT Indent(RECT Cell, int Level) const
		{
			Cell.right = static_cast<LONG>(std::min<std::int64_t>(INT_MAX, std::int64_t(Cell.left) + SlotEnd(Level)));
			Cell.left = Cell.right - Padding - Step;
			return Cell;
		}

		POINT Center(RECT Slot) const
		{
			return { Slot.left + Step / 2, Slot.top + (Slot.bottom - Slot.top) / 2 };
		}

		RECT Sign(RECT Slot) const
		{
			const auto [X, Y] = Center(Slot);
			// The themed chevron occupies the left centre pixel of its even-width box.
			return { X - Radius, Y - Radius - 1, X + Radius + 2, Y + Radius + 1 };
		}

		// Phase belongs to the content, including the partly scrolled first row.
		void DrawLines(HDC Dc, RECT Bounds, RECT Slot, const RECT& Damage, COLORREF Color, std::int64_t ScrollY, int ChildrenTop, const auto& Tree,
			const auto& Node) const
		{
			RECT Clip{};
			if (!IntersectRect(&Clip, &Bounds, &Damage))
				return;
			const auto Vertical = [&](int At, int Start, int End)
			{
				if (At < Clip.left || At >= Clip.right)
					return;
				Start = std::max<int>(Start, Clip.top);
				End = std::min<int>(End, Clip.bottom);
				for (int I = Start + int((Start + ScrollY) & 1); I < End; I += 2)
					SetPixelV(Dc, At, I, Color);
			};
			const auto Box = Sign(Slot);
			const auto [X, Y] = Center(Slot);
			if (Node.Parent >= 0 || Node.Index)
				Vertical(X, Bounds.top, Node.Branch ? Box.top : Y + 1);
			if (Node.Index + 1 < Node.Size)
				Vertical(X, Node.Branch ? Box.bottom : Y, Bounds.bottom);
			if (Y >= Clip.top && Y < Clip.bottom)
			{
				const int Left = std::max<int>(Clip.left, Node.Branch ? X + Radius + 1 : X);
				const int Right = std::min<int>(Clip.right, Slot.right - Gap);
				for (int I = Left + ((Left - X) & 1); I < Right; I += 2)
					SetPixelV(Dc, I, Y, Color);
			}
			if (Node.Children && Node.Children->Count)
				Vertical(X + Step, ChildrenTop, Bounds.bottom);
			int At = X;
			for (int Ancestor = Node.Parent; Ancestor >= 0;)
			{
				At -= Step;
				const auto A = Tree.At(Ancestor);
				if (A.Index + 1 < A.Size)
					Vertical(At, Bounds.top, Bounds.bottom);
				Ancestor = A.Parent;
			}
		}
	};
}
