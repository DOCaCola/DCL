#include <dcl/form_components.hpp>
#include "test_support.hpp"
#include "../src/platform/windows/native_command_ids.hpp"

#include <array>
#include <cstdio>
#include <limits>
#include <new>
#include <type_traits>

namespace DclTests::Core
{

	namespace
	{

		using namespace Dcl;
		using namespace DclTests;

		struct TTrace
		{
			int Live = 0;
			std::array<int, 32> DestructionOrder{};
			std::size_t DestructionCount = 0;
			std::array<TComponentRef<TComponent>, 4> Watched{};
			bool CheckInvalidation = false;
			unsigned DerivedDestructorChecks = 0;

			void CheckReferences() noexcept
			{
				if (CheckInvalidation)
				{
					for (const auto& Reference : Watched)
					{
						CHECK(Reference.Get() == nullptr);
					}
					++DerivedDestructorChecks;
				}
			}
		};

		class TProbe : public TComponent
		{
		public:
			TProbe(TConstructionKey Key, TTrace& Trace, int Marker)
				: TComponent(Key)
				, Trace_(Trace)
				, Marker_(Marker)
			{
				++Trace_.Live;
			}

		protected:
			~TProbe() noexcept override
			{
				Trace_.CheckReferences();
				Trace_.DestructionOrder[Trace_.DestructionCount++] = Marker_;
				--Trace_.Live;
			}

			TTrace& Trace_;

		private:
			int Marker_;
		};

		struct TMemberWitness
		{
			TTrace& Trace;

			~TMemberWitness() noexcept
			{
				Trace.CheckReferences();
			}
		};

		class TDerivedProbe final : public TProbe
		{
		public:
			TDerivedProbe(TConstructionKey Key, TTrace& Trace, int Marker)
				: TProbe(Key, Trace, Marker)
				, Witness_{ Trace }
			{
			}

		protected:
			~TDerivedProbe() noexcept override
			{
				Trace_.CheckReferences();
			}

		private:
			TMemberWitness Witness_;
		};

		struct TConstructionFailure
		{
		};

		class TFailingComponent final : public TComponent
		{
		public:
			TFailingComponent(TConstructionKey Key, TTrace& Trace, TComponentRef<TComponent>& RootReference, TComponentRef<TProbe>& ChildReference)
				: TComponent(Key)
			{
				RootReference = TComponentRef<TComponent>(*this);
				CHECK(RootReference.Get() == nullptr);
				auto& Child = Create<TProbe>(Trace, 19);
				ChildReference = TComponentRef<TProbe>(Child);
				CHECK(ChildReference.Get() == &Child);
				throw TConstructionFailure{};
			}
		};

		class TTarget : public TComponent
		{
		public:
			explicit TTarget(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			using TIdentityClass = TTarget;
			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TTarget", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}
		};

		class TTargetChild final : public TTarget
		{
		public:
			explicit TTargetChild(TConstructionKey Key)
				: TTarget(Key)
			{
			}

			using TIdentityClass = TTargetChild;
			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TTargetChild", &TTarget::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					return TClassDescriptor(StaticIdentity(), &TTarget::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}
		};

		class TMeasurement : public TComponent
		{
		public:
			explicit TMeasurement(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			std::int64_t GetValue() const
			{
				GetContext().CheckThread();
				return Value_;
			}

			void SetValue(std::int64_t Value)
			{
				CheckMutable();
				if (Value < 0 || Value > 100)
				{
					throw std::out_of_range("Measurement must be between zero and 100.");
				}
				Value_ = Value;
			}

			TComponentRef<TComponent> GetTarget() const
			{
				GetContext().CheckThread();
				return Target_;
			}

			void SetTarget(TComponentRef<TComponent> Target)
			{
				CheckMutable();
				if (const auto* Value = Target.Get())
				{
					if (!dynamic_cast<const TTarget*>(Value) || &Value->GetContext() != &GetContext())
					{
						throw std::invalid_argument("Measurement target must be a local TTarget.");
					}
				}
				Target_ = Target;
			}

			using TIdentityClass = TMeasurement;
			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TMeasurement", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					const std::array Properties{ MakeProperty<TMeasurement, std::int64_t, &TMeasurement::GetValue, &TMeasurement::SetValue>("Value"),
						MakeReadOnlyProperty<TMeasurement, std::int64_t, &TMeasurement::GetValue>("ReadOnlyValue"),
						MakeProperty<TMeasurement, TComponentRef<TComponent>, &TMeasurement::GetTarget, &TMeasurement::SetTarget>(
							"Target", &TTarget::StaticIdentity()) };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
						Dcl::TClassConstruction::Concrete);
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

