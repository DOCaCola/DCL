#include "action_customization.hpp"
#include "../../form_files/file_bytes.hpp"
#include "../../persistence/value_conversion.hpp"
#include <unordered_set>
#include <json.hpp>

namespace Dcl::Detail
{
	namespace
	{
		using TJson = nlohmann::ordered_json;

		const auto& Array(const TJson& V)
		{
			return V.get_ref<const TJson::array_t&>();
		}

		TJson ParseCustomization(std::string_view Text)
		{
			std::vector<std::unordered_set<std::string>> Keys;
			return TJson::parse(Text,
				[&](int Depth, TJson::parse_event_t Event, TJson& Value)
				{
					if (static_cast<std::size_t>(Depth) > TFormLimits{}.JsonDepth)
						throw std::invalid_argument("Customized action tree is too deep.");
					if (Event == TJson::parse_event_t::object_start)
						Keys.emplace_back();
					else if (Event == TJson::parse_event_t::object_end)
						Keys.pop_back();
					else if (Event == TJson::parse_event_t::key && !Keys.back().insert(Value.get<std::string>()).second)
						throw std::invalid_argument("Duplicate action customization field: " + Value.get<std::string>());
					return true;
				});
		}

		void Fields(const TJson& V, std::initializer_list<const char*> Names)
		{
			if (!V.is_object() || V.size() != Names.size() ||
				!std::ranges::all_of(Names,
					[&](const char* K)
					{
						return V.contains(K);
					}))
				throw std::invalid_argument("Invalid action customization fields.");
		}

		void CopyItem(TActionClientItem& Out, const TActionClientItem& In)
		{
			TActionCustomization::SetUsage(Out, In.GetUsageCount(), In.GetLastSession());
			Out.Caption = In.GetCaption();
			Out.KeyTip = In.GetKeyTip();
			Out.Action = In.GetAction();
			Out.ImageIndex = In.GetImageIndex();
			Out.ShowCaption = In.GetShowCaption();
			Out.ShowGlyph = In.GetShowGlyph();
			Out.Visible = In.GetVisible();
			TActionCustomization::Clone(Out, In);
		}

		TBarCustomization CreateBar(TActionManager& M, TActionBarItem& Root)
		{
			return { TComponentRef<TActionBarItem>(Root), MakeComponent<TDisplayedActionBar>(M.GetConstructionContext(), M) };
		}

		TJson EncodeItems(const TActionClients& Root)
		{
			auto Items = TJson::array();
			for (std::size_t I = 0; I < Root.GetComponentCount(); ++I)
			{
				const auto& Item = Root.GetItem(I);
				const auto Action = Item.Action;
				if (Action.GetIdentity() && (!Action || Action.Get()->GetName().empty()))
					throw std::invalid_argument("Saving a customized item requires a named action.");
				Items.push_back({ { "action", Action ? Action.Get()->GetName() : std::string_view{} },
					{ "caption", std::get<std::string>(ConvertPropertyValue(std::wstring(Item.Caption))) },
					{ "keyTip", std::get<std::string>(ConvertPropertyValue(std::wstring(Item.KeyTip))) }, { "image", Item.ImageIndex },
					{ "showCaption", Item.ShowCaption }, { "showGlyph", Item.ShowGlyph }, { "visible", Item.Visible },
					{ "usageCount", Item.GetUsageCount() }, { "lastSession", Item.GetLastSession() }, { "items", EncodeItems(Item) } });
			}
			return Items;
		}

		int UsageNumber(const TJson& V, int Min, int Max)
		{
			if (!V.is_number_integer() || V < Min || V > Max)
				throw std::invalid_argument("Invalid action menu usage data.");
			return V.get<int>();
		}

