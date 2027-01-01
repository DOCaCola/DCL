namespace Detail
{
	thread_local HWND HiddenHintOwner = nullptr;

	RECT HintRect(TPixelBounds B)
	{
		if (B.Width < 0 || B.Height < 0 || B.Left > INT_MAX - B.Width || B.Top > INT_MAX - B.Height)
			throw std::invalid_argument("Invalid hint rectangle.");
		return { B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
	}

	struct TBalloonHintState final
		: TTransientHint
		, TImageSubscriber
	{
		explicit TBalloonHintState(TBalloonHint& Component)
			: TImageSubscriber(Component)
			, Hint(Component)
		{
		}

		TBalloonHint& Hint;

		void DetachImages(TImageList& Source) override
		{
			if (Images.GetIdentity() == Source.GetIdentity())
				Hint.SetImages({});
		}

		std::uint32_t Delay = 500;
		int HideAfter = -1;
		TBalloonHintStyle Style = TBalloonHintStyle::Balloon;
		TComponentRef<TImageList> Images;
		std::weak_ptr<TNativeSession> Session;
		TComponentRef<TControl> Target;
		TComponentRef<TForm> Owner;
		RECT Anchor{};
		std::wstring Title, Description;
		int ImageIndex = -1;
		UINT_PTR Registration = 0;
		HWND Popup = nullptr;
		std::uint64_t Request = 0;

		bool Contains(const TControl& Control) const override
		{
			if (Owner.GetIdentity() == Control.GetIdentity() || Target.GetIdentity() == Control.GetIdentity())
				return true;
			for (auto* C = Target.Get(); C; C = C->GetParent())
				if (C == &Control)
					return true;
			return false;
		}

		bool Eligible() const override
		{
			auto* Form = Owner.Get();
			if (!Hint.IsApplicationReady() || !Form || !Form->IsApplicationReady() || !Form->GetHandle())
				return false;
			const bool HiddenProof = Form->GetHandle() == HiddenHintOwner;
			if (!HiddenProof && !IsWindowVisible(Form->GetHandle()))
				return false;
			if (!Target.GetIdentity())
				return true;
			for (auto* C = Target.Get(); C; C = C->GetParent())
			{
				if (!C->IsApplicationReady())
					return false;
				if (C == Form)
					return true;
				if (!C->GetVisible())
					return false;
				if (const auto* Native = TControlAccess::Window(*C); Native &&
					(!Native->GetHandle() || GetAncestor(Native->GetHandle(), GA_ROOT) != Form->GetHandle() ||
						!(GetWindowLongPtrW(Native->GetHandle(), GWL_STYLE) & WS_VISIBLE)))
					return false;
			}
			return false;
		}

		bool Content() const noexcept
		{
			return !Title.empty() || !Description.empty() || ImageIndex >= 0;
		}

		void Disarm(TNativeSession& Native) noexcept
		{
			if (Registration)
				Native.Timers->Stop(std::exchange(Registration, 0));
		}

		void Cancel() noexcept override
		{
			if (auto Native = Session.lock())
			{
				Disarm(*Native);
				std::erase(Native->ActiveHints, this);
			}
			Session.reset();
			Owner = {};
			Target = {};
			ImageIndex = -1;
			if (Popup && !DestroyWindow(std::exchange(Popup, nullptr)))
				FatalNativeCleanup();
		}

		void Arm(TNativeSession& Native, UINT Interval)
		{
			const TTimerClient Client{ TComponentRef<TComponent>(Hint), [](TComponent& Component, TNativeSession& TimerSession)
				{
					static_cast<TBalloonHint&>(Component).State_->Tick(TimerSession);
				} };
			Registration = Interval ? Native.Timers->Start(Client, Interval) : Native.Timers->Post(Client);
		}

		void Begin(TForm* Form, TControl* Control, RECT Bounds, std::wstring_view Caption, std::wstring_view Text, int Index)
		{
			if (Index < -1 || (Index >= 0 && (!Images || static_cast<std::size_t>(Index) >= Images.Get()->GetCount())))
				throw std::out_of_range("Hint image index is outside its image list.");
			if (Caption.size() > INT_MAX || Text.size() > INT_MAX || Caption.find(L'\0') != Caption.npos || Text.find(L'\0') != Text.npos)
				throw std::invalid_argument("Invalid hint text.");
			std::wstring NewTitle(Caption), NewText(Text);
			// The native title slot accepts 99 characters. Longer headings belong
			// in the multiline tool text so none of the caller's text is lost.
			if (NewTitle.size() > 99)
			{
				NewText.swap(NewTitle);
				NewTitle.clear();
				if (!Text.empty())
					NewText.append(L"\r\n").append(Text);
			}
			if (Request == UINT64_MAX)
				throw std::overflow_error("Hint request identities exhausted.");
			Cancel();
			++Request;
			if (!Form || Hint.GetMode() != TCreationMode::Runtime || Form->GetMode() != TCreationMode::Runtime ||
				(Control && Control->GetMode() != TCreationMode::Runtime))
				return;
			Owner = TComponentRef<TForm>(*Form);
			if (Control)
				Target = TComponentRef<TControl>(*Control);
			Anchor = Bounds;
			Title.swap(NewTitle);
			Description.swap(NewText);
			ImageIndex = Index;
			auto Native = ExistingSession(Hint.GetContext());
			if (!Native || Native->Stopped || !Content() || !Eligible())
			{
				Cancel();
				return;
			}
			Session = Native;
			try
			{
				if (!Native->Timers)
					Native->Timers = std::make_unique<TTimerService>(*Native);
				Native->ObserveReadiness();
				Native->ActiveHints.push_back(this);
				Arm(*Native, Delay);
			}
			catch (...)
			{
				Cancel();
				throw;
			}
		}

		RECT ScreenAnchor() const
		{
			auto* C = Target.Get();
			if (!C)
				return Anchor;
			if (const auto* Native = TControlAccess::Window(*C))
			{
				RECT R{};
				if (!GetWindowRect(Native->GetHandle(), &R))
					NativeError("Hint target bounds");
				return R;
			}
			const auto B = C->GetNativeBounds();
			if (!B)
				throw std::logic_error("Hint target lacks native bounds.");
			auto R = HintRect(*B);
			SetLastError(0);
			if (!MapWindowPoints(C->GetParent()->GetHandle(), HWND_DESKTOP, reinterpret_cast<POINT*>(&R), 2) && GetLastError())
				NativeError("Map hint target bounds");
			return R;
		}

		void Tick(TNativeSession&);
		void Present(TNativeSession&);
	};

#include "balloon_hint_popup.inc"

	namespace
	{
		void ClearControlHint(TNativeSession&) noexcept;
		void CancelHoverHint(TNativeSession&);

		bool CancelsHoverHint(UINT Msg) noexcept
		{
			return Msg == WM_KEYDOWN || Msg == WM_SYSKEYDOWN || MouseDownMessage(Msg) || MouseDoubleMessage(Msg);
		}
	}

	void CancelSessionHints(TNativeSession& Native) noexcept
	{
		ClearControlHint(Native);
		Native.Hint.clear();
		while (!Native.ActiveHints.empty())
			Native.ActiveHints.back()->Cancel();
	}

	void CheckHintReadiness(TNativeSession& Native) noexcept
	{
		for (auto I = Native.ActiveHints.size(); I > 0; --I)
			if (!Native.ActiveHints[I - 1]->Eligible())
				Native.ActiveHints[I - 1]->Cancel();
	}

	void CancelAutomaticHint(TNativeSession& Native, const TControl& Control) noexcept
	{
		if (Native.HintTarget.GetIdentity() == Control.GetIdentity())
		{
			ClearControlHint(Native);
			Native.Hint.clear();
			return;
		}
		auto Target = Native.HintInput;
		while (Target.GetIdentity())
		{
			if (Target.GetIdentity() == Control.GetIdentity())
			{
				ClearControlHint(Native);
				Native.Hint.clear();
				return;
			}
			const auto* Current = Target.Get();
			if (!Current || !Current->GetParent())
				return;
			Target = TComponentRef<TWinControl>(*Current->GetParent());
		}
	}

	void CancelTargetHints(TControl& Control) noexcept
	{
		if (auto Native = ExistingSession(Control.GetContext()))
		{
			CancelAutomaticHint(*Native, Control);
			for (auto I = Native->ActiveHints.size(); I > 0; --I)
			{
				auto* Hint = Native->ActiveHints[I - 1];
				if (Hint->Contains(Control))
					Hint->Cancel();
			}
		}
	}

	void TBalloonHintState::Tick(TNativeSession& Native)
	{
		Disarm(Native);
		try
		{
			if (!Eligible() || Popup)
				Cancel();
			else
			{
				Present(Native);
				if (Popup && HideAfter >= 0)
					Arm(Native, static_cast<UINT>(HideAfter));
			}
		}
		catch (...)
		{
			Cancel();
			throw;
		}
	}

	void TBalloonHintTestAccess::SetHiddenOwner(HWND Window) noexcept
	{
		HiddenHintOwner = Window;
	}

	HWND TBalloonHintTestAccess::Popup(const TBalloonHint& C) noexcept
	{
		return C.State_->Popup;
	}

	HWND TBalloonHintTestAccess::Receiver(const TBalloonHint& C) noexcept
	{
		auto S = C.State_->Session.lock();
		return S ? S->Timers->Window : nullptr;
	}

	UINT_PTR TBalloonHintTestAccess::Registration(const TBalloonHint& C) noexcept
	{
		return C.State_->Registration;
	}
} // namespace Detail

TBalloonHint::TBalloonHint(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_shared<Detail::TBalloonHintState>(*this))
{
}

TBalloonHint::~TBalloonHint() noexcept = default;

void TBalloonHint::PrepareDisposal() noexcept
{
	State_->Cancel();
	Detail::TImageMembershipWrite Membership;
	Membership.Bind(std::weak_ptr<Detail::TImageSubscriber>(State_), std::array{ State_->Images }, std::array<TComponentRef<TImageList>, 0>{});
	Membership.Publish();
	TComponent::PrepareDisposal();
}

void TBalloonHint::ShowHint(TControl& Target, std::wstring_view Title, std::wstring_view Description, int Index)
{
	TDispatchScope Scope(GetContext());
	CheckRelationship(Target);
	TControl* Root = &Target;
	while (Root->GetParent())
		Root = Root->GetParent();
	auto* Window = Detail::TControlAccess::Window(*Root);
	State_->Begin(Window ? Detail::TControlAccess::Form(*Window) : nullptr, &Target, {}, Title, Description, Index);
}

void TBalloonHint::ShowHint(TForm& OwnerForm, TPixelBounds Bounds, std::wstring_view Title, std::wstring_view Description, int Index)
{
	TDispatchScope Scope(GetContext());
	CheckRelationship(OwnerForm);
	State_->Begin(&OwnerForm, nullptr, Detail::HintRect(Bounds), Title, Description, Index);
}

void TBalloonHint::HideHint()
{
	CheckMutable();
	State_->Cancel();
}

std::uint32_t TBalloonHint::GetDelay() const
{
	GetContext().CheckThread();
	return State_->Delay;
}

void TBalloonHint::SetDelay(std::uint32_t Value)
{
	CheckMutable();
	State_->Delay = Value;
}

int TBalloonHint::GetHideAfter() const
{
	GetContext().CheckThread();
	return State_->HideAfter;
}

void TBalloonHint::SetHideAfter(int Value)
{
	CheckMutable();
	if (Value < -1)
		throw std::out_of_range("Invalid hint expiry.");
	State_->HideAfter = Value;
}

TBalloonHintStyle TBalloonHint::GetStyle() const
{
	GetContext().CheckThread();
	return State_->Style;
}

void TBalloonHint::SetStyle(TBalloonHintStyle Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value != TBalloonHintStyle::Standard && Value != TBalloonHintStyle::Balloon)
		throw std::invalid_argument("Invalid hint style.");
	if (Value == State_->Style)
		return;
	State_->Style = Value;
	if (State_->Popup)
		try
		{
			State_->Present(*State_->Session.lock());
		}
		catch (...)
		{
			State_->Cancel();
			throw;
		}
}

