#include "form_storage.hpp"
#include "../platform/windows/control_access.hpp"
#include "form_candidate.hpp"
#include "../core/form_publication.hpp"
#include "../persistence/form_tab_order.hpp"
#include "../core/property_topology.hpp"
#include "component_registration.hpp"
#include "dock_requirement.hpp"
#include "../platform/windows/dock_projection.hpp"
#include "design_update.hpp"
#include "../core/prepared_edit_access.hpp"
#include "../platform/windows/design_update.hpp"
#include "../platform/windows/layout_access.hpp"
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_property_grid.hpp>
#include "../persistence/value_conversion.hpp"

#include <algorithm>
#include <array>
#include <map>

namespace Dcl
{
	TComponent* Detail::FindFormComponent(const TComponent& Owner, std::string_view Path)
	{
		const TComponent* Parent = &Owner;
		auto Remaining = Path;
		for (;;)
		{
			const auto Dot = Remaining.find('.');
			auto* Child = Parent->FindComponent(Remaining.substr(0, Dot));
			if (!Child)
				throw std::invalid_argument("Missing form component: " + std::string(Path));
			if (Dot == Remaining.npos)
				return Child;
			Parent = Child;
			Remaining.remove_prefix(Dot + 1);
		}
	}

	void Detail::IncompatibleFormComponent(std::string_view Path)
	{
		throw std::invalid_argument("Incompatible form component: " + std::string(Path));
	}

	TFormLoadError::TFormLoadError(const TFormLoadDiagnostic& Diagnostic)
		: Diagnostic_(std::make_shared<const TFormLoadDiagnostic>(Diagnostic))
	{
	}

	const TFormLoadDiagnostic& TFormLoadError::GetDiagnostic() const noexcept
	{
		return *Diagnostic_;
	}

	const char* TFormLoadError::what() const noexcept
	{
		return Diagnostic_->Message.empty() ? "Private form graph loading failed." : Diagnostic_->Message.c_str();
	}

	TLoadedForm::TLoadedForm() noexcept = default;
	TLoadedForm::~TLoadedForm() = default;
	TLoadedForm::TLoadedForm(TLoadedForm&&) noexcept = default;
	TLoadedForm& TLoadedForm::operator=(TLoadedForm&&) noexcept = default;

	TLoadedForm::TLoadedForm(std::unique_ptr<Detail::TLoadedFormStorage> Storage) noexcept
		: Storage_(std::move(Storage))
	{
	}

	TLoadedForm::operator bool() const noexcept
	{
		return static_cast<bool>(Storage_);
	}

	TForm& TLoadedForm::GetRoot() const
	{
		if (!Storage_)
		{
			throw std::logic_error("Loaded form result is empty.");
		}
		auto* Root = Detail::TComponentAccess::As<TForm>(Storage_->Entries.front().Reference.Get());
		if (!Root)
		{
			throw std::logic_error("Loaded form root is unavailable.");
		}
		return *Root;
	}

	TFrame& TLoadedForm::GetFrameRoot() const
	{
		if (!Storage_ || !Storage_->Entries.front().Reference)
			throw std::logic_error("Loaded frame root is unavailable.");
		if (!Storage_->Root->GetClassIdentity().IsA(TFrame::StaticIdentity()))
			throw std::bad_cast();
		return static_cast<TFrame&>(*Storage_->Root);
	}

	TDataModule& TLoadedForm::GetModuleRoot() const
	{
		if (!Storage_ || !Storage_->Entries.front().Reference)
			throw std::logic_error("Loaded module root is unavailable.");
		return Detail::TComponentAccess::Require<TDataModule>(*Storage_->Root);
	}

	const TFormDocument& TLoadedForm::GetSource() const
	{
		if (!Storage_)
		{
			throw std::logic_error("Loaded form result is empty.");
		}
		if (!Storage_->Source)
			throw std::logic_error("Compiled forms have no source document. Capture the live graph or use the generated source accessor.");
		return *Storage_->Source;
	}

	TComponentRef<TComponent> TLoadedForm::GetReference(std::string_view Id) const
	{
		if (!Storage_)
		{
			throw std::logic_error("Loaded form result is empty.");
		}
		return TFormLookup(*Storage_).GetReference(Id);
	}

