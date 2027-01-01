#pragma once
#include "test_support.hpp"
#include <dcl/windows.hpp>

namespace DclTests
{
	struct TModalCompletion
	{
		Dcl::TComponentRef<Dcl::TForm> Dialog;

		explicit TModalCompletion(Dcl::TForm& Value)
			: Dialog(Value)
		{
		}

		~TModalCompletion() noexcept
		{
			if (auto* Live = Dialog.Get(); Live && Live->GetDialogActive())
			{
				try
				{
					Live->FinishModal(Dcl::TModalResult::Cancelled);
				}
				catch (const std::exception& Error)
				{
					++Failures;
					std::fprintf(stderr, "MODAL_COMPLETION_FAILURE %s\n", Error.what());
				}
			}
		}
	};
}
