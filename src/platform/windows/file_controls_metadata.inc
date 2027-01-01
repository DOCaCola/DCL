TComponentRef<TTextEdit> TFileListBox::GetFileEdit() const
{
	GetContext().CheckThread();
	return FileEdit_;
}

void TFileListBox::SetFileEdit(TComponentRef<TTextEdit> Value)
{
	Detail::TFileControlAccess::Assign<TFileListBox, TTextEdit, &TFileListBox::FileEdit_>(*this, Value);
}

const TClassIdentity& TFileListBox::StaticIdentity()
{
	static const TClassIdentity Id("TFileListBox", &TListBox::StaticIdentity());
	return Id;
}

const TClassIdentity& TFileListBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TFileListBox::StaticClass()
{
	using C = TFileListBox;
	static const TClassDescriptor Type(StaticIdentity(), &TListBox::StaticClass(),
		{ Detail::TFileControlAccess::Link<C, TTextEdit, &C::FileEdit_>("FileEdit", L"Linked FileEdit control."),
			MakeProperty<C, bool, &C::GetShowGlyphs, &C::SetShowGlyphs>("ShowGlyphs", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Show file and folder icons before names.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& List = Detail::DescriptorReceiver<C>(O);
					return std::make_unique<Detail::TPreparedStoredField<bool, &Detail::TFileControlAccess::ProjectFileGlyphs>>(
						List, List.ShowGlyphs_, std::get<bool>(V.front()));
				})
				.WithCategory(TPropertyCategory::Appearance),
			Detail::TModernControlAccess::Property<C, &C::FileType_, &C::SetFileType>(
				"FileType", L"Attributes included in the file list.", ValidateFileType, {})
				.WithCategory(TPropertyCategory::Behavior)
				.WithSetMembers({ "ReadOnly", "Hidden", "System", "VolumeID", "Directory", "Archive", "Normal" }),
			Detail::TModernControlAccess::Property<C, &C::Mask_, &C::SetMask>("Mask", L"File name patterns.",
				[](const TPropertyValue& V)
				{
					(void)CheckFileMask(std::get<std::wstring>(V));
				},
				{}) },
		{ MakeEvent<C, &C::GetOnChange>("OnChange", L"After the current selection or directory changes.").WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete,
		{ { "FileEdit", TComponentRef<TComponent>{} }, { "FileType", static_cast<std::int64_t>(TFileType::Normal) }, { "ShowGlyphs", false },
			{ "Mask", std::wstring(L"*.*") } },
		{}, {}, nullptr, nullptr, nullptr, std::array<std::string_view, 4>{ "Items", "SelectionMode", "SelectedIndices", "SelectedIndex" }, {},
		std::array{ TPropertyGroupReplacement{ "ListData", std::nullopt } });
	return Type;
}

TComponentRef<TLabel> TDirectoryListBox::GetDirLabel() const
{
	GetContext().CheckThread();
	return DirLabel_;
}

void TDirectoryListBox::SetDirLabel(TComponentRef<TLabel> Value)
{
	Detail::TFileControlAccess::Assign<TDirectoryListBox, TLabel, &TDirectoryListBox::DirLabel_>(*this, Value);
}

TComponentRef<TFileListBox> TDirectoryListBox::GetFileList() const
{
	GetContext().CheckThread();
	return FileList_;
}

void TDirectoryListBox::SetFileList(TComponentRef<TFileListBox> Value)
{
	Detail::TFileControlAccess::Assign<TDirectoryListBox, TFileListBox, &TDirectoryListBox::FileList_>(*this, Value);
}

const TClassIdentity& TDirectoryListBox::StaticIdentity()
{
	static const TClassIdentity Id("TDirectoryListBox", &TListBox::StaticIdentity());
	return Id;
}