	TComponentRef<TComponent> TFormLookup::GetReference(std::string_view Id) const
	{
		if (Scope_)
		{
			const auto& Nodes = Scope_->Definition->GetData().Nodes;
			const auto Local = std::ranges::find(Nodes, Id, &TFormNode::Id);
			if (Local == Nodes.end())
				throw std::invalid_argument("Unknown frame-local document ID.");
			Id = Scope_->InstanceIds.at(Local - Nodes.begin());
		}
		if (!LocalIds_.empty())
		{
			const auto Entry = std::ranges::find(LocalIds_, Id, &TFormLocalId::Local);
			if (Entry == LocalIds_.end())
				throw std::invalid_argument("Unknown frame-local document ID.");
			Id = Entry->Instance;
		}
		const auto Position = Storage_.Index.find(Id);
		if (Position == Storage_.Index.end())
		{
			throw std::invalid_argument("Unknown document ID.");
		}
		const auto Reference = Storage_.Entries[Position->second].Reference;
		if (!Reference.Get())
		{
			throw std::logic_error("Document ID refers to a disposed component.");
		}
		return Reference;
	}

	namespace
	{
		std::string ChildPath(std::string_view Parent, std::size_t Index)
		{
			std::string Result(Parent);
			Result += "/components/";
			Result += std::to_string(Index);
			return std::string(Result);
		}

		std::string KeyPath(std::string_view Base, std::string_view Field, std::string_view Name = {})
		{
			std::string Result(Base);
			Result += '/';
			Result += Field;
			if (!Name.empty())
			{
				Result += '/';
				for (const char C : Name)
				{
					if (C == '~')
					{
						Result += "~0";
					}
					else if (C == '/')
					{
						Result += "~1";
					}
					else
					{
						Result += C;
					}
				}
			}
			return std::string(Result);
		}

		void Require(bool Condition, const char* Message)
		{
			if (!Condition)
			{
				throw std::logic_error(Message);
			}
		}

		TWinControl& CandidateWindow(const Detail::TLoadedFormStorage& Storage, std::string_view Id)
		{
			auto* Value = Storage.Entries[Storage.Index.at(Id)].Reference.Get();
			Require(Value != nullptr, "Candidate component was disposed.");
			Require(Value->GetClassIdentity().IsA(TWinControl::StaticIdentity()), "Candidate window reference has an incompatible class.");
			return static_cast<TWinControl&>(*Value);
		}
	}

	namespace Detail
	{
#include "form_verifier.inc"

		class TFormGraphLoader
		{
		public:
			static TPreparedDesignFormUpdate PrepareRetained(
				TLoadedForm&, const TFormDocument&, std::shared_ptr<const TFormComponentSet>, TDesignSurface&, const std::function<bool()>&);

			static bool StorageMatches(const TLoadedForm& Form, const TLoadedFormStorage* Storage)
			{
				return Form.Storage_.get() == Storage;
			}

			static void InstallStorage(TLoadedForm& Form, std::unique_ptr<TLoadedFormStorage> Storage)
			{
				Form.Storage_ = std::move(Storage);
			}

			static void PublishOrigin(TLoadedForm& Form, TDesignSurface& Surface)
			{
				if (!Form.Storage_)
					throw std::logic_error("Cannot publish an empty Design form.");
				Form.Storage_->NativeOrigin = CaptureDesignNativeOrigin(Surface);
			}

			TFormGraphLoader(TUiContext& Context, const TFormDocument& Source, const TFormLoadOptions& Options)
				: Context_(Context)
				, Options_(Options)
				, Components_(RequireFormComponents(Options.Components))
				, Catalog_(Components_->GetCatalog())
				, Storage_(std::make_unique<TLoadedFormStorage>(NormalizeForm(Source, Catalog_, Options.Limits)))
			{
				Context_.CheckThread();
				Storage_->Components = Components_;
				const auto& Data = Storage_->Source->GetData();
				Storage_->Entries[0].Path = "/root";
				for (std::size_t Index = 0; Index < Data.Nodes.size(); ++Index)
				{
					auto& Entry = Storage_->Entries[Index];
					Entry.Type = Catalog_.Find(Data.Nodes[Index].Class);
					Entry.PropertyType = &Catalog_.PropertyClass(Data, Data.Nodes[Index]);
					for (std::size_t Child = 0; Child < Data.Nodes[Index].Components.size(); ++Child)
					{
						const auto Position = Storage_->Index.at(Data.Nodes[Index].Components[Child]);
						Storage_->Entries[Position].Owner = Index;
						Storage_->Entries[Position].Path = ChildPath(Entry.Path, Child);
					}
				}
			}

