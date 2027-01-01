#include <dcl/windows_gestures.hpp>
#include <array>
#include <cmath>
#include <numbers>

namespace Dcl
{
	namespace
	{
		using Path = std::vector<TGesturePoint>;

		Path Corners(int FirstX, int FirstY, int SecondX = 0, int SecondY = 0)
		{
			Path P{ { 0, 0 }, { FirstX, FirstY } };
			if (SecondX || SecondY)
				P.push_back({ FirstX + SecondX, FirstY + SecondY });
			return P;
		}

		Path Arc(double Sweep, double Advance = 0)
		{
			const int Count = static_cast<int>(std::ceil(std::abs(Sweep) * 24));
			Path P;
			for (int I = 0; I <= Count; ++I)
			{
				const double T = static_cast<double>(I) / Count;
				const double A = T * Sweep * std::numbers::pi;
				P.push_back({ static_cast<int>(std::lround(100 * (std::cos(A) + Advance * T))), static_cast<int>(std::lround(100 * std::sin(A))) });
			}
			return P;
		}

		TGestureDefinitions BuildStandards()
		{
			std::vector<TGestureDefinition> G;
			auto Add = [&](const wchar_t* Name, Path P)
			{
				G.push_back({ static_cast<int>(G.size()) + 1, Name, 30, 20, std::move(P) });
			};
			Add(L"Left", Corners(-2, 0));
			Add(L"Right", Corners(2, 0));
			Add(L"Up", Corners(0, -2));
			Add(L"Down", Corners(0, 2));
			Add(L"Up Left", Corners(0, -2, -2, 0));
			Add(L"Up Right", Corners(0, -2, 2, 0));
			Add(L"Down Left", Corners(0, 2, -2, 0));
			Add(L"Down Right", Corners(0, 2, 2, 0));
			Add(L"Left Up", Corners(-2, 0, 0, -2));
			Add(L"Left Down", Corners(-2, 0, 0, 2));
			Add(L"Right Up", Corners(2, 0, 0, -2));
			Add(L"Right Down", Corners(2, 0, 0, 2));
			Add(L"Up Down", Corners(0, -2, 0, 2));
			Add(L"Down Up", Corners(0, 2, 0, -2));
			Add(L"Left Right", Corners(-2, 0, 2, 0));
			Add(L"Right Left", Corners(2, 0, -2, 0));
			Add(L"Up Left Long", Corners(0, -1, -2, 0));
			Add(L"Up Right Long", Corners(0, -1, 2, 0));
			Add(L"Down Left Long", Corners(0, 1, -2, 0));
			Add(L"Down Right Long", Corners(0, 1, 2, 0));
			Add(L"Scratchout", { { 0, 0 }, { 100, 0 }, { 0, 6 }, { 100, 8 }, { 0, 12 } });
			Add(L"Triangle", { { 50, 0 }, { 0, 85 }, { 100, 85 }, { 50, 0 } });
			Add(L"Square", { { 0, 0 }, { 0, 100 }, { 100, 100 }, { 100, 0 }, { 0, 0 } });
			Add(L"Check", { { 0, 60 }, { 30, 90 }, { 100, 0 } });
			Add(L"Curlicue", Arc(-2, 2));
			Add(L"Double Curlicue", Arc(-4, 4));
			Add(L"Circle", Arc(2));
			Add(L"Double Circle", Arc(4));
			Add(L"Semicircle Left", Arc(-1));
			auto Half = Arc(-1);
			std::ranges::reverse(Half);
			Add(L"Semicircle Right", std::move(Half));
			Add(L"Chevron Up", { { 0, 50 }, { 50, 0 }, { 100, 50 } });
			Add(L"Chevron Down", { { 0, 0 }, { 50, 50 }, { 100, 0 } });
			Add(L"Chevron Left", { { 50, 0 }, { 0, 50 }, { 50, 100 } });
			Add(L"Chevron Right", { { 0, 0 }, { 50, 50 }, { 0, 100 } });
			return TGestureDefinitions(G);
		}

		struct Sample
		{
			double X, Y;
		};

		using Samples = std::array<Sample, 65>;