		private:
			std::int64_t Value_ = 0;
			TComponentRef<TComponent> Target_;
		};

		class TExtendedMeasurement final : public TMeasurement
		{
		public:
			explicit TExtendedMeasurement(TConstructionKey Key)
				: TMeasurement(Key)
			{
			}

			std::int64_t GetStep() const
			{
				GetContext().CheckThread();
				return Step_;
			}

			void SetStep(std::int64_t Step)
			{
				CheckMutable();
				if (Step < 1 || Step > 10)
				{
					throw std::out_of_range("Step must be between one and ten.");
				}
				Step_ = Step;
			}

			using TIdentityClass = TExtendedMeasurement;
			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TExtendedMeasurement", &TMeasurement::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					const std::array Properties{
						MakeProperty<TExtendedMeasurement, std::int64_t, &TExtendedMeasurement::GetStep, &TExtendedMeasurement::SetStep>("Step")
					};

					return TClassDescriptor(StaticIdentity(), &TMeasurement::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
						Dcl::TClassConstruction::Concrete);
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

		private:
			std::int64_t Step_ = 1;
		};

		static_assert(!std::is_copy_constructible_v<TComponent>);
		static_assert(!std::is_move_constructible_v<TComponent>);
		static_assert(!std::is_destructible_v<TComponent>);
		static_assert(!std::is_default_constructible_v<TConstructionKey>);
		static_assert(std::derived_from<TExtendedMeasurement, TComponent>);

		template<class TInteger>
		class TIntegerValue final : public TComponent
		{
		public:
			TIntegerValue(TConstructionKey Key, TInteger Initial)
				: TComponent(Key)
				, Value_(Initial)
			{
			}

			TInteger GetValue() const
			{
				GetContext().CheckThread();
				return Value_;
			}

			void SetValue(TInteger Value)
			{
				CheckMutable();
				++SetterCalls;
				Value_ = Value;
			}

			unsigned SetterCalls = 0;

		private:
			TInteger Value_;
		};

		class TReferenceInteger final : public TComponent
		{
		public:
			explicit TReferenceInteger(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			const std::uint64_t& GetValue() const
			{
				GetContext().CheckThread();
				return Value_;
			}

			void SetValue(const std::uint64_t& Value)
			{
				CheckMutable();
				++SetterCalls;
				Value_ = Value;
			}

			unsigned SetterCalls = 0;

		private:
			std::uint64_t Value_ = 0;
		};

		class TUnsupportedInteger : public TComponent
		{
		public:
			int GetInteger() const
			{
				return 0;
			}

			double GetFloating() const
			{
				return 0;
			}

			bool GetBoolean() const
			{
				return false;
			}

			void SetInteger(int)
			{
			}

			void SetFloating(double)
			{
			}

			void SetBoolean(bool)
			{
			}

			void SetMutable(int&)
			{
			}
		};

		template<auto Getter, auto Setter>
		concept TCanRegisterInteger = requires { MakeProperty<TUnsupportedInteger, std::int64_t, Getter, Setter>("Value"); };

		template<auto Getter>
		concept TCanRegisterReadOnlyInteger = requires { MakeReadOnlyProperty<TUnsupportedInteger, std::int64_t, Getter>("Value"); };

