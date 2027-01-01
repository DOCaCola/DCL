#pragma once
#include <dcl/windows_grids.hpp>
#include <algorithm>
#include <map>
#include <unordered_map>

namespace Dcl::Detail
{
	struct TGridAxis
	{
		int Count = 5, Fixed = 1, First = 1, DefaultSize;
		int Inset = 0; // Pixels hidden from the leading edge of First.

		TGridAxis(int Length, int Locked, int Start, int Extent)
			: Count(Length)
			, Fixed(Locked)
			, First(Start)
			, DefaultSize(Extent)
		{
		}

		const std::map<int, int>& Overrides() const noexcept
		{
			return Sizes;
		}

		void SetSize(int I, int Value, bool Explicit = false)
		{
			Check(I);
			const int Old = PrefixDpi ? Pixels(I, PrefixDpi) : 0;
			Measured.erase(I);
			if (!Explicit && Value == DefaultSize)
				Sizes.erase(I);
			else
				Sizes[I] = Value;
			if (PrefixDpi)
				Adjust(I, Pixels(I, PrefixDpi) - Old);
		}

		bool HasHeight(int I) const
		{
			return Sizes.contains(I) || Measured.contains(I);
		}

		void SetRowPixels(int I, int Value)
		{
			const int Old = PrefixDpi ? Pixels(I, PrefixDpi) : 0;
			Measured[I] = Value;
			if (PrefixDpi)
				Adjust(I, Value - Old);
		}

		// Keep measurements near the viewport. An explicit size has independent lifetime.
		void TrimMeasurements(int Radius)
		{
			if (Measured.size() <= 2u * Radius)
				return;
			for (auto It = Measured.begin(); It != Measured.end();)
			{
				if (std::abs(It->first - First) <= Radius)
				{
					++It;
					continue;
				}
				if (PrefixDpi)
					Adjust(It->first, BasePixels(PrefixDpi) - It->second);
				It = Measured.erase(It);
			}
		}

		void ClearMeasurements()
		{
			if (PrefixDpi)
				for (const auto& [I, Value] : Measured)
					Adjust(I, BasePixels(PrefixDpi) - Value);
			Measured.clear();
		}

		void SetSizes(std::map<int, int> Values = {})
		{
			Sizes.swap(Values);
			Measured.clear();
			PrefixDpi = 0;
		}

		void Trim()
		{
			Sizes.erase(Sizes.lower_bound(Count), Sizes.end());
			Measured.clear();
			PrefixDpi = 0;
		}

		// A measured header and an automatic row height are exact device pixels.
		// Rounding them to logical units would accumulate an error down the column.
		void SetMeasuredPixels(int Header, int Automatic)
		{
			if (HeaderPixels == Header && AutomaticPixels == Automatic)
				return;
			HeaderPixels = Header;
			AutomaticPixels = Automatic;
			Measured.clear();
			PrefixDpi = 0;
		}

		// A sparse Fenwick tree indexes differences from the uniform pixel height.
		// A single measurement or override touches only its binary ancestors.
		std::int64_t Prefix(int End, UINT Dpi) const
		{
			const int Base = BasePixels(Dpi);
			auto Total = static_cast<std::int64_t>(End) * Base;
			if (End && HeaderPixels)
				Total += HeaderPixels - Base;
			if (!End)
				return Total;
			if (PrefixDpi != Dpi || PrefixCount != Count)
			{
				Deltas.clear();
				PrefixCount = Count;
				for (const auto& [I, V] : Sizes)
					Adjust(I, std::max(1, MulDiv(V, Dpi, 96)) - Base);
				for (const auto& [I, V] : Measured)
					Adjust(I, V - Base);
				PrefixDpi = Dpi;
			}
			if (!Deltas.empty())
				for (unsigned I = End; I; I &= I - 1)
				{
					const auto It = Deltas.find(I);
					if (It != Deltas.end())
						Total += It->second;
				}
			return Total;
		}

		void Check(int I) const
		{
			if (I < 0 || I >= Count)
				throw std::out_of_range("Grid index outside the axis.");
		}

		int Size(int I) const
		{
			Check(I);
			const auto It = Sizes.find(I);
			return It == Sizes.end() ? DefaultSize : It->second;
		}

		int Pixels(int I, UINT Dpi) const
		{
			if (I == 0 && HeaderPixels)
				return HeaderPixels;
			if (!Measured.empty())
				if (const auto It = Measured.find(I); It != Measured.end())
					return It->second;
			const int Logical = Size(I);
			return Logical ? std::max(1, MulDiv(Logical, Dpi, 96)) : AutomaticPixels;
		}

		std::int64_t Position(UINT Dpi) const
		{
			return Prefix(First, Dpi) - Prefix(Fixed, Dpi) + Inset;
		}

		// Invert the sparse prefix without walking the intervening records.
		int IndexAt(std::int64_t Position, UINT Dpi) const
		{
			int Low = Fixed, High = Count;
			Position += Prefix(Fixed, Dpi);
			while (High - Low > 1)
			{
				const int Mid = Low + (High - Low) / 2;
				if (Prefix(Mid, Dpi) <= Position)
					Low = Mid;
				else
					High = Mid;
			}
			return Low;
		}

		void SetPosition(std::int64_t Pixel, UINT Dpi)
		{
			First = IndexAt(Pixel, Dpi);
			Inset = static_cast<int>(Pixel - (Prefix(First, Dpi) - Prefix(Fixed, Dpi)));
		}

		int LinePixels(UINT Dpi) const
		{
			return BasePixels(Dpi);
		}

