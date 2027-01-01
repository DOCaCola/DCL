#pragma once
#include <dcl/windows_accessibility.hpp>
#include <dcl/windows_custom.hpp>
#include <array>
#include <algorithm>

namespace AccessibleReportTest
{
	using namespace Dcl;

	class TReportControl final : public TCustomControl
	{
	public:
		using TCustomControl::TCustomControl;
		static constexpr int Rows = 191, Columns = 15;
		TAccessiblePartId Grid{}, LastPart{};
		TAccessibleOperation LastOperation{};
		int ScrollCalls = 0;

	protected:
		std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
	};

	class TReportPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TReportPeer(TReportControl& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::Pane, true)
			, Control(C)
		{
			Header = NewPartId();
			C.Grid = NewPartId();
			for (auto& Member : Members)
				Member = NewPartId();
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			if (!Id)
				return TWinControlAccessiblePeer::GetPatterns(0);
			if (Id == Control.Grid)
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Grid, TAccessiblePattern::Scroll };
			if (Id != Header && Index(Id) % Stride)
				return { TAccessiblePattern::Legacy, TAccessiblePattern::GridItem, TAccessiblePattern::Value };
			return { TAccessiblePattern::Legacy };
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
		{
			if (!Id)
				return TWinControlAccessiblePeer::ReadState(0);
			TAccessibleSnapshot S;
			S.Enabled = S.Visible = true;
			if (Id == Header)
			{
				S.Role = TAccessibleRole::Header;
				S.Name = L"Header";
			}
			else if (Id == Control.Grid)
			{
				S.Role = TAccessibleRole::DataGrid;
				S.Name = L"Report";
				S.Focusable = true;
				S.Grid = TAccessibleGrid{ Control.Rows, Control.Columns };
				S.Scroll.emplace();
				S.Scroll->VerticalScrollable = true;
			}
			else
			{
				const auto I = Index(Id);
				if (!(I % Stride))
				{
					S.Role = TAccessibleRole::DataItem;
					S.Name = L"Row";
				}
				else
				{
					S.Role = TAccessibleRole::Text;
					S.Name = L"Column";
					S.Value = L"Cell value";
					S.ReadOnly = true;
					S.GridItem = TAccessibleGridItem{ Ref(Control.Grid), I / Stride, I % Stride - 1 };
				}
			}
			return S;
		}

		std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
		{
			if (!Id)
				return { Ref(Header), Ref(Control.Grid) };
			std::vector<TAccessibleReference> Result;
			if (Id == Control.Grid)
			{
				Result.reserve(Control.Rows);
				for (int R = 0; R < Control.Rows; ++R)
					Result.push_back(Ref(Members[R * Stride]));
			}
			else if (Id != Header)
			{
				const int I = Index(Id);
				if (!(I % Stride))
					for (int C = 1; C < Stride; ++C)
						Result.push_back(Ref(Members[I + C]));
			}
			return Result;
		}

		std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
		{
			if (!Id)
				return TWinControlAccessiblePeer::Parent(0);
			if (Id == Header || Id == Control.Grid)
				return Ref(0);
			const auto I = Index(Id);
			return Ref(I % Stride ? Members[I - I % Stride] : Control.Grid);
		}

		std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override
		{
			return {};
		}

		TAccessibleLookup FocusedPart(TAccessiblePartId) const override
		{
			return { true, {} };
		}

		void Execute(const TAccessibleRequest& Request) override
		{
			Control.LastOperation = Request.Operation;
			Control.LastPart = Request.Part;
			if (Request.Part == Control.Grid &&
				(Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent))
			{
				++Control.ScrollCalls;
				if (Request.Operation == TAccessibleOperation::SetScrollPercent)
				{
					switch (static_cast<int>(std::get<TAccessibleScrollPercent>(Request.Argument).Vertical))
					{
						case 97:
							throw std::invalid_argument("Unsupported scroll argument.");
						case 98:
							throw std::out_of_range("Requested part expired.");
						case 99:
							throw std::logic_error("Scroll rejected by report peer.");
					}
				}
				return;
			}
			if (Request.Part == Control.Grid && Request.Operation == TAccessibleOperation::FocusInternal)
			{
				TWinControlAccessiblePeer::Execute({ 0, Request.Operation, Request.Argument });
				return;
			}
			TWinControlAccessiblePeer::Execute(Request);
		}

	private:
		static constexpr int Stride = TReportControl::Columns + 1;
		TReportControl& Control;
		TAccessiblePartId Header{};
		std::array<TAccessiblePartId, TReportControl::Rows * Stride> Members{};

		TAccessibleReference Ref(TAccessiblePartId Id) const
		{
			return { TComponentRef<TComponent>(Control), Id };
		}

		int Index(TAccessiblePartId Id) const
		{
			const auto It = std::lower_bound(Members.begin(), Members.end(), Id);
			if (It == Members.end() || *It != Id)
				throw std::out_of_range("Unavailable report part.");
			return static_cast<int>(It - Members.begin());
		}
	};

	inline std::unique_ptr<TAccessiblePeer> TReportControl::CreateAccessibilityPeer()
	{
		return std::make_unique<TReportPeer>(*this);
	}
}
