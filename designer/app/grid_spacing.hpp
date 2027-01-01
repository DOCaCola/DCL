#pragma once
#include <dcl/windows_widgets.hpp>

namespace DclDesigner
{
	class TDesignerShell;

	class TGridSpacingDialog final : public Dcl::TForm
	{
	public:
		TGridSpacingDialog(Dcl::TConstructionKey, TDesignerShell&);

	private:
		friend class TDesignerShell;
		friend struct TDesignerTestAccess;
		~TGridSpacingDialog() noexcept override = default;
		void Resize(Dcl::TPixelSize) override;
		void Accept();
		Dcl::TModalResult Execute(int);
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		Dcl::TComponentRef<TDesignerShell> Shell_;
		Dcl::TTextEdit* Spacing_ = nullptr;
		Dcl::TLabel *Label_ = nullptr, *Status_ = nullptr;
		Dcl::TButton *Ok_ = nullptr, *Cancel_ = nullptr;
		std::exception_ptr ActorError_;
	};
}
