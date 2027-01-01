#pragma once
#include "test_support.hpp"
#include "../src/platform/windows/font_dialog_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"

namespace DclTests
{
	class TFontModalActorScope
	{
	public:
		explicit TFontModalActorScope(const char* Scenario = "font_presentation")
			: Previous_(Current_)
			, Scenario_(Scenario)
		{
			Current_ = this;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
		}

		~TFontModalActorScope()
		{
			Current_ = Previous_;
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Current_ ? Check : nullptr);
		}

	private:
		static void Check(Dcl::TForm& Form)
		{
			Dcl::Detail::TFormTestAccess::BeforeModalLoop(Check);
			if (dynamic_cast<Dcl::TFontEditorDialog*>(&Form) && !Dcl::Detail::TFontEditorDialogAccess::ActorArmed())
			{
				wchar_t Class[128]{};
				CHECK(GetClassNameW(Form.GetHandle(), Class, 128));
				std::printf("UNARMED_TEST_MODAL dialog_type=TFontEditorDialog native_class=[%ls] owner=%p scenario=%s\n", Class,
					GetWindow(Form.GetHandle(), GW_OWNER), Current_->Scenario_);
				throw std::logic_error("Font test modal dialog has no armed actor.");
			}
		}

		inline static thread_local TFontModalActorScope* Current_ = nullptr;
		TFontModalActorScope* Previous_;
		const char* Scenario_;
	};
}
