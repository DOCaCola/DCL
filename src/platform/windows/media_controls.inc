namespace Detail
{
	struct TMultimediaApi
	{
		TSystemLibrary Library{ L"winmm.dll" };
		decltype(&::mmioOpenW) OpenStream = Library.Get<decltype(OpenStream)>("mmioOpenW");
		decltype(&::mmioClose) CloseStream = Library.Get<decltype(CloseStream)>("mmioClose");
		decltype(&::mmioDescend) Descend = Library.Get<decltype(Descend)>("mmioDescend");
		decltype(&::mmioRead) ReadStream = Library.Get<decltype(ReadStream)>("mmioRead");
		decltype(&::mciSendCommandW) SendCommand = Library.Get<decltype(SendCommand)>("mciSendCommandW");
		decltype(&::mciGetErrorStringW) ErrorString = Library.Get<decltype(ErrorString)>("mciGetErrorStringW");
	};

#ifdef DCL_RUNTIME_INSTRUMENTED
	inline TMultimediaApi& MultimediaApi()
	{
		thread_local TMultimediaApi Api;
		return Api;
	}

	TWidgetTestAccess::TMediaCommand TWidgetTestAccess::ExchangeMediaCommand(TMediaCommand Command)
	{
		return std::exchange(MultimediaApi().SendCommand, Command);
	}
#else
	inline const TMultimediaApi& MultimediaApi()
	{
		static const TMultimediaApi Api;
		return Api;
	}
#endif

	struct TMediaAccess
	{
		struct TButtonParts;
		static constexpr const wchar_t* DeviceNames[]{ L"", L"AVIVideo", L"CDAudio", L"DAT", L"DigitalVideo", L"MMMovie", L"Other", L"Overlay",
			L"Scanner", L"Sequencer", L"VCR", L"Videodisc", L"WaveAudio" };

		static DWORD Style(const TAnimate& Clip)
		{
			const auto& S = Clip.Settings_;
			return (S.Center ? ACS_CENTER : 0) | (S.Transparent ? ACS_TRANSPARENT : 0) | (S.Timers ? ACS_TIMER : 0);
		}

		struct TDisplays final : TDisplaySession
		{
			std::vector<TComponentRef<TMediaPlayer>> Players;

			void DisplayChanged(TWinControl& C, HWND Window) override
			{
				for (auto& R : Players)
					if (R && R.Get()->Display_.GetIdentity() == C.GetIdentity())
						R.Get()->SetDisplayWindow(Window);
			}
		};

		static TDisplays& Displays(TNativeSession& S)
		{
			if (!S.Displays)
				S.Displays = std::make_unique<TDisplays>();
			return static_cast<TDisplays&>(*S.Displays);
		}

		static bool Command(TAnimate& A, unsigned Code)
		{
			if (Code != ACN_START && Code != ACN_STOP)
				return false;
			if (A.GetMode() == TCreationMode::Runtime && A.Opened_)
				A.NotifyPlayback(Code == ACN_START);
			return true;
		}

		static void Validate(const TAnimate::TSettings& S)
		{
			for (const auto* Text : { &S.FileName, &S.ResName, &S.ResourceModule })
				TCommandAccess::Text(*Text, false);
			if (S.ResID < 0 || S.ResID > 65535 || S.StartFrame < 1 || S.StartFrame > 65535 || S.StopFrame < 0 || S.StopFrame > 65535 ||
				(S.StopFrame && S.StopFrame < S.StartFrame) || S.Repetitions < 0)
				throw std::invalid_argument("Invalid animation range or resource identifier.");
			if ((!S.FileName.empty() && (!S.ResName.empty() || S.ResID)) || (!S.ResName.empty() && S.ResID))
				throw std::invalid_argument("An animation has one file or resource source.");
		}

		static void Validate(const TMediaPlayer::TSettings& S)
		{
			TCommandAccess::Text(S.FileName, false);
			if (static_cast<unsigned>(S.DeviceType) >= std::size(DeviceNames) || (S.EnabledButtons | S.ColoredButtons | S.VisibleButtons) > 511)
				throw std::invalid_argument("Invalid media device or button set.");
		}

		static TAnimate::TSettings Read(TAnimate*, std::span<const TPropertyValue> V);
		static TMediaPlayer::TSettings Read(TMediaPlayer*, std::span<const TPropertyValue> V);

		template<class C>
		struct TWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<C> Target;
			typename C::TSettings Before, After;

			TWrite(C& Control, std::span<const TPropertyValue> V)
				: Target(Control)
				, Before(Control.Settings_)
				, After(Read(&Control, V))
			{
				Validate(After);
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->Settings_ == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Target.Model()->Settings_, After);
			}

			void Complete() override
			{
				if (Target)
					Target.Get()->Project(Before);
			}
		};

		static void SelectSource(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
		{
			const auto Has = [&](std::string_view Key)
			{
				return std::ranges::find(Keys, Key) != Keys.end();
			};
			if (Has("FileName") && !std::get<std::wstring>(V[0]).empty())
			{
				if (!Has("ResName"))
					V[1] = std::wstring{};
				if (!Has("ResID"))
					V[2] = std::int64_t{ 0 };
			}
			else if (Has("ResName") && !std::get<std::wstring>(V[1]).empty())
			{
				if (!Has("FileName"))
					V[0] = std::wstring{};
				if (!Has("ResID"))
					V[2] = std::int64_t{ 0 };
			}
			else if (Has("ResID") && std::get<std::int64_t>(V[2]))
			{
				if (!Has("FileName"))
					V[0] = std::wstring{};
				if (!Has("ResName"))
					V[1] = std::wstring{};
			}
		}

		struct TDisplayWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TMediaPlayer> Player;
			TComponentRef<TWinControl> Before, After;

			TDisplayWrite(TMediaPlayer& M, TComponentRef<TWinControl> V)
				: Player(M)
				, Before(M.Display_)
				, After(V)
			{
				if (V.GetIdentity() && (!V || V.Get()->GetMode() != M.GetMode() || &V.Get()->GetContext() != &M.GetContext()))
					throw std::invalid_argument("Display must be a live windowed control in the same context.");
			}

			bool IsCurrent() const override
			{
				return Player.Model() && Player.Model()->Display_.GetIdentity() == Before.GetIdentity() && (!After.GetIdentity() || After);
			}

			void Publish() noexcept override
			{
				Player.Model()->Display_ = After;
			}

			void Complete() override
			{
				if (Player)
					Player.Get()->ApplyDisplay();
			}
		};
	};
} // namespace Detail

#include "animate.inc"
DCL_BEGIN_COLD_CODE
#include "media_metadata.inc"
DCL_END_COLD_CODE
#include "media_player.inc"
#include "media_player_buttons.inc"

bool TAnimate::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && Detail::TMediaAccess::Command(*this, HIWORD(WParam)))
	{
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
