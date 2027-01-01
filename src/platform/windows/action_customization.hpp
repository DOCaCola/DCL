#pragma once
#include <dcl/windows_action_bands.hpp>

namespace Dcl::Detail
{
	enum class TBarCaptions
	{
		Selective,
		All,
		None
	};

	class TDisplayedActionBar final : public TActionBarItem
	{
	public:
		TDisplayedActionBar(TConstructionKey Key, TActionManager& Manager)
			: TActionBarItem(Key)
			, Source(Manager)
		{
		}

		TActionManager* GetManager() const override
		{
			return Source.Get();
		}

		TComponentRef<TActionManager> Source;
	};

	struct TBarCustomization
	{
		TComponentRef<TActionBarItem> Authored;
		TComponentPtr<TDisplayedActionBar> Display;
		bool Visible = true;
		TBarCaptions Captions = TBarCaptions::Selective;
	};

	struct TActionCustomization
	{
		std::vector<TBarCustomization> Bars;
		bool LargeIcons = false;
		bool ShowHints = true;
		bool ShortcutHints = true;
		static TActionCustomization& Edit(TActionManager&);

		static TActionCustomization* Find(const TActionManager& M)
		{
			return M.Customization_.get();
		}

		static TBarCustomization* Bar(TActionClients&);
		static TActionClients& Display(TActionClients&);
		static void Start(TActionManager&);
		static void RecordUse(TActionClientItem&);

		static void NewItem(TActionClientItem& Item)
		{
			if (auto* M = Item.GetManager())
				Item.LastSession_ = M->Session_;
		}

		static void SetUsage(TActionClientItem& Item, int Count, int Session)
		{
			Item.UsageCount_ = Count;
			Item.LastSession_ = Session;
		}

		static void Save(TActionManager&);
		static void Refresh(TActionManager&);
		static bool Visible(const TCustomActionBar&);
		static void Clone(TActionClients& Destination, const TActionClients& Source);
	};
} // namespace Dcl::Detail
