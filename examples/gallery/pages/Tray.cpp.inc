class TTrayPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Tray::Fields FormFields;

	void ConfigureExample() override
	{
		using Dcl::Detail::TCommandGlyph;
		const std::array still{ TCommandGlyph::Save };
		const std::array turning{ TCommandGlyph::MoveUp, TCommandGlyph::MoveRight, TCommandGlyph::MoveDown, TCommandGlyph::MoveLeft };
		stillImages = &Dcl::Detail::CreateCommandImages(*this, "TrayImages", still);
		uploadFrames = &Dcl::Detail::CreateCommandImages(*this, "UploadFrames", turning);
		auto& icon = Demo<TTrayIcon>("Icon");
		icon.GetOnClick().BindRuntime(*this,
			[this](TComponent& s)
			{
				Log(s, L"OnClick", L"Notification icon clicked");
			});
		icon.GetOnBalloonClick().BindRuntime(*this,
			[this](TComponent& s)
			{
				Log(s, L"OnBalloonClick", L"Balloon clicked");
			});
		Show(false);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TTrayIcon>("Icon").BalloonFlags = enabled ? TBalloonFlags::Warning : TBalloonFlags::Info;
		Log(sender, L"OnClick", enabled ? L"Use warning balloon on" : L"Use warning balloon off");
	}

	void Handle_ShowIconClick(TComponent& s)
	{
		Show(!Demo<TTrayIcon>("Icon").Visible);
		Log(s, L"OnClick", Demo<TLabel>("State").GetCaption());
	}

	void Handle_SendBalloonClick(TComponent& s)
	{
		auto& icon = Demo<TTrayIcon>("Icon");
		icon.BalloonTitle = Demo<TTextEdit>("BalloonTitle").GetEditText();
		icon.BalloonHint = Demo<TTextEdit>("BalloonText").GetEditText();
		icon.ShowBalloonHint();
		Log(s, L"OnClick", L"Balloon requested");
	}

	// Animate cycles the icon through the frames of its image list. OnAnimate runs before each step, here once per uploaded proof,
	// and the handler stops the animation when the last proof is done.
	void Handle_UploadProofsClick(TComponent& s)
	{
		auto& icon = Demo<TTrayIcon>("Icon");
		uploaded = 0;
		icon.Icons = TComponentRef<TImageList>(*uploadFrames);
		icon.IconIndex = 0;
		icon.AnimateInterval = 120;
		icon.Animate = true;
		Demo<TButton>("Upload").Enabled = false;
		Log(s, L"OnClick", std::format(L"Uploading {} proofs", ProofCount));
	}

	void Handle_IconAnimate(TComponent& sender)
	{
		++uploaded;
		Demo<TLabel>("State").Caption = std::format(L"Uploading proofs: {} of {}", uploaded, ProofCount);
		if (uploaded < ProofCount)
			return;
		Show(true);
		Log(sender, L"OnAnimate", std::format(L"{} proofs uploaded", ProofCount));
	}

	void LeavePage() override
	{
		Show(false);
	}

protected:
	static constexpr int ProofCount = 12;

private:
	TImageList* stillImages = nullptr;
	TImageList* uploadFrames = nullptr;
	int uploaded = 0;

	// Showing or hiding the icon also ends an upload and returns to the still icon.
	void Show(bool visible)
	{
		auto& icon = Demo<TTrayIcon>("Icon");
		icon.Animate = false;
		icon.Icons = TComponentRef<TImageList>(*stillImages);
		icon.IconIndex = 0;
		icon.Visible = visible;
		const TColorValue color = visible ? TColorValue(TRgbColor{ 0x2A, 0x9D, 0x8F }) : TColorValue(TSystemColor::GrayText);
		auto& mark = Demo<TShape>("StateMark");
		mark.SetBrush(TBrushValue{ color });
		mark.SetPen(TPenValue{ color });
		Demo<TLabel>("State").Caption = visible ? L"Tray icon shown in the notification area" : L"Tray icon hidden";
		Demo<TButton>("Toggle").Caption = visible ? L"Hide tray icon" : L"Show tray icon";
		Demo<TButton>("Notify").Enabled = visible;
		Demo<TButton>("Upload").Enabled = visible;
	}
};