TComponentRef<TImageList> TBalloonHint::GetImages() const
{
	GetContext().CheckThread();
	return State_->Images;
}

namespace Detail
{
	void ValidateHintImages(const TBalloonHint& Hint, TComponentRef<TImageList> Source)
	{
		if (!Source.GetIdentity())
			return;
		auto* Images = Source.Get();
		if (!Images)
			throw std::invalid_argument("Hint image source expired.");
		Hint.CheckRelationship(*Images);
		if (Hint.GetMode() != Images->GetMode())
			throw std::invalid_argument("Hint image source requires matching creation modes.");
	}

	void RefreshHintImage(TBalloonHintState& Hint)
	{
		if (!Hint.Content())
			Hint.Cancel();
		else if (Hint.Popup)
		{
			try
			{
				Hint.Present(*Hint.Session.lock());
			}
			catch (...)
			{
				Hint.Cancel();
				throw;
			}
		}
	}
} // namespace Detail

void TBalloonHint::SetImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value.GetIdentity() == State_->Images.GetIdentity())
		return;
	Detail::ValidateHintImages(*this, Value);
	Detail::TImageMembershipWrite Membership;
	Membership.Bind(std::weak_ptr<Detail::TImageSubscriber>(State_), std::array{ State_->Images }, std::array{ Value });
	Membership.Publish();
	State_->Images = Value;
	State_->ImageIndex = -1;
	Detail::RefreshHintImage(*State_);
}

