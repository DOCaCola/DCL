#include <dcl/metadata.hpp>
#include <dcl/windows_bars.hpp>
#include "test_support.hpp"

#include <array>
#include <cstdint>
#include <new>
#include "typed_event_component.hpp"

namespace DclTests::Events
{

	namespace
	{

		using namespace Dcl;
		using namespace DclTests;

		struct TState
		{
			bool MayDestroy = true;
			unsigned Live = 0;
			std::array<unsigned, 16> Destroyed{};
			std::array<unsigned, 32> Order{};
			std::size_t OrderCount = 0;
			std::array<TComponentRef<TComponent>, 8> Expiring{};
			std::size_t ExpiringCount = 0;

			void Destroy(unsigned Id) noexcept
			{
				CHECK(MayDestroy);
				for (std::size_t Index = 0; Index < ExpiringCount; ++Index)
				{
					CHECK(Expiring[Index].Get() == nullptr);
				}
				++Destroyed[Id];
				Order[OrderCount++] = Id;
				--Live;
			}
		};

		class TNode : public TComponent
		{
		public:
			TNode(TConstructionKey Key, TState& State, unsigned Id)
				: TComponent(Key)
				, Notify_(*this)
				, State_(State)
				, Id_(Id)
			{
				++State_.Live;
			}

			TEvent<>& GetNotify()
			{
				return Notify_;
			}

			int WrongAccessor()
			{
				return 0;
			}

			void Fire()
			{
				TDispatchScope FrameworkDispatch(GetContext());
				Notify_.Invoke();
			}

			void Hit(TComponent& Sender)
			{
				CheckMutable();
				++Hits;
				LastSender = TComponentRef<TComponent>(Sender);
			}

			void ConstHit(TComponent&) const
			{
				++ConstHits;
			}

			void NoexceptHit(TComponent&) noexcept
			{
				++Hits;
			}

			int WrongReturn(TComponent&)
			{
				return 0;
			}

			void WrongSender(const TComponent&)
			{
			}

			void WrongCount()
			{
			}

			void WrongArgument(int)
			{
			}

			using TIdentityClass = TNode;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TNode", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Descriptor = []
				{
					const std::array Events{ MakeEvent<TNode, &TNode::GetNotify>("OnNotify") };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), {}, std::vector(Events.begin(), Events.end()),
						Dcl::TClassConstruction::Abstract);
				}();
				return Descriptor;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

			unsigned Hits = 0;
			mutable unsigned ConstHits = 0;
			TComponentRef<TComponent> LastSender;

		protected:
			~TNode() noexcept override
			{
				State_.Destroy(Id_);
			}

			TState& State_;