		std::optional<Samples> Normalize(std::span<const TGesturePoint> P)
		{
			if (P.size() < 2)
				return {};
			int Left = P[0].X, Right = Left, Top = P[0].Y, Bottom = Top;
			std::vector<double> Lengths(P.size());
			for (std::size_t I = 1; I < P.size(); ++I)
			{
				Left = std::min(Left, P[I].X);
				Right = std::max(Right, P[I].X);
				Top = std::min(Top, P[I].Y);
				Bottom = std::max(Bottom, P[I].Y);
				Lengths[I] = Lengths[I - 1] + std::hypot(double(P[I].X) - P[I - 1].X, double(P[I].Y) - P[I - 1].Y);
			}
			const double Scale = std::max(double(Right) - Left, double(Bottom) - Top);
			if (Scale == 0)
				return {};
			Samples Result;
			std::size_t Edge = 1;
			for (std::size_t I = 0; I < Result.size(); ++I)
			{
				const double At = Lengths.back() * (double(I) / (Result.size() - 1));
				while (Edge + 1 < P.size() && (Lengths[Edge] < At || Lengths[Edge] == Lengths[Edge - 1]))
					++Edge;
				double T = Lengths[Edge] == Lengths[Edge - 1] ? 1 : (At - Lengths[Edge - 1]) / (Lengths[Edge] - Lengths[Edge - 1]);
				Result[I] = { (std::lerp(double(P[Edge - 1].X), double(P[Edge].X), T) - Left) / Scale,
					(std::lerp(double(P[Edge - 1].Y), double(P[Edge].Y), T) - Top) / Scale };
			}
			return Result;
		}

		double Match(const Samples& Stroke, const TGestureDefinition& G, int Sensitivity)
		{
			const auto Pattern = Normalize(G.Points).value();
			const bool Closed = G.GestureID == 22 || G.GestureID == 23 || G.GestureID == 27 || G.GestureID == 28;
			const int Count = static_cast<int>(Stroke.size()) - (Closed ? 1 : 0);
			const double Radius = (G.Deviation + (100 - Sensitivity) * 0.25) / 100.;
			double Best = 2;
			for (int Direction : { 1, -1 })
			{
				if (Direction < 0 && !Closed && G.GestureID > 0 && G.GestureID < 31)
					continue;
				for (int Start = 0; Start < (Closed ? Count : 1); ++Start)
				{
					double Sum = 0;
					int Misses = 0;
					for (int I = 0; I < Count; ++I)
					{
						const auto& Q = Pattern[(Start + (Direction == 1 ? I : Count - 1 - I)) % Count];
						const double D = std::hypot(Stroke[I].X - Q.X, Stroke[I].Y - Q.Y);
						Sum += D;
						if (D > Radius + 1e-9)
							++Misses;
					}
					if (Misses * 100 <= G.ErrorMargin * Count)
						Best = std::min(Best, Sum / Count);
				}
			}
			return Best;
		}
	} // namespace

	const TGestureDefinitions& TGestureManager::StandardGestures()
	{
		static const auto Items = BuildStandards();
		return Items;
	}

	int TGestureManager::Recognize(const TControl& C, std::span<const TGesturePoint> Points) const
	{
		GetContext().CheckThread();
		const auto Stroke = Normalize(Points);
		if (!Stroke || C.Touch.GetGestureManager().Get() != this)
			return 0;
		int Result = 0;
		double Best = 2;
		for (std::size_t I = 0; I < GetComponentCount(); ++I)
		{
			const auto& Child = GetComponent(I);
			if (!Child.GetClassIdentity().IsA(TGestureBinding::StaticIdentity()))
				continue;
			const auto& Binding = static_cast<const TGestureBinding&>(Child);
			if (Binding.GetControl().Get() != &C)
				continue;
			const int Id = Binding.GetGestureID();
			const auto Entries = (Id < 0 ? Definitions_ : StandardGestures()).GetValues();
			auto G = std::ranges::find(Entries, Id, &TGestureDefinition::GestureID);
			if (G == Entries.end())
				continue;
			const double Score = Match(*Stroke, *G, Sensitivity_);
			if (Score < Best)
			{
				Best = Score;
				Result = Id;
			}
		}
		return Result;
	}
} // namespace Dcl
