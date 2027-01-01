#pragma once
#include <dcl/gesture_values.hpp>
#include <dcl/events.hpp>
#include <windows.h>

namespace Dcl
{
	class TControl;
	class TWinControl;
	class TGestureManager;

	namespace Detail
	{
		struct TGestureAccess;
		struct TGestureStroke;
	}
	enum class TStandardGesture
	{
		Left = 1,
		Right,
		Up,
		Down,
		UpLeft,
		UpRight,
		DownLeft,
		DownRight,
		LeftUp,
		LeftDown,
		RightUp,
		RightDown,
		UpDown,
		DownUp,
		LeftRight,
		RightLeft,
		UpLeftLong,
		UpRightLong,
		DownLeftLong,
		DownRightLong,
		Scratchout,
		Triangle,
		Square,
		Check,
		Curlicue,
		DoubleCurlicue,
		Circle,
		DoubleCircle,
		SemiCircleLeft,
		SemiCircleRight,
		ChevronUp,
		ChevronDown,
		ChevronLeft,
		ChevronRight
	};
	enum class TInteractiveGestures : unsigned
	{
		None = 0,
		Zoom = 1,
		Pan = 2,
		Rotate = 4,
		TwoFingerTap = 8,
		PressAndTap = 16
	};
	enum class TInteractiveGestureOptions : unsigned
	{
		None = 0,
		PanSingleFingerHorizontal = 1,
		PanSingleFingerVertical = 2,
		PanInertia = 4,
		PanGutter = 8,
		ParentPassthrough = 16
	};
	enum class TTabletOptions : unsigned
	{
		None = 0,
		PressAndHold = 1,
		PenTapFeedback = 2,
		PenBarrelFeedback = 4,
		TouchUIForceOn = 8,
		TouchUIForceOff = 16,
		TouchSwitch = 32,
		Flicks = 64,
		SmoothScrolling = 128,
		FlickFallbackKeys = 256
	};

	template<class E>
		requires(std::same_as<E, TInteractiveGestures> || std::same_as<E, TInteractiveGestureOptions> || std::same_as<E, TTabletOptions>)
	constexpr E operator|(E A, E B) noexcept
	{
		return static_cast<E>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}
	enum class TGestureFlags : unsigned
	{
		None = 0,
		Begin = 1,
		Inertia = 2,
		End = 4
	};

	struct TGestureEventInfo
	{
		int GestureID = 0;
		TGesturePoint Location;
		TGestureFlags Flags = TGestureFlags::None;
		double Angle = 0;
		TGesturePoint InertiaVector;
		unsigned Distance = 0;
		TGesturePoint TapLocation;
	};

	template<>
	struct TEventCppType<TGestureEventInfo>
	{
		static constexpr std::string_view Name = "Dcl::TGestureEventInfo", Header = "dcl/windows_touch.hpp";
	};

	class TTouchManager
	{
	public:
		DCL_API TComponentRef<TGestureManager> GetGestureManager() const;
		DCL_API void SetGestureManager(TComponentRef<TGestureManager>);
		DCL_API TInteractiveGestures GetInteractiveGestures() const;
		DCL_API void SetInteractiveGestures(TInteractiveGestures);
		DCL_API TInteractiveGestureOptions GetInteractiveGestureOptions() const;
		DCL_API void SetInteractiveGestureOptions(TInteractiveGestureOptions);
		DCL_API TTabletOptions GetTabletOptions() const;

		DCL_API TTabletOptions GetLocalTabletOptions() const;

		DCL_API void SetTabletOptions(TTabletOptions);
		DCL_API bool GetParentTabletOptions() const;
		DCL_API void SetParentTabletOptions(bool);
		__declspec(property(get = GetGestureManager, put = SetGestureManager)) TComponentRef<TGestureManager> GestureManager;
		__declspec(property(get = GetInteractiveGestures, put = SetInteractiveGestures)) TInteractiveGestures InteractiveGestures;
		__declspec(property(
			get = GetInteractiveGestureOptions, put = SetInteractiveGestureOptions)) TInteractiveGestureOptions InteractiveGestureOptions;
		__declspec(property(get = GetTabletOptions, put = SetTabletOptions)) TTabletOptions TabletOptions;
		__declspec(property(get = GetParentTabletOptions, put = SetParentTabletOptions)) bool ParentTabletOptions;

	private:
		friend class TControl;
		friend class TWinControl;
		std::optional<LRESULT> NativeMessage(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		friend struct Detail::TGestureAccess;
		friend struct Detail::TGestureStroke;
		explicit TTouchManager(TControl&);
		TControl& Owner_;
		TComponentRef<TGestureManager> Manager_;
		TInteractiveGestures Interactive_ = TInteractiveGestures::PressAndTap;
		TInteractiveGestureOptions Options_ = TInteractiveGestureOptions::ParentPassthrough;
		TTabletOptions Tablet_ = TTabletOptions::PressAndHold;
		bool ParentTablet_ = true;
		TEvent<const TGestureEventInfo&, bool&> Event_;
		std::shared_ptr<Detail::TGestureStroke> Stroke_;
		TComponentRef<TControl> InteractiveTarget_;
	};
} // namespace Dcl
