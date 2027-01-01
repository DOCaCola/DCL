#pragma once
#include <dcl/image_collection.hpp>

namespace DclTests
{
	// Existing fixtures with one source per slot construct that asset explicitly.
	inline Dcl::TImageCollection SingleVariantImages(std::span<const Dcl::TImageEntry> Sources)
	{
		std::vector<Dcl::TImageAsset> Assets;
		Assets.reserve(Sources.size());
		for (const auto& Source : Sources)
			Assets.emplace_back(Source);
		return Dcl::TImageCollection(Assets);
	}
}
