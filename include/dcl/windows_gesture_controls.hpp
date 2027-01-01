#pragma once
#include <dcl/windows_gestures.hpp>
#include <dcl/windows_list_view.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TModernControlAccess;
		struct TGestureControlAccess;
		struct TTouchKeyboardTestAccess;
	} // namespace Detail
	class TGesturePreview;
	enum class TTouchKeyboardLayout
	{
		Standard,
		NumPad
	};

	template<>
	struct TEventCppType<TGestureDefinition>
	{
		static constexpr std::string_view Name = "Dcl::TGestureDefinition", Header = "dcl/gesture_values.hpp";
	};

	class TGestureListView final : public TListView
	{
	protected:
		DCL_API void SelectionChanged() override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	public:
		DCL_API explicit TGestureListView(TConstructionKey);
		using TIdentityClass = TGestureListView;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TGestureManager> GetGestureManager() const;
		DCL_API void SetGestureManager(TComponentRef<TGestureManager>);
		__declspec(property(get = GetGestureManager, put = SetGestureManager)) TComponentRef<TGestureManager> GestureManager;
		DCL_API bool GetGroupView() const;
		DCL_API void SetGroupView(bool);
		__declspec(property(get = GetGroupView, put = SetGroupView)) bool GroupView;
		DCL_API int GetSelectedGestureID() const;
		DCL_API void SelectGesture(int GestureID);
		__declspec(property(get = GetSelectedGestureID, put = SelectGesture)) int SelectedGestureID;

	private:
		friend struct Detail::TGestureControlAccess;
		friend struct Detail::TModernControlAccess;
		std::vector<TComponentRef<TGesturePreview>> Previews_;
		bool Groups_ = false;
		TComponentRef<TGestureManager> Manager_;
		void Refresh();
	};

	class TGestureRecorder final : public TCustomControl
	{
	public:
		DCL_API explicit TGestureRecorder(TConstructionKey);
		using TIdentityClass = TGestureRecorder;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TGestureManager> GetGestureManager() const;
		DCL_API void SetGestureManager(TComponentRef<TGestureManager>);
		__declspec(property(get = GetGestureManager, put = SetGestureManager)) TComponentRef<TGestureManager> GestureManager;
		DCL_API const TGestureDefinition& GetGesture() const;
		__declspec(property(get = GetGesture)) const TGestureDefinition& Gesture;

		TEvent<const TGestureDefinition&>& GetOnGestureRecorded() noexcept
		{
			return Recorded_;
		}

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TGestureControlAccess;
		friend struct Detail::TModernControlAccess;
		TComponentRef<TGestureManager> Manager_;
		TGestureDefinition Gesture_;
		std::vector<TGesturePoint> Points_;
		bool Recording_ = false;
		TEvent<const TGestureDefinition&> Recorded_;
	};

	class TGesturePreview final : public TCustomControl
	{
	public:
		DCL_API explicit TGesturePreview(TConstructionKey);
		using TIdentityClass = TGesturePreview;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TGestureListView> GetGestureProvider() const;
		DCL_API void SetGestureProvider(TComponentRef<TGestureListView>);
		__declspec(property(get = GetGestureProvider, put = SetGestureProvider)) TComponentRef<TGestureListView> GestureProvider;
		DCL_API int GetGestureID() const;
		DCL_API void SetGestureID(int);
		__declspec(property(get = GetGestureID, put = SetGestureID)) int GestureID;
		DCL_API bool GetAnimate() const;
		DCL_API void SetAnimate(bool);
		__declspec(property(get = GetAnimate, put = SetAnimate)) bool Animate;
		DCL_API int GetAnimateShortDelay() const;
		DCL_API void SetAnimateShortDelay(int);
		__declspec(property(get = GetAnimateShortDelay, put = SetAnimateShortDelay)) int AnimateShortDelay;
		DCL_API int GetAnimateLongDelay() const;
		DCL_API void SetAnimateLongDelay(int);
		__declspec(property(get = GetAnimateLongDelay, put = SetAnimateLongDelay)) int AnimateLongDelay;
		DCL_API void SetGesture(const TGestureDefinition&);

		std::size_t GetAnimationPosition() const noexcept
		{
			return Position_;
		}

	protected:
		DCL_API void ReleaseHiddenPaintResources() noexcept override;
		DCL_API void NativeHandleCreated() override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TGestureControlAccess;
		friend struct Detail::TModernControlAccess;
		TComponentRef<TGestureListView> Provider_;
		void Refresh();
		friend class TGestureListView;
		void Tick();
		int FrameDelay() const noexcept;
		void EnsureAnimation();
		const TGestureDefinition* CurrentGesture() const;
		TGestureDefinition UserGesture_;
		int Id_ = 0;
		bool Animate_ = true;
		int Short_ = 75, Long_ = 500;
		std::size_t Position_ = 0;
		UINT_PTR Timer_ = 0;
	};

	class TTouchKeyboard final : public TCustomControl
	{
	public:
		DCL_API explicit TTouchKeyboard(TConstructionKey);
		using TIdentityClass = TTouchKeyboard;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TTouchKeyboardLayout GetLayout() const;
		DCL_API void SetLayout(TTouchKeyboardLayout);
		__declspec(property(get = GetLayout, put = SetLayout)) TTouchKeyboardLayout Layout;
		DCL_API int GetRepeatDelay() const;
		DCL_API void SetRepeatDelay(int);
		__declspec(property(get = GetRepeatDelay, put = SetRepeatDelay)) int RepeatDelay;
		DCL_API int GetRepeatRate() const;
		DCL_API void SetRepeatRate(int);
		__declspec(property(get = GetRepeatRate, put = SetRepeatRate)) int RepeatRate;
		DCL_API bool GetCapsLock() const;
		DCL_API bool GetShift() const;

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TGestureControlAccess;
		friend struct Detail::TModernControlAccess;
		friend struct Detail::TTouchKeyboardTestAccess;
		using TInputSink = void (*)(std::span<const INPUT>, void*);
		TInputSink Sink_ = nullptr;
		void* SinkData_ = nullptr;
		void Refresh();
		void Press(unsigned Key);
		void Repeat();
		void SendKey(unsigned Key);
		TTouchKeyboardLayout Layout_ = TTouchKeyboardLayout::Standard;
		int Delay_ = 300, Rate_ = 50;
		bool Shift_ = false, Control_ = false, Alt_ = false, Caps_ = false;
		bool Repeated_ = false, Armed_ = false;
		unsigned Pressed_ = 0;
		UINT_PTR Timer_ = 0;
	};
} // namespace Dcl