			TLoadedForm Run()
			{
				TLoadCoordinator Coordinator(Context_, Options_.Mode, Components_);
				const auto Construction = Coordinator.GetConstructionContext();
				TLoadedForm Result;
				TComponent* Root = nullptr;
				std::vector<const TLoadedService*> Services;
				try
				{
					{
						TDispatchScope Work(Context_);
						PrepareDocking();
						Build(Construction);
						Values();
						Modules();
						References(TReferenceLoadPhase::References);
						Parents();
						References(TReferenceLoadPhase::Attachments);
						Order();
						DesignSizes();
						Bind();
					}
					{
						TDispatchScope Validation(Context_);
						VerifyClasses(Construction);
					}
					// Virtual descriptor callbacks and their deferred cleanup finish first.
					// Built-in metadata readers below do not invoke application callbacks.
					Verify(Construction);
					Phase_ = TFormLoadPhase::Publication;
					const auto Publications = TFormPublication::Take(Construction);
					if (!Publications.empty())
					{
						for (const auto& Entry : Storage_->Entries)
						{
							const auto At = std::ranges::find(Publications, Entry.Reference.GetIdentity(), &TFormPublicationEntry::Identity);
							if (At != Publications.end() && Entry.Reference)
							{
								Path_ = Entry.Path;
								At->Participant->Prepare(*Entry.Reference.Get());
							}
						}
					}
					Services = TLoadedService::Take(Construction);
					TModuleLinks::Publish(*Storage_->Root);
					Coordinator.Commit();
					Root = Storage_->Entries[0].Reference.Get();
					Result = TLoadedForm(std::move(Storage_));
				}
				catch (...)
				{
					// Invalid aliases cannot delete an object retired or owned by user code.
					if (Storage_->Root && (!Storage_->Entries[0].Reference.Get() || Storage_->Root->GetOwner()))
					{
						(void)Storage_->Root.release();
					}
					Coordinator.Abort();
					try
					{
						throw;
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (const TFormLoadError&)
					{
						throw;
					}
					catch (...)
					{
						throw TFormLoadError(TFormLoadDiagnostic(Phase_, Path_, Id_, std::current_exception()));
					}
				}
				for (const auto* Service : Services)
					Service->Activate(*Root);
				return Result;
			}

		private:
			TUiContext& Context_;
			const TFormLoadOptions& Options_;
			std::shared_ptr<const TFormComponentSet> Components_;
			const TFormClassCatalog& Catalog_;
			std::unique_ptr<TLoadedFormStorage> Storage_;
			TFormLoadPhase Phase_ = TFormLoadPhase::Construction;
			std::string_view Path_ = "/root", Id_;
			std::string DetailPath_ = "";

			void PrepareDocking()
			{
				if (Components_->Docking_)
					Components_->Docking_->Install(Context_);
				else
				{
					const auto& Nodes = Storage_->Source->GetData().Nodes;
					for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
					{
						const auto Property = DockRequirement(Nodes[Index], *Storage_->Entries[Index].Type);
						if (!Property.empty())
						{
							At(Index, TFormLoadPhase::Construction);
							FieldPath(Index, "properties", Property);
							throw std::invalid_argument(
								"Control " + Nodes[Index].Name + " requires the docking capability for " + std::string(Property) + ".");
						}
					}
				}
			}

			void At(std::size_t Index, TFormLoadPhase Phase)
			{
				Phase_ = Phase;
				Path_ = Storage_->Entries[Index].Path;
				Id_ = Storage_->Source->GetData().Nodes[Index].Id;
			}

			void FieldPath(std::size_t Index, std::string_view Field, std::string_view Name = {})
			{
				const auto Path = KeyPath(Storage_->Entries[Index].Path, Field, Name);
				DetailPath_.assign(Path);
				Path_ = DetailPath_;
			}

			TComponent& Object(std::size_t Index) const
			{
				auto* Value = Storage_->Entries[Index].Reference.Get();
				Require(Value != nullptr, "Candidate component was disposed.");
				return *Value;
			}

			TComponent& ById(std::string_view Id) const
			{
				return Object(Storage_->Index.at(Id));
			}

			std::map<std::size_t, const TFormRuntimeAdapter*> Adapters_;

			void CollectAdapters(
				const TFormDocumentData& Data, const std::filesystem::path& Directory, const std::function<std::string(std::string_view)>& Map)
			{
				for (const auto& Node : Data.Nodes)
				{
					if (!Node.Frame || !Node.InheritedFrom.empty())
						continue;
					const auto& Frame = *Node.Frame;
					const auto File = (Directory /
						std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(Frame.File.data()), Frame.File.size())))
										  .lexically_normal();
					const auto Id = Map(Node.Id);
					if (const auto* Adapter = Options_.FrameAdapter(File))
						Adapters_.emplace(Storage_->Index.at(Id), Adapter);
					CollectAdapters(Frame.Definition->GetData(), File.parent_path(),
						[&](std::string_view Local)
						{
							const auto& Nodes = Frame.Definition->GetData().Nodes;
							const auto At = std::ranges::find(Nodes, Local, &TFormNode::Id);
							return Map(Frame.InstanceIds.at(At - Nodes.begin()));
						});
				}
			}