		private:
			TEvent<> Notify_;
			unsigned Id_;
		};

		class TDerivedNode final : public TNode
		{
		public:
			TDerivedNode(TConstructionKey Key, TState& State, unsigned Id)
				: TNode(Key, State, Id)
				, Other_(*this)
			{
			}

			TEvent<>& GetOther()
			{
				return Other_;
			}

			using TIdentityClass = TDerivedNode;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TDerivedNode", &TNode::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Descriptor = []
				{
					const std::array Events{ MakeEvent<TDerivedNode, &TDerivedNode::GetOther>("OnOther") };

					return TClassDescriptor(
						StaticIdentity(), &TNode::StaticClass(), {}, std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Abstract);
				}();
				return Descriptor;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

		private:
			TEvent<> Other_;
		};

		class TConstructingRoot final : public TNode
		{
		public:
			TConstructingRoot(TConstructionKey Key, TState& State, TNode& Outside, TNode& Receiver)
				: TNode(Key, State, 0)
			{
				auto& Child = Create<TNode>(State, 1);
				Child.GetNotify().Bind<&TNode::Hit>(Receiver);
				Child.Fire();
				CHECK(Receiver.Hits == 0);
				auto& ChildReceiver = Create<TNode>(State, 2);
				Outside.GetNotify().Bind<&TNode::Hit>(ChildReceiver);
				Outside.Fire();
				CHECK(ChildReceiver.Hits == 0);
				Outside.GetNotify().Bind<&TNode::Hit>(*this);
				Outside.Fire();
				CHECK(Hits == 0);
				THandlerTable<TConstructingRoot> Table(*this);
				Table.Register<&TNode::Hit>("RootHit");
				Child.GetNotify().BindNamed(Table, "RootHit");
				Child.Fire();
				GetNotify().Bind<&TNode::Hit>(*this);
				Fire();
				CHECK(Hits == 0);
			}
		};

		class TDisposePeer final : public TNode
		{
		public:
			TDisposePeer(TConstructionKey Key, TState& State, unsigned Id, TComponentPtr<TNode>& Peer)
				: TNode(Key, State, Id)
				, Peer_(Peer)
			{
			}

		protected:
			~TDisposePeer() noexcept override
			{
				Peer_.reset();
			}

		private:
			TComponentPtr<TNode>& Peer_;
		};

		struct TConstructionFailure
		{
		};

		class TFailingRoot final : public TNode
		{
		public:
			TFailingRoot(TConstructionKey Key, TState& State, TNode& Receiver, TComponentRef<TNode>& ChildRef)
				: TNode(Key, State, 0)
			{
				auto& Child = Create<TNode>(State, 1);
				ChildRef = TComponentRef<TNode>(Child);
				Child.GetNotify().Bind<&TNode::Hit>(Receiver);
				Child.Fire();
				CHECK(Receiver.Hits == 0);
				throw TConstructionFailure{};
			}
		};

		template<auto Method>
		concept TCanBind = requires(TEvent<>& Event, TNode& Node) { Event.Bind<Method>(Node); };

		template<auto Method>
		concept TCanRegister = requires(THandlerTable<TNode>& Table) { Table.Register<Method>("Handler"); };

		template<class F>
		concept TCanBindRuntime = requires(TEvent<>& Event, TNode& Node, F Callback) { Event.BindRuntime(Node, Callback); };

		template<auto Accessor>
		concept TCanDescribe = requires { MakeEvent<TNode, Accessor>("Event"); };

		static_assert(!std::is_copy_constructible_v<TEvent<>> && !std::is_move_constructible_v<TEvent<>>);
		static_assert(!std::is_copy_constructible_v<TDispatchScope> && !std::is_move_constructible_v<TDispatchScope>);
		static_assert(TCanBind<&TNode::Hit> && TCanBind<&TNode::ConstHit> && TCanBind<&TNode::NoexceptHit>);
		static_assert(!TCanBind<&TNode::WrongReturn> && !TCanBind<&TNode::WrongSender>);
		static_assert(!TCanBind<&TNode::WrongCount> && !TCanBind<&TNode::WrongArgument>);
		static_assert(!TCanRegister<&TNode::WrongReturn> && !TCanRegister<&TNode::WrongSender>);
		static_assert(!TCanBind<static_cast<void (TNode::*)(TComponent&)>(nullptr)>);
		static_assert(TCanBindRuntime<decltype([](TComponent&) {})>);
		static_assert(!TCanBindRuntime<decltype([](const TComponent&) {})>);
		static_assert(!TCanBindRuntime<decltype([](TComponent&) { return 1; })>);
		static_assert(!TCanBindRuntime<decltype([](auto&) {})>);
		static_assert(TCanDescribe<&TNode::GetNotify> && !TCanDescribe<&TNode::WrongAccessor>);

		void BindingAndNamedLifetime()
		{
			TUiContext Context;
			TUiContext ForeignContext;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Empty);
			Source->Fire();
			CHECK(Receiver->Hits == 0);
			Source->GetNotify().Bind<&TNode::Hit>(*Receiver);
			Source->Fire();
			CHECK(Receiver->Hits == 1 && Receiver->LastSender.Get() == Source.get());
			Source->GetNotify().Bind<&TNode::ConstHit>(*Receiver);
			Source->Fire();
			CHECK(Receiver->ConstHits == 1 && Receiver->Hits == 1);
			Source->GetNotify().Bind<&TNode::NoexceptHit>(*Receiver);
			Source->Fire();
			CHECK(Receiver->Hits == 2);
			{
				THandlerTable<TNode> Handlers(*Receiver);
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Handlers.Register<&TNode::Hit>("");
					}));
				Handlers.Register<&TNode::Hit>("Hit");
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Handlers.Register<&TNode::Hit>("Hit");
					}));
				Source->GetNotify().BindNamed(Handlers, "Hit");
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Source->GetNotify().BindNamed(Handlers, "Unknown");
					}));
				CHECK(Source->GetNotify().GetSymbol() == "Hit");
			}
			Source->Fire();
			CHECK(Receiver->Hits == 3);
			CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Named);
			CHECK(Source->GetNotify().GetReceiver().Get() == Receiver.get());
			const auto ReceiverId = Receiver->GetIdentity();
			auto Foreign = MakeComponent<TNode>(TConstructionContext(ForeignContext), State, 2);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source->GetNotify().Bind<&TNode::Hit>(*Foreign);
				}));
			CHECK(Source->GetNotify().GetSymbol() == "Hit");
			unsigned Calls = 0;
			Source->GetNotify().BindRuntime(*Receiver,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == Source.get());
					++Calls;
				});
			CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Runtime);
			CHECK(Source->GetNotify().GetSymbol().empty());
			Source->Fire();
			CHECK(Calls == 1);
			Source->GetNotify().Clear();
			Source->Fire();
			CHECK(Calls == 1 && Source->GetNotify().GetBindingKind() == TEventBindingKind::Empty);
			{
				THandlerTable<TNode> Table(*Receiver);
				Table.Register<&TNode::Hit>("ExpiredHit");
				Source->GetNotify().BindNamed(Table, "ExpiredHit");
				Receiver.reset();
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Source->GetNotify().BindNamed(Table, "ExpiredHit");
					}));
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Table.Register<&TNode::Hit>("Another");
					}));
			}
			Source->Fire();
			CHECK(Source->GetNotify().GetSymbol() == "ExpiredHit");
			CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Named);
			CHECK(!Source->GetNotify().GetReceiver());
			CHECK(Source->GetNotify().GetReceiver().GetIdentity() == ReceiverId);
		}

		void ConstructionAndThreadAffinity()
		{
			TUiContext Context;
			TState State;
			auto Outside = MakeComponent<TNode>(TConstructionContext(Context), State, 3);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 4);
			auto Root = MakeComponent<TConstructingRoot>(TConstructionContext(Context), State, *Outside, *Receiver);
			Outside->Fire();
			CHECK(Root->Hits == 1);
			static_cast<TNode&>(Root->GetComponent(0)).Fire();
			Root->Fire();
			CHECK(Root->Hits == 3);
			CHECK(Receiver->Hits == 0);
			bool InvokeRejected = false, BindRejected = false, ClearRejected = false, ScopeRejected = false;
			std::thread Other(
				[&]
				{
					InvokeRejected = Throws<std::logic_error>(
						[&]
						{
							Outside->Fire();
						});
					BindRejected = Throws<std::logic_error>(
						[&]
						{
							Outside->GetNotify().Bind<&TNode::Hit>(*Receiver);
						});
					ClearRejected = Throws<std::logic_error>(
						[&]
						{
							Outside->GetNotify().Clear();
						});
					ScopeRejected = Throws<std::logic_error>(
						[&]
						{
							TDispatchScope Scope(Context);
						});
				});
			Other.join();
			CHECK(InvokeRejected && BindRejected && ClearRejected && ScopeRejected);
		}

		struct TCallableWitness
		{
			unsigned& Destroyed;

			~TCallableWitness() noexcept
			{
				++Destroyed;
			}
		};

		void StableSnapshotAndRebinding()
		{
			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			unsigned CallableDestroyed = 0;
			unsigned FirstCalls = 0;
			auto Witness = std::make_shared<TCallableWitness>(CallableDestroyed);
			Source->GetNotify().BindRuntime(*Receiver,
				[&, Witness](TComponent&)
				{
					++FirstCalls;
					Source->GetNotify().Clear();
					CHECK(CallableDestroyed == 0 && Witness != nullptr);
					Source->Fire();
					CHECK(FirstCalls == 1);
					Source->GetNotify().BindRuntime(*Receiver,
						[&](TComponent& Sender)
						{
							Receiver->Hit(Sender);
						});
					CHECK(CallableDestroyed == 0);
				});
			Witness.reset();
			Source->Fire();
			CHECK(FirstCalls == 1 && CallableDestroyed == 1 && Receiver->Hits == 0);
			Source->Fire();
			CHECK(Receiver->Hits == 1);
		}

		void SourceReceiverAndSelfDisposal()
		{
			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			TComponentRef<TNode> SourceRef(*Source);
			State.Expiring[0] = SourceRef;
			State.ExpiringCount = 1;
			Source->GetNotify().BindRuntime(*Receiver,
				[&](TComponent&)
				{
					State.MayDestroy = false;
					Source.reset();
					CHECK(!SourceRef && State.Destroyed[0] == 0);
					State.MayDestroy = true;
				});
			{
				TDispatchScope Outer(Context);
				Source->Fire();
				CHECK(State.Destroyed[0] == 0 && !SourceRef);
			}
			CHECK(State.Destroyed[0] == 1 && State.Live == 1);
			State.ExpiringCount = 0;
			Source = MakeComponent<TNode>(TConstructionContext(Context), State, 2);
			TComponentRef<TNode> ReceiverRef(*Receiver);
			Source->GetNotify().BindRuntime(*Receiver,
				[&](TComponent&)
				{
					State.MayDestroy = false;
					Receiver.reset();
					CHECK(!ReceiverRef && State.Destroyed[1] == 0);
					State.MayDestroy = true;
				});
			Source->Fire();
			CHECK(State.Destroyed[1] == 1);
			Source->Fire();
			CHECK(State.Destroyed[1] == 1);
			auto Self = MakeComponent<TNode>(TConstructionContext(Context), State, 3);
			TComponentRef<TNode> SelfRef(*Self);
			Self->GetNotify().BindRuntime(*Self,
				[&](TComponent&)
				{
					State.MayDestroy = false;
					Self.reset();
					CHECK(!SelfRef && State.Destroyed[3] == 0);
					State.MayDestroy = true;
				});
			Self->Fire();
			CHECK(State.Destroyed[3] == 1);
		}

		void NestedRootDisposal()
		{
			TUiContext Context;
			TState State;
			auto Root = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto& Source = Root->Create<TNode>(State, 1);
			auto& Receiver = Root->Create<TNode>(State, 2);
			auto OtherRoot = MakeComponent<TNode>(TConstructionContext(Context), State, 3);
			auto& OtherSource = OtherRoot->Create<TNode>(State, 4);
			State.Expiring = { TComponentRef<TComponent>(*Root), TComponentRef<TComponent>(Source), TComponentRef<TComponent>(Receiver),
				TComponentRef<TComponent>(*OtherRoot), TComponentRef<TComponent>(OtherSource) };
			State.ExpiringCount = 5;
			OtherSource.GetNotify().BindRuntime(*OtherRoot,
				[&](TComponent&)
				{
					Root.reset();
					OtherRoot.reset();
					for (std::size_t Index = 0; Index < 5; ++Index)
					{
						CHECK(!State.Expiring[Index]);
					}
					CHECK(State.OrderCount == 0);
				});
			Source.GetNotify().BindRuntime(Receiver,
				[&](TComponent&)
				{
					State.MayDestroy = false;
					OtherSource.Fire();
					CHECK(State.OrderCount == 0);
					CHECK(!State.Expiring[1] && !State.Expiring[2]);
					State.MayDestroy = true;
				});
			Source.Fire();
			CHECK(State.Live == 0 && State.OrderCount == 5);
			CHECK((State.Order[0] == 0 && State.Order[1] == 2 && State.Order[2] == 1));
			CHECK(State.Order[3] == 3 && State.Order[4] == 4);
			for (unsigned Id = 0; Id < 5; ++Id)
			{
				CHECK(State.Destroyed[Id] == 1);
			}
		}

		struct TUserFailure
		{
		};

		void ExceptionAndDestructorRetirement()
		{
			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 7);
			auto PeerLast = MakeComponent<TNode>(TConstructionContext(Context), State, 6);
			TComponentPtr<TNode> Peer = MakeComponent<TDisposePeer>(TConstructionContext(Context), State, 5, PeerLast);
			auto Root = MakeComponent<TDisposePeer>(TConstructionContext(Context), State, 0, Peer);
			auto& First = Root->Create<TNode>(State, 1);
			First.Create<TNode>(State, 2);
			auto& Last = Root->Create<TNode>(State, 3);
			Last.Create<TNode>(State, 4);
			TComponentRef<TNode> RootRef(*Root);
			Source->GetNotify().BindRuntime(*Root,
				[&](TComponent&)
				{
					State.MayDestroy = false;
					Root.reset();
					CHECK(!RootRef && State.OrderCount == 0);
					State.MayDestroy = true;
					throw TUserFailure{};
				});
			CHECK(Throws<TUserFailure>(
				[&]
				{
					Source->Fire();
				}));
			CHECK(State.Live == 1 && !Peer && !PeerLast);
			const std::array<unsigned, 7> Expected{ 0, 3, 4, 1, 2, 5, 6 };
			CHECK(State.OrderCount == Expected.size());
			for (std::size_t Index = 0; Index < Expected.size(); ++Index)
			{
				CHECK(State.Order[Index] == Expected[Index]);
				CHECK(State.Destroyed[Expected[Index]] == 1);
			}
			Source->Fire();
			CHECK(State.OrderCount == 7);
		}

		void RuntimeCallableStorage()
		{
			struct alignas(32) TAlignedHandler
			{
				std::size_t& Last;
				bool& Reject;
				int& Copies;
				std::size_t Count = 0;

				TAlignedHandler(std::size_t& Result, bool& Fail, int& Live)
					: Last(Result)
					, Reject(Fail)
					, Copies(Live)
				{
					++Copies;
				}

				TAlignedHandler(const TAlignedHandler& Other)
					: Last(Other.Last)
					, Reject(Other.Reject)
					, Copies(Other.Copies)
					, Count(Other.Count)
				{
					if (Reject)
						throw TUserFailure{};
					++Copies;
				}

				~TAlignedHandler()
				{
					--Copies;
				}

				void operator()(TComponent&)
				{
					CHECK(reinterpret_cast<std::uintptr_t>(this) % alignof(TAlignedHandler) == 0);
					Last = ++Count;
				}
			};

			TUiContext Context;
			TState State;
			std::size_t Last = 0;
			bool Reject = false;
			int Copies = 0;
			TAlignedHandler Handler(Last, Reject, Copies);
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			auto& Event = Source->GetNotify();
			Event.BindRuntime(*Receiver, Handler);
			Source->Fire();
			CHECK(Last == 1 && Handler.Count == 0 && Copies == 2);
			Reject = true;
			CHECK(Throws<TUserFailure>(
				[&]
				{
					Event.BindRuntime(*Receiver, Handler);
				}));
			Source->Fire();
			CHECK(Last == 2 && Copies == 2);
			void (*Empty)(TComponent&) = nullptr;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Event.BindRuntime(*Receiver, Empty);
				}));
			Source->Fire();
			CHECK(Last == 3);
			Event.BindRuntime(*Receiver,
				[&Last, Count = std::size_t{ 5 }](TComponent&) mutable
				{
					Last = ++Count;
				});
			CHECK(Copies == 1);
			Source->Fire();
			Source->Fire();
			CHECK(Last == 7);
		}

		void AllocationAndValidationGuarantees()
		{
			TUiContext Context;
			TState State;
			auto Root = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto& Source = Root->Create<TNode>(State, 1);
			auto& Receiver = Root->Create<TNode>(State, 2);
			THandlerTable<TNode> Table(Receiver);
			Table.Register<&TNode::Hit>("Old");
			Source.GetNotify().BindNamed(Table, "Old");

			CHECK(Source.GetNotify().GetSymbol() == "Old");
			Source.Fire();
			CHECK(Receiver.Hits == 1);

			CHECK(Source.GetNotify().GetSymbol() == "Old");

			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source.GetNotify().BindNamed(Table, "New");
				}));
			CHECK(Source.GetNotify().GetSymbol() == "Old");
			const std::function<void(TComponent&)> Empty;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Source.GetNotify().BindRuntime(Receiver, Empty);
				}));
			CHECK(Source.GetNotify().GetSymbol() == "Old");
			State.Expiring = { TComponentRef<TComponent>(*Root), TComponentRef<TComponent>(Source), TComponentRef<TComponent>(Receiver) };
			State.ExpiringCount = 3;
			Source.GetNotify().BindRuntime(Receiver,
				[&](TComponent&)
				{
					State.MayDestroy = false;

					Root.reset();
					CHECK(State.OrderCount == 0);
					State.MayDestroy = true;
				});
			{
				TDispatchScope Outer(Context);
				Source.Fire();
				CHECK(State.OrderCount == 0 && !State.Expiring[0]);
			}

			CHECK(State.Live == 0 && State.OrderCount == 3);
		}

		void EventDescriptors()
		{
			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TDerivedNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			const auto& Type = Source->StaticClass();
			CHECK(Type.GetDeclaredEvents().size() == 1);
			CHECK(Type.FindEvent("Missing") == nullptr);
			CHECK(Type.FindProperty("Name") != nullptr);
			const auto& Event = *Type.FindEvent("OnNotify");
			CHECK(Event.GetSignature() == TEvent<>::Signature());
			Event.Get(*Source).As<>().Bind<&TNode::Hit>(*Receiver);
			Source->Fire();
			CHECK(Receiver->Hits == 1);
			Type.FindEvent("OnOther")->Get(*Source).As<>().Bind<&TNode::Hit>(*Receiver);
			Source->GetOther().Invoke();
			CHECK(Receiver->Hits == 2);
			auto Wrong = MakeComponent<TComponent>(TConstructionContext(Context));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Event.Get(*Wrong);
				}));
			const std::array Shadow{ MakeEvent<TDerivedNode, &TDerivedNode::GetOther>("OnNotify") };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Invalid_Identity("Shadow", &TNode::StaticIdentity());
					TClassDescriptor Invalid(
						Invalid_Identity, &TNode::StaticClass(), {}, std::vector(Shadow.begin(), Shadow.end()), Dcl::TClassConstruction::Abstract);
				}));
			const std::array Repeated{ MakeEvent<TNode, &TNode::GetNotify>("Notify"), MakeEvent<TNode, &TNode::GetNotify>("Notify") };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Invalid_Identity("Repeated", nullptr);
					TClassDescriptor Invalid(
						Invalid_Identity, nullptr, {}, std::vector(Repeated.begin(), Repeated.end()), Dcl::TClassConstruction::Abstract);
				}));
		}

		void ExpiredSourceAndConstructionUnwinding()
		{
			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 3);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 4);
			TEvent<> Slot(*Source);
			Slot.Bind<&TNode::Hit>(*Receiver);
			Slot.Invoke();
			CHECK(Receiver->Hits == 1);
			Source.reset();
			Slot.Invoke();
			CHECK(Receiver->Hits == 1 && State.Destroyed[3] == 1);
			Receiver->Hits = 0;
			TComponentRef<TNode> ChildRef;
			{
				TDispatchScope Dispatch(Context);
				CHECK(Throws<TConstructionFailure>(
					[&]
					{
						MakeComponent<TFailingRoot>(TConstructionContext(Context), State, *Receiver, ChildRef);
					}));
				CHECK(!ChildRef && State.Destroyed[1] == 0);
				// C++ must unwind the unpublished root immediately; its completed child retires.
				CHECK(State.Destroyed[0] == 1);
			}
			CHECK(State.Destroyed[1] == 1 && Receiver->Hits == 0);
		}

		struct TDisposeOnCopy
		{
			TComponentPtr<TNode>* Target;
			TState* State;
			unsigned Id;
			TComponentRef<TNode> Reference;

			TDisposeOnCopy(TComponentPtr<TNode>& Value, TState& Trace, unsigned Marker)
				: Target(&Value)
				, State(&Trace)
				, Id(Marker)
				, Reference(*Value)
			{
			}

			TDisposeOnCopy(const TDisposeOnCopy& Other)
				: Target(Other.Target)
				, State(Other.State)
				, Id(Other.Id)
				, Reference(Other.Reference)
			{
				State->MayDestroy = false;
				Target->reset();
				CHECK(!Reference && State->Destroyed[Id] == 0);
				State->MayDestroy = true;
			}

			void operator()(TComponent&) const
			{
			}
		};

		void CallablePreparationDisposal()
		{
			{
				TUiContext Context;
				TState State;
				auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
				auto OldReceiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
				auto NewReceiver = MakeComponent<TNode>(TConstructionContext(Context), State, 2);
				{
					THandlerTable<TNode> Table(*OldReceiver);
					Table.Register<&TNode::Hit>("Old");
					Source->GetNotify().BindNamed(Table, "Old");
				}
				TDisposeOnCopy Callback(NewReceiver, State, 2);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Source->GetNotify().BindRuntime(*NewReceiver, Callback);
					}));
				CHECK(!NewReceiver && State.Destroyed[2] == 1);
				CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Named);
				CHECK(Source->GetNotify().GetSymbol() == "Old");
				Source->Fire();
				CHECK(OldReceiver->Hits == 1);
			}
			{
				TUiContext Context;
				TState State;
				auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
				auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
				TComponentRef<TNode> SourceRef(*Source);
				Source->GetNotify().Bind<&TNode::Hit>(*Receiver);
				TDisposeOnCopy Callback(Source, State, 0);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Source->GetNotify().BindRuntime(*Receiver, Callback);
					}));
				CHECK(!SourceRef && State.Destroyed[0] == 1 && Receiver->Hits == 0);
			}
		}

		struct TDestructorAction
		{
			explicit TDestructorAction(std::function<void()> Function)
				: Action(std::move(Function))
			{
			}

			~TDestructorAction() noexcept
			{
				Action();
			}

			std::function<void()> Action;
		};

		void OldCallableDestructorDisposal()
		{
			for (unsigned Operation = 0; Operation < 4; ++Operation)
			{
				TUiContext Context;
				TState State;
				auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
				auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
				THandlerTable<TNode> Named(*Receiver);
				Named.Register<&TNode::Hit>("Replacement");
				TComponentRef<TNode> SourceRef(*Source);
				unsigned CleanupCalls = 0;
				auto Action = std::make_shared<TDestructorAction>(
					[&]
					{
						++CleanupCalls;
						State.MayDestroy = false;
						const auto Expected = Operation == 0 ? TEventBindingKind::Empty
							: Operation == 3                 ? TEventBindingKind::Named
															 : TEventBindingKind::Runtime;
						CHECK(Source->GetNotify().GetBindingKind() == Expected);
						Source.reset();
						CHECK(!SourceRef && State.Destroyed[0] == 0);
						State.MayDestroy = true;
					});
				Source->GetNotify().BindRuntime(*Receiver, [Action](TComponent&) {});
				Action.reset();
				if (Operation == 0)
				{
					Source->GetNotify().Clear();
				}
				else if (Operation == 1)
				{
					Source->GetNotify().Bind<&TNode::Hit>(*Receiver);
				}
				else if (Operation == 2)
				{
					Source->GetNotify().BindRuntime(*Receiver, [](TComponent&) {});
				}
				else
				{
					Source->GetNotify().BindNamed(Named, "Replacement");
				}
				CHECK(!Source && State.Destroyed[0] == 1 && CleanupCalls == 1);
			}

			TUiContext Context;
			TState State;
			auto Source = MakeComponent<TNode>(TConstructionContext(Context), State, 0);
			auto Receiver = MakeComponent<TNode>(TConstructionContext(Context), State, 1);
			unsigned CleanupCalls = 0;
			auto Action = std::make_shared<TDestructorAction>(
				[&]
				{
					++CleanupCalls;
					State.MayDestroy = false;
					CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Runtime);
					Source->GetNotify().Clear();
					Receiver.reset();
					CHECK(State.Destroyed[1] == 0);
					State.MayDestroy = true;
				});
			Source->GetNotify().BindRuntime(*Receiver, [Action](TComponent&) {});
			Action.reset();
			Source->GetNotify().Bind<&TNode::Hit>(*Receiver);
			CHECK(CleanupCalls == 1 && State.Destroyed[1] == 1);
			CHECK(Source->GetNotify().GetBindingKind() == TEventBindingKind::Empty);
			Source->Fire();
		}

