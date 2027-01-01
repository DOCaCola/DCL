#include "editing_state.hpp"
#include "../../src/persistence/module_reference.hpp"
#include "../../src/persistence/opaque_form_access.hpp"
#include "tab_order.hpp"
#include "../../src/core/anchored_geometry.hpp"
#include "editing_eligibility.hpp"
#include "../../src/persistence/value_conversion.hpp"
#include <dcl/windows.hpp>
#include <dcl/windows_menus.hpp>
#include <algorithm>
#include <limits>

namespace Dcl
{
	namespace
	{
		TFormNode& Node(TFormDocument& Document, std::string_view Id)
		{
			for (auto& Entry : Document.GetData().Nodes)
			{
				if (Entry.Id == Id)
				{
					return Entry;
				}
			}
			throw std::invalid_argument("Unknown document ID.");
		}

		bool HasId(const TFormDocument& Document, std::string_view Id)
		{
			for (const auto& Entry : Document.GetData().Nodes)
			{
				if (Entry.Id == Id)
				{
					return true;
				}
			}
			return false;
		}

		TFormValue& GroupProperty(TFormNode& Node, std::string_view Name)
		{
			const auto P = std::find_if(Node.Properties.begin(), Node.Properties.end(),
				[&](const auto& Property)
				{
					return Property.Name == Name;
				});
			if (P == Node.Properties.end())
				throw std::invalid_argument("Sibling property is missing.");
			return P->Value;
		}

		void EditSpeedGroup(TFormDocument& Document, const TFormClassCatalog& Catalog, TFormNode& Target, const TClassDescriptor& Type,
			std::span<const TFormProperty> Patch)
		{
			if (!Target.Parent.Id)
				return;
			const auto* Speed = Catalog.Find("TSpeedButton");
			if (!Speed || !Type.IsA(Speed->GetIdentity()))
				return;
			const auto Supplied = [&](std::string_view Name)
			{
				return std::any_of(Patch.begin(), Patch.end(),
					[&](const auto& P)
					{
						return P.Name == Name;
					});
			};
			const bool Policy = Supplied("AllowAllUp");
			const bool Select = Supplied("Down") || Supplied("GroupIndex");
			if (!Policy && !Select)
				return;
			const auto Group = std::get<std::int64_t>(GroupProperty(Target, "GroupIndex"));
			if (!Group)
				return;
			const bool Down = std::get<bool>(GroupProperty(Target, "Down"));
			const auto& Action = std::get<TDocumentReference>(GroupProperty(Target, "Action"));
			const bool Effective = Action.Id ? std::get<bool>(GroupProperty(Node(Document, *Action.Id), "Checked")) : Down;
			for (auto& Peer : Document.GetData().Nodes)
			{
				if (&Peer == &Target || Peer.Opaque || Peer.Parent != Target.Parent)
					continue;
				const auto* PeerType = Catalog.Find(Peer.Class);
				if (!PeerType || !PeerType->IsA(Speed->GetIdentity()) || std::get<std::int64_t>(GroupProperty(Peer, "GroupIndex")) != Group)
					continue;
				if (Policy)
					GroupProperty(Peer, "AllowAllUp") = GroupProperty(Target, "AllowAllUp");
				if (Select && (Down || Effective))
					GroupProperty(Peer, "Down") = false;
			}
		}