			void Build(const TConstructionContext& Construction)
			{
				if (Options_.Mode.GetCreationMode() == TCreationMode::Runtime)
				{
					if (Options_.RuntimeAdapter)
						Adapters_.emplace(0, Options_.RuntimeAdapter);
					if (Options_.FrameAdapter)
						CollectAdapters(Storage_->Source->GetData(), {},
							[](std::string_view Id)
							{
								return std::string(Id);
							});
				}
				const auto& Registry = Components_->GetRegistry();
				const auto& Data = Storage_->Source->GetData();
				for (std::size_t Index = 0; Index < Data.Nodes.size(); ++Index)
				{
					At(Index, TFormLoadPhase::Construction);
					TComponentPtr<TComponent> Created;
					if (const auto Adapter = Adapters_.find(Index); Adapter != Adapters_.end())
					{
						TConstructionScope Factory(Construction);
						Created =
							CheckFactoryResult(Adapter->second->CreateRoot(Construction), Storage_->Entries[Index].Type->GetIdentity(), Construction);
					}
					else
					{
						Created = Registry.Create(Data.Nodes[Index].Class, Construction);
						const auto* Binding = Components_->FindObject(*Created);
						Require(Binding && Binding->Type == Storage_->Entries[Index].Type, "Load factory returned an incompatible exact C++ type.");
					}
					auto Reference = TComponentRef<TComponent>(*Created);
					if (Index == 0)
					{
						auto* Root = Created.get();
						Storage_->RootType = &typeid(*Root);
						Storage_->Root = std::move(Created);
						Storage_->Entries[Index].Reference = Reference;
						At(Index, TFormLoadPhase::Composition);
						VerifyFreshComponent(*Root, *Storage_->Entries[Index].Type);
						VerifyFreshRoot(*Root, Storage_->Entries[Index].Type->GetIdentity());
					}
					else
					{
						At(Index, TFormLoadPhase::Composition);
						VerifyFreshComponent(*Created, *Storage_->Entries[Index].Type);
						if (Storage_->Entries[Index].Type->HasBeforeOwnershipGroups())
						{
							FieldPath(Index, "properties");
							PreparedValues(Index).Apply(*Created, TPreparedApplyPhase::BeforeOwnership);
						}
						const auto Owner = Storage_->Entries[Index].Owner;
						Object(Owner).Adopt(std::move(Created));
						Storage_->Entries[Index].Reference = Reference;
					}
					Object(Index).SetName(Data.Nodes[Index].Name);
				}
			}

			TPreparedPropertyValues PreparedValues(std::size_t Index)
			{
				const auto& Node = Storage_->Source->GetData().Nodes[Index];
				const auto* Type = Storage_->Entries[Index].PropertyType;
				std::vector<TPropertyAssignment> Values(0);
				Values.reserve(Node.Properties.size());
				for (const auto& Property : Node.Properties)
				{
					FieldPath(Index, "properties", Property.Name);
					const auto Value = ConvertFormValue(Property.Value, *Type->FindProperty(Property.Name));
					Values.emplace_back(Property.Name, Value);
				}
				FieldPath(Index, "properties");
				return Type->PreparePersistentValues(Values);
			}

