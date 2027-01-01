namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 9> FileDialogMembers{ "Filters", "FilterIndex", "Title", "FileName", "DefaultExtension",
			"InitialFolder", "PathMustExist", "AddToRecent", "ClientGuid" };

		void ValidateFileDialogValues(std::span<const TPropertyValue> V)
		{
			ValidateFileDialogConfiguration(FileDialogConfigurationValues(V), true);
		}

		void FileDialogPatch(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied)
		{
			if (std::find(Supplied.begin(), Supplied.end(), "Filters") != Supplied.end() &&
				std::find(Supplied.begin(), Supplied.end(), "FilterIndex") == Supplied.end())
				V[1] = std::int64_t{ 0 };
		}
	}
}

const Dcl::TClassIdentity& TFileDialog::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TFileDialog", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Abstract;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TFileDialog::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TFileDialog>(C);
		};
		const std::array Properties{ MakeProperty<TFileDialog, TFileDialogFilterCollection, &TFileDialog::GetFilters, &TFileDialog::SetFilters>(
										 "Filters", nullptr, Persistent,
										 [](const TPropertyValue& V)
										 {
											 Detail::ValidateFileDialogFilters(std::get<TFileDialogFilterCollection>(V), true);
										 })
										 .WithCategory(TPropertyCategory::Behavior)
										 .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::FileFilters)),
			MakeProperty<TFileDialog, std::int64_t, &TFileDialog::GetFilterIndex, &TFileDialog::SetFilterIndex>(
				"FilterIndex", nullptr, Persistent, nullptr, L"Zero-based index into Filters. Empty filters require 0.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileDialog, std::wstring, &TFileDialog::GetTitle, &TFileDialog::SetTitle>("Title", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFileDialogText(std::get<std::wstring>(V), true);
				})
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TFileDialog, std::wstring, &TFileDialog::GetFileName, &TFileDialog::SetFileName>("FileName", nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFileDialogText(std::get<std::wstring>(V), true);
				})
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileDialog, std::wstring, &TFileDialog::GetDefaultExtension, &TFileDialog::SetDefaultExtension>("DefaultExtension", nullptr,
				Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFileDialogExtension(std::get<std::wstring>(V), true);
				})
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"InitialFolder", TValueKind::Utf16String,
				[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TFileDialog>(C).GetInitialFolder().native();
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TFileDialog>(C).SetInitialFolder(std::get<std::wstring>(V));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFileDialogFolder(std::get<std::wstring>(V), true);
				},
				nullptr, Receiver, L"Empty or an absolute folder; resolved only by Runtime Execute.")
				.WithCompiledRead("GetInitialFolder().native")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileDialog, bool, &TFileDialog::GetPathMustExist, &TFileDialog::SetPathMustExist>("PathMustExist", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileDialog, bool, &TFileDialog::GetAddToRecent, &TFileDialog::SetAddToRecent>("AddToRecent", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"ClientGuid", TValueKind::String,
				[](const TComponent& C) -> TPropertyValue
				{
					return Detail::FileDialogGuidText(Detail::DescriptorReceiver<TFileDialog>(C).GetClientGuid());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TFileDialog>(C).SetClientGuid(Detail::FileDialogGuidValue(std::get<std::string>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFileDialogGuid(std::get<std::string>(V));
				},
				nullptr, Receiver, L"Empty or lowercase xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, without braces.")
				.WithCompiledRead("Dcl::TCompiledFormReads::ClientGuid") };
		const std::array Defaults{ TPropertyAssignment{ "Filters", TFileDialogFilterCollection{} },
			TPropertyAssignment{ "FilterIndex", std::int64_t{ 0 } }, TPropertyAssignment{ "Title", std::wstring{} },
			TPropertyAssignment{ "FileName", std::wstring{} }, TPropertyAssignment{ "DefaultExtension", std::wstring{} },
			TPropertyAssignment{ "InitialFolder", std::wstring{} }, TPropertyAssignment{ "PathMustExist", true },
			TPropertyAssignment{ "AddToRecent", true }, TPropertyAssignment{ "ClientGuid", std::string{} } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"FileDialogConfiguration", Detail::FileDialogMembers, Detail::ValidateFileDialogValues,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TFileDialogAccess::Apply(Detail::DescriptorReceiver<TFileDialog>(C), V);
			},
			Receiver, Detail::FileDialogPatch, TPropertyGroupLoadPhase::Ordinary, Detail::TFileDialogAccess::PrepareWrite) };

		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
			Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()));
	}();
	return Type;
}

