#pragma once
#include "../src/platform/windows/bar_test_access.hpp"
#include "test_support.hpp"
#include "desktop_boundary.hpp"
#include <cstdio>

namespace DclTests
{
	struct TToolbarMnemonicBoundary
	{
		Dcl::TComponentRef<Dcl::TToolBar> Bar;
		const char* Name;
		bool Preserve;
		TDesktopBoundaryState Before;
		std::optional<std::size_t> Hot;

		explicit TToolbarMnemonicBoundary(Dcl::TToolBar& B, bool Strict = true, const char* Label = "toolbar-dispatch")
			: Bar(B)
			, Name(Label)
			, Preserve(Strict)
			, Hot(B.GetHotItem())
		{
		}

		~TToolbarMnemonicBoundary()
		{
			const auto AfterHot = Bar ? Bar.Get()->GetHotItem() : std::optional<std::size_t>{};
			const TDesktopBoundaryState After;
			const bool Same = RunnerDesktopPreserved(Before, After) && Hot == AfterHot;

			if (Preserve)
				CHECK(Same);
		}
	};
#ifdef DCL_RUNTIME_INSTRUMENTED
	inline bool DispatchToolbarMnemonic(Dcl::TForm& Form, Dcl::TToolBar& Bar, wchar_t Key, bool Preserve = true)
	{
		TToolbarMnemonicBoundary Boundary(Bar, Preserve, Preserve ? "toolbar-dispatch" : "ordinary-button-dispatch");
		return Dcl::Detail::TBarTestAccess::DispatchMnemonic(Form, Key);
	}
#endif
}