			void Values()
			{
				for (std::size_t Index = 0; Index < Storage_->Entries.size(); ++Index)
				{
					At(Index, TFormLoadPhase::Values);
					PreparedValues(Index).Apply(Object(Index), TPreparedApplyPhase::Scalars);
				}
			}

			void Modules()
			{
				const auto& Data = Storage_->Source->GetData();
				std::vector<std::string_view> Names;
				const auto Collect = [&](auto&& Self, const TFormDocumentData& Document) -> void
				{
					for (const auto& [Name, File] : Document.Modules)
						Names.push_back(Name);
					for (const auto& Node : Document.Nodes)
						if (Node.Frame && Node.InheritedFrom.empty())
							Self(Self, Node.Frame->Definition->GetData());
				};
				Collect(Collect, Data);
				std::vector<TModuleReference> Uses;
				for (std::size_t I = 0; I < Data.Nodes.size(); ++I)
					for (const auto& P : Data.Nodes[I].Properties)
						if (const auto* R = std::get_if<TDocumentReference>(&P.Value); R && !R->Module.empty())
						{
							const auto& Descriptor = *Storage_->Entries[I].PropertyType->FindProperty(P.Name);
							// A retained design graph can outlive this document snapshot.
							Uses.push_back({ I, Descriptor.GetName(), R->Module, R->Path, Descriptor.GetReferenceType() });
						}
				Storage_->Modules.Resolve(*Storage_, Names, Uses, Options_.DesignModules);
			}

			void References(TReferenceLoadPhase Phase)
			{
				Storage_->Modules.Apply(*Storage_, Phase);
				const auto& Nodes = Storage_->Source->GetData().Nodes;
				for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
				{
					At(Index, TFormLoadPhase::References);
					for (const auto& Property : Nodes[Index].Properties)
						if (const auto* Ref = std::get_if<TDocumentReference>(&Property.Value))
						{
							const auto* Descriptor = Storage_->Entries[Index].PropertyType->FindProperty(Property.Name);
							if (!Ref->Module.empty() || Descriptor->GetReferenceLoadPhase() != Phase)
								continue;
							FieldPath(Index, "properties", Property.Name);
							const auto Value = Ref->Id ? TComponentRef<TComponent>(ById(*Ref->Id)) : TComponentRef<TComponent>{};
							Descriptor->Set(Object(Index), Value);
						}
						else if (Phase == TReferenceLoadPhase::Attachments && std::holds_alternative<TFormStatusBarPanelCollection>(Property.Value))
						{
							const auto* Descriptor = Storage_->Entries[Index].PropertyType->FindProperty(Property.Name);
							FieldPath(Index, "properties", Property.Name);
							Descriptor->Set(Object(Index),
								ResolveFormValue(Property.Value, *Descriptor,
									[&](const auto& Id)
									{
										return TComponentRef<TWinControl>(CandidateWindow(*Storage_, Id));
									}));
						}
				}
			}

			void Parents()
			{
				const auto& Nodes = Storage_->Source->GetData().Nodes;
				std::vector<bool> Attached(Nodes.size(), false);
				Attached[0] = true;
				for (std::size_t Pass = 0; Pass < Nodes.size(); ++Pass)
				{
					bool Progress = false;
					for (std::size_t Index = 1; Index < Nodes.size(); ++Index)
					{
						if (Attached[Index])
						{
							continue;
						}
						if (!Nodes[Index].HasParent)
						{
							Attached[Index] = true;
							Progress = true;
							continue;
						}
						const auto Parent = Storage_->Index.at(*Nodes[Index].Parent.Id);
						if (!Attached[Parent])
						{
							continue;
						}
						At(Index, TFormLoadPhase::Parent);
						FieldPath(Index, "parent");
						auto& Control = Detail::DescriptorReceiver<TControl>(Object(Index));
						auto& Container = Detail::DescriptorReceiver<TWinControl>(Object(Parent));
						Control.SetParent(&Container);
						Attached[Index] = true;
						Progress = true;
					}
					if (!Progress)
					{
						break;
					}
				}
				Require(std::all_of(Attached.begin(), Attached.end(),
							[](bool Value)
							{
								return Value;
							}),
					"Parent fixup did not complete.");
			}

