#pragma once
#include <dcl/windows.hpp>

namespace Dcl
{
	class TWinControlAccessiblePeer : public TAccessiblePeer
	{
	public:
		DCL_API ~TWinControlAccessiblePeer() override;
		DCL_API TAccessiblePatternSet GetPatterns(TAccessiblePartId) const override;
		DCL_API std::vector<TAccessibleReference> Children(TAccessiblePartId) const override;
		DCL_API std::optional<TAccessibleReference> Parent(TAccessiblePartId) const override;
		DCL_API std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override;
		DCL_API void Execute(const TAccessibleRequest&) override;

	protected:
		DCL_API TAccessibleSnapshot ReadState(TAccessiblePartId) const override;
		DCL_API TWinControlAccessiblePeer(TWinControl&, TAccessibleRole, bool Focusable = false, bool Caption = true, bool MnemonicRoute = false);
		DCL_API TWinControl& GetControl(TAccessiblePartId) const;

	private:
		TComponentRef<TWinControl> Owner_;
		TAccessibleRole Role_;
		const bool Focusable_, Caption_, MnemonicRoute_;
	};
}