		int Offset(int I, UINT Dpi) const
		{
			Check(I);
			if (I >= Fixed && I < First)
				return -1;
			auto Total = Prefix(I, Dpi);
			if (I >= Fixed)
				Total -= Position(Dpi);
			return static_cast<int>(std::min<std::int64_t>(Total, INT_MAX));
		}

		int Hit(int Pixel, UINT Dpi) const
		{
			if (Pixel < 0)
				return -1;
			int I = 0;
			while (I < Count)
			{
				if (I == Fixed)
					I = First;
				if (I >= Count)
					break;
				int Width = Pixels(I, Dpi) - (I == First ? Inset : 0);
				if (Pixel < Width)
					return I;
				Pixel -= Width;
				++I;
			}
			return -1;
		}

		// Earliest origin that reveals a cell, accounting for fixed headings and individual sizes.
		int OriginFor(int Origin, int Extent, UINT Dpi) const
		{
			if (Count == Fixed)
				return Fixed;
			auto Space = static_cast<std::int64_t>(Extent) - Prefix(Fixed, Dpi) - Pixels(Origin, Dpi);
			while (Origin > Fixed && Space >= Pixels(Origin - 1, Dpi))
				Space -= Pixels(--Origin, Dpi);
			return Origin;
		}

		bool operator==(const TGridAxis& A) const
		{
			return Count == A.Count && Fixed == A.Fixed && First == A.First && Inset == A.Inset && DefaultSize == A.DefaultSize &&
				HeaderPixels == A.HeaderPixels && AutomaticPixels == A.AutomaticPixels && Sizes == A.Sizes;
		}

	private:
		int HeaderPixels = 0, AutomaticPixels = 1;
		std::map<int, int> Sizes;
		mutable UINT PrefixDpi = 0;
		mutable int PrefixCount = 0;
		std::unordered_map<int, int> Measured;
		mutable std::unordered_map<unsigned, std::int64_t> Deltas;

		int BasePixels(UINT Dpi) const
		{
			return DefaultSize ? std::max(1, MulDiv(DefaultSize, Dpi, 96)) : AutomaticPixels;
		}

		void Adjust(int Index, int Delta) const
		{
			if (!Delta)
				return;
			for (unsigned I = Index + 1; I <= static_cast<unsigned>(Count); I += I & (~I + 1u))
			{
				auto& Sum = Deltas[I];
				Sum += Delta;
				if (!Sum)
					Deltas.erase(I);
			}
		}
	};

	inline TGridCoord GridScrollLimits(HWND Window, const TGridAxis& X, const TGridAxis& Y, UINT Dpi, TPixelSize Reserved = {})
	{
		RECT Client{};
		GetClientRect(Window, &Client);
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);

		const int BarWidth = GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi);
		const int BarHeight = GetSystemMetricsForDpi(SM_CYHSCROLL, Dpi);
		const int Width = Client.right - Reserved.Width + ((Style & WS_VSCROLL) ? BarWidth : 0);
		const int Height = Client.bottom - Reserved.Height + ((Style & WS_HSCROLL) ? BarHeight : 0);

		// Start without either bar. A bar on one axis can make the other necessary.
		int LastCol = X.OriginFor(X.Count - 1, Width, Dpi);
		const bool Horizontal = LastCol > X.Fixed;
		int LastRow = Y.OriginFor(Y.Count - 1, Height - (Horizontal ? BarHeight : 0), Dpi);
		if (LastRow > Y.Fixed)
		{
			LastCol = X.OriginFor(X.Count - 1, Width - BarWidth, Dpi);
			if (!Horizontal && LastCol > X.Fixed)
				LastRow = Y.OriginFor(Y.Count - 1, Height - BarHeight, Dpi);
		}
		return { LastCol, LastRow };
	}

	inline void PublishGridAxis(HWND Window, TGridAxis& Axis, int Bar, int Last)
	{
		Axis.First = std::min(Axis.First, Last);
		SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_POS | SIF_PAGE };
		if (Last > Axis.Fixed)
		{
			Info.nMin = Axis.Fixed;
			Info.nMax = Axis.Count - 1;
			Info.nPage = Axis.Count - Last;
			Info.nPos = Axis.First;
		}
		SetScrollInfo(Window, Bar, &Info, TRUE);
	}

	inline std::optional<int> GridScrollTarget(HWND Window, bool X, const TGridAxis& A, WPARAM W, bool Tracking)
	{
		if (A.Fixed == A.Count)
			return {};
		SCROLLINFO Info{ sizeof(Info), SIF_ALL };
		GetScrollInfo(Window, X ? SB_HORZ : SB_VERT, &Info);
		int Next = A.First;
		int Page = std::max(1u, Info.nPage);
		switch (LOWORD(W))
		{
			case SB_LINEUP:
				--Next;
				break;
			case SB_LINEDOWN:
				++Next;
				break;
			case SB_PAGEUP:
				Next -= std::min(Next, Page);
				break;
			case SB_PAGEDOWN:
				Next += std::min(A.Count - 1 - Next, Page);
				break;
			case SB_TOP:
				Next = A.Fixed;
				break;
			case SB_BOTTOM:
				Next = A.Count - 1;
				break;
			case SB_THUMBTRACK:
				if (!Tracking)
					return {};
				[[fallthrough]];
			case SB_THUMBPOSITION:
				Next = A.Count <= 65536 ? HIWORD(W) : Info.nTrackPos;
				break;
			default:
				return {};
		}
		return std::clamp(Next, A.Fixed, A.Count - 1);
	}
}
