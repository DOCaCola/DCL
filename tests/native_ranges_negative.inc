#include "NativeRanges.hpp"

class TNativeRangeNegative : public Dcl::TForm
{
public:
	explicit TNativeRangeNegative(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_NativeRanges::Fields FormFields;

	void Handle_TrackChanged(Dcl::TComponent&)
	{
	}

	void Handle_BuddyChanged(Dcl::TComponent&)
	{
	}

	void Handle_BuddyAccepted(Dcl::TComponent&)
	{
	}

	void Handle_BuddyCanceled(Dcl::TComponent&)
	{
	}

	void Handle_BarChanged(Dcl::TComponent&)
	{
	}

	void Handle_BarScroll(Dcl::TComponent&, Dcl::TScrollBarScrollArgs&)
	{
	}
#if DCL_NEGATIVE == 12
	void Handle_SpinChanging(Dcl::TComponent&, Dcl::TUpDownChangingArgs&)
	{
	}

	void Handle_SpinClick(Dcl::TComponent&, int)
	{
	}
#else
	void Handle_SpinChanging(Dcl::TComponent&, const Dcl::TUpDownChangingArgs&)
	{
	}

	void Handle_SpinClick(Dcl::TComponent&, Dcl::TUpDownDirection)
	{
	}
#endif
};

int main()
{
	const auto Adapter = DclForm_NativeRanges::MakeAdapter<TNativeRangeNegative>();
	(void)Adapter;
}
