#pragma once
#include <dcl/component.hpp>
#include <optional>
#include <array>
#include <algorithm>
#include <limits>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace Dcl
{
	class TWinControl;

	enum class TStatusBarPanelKind
	{
		Normal,
		Information,
		Warning,
		Error
	};
	enum class TStatusBarPanelBevel
	{
		Lowered,
		None,
		Raised
	};

	struct TStatusBarPanel
	{
		std::wstring Text = L"";
		int Width = -1;
		TStatusBarPanelKind Kind = TStatusBarPanelKind::Normal;
		TStatusBarPanelBevel Bevel = TStatusBarPanelBevel::Lowered;
		TComponentRef<TWinControl> Control{};

		bool operator==(const TStatusBarPanel& Other) const
		{
			return Text == Other.Text && Width == Other.Width && Kind == Other.Kind && Bevel == Other.Bevel &&
				Control.GetIdentity() == Other.Control.GetIdentity();
		}
	};

	struct TFormStatusBarPanel
	{
		std::string Text = "";
		int Width = -1;
		TStatusBarPanelKind Kind = TStatusBarPanelKind::Normal;
		TStatusBarPanelBevel Bevel = TStatusBarPanelBevel::Lowered;
		std::optional<std::string> Control{};
		bool operator==(const TFormStatusBarPanel&) const = default;
	};

	namespace StatusBarPanelHardBounds
	{
		inline constexpr std::size_t Count = 255;
	}

	namespace Detail
	{
		template<class Panel>
		void ValidateStatusBarPanelWidths(std::span<const Panel> Panels)
		{
			if (Panels.empty() || Panels.size() > StatusBarPanelHardBounds::Count)
				throw std::out_of_range("Status bar requires one to 255 panels.");
			std::int64_t Edge = 0;
			for (std::size_t I = 0; I < Panels.size(); ++I)
			{
				const auto& P = Panels[I];
				if (P.Kind < TStatusBarPanelKind::Normal || P.Kind > TStatusBarPanelKind::Error)
					throw std::invalid_argument("Unknown status panel kind.");
				if (P.Bevel < TStatusBarPanelBevel::Lowered || P.Bevel > TStatusBarPanelBevel::Raised)
					throw std::invalid_argument("Unknown status panel bevel.");
				if (P.Width < 0 && !(P.Width == -1 && I + 1 == Panels.size()))
					throw std::out_of_range("Only the last status panel may stretch.");
				if (P.Width >= 0)
					Edge += P.Width;
				if (Edge > std::numeric_limits<int>::max())
					throw std::out_of_range("Status panel edges overflow.");
			}
		}

		inline void ValidateStatusBarPanelText(std::wstring_view Text)
		{
			for (std::size_t I = 0; I < Text.size(); ++I)
			{
				const auto C = Text[I];
				if (!C || C == L'\r' || C == L'\n')
					throw std::invalid_argument("Status panel text requires single-line UTF-16.");
				if (C >= 0xd800 && C <= 0xdbff)
				{
					if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
						throw std::invalid_argument("Invalid status panel UTF-16.");
				}
				else if (C >= 0xdc00 && C <= 0xdfff)
					throw std::invalid_argument("Invalid status panel UTF-16.");
			}
		}
	}

	class TStatusBarPanelCollection
	{
	public:
		TStatusBarPanelCollection(const TStatusBarPanelCollection&) = default;
		TStatusBarPanelCollection& operator=(const TStatusBarPanelCollection&) = default;

		TStatusBarPanelCollection(TStatusBarPanelCollection&& Other) noexcept
			: Values_(Other.Values_)
		{
		}

		TStatusBarPanelCollection& operator=(TStatusBarPanelCollection&& Other) noexcept
		{
			Values_ = Other.Values_;
			return *this;
		}

		TStatusBarPanelCollection()
			: TStatusBarPanelCollection(std::array{ TStatusBarPanel{ L"", -1 } })
		{
		}

		explicit TStatusBarPanelCollection(std::span<const TStatusBarPanel> Panels)
		{
			Detail::ValidateStatusBarPanelWidths(Panels);
			for (const auto& P : Panels)
				Detail::ValidateStatusBarPanelText(P.Text);
			Values_ = std::make_shared<const std::vector<TStatusBarPanel>>(Panels.begin(), Panels.end());
		}

		std::span<const TStatusBarPanel> GetValues() const noexcept
		{
			return *Values_;
		}

		std::size_t GetCount() const noexcept
		{
			return Values_->size();
		}

		const TStatusBarPanel& GetPanel(std::size_t Index) const
		{
			return Values_->at(Index);
		}

		bool operator==(const TStatusBarPanelCollection& Other) const
		{
			return Values_ == Other.Values_ || *Values_ == *Other.Values_;
		}

	private:
		std::shared_ptr<const std::vector<TStatusBarPanel>> Values_;
	};

	class TFormStatusBarPanelCollection
	{
	public:
		TFormStatusBarPanelCollection(const TFormStatusBarPanelCollection&) = default;
		TFormStatusBarPanelCollection& operator=(const TFormStatusBarPanelCollection&) = default;

		TFormStatusBarPanelCollection(TFormStatusBarPanelCollection&& Other) noexcept
			: Values_(Other.Values_)
		{
		}

		TFormStatusBarPanelCollection& operator=(TFormStatusBarPanelCollection&& Other) noexcept
		{
			Values_ = Other.Values_;
			return *this;
		}

		TFormStatusBarPanelCollection()
			: TFormStatusBarPanelCollection(std::array{ TFormStatusBarPanel{ "", -1 } })
		{
		}

		explicit TFormStatusBarPanelCollection(std::span<const TFormStatusBarPanel> Panels)
		{
			Detail::ValidateStatusBarPanelWidths(Panels);
			Values_ = std::make_shared<const std::vector<TFormStatusBarPanel>>(Panels.begin(), Panels.end());
		}

		std::span<const TFormStatusBarPanel> GetValues() const noexcept
		{
			return *Values_;
		}

		std::size_t GetCount() const noexcept
		{
			return Values_->size();
		}

		const TFormStatusBarPanel& GetPanel(std::size_t Index) const
		{
			return Values_->at(Index);
		}

		template<class Mapper>
		void RemapControls(Mapper&& Map)
		{
			if (std::ranges::none_of(*Values_,
					[](const auto& Panel)
					{
						return Panel.Control.has_value();
					}))
				return;
			auto Updated = *Values_;
			for (auto& Panel : Updated)
				if (Panel.Control)
					Panel.Control = Map(*Panel.Control);
			Values_ = std::make_shared<const std::vector<TFormStatusBarPanel>>(std::move(Updated));
		}

		bool operator==(const TFormStatusBarPanelCollection& Other) const
		{
			return Values_ == Other.Values_ || *Values_ == *Other.Values_;
		}

	private:
		std::shared_ptr<const std::vector<TFormStatusBarPanel>> Values_;
	};
}
