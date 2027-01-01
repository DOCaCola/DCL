#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_actions.hpp>

namespace Dcl::Detail
{
	struct TImageRemapContext
	{
		virtual ~TImageRemapContext() = default;
		virtual bool Contains(TComponentRef<TImageList>) const = 0;
		virtual int Map(TComponentRef<TImageList>, int) const = 0;
		virtual void Claim(TAction&, TComponentRef<TImageList>) = 0;
	};

	struct TPreparedOwnerImageRemap
	{
		virtual ~TPreparedOwnerImageRemap() = default;
		virtual bool IsCurrent() const = 0;
		virtual void Prepare(TImageRemapContext&) = 0;
		virtual void ValidateAction(TAction&, int Before, int After, const TImageRemapContext&) const = 0;
		virtual void Publish() noexcept = 0;
	};
}
