#pragma once
#include "test_support.hpp"
#include "../src/platform/windows/civil_dialog_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclTests
{
	class TCivilModalActorScope
	{
	public:
		TCivilModalActorScope()
			: Previous_(Current_)
		{
			Current_ = this;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
		}

		~TCivilModalActorScope()
		{
			Current_ = Previous_;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Current_ ? Check : nullptr);
		}

	private:
		static void Check(Dcl::TForm& Form)
		{
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
			if (dynamic_cast<Dcl::TCivilDialog*>(&Form) && !Dcl::Detail::TCivilDialogAccess::ActorArmed())
				throw std::logic_error("Civil value test modal dialog has no armed actor.");
		}

		inline static thread_local TCivilModalActorScope* Current_ = nullptr;
		TCivilModalActorScope* Previous_;
	};
} // namespace DclTests