		void EditCommandSiblings(TFormDocument& Document, const TFormClassCatalog& Catalog, TFormNode& Target, const TClassDescriptor& Type,
			std::span<const TFormProperty> Patch, const std::vector<TFormProperty>& Before)
		{
			const bool Menu = Type.IsA(TMenuItem::StaticIdentity());
			if (!Menu && !Type.IsA(TAction::StaticIdentity()))
				return;
			const auto Supplied = [&](std::string_view Name)
			{
				return std::ranges::find(Patch, Name, &TFormProperty::Name) != Patch.end();
			};
			const bool Default = Menu && Supplied("Default") && std::get<bool>(GroupProperty(Target, "Default"));
			const auto Group = std::get<std::int64_t>(GroupProperty(Target, "GroupIndex"));
			const bool Select = (Supplied("Checked") || Supplied("GroupIndex") || (Menu && Supplied("RadioItem"))) &&
				std::get<bool>(GroupProperty(Target, "Checked")) && (Menu ? std::get<bool>(GroupProperty(Target, "RadioItem")) : Group != 0);
			if (!Default && !Select)
				return;
			const bool MovingCheckedAction = !Menu && std::get<bool>(std::ranges::find(Before, "Checked", &TFormProperty::Name)->Value) &&
				std::get<std::int64_t>(std::ranges::find(Before, "GroupIndex", &TFormProperty::Name)->Value) != Group;
			for (const auto& Owner : Document.GetData().Nodes)
			{
				if (std::ranges::find(Owner.Components, Target.Id) == Owner.Components.end())
					continue;
				for (const auto& Id : Owner.Components)
				{
					auto& Peer = Node(Document, Id);
					if (Id == Target.Id || Peer.Opaque)
						continue;
					const auto* PeerType = Catalog.Find(Peer.Class);
					if (!PeerType || !PeerType->IsA(Menu ? TMenuItem::StaticIdentity() : TAction::StaticIdentity()))
						continue;
					if (Default)
						GroupProperty(Peer, "Default") = false;
					if (Select && std::get<std::int64_t>(GroupProperty(Peer, "GroupIndex")) == Group &&
						(!Menu || std::get<bool>(GroupProperty(Peer, "RadioItem"))) && std::get<bool>(GroupProperty(Peer, "Checked")))
						GroupProperty(MovingCheckedAction ? Target : Peer, "Checked") = false;
				}
				break;
			}
		}

		std::optional<TLogicalSize> ContainerSize(const TControlGeometry& Geometry)
		{
			if (const auto* F = std::get_if<TFormGeometry>(&Geometry))
				return F->ClientSize;
			if (const auto* C = std::get_if<TChildGeometry>(&Geometry); C && C->Width && C->Height)
				return TLogicalSize{ *C->Width, *C->Height };
			return {};
		}

		void ResizeAnchoredChildren(
			TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormNode& Parent, TLogicalSize Before, TLogicalSize After)
		{
			if (Before == After)
				return;
			const auto* Type = Catalog.Find(Parent.Class);
			for (const auto Name : { "TFlowPanel", "TGridPanel", "TControlBar", "TCoolBar", "TStatusBar", "TCategoryPanelGroup" })
			{
				const auto* Managed = Catalog.Find(Name);
				if (Managed && Type && Type->IsA(Managed->GetIdentity()))
					return;
			}
			for (auto& Child : Document.GetData().Nodes)
			{
				if (Child.Opaque || Child.Parent.Id != Parent.Id)
					continue;
				const auto& ChildType = Detail::RequireEditingClass(Catalog, Child, "resize anchored children");
				const auto I = std::ranges::find(Child.Properties, "Geometry", &TFormProperty::Name);
				if (I == Child.Properties.end())
					continue;
				auto& Geometry = std::get<TControlGeometry>(I->Value);
				auto* Bounds = std::get_if<TChildGeometry>(&Geometry);
				if (!Bounds)
					continue;
				const auto OldSize = ContainerSize(Geometry);
				const auto Align = static_cast<TAlign>(Detail::LayoutInteger(Child, ChildType, "Align"));
				if (Align == TAlign::None)
				{
					const auto Anchors = static_cast<unsigned>(Detail::LayoutInteger(Child, ChildType, "Anchors"));
					if (Anchors == 3 || !ChildType.FindProperty("Anchors"))
						continue;
					*Bounds = Detail::AnchorGeometry(*Bounds, Anchors, Before, After);
					if (Bounds->Width && (Anchors & 5) == 5)
					{
						const int Max = static_cast<int>(Detail::LayoutInteger(Child, ChildType, "MaxWidth"));
						Bounds->Width =
							std::clamp(*Bounds->Width, static_cast<int>(Detail::LayoutInteger(Child, ChildType, "MinWidth")), Max ? Max : INT_MAX);
					}
					if (Bounds->Height && (Anchors & 10) == 10)
					{
						const int Max = static_cast<int>(Detail::LayoutInteger(Child, ChildType, "MaxHeight"));
						Bounds->Height =
							std::clamp(*Bounds->Height, static_cast<int>(Detail::LayoutInteger(Child, ChildType, "MinHeight")), Max ? Max : INT_MAX);
					}
					if (OldSize)
						ResizeAnchoredChildren(Document, Catalog, Child, *OldSize, *ContainerSize(Geometry));
				}
				else
				{
					auto OldClient = Before, NewClient = After;
					if (Align == TAlign::Top || Align == TAlign::Bottom)
						OldClient.Height = NewClient.Height = Bounds->Height.value_or(0);
					if (Align == TAlign::Left || Align == TAlign::Right)
						OldClient.Width = NewClient.Width = Bounds->Width.value_or(0);
					ResizeAnchoredChildren(Document, Catalog, Child, OldClient, NewClient);
				}
			}
		}

