namespace Detail
{
	inline bool CommandCaptionMeaningChanged(std::wstring_view Old, std::wstring_view Next)
	{
		return TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(Old).Mnemonic) !=
			TFormMnemonicAccess::NormalizeCaptionKey(ParseCaption(Next).Mnemonic);
	}

	struct TButtonView
	{
		TComponentRef<TAction> Action;
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageProjection> Projection;
		std::optional<TImageMembershipWrite> ImageMembership;
		std::wstring Caption = L"", Hint = L"", Shortcut = L"";
		std::uint64_t ImageRevision = 0;
		std::optional<std::uint64_t> LocalCaptionRevision;
		int Index = -1, Check = -1;
		bool Enabled = true, ActionAvailable = false, ImageAvailable = false;
	};

	struct TButtonAccess
	{
		struct TWrite;
		struct TModalResultWrite;
		struct TWordWrapWrite;
		static void ApplyWordWrap(TButtonControl&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareWordWrapWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static TButtonModalResult& ModalResult(const TButton& Button) noexcept
		{
			return Button.Widget_->ModalResult;
		}

		static TPropertyDescriptor ModalResultDescriptor();
		static void ValidateBinding(TButtonControl&, TComponentRef<TAction>);
		template<class F>
		static void LocalPublication(TButtonControl&, F&&);

		static TButtonControl* LocalTarget(TControl& Control)
		{
			auto* Window = Control.WindowControl();
			return Window && Window->Widget_ && Window->Widget_->ButtonSource ? static_cast<TButtonControl*>(Window) : nullptr;
		}

		static void CompleteLocal(TButtonControl&);
		static void ApplyLocalCaption(TButtonControl&, const std::wstring&);
		static void ApplyLocalEnabled(TButtonControl&, bool);
		static bool CurrentValues(TButtonControl&, const TButtonView&, bool Published = false);
		static void PublishBinding(TButtonControl&, TComponentRef<TAction>, TButtonView*) noexcept;
		static void ImageMembership(TButtonControl&, TComponentRef<TImageList>, TImageMembershipWrite&);
		static TComponentRef<TImageList> ActionImages(const TAction&);
		static void PublishHint(TButtonControl&, std::wstring&) noexcept;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareActionWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareHintWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static TNativeButtonRead AccessibleRead(const TButtonControl& Button)
		{
			Button.GetContext().CheckThread();
			const auto State = Button.Widget_;
			if (!Button.Handle_ || State->InstalledButton.Window != Button.Handle_ ||
				State->InstalledButton.NativeGeneration != Button.NativeGeneration_)
				throw std::out_of_range("The installed Button caption is unavailable.");
			const bool Expired = State->InstalledButton.Action.GetIdentity() && !State->InstalledButton.Action;
			return { State->InstalledButton.Caption, Expired ? std::wstring_view{} : std::wstring_view(State->InstalledButton.Shortcut),
				State->InstalledButton.Hint, !Expired && State->InstalledButton.Enabled, State->InstalledButton.Check };
		}

		static const std::wstring& CreationCaption(const TButtonControl& Button)
		{
			if (Button.Action_.GetIdentity() && !Button.Action_)
				return Button.Widget_->InstalledButton.Caption;
			return Button.EffectiveCaption();
		}

		static TButtonView Prepare(TButtonControl&, TComponentRef<TAction>);
		static void PrepareInto(TButtonControl&, TComponentRef<TAction>, TButtonView&, std::optional<TDpi> Dpi = {});
		static void Publish(TButtonControl&, TButtonView&&, TNativePublicationPurpose, TNativePresentationMode);
		static void Project(TButtonControl&, TNativePublicationPurpose, TNativePresentationMode);
		static void ProjectNoThrow(TButtonControl&, TNativePublicationPurpose, TNativePresentationMode) noexcept;
		static void PublishNoThrow(TButtonControl&, TButtonView&&, TNativePublicationPurpose, TNativePresentationMode) noexcept;
		static void PrepareRetirement(TButtonControl&, bool Meaning = true);
		static void CommitRetirement(TButtonControl&, bool Meaning = true) noexcept;

		static std::uint64_t Generation(const TButtonControl& B)
		{
			return B.Widget_->Generation;
		}

		static void Dirty(TButtonControl& B) noexcept
		{
			B.Widget_->ButtonDirty = true;
		}

		static void Retire(TButtonControl&, bool Meaning = true);
		static void Release(TButtonControl&);
		static void DialogClick(TButtonControl&);
		static void Click(TButtonControl&, std::optional<bool> RadioValue = {});

		static void Carry(TButtonControl& B, const std::shared_ptr<TButtonView>& V) noexcept
		{
			B.Widget_->PreparedButton = V;
			if (!TCheckAccess::CheckedControl(B))
				TButtonImageDelivery::Publish(B, B.Handle_, B.NativeGeneration_, B.Widget_, 0, V->Projection);
		}

		static void SwapCarry(TButtonControl& B, std::shared_ptr<TButtonView>& V) noexcept
		{
			B.Widget_->PreparedButton.swap(V);
			if (const auto& Current = B.Widget_->PreparedButton; Current && !TCheckAccess::CheckedControl(B))
				TButtonImageDelivery::Publish(B, B.Handle_, B.NativeGeneration_, B.Widget_, 0, Current->Projection);
		}

		static void AbandonCarry(TButtonControl& B, const std::shared_ptr<TButtonView>& V) noexcept
		{
			if (B.Widget_->PreparedButton == V)
				B.Widget_->PreparedButton.reset();
		}
	};

	void ValidateControlAction(TAction&, int, bool, std::span<const TComponentRef<TAction>> = {});
}