		static_assert(TCanRegisterInteger<&TUnsupportedInteger::GetInteger, &TUnsupportedInteger::SetInteger>);
		static_assert(!TCanRegisterInteger<&TUnsupportedInteger::GetFloating, &TUnsupportedInteger::SetInteger>);
		static_assert(!TCanRegisterInteger<&TUnsupportedInteger::GetBoolean, &TUnsupportedInteger::SetInteger>);
		static_assert(!TCanRegisterInteger<&TUnsupportedInteger::GetInteger, &TUnsupportedInteger::SetFloating>);
		static_assert(!TCanRegisterInteger<&TUnsupportedInteger::GetInteger, &TUnsupportedInteger::SetBoolean>);
		static_assert(!TCanRegisterInteger<&TUnsupportedInteger::GetInteger, &TUnsupportedInteger::SetMutable>);
		static_assert(!TCanRegisterReadOnlyInteger<&TUnsupportedInteger::GetFloating>);
		static_assert(!TCanRegisterReadOnlyInteger<&TUnsupportedInteger::GetBoolean>);

		void OwnershipAndNames()
		{
			TUiContext Context;
			TTrace Trace;
			auto Root = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 0);
			CHECK(Root->GetOwner() == nullptr);
			CHECK(Root->GetName().empty());
			Root->Name = "Root";
			CHECK(Root->Name == "Root");

			auto First = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 1);
			auto* FirstAddress = First.get();
			First->SetName("Child");
			const auto Identity = First->GetIdentity();
			TComponentRef<TDerivedProbe> Reference(*First);
			auto& Adopted = Root->Adopt(std::move(First));
			CHECK(!First);
			CHECK(&Adopted == FirstAddress);
			CHECK(Adopted.Owner == Root.get());
			CHECK(Root->FindComponent("cHiLd") == FirstAddress);
			CHECK(Root->FindComponent("") == nullptr);

