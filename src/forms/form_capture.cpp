#include "../persistence/module_reference.hpp"
#include "form_storage.hpp"
#include "../platform/windows/control_access.hpp"
#include <dcl/compiled_forms.hpp>
#include "component_registration.hpp"
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_property_grid.hpp>
#include "capture_identity.hpp"
#include "../persistence/value_conversion.hpp"

namespace Dcl
{
	TFormCaptureError::TFormCaptureError(const TFormCaptureDiagnostic& Diagnostic)
		: Diagnostic_(std::make_shared<const TFormCaptureDiagnostic>(Diagnostic))
	{
	}

	const TFormCaptureDiagnostic& TFormCaptureError::GetDiagnostic() const noexcept
	{
		return *Diagnostic_;
	}

	const char* TFormCaptureError::what() const noexcept
	{
		return "Runtime form capture failed.";
	}

	namespace Detail
	{
		class TFormCaptureScope
		{
		public:
			explicit TFormCaptureScope(TUiContext& Context)
				: Context_(Context)
			{
				Context_.CheckThread();
				if (Context_.Draining_)
				{
					throw TFormCaptureError({ TFormCaptureCode::RetirementDraining, TFormCapturePhase::Seed, "/root", "", {} });
				}
				if (Context_.CaptureActive_)
				{
					throw TFormCaptureError({ TFormCaptureCode::RecursiveCapture, TFormCapturePhase::Seed, "/root", "", {} });
				}
				Context_.CaptureActive_ = true;
			}

			~TFormCaptureScope() noexcept
			{
				Context_.CaptureActive_ = false;
			}

			TFormCaptureScope(const TFormCaptureScope&) = delete;
			TFormCaptureScope& operator=(const TFormCaptureScope&) = delete;

		private:
			TUiContext& Context_;
		};

		struct TCapturedFormStorage
		{
			TFormDocument Document;
			std::shared_ptr<const TFormComponentSet> Components;
			TComponentRef<TComponent> Root;
			const std::type_info* RootType = nullptr;
			TDocumentCounter Counter;
			std::vector<std::string> Reserved;
			std::vector<TCaptureAssociation> Entries;

			TCapturedFormStorage()
				: Reserved(0)
				, Entries(0)
			{
			}
		};
	}

	TCapturedForm::TCapturedForm() noexcept = default;
	TCapturedForm::~TCapturedForm() = default;
	TCapturedForm::TCapturedForm(TCapturedForm&&) noexcept = default;
	TCapturedForm& TCapturedForm::operator=(TCapturedForm&&) noexcept = default;

	TCapturedForm::TCapturedForm(std::unique_ptr<Detail::TCapturedFormStorage> Storage) noexcept
		: Storage_(std::move(Storage))
	{
	}

	TCapturedForm::operator bool() const noexcept
	{
		return static_cast<bool>(Storage_);
	}

	const TFormDocument& TCapturedForm::GetDocument() const
	{
		if (!Storage_)
		{
			throw std::logic_error("Captured form result is empty.");
		}
		return Storage_->Document;
	}

	TComponentRef<TComponent> TCapturedForm::GetReference(std::string_view Id) const
	{
		if (!Storage_)
		{
			throw std::logic_error("Captured form result is empty.");
		}
		for (const auto& Entry : Storage_->Entries)
		{
			if (Entry.Id == Id)
			{
				if (!Entry.Reference.Get())
				{
					throw std::logic_error("Captured document ID refers to a disposed component.");
				}
				return Entry.Reference;
			}
		}
		throw std::invalid_argument("Unknown captured document ID.");
	}

	namespace Detail
	{
		class TFormGraphCapture
		{
		public:
			static TCapturedForm Loaded(const TLoadedForm& Loaded, const TFormCaptureOptions& Options)
			{
				if (!Loaded.Storage_)
				{
					throw std::logic_error("Loaded form result is empty.");
				}
				auto& Root = *Loaded.Storage_->Root;
				auto Components = Options.Components ? Options.Components : Loaded.Storage_->Components;
				TFormGraphCapture Capture(Root, *Loaded.Storage_->RootType, Options, Components ? std::move(Components) : GetBuiltinFormComponents());
				std::optional<TFormDocument> Origins;
				if (Loaded.Storage_->CompiledOrigins)
				{
					Origins.emplace(Loaded.Storage_->CompiledOrigins->CaptureOrigins());
					Capture.Source_ = &Origins->GetData();
				}
				else if (Loaded.Storage_->Source)
					Capture.Source_ = &Loaded.Storage_->Source->GetData();
				for (const auto& [Id, Index] : Loaded.Storage_->Index)
				{
					const auto& Entry = Loaded.Storage_->Entries[Index];
					Capture.Storage_->Reserved.emplace_back(Id);
					Capture.Seed_.emplace_back(Id, Entry.Reference, Entry.Type);
				}
				return Capture.Run();
			}