#include "event_source_validation_tests.inc"
#include "typed_event_tests.inc"

	} // namespace

	int Entry()
	{
		using namespace DclTests;
		Run("Open typed signature identity and dispatch", TypedEventIdentityAndDispatch);
		Run("Typed event lifetime and reentry", TypedEventLifetimeAndReentry);
		Run("member/runtime/named slots and expired receivers", BindingAndNamedLifetime);
		Run("construction ancestry and thread affinity", ConstructionAndThreadAffinity);
		Run("self-clear/rebind retains active callable snapshot", StableSnapshotAndRebinding);
		Run("sender, receiver, self disposal and outer dispatch retention", SourceReceiverAndSelfDisposal);
		Run("nested callbacks dispose both owned roots once", NestedRootDisposal);
		Run("exception cleanup, reverse subtree release, destructor-triggered retirement", ExceptionAndDestructorRetirement);
		Run("runtime callable storage and failed replacement", RuntimeCallableStorage);
		Run("failed binding preserves identity; disposal needs no allocation", AllocationAndValidationGuarantees);
		Run("inherited event metadata and checked receiver", EventDescriptors);
		Run("expired source suppression and constructor unwind inside dispatch", ExpiredSourceAndConstructionUnwinding);
		Run("callable copies dispose targets without caller dispatch scope", CallablePreparationDisposal);
		Run("old callable cleanup disposes/reenters all slot mutation forms", OldCallableDestructorDisposal);
		Run("source validation after callable preparation preserves bindings", SourceValidationBoundary);
		std::printf("%u checks, %u failures (checks active in Debug and Release)\n", Checks, Failures);
		return Failures == 0 ? 0 : 1;
	}

} // namespace DclTests::Events
