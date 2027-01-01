#pragma once
#include <dcl/windows.hpp>
#include <functional>

namespace DclTests::Windows
{
	void AccessibleSystemClose(Dcl::TForm&, const std::function<void()>& Settle, bool Closes);
}