			static TCapturedForm Previous(const TCapturedForm& Previous, const TFormCaptureOptions& Options)
			{
				if (!Previous.Storage_)
				{
					throw std::logic_error("Captured form result is empty.");
				}
				auto* Root = Previous.Storage_->Root.Get();
				if (!Root)
				{
					throw TFormCaptureError({ TFormCaptureCode::Disposed, TFormCapturePhase::Seed, "/root", "", {} });
				}
				TFormGraphCapture Capture(
					*Root, *Previous.Storage_->RootType, Options, Options.Components ? Options.Components : Previous.Storage_->Components);
				Capture.Storage_->Reserved = Previous.Storage_->Reserved;
				Capture.Storage_->Counter = Previous.Storage_->Counter;
				Capture.Source_ = &Previous.Storage_->Document.GetData();
				Capture.Seed_ = Previous.Storage_->Entries;
				return Capture.Run();
			}

			static TCapturedForm Root(TComponent& Root, const std::type_info& Type, const TFormCaptureOptions& Options)
			{
				return TFormGraphCapture(Root, Type, Options, RequireFormComponents(Options.Components)).Run();
			}

		private:
			struct TMember
			{
				TComponentRef<TComponent> Reference;
				const TClassDescriptor* Type;
				std::size_t Owner, Depth;
				std::string Path;
				std::string_view SeedId;
				const TFormNode* Original = nullptr;

				TMember()
					: Type(nullptr)
					, Owner(0)
					, Depth(0)
					, Path("")
				{
				}

				TMember(TComponent& Value, const TClassDescriptor& Type, std::size_t Owner, std::size_t Depth, std::string_view Path)
					: Reference(Value)
					, Type(&Type)
					, Owner(Owner)
					, Depth(Depth)
					, Path(Path)
				{
				}

				TMember(const TMember&) = default;
			};

			TUiContext& Context_;
			TFormCaptureScope Guard_;
			TFormCaptureOptions Options_;
			std::unique_ptr<TCapturedFormStorage> Storage_;
			std::vector<TCaptureAssociation> Seed_;
			std::vector<TMember> Members_;
			TFormCaptureCode Code_ = TFormCaptureCode::InvalidState;
			TFormCapturePhase Phase_ = TFormCapturePhase::Seed;
			std::string_view Path_ = "/root", Id_;
			std::string FieldPath_ = "";
			const TFormDocumentData* Source_ = nullptr;

			TFormGraphCapture(
				TComponent& Root, const std::type_info& Type, const TFormCaptureOptions& Options, std::shared_ptr<const TFormComponentSet> Components)
				: Context_(Root.GetContext())
				, Guard_(Context_)
				, Options_(Options)
				, Storage_(std::make_unique<TCapturedFormStorage>())
				, Seed_(0)
				, Members_(0)
			{
				Storage_->Components = std::move(Components);
				Storage_->Root = TComponentRef<TComponent>(Root);
				Storage_->RootType = &Type;
			}

			[[noreturn]] void Fail(TFormCaptureCode Code, const std::string& Message)
			{
				throw TFormCaptureError({ Code, Phase_, Path_, Id_, std::make_exception_ptr(std::logic_error(Message)) });
			}

			void At(std::size_t I, TFormCapturePhase Phase)
			{
				Phase_ = Phase;
				Path_ = Members_[I].Path;
				Id_ = {};
				if (I < Storage_->Entries.size())
				{
					Id_ = Storage_->Entries[I].Id;
				}
				else
				{
					Id_ = Members_[I].SeedId;
				}
			}

