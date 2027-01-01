#pragma once
#include <dcl/designer_editing.hpp>
#include <dcl/form_fragments.hpp>

namespace Dcl
{
	// Copying writes a reference whose target lies outside the copied components by
	// the target's owner-qualified name. Pasting resolves that name in the
	// destination root and clears the reference when no compatible component has it.
	struct TPasteResult
	{
		bool Changed = false;
		// Each cleared reference as Component.Property (target path).
		std::vector<std::string> ClearedReferences = std::vector<std::string>(0);

		explicit operator bool() const noexcept
		{
			return Changed;
		}
	};

	TFormFragment CopyComponents(const TEditingSession&);
	TPasteResult PasteComponents(TEditingSession&, const TFormFragment&, std::string_view Container, std::int64_t ClientWidth = 0,
		std::int64_t ClientHeight = 0, std::string_view Owner = {});
}
