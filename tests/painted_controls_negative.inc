#include "PaintedControls.hpp"

class TPaintedNegativeForm : public Dcl::TForm
{
public:
	explicit TPaintedNegativeForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_PaintedControls::Fields FormFields;
#if DCL_NEGATIVE == 21
	void Handle_Painted(Dcl::TComponent&, const Dcl::TPaintEventArgs&)
	{
	}
#else
	void Handle_Painted(Dcl::TComponent&, Dcl::TPaintEventArgs& Args)
	{
		auto Copy = Args.Canvas;
		(void)Copy;
	}
#endif
	void Handle_EdgeClicked(Dcl::TComponent&)
	{
	}

	void Handle_ShapeClicked(Dcl::TComponent&)
	{
	}

	void Handle_PictureDown(Dcl::TComponent&, const Dcl::TMouseEventArgs&)
	{
	}
};

int main()
{
	const auto Adapter = DclForm_PaintedControls::MakeAdapter<TPaintedNegativeForm>();
	(void)Adapter;
}