			auto Duplicate = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 2);
			Duplicate->Name = "CHILD";
			auto* DuplicateAddress = Duplicate.get();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Root->Adopt(std::move(Duplicate));
				}));
			CHECK(Duplicate.get() == DuplicateAddress);
			CHECK(Duplicate->Owner == nullptr);
			CHECK(Root->GetComponentCount() == 1);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Adopted.SetName("not valid");
				}));
			CHECK(Adopted.GetName() == "Child");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Adopted.SetName("\xC3\xA4");
				}));
			Adopted.Name = "child";
			CHECK(Reference.Get() == FirstAddress);
			CHECK(Reference.GetIdentity() == Identity);

			auto& EmptyOne = Root->Create<TProbe>(Trace, 3);
			auto& EmptyTwo = Root->Create<TProbe>(Trace, 4);
			CHECK(EmptyOne.GetName().empty() && EmptyTwo.GetName().empty());
			EmptyOne.SetName("Other");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					EmptyTwo.Name = "OTHER";
				}));
			CHECK(EmptyTwo.Name.empty());
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Root->GetComponent(50);
				}));

			auto Extracted = Root->Extract(Adopted);
			CHECK(Extracted.get() == FirstAddress && Extracted->GetOwner() == nullptr);
			CHECK(Reference.Get() == FirstAddress);
			auto OtherRoot = MakeComponent<TProbe>(TConstructionContext(Context), Trace, 5);
			OtherRoot->Adopt(std::move(Extracted));
			CHECK(!Extracted && Reference.Get()->Owner == OtherRoot.get());
			CHECK(Reference.GetIdentity() == Identity);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Root->Extract(Adopted);
				}));
			OtherRoot->Erase(Adopted);
			CHECK(Reference.Get() == nullptr);
			CHECK(OtherRoot->GetComponentCount() == 0);
			Duplicate.reset();
			OtherRoot.reset();
			Root.reset();
			CHECK(Trace.Live == 0);
		}

		void RejectionAndConstructionFailure()
		{
			TUiContext Context;
			TUiContext OtherContext;
			TTrace Trace;
			auto Root = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 0);
			auto& Child = Root->Create<TProbe>(Trace, 1);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Child.Adopt(std::move(Root));
				}));
			CHECK(Root && Child.Owner == Root.get() && Root->GetComponentCount() == 1);
			auto* RootAddress = Root.get();
			auto OtherRoot = MakeComponent<TProbe>(TConstructionContext(OtherContext), Trace, 2);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					OtherRoot->Adopt(std::move(Root));
				}));
			CHECK(Root.get() == RootAddress && Root->Owner == nullptr);
			CHECK(OtherRoot->GetComponentCount() == 0);
			TComponentPtr<TDerivedProbe> Empty;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Root->Adopt(std::move(Empty));
				}));

			TComponentRef<TComponent> Incomplete;
			TComponentRef<TProbe> CompletedChild;
			const int Before = Trace.Live;
			CHECK(Throws<TConstructionFailure>(
				[&]
				{
					Root->Create<TFailingComponent>(Trace, Incomplete, CompletedChild);
				}));
			CHECK(Trace.Live == Before);
			CHECK(Root->GetComponentCount() == 1);
			CHECK(Incomplete.Get() == nullptr && CompletedChild.Get() == nullptr);
			CHECK(Trace.DestructionOrder[Trace.DestructionCount - 1] == 19);
			Root.reset();
			OtherRoot.reset();
			CHECK(Trace.Live == 0);
		}

		void EarlyWholeSubtreeInvalidation()
		{
			TUiContext Context;
			TTrace Trace;
			auto Root = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 0);
			auto& First = Root->Create<TDerivedProbe>(Trace, 1);
			auto& Grandchild = First.Create<TDerivedProbe>(Trace, 2);
			auto& Last = Root->Create<TDerivedProbe>(Trace, 3);
			Trace.Watched = { TComponentRef<TComponent>(*Root), TComponentRef<TComponent>(First), TComponentRef<TComponent>(Grandchild),
				TComponentRef<TComponent>(Last) };
			for (const auto& Reference : Trace.Watched)
			{
				CHECK(Reference.Get() != nullptr);
			}
			const auto OldId = Root->GetIdentity();
			Trace.CheckInvalidation = true;
			Root.reset();
			CHECK(Trace.Live == 0);
			CHECK(Trace.DerivedDestructorChecks == 12);
			CHECK(Trace.DestructionCount == 4);
			CHECK(Trace.DestructionOrder[0] == 0);
			CHECK(Trace.DestructionOrder[1] == 3);
			CHECK(Trace.DestructionOrder[2] == 1);
			CHECK(Trace.DestructionOrder[3] == 2);
			auto Replacement = MakeComponent<TComponent>(TConstructionContext(Context));
			CHECK(Replacement->GetIdentity() > OldId);
			for (const auto& Reference : Trace.Watched)
			{
				CHECK(Reference.Get() == nullptr);
			}
		}

		void AllocationFailureGuarantees()
		{
			TUiContext Context;
			TTrace Trace;
			auto Root = MakeComponent<TComponent>(TConstructionContext(Context));
			auto Pending = MakeComponent<TDerivedProbe>(TConstructionContext(Context), Trace, 10);
			auto* Address = Pending.get();
			TComponentRef<TDerivedProbe> Reference(*Pending);

			CHECK(Pending.get() == Address && Pending->Owner == nullptr);
			CHECK(Root->GetComponentCount() == 0 && Reference.Get() == Address);
			Root->Adopt(std::move(Pending));
			CHECK(!Pending && Root->GetComponentCount() == 1);

			Root->Name = "Before";
			const std::string LongName(200, 'A');

			CHECK(Root->Name == "Before");
			Root.reset();
			CHECK(Trace.Live == 0 && Reference.Get() == nullptr);
		}

		class TPreparedProbe : public TComponent
		{
		public:
			TPreparedProbe(TConstructionKey Key, unsigned& Prepared, unsigned& Destroyed)
				: TComponent(Key)
				, Prepared_(Prepared)
				, Destroyed_(Destroyed)
			{
			}

		protected:
			void PrepareDisposal() noexcept override
			{
				CHECK(TComponentRef<TComponent>(*this).Get() == nullptr);
				++Prepared_;
			}

			~TPreparedProbe() noexcept override
			{
				CHECK(Prepared_ != 0);
				++Destroyed_;
			}

		private:
			unsigned& Prepared_;
			unsigned& Destroyed_;
		};

		class TFailedPreparation : public TComponent
		{
		public:
			TFailedPreparation(TConstructionKey Key, unsigned& RootPrepared, unsigned& ChildPrepared, unsigned& Destroyed)
				: TComponent(Key)
				, RootPrepared_(RootPrepared)
			{
				Create<TPreparedProbe>(ChildPrepared, Destroyed);
				throw TConstructionFailure{};
			}

		protected:
			void PrepareDisposal() noexcept override
			{
				++RootPrepared_;
			}

		private:
			unsigned& RootPrepared_;
		};

		void PreparationBeforeDerivedDestruction()
		{
			TUiContext Context;
			unsigned Prepared = 0, Destroyed = 0, FailedRootPrepared = 0;
			auto Root = MakeComponent<TPreparedProbe>(TConstructionContext(Context), Prepared, Destroyed);
			Root->Create<TPreparedProbe>(Prepared, Destroyed);
			Root.reset();
			CHECK(Prepared == 2 && Destroyed == 2);
			CHECK(Throws<TConstructionFailure>(
				[&]
				{
					MakeComponent<TFailedPreparation>(TConstructionContext(Context), FailedRootPrepared, Prepared, Destroyed);
				}));
			CHECK(FailedRootPrepared == 0 && Prepared == 3 && Destroyed == 3);
		}

		void MetadataAndRegistry()
		{
			TUiContext Context;
			TUiContext OtherContext;
			TClassRegistry Registry;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Registry.Register(TMeasurement::StaticClass(), Dcl::MakeComponentFactory<TMeasurement>());
				}));
			Registry.Register(TComponent::StaticClass(), Dcl::MakeComponentFactory<TComponent>());
			Registry.Register(TTarget::StaticClass(), Dcl::MakeComponentFactory<TTarget>());
			Registry.Register(TTargetChild::StaticClass(), Dcl::MakeComponentFactory<TTargetChild>());
			Registry.Register(TMeasurement::StaticClass(), Dcl::MakeComponentFactory<TMeasurement>());
			Registry.Register(TExtendedMeasurement::StaticClass(), Dcl::MakeComponentFactory<TExtendedMeasurement>());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Registry.Register(TMeasurement::StaticClass(), Dcl::MakeComponentFactory<TMeasurement>());
				}));
			CHECK(Registry.Find("TMeasurement") == &TMeasurement::StaticClass());
			CHECK(Registry.Find("Missing") == nullptr);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Registry.Create("Missing", TConstructionContext(Context));
				}));

			auto Item = Registry.Create("TExtendedMeasurement", TConstructionContext(Context));
			auto& Measurement = dynamic_cast<TExtendedMeasurement&>(*Item);
			const auto& Type = TExtendedMeasurement::StaticClass();
			CHECK(Type.IsA(TComponent::StaticIdentity()) && Type.IsA(TMeasurement::StaticIdentity()));
			CHECK(!Type.IsA(TTarget::StaticIdentity()));
			CHECK(Item->Owner == nullptr);
			CHECK(Type.FindProperty("Missing") == nullptr);
			const auto& Name = *Type.FindProperty("Name");
			const auto& Owner = *Type.FindProperty("Owner");
			const auto& Value = *Type.FindProperty("Value");
			const auto& ReadOnly = *Type.FindProperty("ReadOnlyValue");
			const auto& Step = *Type.FindProperty("Step");
			const auto& Target = *Type.FindProperty("Target");
			Name.Set(*Item, std::string("Measurement"));
			CHECK(Item->Name == "Measurement");
			CHECK(std::get<std::string>(Name.Get(*Item)) == "Measurement");
			Item->Name = "Renamed";
			CHECK(std::get<std::string>(Name.Get(*Item)) == "Renamed");
			CHECK(Owner.IsReadOnly());
			CHECK(!std::get<TComponentRef<TComponent>>(Owner.Get(*Item)));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Owner.Set(*Item, TComponentRef<TComponent>{});
				}));

			Value.Set(*Item, std::int64_t{ 45 });
			CHECK(Measurement.GetValue() == 45);
			CHECK(std::get<std::int64_t>(Value.Get(*Item)) == 45);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Measurement.SetValue(-1);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Value.Set(*Item, std::int64_t{ -1 });
				}));
			CHECK(Measurement.GetValue() == 45);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Value.Set(*Item, std::string("45"));
				}));
			CHECK(Measurement.GetValue() == 45);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					ReadOnly.Set(*Item, std::int64_t{ 1 });
				}));
			Step.Set(*Item, std::int64_t{ 3 });
			CHECK(Measurement.GetStep() == 3);

			auto Parent = MakeComponent<TComponent>(TConstructionContext(Context));
			auto Sibling = MakeComponent<TComponent>(TConstructionContext(Context));
			Sibling->Name = "Taken";
			Parent->Adopt(std::move(Sibling));
			Parent->Adopt(std::move(Item));
			CHECK(std::get<TComponentRef<TComponent>>(Owner.Get(Measurement)).Get() == Parent.get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Measurement.Name = "TAKEN";
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Name.Set(Measurement, std::string("taken"));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Name.Set(Measurement, std::string("bad-name"));
				}));
			CHECK(Measurement.GetName() == "Renamed");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Name.Set(Measurement, std::int64_t{ 5 });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Value.Get(*Parent);
				}));

			auto LocalTarget = Registry.Create("TTargetChild", TConstructionContext(Context));
			const TComponentRef<TComponent> TargetReference(*LocalTarget);
			Target.Set(Measurement, TargetReference);
			CHECK(Measurement.GetTarget().Get() == LocalTarget.get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target.Set(Measurement, TComponentRef<TComponent>(*Parent));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Measurement.SetTarget(TComponentRef<TComponent>(*Parent));
				}));
			auto ForeignTarget = MakeComponent<TTarget>(TConstructionContext(OtherContext));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Target.Set(Measurement, TComponentRef<TComponent>(*ForeignTarget));
				}));
			CHECK(Measurement.GetTarget().Get() == LocalTarget.get());
			LocalTarget.reset();
			CHECK(Measurement.GetTarget().Get() == nullptr);
			CHECK(!std::get<TComponentRef<TComponent>>(Target.Get(Measurement)));
			Target.Set(Measurement, TComponentRef<TComponent>{});

			static const Dcl::TClassIdentity Abstract_Identity("TAbstract", &TComponent::StaticIdentity());
			static const TClassDescriptor Abstract(Abstract_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract);
			Registry.Register(Abstract, nullptr);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("TAbstract", TConstructionContext(Context));
				}));
			static const Dcl::TClassIdentity Duplicate_Identity("TMeasurement", nullptr);
			static const TClassDescriptor Duplicate(Duplicate_Identity, nullptr, {}, {}, Dcl::TClassConstruction::Abstract);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Registry.Register(Duplicate, nullptr);
				}));
			static const Dcl::TClassIdentity WrongFactory_Identity("TWrongFactory", &TComponent::StaticIdentity());
			static const TClassDescriptor WrongFactory(WrongFactory_Identity, &TComponent::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			Registry.Register(WrongFactory,
				[](const TConstructionContext& C) -> TComponentPtr<TComponent>
				{
					return MakeComponent<TComponent>(C);
				});
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Registry.Create("TWrongFactory", TConstructionContext(Context));
				}));

			const std::array Shadow{ MakeReadOnlyProperty<TMeasurement, std::int64_t, &TMeasurement::GetValue>("Name") };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Invalid_Identity("TShadow", &TComponent::StaticIdentity());
					TClassDescriptor Invalid(Invalid_Identity, &TComponent::StaticClass(), std::vector(Shadow.begin(), Shadow.end()), {},
						Dcl::TClassConstruction::Abstract);
				}));
			const std::array Repeated{ MakeReadOnlyProperty<TMeasurement, std::int64_t, &TMeasurement::GetValue>("Value"),
				MakeReadOnlyProperty<TMeasurement, std::int64_t, &TMeasurement::GetValue>("Value") };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Invalid_Identity("TRepeated", nullptr);
					TClassDescriptor Invalid(
						Invalid_Identity, nullptr, std::vector(Repeated.begin(), Repeated.end()), {}, Dcl::TClassConstruction::Abstract);
				}));
		}

		void ThreadAndExpiredReference()
		{
			TComponentRef<TComponent> Expired;
			{
				TUiContext Context;
				auto Root = MakeComponent<TComponent>(TConstructionContext(Context));
				Expired = TComponentRef<TComponent>(*Root);
				bool MutationRejected = false;
				bool ReferenceRejected = false;
				bool FactoryRejected = false;
				std::thread Other(
					[&]
					{
						MutationRejected = Throws<std::logic_error>(
							[&]
							{
								Root->SetName("WrongThread");
							});
						ReferenceRejected = Throws<std::logic_error>(
							[&]
							{
								Expired.Get();
							});
						FactoryRejected = Throws<std::logic_error>(
							[&]
							{
								MakeComponent<TComponent>(TConstructionContext(Context));
							});
					});
				Other.join();
				CHECK(MutationRejected && ReferenceRejected && FactoryRejected);
				CHECK(Root->GetName().empty());
			}
			CHECK(Expired.Get() == nullptr);
			CHECK(Expired.GetIdentity() != 0);
		}

		void CheckedIntegerMetadata()
		{
			TUiContext Context;
			using TSigned = TIntegerValue<std::int32_t>;
			auto Signed = MakeComponent<TSigned>(TConstructionContext(Context), 17);
			const auto SignedProperty = MakeProperty<TSigned, std::int64_t, &TSigned::GetValue, &TSigned::SetValue>("Value");
			const std::int64_t Minimum = std::numeric_limits<std::int32_t>::min();
			const std::int64_t Maximum = std::numeric_limits<std::int32_t>::max();
			SignedProperty.Set(*Signed, Minimum);
			CHECK(Signed->GetValue() == Minimum && Signed->SetterCalls == 1);
			CHECK(std::get<std::int64_t>(SignedProperty.Get(*Signed)) == Minimum);
			SignedProperty.Set(*Signed, Maximum);
			CHECK(Signed->GetValue() == Maximum && Signed->SetterCalls == 2);
			CHECK(std::get<std::int64_t>(SignedProperty.Get(*Signed)) == Maximum);
			for (const auto Invalid : { Minimum - 1, Maximum + 1, std::int64_t{ 1 } << 32 })
			{
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						SignedProperty.Set(*Signed, Invalid);
					}));
				CHECK(Signed->GetValue() == Maximum && Signed->SetterCalls == 2);
			}
			SignedProperty.Set(*Signed, std::int64_t{ 42 });
			CHECK(Signed->GetValue() == 42 && Signed->SetterCalls == 3);

			using TUnsigned = TIntegerValue<std::uint32_t>;
			auto Unsigned = MakeComponent<TUnsigned>(TConstructionContext(Context), 17u);
			const auto UnsignedProperty = MakeProperty<TUnsigned, std::int64_t, &TUnsigned::GetValue, &TUnsigned::SetValue>("Value");
			const std::int64_t UnsignedMaximum = std::numeric_limits<std::uint32_t>::max();
			UnsignedProperty.Set(*Unsigned, std::int64_t{ 0 });
			CHECK(Unsigned->GetValue() == 0 && Unsigned->SetterCalls == 1);
			UnsignedProperty.Set(*Unsigned, UnsignedMaximum);
			CHECK(Unsigned->GetValue() == UnsignedMaximum && Unsigned->SetterCalls == 2);
			CHECK(std::get<std::int64_t>(UnsignedProperty.Get(*Unsigned)) == UnsignedMaximum);
			for (const auto Invalid : { std::int64_t{ -1 }, UnsignedMaximum + 1, std::numeric_limits<std::int64_t>::max() })
			{
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						UnsignedProperty.Set(*Unsigned, Invalid);
					}));
				CHECK(Unsigned->GetValue() == UnsignedMaximum && Unsigned->SetterCalls == 2);
			}

			using TWide = TIntegerValue<std::uint64_t>;
			auto Wide = MakeComponent<TWide>(TConstructionContext(Context), std::uint64_t{ 7 });
			const auto WideProperty = MakeProperty<TWide, std::int64_t, &TWide::GetValue, &TWide::SetValue>("Value");
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					WideProperty.Set(*Wide, std::int64_t{ -1 });
				}));
			CHECK(Wide->GetValue() == 7 && Wide->SetterCalls == 0);
			const auto CanonicalMaximum = std::numeric_limits<std::int64_t>::max();
			WideProperty.Set(*Wide, CanonicalMaximum);
			CHECK(Wide->GetValue() == static_cast<std::uint64_t>(CanonicalMaximum));
			CHECK(std::get<std::int64_t>(WideProperty.Get(*Wide)) == CanonicalMaximum);
			const auto WideReadOnly = MakeReadOnlyProperty<TWide, std::int64_t, &TWide::GetValue>("ReadOnly");
			for (const auto Invalid : { static_cast<std::uint64_t>(CanonicalMaximum) + 1, std::numeric_limits<std::uint64_t>::max() })
			{
				Wide->SetValue(Invalid);
				const auto Calls = Wide->SetterCalls;
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						WideProperty.Get(*Wide);
					}));
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						WideReadOnly.Get(*Wide);
					}));
				CHECK(Wide->GetValue() == Invalid && Wide->SetterCalls == Calls);
			}

			auto Reference = MakeComponent<TReferenceInteger>(TConstructionContext(Context));
			const auto ReferenceProperty =
				MakeProperty<TReferenceInteger, std::int64_t, &TReferenceInteger::GetValue, &TReferenceInteger::SetValue>("Value");
			ReferenceProperty.Set(*Reference, CanonicalMaximum);
			CHECK(std::get<std::int64_t>(ReferenceProperty.Get(*Reference)) == CanonicalMaximum);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					ReferenceProperty.Set(*Reference, std::int64_t{ -1 });
				}));
			CHECK(Reference->GetValue() == static_cast<std::uint64_t>(CanonicalMaximum) && Reference->SetterCalls == 1);
			Reference->SetValue(std::numeric_limits<std::uint64_t>::max());
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					ReferenceProperty.Get(*Reference);
				}));

			using TCanonical = TIntegerValue<std::int64_t>;
			auto Canonical = MakeComponent<TCanonical>(TConstructionContext(Context), std::int64_t{ 0 });
			const auto CanonicalProperty = MakeProperty<TCanonical, std::int64_t, &TCanonical::GetValue, &TCanonical::SetValue>("Value");
			for (const auto Valid : { std::numeric_limits<std::int64_t>::min(), CanonicalMaximum })
			{
				CanonicalProperty.Set(*Canonical, Valid);
				CHECK(std::get<std::int64_t>(CanonicalProperty.Get(*Canonical)) == Valid);
			}
		}

