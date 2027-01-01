#pragma once
#include <dcl/api.hpp>
#include "image_projection_info.hpp"
#include <dcl/windows_images.hpp>
#include <array>
#include <vector>

namespace Dcl
{
	class TTreeView;
	class TListView;
}

namespace Dcl::Detail
{
	struct TImageCountPair
	{
		std::uint64_t Created, Released;
	};

	struct TImageResourceCounts
	{
		std::array<TImageCountPair, 11> Resources;
	};

	struct TDecodedImageReceipt
	{
		TPixelSize Size;
		unsigned Depth;
		std::vector<std::byte> Pixels = std::vector<std::byte>(0);
	};

	struct TImageTestAccess
	{
		DCL_API static void ForgetCachedViews(TImageList&);
		DCL_API static std::array<const void*, 4> InstalledOwnership(const TTreeView&);
		DCL_API static std::array<const void*, 4> InstalledOwnership(const TListView&);
		DCL_API static TImageResourceCounts Counts();
		DCL_API static TImageProjectionInfo Describe(const TNativeImageView&, std::size_t);
		DCL_API static TDecodedImageReceipt Decode(std::span<const std::byte> Png, TPixelSize Size);
		DCL_API static std::array<std::size_t, 3> Clients(const TImageList&);
		DCL_API static std::size_t ActionClients(const TImageList&);
		DCL_API static std::array<std::size_t, 5> RegistrySizes(const TImageList&);
		DCL_API static std::uint64_t MembershipRevision(const TImageList&);
		DCL_API static void SetMembershipRevision(TImageList&, std::uint64_t);
		DCL_API static TDecodedImageReceipt Project(const TImageEntry&, TPixelSize, TImageColorDepth);
	};
}
