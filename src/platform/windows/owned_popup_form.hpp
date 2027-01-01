#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	class TOwnedPopupForm final : public TForm
	{
	protected:
		void ConfigureFrame(DWORD& WindowStyle, DWORD& Extended) const override
		{
			WindowStyle = Style();
			Extended = ExStyle;
		}

		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	public:
		using TForm::TForm;
		// Action popups paint their frame in the client area.
		bool Framed = true;

		DWORD Style() const
		{
			if (Framed)
				return WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
			return WS_POPUP | WS_CLIPCHILDREN;
		}

		static constexpr DWORD ExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
	};
}
