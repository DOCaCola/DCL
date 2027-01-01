#include "ControlInput.hpp"

class TControlInputNegative : public Dcl::TForm
{
public:
	explicit TControlInputNegative(Dcl::TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_ControlInput::Fields FormFields;

	void Handle_FocusEnter(Dcl::TComponent&)
	{
	}

	void Handle_FocusExit(Dcl::TComponent&)
	{
	}
#if DCL_NEGATIVE == 17
	void Handle_KeyDown(Dcl::TComponent&, const Dcl::TKeyEventArgs&)
	{
	}
#elif DCL_NEGATIVE == 20
	void Handle_KeyDown(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}

	void Handle_KeyDown(Dcl::TComponent&, const Dcl::TMouseMoveArgs&)
	{
	}
#else
	void Handle_KeyDown(Dcl::TComponent&, Dcl::TKeyEventArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 18
	void Handle_KeyUp(Dcl::TComponent&, Dcl::TKeyEventArgs)
	{
	}
#else
	void Handle_KeyUp(Dcl::TComponent&, Dcl::TKeyEventArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 19
	void Handle_KeyPress(Dcl::TComponent&, wchar_t&)
	{
	}
#else
	void Handle_KeyPress(Dcl::TComponent&, Dcl::TKeyPressArgs&)
	{
	}
#endif
	void Handle_Click(Dcl::TComponent&)
	{
	}

	void Handle_Enter(Dcl::TComponent&)
	{
	}

	void Handle_Leave(Dcl::TComponent&)
	{
	}

	void Handle_MouseUp(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}
#if DCL_NEGATIVE == 14
	void Handle_MouseDown(Dcl::TComponent&, Dcl::TMouseEventArgs&)
	{
	}
#else
	void Handle_MouseDown(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 15
	void Handle_MouseMove(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}
#else
	void Handle_MouseMove(Dcl::TComponent&, const Dcl::TMouseMoveArgs&)
	{
	}
#endif
#if DCL_NEGATIVE == 16
	void Handle_Double(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}
#else
	void Handle_Double(Dcl::TComponent&)
	{
	}
#endif
};

int main()
{
	const auto Adapter = DclForm_ControlInput::MakeAdapter<TControlInputNegative>();
	(void)Adapter;
}