			void Field(std::string_view Group, std::string_view Name)
			{
				FieldPath_.assign(Path_);
				FieldPath_ += '/';
				FieldPath_ += Group;
				if (!Name.empty())
				{
					FieldPath_ += '/';
				}
				for (const char C : Name)
				{
					if (C == '~')
					{
						FieldPath_ += "~0";
					}
					else if (C == '/')
					{
						FieldPath_ += "~1";
					}
					else
					{
						FieldPath_ += C;
					}
				}
				Path_ = FieldPath_;
			}

			void Ready(TComponent& Object)
			{
				if (&Object.GetContext() != &Context_ || Object.GetMode() != TCreationMode::Runtime || !Object.IsConstructionComplete() ||
					!Object.IsApplicationReady())
				{
					Fail(TFormCaptureCode::InvalidState, "Capture requires complete application-ready Runtime components in one context.");
				}
			}

			const TClassDescriptor& ObserveClass(TComponent& Value)
			{
				const TComponentRef<TComponent> Self(Value);
				const TClassDescriptor* Type = nullptr;
				std::exception_ptr Error;
				{
					TDispatchScope Callback(Context_);
					try
					{
						Type = &Storage_->Components->Describe(Value);
					}
					catch (...)
					{
						Error = std::current_exception();
					}
				}
				if (!Self)
				{
					if (!Error)
						Error = std::make_exception_ptr(std::logic_error("Component disposed during descriptor observation."));
					throw TFormCaptureError({ TFormCaptureCode::Disposed, Phase_, Path_, Id_, Error });
				}
				if (Error)
				{
					try
					{
						std::rethrow_exception(Error);
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (const TFormCaptureError&)
					{
						throw;
					}
					catch (...)
					{
						throw TFormCaptureError({ TFormCaptureCode::DescriptorFailure, Phase_, Path_, Id_, Error });
					}
				}
				Ready(*Self.Get());
				return *Type;
			}

			const TClassDescriptor& ChildType(TComponent& Object, const TFormNode* Original)
			{
				if (Original && Original->Frame && &ObserveClass(Object) == &TFrame::StaticClass())
					return TFrame::StaticClass();
				const auto* Binding = Storage_->Components->FindObject(Object);
				if (!Binding || !Storage_->Components->GetRegistry().GetFactory(*Binding->Type))
					Fail(TFormCaptureCode::UnsupportedClass, "Capture child requires an exact registered C++ type.");
				if (Binding->Type->GetVisualCapabilities().TopLevelOnly)
					Fail(TFormCaptureCode::UnsupportedClass, "Top-level classes cannot be captured as children.");
				if (&ObserveClass(Object) != Binding->Type)
					Fail(TFormCaptureCode::UnsupportedClass, "Capture descriptor differs from its registered C++ type.");
				if (&Binding->Type->GetIdentity() == &TTreeNode::StaticIdentity())
				{
					auto& Node = static_cast<TTreeNode&>(Object);
					if (!Node.GetTreeView() || Node.GetTreeView().Get() != Node.GetOwner())
						Fail(TFormCaptureCode::InvalidState, "Detached tree nodes are not document items.");
				}
				return *Binding->Type;
			}

			TComponent& Object(std::size_t I)
			{
				auto* Value = Members_[I].Reference.Get();
				if (!Value)
				{
					Fail(TFormCaptureCode::Disposed, "Captured member was disposed.");
				}
				Ready(*Value);
				return *Value;
			}

			void Collect(TComponent& Value, std::size_t Owner, std::size_t Depth, std::string_view Path)
			{
				Phase_ = TFormCapturePhase::Membership;
				Path_ = Path;
				Ready(Value);
				if (Members_.size() >= Options_.Limits.Components || Depth > std::min(Options_.Limits.OwnershipDepth, TFormLimits{}.OwnershipDepth))
				{
					throw TFormError({ TFormErrorCode::LimitExceeded, Path_, "", "Bounded ownership closure", "", {}, {} });
				}
				const auto Seed = std::ranges::find_if(Seed_,
					[&](const auto& Entry)
					{
						return Entry.Reference.Get() == &Value;
					});
				const TFormNode* Original = nullptr;
				if (Source_ && Seed != Seed_.end())
				{
					const auto Node = std::ranges::find(Source_->Nodes, Seed->Id, &TFormNode::Id);
					if (Node != Source_->Nodes.end())
						Original = &*Node;
				}
				const auto I = Members_.size();
				const auto& Type = I                       ? ChildType(Value, Original)
					: TComponentAccess::As<TForm>(&Value)  ? TForm::StaticClass()
					: TComponentAccess::As<TFrame>(&Value) ? TFrame::StaticClass()
														   : TDataModule::StaticClass();
				auto& Member = Members_.emplace_back(Value, Type, Owner, Depth, Path);
				Member.Original = Original;
				if (Seed != Seed_.end())
					Member.SeedId = Seed->Id;
				const auto Count = Value.GetComponentCount();
				for (std::size_t Child = 0; Child < Count; ++Child)
				{
					std::string ChildPath(Path);
					ChildPath += "/components/";
					ChildPath += std::to_string(Child);
					Collect(Value.GetComponent(Child), I, Depth + 1, ChildPath);
				}
			}

			void Descriptor()
			{
				At(0, TFormCapturePhase::Descriptor);
				auto& Value = Object(0);
				const auto* Type = &ObserveClass(Value);
				if (Type != &TForm::StaticClass() && Type != &TFrame::StaticClass() && Type != &TDataModule::StaticClass())
				{
					Fail(TFormCaptureCode::UnsupportedClass, "Behavior root must retain its form, frame or data module descriptor.");
				}
			}

			void AssignIds()
			{
				Storage_->Entries.reserve(Members_.size());
				for (std::size_t I = 0; I < Members_.size(); ++I)
				{
					At(I, TFormCapturePhase::Identity);
					(void)Object(I);
					if (!Members_[I].SeedId.empty())
					{
						Storage_->Entries.emplace_back(Members_[I].SeedId, Members_[I].Reference, Members_[I].Type);
					}
					else
					{
						std::string Id("");
						try
						{
							Id = Storage_->Counter.Next(Storage_->Reserved);
						}
						catch (const std::overflow_error&)
						{
							Fail(TFormCaptureCode::IdExhausted, "Document ID counter exhausted.");
						}
						Storage_->Entries.emplace_back(Id, Members_[I].Reference, Members_[I].Type);
					}
				}
			}

			std::size_t IndexOf(TComponent* Value, TFormCaptureCode Code = TFormCaptureCode::InvalidRelationship)
			{
				for (std::size_t I = 0; I < Members_.size(); ++I)
				{
					if (Members_[I].Reference.Get() == Value)
					{
						return I;
					}
				}
				Fail(Code, "Reference points outside the ownership closure.");
			}

			void Membership()
			{
				for (std::size_t I = 0; I < Members_.size(); ++I)
				{
					At(I, TFormCapturePhase::Membership);
					auto& Value = Object(I);
					auto* Owner = I == 0 ? nullptr : &Object(Members_[I].Owner);
					if (Value.GetOwner() != Owner)
					{
						Fail(TFormCaptureCode::InvalidRelationship, "Captured ownership changed during descriptor observation.");
					}
					std::size_t Child = 0;
					for (std::size_t J = I + 1; J < Members_.size(); ++J)
					{
						if (Members_[J].Owner == I)
						{
							At(J, TFormCapturePhase::Membership);
							auto& Member = Object(J);
							At(I, TFormCapturePhase::Membership);
							if (Child >= Value.GetComponentCount() || &Value.GetComponent(Child) != &Member)
							{
								Fail(TFormCaptureCode::InvalidRelationship, "Captured ownership order changed.");
							}
							++Child;
						}
					}
					if (Child != Value.GetComponentCount())
					{
						Fail(TFormCaptureCode::InvalidRelationship, "Captured ownership membership changed.");
					}
				}
			}

			TDocumentReference Reference(const TComponentRef<TComponent>& Ref, const TPropertyDescriptor& Property, const TFormNode& Node)
			{
				if (auto* Target = Ref.Get())
				{
					auto* Root = Target;
					std::string Path;
					while (auto* Parent = Root->GetOwner())
					{
						Path = std::string(Root->GetName()) + (Path.empty() ? "" : "." + Path);
						Root = Parent;
					}
					if (Root != Storage_->Root.Get() && TComponentAccess::As<TDataModule>(Root))
					{
						Ready(*Target);
						const std::string Name(Root->GetName());
						const TDocumentReference External(Name, Path);
						const bool FromFrame = Source_ && InheritsReference(*Source_, Node, Property.GetName(), External);
						if (!FromFrame && (!Source_ || !Source_->Modules.contains(Name)))
							Fail(TFormCaptureCode::InvalidRelationship,
								"Component " + Node.Name + " refers to undeclared data module " + Name + "." + Path);
						return External;
					}
				}
				return CaptureReference(Ref, Storage_->Entries, Property);
			}

			void Observe()
			{
				auto& Data = Storage_->Document.GetData();
				Data.Root = Storage_->Entries[0].Id;
				if (Source_)
					Data.Modules = Source_->Modules;
				Data.Nodes.reserve(Members_.size());
				Data.ZOrder.reserve(Members_.size());
				for (std::size_t I = 0; I < Members_.size(); ++I)
				{
					At(I, TFormCapturePhase::Values);
					Code_ = TFormCaptureCode::InvalidState;
					auto& Value = Object(I);
					const auto& Type = *Members_[I].Type;
					auto& Node = Data.Nodes.emplace_back();
					Node.Id = Storage_->Entries[I].Id;
					Node.Class = Type.GetName();
					Node.Name = Value.GetName();
					if (const auto* Original = Members_[I].Original)
					{
						Node.Frame = Original->Frame;
						Node.InheritedFrom = Original->InheritedFrom;
					}
					Node.Components.reserve(Value.GetComponentCount());
					for (std::size_t J = I + 1; J < Members_.size(); ++J)
					{
						if (Members_[J].Owner == I)
						{
							Node.Components.emplace_back(Storage_->Entries[J].Id);
						}
					}
					auto* Visual = Type.IsA(TControl::StaticIdentity()) ? static_cast<TControl*>(&Value) : nullptr;
					const auto* VisualParent = Visual ? Visual->AuthoredParent() : nullptr;
					const auto& PropertyType = Storage_->Components->GetCatalog().PropertyClass(
						Type, VisualParent ? &Storage_->Components->Describe(*VisualParent) : nullptr);
					for (const auto* Descriptor : PropertyType.GetEffectiveProperties())
					{
						const auto& Property = *Descriptor;
						if (Property.GetRole() != TPropertyRole::PersistentValue)
						{
							continue;
						}
						At(I, TFormCapturePhase::Values);
						Field("properties", Property.GetName());
						const auto Scalar = Visual ? Visual->CaptureDockProperty(Property) : Property.Get(Value);
						Property.Validate(Scalar);
						if (const auto* Ref = std::get_if<TComponentRef<TComponent>>(&Scalar))
						{
							Code_ = TFormCaptureCode::InvalidRelationship;
							const auto DocumentRef = Reference(*Ref, Property, Node);
							const TFormValue Converted(std::in_place_type<TDocumentReference>, DocumentRef);
							Node.Properties.emplace_back(Property.GetName(), Converted);
						}
						else
						{
							const auto Converted = CaptureFormValue(Scalar,
								[&](const auto& Ref)
								{
									return Storage_->Entries[IndexOf(Ref.Get())].Id;
								});
							Node.Properties.emplace_back(Property.GetName(), Converted);
						}
					}
					for (auto* Declaring = &Type; Declaring; Declaring = Declaring->GetBase())
					{
						for (const auto& Event : Declaring->GetDeclaredEvents())
						{
							At(I, TFormCapturePhase::Events);
							Code_ = TFormCaptureCode::InvalidBinding;
							Field("events", Event.GetName());
							auto& Slot = Event.Get(Value);
							if (Slot.GetBindingKind() == TEventBindingKind::Empty)
							{
								continue;
							}
							if (Slot.GetBindingKind() != TEventBindingKind::Named)
							{
								Fail(TFormCaptureCode::InvalidBinding, "Capture requires an empty or named event binding.");
							}
							const auto Receiver = Slot.GetReceiver();
							if (!Receiver.Get() || !Receiver.Get()->IsApplicationReady())
							{
								Fail(TFormCaptureCode::InvalidBinding, "Named receiver must be the exact live captured root.");
							}
							auto& Binding = Node.Events.emplace_back(Event.GetName(), Slot.GetSymbol());
							if (Receiver.Get() != Storage_->Root.Get())
							{
								if (!Source_)
									Fail(TFormCaptureCode::InvalidBinding, "Named receiver must be the host or an enclosing frame.");
								const auto Index = IndexOf(Receiver.Get(), TFormCaptureCode::InvalidBinding);
								const auto& Id = Storage_->Entries[Index].Id;
								const auto* Frame = Members_[Index].Original;
								if (!Members_[Index].Type->IsA(TFrame::StaticIdentity()) || !Frame || !Frame->Frame ||
									std::ranges::find(Frame->Frame->InstanceIds, Node.Id) == Frame->Frame->InstanceIds.end())
								{
									Fail(TFormCaptureCode::InvalidBinding, "Named receiver does not own the frame event.");
								}
								Binding.ReceiverId = Id;
							}
						}
					}
					At(I, TFormCapturePhase::Relationships);
					Code_ = TFormCaptureCode::InvalidRelationship;
					if (Visual)
					{
						Node.HasParent = true;
						if (auto* Parent = Visual->AuthoredParent())
						{
							Field("parent", "");
							Node.Parent = TDocumentReference(Storage_->Entries[IndexOf(Parent)].Id);
						}
					}
					if (Type.GetVisualCapabilities().AcceptsChildren && Type.IsA(TWinControl::StaticIdentity()))
					{
						auto& Order = Data.ZOrder.emplace_back(Node.Id);
						const auto Children = static_cast<TWinControl&>(Value).AuthoredChildren();
						const auto Count = Children.size();
						if (Count > Options_.Limits.ContainerEntries)
						{
							Fail(TFormCaptureCode::InvalidRelationship, "Visual order exceeds capture limits.");
						}
						Order.Children.reserve(Count);
						for (std::size_t Child = 0; Child < Count; ++Child)
						{
							Order.Children.emplace_back(Storage_->Entries[IndexOf(Children[Child])].Id);
						}
					}
				}
			}

			TCapturedForm Run()
			{
				try
				{
					auto* Root = Storage_->Root.Get();
					if (!Root)
					{
						Fail(TFormCaptureCode::InvalidState, "Capture root is incomplete or disposed.");
					}
					Ready(*Root);
					if (auto* Form = TComponentAccess::As<TForm>(Root);
						Form && (Form->GetWindowOwnerReference().GetIdentity() || Form->GetUseOwnerCommands()))
						Fail(TFormCaptureCode::InvalidState, "Capture root has an external window invocation context.");
					if (Root->GetOwner())
					{
						Fail(TFormCaptureCode::InvalidRelationship, "Capture root must be unowned.");
					}
					if (typeid(*Root) != *Storage_->RootType)
					{
						Fail(TFormCaptureCode::UnsupportedClass, "Root requires exact dynamic C++ admission.");
					}
					Collect(*Root, static_cast<std::size_t>(-1), 1, "/root");
					Descriptor();
					Membership();
					AssignIds();
					Observe();
					Phase_ = TFormCapturePhase::Validation;
					Path_ = "";
					Id_ = {};
					Storage_->Document = NormalizeForm(Storage_->Document, Storage_->Components->GetCatalog(), Options_.Limits);
					Membership();
					return TCapturedForm(std::move(Storage_));
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (const TFormError&)
				{
					throw;
				}
				catch (const TFormCaptureError&)
				{
					throw;
				}
				catch (...)
				{
					throw TFormCaptureError({ Code_, Phase_, Path_, Id_, std::current_exception() });
				}
			}
		};

		TCapturedForm CaptureTypedForm(TComponent& Root, const std::type_info& Type, const TFormCaptureOptions& Options)
		{
			return TFormGraphCapture::Root(Root, Type, Options);
		}
	}

	TCapturedForm CaptureForm(TDataModule& Root, const TFormCaptureOptions& Options)
	{
		return CaptureForm<TDataModule>(Root, Options);
	}

	TCapturedForm CaptureForm(TFrame& Root, const TFormCaptureOptions& Options)
	{
		return CaptureForm<TFrame>(Root, Options);
	}

	TCapturedForm CaptureForm(TForm& Root, const TFormCaptureOptions& Options)
	{
		return CaptureForm<TForm>(Root, Options);
	}

	TCapturedForm CaptureForm(const TLoadedForm& Loaded, const TFormCaptureOptions& Options)
	{
		return Detail::TFormGraphCapture::Loaded(Loaded, Options);
	}

	TCapturedForm CaptureForm(const TCapturedForm& Previous, const TFormCaptureOptions& Options)
	{
		return Detail::TFormGraphCapture::Previous(Previous, Options);
	}
}