std::shared_ptr<Detail::TPreparedImageClient> TBalloonHint::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(State_->Images))
		return {};

	struct TImageWrite final : Detail::TPreparedImageClient
	{
		TComponentRef<TBalloonHint> Self;
		TComponentRef<TImageList> Source;
		std::uint64_t Request;
		int Before, After;

		TImageWrite(TBalloonHint& Hint, Detail::TImageSourceChange& Change)
			: Self(Hint)
			, Source(Hint.GetImages())
			, Request(Hint.State_->Request)
			, Before(Hint.State_->ImageIndex)
			, After(Change.Map(Source, Before))
		{
			if (After >= 0 && static_cast<std::size_t>(After) >= Change.Count(Source))
				After = -1;
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Hints;
		}

		bool IsCurrent() const override
		{
			return Self && Self.Get()->State_->Request == Request && Self.Get()->GetImages().Get() == Source.Get() &&
				Self.Get()->State_->ImageIndex == Before;
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			Self.Get()->State_->ImageIndex = After;
		}

		void Complete() override
		{
			if (Before >= 0 && Self && Self.Get()->State_->Request == Request && Self.Get()->GetImages().Get() == Source.Get())
				Detail::RefreshHintImage(*Self.Get()->State_);
		}
	};

	return std::make_shared<TImageWrite>(*this, Change);
}
