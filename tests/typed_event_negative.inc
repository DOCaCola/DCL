#include "TypedEvents.hpp"

struct TPairLeft
{
	void Handle_OnPair(Dcl::TComponent&, DclTestEvents::TDirection, DclTestEvents::TCloseQueryArgs&)
	{
	}
};

struct TPairRight
{
	void Handle_OnPair(Dcl::TComponent&, DclTestEvents::TDirection, DclTestEvents::TCloseQueryArgs&)
	{
	}
};
class TTypedNegative
	: public Dcl::TForm
#if DCL_NEGATIVE == 11
	, public TPairLeft
	, public TPairRight
#endif
{
public:
	explicit TTypedNegative(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_TypedEvents::Fields FormFields;

	void Handle_OnNotify(Dcl::TComponent&)
	{
	}
#if DCL_NEGATIVE == 7
	void Handle_OnChanging(Dcl::TComponent&, const DclTestEvents::TChangingArgs&)
	{
	}
#else
	void Handle_OnChanging(Dcl::TComponent&, DclTestEvents::TChangingArgs&)
	{
	}
#endif
	void Handle_OnClick(Dcl::TComponent&, DclTestEvents::TDirection)
	{
	}
#if DCL_NEGATIVE == 8
	void Handle_OnKey(Dcl::TComponent&, DclTestEvents::TDirection)
	{
	}
#else
	void Handle_OnKey(Dcl::TComponent&, DclTestEvents::TKeyArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 9
	int Handle_OnPress(Dcl::TComponent&, DclTestEvents::TKeyPressArgs&)
	{
		return 0;
	}
#else
	void Handle_OnPress(Dcl::TComponent&, DclTestEvents::TKeyPressArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 10
private:
#endif
	void Handle_OnMouse(Dcl::TComponent&, const DclTestEvents::TMouseArgs&)
	{
	}

public:
	void Handle_OnClose(Dcl::TComponent&, DclTestEvents::TCloseQueryArgs&)
	{
	}
#if DCL_NEGATIVE != 11
	void Handle_OnPair(Dcl::TComponent&, DclTestEvents::TDirection, DclTestEvents::TCloseQueryArgs&)
	{
	}
#endif
};

int main()
{
	const auto Adapter = DclForm_TypedEvents::MakeAdapter<TTypedNegative>();
	(void)Adapter;
}
