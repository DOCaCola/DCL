#pragma once
#include <dcl_example/meter.hpp>
#include <dcl/component_graph.hpp>
#include <functional>
#include <utility>

namespace DclTests::CustomControls::Fixture
{
	using namespace Dcl;

	class TIntermediateMeter : public DclExample::TMeter
	{
	public:
		explicit TIntermediateMeter(TConstructionKey Key)
			: TMeter(Key)
		{
		}

		std::int64_t GetTraceCounter() const
		{
			return 17;
		}

		using TIdentityClass = TIntermediateMeter;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TIntermediateMeter", &TMeter::StaticIdentity(),
				[]
				{
					auto Traits = TMeter::StaticIdentity().GetTraits();
					Traits.Construction = Dcl::TClassConstruction::Abstract;
					return Traits;
				}());
			return Identity;
		}

		static const TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				const std::array Properties{ MakeReadOnlyProperty<TIntermediateMeter, std::int64_t, &TIntermediateMeter::GetTraceCounter>(
					"TraceCounter") };

				return TClassDescriptor(StaticIdentity(), &TMeter::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
					Dcl::TClassConstruction::Abstract);
			}();
			return Type;
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}
	};

	class TCompositeMeter final : public TIntermediateMeter
	{
	public:
		inline static bool EventReferenceRule = false;
		inline static std::function<void()> DesignConstruction;

		explicit TCompositeMeter(TConstructionKey Key)
			: TIntermediateMeter(Key)
			, OnRangeChange_(*this)
		{
			if (GetMode() == TCreationMode::Design)
				if (auto Actor = std::exchange(DesignConstruction, {}))
					Actor();
		}

		static void ValidateEventReference(const TComponentGraphNode& Node, const TComponentGraphView& Graph)
		{
			if (!EventReferenceRule)
				return;
			const auto Target = Node.GetReference("Target", "Event target rule");
			if (!Target)
				return;
			const bool Restricted = std::any_of(Node.Events.begin(), Node.Events.end(),
				[](const auto& E)
				{
					return E.Name == "OnRangeChange" && E.Symbol == "RestrictedTarget";
				});
			if (Restricted && !Graph.Find(*Target).RequireClass("Event target rule").IsA(TButton::StaticIdentity()))
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, Node.Id, "Target", "This handler requires a button target.");
		}

		TEvent<>& GetOnRangeChange()
		{
			return OnRangeChange_;
		}

		std::int64_t GetLow() const
		{
			return Low_;
		}

		std::int64_t GetHigh() const
		{
			return High_;
		}

		void SetLow(std::int64_t V)
		{
			CheckMutable();
			Low_ = V;
		}

		void SetHigh(std::int64_t V)
		{
			CheckMutable();
			High_ = V;
		}

		TComponentRef<TComponent> GetTarget() const
		{
			return Target_;
		}

		void SetTarget(TComponentRef<TComponent> V)
		{
			CheckMutable();
			if (V)
				CheckRelationship(*V.Get());
			Target_ = V;
		}

		using TIdentityClass = TCompositeMeter;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TCompositeMeter", &TIntermediateMeter::StaticIdentity(),
				[]
				{
					auto Traits = TIntermediateMeter::StaticIdentity().GetTraits();
					Traits.Construction = Dcl::TClassConstruction::Concrete;
					return Traits;
				}());
			return Identity;
		}

		static const TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				const std::array Properties{ MakeProperty<TCompositeMeter, std::int64_t, &TCompositeMeter::GetLow, &TCompositeMeter::SetLow>(
												 "Low", nullptr, TPropertyRole::PersistentValue),
					MakeProperty<TCompositeMeter, std::int64_t, &TCompositeMeter::GetHigh, &TCompositeMeter::SetHigh>(
						"High", nullptr, TPropertyRole::PersistentValue),
					MakeProperty<TCompositeMeter, TComponentRef<TComponent>, &TCompositeMeter::GetTarget, &TCompositeMeter::SetTarget>(
						"Target", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue) };
				const std::array Defaults{ TPropertyAssignment{ "Low", std::int64_t{ 0 } }, TPropertyAssignment{ "High", std::int64_t{ 100 } },
					TPropertyAssignment{ "Target", TComponentRef<TComponent>{} } };
				const std::array<std::string_view, 2> Members{ "Low", "High" };
				const std::array Groups{ TPropertyGroupDescriptor(
					"Range", Members,
					[](std::span<const TPropertyValue> Values)
					{
						if (std::get<std::int64_t>(Values[0]) > std::get<std::int64_t>(Values[1]))
							throw std::invalid_argument("Low must not exceed High.");
					},
					[](TComponent& C, std::span<const TPropertyValue> V)
					{
						auto& R = Detail::DescriptorReceiver<TCompositeMeter>(C);
						R.SetLow(std::get<std::int64_t>(V[0]));
						R.SetHigh(std::get<std::int64_t>(V[1]));
					},
					[](TComponent& C)
					{
						(void)Detail::DescriptorReceiver<TCompositeMeter>(C);
					}) };
				const std::array<std::string_view, 2> Withheld{ "Emphasized", "ContextMenu" };
				const std::array Events{ MakeEvent<TCompositeMeter, &TCompositeMeter::GetOnRangeChange>("OnRangeChange") };

				return TClassDescriptor(StaticIdentity(), &TIntermediateMeter::StaticClass(), std::vector(Properties.begin(), Properties.end()),
					std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()),
					std::vector(Groups.begin(), Groups.end()), TVisualCapabilities{ true, true, false }, nullptr, nullptr, &ValidateEventReference,
					Withheld);
			}();
			return Type;
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

	private:
		std::int64_t Low_ = 0, High_ = 100;
		TComponentRef<TComponent> Target_;
		TEvent<> OnRangeChange_;
	};
}
