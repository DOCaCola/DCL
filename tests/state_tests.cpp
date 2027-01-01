#include "test_support.hpp"
#include <dcl/metadata.hpp>

#include <array>
#include <type_traits>

namespace DclTests::State
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;

		static_assert(!std::is_constructible_v<TConstructionMode, TCreationMode>);
		static_assert(!std::is_convertible_v<TConstructionMode, TCreationMode>);
		static_assert(TConstructionMode::Runtime().GetCreationMode() == TCreationMode::Runtime);

		struct TTrace
		{
			unsigned Calls = 0;
			unsigned Prepared = 0;
			unsigned Destroyed = 0;
			unsigned SuppressedCleanup = 0;
		};

		TLoadCoordinator* FactoryCoordinator = nullptr;
		const TConstructionContext* FactoryOverride = nullptr;
		bool FactoryCommitRejected = false;

		class TNode : public TComponent
		{
		public:
			explicit TNode(TConstructionKey Key, TTrace* Trace = nullptr)
				: TComponent(Key)
				, Event(*this)
				, Trace_(Trace)
			{
			}

			TEvent<> Event;

			void Handle(TComponent&)
			{
				if (Trace_)
				{
					++Trace_->Calls;
				}
			}

			TComponentRef<TComponent> GetTarget() const
			{
				return Target_;
			}

			void SetTarget(TComponentRef<TComponent> Value)
			{
				CheckMutable();
				if (auto* Target = Value.Get())
				{
					CheckRelationship(*Target);
				}
				Target_ = Value;
			}

			TEvent<>& GetEvent()
			{
				return Event;
			}

			static TComponentPtr<TComponent> CreateRegistered(const TConstructionContext& Context)
			{
				auto Result = MakeComponent<TNode>(FactoryOverride ? *FactoryOverride : Context);
				if (FactoryCoordinator)
					FactoryCommitRejected = Throws<std::logic_error>(
						[&]
						{
							FactoryCoordinator->Commit();
						});
				return Result;
			}

			using TIdentityClass = TNode;
			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TStateNode", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Descriptor = []
				{
					const std::array Properties{ MakeProperty<TNode, TComponentRef<TComponent>, &TNode::GetTarget, &TNode::SetTarget>("Target") };
					const std::array Events{ MakeEvent<TNode, &TNode::GetEvent>("Event") };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()),
						std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete);
				}();
				return Descriptor;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

		protected:
			~TNode() noexcept override
			{
				Event.Invoke();
				if (Trace_)
				{
					++Trace_->Destroyed;
					if (IsLoading() && !IsApplicationReady())
					{
						++Trace_->SuppressedCleanup;
					}
				}
			}

			void PrepareDisposal() noexcept override
			{
				Event.Invoke();
				if (Trace_)
				{
					++Trace_->Prepared;
				}
			}

		private:
			TTrace* Trace_;
			TComponentRef<TComponent> Target_;
		};

		class TConstructorProbe final : public TNode
		{
		public:
			TConstructorProbe(TConstructionKey Key, TTrace& Trace, TCreationMode Mode, bool Loading, TLoadCoordinator* Coordinator, bool Fail,
				TComponentRef<TNode>& ChildReference)
				: TNode(Key, &Trace)
			{
				CHECK(GetMode() == Mode && IsLoading() == Loading);
				CHECK(!IsConstructionComplete() && !IsApplicationReady());
				CHECK(!TComponentRef<TNode>(*this));
				auto& Child = Create<TNode>(&Trace);
				ChildReference = TComponentRef<TNode>(Child);
				CHECK(Child.GetMode() == Mode && Child.IsLoading() == Loading);
				CHECK(Child.IsConstructionComplete() && ChildReference.Get() == &Child);
				CHECK(!Child.IsApplicationReady());
				Child.Event.Bind<&TNode::Handle>(*this);
				Child.Event.Invoke();
				Event.Bind<&TNode::Handle>(*this);
				Event.Invoke();
				CHECK(Trace.Calls == 0);
				if (Coordinator)
				{
					CHECK(Throws<std::logic_error>(
						[&]
						{
							Coordinator->Commit();
						}));
					CHECK(Coordinator->GetState() == TLoadState::Pending);
				}
				if (Fail)
				{
					throw std::runtime_error("constructor failure");
				}
			}
		};

		void PropagationAndCommit()
		{
			TUiContext Ui;
			TTrace Trace;
			TLoadCoordinator Load(Ui);
			TComponentRef<TNode> Child;
			auto Root = MakeComponent<TConstructorProbe>(Load.GetConstructionContext(), Trace, TCreationMode::Runtime, true, &Load, false, Child);
			CHECK(Root->IsConstructionComplete() && TComponentRef<TNode>(*Root));
			CHECK(Root->IsLoading() && !Root->IsApplicationReady());
			Child.Get()->Event.Invoke();
			CHECK(Trace.Calls == 0);
			Load.Commit();
			CHECK(Load.GetState() == TLoadState::Committed);
			CHECK(!Root->IsLoading() && Root->IsApplicationReady() && Child.Get()->IsApplicationReady());
			CHECK(Trace.Calls == 0);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Load.Commit();
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Load.Abort();
				}));
			Root->Event.BindRuntime(*Root,
				[&](TComponent&)
				{
					Child.Get()->Event.Invoke();
				});
			Root->Event.Invoke();
			CHECK(Trace.Calls == 1);
			auto& Later = Root->Create<TNode>(&Trace);
			CHECK(!Later.IsLoading() && Later.GetMode() == TCreationMode::Runtime);

			TLoadCoordinator Design(Ui, TConstructionMode::Design());
			TComponentRef<TNode> DesignChild;
			TTrace DesignTrace;
			auto Preview = MakeComponent<TConstructorProbe>(
				Design.GetConstructionContext(), DesignTrace, TCreationMode::Design, true, &Design, false, DesignChild);
			Design.Commit();
			CHECK(!Preview->IsLoading() && !Preview->IsApplicationReady());
			Preview->Event.Invoke();
			DesignChild.Get()->Event.Invoke();
			CHECK(DesignTrace.Calls == 0);
			Preview->Event.BindRuntime(*Root,
				[&](TComponent&)
				{
					++Trace.Calls;
				});
			Root->Event.BindRuntime(*Preview,
				[&](TComponent&)
				{
					++Trace.Calls;
				});
			Preview->Event.Invoke();
			Root->Event.Invoke();
			CHECK(Trace.Calls == 1);

			TTrace OrdinaryTrace;
			TComponentRef<TNode> OrdinaryChild;
			auto Ordinary = MakeComponent<TConstructorProbe>(
				TConstructionContext(Ui), OrdinaryTrace, TCreationMode::Runtime, false, nullptr, false, OrdinaryChild);
			CHECK(Ordinary->IsApplicationReady() && OrdinaryChild.Get()->IsApplicationReady());
			Ordinary->Event.Invoke();
			OrdinaryChild.Get()->Event.Invoke();
			CHECK(OrdinaryTrace.Calls == 2);

			TTrace OrdinaryDesignTrace;
			TComponentRef<TNode> OrdinaryDesignChild;
			auto OrdinaryDesign = MakeComponent<TConstructorProbe>(TConstructionContext(Ui, TConstructionMode::Design()), OrdinaryDesignTrace,
				TCreationMode::Design, false, nullptr, false, OrdinaryDesignChild);
			OrdinaryDesign->Event.Invoke();
			CHECK(!OrdinaryDesign->IsLoading() && !OrdinaryDesign->IsApplicationReady());
			CHECK(OrdinaryDesignTrace.Calls == 0);
		}

		void FactoryPropagation()
		{
			TUiContext Ui;
			TClassRegistry Registry;
			Registry.Register(TComponent::StaticClass(), Dcl::MakeComponentFactory<TComponent>());
			Registry.Register(TNode::StaticClass(), &TNode::CreateRegistered);
			TLoadCoordinator Load(Ui, TConstructionMode::Design());
			FactoryCoordinator = &Load;
			auto Item = Registry.Create("TStateNode", Load.GetConstructionContext());
			FactoryCoordinator = nullptr;
			CHECK(FactoryCommitRejected && Item->GetMode() == TCreationMode::Design && Item->IsLoading());
			const TConstructionContext Runtime(Ui);
			FactoryOverride = &Runtime;
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("TStateNode", Load.GetConstructionContext());
				}));
			TLoadCoordinator Other(Ui, TConstructionMode::Design());
			const auto OtherContext = Other.GetConstructionContext();
			FactoryOverride = &OtherContext;
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("TStateNode", Load.GetConstructionContext());
				}));
			FactoryOverride = nullptr;
			Load.Commit();
			CHECK(!Item->IsLoading() && !Item->IsApplicationReady());
		}

		struct TCopyProbe
		{
			unsigned* Copies;
			TLoadCoordinator* AbortOnCopy = nullptr;

			TCopyProbe(unsigned& Count, TLoadCoordinator* Load = nullptr)
				: Copies(&Count)
				, AbortOnCopy(Load)
			{
			}

			TCopyProbe(const TCopyProbe& Other)
				: Copies(Other.Copies)
				, AbortOnCopy(Other.AbortOnCopy)
			{
				++*Copies;
				if (AbortOnCopy)
				{
					AbortOnCopy->Abort();
				}
			}

			void operator()(TComponent&) const
			{
			}
		};

		class TLookupProbe final : public TNode
		{
		public:
			TLookupProbe(TConstructionKey Key, std::function<void()> OnLookup)
				: TNode(Key)
				, OnLookup_(std::move(OnLookup))
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				OnLookup_();
				return TComponent::StaticIdentity();
			}

		private:
			const std::function<void()> OnLookup_;
		};

		void ReferenceLookupReentrancy()
		{
			TUiContext Ui;
			TLoadCoordinator Load(Ui);
			auto Source = MakeComponent<TNode>(Load.GetConstructionContext());
			auto Target = MakeComponent<TLookupProbe>(Load.GetConstructionContext(),
				[&]
				{
					Load.Abort();
				});
			const auto Property =
				MakeProperty<TNode, TComponentRef<TComponent>, &TNode::GetTarget, &TNode::SetTarget>("CheckedTarget", &TComponent::StaticIdentity());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Property.Set(*Source, TComponentRef<TComponent>(*Target));
				}));
			CHECK(!Source->GetTarget() && Load.GetState() == TLoadState::Aborted);

			TTrace Trace;
			auto Live = MakeComponent<TNode>(TConstructionContext(Ui), &Trace);
			auto DeletingTarget = MakeComponent<TLookupProbe>(TConstructionContext(Ui),
				[&]
				{
					Live.reset();
					CHECK(Trace.Destroyed == 0);
				});
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Property.Set(*Live, TComponentRef<TComponent>(*DeletingTarget));
				}));
			CHECK(!Live && Trace.Destroyed == 1);
		}

		void Boundaries()
		{
			TUiContext Ui;
			TTrace Trace;
			auto Live = MakeComponent<TNode>(TConstructionContext(Ui), &Trace);
			Live->Event.Bind<&TNode::Handle>(*Live);
			TLoadCoordinator A(Ui), B(Ui);
			auto First = MakeComponent<TNode>(A.GetConstructionContext(), &Trace);
			auto Peer = MakeComponent<TNode>(A.GetConstructionContext(), &Trace);
			auto Second = MakeComponent<TNode>(B.GetConstructionContext(), &Trace);
			const auto* Target = TNode::StaticClass().FindProperty("Target");
			Target->Set(*First, TComponentRef<TComponent>(*Peer));
			CHECK(First->GetTarget().Get() == Peer.get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target->Set(*First, TComponentRef<TComponent>(*Live));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target->Set(*Live, TComponentRef<TComponent>(*First));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target->Set(*First, TComponentRef<TComponent>(*Second));
				}));
			CHECK(First->GetTarget().Get() == Peer.get() && !Live->GetTarget());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Adopt(std::move(Second));
				}));
			CHECK(Second && Second->Owner == nullptr && First->GetComponentCount() == 0);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Live->Adopt(std::move(Peer));
				}));
			CHECK(Peer && Peer->Owner == nullptr);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Adopt(std::move(Live));
				}));
			CHECK(Live && Live->Owner == nullptr);
			unsigned Copies = 0;
			TCopyProbe Copy(Copies);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Event.BindRuntime(*Live, Copy);
				}));
			CHECK(Copies == 0);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Live->Event.Bind<&TNode::Handle>(*First);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Event.Bind<&TNode::Handle>(*Second);
				}));
			THandlerTable<TNode> Table(*Peer);
			Table.Register<&TNode::Handle>("Handle");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Live->Event.BindNamed(Table, "Handle");
				}));
			First->Event.BindNamed(Table, "Handle");
			First->Event.Invoke();
			Live->Event.Invoke();
			CHECK(Trace.Calls == 1 && First->Event.GetSymbol() == "Handle");
			First->Adopt(std::move(Peer));
			CHECK(First->GetComponentCount() == 1);
			auto Detached = First->Extract(First->GetComponent(0));
			CHECK(Detached && Detached->Owner == nullptr);
			First->Adopt(std::move(Detached));
			A.Commit();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Adopt(std::move(Second));
				}));
			B.Commit();
			First->Adopt(std::move(Second));
			CHECK(!Second && First->GetComponentCount() == 2);
			First->Event.Bind<&TNode::Handle>(*Live);
			First->Event.Invoke();
			CHECK(Trace.Calls == 2);
			auto Preview = MakeComponent<TNode>(TConstructionContext(Ui, TConstructionMode::Design()));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					First->Adopt(std::move(Preview));
				}));
			CHECK(Preview && Preview->Owner == nullptr);
			auto& DesignChild = Preview->Create<TNode>();
			CHECK(DesignChild.GetMode() == TCreationMode::Design && !DesignChild.IsLoading());
			auto RuntimeChild = MakeComponent<TNode>(TConstructionContext(Ui));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Preview->Adopt(std::move(RuntimeChild));
				}));
			CHECK(RuntimeChild && RuntimeChild->Owner == nullptr);
		}

		void ReentrantAbort()
		{
			TUiContext Ui;
			TTrace Trace;
			TLoadCoordinator Load(Ui);
			auto Source = MakeComponent<TNode>(Load.GetConstructionContext(), &Trace);
			auto Receiver = MakeComponent<TNode>(Load.GetConstructionContext(), &Trace);
			THandlerTable<TNode> Table(*Receiver);
			Table.Register<&TNode::Handle>("Original");
			Source->Event.BindNamed(Table, "Original");
			unsigned Copies = 0;
			TCopyProbe Copy(Copies, &Load);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source->Event.BindRuntime(*Receiver, Copy);
				}));
			CHECK(Copies == 1 && Load.GetState() == TLoadState::Aborted);
			CHECK(Source->Event.GetBindingKind() == TEventBindingKind::Named && Source->Event.GetSymbol() == "Original");
			Source->Event.Invoke();
			CHECK(Trace.Calls == 0 && Source->IsLoading());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source->Event.BindNamed(Table, "Original");
				}));
			const auto* Target = TNode::StaticClass().FindProperty("Target");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target->Set(*Source, TComponentRef<TComponent>(*Receiver));
				}));
			Target->Set(*Source, TComponentRef<TComponent>{});
			Source->Event.Clear();
			CHECK(Source->Event.GetBindingKind() == TEventBindingKind::Empty);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source->Adopt(std::move(Receiver));
				}));
			CHECK(Receiver && Receiver->Owner == nullptr);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Source->Create<TNode>();
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Load.Commit();
				}));
		}

		void FailureAndStateLifetime()
		{
			TUiContext Ui;
			TTrace Trace;
			TComponentRef<TNode> FailedChild;
			TLoadCoordinator Failure(Ui);
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					MakeComponent<TConstructorProbe>(
						Failure.GetConstructionContext(), Trace, TCreationMode::Runtime, true, &Failure, true, FailedChild);
				}));
			CHECK(!FailedChild && Trace.Calls == 0 && Trace.Destroyed == 2 && Trace.Prepared == 1);
			CHECK(Trace.SuppressedCleanup == 2 && Failure.GetState() == TLoadState::Pending);
			Failure.Abort();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Failure.Commit();
				}));

			TTrace RetiredTrace;
			TComponentPtr<TNode> Abandoned;
			{
				TDispatchScope Outer(Ui);
				{
					TLoadCoordinator Load(Ui);
					Abandoned = MakeComponent<TNode>(Load.GetConstructionContext(), &RetiredTrace);
					Abandoned->Event.Bind<&TNode::Handle>(*Abandoned);
					Abandoned->Create<TNode>(&RetiredTrace);
					TComponentRef<TNode> Ref(*Abandoned);
					Abandoned.reset();
					CHECK(!Ref && RetiredTrace.Prepared == 2 && RetiredTrace.Destroyed == 0);
				}
				CHECK(RetiredTrace.Destroyed == 0);
			}

			CHECK(RetiredTrace.Destroyed == 2 && RetiredTrace.SuppressedCleanup == 2 && RetiredTrace.Calls == 0);

			TTrace AbandonedTrace;
			{
				TLoadCoordinator Load(Ui);
				Abandoned = MakeComponent<TNode>(Load.GetConstructionContext(), &AbandonedTrace);
				Abandoned->Event.Bind<&TNode::Handle>(*Abandoned);
			}
			CHECK(Abandoned->IsLoading() && !Abandoned->IsApplicationReady());
			CHECK(TComponentRef<TNode>(*Abandoned).Get() == Abandoned.get());
			Abandoned->Event.Invoke();
			auto Live = MakeComponent<TNode>(TConstructionContext(Ui));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Live->Adopt(std::move(Abandoned));
				}));
			CHECK(Abandoned && Abandoned->Owner == nullptr);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					MakeComponent<TNode>(Abandoned->GetConstructionContext());
				}));
			Abandoned.reset();
			CHECK(AbandonedTrace.Destroyed == 1 && AbandonedTrace.Calls == 0);

			TTrace CommittedTrace;
			TComponentPtr<TNode> Committed;
			{
				TLoadCoordinator Load(Ui);
				Committed = MakeComponent<TNode>(Load.GetConstructionContext(), &CommittedTrace);
				Committed->Event.Bind<&TNode::Handle>(*Committed);
				Load.Commit();
			}
			CHECK(!Committed->IsLoading() && Committed->IsApplicationReady());
			Committed->Event.Invoke();
			CHECK(CommittedTrace.Calls == 1);
		}

		void ThreadsAndAllocation()
		{
			TUiContext Ui;
			TLoadCoordinator Load(Ui);
			const auto Construction = Load.GetConstructionContext();
			bool CommitRejected = false, AbortRejected = false, CreateRejected = false, StateRejected = false;
			std::thread Worker(
				[&]
				{
					CommitRejected = Throws<std::logic_error>(
						[&]
						{
							Load.Commit();
						});
					AbortRejected = Throws<std::logic_error>(
						[&]
						{
							Load.Abort();
						});
					CreateRejected = Throws<std::logic_error>(
						[&]
						{
							MakeComponent<TNode>(Construction);
						});
					StateRejected = Throws<std::logic_error>(
						[&]
						{
							Load.GetState();
						});
				});
			Worker.join();
			CHECK(CommitRejected && AbortRejected && CreateRejected && StateRejected);
			CHECK(Load.GetState() == TLoadState::Pending);

			Load.Commit();
			CHECK(Load.GetState() == TLoadState::Committed);
		}

	} // namespace

	int Entry()
	{
		Run("propagation and commit", PropagationAndCommit);
		Run("factory propagation", FactoryPropagation);
		Run("relationship boundaries", Boundaries);
		Run("abort during callable preparation", ReentrantAbort);
		Run("reference lookup reentrancy", ReferenceLookupReentrancy);
		Run("failed construction and shared state lifetime", FailureAndStateLifetime);
		Run("thread and allocation contracts", ThreadsAndAllocation);
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::State
