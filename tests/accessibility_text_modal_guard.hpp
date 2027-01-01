#pragma once
#include "test_support.hpp"
#include "../src/platform/windows/accessibility_text_dialog_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclTests
{
	class TAccessibleTextModalActorScope
	{
	public:
		TAccessibleTextModalActorScope()
			: Previous_(Current_)
		{
			Current_ = this;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
		}

		~TAccessibleTextModalActorScope()
		{
			Current_ = Previous_;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Current_ ? Check : nullptr);
		}

	private:
		static void Check(Dcl::TForm& Form)
		{
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
			if (dynamic_cast<Dcl::TAccessibleTextDialog*>(&Form) && !Dcl::Detail::TAccessibleTextDialogAccess::ActorArmed())
				throw std::logic_error("Accessible text test modal dialog has no armed actor.");
		}

		inline static thread_local TAccessibleTextModalActorScope* Current_ = nullptr;
		TAccessibleTextModalActorScope* Previous_;
	};
}
