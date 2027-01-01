#pragma once
#include "color_modal_guard.hpp"

namespace DclTests
{
	inline thread_local Dcl::TSystemColor DesignerColorRole = Dcl::TSystemColor::Window;

	template<class TFixture>
	void ChooseContentSystemColor(TFixture& F, std::string_view Field, Dcl::TSystemColor Role)
	{
		using C = Dcl::Detail::TColorEditorDialogAccess;
		TColorModalActorScope Guard;
		const auto Visibility = C::Visibility();
		C::Visibility(SW_HIDE);
		DesignerColorRole = Role;

		struct TRestore
		{
			int Visibility;

			~TRestore()
			{
				C::Opened(nullptr);
				C::Visibility(Visibility);
			}
		} Restore{ Visibility };

		C::Opened(+[](Dcl::TColorEditorDialog& D)
			{
				TModalCompletion Completion(D);
				C::Mode(D).SetItemIndex(1);
				C::Role(D).SetSelectedIndex(static_cast<unsigned>(DesignerColorRole));
				C::Refresh(D);
				NativeSendMessage(C::Ok(D).GetHandle(), BM_CLICK, 0, 0);
			});
		auto& Grid = F.Grid(Field);
		CHECK(Grid.SelectRow(F.RowKey(Field)) && Grid.BeginEdit());
	}
}
