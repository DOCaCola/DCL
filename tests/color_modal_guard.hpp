#pragma once
#include "test_support.hpp"
#include "../src/platform/windows/color_dialog_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclTests
{
	class TColorModalActorScope
	{
	public:
		TColorModalActorScope()
			: Previous_(Current_)
		{
			Current_ = this;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
		}

		~TColorModalActorScope()
		{
			Current_ = Previous_;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Current_ ? Check : nullptr);
		}

	private:
		static void Check(Dcl::TForm& Form)
		{
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
			if (dynamic_cast<Dcl::TColorEditorDialog*>(&Form) && !Dcl::Detail::TColorEditorDialogAccess::ActorArmed())
				throw std::logic_error("Color test modal dialog has no armed actor.");
		}

		inline static thread_local TColorModalActorScope* Current_ = nullptr;
		TColorModalActorScope* Previous_;
	};
}
