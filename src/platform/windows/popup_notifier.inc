namespace Detail
{
	struct TNotifierFontDelete
	{
		void operator()(HFONT Font) const noexcept
		{
			DeleteObject(Font);
		}
	};

	using TNotifierFont = std::unique_ptr<std::remove_pointer_t<HFONT>, TNotifierFontDelete>;

	struct TPopupNotifierState final : TNotificationPopup
	{
		explicit TPopupNotifierState(TPopupNotifier& Component)
			: Self(Component)
			, Close(Component)
			, Waiting(Component.IsLoading())
		{
		}

		TPopupNotifier& Self;
		TEvent<> Close;
		std::shared_ptr<TNativeSession> Session;
		bool Visible = false, Waiting, Updating = false;
		std::wstring Title, Text;
		TImageCollection Icon;
		TColorValue Color = TSystemColor::InfoBackground;
		TFontValue TitleFont = TSystemMessageFont{}, TextFont = TSystemMessageFont{};
		std::optional<TPixelPoint> Position;
		HWND Popup = nullptr, Button = nullptr, HiddenOwner = nullptr;
		TNotifierLayout Layout{};
		TNotifierFont Heading, Body;
		TNativeColorLease Background;
		std::optional<TNativeImageView> Image;

		TForm* Form() const
		{
			for (auto* P = Self.GetOwner(); P; P = P->GetOwner())
				if (P->GetClassIdentity().IsA(TForm::StaticIdentity()))
					return static_cast<TForm*>(P);
			return nullptr;
		}

		void OwnerWithdrawn(HWND Owner) noexcept override
		{
			if (!Owner)
				Waiting = true;
			if (Popup && (!Owner || GetWindow(Popup, GW_OWNER) == Owner))
				Withdraw();
		}

		void OwnerChanged(TForm* Owner, bool Realized) override
		{
			if (!Owner || Form() == Owner)
			{
				if (Realized)
					Waiting = false;
				Sync(Owner != nullptr);
			}
		}

		void Withdraw() noexcept
		{
			if (Popup && !DestroyWindow(Popup))
				FatalNativeCleanup();
			Heading.reset();
			Body.reset();
			Background.reset();
			Image.reset();
		}

		void Sync(bool Force = false);
		void Paint(HDC) const;

		void UserClose(HWND Origin)
		{
			if (Origin != Popup || !Visible)
				return;
			TDispatchScope Dispatch(Self.GetContext());
			Visible = false;
			Position.reset();
			Withdraw();
			Close.Invoke();
		}

		static LRESULT CALLBACK Procedure(HWND, UINT, WPARAM, LPARAM);
		static LRESULT CALLBACK ButtonProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	};

#include "popup_notifier_presenter.inc"

	HWND TPopupNotifierTestAccess::Popup(const TPopupNotifier& C)
	{
		return C.State_->Popup;
	}

	void TPopupNotifierTestAccess::HiddenOwner(TPopupNotifier& C, HWND W)
	{
		C.State_->HiddenOwner = W;
		C.State_->Sync(true);
	}
} // namespace Detail

TPopupNotifier::TPopupNotifier(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_unique<Detail::TPopupNotifierState>(*this))
{
	if (GetMode() == TCreationMode::Runtime)
	{
		auto& S = State_->Session;
		S = Detail::TNativeSession::Acquire(GetContext());
		S->ObserveReadiness();
		S->Notifiers.push_back(State_.get());
	}
}

TPopupNotifier::~TPopupNotifier() noexcept = default;

void TPopupNotifier::PrepareDisposal() noexcept
{
	if (State_->Session)
		std::erase(State_->Session->Notifiers, State_.get());
	State_->Withdraw();
	TComponent::PrepareDisposal();
}

TEvent<>& TPopupNotifier::GetOnClose() noexcept
{
	return State_->Close;
}

void TPopupNotifier::Show()
{
	CheckMutable();
	State_->Position.reset();
	State_->Visible = true;
	State_->Sync(true);
}

void TPopupNotifier::ShowAtPos(TPixelPoint Point)
{
	CheckMutable();
	State_->Position = Point;
	State_->Visible = true;
	State_->Sync(true);
}

void TPopupNotifier::Hide()
{
	CheckMutable();
	State_->Position.reset();
	State_->Visible = false;
	State_->Withdraw();
}