#include "ownership_hook_tests.inc"
#include "ownership_batch_tests.inc"
#include "ownership_transaction_tests.inc"
#include "native_command_quarantine_tests.inc"
#include "class_identity_tests.inc"
	} // namespace

	int Entry()
	{
		using namespace DclTests;
		Run("ownership, rejection preservation, extraction, names", OwnershipAndNames);
		Run("owner preparation/refusal/reentrant commit hooks", OwnershipHooks);
		Run("prepared ownership batch, order and supersession", OwnershipBatch);
		Run("atomic ownership transactions and post-publication completion", OwnershipTransactions);
		Run("native command identity quarantine and observed drain", NativeCommandQuarantine);
		Run("cycles, context rejection, failed derived construction", RejectionAndConstructionFailure);
		Run("whole-subtree invalidation before derived/member destruction", EarlyWholeSubtreeInvalidation);
		Run("allocation failures preserve adoption and name state", AllocationFailureGuarantees);
		Run("typed/inherited metadata, factories, references, property syntax", MetadataAndRegistry);
		Run("canonical class identity and explicit construction registration", ClassIdentityAndFactory);
		Run("thread contract and references outliving context", ThreadAndExpiredReference);
		Run("checked signed/unsigned integer metadata and no setter calls on failure", CheckedIntegerMetadata);
		Run("preparation precedes derived destruction; failed root hooks are skipped", PreparationBeforeDerivedDestruction);
		std::printf("%u checks, %u failures (checks active in Debug and Release)\n", Checks, Failures);
		return Failures == 0 ? 0 : 1;
	}

} // namespace DclTests::Core