const Dcl::TClassIdentity& TFileOpenDialog::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TFileOpenDialog", &TFileDialog::StaticIdentity(),
		[]
		{
			auto Traits = TFileDialog::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TFileOpenDialog::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Properties{ MakeProperty<TFileOpenDialog, bool, &TFileOpenDialog::GetFileMustExist, &TFileOpenDialog::SetFileMustExist>(
										 "FileMustExist", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {},
										 Detail::TFileDialogAccess::PrepareOption)
										 .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileOpenDialog, bool, &TFileOpenDialog::GetAllowMultiSelect, &TFileOpenDialog::SetAllowMultiSelect>("AllowMultiSelect",
				nullptr, TPropertyRole::PersistentValue, nullptr, L"Allow more than one file or folder to be selected.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Dialog = Detail::DescriptorReceiver<TFileOpenDialog>(O);
					return std::make_unique<Detail::TPreparedStoredField<bool>>(Dialog, Dialog.State_->AllowMultiSelect, std::get<bool>(V.front()));
				})
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TFileOpenDialog, bool, &TFileOpenDialog::GetPickFolders, &TFileOpenDialog::SetPickFolders>("PickFolders", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"Select folders instead of files. Filters and the default extension are inactive.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Dialog = Detail::DescriptorReceiver<TFileOpenDialog>(O);
					return std::make_unique<Detail::TPreparedStoredField<bool>>(Dialog, Dialog.State_->PickFolders, std::get<bool>(V.front()));
				})
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array Defaults{ TPropertyAssignment{ "FileMustExist", true }, TPropertyAssignment{ "AllowMultiSelect", false },
			TPropertyAssignment{ "PickFolders", false } };

		return TClassDescriptor(StaticIdentity(), &TFileDialog::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
	}();
	return Type;
}

const TClassIdentity& TFileOpenDialog::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TFileSaveDialog::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TFileSaveDialog", &TFileDialog::StaticIdentity(),
		[]
		{
			auto Traits = TFileDialog::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TFileSaveDialog::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const std::array Properties{ MakeProperty<TFileSaveDialog, bool, &TFileSaveDialog::GetOverwritePrompt, &TFileSaveDialog::SetOverwritePrompt>(
			"OverwritePrompt", nullptr, TPropertyRole::PersistentValue, nullptr, L"", {}, Detail::TFileDialogAccess::PrepareOption)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array Defaults{ TPropertyAssignment{ "OverwritePrompt", true } };

		return TClassDescriptor(StaticIdentity(), &TFileDialog::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
	}();
	return Type;
}

const TClassIdentity& TFileSaveDialog::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::FileDialogConfiguration(TFileDialog& Control, const TFileDialogFilterCollection& Filters, std::int64_t FilterIndex,
	const std::wstring& Title, const std::wstring& FileName, const std::wstring& DefaultExtension, const std::wstring& InitialFolder,
	bool PathMustExist, bool AddToRecent, const std::string& ClientGuid)
{
	using namespace Detail;
	const std::array<TPropertyValue, 9> Values{ Filters, FilterIndex, Title, FileName, DefaultExtension, InitialFolder, PathMustExist, AddToRecent,
		ClientGuid };
	TFileDialogAccess::Apply(Control, Values);
}

std::string TCompiledFormReads::ClientGuid(const TFileDialog& C)
{
	return Detail::FileDialogGuidText(C.GetClientGuid());
}
