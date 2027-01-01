#pragma once
#include "accessibility_native.hpp"
#include <dcl/windows_accessibility.hpp>
#include <dcl/windows_grids.hpp>
#include <map>
#include <optional>

namespace Dcl::Detail
{
	// Stable part identities for the cells of a painted grid. The identities are
	// renewed when the geometry revision changes.
	template<class C, class Geometry>
	class TGridParts
	{
	public:
		explicit TGridParts(C& Control)
			: Owner(Control)
		{
		}

		TComponentRef<C> Owner;

		TAccessibleReference Ref(int Row, int Col)
		{
			Sync();
			if (Row < 0 || Row >= Geometry::Rows(*Owner.Get()) || Col < 0 || Col >= Geometry::Columns(*Owner.Get()))
				throw std::out_of_range("Grid cell unavailable.");
			const auto Key = std::pair{ Row, Col };
			auto It = Ids.find(Key);
			if (It == Ids.end())
			{
				auto Id = TAccessibilityAccess::NewPartId(*Owner.Get());
				Positions.emplace(Id, TGridCoord{ Col, Row });
				It = Ids.emplace(Key, Id).first;
			}
			return { Owner, It->second };
		}

		TGridCoord Cell(TAccessiblePartId Id)
		{
			Sync();
			return Positions.at(Id);
		}

		std::optional<TGridCoord> Hit(TPixelPoint Point) const
		{
			return Geometry::Hit(*Owner.Get(), Point);
		}

		bool Current(TAccessiblePartId Id)
		{
			Sync();
			return !Id || Positions.contains(Id);
		}

	private:
		std::uint64_t Revision = 0;
		std::map<std::pair<int, int>, TAccessiblePartId> Ids;
		std::map<TAccessiblePartId, TGridCoord> Positions;

		void Sync()
		{
			if (!Owner)
				throw std::out_of_range("Grid owner unavailable.");
			auto Next = Geometry::Revision(*Owner.Get());
			if (Revision != Next)
			{
				Ids.clear();
				Positions.clear();
				Revision = Next;
			}
		}
	};

	template<class PartsType>
	class TGridPartAdapter : public TNativeAccessibleSourceAdapter
	{
	public:
		explicit TGridPartAdapter(std::shared_ptr<PartsType> P)
			: Parts(std::move(P))
		{
		}

		bool Current(const TNativeAccessiblePresentationSource& S) const override
		{
			return Parts->Owner && TNativeAccessibleSourceAdapter::Current(S) && Parts->Current(S.RootPart);
		}

		bool LocalMember(const TNativeAccessiblePresentationSource& S, const TAccessibleReference& R) const override
		{
			return R.Owner.GetIdentity() == Parts->Owner.GetIdentity() && R.Part == S.RootPart;
		}

		TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource& S, const TAccessibleReference& R) const override
		{
			if (R.Owner.GetIdentity() != Parts->Owner.GetIdentity())
				return TNativeAccessibleSourceAdapter::Resolve(S, R);
			auto Root = S.FragmentRootSource();
			if (!Root || !Root->Current())
				throw std::out_of_range("Grid retired.");
			if (!R.Part)
				return { Root, 0 };
			Parts->Cell(R.Part);
			return { TNativeAccessibilityAccess::GridChildSource(*Root, R), R.Part };
		}

		std::optional<TNativeAccessiblePresentationReference> HitTarget(
			const TNativeAccessiblePresentationSource& S, TAccessiblePartId Id, double X, double Y) const override
		{
			if (!Id && Parts->Owner)
			{
				auto& G = *Parts->Owner.Get();
				POINT P{ static_cast<LONG>(X), static_cast<LONG>(Y) };
				RECT Area{};
				ScreenToClient(G.GetHandle(), &P);
				GetClientRect(G.GetHandle(), &Area);
				if (PtInRect(&Area, P))
					if (auto Cell = Parts->Hit({ P.x, P.y }))
						return Resolve(S, Parts->Ref(Cell->Row, Cell->Col));
			}
			return TNativeAccessibleSourceAdapter::HitTarget(S, Id, X, Y);
		}