const TClassIdentity& TDirectoryListBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDirectoryListBox::StaticClass()
{
	using C = TDirectoryListBox;
	static const TClassDescriptor Type(StaticIdentity(), &TListBox::StaticClass(),
		{ Detail::TFileControlAccess::Link<C, TLabel, &C::DirLabel_>("DirLabel", L"Linked DirLabel control."),
			Detail::TFileControlAccess::Link<C, TFileListBox, &C::FileList_>("FileList", L"Linked FileList control.") },
		{ MakeEvent<C, &C::GetOnChange>("OnChange", L"After the current selection or directory changes.").WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete, { { "DirLabel", TComponentRef<TComponent>{} }, { "FileList", TComponentRef<TComponent>{} } }, {}, {}, nullptr,
		nullptr, nullptr, std::array<std::string_view, 4>{ "Items", "SelectionMode", "SelectedIndices", "SelectedIndex" }, {},
		std::array{ TPropertyGroupReplacement{ "ListData", std::nullopt } });
	return Type;
}

TComponentRef<TDirectoryListBox> TDriveComboBox::GetDirList() const
{
	GetContext().CheckThread();
	return DirList_;
}

void TDriveComboBox::SetDirList(TComponentRef<TDirectoryListBox> Value)
{
	Detail::TFileControlAccess::Assign<TDriveComboBox, TDirectoryListBox, &TDriveComboBox::DirList_>(*this, Value);
}

const TClassIdentity& TDriveComboBox::StaticIdentity()
{
	static const TClassIdentity Id("TDriveComboBox", &TComboBox::StaticIdentity());
	return Id;
}

const TClassIdentity& TDriveComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDriveComboBox::StaticClass()
{
	using C = TDriveComboBox;
	static const TClassDescriptor Type(StaticIdentity(), &TComboBox::StaticClass(),
		{ Detail::TFileControlAccess::Link<C, TDirectoryListBox, &C::DirList_>("DirList", L"Linked DirList control.") }, {},
		TClassConstruction::Concrete, { { "DirList", TComponentRef<TComponent>{} } }, {}, {}, nullptr, nullptr, nullptr,
		std::array<std::string_view, 8>{
			"Items", "Style", "SelectedIndex", "Caption", "DropDownCount", "DropDownSizing", "DropDownHeight", "MaxLength" },
		{}, std::array{ TPropertyGroupReplacement{ "ComboData", std::nullopt } });
	return Type;
}

TComponentRef<TFileListBox> TFilterComboBox::GetFileList() const
{
	GetContext().CheckThread();
	return FileList_;
}

void TFilterComboBox::SetFileList(TComponentRef<TFileListBox> Value)
{
	Detail::TFileControlAccess::Assign<TFilterComboBox, TFileListBox, &TFilterComboBox::FileList_>(*this, Value);
}

const TClassIdentity& TFilterComboBox::StaticIdentity()
{
	static const TClassIdentity Id("TFilterComboBox", &TComboBox::StaticIdentity());
	return Id;
}

const TClassIdentity& TFilterComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TFilterComboBox::StaticClass()
{
	using C = TFilterComboBox;
	static const TClassDescriptor Type(StaticIdentity(), &TComboBox::StaticClass(),
		{ Detail::TFileControlAccess::Link<C, TFileListBox, &C::FileList_>("FileList", L"Linked FileList control."),
			Detail::TModernControlAccess::Property<C, &C::Filter_, &C::SetFilter>("Filter", L"File name patterns.",
				[](const TPropertyValue& V)
				{
					(void)FileFilterPairs(std::get<std::wstring>(V));
				},
				{}) },
		{}, TClassConstruction::Concrete, { { "FileList", TComponentRef<TComponent>{} }, { "Filter", std::wstring(L"All files (*.*)|*.*") } }, {}, {},
		nullptr, nullptr, nullptr,
		std::array<std::string_view, 8>{
			"Items", "Style", "SelectedIndex", "Caption", "DropDownCount", "DropDownSizing", "DropDownHeight", "MaxLength" },
		{}, std::array{ TPropertyGroupReplacement{ "ComboData", std::nullopt } });
	return Type;
}
