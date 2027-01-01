#pragma once
#include <dcl/windows.hpp>
#include "native_font_access.hpp"
#include "command_view_consumer.hpp"
#include "native_command_ids.hpp"
#include "popup_track_participant.hpp"
#include "image_client_owner.hpp"
#include "native_image_delivery.hpp"

namespace Dcl::Detail
{
	struct TNativeControlOwner : TCommandViewConsumer
	{
		TComponentRef<TWinControl> Self;
		HWND Window = nullptr;
		std::uint64_t Generation = 1, InputMeaning = 1;
		bool Working = false, CommandRetired = false;

		explicit TNativeControlOwner(TWinControl& Control)
			: Self(Control)
		{
			Stage = TCommandViewStage::Compound;
		}

		virtual ~TNativeControlOwner() = default;
		virtual const wchar_t* NativeClass() const noexcept = 0;
		virtual DWORD NativeStyle() const noexcept = 0;
		virtual void AlignmentChanged() = 0;
		virtual void Created(TWinControl&) = 0;
		virtual void Release(TWinControl&) = 0;
		virtual void Destroyed(TWinControl&) = 0;
		virtual bool Message(TWinControl&, HWND, UINT, WPARAM, LPARAM, LRESULT&, TNativeFontDelivery) = 0;
		virtual bool NotifyParent(TWinControl&, UINT, WPARAM, LPARAM, LRESULT&) = 0;
		virtual void ReserveInput(TWinControl&, unsigned, bool) = 0;
		virtual void PrepareRetirement(TWinControl&) = 0;
		virtual void Retire(TWinControl&, bool, bool) = 0;
		virtual TForm* CommandForm() const noexcept = 0;
		virtual bool HasCommandView() const noexcept = 0;

		virtual std::shared_ptr<TNativeCommandIdentityOwner> IdentityOwner() const
		{
			return {};
		}

		virtual bool IsMeasured(const TWinControl&) const = 0;
		virtual TPixelSize RequiredClientSize() const = 0;
		virtual void VerifyBounds(TWinControl&, TPixelBounds) = 0;

		virtual std::optional<TControlHint> NativeHintAt(TPixelPoint) const
		{
			return {};
		}

		virtual std::optional<RECT> PopupAnchor() const
		{
			return {};
		}

		virtual TComponentRef<TImageList> BoundImages() const
		{
			return {};
		}

		virtual void DetachImages(TImageList&)
		{
		}

		virtual std::unique_ptr<TPreparedOwnerImageRemap> PrepareImageRemap()
		{
			return {};
		}

		virtual TNativeOwnerImageDelivery ObserveImageDelivery(TWinControl&, HWND, UINT, WPARAM, LPARAM)
		{
			return {};
		}
	};
	struct TNativeOwnerStamp;

	struct TNativeControlOwnerAccess
	{
		static bool InputMessage(UINT);
		static void Capture(TNativeSession&, std::vector<TNativeOwnerStamp>&) noexcept;
		static bool Stale(const std::vector<TNativeOwnerStamp>&, const MSG&);
		static bool Stale(TWinControl&, HWND, UINT);
		static void RetrievedHook(const MSG&) noexcept;
		static const std::shared_ptr<TNativeControlOwner>& State(const TWinControl&);
		static bool NotifyParent(TWinControl&, UINT, WPARAM, LPARAM, LRESULT&);
	};
}