	protected:
		std::shared_ptr<PartsType> Parts;
	};

	// The part of a painted control whose client bounds contain a point.
	template<class Traits, class C>
	std::optional<TGridCoord> HitGridPart(const C& Control, TPixelPoint Point)
	{
		const POINT P{ Point.X, Point.Y };
		for (int Row = 0; Row < Traits::Rows(Control); ++Row)
		{
			for (int Col = 0; Col < Traits::Columns(Control); ++Col)
			{
				const auto Bounds = Traits::Bounds(Control, Row, Col);
				if (PtInRect(&Bounds, P))
					return TGridCoord{ Col, Row };
			}
		}
		return {};
	}

	// Peer of a painted control whose parts are laid out in rows and columns, such
	// as buttons, sections or color cells. Traits supply the geometry (Rows,
	// Columns, Revision, Bounds, Hit), the root role, and the read and operation of
	// one part.
	template<class C, class Traits>
	class TGridPartPeer final : public TWinControlAccessiblePeer
	{
		using TParts = TGridParts<C, Traits>;
		std::shared_ptr<TParts> Parts;

	public:
		explicit TGridPartPeer(C& Control)
			: TWinControlAccessiblePeer(Control, Traits::Role, Traits::Focusable, false)
			, Parts(std::make_shared<TParts>(Control))
		{
			TNativeAccessibleSourceConfiguration Config;
			Config.Owner = Parts->Owner;
			Config.Adapter = std::make_shared<TGridPartAdapter<TParts>>(Parts);
			TNativeAccessibilityAccess::SourceConfiguration(Control) = std::move(Config);
		}

		TAccessibleLookup FocusedPart(TAccessiblePartId) const override
		{
			return { true, {} };
		}

		TAccessibleLookup GridCell(TAccessiblePartId Id, int Row, int Column) const override
		{
			return Id ? TAccessibleLookup{} : TAccessibleLookup{ true, Parts->Ref(Row, Column) };
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			if (Id)
				(void)Parts->Cell(Id);
			auto Patterns = Id ? TAccessiblePatternSet{ TAccessiblePattern::Legacy } : TWinControlAccessiblePeer::GetPatterns(0);
			Traits::AddPatterns(*Parts->Owner.Get(), Id != 0, Patterns);
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
		{
			auto S = TWinControlAccessiblePeer::ReadState(0);
			auto& Control = *Parts->Owner.Get();
			if (!Id)
			{
				Traits::ReadRoot(Control, S);
				return S;
			}
			const auto Cell = Parts->Cell(Id);
			S.Value.clear();
			S.Description.clear();
			S.AccessKey.clear();
			S.Focusable = false;
			S.Focused = false;
			Traits::ReadPart(Control, Cell.Row, Cell.Col, S);
			auto Bounds = Traits::Bounds(Control, Cell.Row, Cell.Col);
			RECT Client{};
			RECT Visible{};
			GetClientRect(Control.GetHandle(), &Client);
			S.Offscreen = S.Offscreen || !IntersectRect(&Visible, &Bounds, &Client);
			S.Bounds = {};
			if (!S.Offscreen)
			{
				MapWindowPoints(Control.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Visible), 2);
				S.Bounds = { double(Visible.left), double(Visible.top), double(Visible.right - Visible.left), double(Visible.bottom - Visible.top) };
			}
			return S;
		}

		std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
		{
			if (Id)
			{
				(void)Parts->Cell(Id);
				return {};
			}
			auto& Control = *Parts->Owner.Get();
			std::vector<TAccessibleReference> Items;
			for (int Row = 0; Row < Traits::Rows(Control); ++Row)
			{
				for (int Col = 0; Col < Traits::Columns(Control); ++Col)
					Items.push_back(Parts->Ref(Row, Col));
			}
			return Items;
		}

		std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
		{
			if (!Id)
				return TWinControlAccessiblePeer::Parent(0);
			(void)Parts->Cell(Id);
			return TAccessibleReference{ Parts->Owner, 0 };
		}

		std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
		{
			if (Id)
			{
				(void)Parts->Cell(Id);
				return {};
			}
			auto Items = Children(0);
			std::erase_if(Items,
				[&](const auto& Item)
				{
					return !Read(Item.Part).Selected;
				});
			return Items;
		}

		void Execute(const TAccessibleRequest& Request) override
		{
			if (!Request.Part)
			{
				TWinControlAccessiblePeer::Execute(Request);
				return;
			}
			auto& Control = *Parts->Owner.Get();
			const auto Cell = Parts->Cell(Request.Part);
			if (Control.GetMode() != TCreationMode::Runtime || !TNativeAccessibilityAccess::InputAllowed(Control) || !Read(Request.Part).Enabled)
				throw std::logic_error("The accessible part cannot accept input.");
			Traits::Execute(Control, Cell.Row, Cell.Col, Request.Operation);
		}
	};
} // namespace Dcl::Detail