		void DecodeItems(TActionClients& Parent, const TJson& Items, TActionList& Actions, int Session)
		{
			for (const auto& V : Array(Items))
			{
				Fields(V, { "action", "caption", "keyTip", "image", "showCaption", "showGlyph", "visible", "usageCount", "lastSession", "items" });
				auto& Item = Parent.AddItem();
				const auto Name = V.at("action").get<std::string>();
				if (!Name.empty())
				{
					auto* A = Actions.FindComponent(Name);
					if (!A || !A->GetClassIdentity().IsA(TAction::StaticIdentity()))
						throw std::invalid_argument("Unknown customized action: " + Name);
					Item.Action = TComponentRef<TAction>(static_cast<TAction&>(*A));
				}
				const auto& Caption = *Item.StaticClass().FindProperty("Caption");
				Item.Caption = std::get<std::wstring>(ConvertFormValue(V.at("caption").get<std::string>(), Caption));
				Item.KeyTip = std::get<std::wstring>(ConvertFormValue(V.at("keyTip").get<std::string>(), Caption));
				const auto& Image = V.at("image");
				if (!Image.is_number_integer() || Image < -1 || Image > INT_MAX)
					throw std::invalid_argument("Invalid customized action image index.");
				Item.ImageIndex = Image.get<int>();
				Item.ShowCaption = V.at("showCaption").get<bool>();
				Item.ShowGlyph = V.at("showGlyph").get<bool>();
				Item.Visible = V.at("visible").get<bool>();
				TActionCustomization::SetUsage(Item, UsageNumber(V.at("usageCount"), -1, INT_MAX), UsageNumber(V.at("lastSession"), 0, Session));
				DecodeItems(Item, V.at("items"), Actions, Session);
			}
		}
	} // namespace

	void TActionCustomization::Clone(TActionClients& Destination, const TActionClients& Source)
	{
		for (std::size_t I = 0; I < Source.GetComponentCount(); ++I)
			CopyItem(Destination.AddItem(), Source.GetItem(I));
	}

	TActionCustomization& TActionCustomization::Edit(TActionManager& M)
	{
		if (!M.Customization_)
			M.Customization_ = std::make_shared<TActionCustomization>();
		auto& S = *M.Customization_;
		std::erase_if(S.Bars,
			[&](const auto& E)
			{
				return !E.Authored || E.Authored.Get()->GetManager() != &M;
			});
		for (std::size_t I = 0; I < M.GetActionBarCount(); ++I)
		{
			auto& B = M.GetActionBar(I);
			if (Bar(B))
				continue;
			auto E = CreateBar(M, B);
			Clone(*E.Display, B);
			S.Bars.push_back(std::move(E));
		}
		return S;
	}

	TBarCustomization* TActionCustomization::Bar(TActionClients& Items)
	{
		auto* M = Items.GetManager();
		if (!M || !M->Customization_)
			return nullptr;
		auto* Root = &Items;
		while (auto* Owner = Root->GetOwner())
		{
			if (!Owner->GetClassIdentity().IsA(TActionClients::StaticIdentity()))
				break;
			Root = static_cast<TActionClients*>(Owner);
		}
		for (auto& E : M->Customization_->Bars)
			if (E.Authored.Get() == Root || E.Display.get() == Root)
				return &E;
		return nullptr;
	}

	TActionClients& TActionCustomization::Display(TActionClients& B)
	{
		if (auto* E = Bar(B); E && E->Authored.Get() == &B)
			return *E->Display;
		return B;
	}

	void TActionCustomization::Start(TActionManager& M)
	{
		if (M.GetMode() != TCreationMode::Runtime || M.FileName_.empty())
			return;
		if (std::filesystem::exists(M.FileName_))
			M.LoadFromFile(M.FileName_);
		M.SaveToFile(M.FileName_);
	}

	void TActionCustomization::RecordUse(TActionClientItem& Client)
	{
		auto& M = *Client.GetManager();
		for (TComponent* Current = &Client; Current && Current->GetClassIdentity().IsA(TActionClientItem::StaticIdentity());
			Current = Current->GetOwner())
		{
			auto* Item = static_cast<TActionClientItem*>(Current);
			if (Item->UsageCount_ >= 0 && Item->UsageCount_ < INT_MAX)
				++Item->UsageCount_;
			Item->LastSession_ = M.Session_;
		}
		if (!M.FileName_.empty())
			M.SaveToFile(M.FileName_);
	}

	void TActionCustomization::Save(TActionManager& M)
	{
		Refresh(M);
		if (!M.FileName_.empty())
			M.SaveToFile(M.FileName_);
	}

	bool TActionCustomization::Visible(const TCustomActionBar& BarControl)
	{
		auto Source = BarControl.GetActionBar();
		auto* E = Source ? Bar(*Source.Get()) : nullptr;
		return !E || E->Visible;
	}
} // namespace Dcl::Detail

namespace Dcl
{
	TActionClients& TActionManager::GetDisplayedBar(std::size_t Index) const
	{
		return Detail::TActionCustomization::Display(GetActionBar(Index));
	}