			void Order()
			{
				// Install absolute tab positions after every visual parent and attachment exists.
				std::map<std::string_view, std::vector<std::pair<std::int64_t, TWinControl*>>> Families;
				const auto& Nodes = Storage_->Source->GetData().Nodes;
				for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
				{
					const auto& Node = Nodes[Index];
					if (Node.Parent.Id && Storage_->Entries[Index].Type->IsA(TWinControl::StaticIdentity()))
						Families[*Node.Parent.Id].emplace_back(Detail::TabOrderField(Node), static_cast<TWinControl*>(&Object(Index)));
				}
				for (auto& [Parent, Order] : Families)
				{
					std::ranges::sort(Order, {}, &std::pair<std::int64_t, TWinControl*>::first);
					for (const auto& [Index, Child] : Order)
						Child->SetTabOrder(Index);
				}
				for (const auto& Entry : Storage_->Source->GetData().ZOrder)
				{
					const auto Index = Storage_->Index.at(Entry.Container);
					At(Index, TFormLoadPhase::ZOrder);
					const auto Path = KeyPath("", "zOrder", Entry.Container);
					DetailPath_.assign(Path);
					Path_ = DetailPath_;
					std::vector<TComponentRef<TControl>> Order(Entry.Children.size());
					for (std::size_t Child = 0; Child < Order.size(); ++Child)
					{
						Order[Child] = TComponentRef<TControl>(Detail::DescriptorReceiver<TControl>(ById(Entry.Children[Child])));
					}
					Detail::DescriptorReceiver<TWinControl>(Object(Index)).ReorderControls(Order);
				}
			}

			// Measure aligned parents at their document size. A linked frame provides the
			// design size for its own members even when its host gives the instance a different size.
			void DesignSizes()
			{
				const auto& Nodes = Storage_->Source->GetData().Nodes;
				std::map<std::pair<std::size_t, std::string>, std::shared_ptr<TAnchorDesignLayout>> Parents;
				const auto Layout = [&](auto& Self, std::size_t Index, const std::string& Definition) -> std::shared_ptr<TAnchorDesignLayout>
				{
					const auto Key = std::pair{ Index, Definition };
					if (auto Found = Parents.find(Key); Found != Parents.end())
						return Found->second;
					auto& Window = DescriptorReceiver<TWinControl>(Object(Index));
					const auto& Node = Nodes[Index];
					const auto Root = !Node.Parent.Id || Node.Id == Definition;
					const auto Arranged = !Root && UsesParentDesignLayout(Window);
					std::optional<TLogicalSize> Stored;
					std::shared_ptr<TAnchorDesignLayout> Parent;
					if (Arranged)
						Parent = Self(Self, Storage_->Index.at(*Node.Parent.Id), Definition);
					else
					{
						auto Geometry = Window.GetGeometry();
						if (!Definition.empty())
						{
							if (const auto Source = DefinedValue(Index, "Geometry"))
								Geometry = std::get<TControlGeometry>(*Source);
						}
						if (const auto* Form = std::get_if<TFormGeometry>(&Geometry))
							Stored = Form->ClientSize;
						else if (const auto* Child = std::get_if<TChildGeometry>(&Geometry); Child && Child->Width && Child->Height)
							Stored = TLogicalSize{ *Child->Width, *Child->Height };
					}
					return Parents.emplace(Key, MakeAnchorDesignLayout(Window, Stored, std::move(Parent))).first->second;
				};
				for (std::size_t Index = 1; Index < Nodes.size(); ++Index)
				{
					if (!Nodes[Index].Parent.Id || !Storage_->Entries[Index].Type->IsA(TControl::StaticIdentity()))
						continue;
					auto& Control = static_cast<TControl&>(Object(Index));
					if (Control.GetAlign() != TAlign::None || Control.GetAnchors() == (TAnchors::Left | TAnchors::Top))
						continue;
					const auto Parent = Storage_->Index.at(*Nodes[Index].Parent.Id);
					Detail::DesignAnchorParent(Control, Layout(Layout, Parent, Nodes[Index].InheritedFrom));
				}
			}

