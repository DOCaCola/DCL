namespace Dcl
{
	namespace
	{
		constexpr wchar_t PictureFilter[] = L"Pictures|*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.ico;*.tif;*.tiff|All files|*.*";

		TStringList DefaultEncodings()
		{
			constexpr std::wstring_view Names[]{ L"ANSI", L"ASCII", L"Unicode", L"Big Endian Unicode", L"UTF-8", L"UTF-7" };
			return TStringList(Names);
		}

		template<class C, auto Slot, auto AfterPublish = nullptr>
		std::unique_ptr<TPreparedPropertyWrite> PrepareDialogField(
			TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			auto& Owner = Detail::DescriptorReceiver<C>(Target);
			using V = std::remove_cvref_t<decltype(Owner.*Slot)>;
			return std::make_unique<Detail::TPreparedStoredField<V, AfterPublish>>(Owner, Owner.*Slot, std::get<V>(Values.front()));
		}
	} // namespace

	TCommonDialog::TCommonDialog(TConstructionKey Key)
		: TComponent(Key)
		, OnShow_(*this)
		, OnClose_(*this)
	{
	}

	const TClassIdentity& TCommonDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TCommonDialog", &TComponent::StaticIdentity(),
			[]
			{
				auto Traits = TComponent::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Abstract;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TCommonDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TCommonDialog::StaticClass()
	{
		using C = TCommonDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {},
			{ MakeEvent<C, &C::GetOnShow>("OnShow", L"The dialog window is ready.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClose>("OnClose", L"The dialog has closed.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Abstract, {});
		return Type;
	}

	std::int64_t TOpenDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TOpenDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TOpenDialog.Options.");
		Options_ = Value;
	}

	const std::wstring& TOpenDialog::GetTitle() const
	{
		GetContext().CheckThread();
		return Title_;
	}

	void TOpenDialog::SetTitle(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		Title_ = Value;
	}

	const std::wstring& TOpenDialog::GetFileName() const
	{
		GetContext().CheckThread();
		return FileName_;
	}

	void TOpenDialog::SetFileName(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		FileName_ = Value;
	}

	const std::wstring& TOpenDialog::GetDefaultExtension() const
	{
		GetContext().CheckThread();
		return DefaultExtension_;
	}

	void TOpenDialog::SetDefaultExtension(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		DefaultExtension_ = Value;
	}

	const std::wstring& TOpenDialog::GetInitialFolder() const
	{
		GetContext().CheckThread();
		return InitialFolder_;
	}

	void TOpenDialog::SetInitialFolder(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		InitialFolder_ = Value;
	}

	const std::wstring& TOpenDialog::GetFilter() const
	{
		GetContext().CheckThread();
		return Filter_;
	}

	void TOpenDialog::SetFilter(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		Filter_ = Value;
	}

	std::int64_t TOpenDialog::GetFilterIndex() const
	{
		GetContext().CheckThread();
		return FilterIndex_;
	}

	void TOpenDialog::SetFilterIndex(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 1 || Value > INT_MAX)
			throw std::out_of_range("Invalid TOpenDialog.FilterIndex.");
		FilterIndex_ = Value;
	}

	TOpenDialog::TOpenDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ OFN_HIDEREADONLY | OFN_ENABLESIZING })
		, Title_(std::wstring{})
		, FileName_(std::wstring{})
		, DefaultExtension_(std::wstring{})
		, InitialFolder_(std::wstring{})
		, Filter_(std::wstring{})
		, FilterIndex_(std::int64_t{ 1 })
		, OnCanClose_(*this)
		, OnIncludeItem_(*this)
		, OnTypeChange_(*this)
		, OnFolderChange_(*this)
		, OnSelectionChange_(*this)
	{
	}

	const TClassIdentity& TOpenDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TOpenDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TOpenDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TOpenDialog::StaticClass()
	{
		using C = TOpenDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(std::vector<TPropertySetMember>{ { "ReadOnly", OFN_READONLY }, { "OverwritePrompt", OFN_OVERWRITEPROMPT },
						{ "HideReadOnly", OFN_HIDEREADONLY }, { "NoChangeDir", OFN_NOCHANGEDIR }, { "ShowHelp", OFN_SHOWHELP },
						{ "NoValidate", OFN_NOVALIDATE }, { "AllowMultiSelect", OFN_ALLOWMULTISELECT },
						{ "ExtensionDifferent", OFN_EXTENSIONDIFFERENT }, { "PathMustExist", OFN_PATHMUSTEXIST },
						{ "FileMustExist", OFN_FILEMUSTEXIST }, { "CreatePrompt", OFN_CREATEPROMPT }, { "ShareAware", OFN_SHAREAWARE },
						{ "NoReadOnlyReturn", OFN_NOREADONLYRETURN }, { "NoTestFileCreate", OFN_NOTESTFILECREATE },
						{ "NoDereferenceLinks", OFN_NODEREFERENCELINKS }, { "EnableSizing", OFN_ENABLESIZING },
						{ "DontAddToRecent", OFN_DONTADDTORECENT }, { "ForceShowHidden", OFN_FORCESHOWHIDDEN },
						{ "NoNetworkButton", OFN_NONETWORKBUTTON } }),
				MakeProperty<C, std::wstring, &C::GetTitle, &C::SetTitle>(
					"Title", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::Title_>)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, std::wstring, &C::GetFileName, &C::SetFileName>(
					"FileName", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::FileName_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::wstring, &C::GetDefaultExtension, &C::SetDefaultExtension>(
					"DefaultExtension", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::DefaultExtension_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::wstring, &C::GetInitialFolder, &C::SetInitialFolder>(
					"InitialFolder", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::InitialFolder_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::wstring, &C::GetFilter, &C::SetFilter>(
					"Filter", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::Filter_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetFilterIndex, &C::SetFilterIndex>("FilterIndex", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<1, INT_MAX>, L"", {}, PrepareDialogField<C, &C::FilterIndex_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnCanClose>("OnCanClose", L"Inspect the selected files and set Allow to false to keep the chooser open.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnIncludeItem>("OnIncludeItem", L"Inspect a shell item and set Include to false to hide it in the file list.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnTypeChange>("OnTypeChange", L"The user selected a different file filter.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnFolderChange>("OnFolderChange", L"The current folder changed.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnSelectionChange>("OnSelectionChange", L"The selected file changed.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "Options", std::int64_t{ OFN_HIDEREADONLY | OFN_ENABLESIZING } }, { "Title", std::wstring{} }, { "FileName", std::wstring{} },
				{ "DefaultExtension", std::wstring{} }, { "InitialFolder", std::wstring{} }, { "Filter", std::wstring{} },
				{ "FilterIndex", std::int64_t{ 1 } } });
		return Type;
	}

	TSaveDialog::TSaveDialog(TConstructionKey Key)
		: TOpenDialog(Key)
	{
	}

	const TClassIdentity& TSaveDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TSaveDialog", &TOpenDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TSaveDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TSaveDialog::StaticClass()
	{
		using C = TSaveDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TOpenDialog::StaticClass(), {}, {}, TClassConstruction::Concrete, {});
		return Type;
	}

	TOpenPictureDialog::TOpenPictureDialog(TConstructionKey Key)
		: TOpenDialog(Key)
	{
		SetFilter(PictureFilter);
	}

	const TClassIdentity& TOpenPictureDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TOpenPictureDialog", &TOpenDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TOpenPictureDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TOpenPictureDialog::StaticClass()
	{
		using C = TOpenPictureDialog;
		static const TClassDescriptor Type(
			StaticIdentity(), &TOpenDialog::StaticClass(), {}, {}, TClassConstruction::Concrete, { { "Filter", std::wstring(PictureFilter) } });
		return Type;
	}

	TSavePictureDialog::TSavePictureDialog(TConstructionKey Key)
		: TOpenPictureDialog(Key)
	{
	}

	const TClassIdentity& TSavePictureDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TSavePictureDialog", &TOpenPictureDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TSavePictureDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TSavePictureDialog::StaticClass()
	{
		using C = TSavePictureDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TOpenPictureDialog::StaticClass(), {}, {}, TClassConstruction::Concrete, {});
		return Type;
	}

	const TStringList& TOpenTextFileDialog::GetEncodings() const
	{
		GetContext().CheckThread();
		return Encodings_;
	}

	void TOpenTextFileDialog::SetEncodings(const TStringList& Value)
	{
		CheckMutable();
		Encodings_ = Value;
	}

	std::int64_t TOpenTextFileDialog::GetEncodingIndex() const
	{
		GetContext().CheckThread();
		return EncodingIndex_;
	}

	void TOpenTextFileDialog::SetEncodingIndex(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TOpenTextFileDialog.EncodingIndex.");
		EncodingIndex_ = Value;
	}

	bool TOpenTextFileDialog::GetShowEncodingList() const
	{
		GetContext().CheckThread();
		return ShowEncodingList_;
	}

	void TOpenTextFileDialog::SetShowEncodingList(bool Value)
	{
		CheckMutable();
		ShowEncodingList_ = Value;
	}

	TOpenTextFileDialog::TOpenTextFileDialog(TConstructionKey Key)
		: TOpenDialog(Key)
		, Encodings_(TStringList{ DefaultEncodings() })
		, EncodingIndex_(std::int64_t{ 0 })
		, ShowEncodingList_(bool{ true })
	{
	}

	const TClassIdentity& TOpenTextFileDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TOpenTextFileDialog", &TOpenDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TOpenTextFileDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TOpenTextFileDialog::StaticClass()
	{
		using C = TOpenTextFileDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TOpenDialog::StaticClass(),
			{ MakeProperty<C, TStringList, &C::GetEncodings, &C::SetEncodings>(
				  "Encodings", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, PrepareDialogField<C, &C::Encodings_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
				MakeProperty<C, std::int64_t, &C::GetEncodingIndex, &C::SetEncodingIndex>("EncodingIndex", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::EncodingIndex_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, bool, &C::GetShowEncodingList, &C::SetShowEncodingList>(
					"ShowEncodingList", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, PrepareDialogField<C, &C::ShowEncodingList_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{}, TClassConstruction::Concrete,
			{ { "Encodings", TStringList{ DefaultEncodings() } }, { "EncodingIndex", std::int64_t{ 0 } }, { "ShowEncodingList", bool{ true } } });
		return Type;
	}

	TSaveTextFileDialog::TSaveTextFileDialog(TConstructionKey Key)
		: TOpenTextFileDialog(Key)
	{
	}

	const TClassIdentity& TSaveTextFileDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TSaveTextFileDialog", &TOpenTextFileDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TSaveTextFileDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TSaveTextFileDialog::StaticClass()
	{
		using C = TSaveTextFileDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TOpenTextFileDialog::StaticClass(), {}, {}, TClassConstruction::Concrete, {});
		return Type;
	}

	std::int64_t TFontDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TFontDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TFontDialog.Options.");
		Options_ = Value;
	}

	const TFontValue& TFontDialog::GetFont() const
	{
		GetContext().CheckThread();
		return Font_;
	}

	void TFontDialog::SetFont(const TFontValue& Value)
	{
		CheckMutable();
		Detail::ValidateFontValue(Value);
		Font_ = Value;
	}

	const TColorValue& TFontDialog::GetFontColor() const
	{
		GetContext().CheckThread();
		return FontColor_;
	}

	void TFontDialog::SetFontColor(const TColorValue& Value)
	{
		CheckMutable();
		Detail::ValidateColorValue(Value);
		FontColor_ = Value;
	}

	std::int64_t TFontDialog::GetMinFontSize() const
	{
		GetContext().CheckThread();
		return MinFontSize_;
	}

	void TFontDialog::SetMinFontSize(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TFontDialog.MinFontSize.");
		MinFontSize_ = Value;
	}

	std::int64_t TFontDialog::GetMaxFontSize() const
	{
		GetContext().CheckThread();
		return MaxFontSize_;
	}

	void TFontDialog::SetMaxFontSize(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TFontDialog.MaxFontSize.");
		MaxFontSize_ = Value;
	}

	TFontDialog::TFontDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ CF_EFFECTS })
		, Font_(TFontValue{ TSystemMessageFont{} })
		, FontColor_(TColorValue{ TRgbColor{} })
		, MinFontSize_(std::int64_t{ 0 })
		, MaxFontSize_(std::int64_t{ 0 })
		, OnApply_(*this)
	{
	}

	const TClassIdentity& TFontDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TFontDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TFontDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TFontDialog::StaticClass()
	{
		using C = TFontDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(std::vector<TPropertySetMember>{ { "ScreenFonts", CF_SCREENFONTS }, { "ShowHelp", CF_SHOWHELP },
						{ "Effects", CF_EFFECTS }, { "AnsiOnly", CF_ANSIONLY }, { "FixedPitchOnly", CF_FIXEDPITCHONLY },
						{ "ForceFontExist", CF_FORCEFONTEXIST }, { "NoSimulations", CF_NOSIMULATIONS }, { "ScalableOnly", CF_SCALABLEONLY },
						{ "TTOnly", CF_TTONLY }, { "NoVertFonts", CF_NOVERTFONTS }, { "NoScriptSel", CF_NOSCRIPTSEL }, { "Apply", CF_APPLY },
						{ "LimitSize", CF_LIMITSIZE }, { "Wysiwyg", CF_WYSIWYG } }),
				MakeProperty<C, TFontValue, &C::GetFont, &C::SetFont>(
					"Font", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, PrepareDialogField<C, &C::Font_>)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Font)),
				MakeProperty<C, TColorValue, &C::GetFontColor, &C::SetFontColor>(
					"FontColor", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, PrepareDialogField<C, &C::FontColor_>)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, std::int64_t, &C::GetMinFontSize, &C::SetMinFontSize>("MinFontSize", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MinFontSize_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetMaxFontSize, &C::SetMaxFontSize>("MaxFontSize", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MaxFontSize_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnApply>("OnApply", L"The user applied the current font.").WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete,
			{ { "Options", std::int64_t{ CF_EFFECTS } }, { "Font", TFontValue{ TSystemMessageFont{} } }, { "FontColor", TColorValue{ TRgbColor{} } },
				{ "MinFontSize", std::int64_t{ 0 } }, { "MaxFontSize", std::int64_t{ 0 } } });
		return Type;
	}

	std::int64_t TColorDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TColorDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TColorDialog.Options.");
		Options_ = Value;
	}

	const TColorValue& TColorDialog::GetColor() const
	{
		GetContext().CheckThread();
		return Color_;
	}

	void TColorDialog::SetColor(const TColorValue& Value)
	{
		CheckMutable();
		Detail::ValidateColorValue(Value);
		Color_ = Value;
	}

	TColorDialog::TColorDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ 0 })
		, Color_(TColorValue{ TRgbColor{} })
	{
	}

	const TClassIdentity& TColorDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TColorDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TColorDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TColorDialog::StaticClass()
	{
		using C = TColorDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(std::vector<TPropertySetMember>{ { "FullOpen", CC_FULLOPEN }, { "PreventFullOpen", CC_PREVENTFULLOPEN },
						{ "ShowHelp", CC_SHOWHELP }, { "SolidColor", CC_SOLIDCOLOR }, { "AnyColor", CC_ANYCOLOR } }),
				MakeProperty<C, TColorValue, &C::GetColor, &C::SetColor>(
					"Color", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, PrepareDialogField<C, &C::Color_>)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)) },
			{}, TClassConstruction::Concrete, { { "Options", std::int64_t{ 0 } }, { "Color", TColorValue{ TRgbColor{} } } });
		return Type;
	}

	TPrinterSetupDialog::TPrinterSetupDialog(TConstructionKey Key)
		: TCommonDialog(Key)
	{
	}

	const TClassIdentity& TPrinterSetupDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TPrinterSetupDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TPrinterSetupDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TPrinterSetupDialog::StaticClass()
	{
		using C = TPrinterSetupDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(), {}, {}, TClassConstruction::Concrete, {});
		return Type;
	}

	std::int64_t TPrintDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TPrintDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TPrintDialog.Options.");
		Options_ = Value;
	}

	std::int64_t TPrintDialog::GetCopies() const
	{
		GetContext().CheckThread();
		return Copies_;
	}

	void TPrintDialog::SetCopies(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 1 || Value > 65535)
			throw std::out_of_range("Invalid TPrintDialog.Copies.");
		Copies_ = Value;
	}

	std::int64_t TPrintDialog::GetFromPage() const
	{
		GetContext().CheckThread();
		return FromPage_;
	}

	void TPrintDialog::SetFromPage(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TPrintDialog.FromPage.");
		FromPage_ = Value;
	}

	std::int64_t TPrintDialog::GetToPage() const
	{
		GetContext().CheckThread();
		return ToPage_;
	}

	void TPrintDialog::SetToPage(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TPrintDialog.ToPage.");
		ToPage_ = Value;
	}

	std::int64_t TPrintDialog::GetMinPage() const
	{
		GetContext().CheckThread();
		return MinPage_;
	}

	void TPrintDialog::SetMinPage(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TPrintDialog.MinPage.");
		MinPage_ = Value;
	}

	std::int64_t TPrintDialog::GetMaxPage() const
	{
		GetContext().CheckThread();
		return MaxPage_;
	}

	void TPrintDialog::SetMaxPage(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TPrintDialog.MaxPage.");
		MaxPage_ = Value;
	}

	TPrintDialog::TPrintDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ 0 })
		, Copies_(std::int64_t{ 1 })
		, FromPage_(std::int64_t{ 1 })
		, ToPage_(std::int64_t{ 1 })
		, MinPage_(std::int64_t{ 1 })
		, MaxPage_(std::int64_t{ 65535 })
	{
	}

	const TClassIdentity& TPrintDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TPrintDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TPrintDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TPrintDialog::StaticClass()
	{
		using C = TPrintDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(std::vector<TPropertySetMember>{ { "Selection", PD_SELECTION }, { "PageNums", PD_PAGENUMS },
						{ "NoSelection", PD_NOSELECTION }, { "NoPageNums", PD_NOPAGENUMS }, { "Collate", PD_COLLATE },
						{ "PrintToFile", PD_PRINTTOFILE }, { "DisablePrintToFile", PD_DISABLEPRINTTOFILE }, { "HidePrintToFile", PD_HIDEPRINTTOFILE },
						{ "ShowHelp", PD_SHOWHELP }, { "NoWarning", PD_NOWARNING },
						{ "UseDevModeCopiesAndCollate", PD_USEDEVMODECOPIESANDCOLLATE } }),
				MakeProperty<C, std::int64_t, &C::GetCopies, &C::SetCopies>(
					"Copies", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<1, 65535>, L"", {}, PrepareDialogField<C, &C::Copies_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetFromPage, &C::SetFromPage>("FromPage", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, 65535>, L"", {}, PrepareDialogField<C, &C::FromPage_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetToPage, &C::SetToPage>(
					"ToPage", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 65535>, L"", {}, PrepareDialogField<C, &C::ToPage_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetMinPage, &C::SetMinPage>(
					"MinPage", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 65535>, L"", {}, PrepareDialogField<C, &C::MinPage_>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetMaxPage, &C::SetMaxPage>(
					"MaxPage", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 65535>, L"", {}, PrepareDialogField<C, &C::MaxPage_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{}, TClassConstruction::Concrete,
			{ { "Options", std::int64_t{ 0 } }, { "Copies", std::int64_t{ 1 } }, { "FromPage", std::int64_t{ 1 } }, { "ToPage", std::int64_t{ 1 } },
				{ "MinPage", std::int64_t{ 1 } }, { "MaxPage", std::int64_t{ 65535 } } });
		return Type;
	}

	std::int64_t TPageSetupDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TPageSetupDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.Options.");
		Options_ = Value;
	}

	std::int64_t TPageSetupDialog::GetMarginLeft() const
	{
		GetContext().CheckThread();
		return MarginLeft_;
	}

	void TPageSetupDialog::SetMarginLeft(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.MarginLeft.");
		MarginLeft_ = Value;
	}

	std::int64_t TPageSetupDialog::GetMarginRight() const
	{
		GetContext().CheckThread();
		return MarginRight_;
	}

	void TPageSetupDialog::SetMarginRight(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.MarginRight.");
		MarginRight_ = Value;
	}

	std::int64_t TPageSetupDialog::GetMarginTop() const
	{
		GetContext().CheckThread();
		return MarginTop_;
	}

	void TPageSetupDialog::SetMarginTop(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.MarginTop.");
		MarginTop_ = Value;
	}

	std::int64_t TPageSetupDialog::GetMarginBottom() const
	{
		GetContext().CheckThread();
		return MarginBottom_;
	}

	void TPageSetupDialog::SetMarginBottom(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.MarginBottom.");
		MarginBottom_ = Value;
	}

	std::int64_t TPageSetupDialog::GetPageWidth() const
	{
		GetContext().CheckThread();
		return PageWidth_;
	}

	void TPageSetupDialog::SetPageWidth(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.PageWidth.");
		PageWidth_ = Value;
	}

	std::int64_t TPageSetupDialog::GetPageHeight() const
	{
		GetContext().CheckThread();
		return PageHeight_;
	}

	void TPageSetupDialog::SetPageHeight(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TPageSetupDialog.PageHeight.");
		PageHeight_ = Value;
	}

	TPageSetupDialog::TPageSetupDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ PSD_INHUNDREDTHSOFMILLIMETERS })
		, MarginLeft_(std::int64_t{ 2500 })
		, MarginRight_(std::int64_t{ 2500 })
		, MarginTop_(std::int64_t{ 2500 })
		, MarginBottom_(std::int64_t{ 2500 })
		, PageWidth_(std::int64_t{ 0 })
		, PageHeight_(std::int64_t{ 0 })
	{
	}

	const TClassIdentity& TPageSetupDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TPageSetupDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TPageSetupDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TPageSetupDialog::StaticClass()
	{
		using C = TPageSetupDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(std::vector<TPropertySetMember>{ { "InThousandthsOfInches", PSD_INTHOUSANDTHSOFINCHES },
						{ "InHundredthsOfMillimeters", PSD_INHUNDREDTHSOFMILLIMETERS }, { "DisableMargins", PSD_DISABLEMARGINS },
						{ "DisableOrientation", PSD_DISABLEORIENTATION }, { "DisablePaper", PSD_DISABLEPAPER },
						{ "DisablePrinter", PSD_DISABLEPRINTER }, { "ShowHelp", PSD_SHOWHELP }, { "NoWarning", PSD_NOWARNING } }),
				MakeProperty<C, std::int64_t, &C::GetMarginLeft, &C::SetMarginLeft>("MarginLeft", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MarginLeft_>)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::int64_t, &C::GetMarginRight, &C::SetMarginRight>("MarginRight", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MarginRight_>)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::int64_t, &C::GetMarginTop, &C::SetMarginTop>("MarginTop", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MarginTop_>)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::int64_t, &C::GetMarginBottom, &C::SetMarginBottom>("MarginBottom", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MarginBottom_>)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::int64_t, &C::GetPageWidth, &C::SetPageWidth>("PageWidth", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::PageWidth_>)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::int64_t, &C::GetPageHeight, &C::SetPageHeight>("PageHeight", nullptr, TPropertyRole::PersistentValue,
					ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::PageHeight_>)
					.WithCategory(TPropertyCategory::Layout) },
			{}, TClassConstruction::Concrete,
			{ { "Options", std::int64_t{ PSD_INHUNDREDTHSOFMILLIMETERS } }, { "MarginLeft", std::int64_t{ 2500 } },
				{ "MarginRight", std::int64_t{ 2500 } }, { "MarginTop", std::int64_t{ 2500 } }, { "MarginBottom", std::int64_t{ 2500 } },
				{ "PageWidth", std::int64_t{ 0 } }, { "PageHeight", std::int64_t{ 0 } } });
		return Type;
	}

	std::int64_t TFindDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TFindDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TFindDialog.Options.");
		Options_ = Value;
	}

	const std::wstring& TFindDialog::GetFindText() const
	{
		GetContext().CheckThread();
		return FindText_;
	}

	void TFindDialog::SetFindText(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		FindText_ = Value;
	}

	TFindDialog::TFindDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Options_(std::int64_t{ FR_DOWN })
		, FindText_(std::wstring{})
		, OnFind_(*this)
	{
	}

	const TClassIdentity& TFindDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TFindDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TFindDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TFindDialog::StaticClass()
	{
		using C = TFindDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TCommonDialog::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>(
				  "Options", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, UINT_MAX>, L"", {}, PrepareDialogField<C, &C::Options_>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers(
						std::vector<TPropertySetMember>{ { "Down", FR_DOWN }, { "WholeWord", FR_WHOLEWORD }, { "MatchCase", FR_MATCHCASE },
							{ "FindNext", FR_FINDNEXT }, { "Replace", FR_REPLACE }, { "ReplaceAll", FR_REPLACEALL }, { "ShowHelp", FR_SHOWHELP },
							{ "NoUpDown", FR_NOUPDOWN }, { "NoMatchCase", FR_NOMATCHCASE }, { "NoWholeWord", FR_NOWHOLEWORD },
							{ "HideUpDown", FR_HIDEUPDOWN }, { "HideMatchCase", FR_HIDEMATCHCASE }, { "HideWholeWord", FR_HIDEWHOLEWORD } }),
				MakeProperty<C, std::wstring, &C::GetFindText, &C::SetFindText>(
					"FindText", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						TControl::ValidateCaption(std::get<std::wstring>(V));
					},
					L"", {}, PrepareDialogField<C, &C::FindText_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnFind>("OnFind", L"Find the next occurrence using the current search options.")
					.WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete, { { "Options", std::int64_t{ FR_DOWN } }, { "FindText", std::wstring{} } });
		return Type;
	}

	const std::wstring& TReplaceDialog::GetReplaceText() const
	{
		GetContext().CheckThread();
		return ReplaceText_;
	}

	void TReplaceDialog::SetReplaceText(const std::wstring& Value)
	{
		CheckMutable();
		TControl::ValidateCaption(Value);
		ReplaceText_ = Value;
	}

	TReplaceDialog::TReplaceDialog(TConstructionKey Key)
		: TFindDialog(Key)
		, ReplaceText_(std::wstring{})
		, OnReplace_(*this)
	{
	}

	const TClassIdentity& TReplaceDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TReplaceDialog", &TFindDialog::StaticIdentity());
		return Id;
	}

	const TClassIdentity& TReplaceDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TReplaceDialog::StaticClass()
	{
		using C = TReplaceDialog;
		static const TClassDescriptor Type(StaticIdentity(), &TFindDialog::StaticClass(),
			{ MakeProperty<C, std::wstring, &C::GetReplaceText, &C::SetReplaceText>(
				"ReplaceText", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"", {}, PrepareDialogField<C, &C::ReplaceText_>)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnReplace>("OnReplace", L"Replace the current match or all matches according to Options.")
					.WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete, { { "ReplaceText", std::wstring{} } });
		return Type;
	}

	const std::wstring& TTaskDialog::GetCaption() const
	{
		GetContext().CheckThread();
		return Caption_;
	}

	void TTaskDialog::SetCaption(const std::wstring& Value)
	{
		CheckMutable();
		if (Caption_ == Value)
			return;
		TControl::ValidateCaption(Value);
		Caption_ = Value;
		Project(TUpdate::Caption);
	}

	const std::wstring& TTaskDialog::GetTitle() const
	{
		GetContext().CheckThread();
		return Title_;
	}

	void TTaskDialog::SetTitle(const std::wstring& Value)
	{
		CheckMutable();
		if (Title_ == Value)
			return;
		TControl::ValidateCaption(Value);
		Title_ = Value;
		Project(TUpdate::Title);
	}

	const std::wstring& TTaskDialog::GetText() const
	{
		GetContext().CheckThread();
		return Text_;
	}

	void TTaskDialog::SetText(const std::wstring& Value)
	{
		CheckMutable();
		if (Text_ == Value)
			return;
		TControl::ValidateCaption(Value);
		Text_ = Value;
		Project(TUpdate::Text);
	}

	const std::wstring& TTaskDialog::GetExpandedText() const
	{
		GetContext().CheckThread();
		return ExpandedText_;
	}

	void TTaskDialog::SetExpandedText(const std::wstring& Value)
	{
		CheckMutable();
		if (ExpandedText_ == Value)
			return;
		TControl::ValidateCaption(Value);
		ExpandedText_ = Value;
		Project(TUpdate::ExpandedText);
	}

	const std::wstring& TTaskDialog::GetFooterText() const
	{
		GetContext().CheckThread();
		return FooterText_;
	}

	void TTaskDialog::SetFooterText(const std::wstring& Value)
	{
		CheckMutable();
		if (FooterText_ == Value)
			return;
		TControl::ValidateCaption(Value);
		FooterText_ = Value;
		Project(TUpdate::FooterText);
	}

	const std::wstring& TTaskDialog::GetVerificationText() const
	{
		GetContext().CheckThread();
		return VerificationText_;
	}

	void TTaskDialog::SetVerificationText(const std::wstring& Value)
	{
		CheckMutable();
		if (VerificationText_ == Value)
			return;
		TControl::ValidateCaption(Value);
		VerificationText_ = Value;
	}

	std::int64_t TTaskDialog::GetOptions() const
	{
		GetContext().CheckThread();
		return Options_;
	}

	void TTaskDialog::SetOptions(std::int64_t Value)
	{
		CheckMutable();
		if (Options_ == Value)
			return;
		if (Value < 0 || Value > UINT_MAX)
			throw std::out_of_range("Invalid TTaskDialog.Options.");
		Options_ = Value;
		Project(TUpdate::ProgressMode);
	}

	std::int64_t TTaskDialog::GetCommonButtons() const
	{
		GetContext().CheckThread();
		return CommonButtons_;
	}

	void TTaskDialog::SetCommonButtons(std::int64_t Value)
	{
		CheckMutable();
		if (CommonButtons_ == Value)
			return;
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TTaskDialog.CommonButtons.");
		CommonButtons_ = Value;
	}

	const TStringList& TTaskDialog::GetButtons() const
	{
		GetContext().CheckThread();
		return Buttons_;
	}

	void TTaskDialog::SetButtons(const TStringList& Value)
	{
		CheckMutable();
		if (Buttons_ == Value)
			return;
		Buttons_ = Value;
	}

	const TStringList& TTaskDialog::GetRadioButtons() const
	{
		GetContext().CheckThread();
		return RadioButtons_;
	}

	void TTaskDialog::SetRadioButtons(const TStringList& Value)
	{
		CheckMutable();
		if (RadioButtons_ == Value)
			return;
		RadioButtons_ = Value;
	}

	std::int64_t TTaskDialog::GetDefaultButton() const
	{
		GetContext().CheckThread();
		return DefaultButton_;
	}

	void TTaskDialog::SetDefaultButton(std::int64_t Value)
	{
		CheckMutable();
		if (DefaultButton_ == Value)
			return;
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TTaskDialog.DefaultButton.");
		DefaultButton_ = Value;
	}

	std::int64_t TTaskDialog::GetDefaultRadioButton() const
	{
		GetContext().CheckThread();
		return DefaultRadioButton_;
	}

	void TTaskDialog::SetDefaultRadioButton(std::int64_t Value)
	{
		CheckMutable();
		if (DefaultRadioButton_ == Value)
			return;
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid TTaskDialog.DefaultRadioButton.");
		DefaultRadioButton_ = Value;
	}

	std::int64_t TTaskDialog::GetProgressMax() const
	{
		GetContext().CheckThread();
		return ProgressMax_;
	}

	void TTaskDialog::SetProgressMax(std::int64_t Value)
	{
		CheckMutable();
		if (ProgressMax_ == Value)
			return;
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TTaskDialog.ProgressMax.");
		ProgressMax_ = Value;
		Project(TUpdate::ProgressMax);
	}

	std::int64_t TTaskDialog::GetProgressPosition() const
	{
		GetContext().CheckThread();
		return ProgressPosition_;
	}

	void TTaskDialog::SetProgressPosition(std::int64_t Value)
	{
		CheckMutable();
		if (ProgressPosition_ == Value)
			return;
		if (Value < 0 || Value > 65535)
			throw std::out_of_range("Invalid TTaskDialog.ProgressPosition.");
		ProgressPosition_ = Value;
		Project(TUpdate::ProgressPosition);
	}

	TTaskDialogIcon TTaskDialog::GetMainIcon() const
	{
		GetContext().CheckThread();
		return static_cast<TTaskDialogIcon>(MainIcon_);
	}

	void TTaskDialog::SetMainIcon(TTaskDialogIcon Value)
	{
		CheckMutable();
		if (MainIcon_ == static_cast<std::int64_t>(Value))
			return;
		if (Value < TTaskDialogIcon::None || Value > TTaskDialogIcon::Shield)
			throw std::out_of_range("Invalid TTaskDialog.MainIcon.");
		MainIcon_ = static_cast<std::int64_t>(Value);
	}

	TTaskDialogIcon TTaskDialog::GetFooterIcon() const
	{
		GetContext().CheckThread();
		return static_cast<TTaskDialogIcon>(FooterIcon_);
	}

	void TTaskDialog::SetFooterIcon(TTaskDialogIcon Value)
	{
		CheckMutable();
		if (FooterIcon_ == static_cast<std::int64_t>(Value))
			return;
		if (Value < TTaskDialogIcon::None || Value > TTaskDialogIcon::Shield)
			throw std::out_of_range("Invalid TTaskDialog.FooterIcon.");
		FooterIcon_ = static_cast<std::int64_t>(Value);
		Project(TUpdate::FooterIcon);
	}

	namespace
	{
		void ValidateTaskButtonIds(const TIndexSet& Ids)
		{
			for (auto Id : Ids.GetValues())
				if (Id == 0 || Id > INT_MAX)
					throw std::out_of_range("Invalid task dialog button ID.");
		}

		TIndexSet WithButton(const TIndexSet& Ids, int Id, bool Include)
		{
			if (Id <= 0)
				throw std::out_of_range("Invalid task dialog button ID.");
			if (Ids.Contains(Id) == Include)
				return Ids;
			auto Values = Ids.GetValues();
			std::vector<std::size_t> Changed(Values.begin(), Values.end());
			if (Include)
				Changed.push_back(Id);
			else
				std::erase(Changed, static_cast<std::size_t>(Id));
			return TIndexSet(Changed);
		}
	}

	void TTaskDialog::SetButtonEnabled(int Id, bool Enabled)
	{
		SetDisabledButtons(WithButton(GetDisabledButtons(), Id, !Enabled));
	}

	void TTaskDialog::SetButtonElevationRequired(int Id, bool Required)
	{
		SetElevationRequiredButtons(WithButton(GetElevationRequiredButtons(), Id, Required));
	}

	std::int64_t TTaskDialog::GetMarqueeSpeed() const
	{
		GetContext().CheckThread();
		return MarqueeSpeed_;
	}

	void TTaskDialog::SetMarqueeSpeed(std::int64_t Value)
	{
		CheckMutable();
		if (MarqueeSpeed_ == Value)
			return;
		if (Value < 0 || Value > INT_MAX)
			throw std::out_of_range("Invalid task dialog marquee interval.");
		MarqueeSpeed_ = Value;
		Project(TUpdate::MarqueeSpeed);
	}

	TProgressBarState TTaskDialog::GetProgressState() const
	{
		GetContext().CheckThread();
		return static_cast<TProgressBarState>(ProgressState_);
	}

	void TTaskDialog::SetProgressState(TProgressBarState Value)
	{
		CheckMutable();
		if (ProgressState_ == static_cast<std::int64_t>(Value))
			return;
		if (Value < TProgressBarState::Normal || Value > TProgressBarState::Paused)
			throw std::out_of_range("Invalid task dialog progress state.");
		ProgressState_ = static_cast<std::int64_t>(Value);
		Project(TUpdate::ProgressState);
	}

	const TIndexSet& TTaskDialog::GetDisabledButtons() const
	{
		GetContext().CheckThread();
		return DisabledButtons_;
	}

	void TTaskDialog::SetDisabledButtons(const TIndexSet& Value)
	{
		CheckMutable();
		if (DisabledButtons_ == Value)
			return;
		ValidateTaskButtonIds(Value);
		DisabledButtons_ = Value;
		Project(TUpdate::Buttons);
	}

	const TIndexSet& TTaskDialog::GetElevationRequiredButtons() const
	{
		GetContext().CheckThread();
		return ElevationRequiredButtons_;
	}

	void TTaskDialog::SetElevationRequiredButtons(const TIndexSet& Value)
	{
		CheckMutable();
		if (ElevationRequiredButtons_ == Value)
			return;
		ValidateTaskButtonIds(Value);
		ElevationRequiredButtons_ = Value;
		Project(TUpdate::Buttons);
	}

	const TImageCollection& TTaskDialog::GetCustomMainIcon() const
	{
		GetContext().CheckThread();
		return CustomMainIcon_;
	}

	void TTaskDialog::SetCustomMainIcon(const TImageCollection& Value)
	{
		CheckMutable();
		if (CustomMainIcon_ == Value)
			return;
		Detail::ValidateSingleIcon(Value);
		CustomMainIcon_ = Value;
	}

	const TImageCollection& TTaskDialog::GetCustomFooterIcon() const
	{
		GetContext().CheckThread();
		return CustomFooterIcon_;
	}

	void TTaskDialog::SetCustomFooterIcon(const TImageCollection& Value)
	{
		CheckMutable();
		if (CustomFooterIcon_ == Value)
			return;
		Detail::ValidateSingleIcon(Value);
		CustomFooterIcon_ = Value;
	}

	TTaskDialog::TTaskDialog(TConstructionKey Key)
		: TCommonDialog(Key)
		, Caption_(std::wstring{})
		, Title_(std::wstring{})
		, Text_(std::wstring{})
		, ExpandedText_(std::wstring{})
		, FooterText_(std::wstring{})
		, VerificationText_(std::wstring{})
		, Options_(std::int64_t{ TDF_ALLOW_DIALOG_CANCELLATION })
		, CommonButtons_(std::int64_t{ TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON })
		, Buttons_(TStringList{})
		, RadioButtons_(TStringList{})
		, DefaultButton_(std::int64_t{ IDOK })
		, DefaultRadioButton_(std::int64_t{ 0 })
		, ProgressMax_(std::int64_t{ 100 })
		, ProgressPosition_(std::int64_t{ 0 })
		, MainIcon_(static_cast<std::int64_t>(TTaskDialogIcon::Information))
		, FooterIcon_(static_cast<std::int64_t>(TTaskDialogIcon::None))
		, OnButtonClicked_(*this)
		, OnRadioButtonClicked_(*this)
		, OnExpanded_(*this)
		, OnHyperlinkClicked_(*this)
		, OnVerificationClicked_(*this)
		, OnTimer_(*this)
	{
	}

	const TClassIdentity& TTaskDialog::StaticIdentity()
	{
		static const TClassIdentity Id("TTaskDialog", &TCommonDialog::StaticIdentity(),
			[]
			{
				auto Traits = TCommonDialog::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TTaskDialog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	namespace
	{
		template<auto Getter, auto Setter, auto Field, auto AfterPublish = nullptr>
		TPropertyDescriptor TaskIconProperty(std::string_view Name, std::wstring_view Description)
		{
			using C = TTaskDialog;
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>((Detail::DescriptorReceiver<C>(O).*Getter)());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					(Detail::DescriptorReceiver<C>(O).*Setter)(static_cast<TTaskDialogIcon>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 4>, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				Description,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Warning" },
					TPropertyChoice{ std::int64_t{ 2 }, L"Error" }, TPropertyChoice{ std::int64_t{ 3 }, L"Information" },
					TPropertyChoice{ std::int64_t{ 4 }, L"Shield" } },
				TReferenceLoadPhase::References, nullptr, PrepareDialogField<C, Field, AfterPublish>)
				.WithCategory(TPropertyCategory::Appearance);
		}
	}

	const TClassDescriptor& TTaskDialog::StaticClass()
	{
		using C = TTaskDialog;
		static const TClassDescriptor Type(
        StaticIdentity(), &TCommonDialog::StaticClass(),
        {MakeProperty<C, std::wstring, &C::GetCaption, &C::SetCaption>(
             "Caption", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::Caption_, &C::CompleteField<C::TUpdate::Caption>>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::wstring, &C::GetTitle, &C::SetTitle>(
             "Title", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::Title_, &C::CompleteField<C::TUpdate::Title>>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::wstring, &C::GetText, &C::SetText>(
             "Text", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::Text_, &C::CompleteField<C::TUpdate::Text>>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::wstring, &C::GetExpandedText, &C::SetExpandedText>(
             "ExpandedText", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::ExpandedText_, &C::CompleteField<C::TUpdate::ExpandedText>>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::wstring, &C::GetFooterText, &C::SetFooterText>(
             "FooterText", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::FooterText_, &C::CompleteField<C::TUpdate::FooterText>>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::wstring, &C::GetVerificationText, &C::SetVerificationText>(
             "VerificationText", nullptr, TPropertyRole::PersistentValue,
             [](const TPropertyValue& V) {
                 TControl::ValidateCaption(std::get<std::wstring>(V));
             },
             L"", {}, PrepareDialogField<C, &C::VerificationText_>).WithCategory(TPropertyCategory::Appearance),
         MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>("Options", nullptr, TPropertyRole::PersistentValue,
                                                                       ValidateDialogNumber<0, UINT_MAX>, L"", {},
                                                                       PrepareDialogField<C, &C::Options_, &C::CompleteField<C::TUpdate::ProgressMode>>).WithCategory(TPropertyCategory::Behavior).WithSetMembers(std::vector<TPropertySetMember>{
                 {"EnableHyperlinks", TDF_ENABLE_HYPERLINKS},
                 {"AllowDialogCancellation", TDF_ALLOW_DIALOG_CANCELLATION},
                 {"UseCommandLinks", TDF_USE_COMMAND_LINKS},
                 {"UseCommandLinksNoIcon", TDF_USE_COMMAND_LINKS_NO_ICON},
                 {"ExpandFooterArea", TDF_EXPAND_FOOTER_AREA},
                 {"ExpandedByDefault", TDF_EXPANDED_BY_DEFAULT},
                 {"VerificationFlagChecked", TDF_VERIFICATION_FLAG_CHECKED},
                 {"ShowProgressBar", TDF_SHOW_PROGRESS_BAR},
                 {"ShowMarqueeProgressBar", TDF_SHOW_MARQUEE_PROGRESS_BAR},
                 {"CallbackTimer", TDF_CALLBACK_TIMER},
                 {"PositionRelativeToWindow", TDF_POSITION_RELATIVE_TO_WINDOW},
                 {"RtlLayout", TDF_RTL_LAYOUT},
                 {"NoDefaultRadioButton", TDF_NO_DEFAULT_RADIO_BUTTON},
                 {"CanBeMinimized", TDF_CAN_BE_MINIMIZED},
                 {"SizeToContent", TDF_SIZE_TO_CONTENT}}),
         MakeProperty<C, std::int64_t, &C::GetCommonButtons, &C::SetCommonButtons>(
             "CommonButtons", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, INT_MAX>, L"", {},
             PrepareDialogField<C, &C::CommonButtons_>).WithCategory(TPropertyCategory::Behavior).WithSetMembers(std::vector<TPropertySetMember>{
                 {"OK", TDCBF_OK_BUTTON}, {"Yes", TDCBF_YES_BUTTON}, {"No", TDCBF_NO_BUTTON}, {"Cancel", TDCBF_CANCEL_BUTTON}, {"Retry", TDCBF_RETRY_BUTTON}, {"Close", TDCBF_CLOSE_BUTTON}}),
         MakeProperty<C, TStringList, &C::GetButtons, &C::SetButtons>("Buttons", nullptr, TPropertyRole::PersistentValue,
                                                                      nullptr, L"", {}, PrepareDialogField<C, &C::Buttons_>).WithCategory(TPropertyCategory::Behavior)
             .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
         MakeProperty<C, TStringList, &C::GetRadioButtons, &C::SetRadioButtons>("RadioButtons", nullptr,
                                                                                TPropertyRole::PersistentValue, nullptr, L"",
                                                                                {}, PrepareDialogField<C, &C::RadioButtons_>).WithCategory(TPropertyCategory::Behavior)
             .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
         MakeProperty<C, std::int64_t, &C::GetDefaultButton, &C::SetDefaultButton>(
             "DefaultButton", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, INT_MAX>, L"", {},
             PrepareDialogField<C, &C::DefaultButton_>).WithCategory(TPropertyCategory::Behavior),
         MakeProperty<C, std::int64_t, &C::GetDefaultRadioButton, &C::SetDefaultRadioButton>(
             "DefaultRadioButton", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, INT_MAX>, L"", {},
             PrepareDialogField<C, &C::DefaultRadioButton_>).WithCategory(TPropertyCategory::Behavior),
         MakeProperty<C, std::int64_t, &C::GetProgressMax, &C::SetProgressMax>(
             "ProgressMax", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 65535>, L"", {},
             PrepareDialogField<C, &C::ProgressMax_, &C::CompleteField<C::TUpdate::ProgressMax>>).WithCategory(TPropertyCategory::Behavior),
         MakeProperty<C, std::int64_t, &C::GetProgressPosition, &C::SetProgressPosition>(
             "ProgressPosition", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 65535>, L"", {},
             PrepareDialogField<C, &C::ProgressPosition_, &C::CompleteField<C::TUpdate::ProgressPosition>>).WithCategory(TPropertyCategory::Behavior),
		MakeProperty<C, std::int64_t, &C::GetMarqueeSpeed, &C::SetMarqueeSpeed>("MarqueeSpeed", nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, INT_MAX>, L"", {}, PrepareDialogField<C, &C::MarqueeSpeed_, &C::CompleteField<C::TUpdate::MarqueeSpeed>>).WithCategory(TPropertyCategory::Behavior),
         TPropertyDescriptor(
             "ProgressState", TValueKind::Integer,
             [](const TComponent& O) -> TPropertyValue {
                 return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetProgressState());
             },
             [](TComponent& O, const TPropertyValue& V) {
                 Detail::DescriptorReceiver<C>(O).SetProgressState(static_cast<TProgressBarState>(std::get<std::int64_t>(V)));
             },
             nullptr, TPropertyRole::PersistentValue, ValidateDialogNumber<0, 2>, nullptr,
             [](TComponent& O) { (void)Detail::DescriptorReceiver<C>(O); }, L"Progress bar state.",
             std::array{TPropertyChoice{std::int64_t{0}, L"Normal"}, TPropertyChoice{std::int64_t{1}, L"Error"}, TPropertyChoice{std::int64_t{2}, L"Paused"}},
             TReferenceLoadPhase::References, nullptr, PrepareDialogField<C, &C::ProgressState_, &C::CompleteField<C::TUpdate::ProgressState>>).WithCategory(TPropertyCategory::Behavior),
		MakeProperty<C, TIndexSet, &C::GetDisabledButtons, &C::SetDisabledButtons>("DisabledButtons", nullptr, TPropertyRole::PersistentValue, [](const TPropertyValue& V) { ValidateTaskButtonIds(std::get<TIndexSet>(V)); }, L"", {}, PrepareDialogField<C, &C::DisabledButtons_, &C::CompleteField<C::TUpdate::Buttons>>).WithCategory(TPropertyCategory::Behavior),
		MakeProperty<C, TIndexSet, &C::GetElevationRequiredButtons, &C::SetElevationRequiredButtons>("ElevationRequiredButtons", nullptr, TPropertyRole::PersistentValue, [](const TPropertyValue& V) { ValidateTaskButtonIds(std::get<TIndexSet>(V)); }, L"", {}, PrepareDialogField<C, &C::ElevationRequiredButtons_, &C::CompleteField<C::TUpdate::Buttons>>).WithCategory(TPropertyCategory::Behavior),
		MakeProperty<C, TImageCollection, &C::GetCustomMainIcon, &C::SetCustomMainIcon>("CustomMainIcon", nullptr, TPropertyRole::PersistentValue, [](const TPropertyValue& V) { Detail::ValidateSingleIcon(std::get<TImageCollection>(V)); }, L"", {}, PrepareDialogField<C, &C::CustomMainIcon_>).WithCategory(TPropertyCategory::Appearance).WithWireFormat(TPropertyWireFormat::SingleImage).WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
		MakeProperty<C, TImageCollection, &C::GetCustomFooterIcon, &C::SetCustomFooterIcon>("CustomFooterIcon", nullptr, TPropertyRole::PersistentValue, [](const TPropertyValue& V) { Detail::ValidateSingleIcon(std::get<TImageCollection>(V)); }, L"", {}, PrepareDialogField<C, &C::CustomFooterIcon_>).WithCategory(TPropertyCategory::Appearance).WithWireFormat(TPropertyWireFormat::SingleImage).WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
		TaskIconProperty<&C::GetMainIcon, &C::SetMainIcon, &C::MainIcon_>("MainIcon", L"Icon shown next to the title."),
		TaskIconProperty<&C::GetFooterIcon, &C::SetFooterIcon, &C::FooterIcon_, &C::CompleteField<C::TUpdate::FooterIcon>>(
			"FooterIcon", L"Icon shown next to the footer text.")},
        {MakeEvent<C, &C::GetOnButtonClicked>("OnButtonClicked", L"A command button was clicked. The handler can keep the dialog open.").WithCategory(TPropertyCategory::Action),
         MakeEvent<C, &C::GetOnRadioButtonClicked>("OnRadioButtonClicked", L"The user selected a radio button.").WithCategory(TPropertyCategory::Action), MakeEvent<C, &C::GetOnExpanded>("OnExpanded", L"The user expanded or collapsed the details.").WithCategory(TPropertyCategory::Behavior),
         MakeEvent<C, &C::GetOnHyperlinkClicked>("OnHyperlinkClicked", L"The user clicked the supplied link.").WithCategory(TPropertyCategory::Action),
         MakeEvent<C, &C::GetOnVerificationClicked>("OnVerificationClicked", L"The verification checkbox changed.").WithCategory(TPropertyCategory::Action), MakeEvent<C, &C::GetOnTimer>("OnTimer", L"The timer reports elapsed milliseconds. Set Reset to restart it.").WithCategory(TPropertyCategory::Action)},
        TClassConstruction::Concrete,
        {{"Caption", std::wstring{}},
         {"Title", std::wstring{}},
         {"Text", std::wstring{}},
         {"ExpandedText", std::wstring{}},
         {"FooterText", std::wstring{}},
         {"VerificationText", std::wstring{}},
         {"Options", std::int64_t{TDF_ALLOW_DIALOG_CANCELLATION}},
         {"CommonButtons", std::int64_t{TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON}},
         {"Buttons", TStringList{}},
         {"RadioButtons", TStringList{}},
         {"DefaultButton", std::int64_t{IDOK}},
         {"DefaultRadioButton", std::int64_t{0}},
         {"ProgressMax", std::int64_t{100}},
         {"ProgressPosition", std::int64_t{0}},
         {"MarqueeSpeed", std::int64_t{}},
         {"ProgressState", std::int64_t{0}},
         {"DisabledButtons", TIndexSet{}},
         {"ElevationRequiredButtons", TIndexSet{}},
         {"CustomMainIcon", TImageCollection{}},
         {"CustomFooterIcon", TImageCollection{}},
         {"MainIcon", std::int64_t{3}},
		 {"FooterIcon", std::int64_t{0}}});
		return Type;
	}
} // namespace Dcl