		void CheckGeneration(std::uint64_t Generation)
		{
			if (Generation == (std::numeric_limits<std::uint64_t>::max)())
			{
				throw std::overflow_error("Editing generation exhausted.");
			}
		}

		void ChangeEvent(Detail::TDocumentEditStorage& Edit, std::string_view Id, std::string_view Event, std::string_view Symbol, bool Clear)
		{
			Edit.Usable = false;
			auto& Target = Node(Edit.Document, Id);
			if (!Detail::RequireEditingClass(Edit.Context->Catalog, Target, "edit events").FindEvent(Event))
			{
				throw std::invalid_argument("Unknown event.");
			}
			if (!Clear && Symbol.empty())
			{
				throw std::invalid_argument("Event symbol must be nonempty.");
			}
			std::vector<TFormEvent> Prepared(0);
			Prepared.reserve(Target.Events.size() + (Clear ? 0 : 1));
			for (const auto& Existing : Target.Events)
			{
				if (Existing.Name != Event)
				{
					Prepared.emplace_back(Existing);
				}
			}
			if (!Clear)
			{
				Prepared.emplace_back(Event, Symbol);
			}
			Target.Events.swap(Prepared);
			Edit.Usable = true;
		}
	}

	Detail::TEditingSessionStorage::TEditingSessionStorage(
		const TFormDocument& Document, const TFormClassCatalog& Catalog, const TEditingSessionOptions& Options)
		: Context(std::make_shared<const TEditingContext>(Catalog, Options.Limits, Options.DocumentPolicy))
		, Current(std::make_shared<const TFormDocument>(NormalizeForm(Document, Catalog, Options.Limits, Options.DocumentPolicy)))
		, Saved(std::make_shared<TSavedDocumentSlot>())
		, History(0)
		, HistoryLimit(Options.HistoryLimit)
	{
		if (HistoryLimit == 0)
		{
			throw std::invalid_argument("History limit must be positive.");
		}
		auto Initial = std::make_shared<TSelectionData>();
		Initial->Ids.emplace_back(Current->GetData().Root);
		Selection = std::move(Initial);
		if (Options.InitiallySaved)
		{
			Saved->Document = Current;
		}
		auto Reservations = std::make_shared<std::vector<std::string>>(0);
		Reservations->reserve(Current->GetData().Nodes.size());
		for (const auto& Entry : Current->GetData().Nodes)
		{
			Reservations->emplace_back(Entry.Id);
		}
		ReservedIds = std::move(Reservations);
	}

	TDocumentSnapshot::TDocumentSnapshot(
		std::shared_ptr<const Detail::TEditingIdentity> Identity, std::shared_ptr<const TFormDocument> Document) noexcept
		: Identity_(std::move(Identity))
		, Document_(std::move(Document))
	{
	}

	TDocumentSnapshot::operator bool() const noexcept
	{
		return static_cast<bool>(Document_);
	}

	const TFormDocument& TDocumentSnapshot::GetDocument() const
	{
		if (!Document_)
		{
			throw std::logic_error("Document snapshot is empty.");
		}
		return *Document_;
	}

	TDocumentEdit::TDocumentEdit(std::unique_ptr<Detail::TDocumentEditStorage> Storage) noexcept
		: Storage_(std::move(Storage))
	{
	}

	TDocumentEdit::~TDocumentEdit() = default;
	TDocumentEdit::TDocumentEdit(TDocumentEdit&&) noexcept = default;
	TDocumentEdit& TDocumentEdit::operator=(TDocumentEdit&&) noexcept = default;

	bool TDocumentEdit::IsUsable() const noexcept
	{
		return Storage_ && Storage_->Usable;
	}

	const TFormDocument& TDocumentEdit::GetDocument() const
	{
		if (!IsUsable())
			throw std::logic_error("Document draft is empty or unusable.");
		return Storage_->Document;
	}

	namespace
	{
		void CurrentDraft(const Detail::TDocumentEditStorage& Draft)
		{
			const auto Epoch = Draft.Epoch.lock();
			if (!Epoch || !Epoch->Alive || Epoch->Generation != Draft.Generation)
				throw std::logic_error("Document draft is stale.");
		}
	}

