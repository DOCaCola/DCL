#pragma once
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	void ValidateSingleIcon(const TImageCollection&);
	HICON CreateAssetIcon(const TImageAsset&, TDpi, TPixelSize);
}
