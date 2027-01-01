#pragma once
#include "action_popup_input.hpp"
#include "designer_test_access.hpp"

namespace DclTests
{
	// Drives the designer's context popup.
	class TDesignerContextInput : public TActionPopupInput
	{
	public:
		explicit TDesignerContextInput(DclDesigner::TDesignerShell& Shell)
			: TActionPopupInput(Shell.GetHandle(),
				  [Self = Dcl::TComponentRef<DclDesigner::TDesignerShell>(Shell)]() -> Dcl::TActionClients&
				  {
					  if (!Self)
						  throw std::logic_error("Context menu owner disposed.");
					  return *DclDesigner::TDesignerTestAccess::ContextMenu(*Self.Get()).ActionBar.Get();
				  })
		{
		}
	};
}