	TDocumentEdit TDocumentEdit::Fork() const
	{
		(void)GetDocument();
		CurrentDraft(*Storage_);
		return TDocumentEdit(std::make_unique<Detail::TDocumentEditStorage>(*Storage_));
	}

	TFormDocument TDocumentEdit::Validate() const
	{
		(void)GetDocument();
		CurrentDraft(*Storage_);
		auto Result = NormalizeForm(Storage_->Document, Storage_->Context->Catalog, Storage_->Context->Limits, Storage_->Context->Policy);
		if (Storage_->ResultSelection)
			for (const auto& Id : Storage_->ResultSelection->Ids)
				if (!HasId(Result, Id))
					throw std::invalid_argument("Unknown result selection ID.");
		CurrentDraft(*Storage_);
		return Result;
	}

	Detail::TDocumentEditStorage& TDocumentEdit::GetStorage()
	{
		if (!IsUsable())
		{
			throw std::logic_error("Document draft is empty or unusable.");
		}
		return *Storage_;
	}

	void TDocumentEdit::SetProperties(std::string_view Id, std::span<const TFormProperty> Patch)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		auto& Target = Node(Edit.Document, Id);
		(void)Detail::RequireEditingClass(Edit.Context->Catalog, Target, "edit properties");
		const auto& Type = Edit.Context->Catalog.PropertyClass(Edit.Document.GetData(), Target);
		for (std::size_t I = 0; I < Patch.size(); ++I)
		{
			const auto* Property = Type.FindProperty(Patch[I].Name);
			if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
			{
				throw std::invalid_argument("Patch requires a writable persistent property.");
			}
			for (std::size_t J = 0; J < I; ++J)
			{
				if (Patch[J].Name == Patch[I].Name)
				{
					throw std::invalid_argument("Duplicate patch key.");
				}
			}
		}
		std::vector<TPropertyAssignment> Current(0), Changes(0);
		Current.reserve(Target.Properties.size());
		Changes.reserve(Patch.size());
		for (const auto& Value : Target.Properties)
		{
			const auto Converted = Detail::ConvertFormValue(Value.Value, *Type.FindProperty(Value.Name));
			Current.emplace_back(Value.Name, Converted);
		}
		for (const auto& Value : Patch)
		{
			const auto Converted = Detail::ConvertFormValue(Value.Value, *Type.FindProperty(Value.Name));
			Changes.emplace_back(Value.Name, Converted);
		}
		for (const auto [MinName, MaxName] : { std::pair{ "MinWidth", "MaxWidth" }, std::pair{ "MinHeight", "MaxHeight" } })
		{
			if (!Type.FindProperty(MinName) || !Type.FindProperty(MaxName))
				continue;
			const auto Min = std::ranges::find(Changes, MinName, &TPropertyAssignment::Name);
			const auto Max = std::ranges::find(Changes, MaxName, &TPropertyAssignment::Name);
			if ((Min == Changes.end()) == (Max == Changes.end()))
				continue;
			const auto Low = Min == Changes.end() ? Detail::LayoutInteger(Target, Type, MinName) : std::get<std::int64_t>(Min->Value);
			const auto High = Max == Changes.end() ? Detail::LayoutInteger(Target, Type, MaxName) : std::get<std::int64_t>(Max->Value);
			if (High > 0 && Low > High)
				Changes.emplace_back(Min == Changes.end() ? MinName : MaxName, Min == Changes.end() ? High : Low);
		}
		const auto Values = Type.PreparePersistentPatch(Current, Changes);
		std::vector<TFormProperty> Prepared(0);
		Prepared.reserve(Values.GetValues().size());
		for (const auto& Existing : Target.Properties)
		{
			const auto Found = std::find_if(Patch.begin(), Patch.end(),
				[&](const auto& Value)
				{
					return Value.Name == Existing.Name;
				});
			if (Type.FindProperty(Existing.Name)->GetKind() == TValueKind::ComponentReference ||
				std::holds_alternative<TFormStatusBarPanelCollection>(Existing.Value))
				Prepared.emplace_back(Found == Patch.end() ? Existing : *Found);
			else
				Prepared.emplace_back(Existing.Name, Detail::ConvertPropertyValue(Values.Get(Existing.Name)));
		}
		const auto OldGeometry = std::ranges::find(Target.Properties, "Geometry", &TFormProperty::Name);
		const auto NewGeometry = std::ranges::find(Prepared, "Geometry", &TFormProperty::Name);
		if (OldGeometry != Target.Properties.end() && NewGeometry != Prepared.end() && std::holds_alternative<TControlGeometry>(OldGeometry->Value) &&
			OldGeometry->Value != NewGeometry->Value)
		{
			const auto Before = ContainerSize(std::get<TControlGeometry>(OldGeometry->Value));
			const auto After = ContainerSize(std::get<TControlGeometry>(NewGeometry->Value));
			if (Before && After)
				ResizeAnchoredChildren(Edit.Document, Edit.Context->Catalog, Target, *Before, *After);
		}
		Target.Properties.swap(Prepared);
		if (std::ranges::find(Patch, "TabOrder", &TFormProperty::Name) != Patch.end() && Detail::HasTabOrder(Edit.Context->Catalog, Target))
			Detail::MoveTabEntry(Edit.Document.GetData(), Edit.Context->Catalog, Target, Detail::TabOrderField(Target));
		if (Edit.EditingPeerProperties)
		{
			EditSpeedGroup(Edit.Document, Edit.Context->Catalog, Target, Type, Patch);
			EditCommandSiblings(Edit.Document, Edit.Context->Catalog, Target, Type, Patch, Prepared);
		}
		Edit.Usable = true;
	}

	void TDocumentEdit::SetResultSelection(std::span<const std::string_view> Ids)
	{
		auto& Draft = GetStorage();
		Draft.Usable = false;
		auto Selection = std::make_shared<Detail::TSelectionData>();
		Selection->Ids.reserve(Ids.size());
		for (const auto Id : Ids)
			Selection->Ids.emplace_back(Id);
		Draft.ResultSelection = std::move(Selection);
		Draft.Usable = true;
	}

	void TDocumentEdit::AddModule(std::string_view RelativeFile, TFormModuleSource Source)
	{
		auto& Data = GetStorage().Document.GetData();
		if (!Source.Definition || Source.Definition->GetData().Nodes.empty() || Source.Definition->GetData().Nodes.front().Class != "TDataModule")
			throw std::invalid_argument("Choose a data module file.");
		const auto& Name = Source.Definition->GetData().Nodes.front().Name;
		if (Name == Data.Nodes.front().Name)
			throw std::invalid_argument("A module cannot have the same name as this document.");
		Data.Modules.insert_or_assign(Name, std::string(RelativeFile));
		Data.ModuleSources.insert_or_assign(Name, std::move(Source));
	}

	void TDocumentEdit::RemoveModule(std::string_view Name)
	{
		auto& Data = GetStorage().Document.GetData();
		const auto Found = Data.Modules.find(std::string(Name));
		if (Found == Data.Modules.end())
			throw std::invalid_argument("This document does not use the requested data module.");
		std::string Users;
		for (const auto& Item : Data.Nodes)
		{
			const auto Report = [&](std::string_view Property)
			{
				if (!Users.empty())
					Users += ", ";
				Users += (Item.Name.empty() ? Item.Id : Item.Name) + "." + std::string(Property);
			};
			for (const auto& P : Item.Properties)
				if (const auto* Ref = std::get_if<TDocumentReference>(&P.Value);
					Ref && Ref->Module == Name && !Detail::InheritsReference(Data, Item, P.Name, *Ref))
					Report(P.Name);
			// A placeholder's properties are read-only, so all of its inherited links belong to the frame.
			if (Item.Opaque && Item.InheritedFrom.empty())
				for (const auto& [Module, Property] : Detail::TOpaqueFormAccess::Get(*Item.Opaque).ModuleProperties)
					if (Module == Name)
						Report(Property);
		}
		if (!Users.empty())
			throw std::invalid_argument("Cannot remove " + Found->first + ". Still referenced by " + Users + ".");
		Data.ModuleSources.erase(Found->first);
		Data.Modules.erase(Found);
		// A linked frame also keeps the sources of its own imports.
		for (const auto& Item : Data.Nodes)
			if (Item.Frame)
			{
				const auto& Sources = Item.Frame->Definition->GetData().ModuleSources;
				Data.ModuleSources.insert(Sources.begin(), Sources.end());
			}
	}

	void TDocumentEdit::SetFrameDefinition(std::string_view Id, const std::filesystem::path& Source, std::string_view RelativeFile,
		const TFormDocument& Definition, TLogicalPoint Position)
	{
		auto& Edit = GetStorage();
		auto& Instance = Node(Edit.Document, Id);
		auto Properties = Instance.Properties;
		const auto& Type = *Edit.Context->Catalog.Find(Instance.Class);
		std::erase_if(Properties,
			[&](const auto& P)
			{
				return P.Name != "TabOrder" && Type.FindProperty(P.Name) != nullptr;
			});
		const auto& Base = Definition.GetData().Nodes.front();
		const auto Geometry = std::ranges::find(Base.Properties, "Geometry", &TFormProperty::Name);
		auto Bounds = std::get<TChildGeometry>(std::get<TControlGeometry>(Geometry->Value));
		Bounds.Position = Position;
		Properties.emplace_back("Geometry", TControlGeometry{ Bounds });
		Instance.Properties.swap(Properties);
		ApplyFrameDefinition(Edit.Document, Id, RelativeFile, Definition, Edit.Context->Limits);
		Node(Edit.Document, Id).Frame->SourcePath = Source;
		Edit.Document.GetData().ModuleSources.insert(Definition.GetData().ModuleSources.begin(), Definition.GetData().ModuleSources.end());
	}

	void TDocumentEdit::RevertFrameValue(std::string_view Id, std::string_view Key, bool Event)
	{
		auto& Edit = GetStorage();
		auto& Target = Node(Edit.Document, Id);
		const auto Base = InheritedFrameValues(Edit.Document.GetData(), Target);
		if (!Base)
			throw std::invalid_argument("The selected component has no frame ancestor.");
		if (Event)
		{
			std::erase_if(Target.Events,
				[&](const auto& E)
				{
					return E.Name == Key;
				});
			const auto It = std::ranges::find(Base->Events, Key, &TFormEvent::Name);
			if (It != Base->Events.end())
				Target.Events.emplace_back(*It);
		}
		else
		{
			const auto It = std::ranges::find(Base->Properties, Key, &TFormProperty::Name);
			if (It == Base->Properties.end())
				throw std::invalid_argument("Property is not inherited from this frame.");
			SetProperties(Id, std::span(&*It, 1));
		}
	}

	void TDocumentEdit::Rename(std::string_view Id, std::string_view Name)
	{
		auto& Edit = GetStorage();
		Edit.Usable = false;
		auto& Target = Node(Edit.Document, Id);
		if (!Target.InheritedFrom.empty())
			throw std::invalid_argument("Rename inherited components in their frame definition.");
		Target.Name.assign(Name);
		Edit.Usable = true;
	}

	void TDocumentEdit::SetEventSymbol(std::string_view Id, std::string_view Event, std::string_view Symbol)
	{
		ChangeEvent(GetStorage(), Id, Event, Symbol, false);
	}

	void TDocumentEdit::ClearEvent(std::string_view Id, std::string_view Event)
	{
		ChangeEvent(GetStorage(), Id, Event, {}, true);
	}

	TPreparedSavedMarker::TPreparedSavedMarker(
		std::shared_ptr<Detail::TSavedDocumentSlot> Slot, std::shared_ptr<const TFormDocument> Document) noexcept
		: Slot_(std::move(Slot))
		, Document_(std::move(Document))
	{
	}

	void TPreparedSavedMarker::Publish() const noexcept
	{
		Slot_->Document = Document_;
	}

	TEditingSubscription::TEditingSubscription(std::shared_ptr<Detail::TEditingObserverSlot> Slot) noexcept
		: Slot_(std::move(Slot))
	{
	}

	TEditingSubscription::~TEditingSubscription()
	{
		Reset();
	}

	TEditingSubscription::TEditingSubscription(TEditingSubscription&& Other) noexcept
		: Slot_(std::move(Other.Slot_))
	{
	}

	TEditingSubscription& TEditingSubscription::operator=(TEditingSubscription&& Other) noexcept
	{
		if (this != &Other)
		{
			Reset();
			Slot_ = std::move(Other.Slot_);
		}
		return *this;
	}

	void TEditingSubscription::Reset() noexcept
	{
		if (Slot_)
			Slot_->Active = false;
		Slot_.reset();
	}

	TEditingSubscription TEditingSession::Observe(void* Receiver, TEditingListener Listener)
	{
		if (!Listener)
			throw std::invalid_argument("Editing listener is empty.");
		auto Slot = std::make_shared<Detail::TEditingObserverSlot>(Receiver, Listener);
		auto& Entries = Storage_->Observers;
		if (!Storage_->Notifying)
			std::erase_if(Entries,
				[](const auto& Entry)
				{
					return !Entry->Active;
				});
		Entries.push_back(Slot);
		return TEditingSubscription(std::move(Slot));
	}

	TEditingSession::TEditingSession(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TEditingSessionOptions& Options)
		: Storage_(std::make_unique<Detail::TEditingSessionStorage>(Document, Catalog, Options))
	{
	}

	TEditingSession::~TEditingSession() = default;

	TDocumentSnapshot TEditingSession::GetSnapshot() const noexcept
	{
		return TDocumentSnapshot(Storage_->Context->Identity, Storage_->Current);
	}

	TFormDocumentPolicy TEditingSession::GetDocumentPolicy() const noexcept
	{
		return Storage_->Context->Policy;
	}

	std::uint64_t TEditingSession::GetContentRevision() const noexcept
	{
		return Storage_->Generation;
	}

	std::span<const std::string> TEditingSession::GetSelection() const noexcept
	{
		return Storage_->Selection->Ids;
	}

	void TEditingSession::Select(std::span<const std::string_view> Ids)
	{
		Storage_->CheckMutation();
		auto Prepared = std::make_shared<Detail::TSelectionData>();
		Prepared->Ids.reserve(Ids.size());
		for (std::size_t I = 0; I < Ids.size(); ++I)
		{
			if (!HasId(*Storage_->Current, Ids[I]))
			{
				throw std::invalid_argument("Unknown selection ID.");
			}
			for (std::size_t J = 0; J < I; ++J)
			{
				if (Ids[I] == Ids[J])
				{
					throw std::invalid_argument("Duplicate selection ID.");
				}
			}
			Prepared->Ids.emplace_back(Ids[I]);
		}
		if (Prepared->Ids == Storage_->Selection->Ids)
			return;
		CheckGeneration(Storage_->SelectionRevision);
		Storage_->Selection = std::move(Prepared);
		++Storage_->SelectionRevision;
		Storage_->Notify(false, true, {});
	}

	TDocumentEdit TEditingSession::BeginEdit(std::string_view Label) const
	{
		return TDocumentEdit(std::make_unique<Detail::TDocumentEditStorage>(*Storage_, Label));
	}

	bool TEditingSession::Commit(TDocumentEdit&& Edit)
	{
		Storage_->CheckMutation();
		auto& Draft = Edit.GetStorage();
		auto& State = *Storage_;
		if (Draft.Context->Identity != State.Context->Identity)
		{
			throw std::invalid_argument("Draft belongs to another editing session.");
		}
		if (Draft.Generation != State.Generation)
		{
			throw std::logic_error("Document draft is stale.");
		}
		auto Normalized = NormalizeForm(Draft.Document, State.Context->Catalog, State.Context->Limits, State.Context->Policy);
		if (Draft.ResultSelection)
		{
			const auto& Ids = Draft.ResultSelection->Ids;
			for (std::size_t I = 0; I < Ids.size(); ++I)
			{
				if (!HasId(Normalized, Ids[I]))
					throw std::invalid_argument("Unknown result selection ID.");
				if (std::find(Ids.begin(), Ids.begin() + I, Ids[I]) != Ids.begin() + I)
					throw std::invalid_argument("Duplicate result selection ID.");
			}
		}
		if (Normalized == *State.Current && Detail::SameModuleSources(Normalized, *State.Current, true))
		{
			Edit.Storage_.reset();
			return false;
		}
		CheckGeneration(State.Generation);
		CheckGeneration(State.SelectionRevision);
		auto Document = std::make_shared<const TFormDocument>(std::move(Normalized));
		auto Label = std::make_shared<const std::string>(Draft.Label);
		std::shared_ptr<const Detail::TSelectionData> AfterSelection = State.Selection;
		auto Inserted = std::find_if(Draft.InsertedIds.rbegin(), Draft.InsertedIds.rend(),
			[&](const auto& Id)
			{
				return HasId(*Document, Id);
			});
		if (Draft.ResultSelection)
			AfterSelection = Draft.ResultSelection;
		else if (Inserted != Draft.InsertedIds.rend() || Draft.Deleted)
		{
			auto Selection = std::make_shared<Detail::TSelectionData>();
			if (Inserted != Draft.InsertedIds.rend())
			{
				Selection->Ids.emplace_back(*Inserted);
			}
			else
			{
				Selection->Ids.reserve(State.Selection->Ids.size());
				for (const auto& Id : State.Selection->Ids)
				{
					if (HasId(*Document, Id))
					{
						Selection->Ids.emplace_back(Id);
					}
				}
				if (Selection->Ids.empty())
				{
					Selection->Ids.emplace_back(Document->GetData().Root);
				}
			}
			AfterSelection = std::move(Selection);
		}
		const TDocumentSnapshot Before(State.Context->Identity, State.Current), After(State.Context->Identity, Document);
		const auto Forward = TDocumentChangeEnvelope::Prepare(
			Before, After, State.Context->Policy, State.Selection->Ids, AfterSelection->Ids, TDocumentChangeBarrier::None, &State.Context->Catalog);
		const auto Reverse = Forward->Reverse();
		const auto Count = (std::min)(State.Cursor + 1, State.HistoryLimit);
		const auto First = State.Cursor + 1 - Count;
		std::vector<Detail::THistoryEntry> Prepared(0);
		Prepared.reserve(Count);
		for (std::size_t I = First; I < State.Cursor; ++I)
		{
			Prepared.push_back(State.History[I]);
		}
		Prepared.push_back({ State.Current, Document, State.Selection, AfterSelection, Label, Forward, Reverse });
		const bool SelectionChanged = State.Selection->Ids != AfterSelection->Ids;
		State.History.swap(Prepared);
		State.Current = std::move(Document);
		State.Selection = std::move(AfterSelection);
		State.Counter = Draft.Counter;
		State.Cursor = Count;
		State.Pruned = State.Pruned || First != 0;
		++State.Generation;
		Edit.Storage_.reset();
		if (SelectionChanged)
			++State.SelectionRevision;
		State.Notify(true, SelectionChanged, Forward);
		return true;
	}

	bool TEditingSession::Undo()
	{
		auto& State = *Storage_;
		State.CheckMutation();
		if (State.Cursor == 0)
		{
			return false;
		}
		CheckGeneration(State.Generation);
		CheckGeneration(State.SelectionRevision);
		const auto PreviousSelection = State.Selection;
		const auto& Entry = State.History[State.Cursor - 1];
		State.Current = Entry.Before;
		State.Selection = Entry.BeforeSelection;
		--State.Cursor;
		++State.Generation;
		const bool SelectionChanged = State.Selection->Ids != PreviousSelection->Ids;
		if (SelectionChanged)
			++State.SelectionRevision;
		State.Notify(true, SelectionChanged, Entry.Reverse);
		return true;
	}

	bool TEditingSession::Redo()
	{
		auto& State = *Storage_;
		State.CheckMutation();
		if (State.Cursor == State.History.size())
		{
			return false;
		}
		CheckGeneration(State.Generation);
		CheckGeneration(State.SelectionRevision);
		const auto PreviousSelection = State.Selection;
		const auto& Entry = State.History[State.Cursor];
		State.Current = Entry.After;
		State.Selection = Entry.AfterSelection;
		++State.Cursor;
		++State.Generation;
		const bool SelectionChanged = State.Selection->Ids != PreviousSelection->Ids;
		if (SelectionChanged)
			++State.SelectionRevision;
		State.Notify(true, SelectionChanged, Entry.Forward);
		return true;
	}

	std::size_t TEditingSession::GetUndoCount() const noexcept
	{
		return Storage_->Cursor;
	}

	std::size_t TEditingSession::GetRedoCount() const noexcept
	{
		return Storage_->History.size() - Storage_->Cursor;
	}

	bool TEditingSession::WasHistoryPruned() const noexcept
	{
		return Storage_->Pruned;
	}

	std::string_view TEditingSession::GetUndoLabel() const noexcept
	{
		return Storage_->Cursor ? *Storage_->History[Storage_->Cursor - 1].Label : std::string_view{};
	}

	std::string_view TEditingSession::GetRedoLabel() const noexcept
	{
		return Storage_->Cursor < Storage_->History.size() ? *Storage_->History[Storage_->Cursor].Label : std::string_view{};
	}

	bool TEditingSession::IsContentModified() const
	{
		return !Storage_->Saved->Document ||
			(Storage_->Current != Storage_->Saved->Document &&
				(!(*Storage_->Current == *Storage_->Saved->Document) ||
					!Detail::SameModuleSources(*Storage_->Current, *Storage_->Saved->Document, false)));
	}

	TPreparedSavedMarker TEditingSession::PrepareSavedMarker(const TDocumentSnapshot& Submitted) const
	{
		if (!Submitted || Submitted.Identity_ != Storage_->Context->Identity)
		{
			throw std::invalid_argument("Saved marker requires a nonempty same-session snapshot.");
		}
		return TPreparedSavedMarker(Storage_->Saved, Submitted.Document_);
	}
}
