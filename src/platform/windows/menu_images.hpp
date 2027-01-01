#pragma once
#include <dcl/windows_actions.hpp>
#include <memory>
#include <functional>
#include "image_projection_budget.hpp"

namespace Dcl::Detail
{
	struct TImageProjection;
	struct TMenuImage;

	struct TMenuImageRequest
	{
		TComponentRef<TAction> Action;
		TComponentRef<TImageList> Images;
		int Index = -1;
		bool Disabled = false;
		COLORREF Frame = CLR_NONE;
	};

	using TMenuImageResolver = std::function<std::shared_ptr<const TMenuImage>(const TMenuImageRequest&, TDpi)>;

	struct TMenuImage
	{
		HBITMAP const Bitmap;
		TComponentRef<TImageList> const Source;
		std::uint64_t const Revision;
		int const Index;
		TDpi const Dpi;
		bool const Disabled;
		COLORREF const Frame;
		TImageProjectionReservation Storage;
		std::shared_ptr<TImageProjection> const Projection;

		TMenuImage(HBITMAP Value, TComponentRef<TImageList> Images, std::uint64_t Version, const TMenuImageRequest& Request, TDpi Target,
			std::shared_ptr<TImageProjection> Lease, TImageProjectionReservation Reservation) noexcept
			: Bitmap(Value)
			, Source(Images)
			, Revision(Version)
			, Index(Request.Index)
			, Dpi(Target)
			, Disabled(Request.Disabled)
			, Frame(Request.Frame)
			, Storage(std::move(Reservation))
			, Projection(std::move(Lease))
		{
		}

		bool Matches(const TMenuImageRequest& Request, TDpi Target) const noexcept
		{
			return Source.GetIdentity() == Request.Images.GetIdentity() && Index == Request.Index && Disabled == Request.Disabled &&
				Frame == Request.Frame && Dpi == Target;
		}

		TMenuImage(const TMenuImage&) = delete;
		TMenuImage& operator=(const TMenuImage&) = delete;
		~TMenuImage() noexcept;
		bool Current() const noexcept;
	};

	std::shared_ptr<const TMenuImage> PrepareMenuImage(
		const TMenuImageRequest& Request, TDpi Dpi, const std::shared_ptr<const TMenuImage>& Existing = {});
}
