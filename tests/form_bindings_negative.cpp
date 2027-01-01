#if DCL_NEGATIVE >= 21
#include "painted_controls_negative.inc"
#elif DCL_NEGATIVE >= 14
#include "control_input_negative.inc"
#elif DCL_NEGATIVE >= 12
#include "native_ranges_negative.inc"
#elif DCL_NEGATIVE >= 7
#include "typed_event_negative.inc"
#else
#include "GeneratedExample.hpp"

struct Left
{
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
};

struct Right
{
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
};
class TBehavior
	: public Dcl::TForm
#if DCL_NEGATIVE == 4
	, public Left
	, public Right
#endif
{
public:
	explicit TBehavior(Dcl::TConstructionKey K)
		: Dcl::TForm(K)
	{
	}
#if DCL_NEGATIVE == 5
	int FormFields = 0;
#else
	DclForm_GeneratedExample::Fields FormFields;
#endif
	void Handle_OnActionExecute(Dcl::TComponent&)
	{
	}

	void Handle_OnActionUpdate(Dcl::TComponent&)
	{
	}

	void Handle_OnListSelection(Dcl::TComponent&)
	{
	}

	void Handle_OnTextChange(Dcl::TComponent&)
	{
	}

	void Handle_OnTextAccept(Dcl::TComponent&)
	{
	}
#if DCL_NEGATIVE == 3
	int Handle_OnComboSelection(Dcl::TComponent&)
	{
		return 0;
	}
#else
	void Handle_OnComboSelection(Dcl::TComponent&)
	{
	}
#endif
#if DCL_NEGATIVE != 1
	void Handle_OnComboEdit(Dcl::TComponent&)
	{
	}
#endif
	void Handle_OnPopupOpening(Dcl::TComponent&)
	{
	}

	void Handle_OnPopupLocalClick(Dcl::TComponent&)
	{
	}

	void Handle_OnPopupBoundClick(Dcl::TComponent&)
	{
	}

	void Handle_OnStatusBarPanel(Dcl::TComponent&)
	{
	}

	void Handle_OnMenuOpening(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundMenuClick(Dcl::TComponent&)
	{
	}

	void Handle_OnLocalMenuClick(Dcl::TComponent&)
	{
	}

	void Handle_OnLocalToolbarClick(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundToolbarClick(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundButtonClick(Dcl::TComponent&)
	{
	}

	void Handle_OnTextCancel(Dcl::TComponent&)
	{
	}
#if DCL_NEGATIVE == 1
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
#elif DCL_NEGATIVE == 2
private:
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
#elif DCL_NEGATIVE == 3
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
#elif DCL_NEGATIVE == 6
	void Handle_OnApply(Dcl::TComponent&)
	{
	}

	void Handle_OnApply(int)
	{
	}
#elif DCL_NEGATIVE == 5
	void Handle_OnApply(Dcl::TComponent&)
	{
	}
#endif
};

int main()
{
	const auto Adapter = DclForm_GeneratedExample::MakeAdapter<TBehavior>();
	(void)Adapter;
}

#endif
