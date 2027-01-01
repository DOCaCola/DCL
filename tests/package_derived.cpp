#include <array>
#include <vector>
#include "package_derived.hpp"
#include <dcl/package_entry.hpp>
#include <dcl/component_graph.hpp>
#include <atomic>
#include <dcl/accessibility.hpp>
#include "../src/core/accessibility_access.hpp"

namespace
{
	constinit std::atomic<unsigned> GraphChecks{ 0 };
	constinit std::atomic<unsigned> AccessibleReads{ 0 }, AccessibleLive{ 0 }, AccessibleExecutes{ 0 };

	class TPackageAccessiblePeer final : public Dcl::TAccessiblePeer
	{
	public:
		TPackageAccessiblePeer(Dcl::TWinControl& C, Dcl::TAccessiblePartId Item)
			: TAccessiblePeer(C)
			, Owner_(C)
			, Item_(Item)
		{
			++AccessibleLive;
		}

		~TPackageAccessiblePeer() override
		{
			--AccessibleLive;
		}

		Dcl::TAccessiblePatternSet GetPatterns(Dcl::TAccessiblePartId Id) const override
		{
			Check(Id);
			return { Dcl::TAccessiblePattern::Legacy };
		}

		Dcl::TAccessibleSnapshot ReadState(Dcl::TAccessiblePartId Part) const override
		{
			Check(Part);
			++AccessibleReads;
			Dcl::TAccessibleSnapshot S;
			S.Role = Part ? Dcl::TAccessibleRole::Text : Dcl::TAccessibleRole::Pane;
			S.Name = Part ? L"Package peer item" : L"Package peer fixture";
			S.Enabled = Owner_.Get()->GetEnabled();
			return S;
		}

		std::vector<Dcl::TAccessibleReference> Children(Dcl::TAccessiblePartId Part) const override
		{
			Check(Part);
			if (Part)
				return {};
			return { { Dcl::TComponentRef<Dcl::TComponent>(*Owner_.Get()), Item_ } };
		}

		std::optional<Dcl::TAccessibleReference> Parent(Dcl::TAccessiblePartId Part) const override
		{
			Check(Part);
			if (Part)
				return Dcl::TAccessibleReference{ Dcl::TComponentRef<Dcl::TComponent>(*Owner_.Get()), 0 };
			if (auto* P = Owner_.Get()->GetParent())
				return Dcl::TAccessibleReference{ Dcl::TComponentRef<Dcl::TComponent>(*P), 0 };
			return {};
		}

		std::vector<Dcl::TAccessibleReference> Selection(Dcl::TAccessiblePartId Part) const override
		{
			Check(Part);
			return {};
		}

		void Execute(const Dcl::TAccessibleRequest&) override
		{
			++AccessibleExecutes;
			throw std::logic_error("The package peer fixture has no operation.");
		}

	private:
		void Check(Dcl::TAccessiblePartId Part) const
		{
			if ((Part && Part != Item_) || !Owner_)
				throw std::out_of_range("The package peer fixture is unavailable.");
		}

		Dcl::TComponentRef<Dcl::TWinControl> Owner_;
		const Dcl::TAccessiblePartId Item_;
	};

	void PackageGraph(const Dcl::TComponentGraphNode&, const Dcl::TComponentGraphView& Graph)
	{
		GraphChecks.fetch_add(1, std::memory_order_relaxed);
		for (const auto& Node : Graph.Nodes)
			if (!Node.IsClassAvailable())
				(void)Node.RequireClass("PackageFixture.Availability");
	}
}

namespace DclPackageFixture
{
	TDerivedMeter::TDerivedMeter(Dcl::TConstructionKey Key)
		: TMeter(Key)
		, AccessibleItem_(Dcl::Detail::TAccessibilityAccess::NewPartId(*this))
	{
	}

	TDerivedMeter::~TDerivedMeter() noexcept = default;

	std::unique_ptr<Dcl::TAccessiblePeer> TDerivedMeter::CreateAccessibilityPeer()
	{
		return std::make_unique<TPackageAccessiblePeer>(*this, AccessibleItem_);
	}

	void TDerivedMeter::Paint(HDC Dc, const RECT& Rect)
	{
		if (ScopePaint == CallbackScopeFixture::TPaint::None)
			TMeter::Paint(Dc, Rect);
		else
			CallbackScopeFixture::Paint(*this, ScopePaint, ScopeSequence, CallbackScopeFixture::TOrigin::Package);
	}

	const Dcl::TClassIdentity& TDerivedMeter::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TDerivedPackageMeter", &TMeter::StaticIdentity());
		return Identity;
	}

	const Dcl::TClassDescriptor& TDerivedMeter::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			return Dcl::TClassDescriptor(
				StaticIdentity(), &TMeter::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete, {}, {}, {}, nullptr, nullptr, PackageGraph);
		}();
		return Type;
	}

	const Dcl::TClassIdentity& TDerivedMeter::GetClassIdentity() const
	{
		return StaticIdentity();
	}
}

namespace
{
	void __cdecl Provide(void* Output)
	{
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<DclPackageFixture::TDerivedMeter>(
				"DclPackageFixture::TDerivedMeter", "package_derived.hpp") };
		}();
		static const std::array Presentation{ DclDesigner::TComponentPresentation{
			"TDerivedPackageMeter", L"Dependent Meter", L"Packages", 3, "DependentMeter", 1001, L"Dependent meter", true, false } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, Presentation };
	}
}

extern "C" __declspec(dllexport) uint32_t __cdecl DclQueryPackageV1(uint32_t Protocol, TDclPackageQueryResultV1* Result) noexcept
{
	return Dcl::InitializeComponentPackageQuery(Protocol, Result, "dcl.test.derived", "1.0.0", &Provide);
}

extern "C" __declspec(dllexport) void __cdecl DclPackageScopePaint(
	Dcl::TCustomControl& Control, CallbackScopeFixture::TPaint Mode, std::uint64_t Sequence)
{
	auto& Meter = dynamic_cast<DclPackageFixture::TDerivedMeter&>(Control);
	Meter.ScopePaint = Mode;
	Meter.ScopeSequence = Sequence;
}

extern "C" __declspec(dllexport) unsigned __cdecl DclPackageGraphChecks() noexcept
{
	return GraphChecks.load(std::memory_order_relaxed);
}

extern "C" __declspec(dllexport) void __cdecl DclPackageAccessibleCounts(unsigned* Reads, unsigned* Live, unsigned* Executes) noexcept
{
	*Reads = AccessibleReads.load();
	*Live = AccessibleLive.load();
	*Executes = AccessibleExecutes.load();
}
