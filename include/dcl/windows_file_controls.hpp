#pragma once
#include <dcl/windows_widgets.hpp>
#include <filesystem>

namespace Dcl
{
	namespace Detail
	{
		struct TFileControlAccess;
		struct TFileListGlyphs;
		struct TModernControlAccess;
	} // namespace Detail
	class TDriveComboBox;
	class TDirectoryListBox;

	enum class TFileType : unsigned
	{
		None = 0,
		ReadOnly = 1,
		Hidden = 2,
		System = 4,
		VolumeID = 8,
		Directory = 16,
		Archive = 32,
		Normal = 64
	};

	constexpr TFileType operator|(TFileType A, TFileType B) noexcept
	{
		return static_cast<TFileType>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}

	class TFileListBox : public TListBox
	{
	public:
		DCL_API explicit TFileListBox(TConstructionKey);
		using TIdentityClass = TFileListBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetDirectory, put = SetDirectory)) std::filesystem::path Directory;
		DCL_API std::wstring GetMask() const;
		DCL_API void SetMask(const std::wstring&);
		DCL_API bool GetShowGlyphs() const;
		DCL_API void SetShowGlyphs(bool Value);
		__declspec(property(get = GetShowGlyphs, put = SetShowGlyphs)) bool ShowGlyphs;
		DCL_API TFileType GetFileType() const;
		DCL_API void SetFileType(TFileType Value);
		__declspec(property(get = GetFileType, put = SetFileType)) TFileType FileType;
		DCL_API std::filesystem::path GetFileName() const;
		DCL_API void SetFileName(const std::filesystem::path&);
		DCL_API void Update();
		DCL_API std::filesystem::path GetDirectory() const;
		DCL_API void SetDirectory(const std::filesystem::path&);
		DCL_API wchar_t GetDrive() const;
		DCL_API void SetDrive(wchar_t);
		DCL_API TComponentRef<TTextEdit> GetFileEdit() const;
		DCL_API void SetFileEdit(TComponentRef<TTextEdit>);
		__declspec(property(get = GetFileEdit, put = SetFileEdit)) TComponentRef<TTextEdit> FileEdit;
		__declspec(property(get = GetMask, put = SetMask)) std::wstring Mask;
		__declspec(property(get = GetFileName, put = SetFileName)) std::filesystem::path FileName;
		__declspec(property(get = GetDrive, put = SetDrive)) wchar_t Drive;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

	private:
		DCL_API void NativeHandleCreated() override;
		DCL_API void SelectionChanged() override;
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		std::shared_ptr<Detail::TFileListGlyphs> Glyphs_;
		friend struct Detail::TFileControlAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::wstring Mask_ = L"*.*";
		bool ShowGlyphs_ = false;
		TFileType FileType_ = TFileType::Normal;
		std::size_t DirectoryCount_ = 0;
		std::wstring_view FileNameAt(std::size_t Index) const;
		TComponentRef<TDirectoryListBox> DirectoryList_;
		void UpdateEdit();
		std::filesystem::path Directory_;
		TComponentRef<TTextEdit> FileEdit_;
		TEvent<> OnChange_;
	};

	class TDirectoryListBox : public TListBox
	{
	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

	public:
		DCL_API explicit TDirectoryListBox(TConstructionKey);
		using TIdentityClass = TDirectoryListBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetDirectory, put = SetDirectory)) std::filesystem::path Directory;
		DCL_API void OpenCurrent();
		DCL_API void Update();
		DCL_API std::filesystem::path GetDirectory() const;
		DCL_API void SetDirectory(const std::filesystem::path&);
		DCL_API wchar_t GetDrive() const;
		DCL_API void SetDrive(wchar_t);
		DCL_API TComponentRef<TLabel> GetDirLabel() const;
		DCL_API void SetDirLabel(TComponentRef<TLabel>);
		__declspec(property(get = GetDirLabel, put = SetDirLabel)) TComponentRef<TLabel> DirLabel;
		DCL_API TComponentRef<TFileListBox> GetFileList() const;
		DCL_API void SetFileList(TComponentRef<TFileListBox>);
		__declspec(property(get = GetFileList, put = SetFileList)) TComponentRef<TFileListBox> FileList;
		__declspec(property(get = GetDrive, put = SetDrive)) wchar_t Drive;

		TEvent<>& GetOnChange() noexcept
		{
			return OnChange_;
		}

	private:
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		std::shared_ptr<Detail::TFileListGlyphs> Glyphs_;
		friend struct Detail::TFileControlAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::vector<std::filesystem::path> Paths_;
		std::size_t CurrentDirectory_ = 0;
		TComponentRef<TDriveComboBox> DriveCombo_;
		std::filesystem::path Directory_;
		TComponentRef<TLabel> DirLabel_;
		TComponentRef<TFileListBox> FileList_;
		TEvent<> OnChange_;
	};

	class TDriveComboBox : public TComboBox
	{
	public:
		DCL_API explicit TDriveComboBox(TConstructionKey);
		using TIdentityClass = TDriveComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API wchar_t GetDrive() const;
		DCL_API void SetDrive(wchar_t);
		DCL_API void Update();
		DCL_API TComponentRef<TDirectoryListBox> GetDirList() const;
		DCL_API void SetDirList(TComponentRef<TDirectoryListBox>);
		__declspec(property(get = GetDirList, put = SetDirList)) TComponentRef<TDirectoryListBox> DirList;
		__declspec(property(get = GetDrive, put = SetDrive)) wchar_t Drive;

	private:
		DCL_API void NativeHandleCreated() override;
		DCL_API void SelectionChanged() override;
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		std::shared_ptr<Detail::TFileListGlyphs> Glyphs_;
		friend struct Detail::TFileControlAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::array<UINT, 26> DriveTypes_{};
		wchar_t Drive_ = 0;
		void SelectDrive(wchar_t);
		TComponentRef<TDirectoryListBox> DirList_;
	};

	class TFilterComboBox : public TComboBox
	{
	public:
		DCL_API explicit TFilterComboBox(TConstructionKey);
		using TIdentityClass = TFilterComboBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring GetFilter() const;
		DCL_API void SetFilter(const std::wstring&);
		DCL_API std::wstring GetMask() const;
		DCL_API void SetFilterIndex(std::size_t);
		DCL_API TComponentRef<TFileListBox> GetFileList() const;
		DCL_API void SetFileList(TComponentRef<TFileListBox>);
		__declspec(property(get = GetFileList, put = SetFileList)) TComponentRef<TFileListBox> FileList;
		__declspec(property(get = GetFilter, put = SetFilter)) std::wstring Filter;

	private:
		DCL_API void NativeHandleCreated() override;
		DCL_API void SelectionChanged() override;
		friend struct Detail::TFileControlAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		std::wstring Filter_ = L"All files (*.*)|*.*";
		std::vector<std::wstring> Masks_;
		TComponentRef<TFileListBox> FileList_;
	};
} // namespace Dcl
