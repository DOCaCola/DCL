#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_dialogs.hpp>
#include <shobjidl.h>

namespace Dcl::Detail
{
	struct TFileDialogConfiguration
	{
		TFileDialogFilterCollection Filters;
		std::size_t FilterIndex = 0;
		std::wstring Title, FileName, DefaultExtension;
		std::filesystem::path InitialFolder;
		bool PathMustExist = true, AddToRecent = true;
		std::optional<GUID> ClientGuid;
	};

	struct TFileDialogMode
	{
		bool Save, FileOption;
		bool AllowMultiSelect = false, PickFolders = false;
	};

	struct TFileDialogAccess
	{
		DCL_API static TFileDialogMode Mode(const TFileDialog&);
		DCL_API static std::optional<std::filesystem::path> Complete(
			TComponentRef<TFileDialog>, TComponentRef<TForm>, HWND, IFileDialog&, HRESULT, bool Multiple);
		DCL_API static void Apply(TFileDialog&, std::span<const TPropertyValue>);
		struct TConfigurationWrite;
		struct TOptionWrite;
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareWrite(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> PrepareOption(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::shared_ptr<const TFileDialogConfiguration> PrepareConfiguration(TFileDialogConfiguration);
		static void PublishConfiguration(TFileDialog&, std::shared_ptr<const TFileDialogConfiguration>&) noexcept;
	};

	DCL_API std::string FileDialogGuidText(std::optional<GUID>);
	DCL_API std::optional<GUID> FileDialogGuidValue(std::string_view);
	DCL_API void ValidateFileDialogConfiguration(const TFileDialogConfiguration&, bool Document);
	DCL_API void ValidateFileDialogFolder(const std::filesystem::path&, bool Document);
	DCL_API TFileDialogConfiguration FileDialogConfigurationValues(std::span<const TPropertyValue>);
	DCL_API std::vector<COMDLG_FILTERSPEC> FileDialogNativeFilters(const TFileDialogConfiguration&);
	DCL_API void ConfigureNativeFileDialog(IFileDialog&, const TFileDialogConfiguration&, TFileDialogMode, std::span<const COMDLG_FILTERSPEC>);
}