			// The value a frame member has in its frame definition, or its class default; nothing
			// when the class has no such property.
			std::optional<TPropertyValue> DefinedValue(std::size_t Member, std::string_view Name) const
			{
				const auto& Data = Storage_->Source->GetData();
				const auto* Type = Storage_->Entries[Member].PropertyType;
				const auto* Descriptor = Type->FindProperty(Name);
				if (!Descriptor)
					return std::nullopt;
				const auto Source = InheritedFrameValues(Data, Data.Nodes[Member]);
				const auto Stored = std::ranges::find(Source->Properties, Name, &TFormProperty::Name);
				if (Stored == Source->Properties.end())
					return *Type->FindDefault(Name);
				return ConvertFormValue(Stored->Value, *Descriptor);
			}

			void Bind()
			{
				if (Options_.Mode.GetCreationMode() == TCreationMode::Design)
				{
					return;
				}
				At(0, TFormLoadPhase::Binding);
				std::map<std::size_t, std::unique_ptr<TFormHandlerResolver>> Resolvers;
				for (const auto& [Index, Adapter] : Adapters_)
				{
					auto Resolver = Adapter->CreateHandlers(Object(Index));
					Require(Resolver && Resolver->GetReceiver().Get() == &Object(Index),
						"Named resolver must belong to the exact document or frame instance.");
					Resolvers.emplace(Index, std::move(Resolver));
				}
				const auto& Nodes = Storage_->Source->GetData().Nodes;
				for (std::size_t Index = 0; Index < Nodes.size(); ++Index)
				{
					for (const auto& Event : Nodes[Index].Events)
					{
						At(Index, TFormLoadPhase::Binding);
						FieldPath(Index, "events", Event.Name);
						const auto Receiver = Event.ReceiverId.empty() ? 0 : Storage_->Index.at(Event.ReceiverId);
						const auto Resolver = Resolvers.find(Receiver);
						Require(Resolver != Resolvers.end(), "Named events require a compiled adapter for their receiver.");
						const auto* Descriptor = Storage_->Entries[Index].Type->FindEvent(Event.Name);
						Resolver->second->Bind(Descriptor->Get(Object(Index)), Event.Symbol);
					}
				}
				for (const auto& [Index, Adapter] : Adapters_)
				{
					At(Index, TFormLoadPhase::Fields);
					const TFormLookup Lookup(*Storage_, Nodes[Index].Frame ? &*Nodes[Index].Frame : nullptr);
					Adapter->BindFields(Object(Index), Lookup);
				}
				At(0, TFormLoadPhase::Verification);
			}

			TFormGraphVerifier Verifier()
			{
				return { *Storage_, Options_.Mode.GetCreationMode(), false, this,
					+[](void* Receiver, std::size_t Index, std::string_view Field, std::string_view Name)
					{
						auto& Self = *static_cast<TFormGraphLoader*>(Receiver);
						Self.At(Index, TFormLoadPhase::Verification);
						if (!Field.empty())
							Self.FieldPath(Index, Field, Name);
					} };
			}

			void VerifyClasses(const TConstructionContext& Construction)
			{
				Verifier().VerifyClasses(Construction);
			}

			void Verify(const TConstructionContext& Construction)
			{
				Verifier().Verify(Construction);
			}
		};

#include "design_update.inc"
	} // namespace Detail

	TLoadedForm LoadForm(TUiContext& Context, const TFormDocument& Document, const TFormLoadOptions& Options)
	{
		return Detail::TFormGraphLoader(Context, Document, Options).Run();
	}

	TLoadedForm LoadForm(TUiContext& Context, const TEmbeddedForm& Source, const TFormLoadOptions& Options)
	{
		Context.CheckThread();
		const auto Components = Detail::RequireFormComponents(Options.Components);
		return LoadForm(Context, ReadForm(Source, Components->GetCatalog(), Options.Limits), Options);
	}

	TLoadedForm LoadForm(TUiContext& Context, std::string_view Utf8, const TFormLoadOptions& Options)
	{
		Context.CheckThread();
		const auto Components = Detail::RequireFormComponents(Options.Components);
		const auto Document = ReadForm(Utf8, Components->GetCatalog(), Options.Limits);
		return LoadForm(Context, Document, Options);
	}
} // namespace Dcl
