#include "callback_scope_fixture.hpp"

namespace CallbackScopeFixture
{
	namespace
	{
		class TScopeControl final : public Dcl::TCustomControl
		{
		public:
			explicit TScopeControl(Dcl::TConstructionKey Key)
				: TCustomControl(Key)
			{
			}

			TPaint Mode = TPaint::None;
			std::uint64_t Sequence = 0;

		protected:
			void Paint(HDC, const RECT&) override
			{
				CallbackScopeFixture::Paint(*this, Mode, Sequence, TOrigin::Runtime);
			}
		};
	}

	Dcl::TComponentPtr<Dcl::TCustomControl> RuntimeControl(const Dcl::TConstructionContext& Context, TPaint Mode, std::uint64_t Sequence)
	{
		auto Control = Dcl::MakeComponent<TScopeControl>(Context);
		Control->Mode = Mode;
		Control->Sequence = Sequence;
		return Control;
	}
}