	void TActionManager::ResetActionBar(std::size_t Index)
	{
		CheckMutable();
		Detail::TActionCustomization::Edit(*this);
		auto& B = GetActionBar(Index);
		auto E = Detail::CreateBar(*this, B);
		Detail::TActionCustomization::Clone(*E.Display, B);
		const auto ResetUsage = [&](auto&& Self, TActionClients& Root) -> void
		{
			for (std::size_t I = 0; I < Root.GetComponentCount(); ++I)
			{
				auto& Item = Root.GetItem(I);
				Detail::TActionCustomization::SetUsage(Item, Item.GetUsageCount() == -1 ? -1 : 0, Session_);
				Self(Self, Item);
			}
		};
		ResetUsage(ResetUsage, *E.Display);
		*Detail::TActionCustomization::Bar(B) = std::move(E);
		Detail::TActionCustomization::Save(*this);
	}

	void TActionManager::SaveToFile(const std::filesystem::path& File) const
	{
		using namespace Detail;
		const auto* S = Customization_.get();
		auto Bars = TJson::object();
		for (std::size_t I = 0; I < GetActionBarCount(); ++I)
		{
			auto& B = GetActionBar(I);
			if (B.GetName().empty())
				throw std::invalid_argument("Saving customization requires named action bars.");
			auto* E = TActionCustomization::Bar(B);
			const auto Mode = E ? E->Captions : TBarCaptions::Selective;
			Bars[std::string(B.GetName())] = { { "visible", !E || E->Visible },
				{ "captions",
					Mode == TBarCaptions::All        ? "all"
						: Mode == TBarCaptions::None ? "none"
													 : "selective" },
				{ "items", EncodeItems(GetDisplayedBar(I)) } };
		}
		TJson Document = { { "format", "DCL.ActionBars" }, { "version", 2 }, { "sessionCount", Session_ }, { "largeIcons", S && S->LargeIcons },
			{ "showHints", !S || S->ShowHints }, { "shortcutHints", !S || S->ShortcutHints }, { "bars", std::move(Bars) } };
		WriteFileBytes(File, Document.dump(2));
	}

	void TActionManager::LoadFromFile(const std::filesystem::path& File)
	{
		using namespace Detail;
		CheckMutable();
		const auto J = ParseCustomization(ReadFileBytes(File, TFormLimits{}.InputBytes));
		Fields(J, { "format", "version", "sessionCount", "largeIcons", "showHints", "shortcutHints", "bars" });
		if (J.at("format") != "DCL.ActionBars" || !J.at("version").is_number_integer() || J.at("version") != 2 || !J.at("bars").is_object())
			throw std::invalid_argument("Invalid action customization document.");
		const auto StoredSession = UsageNumber(J.at("sessionCount"), 0, INT_MAX);
		if (!SessionLoaded_ && StoredSession == INT_MAX)
			throw std::overflow_error("Action manager session count exhausted.");
		auto Next = std::make_shared<TActionCustomization>();
		Next->LargeIcons = J.at("largeIcons").get<bool>();
		Next->ShowHints = J.at("showHints").get<bool>();
		Next->ShortcutHints = J.at("shortcutHints").get<bool>();
		for (const auto& [BarName, V] : J.at("bars").items())
		{
			auto* B = FindComponent(BarName);
			if (!B || !B->GetClassIdentity().IsA(TActionBarItem::StaticIdentity()))
				throw std::invalid_argument("Unknown customized action bar: " + BarName);
			Fields(V, { "visible", "captions", "items" });
			auto E = CreateBar(*this, static_cast<TActionBarItem&>(*B));
			E.Visible = V.at("visible").get<bool>();
			const auto Captions = V.at("captions").get<std::string>();
			if (Captions == "all")
				E.Captions = TBarCaptions::All;
			else if (Captions == "none")
				E.Captions = TBarCaptions::None;
			else if (Captions != "selective")
				throw std::invalid_argument("Invalid action bar caption option.");
			DecodeItems(*E.Display, V.at("items"), EffectiveActions(), StoredSession);
			Next->Bars.push_back(std::move(E));
		}
		Session_ = SessionLoaded_ ? std::max(Session_, StoredSession) : StoredSession + 1;
		SessionLoaded_ = true;
		Customization_.swap(Next);
		TActionCustomization::Refresh(*this);
	}
} // namespace Dcl
