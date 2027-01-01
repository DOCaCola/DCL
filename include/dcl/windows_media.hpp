#pragma once
#include <dcl/windows_custom.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TMediaAccess;
	}
	enum class TMediaButton
	{
		Play,
		Pause,
		Stop,
		Next,
		Prev,
		Step,
		Back,
		Record,
		Eject
	};
	using TMediaButtons = unsigned;

	constexpr TMediaButtons MediaButtonBit(TMediaButton Button)
	{
		return 1U << static_cast<unsigned>(Button);
	}

	struct TMediaCapabilities
	{
		bool CanPlay = false;
		bool CanRecord = false;
		bool CanEject = false;
		bool CanStep = false;
		bool UsesWindow = false;
		bool operator==(const TMediaCapabilities&) const = default;
	};

	enum class TMediaDeviceType
	{
		AutoSelect,
		AVIVideo,
		CDAudio,
		DAT,
		DigitalVideo,
		MMMovie,
		Other,
		Overlay,
		Scanner,
		Sequencer,
		VCR,
		Videodisc,
		WaveAudio
	};
	enum class TMediaTimeFormat
	{
		Milliseconds,
		HMS,
		MSF,
		Frames,
		SMPTE24,
		SMPTE25,
		SMPTE30,
		SMPTE30Drop,
		Bytes,
		Samples,
		TMSF
	};
	enum class TMediaMode
	{
		NotReady,
		Stopped,
		Playing,
		Recording,
		Seeking,
		Paused,
		Open
	};
	enum class TMediaNotify
	{
		Successful,
		Superseded,
		Aborted,
		Failure
	};

	template<>
	struct TEventCppType<TMediaButton>
	{
		static constexpr std::string_view Name = "Dcl::TMediaButton", Header = "dcl/windows_media.hpp";
	};

	template<>
	struct TEventCppType<TMediaNotify>
	{
		static constexpr std::string_view Name = "Dcl::TMediaNotify", Header = "dcl/windows_media.hpp";
	};

	class TAnimate : public TWinControl
	{
	public:
		DCL_API explicit TAnimate(TConstructionKey);
		using TIdentityClass = TAnimate;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetFileName() const;
		DCL_API void SetFileName(std::wstring_view Value);
		__declspec(property(get = GetFileName, put = SetFileName)) std::wstring_view FileName;
		DCL_API std::wstring_view GetResName() const;
		DCL_API void SetResName(std::wstring_view Value);
		__declspec(property(get = GetResName, put = SetResName)) std::wstring_view ResName;
		DCL_API int GetResID() const;
		DCL_API void SetResID(int Value);
		__declspec(property(get = GetResID, put = SetResID)) int ResID;
		DCL_API std::wstring_view GetResourceModule() const;
		DCL_API void SetResourceModule(std::wstring_view Value);
		__declspec(property(get = GetResourceModule, put = SetResourceModule)) std::wstring_view ResourceModule;
		DCL_API bool GetActive() const;
		DCL_API void SetActive(bool Value);
		__declspec(property(get = GetActive, put = SetActive)) bool Active;
		DCL_API bool GetCenter() const;
		DCL_API void SetCenter(bool Value);
		__declspec(property(get = GetCenter, put = SetCenter)) bool Center;
		DCL_API bool GetTransparent() const;
		DCL_API void SetTransparent(bool Value);
		__declspec(property(get = GetTransparent, put = SetTransparent)) bool Transparent;
		DCL_API int GetRepetitions() const;
		DCL_API void SetRepetitions(int Value);
		__declspec(property(get = GetRepetitions, put = SetRepetitions)) int Repetitions;
		DCL_API int GetStartFrame() const;
		DCL_API void SetStartFrame(int Value);
		__declspec(property(get = GetStartFrame, put = SetStartFrame)) int StartFrame;
		DCL_API int GetStopFrame() const;
		DCL_API void SetStopFrame(int Value);
		__declspec(property(get = GetStopFrame, put = SetStopFrame)) int StopFrame;
		DCL_API bool GetTimers() const;
		DCL_API void SetTimers(bool Value);
		__declspec(property(get = GetTimers, put = SetTimers)) bool Timers;
		DCL_API int GetFrameCount() const;
		__declspec(property(get = GetFrameCount)) int FrameCount;
		DCL_API int GetFrameWidth() const;
		__declspec(property(get = GetFrameWidth)) int FrameWidth;
		DCL_API int GetFrameHeight() const;
		__declspec(property(get = GetFrameHeight)) int FrameHeight;
		DCL_API HMODULE GetResHandle() const;
		DCL_API void SetResHandle(HMODULE Value);
		__declspec(property(get = GetResHandle, put = SetResHandle)) HMODULE ResHandle;
		DCL_API TEvent<>& GetOnOpen();
		DCL_API TEvent<>& GetOnClose();
		DCL_API TEvent<>& GetOnStart();
		DCL_API TEvent<>& GetOnStop();
		DCL_API void Play();
		DCL_API void Play(int FromFrame, int ToFrame, int Count);
		DCL_API void Stop();
		DCL_API void Seek(int Frame);
		DCL_API void Reset();
		DCL_API void Close();
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API void NativeHandleDestroyed() override;

		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API ~TAnimate() noexcept override;

	private:
		friend struct Detail::TMediaAccess;

		struct TSettings
		{
			std::wstring FileName = {};
			std::wstring ResName = {};
			int ResID = 0;
			std::wstring ResourceModule = {};
			bool Active = false;
			bool Center = true;
			bool Transparent = true;
			int Repetitions = 0;
			int StartFrame = 1;
			int StopFrame = 0;
			bool Timers = false;
			bool operator==(const TSettings&) const = default;
		};

		TSettings Settings_;
		void Change(TSettings);
		void Project(const TSettings& Previous);
		TEvent<> OnOpen_;
		TEvent<> OnClose_;
		TEvent<> OnStart_;
		TEvent<> OnStop_;
		HMODULE ResourceHandle_ = nullptr;
		HMODULE LoadedModule_ = nullptr;
		int Count_ = 0, Width_ = 0, Height_ = 0;
		bool Opened_ = false, Playing_ = false;
		void OpenClip(bool Replace = false);
		void ReleaseClip(bool Announce);
		void NotifyPlayback(bool Started);
	};

	class TMediaPlayer : public TCustomControl
	{
	public:
		DCL_API explicit TMediaPlayer(TConstructionKey);
		using TIdentityClass = TMediaPlayer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TMediaCapabilities GetCapabilities() const;
		__declspec(property(get = GetCapabilities)) TMediaCapabilities Capabilities;
		DCL_API TMediaDeviceType GetDeviceType() const;
		DCL_API void SetDeviceType(TMediaDeviceType Value);
		__declspec(property(get = GetDeviceType, put = SetDeviceType)) TMediaDeviceType DeviceType;
		DCL_API std::wstring_view GetFileName() const;
		DCL_API void SetFileName(std::wstring_view Value);
		__declspec(property(get = GetFileName, put = SetFileName)) std::wstring_view FileName;
		DCL_API bool GetAutoOpen() const;
		DCL_API void SetAutoOpen(bool Value);
		__declspec(property(get = GetAutoOpen, put = SetAutoOpen)) bool AutoOpen;
		DCL_API bool GetAutoEnable() const;
		DCL_API void SetAutoEnable(bool Value);
		__declspec(property(get = GetAutoEnable, put = SetAutoEnable)) bool AutoEnable;
		DCL_API bool GetAutoRewind() const;
		DCL_API void SetAutoRewind(bool Value);
		__declspec(property(get = GetAutoRewind, put = SetAutoRewind)) bool AutoRewind;
		DCL_API bool GetShareable() const;
		DCL_API void SetShareable(bool Value);
		__declspec(property(get = GetShareable, put = SetShareable)) bool Shareable;
		DCL_API TMediaButtons GetVisibleButtons() const;
		DCL_API void SetVisibleButtons(TMediaButtons Value);
		__declspec(property(get = GetVisibleButtons, put = SetVisibleButtons)) TMediaButtons VisibleButtons;
		DCL_API TMediaButtons GetEnabledButtons() const;
		DCL_API void SetEnabledButtons(TMediaButtons Value);
		__declspec(property(get = GetEnabledButtons, put = SetEnabledButtons)) TMediaButtons EnabledButtons;
		DCL_API TMediaButtons GetColoredButtons() const;
		DCL_API void SetColoredButtons(TMediaButtons Value);
		__declspec(property(get = GetColoredButtons, put = SetColoredButtons)) TMediaButtons ColoredButtons;
		DCL_API TComponentRef<TWinControl> GetDisplay() const;
		DCL_API void SetDisplay(TComponentRef<TWinControl> Value);
		__declspec(property(get = GetDisplay, put = SetDisplay)) TComponentRef<TWinControl> Display;
		DCL_API TPixelBounds GetDisplayRect() const;
		DCL_API void SetDisplayRect(TPixelBounds Value);
		__declspec(property(get = GetDisplayRect, put = SetDisplayRect)) TPixelBounds DisplayRect;
		DCL_API TMediaTimeFormat GetTimeFormat() const;
		DCL_API void SetTimeFormat(TMediaTimeFormat Value);
		__declspec(property(get = GetTimeFormat, put = SetTimeFormat)) TMediaTimeFormat TimeFormat;
		DCL_API unsigned GetPosition() const;
		DCL_API void SetPosition(unsigned Value);
		__declspec(property(get = GetPosition, put = SetPosition)) unsigned Position;
		DCL_API unsigned GetLength() const;
		__declspec(property(get = GetLength)) unsigned Length;
		DCL_API unsigned GetStart() const;
		__declspec(property(get = GetStart)) unsigned Start;
		DCL_API unsigned GetTracks() const;
		__declspec(property(get = GetTracks)) unsigned Tracks;
		DCL_API unsigned GetTrackLength(unsigned Track) const;
		__declspec(property(get = GetTrackLength)) unsigned TrackLength[];
		DCL_API unsigned GetTrackPosition(unsigned Track) const;
		__declspec(property(get = GetTrackPosition)) unsigned TrackPosition[];
		DCL_API unsigned GetError() const;
		__declspec(property(get = GetError)) unsigned Error;
		DCL_API unsigned GetDeviceID() const;
		__declspec(property(get = GetDeviceID)) unsigned DeviceID;
		DCL_API std::wstring GetErrorMessage() const;
		__declspec(property(get = GetErrorMessage)) std::wstring ErrorMessage;
		DCL_API TMediaMode GetMediaMode() const;
		__declspec(property(get = GetMediaMode)) TMediaMode Mode;
		DCL_API bool GetWait() const;
		DCL_API void SetWait(bool Value);
		__declspec(property(get = GetWait, put = SetWait)) bool Wait;
		DCL_API bool GetNotify() const;
		DCL_API void SetNotify(bool Value);
		__declspec(property(get = GetNotify, put = SetNotify)) bool Notify;
		DCL_API TMediaNotify GetNotifyValue() const;
		__declspec(property(get = GetNotifyValue)) TMediaNotify NotifyValue;
		DCL_API TEvent<TMediaNotify>& GetOnNotify();
		DCL_API TEvent<TMediaButton, bool&>& GetOnClick();
		DCL_API TEvent<TMediaButton>& GetOnPostClick();
		DCL_API void Open();
		DCL_API void Close();
		DCL_API void Play();
		DCL_API void Pause();
		DCL_API void Stop();
		DCL_API void Next();
		DCL_API void Previous();
		DCL_API void Step();
		DCL_API void Back();
		DCL_API void StartRecording();
		DCL_API void Eject();
		DCL_API void Rewind();

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API void NativeHandleDestroyed() override;

		DCL_API ~TMediaPlayer() noexcept override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void CancelInteraction() override;
		DCL_API UINT GetDialogCode() const override;

	private:
		friend struct Detail::TMediaAccess;

		struct TSettings
		{
			TMediaDeviceType DeviceType = TMediaDeviceType::AutoSelect;
			std::wstring FileName = {};
			bool AutoOpen = false;
			bool AutoEnable = true;
			bool AutoRewind = true;
			bool Shareable = false;
			TMediaButtons VisibleButtons = 511;
			TMediaButtons EnabledButtons = 511;
			TMediaButtons ColoredButtons = 511;
			bool operator==(const TSettings&) const = default;
		};

		TSettings Settings_;
		void Change(TSettings);
		void Project(const TSettings& Previous);
		TEvent<TMediaNotify> OnNotify_;
		TEvent<TMediaButton, bool&> OnClick_;
		TEvent<TMediaButton> OnPostClick_;
		unsigned Device_ = 0;
		mutable unsigned Error_ = 0;
		TMediaCapabilities Capabilities_;
		mutable TMediaMode ButtonMode_ = TMediaMode::NotReady;
		TComponentRef<TWinControl> Display_;
		std::optional<TPixelBounds> Destination_;
		std::optional<bool> Wait_, Notify_;
		TMediaNotify LastNotify_ = TMediaNotify::Successful;
		int Pressed_ = -1, Focused_ = 0;
		void ReleaseDevice() noexcept;
		unsigned Status(unsigned Item, unsigned Options = 0, unsigned Track = 0) const;
		unsigned Flags(bool Wait, bool Notify);
		void Command(unsigned Message, unsigned Flags, void* Parameters);
		void ApplyDisplay();
		void SetDisplayWindow(HWND Window);
		void DeviceClosed() noexcept;
		void Skip(bool Forward);
		bool PreparePlayback();
		unsigned ReadMode() const;
		void RefreshButtonMode();
		bool ButtonEnabled(int Button) const;
		void Activate(int Button);
		int HitButton(TPixelPoint Point) const;
	};
} // namespace Dcl
