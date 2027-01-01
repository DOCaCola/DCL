#pragma once
#include <dcl/windows_common_dialogs.hpp>
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <dcl/file_dialog_data.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/paint_values.hpp>
#include <dcl/windows_image_edit.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_bars.hpp>
#include <functional>
#include <exception>
#include <filesystem>
#include <vector>
#include <optional>
#include <span>
#include <array>

namespace Dcl
{
	DCL_API std::wstring SerializeStringListLines(const TStringList& Items);
	DCL_API TStringList ParseStringListLines(std::wstring_view Text);

	namespace Detail
	{
		struct TFileDialogState;
		struct TFileDialogConfiguration;
		struct TFileDialogAccess;
	}
	enum class TQuestionResult
	{
		Save,
		DontSave,
		Cancel,
		Aborted
	};

	struct TQuestionOptions
	{
		std::wstring Title = L"Save changes?", Instruction = L"Save changes before continuing?", Content;
		TQuestionResult Default = TQuestionResult::Save;
	};

	DCL_API TQuestionResult AskSaveChanges(TForm& Owner, const TQuestionOptions& Options);

	struct TListDataEditValue
	{
		TListViewStyle Style = Detail::TListDataDefaults::Style;
		bool ShowColumnHeaders = Detail::TListDataDefaults::ShowColumnHeaders;
		TListColumnCollection Columns = Detail::TListDataDefaults::Columns();
		TListItemCollection Items = Detail::TListDataDefaults::Items();
		TListGroupCollection Groups = Detail::TListDataDefaults::Groups();
		std::string SelectedKey = Detail::TListDataDefaults::EmptyKey, FocusedKey = Detail::TListDataDefaults::EmptyKey;
		std::optional<TLogicalSize> IconSpacing = Detail::TListDataDefaults::IconSpacing;
		bool operator==(const TListDataEditValue&) const = default;
	};

	struct TFileDialogFilterEditValue
	{
		TFileDialogFilterCollection Filters;
		std::size_t FilterIndex = 0;
		bool operator==(const TFileDialogFilterEditValue&) const = default;
	};

	struct TCheckedItemsEditValue
	{
		TStringList Items;
		TIndexSet CheckedIndices, GrayedIndices, DisabledIndices;
		std::optional<TIndexSet> SelectedIndices;
		bool AllowGrayed = false;
		bool operator==(const TCheckedItemsEditValue&) const = default;
	};

	struct TComboExEditValue
	{
		TComboExItems Items;
		int ItemIndex = -1;
		bool operator==(const TComboExEditValue&) const = default;
	};

	struct TGridChildEdit
	{
		std::string Id;
		std::wstring Name;
		TGridCell Cell;
		bool operator==(const TGridChildEdit&) const = default;
	};

	struct TCoolBandEdit
	{
		std::string Id, Control;
		std::wstring Text;
		int Width = 40, MinWidth = 0, MinHeight = 25, ImageIndex = -1;
		bool Break = true, FixedSize = false, Visible = true;
		TImageCollection Bitmap;
		TColorValue BackgroundColor = TParentColor{};
		bool operator==(const TCoolBandEdit&) const = default;
	};

	struct TButtonEntryEdit
	{
		std::string Id, Action;
		std::wstring Caption;
		int ImageIndex = -1;
		bool Category = false, Collapsed = false;
		bool operator==(const TButtonEntryEdit&) const = default;
	};

	using TButtonEntryEdits = Detail::TListRecords<TButtonEntryEdit>;
	using TCoolBandEdits = Detail::TListRecords<TCoolBandEdit>;
	using TGridChildEdits = Detail::TListRecords<TGridChildEdit>;

	struct TGridCellsEditValue
	{
		int Columns, Rows;
		TStringList Cells;
		TStringList Headers;
		bool operator==(const TGridCellsEditValue&) const = default;
	};

	using TPropertyDialogValue = std::variant<TStringList, TImageListEditValue, std::int64_t, TStatusBarPanelCollection, TListDataEditValue,
		TFileDialogFilterEditValue, TFontValue, TColorValue, TAccessibleText, TPenValue, TBrushValue, TCivilPropertyValue, TCheckedItemsEditValue,
		TComboExEditValue, TGridTracks, TGridChildEdits, TCoolBandEdits, TGridCellsEditValue, TDataGridColumns, THeaderSections, TValueItemProps,
		TButtonEntryEdits, TGestureDefinitions, TTrendSeries, TTrendScale, TOptionalTrendReferenceLine>;
	enum class TImageListDialogMode
	{
		Edit,
		Choose,
		EditShared
	};

	struct TImageListAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TImageListDialogOptions
	{
		std::wstring Title = L"Image List Editor";
		TPixelSize SourceSize{ 16, 16 };
		TLogicalSize DisplaySize{ 16, 16 };
		TImageColorDepth Depth = TImageColorDepth::Color32;
		TImageCollection Images;
		TImageListDialogMode Mode = TImageListDialogMode::Edit;
		bool ProfileEditable = false;
		bool CanonicalPicture = false;
		std::int64_t SelectedIndex = -1;
		std::vector<std::int64_t> ReferencedIndices = std::vector<std::int64_t>(0);
		std::function<bool()> Current;
		std::function<TImageListAcceptResult(const TPropertyDialogValue&)> Accept;
	};

	struct TImageListDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TPropertyDialogValue> Value;
	};

	namespace Detail
	{
		struct TImageListDialogAccess;
		struct TImageListDialogState;
	}

	class TImageListDialog final : public TForm
	{
	public:
		DCL_API explicit TImageListDialog(TConstructionKey);
		DCL_API TImageListDialogResult Execute(TForm&, const TImageListDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TImageListDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TImageListDialogAccess;
		friend class TPropertyGrid;
		DCL_API bool Current();
		DCL_API void Abort();
		DCL_API void ProjectViewNoThrow() noexcept;
		DCL_API void Import(const std::filesystem::path&, bool Replace);
		DCL_API void Remove();
		DCL_API void Move(int);
		DCL_API void AcceptValue(const TPropertyDialogValue&);
		DCL_API TImageListEditValue Candidate() const;
		std::shared_ptr<Detail::TImageListDialogState> State_;
	};

	struct TStringListAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TStatusBarPanelsAcceptResult
	{
		bool Accepted = true;
		std::wstring Error = L"";
	};

	struct TStatusBarPanelsDialogOptions
	{
		std::wstring Title = L"Panels Editor";
		std::optional<TStatusBarPanelCollection> Value;
		std::function<bool()> Current;
		std::function<TStatusBarPanelsAcceptResult(const TStatusBarPanelCollection&)> Accept;
		std::vector<std::pair<std::wstring, TComponentRef<TWinControl>>> Controls;
	};

	struct TStatusBarPanelsDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TStatusBarPanelCollection> Value;
	};

	namespace Detail
	{
		struct TStatusBarPanelsDialogAccess;
	}

	class TStatusBarPanelsDialog final : public TForm
	{
	public:
		DCL_API explicit TStatusBarPanelsDialog(TConstructionKey);
		DCL_API TStatusBarPanelsDialogResult Execute(TForm&, const TStatusBarPanelsDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TStatusBarPanelsDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TStatusBarPanelsDialogAccess;
		friend class TPropertyGrid;
		DCL_API bool Current();
		DCL_API void Abort();
		DCL_API void Publish(const TStatusBarPanelCollection&, std::size_t, bool Specified, bool PopulateFields = true);
		DCL_API void ProjectView();
		DCL_API void ProjectRows(const TListItemCollection&, bool);
		DCL_API void ProjectViewNoThrow() noexcept;
		bool ViewPending_ = false;
		DCL_API void Selected();
		DCL_API void Populate();
		DCL_API void Changed();
		DCL_API void UpdateActions();
		DCL_API void Add();
		DCL_API void Remove();
		DCL_API void Move(int);
		DCL_API void Accept();
		std::exception_ptr OperationError_;
		TStatusBarPanelsDialogOptions Options_;
		TStatusBarPanelCollection Draft_;
		std::optional<TStatusBarPanelCollection> Accepted_;
		std::optional<std::size_t> Selection_;
		TListView* Grid_;
		TToolBar* Toolbar_;
		TImageList* CommandImages_ = nullptr;
		TActionList* Actions_;
		std::array<TAction*, 4> Commands_{};
		TTextEdit *Text_, *Width_;
		TComboBox *Kind_, *Stretch_, *Bevel_, *Control_;
		TLabel* Status_;
		std::array<TLabel*, 6> Labels_{};
		TButton *Ok_, *Cancel_;
		std::uint64_t Generation_ = 0;
		bool Executing_ = false, Aborted_ = false, Projecting_ = false, Configured_ = false, Specified_ = false, FieldsValid_ = true;
	};

	struct TFileFiltersAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TFileFiltersDialogOptions
	{
		std::wstring Title = L"File Dialog Filters Editor";
		TFileDialogFilterEditValue Value;
		std::function<bool()> Current;
		std::function<TFileFiltersAcceptResult(const TFileDialogFilterEditValue&)> Accept;
	};

	struct TFileFiltersDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TFileDialogFilterEditValue> Value;
	};

	namespace Detail
	{
		struct TFileFiltersDialogAccess;
	}

	class TFileFiltersDialog final : public TForm
	{
	public:
		DCL_API explicit TFileFiltersDialog(TConstructionKey);
		DCL_API TFileFiltersDialogResult Execute(TForm&, const TFileFiltersDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TFileFiltersDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TFileFiltersDialogAccess;
		friend class TPropertyGrid;
		DCL_API bool Current();
		DCL_API void Abort();
		DCL_API void Publish(
			TFileDialogFilterEditValue, std::vector<std::uint64_t>, std::optional<std::uint64_t>, std::uint64_t, bool PopulateFields = true);
		DCL_API void ProjectView();
		DCL_API void ProjectViewNoThrow() noexcept;
		DCL_API void ProjectRows(const TListItemCollection&, const TStringList&, bool);
		DCL_API void Populate();
		DCL_API void Selected();
		DCL_API void Changed();
		DCL_API void Configured();
		DCL_API void UpdateActions();
		DCL_API void Command(unsigned);
		DCL_API void Accept();
		DCL_API std::optional<std::size_t> SelectionIndex() const;
		std::exception_ptr OperationError_;
		TFileFiltersDialogOptions Options_;
		TFileDialogFilterEditValue Draft_;
		std::vector<std::uint64_t> Tokens_;
		std::optional<std::uint64_t> Selection_;
		std::optional<TFileDialogFilterEditValue> Accepted_;
		std::uint64_t NextToken_ = 1, Generation_ = 0;
		TListView* Grid_;
		TToolBar* Toolbar_;
		TImageList* CommandImages_ = nullptr;
		TActionList* Actions_;
		std::array<TAction*, 4> Commands_{};
		TTextEdit *CaptionField_, *Pattern_;
		TComboBox* Configured_;
		std::array<TLabel*, 3> Labels_{};
		TLabel* Status_;
		TButton *Ok_, *Cancel_;
		bool Executing_ = false, Aborted_ = false, Projecting_ = false, ViewPending_ = false, FieldsValid_ = true;
	};

	struct TAccessibleTextAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TAccessibleTextDialogOptions
	{
		std::wstring Title = L"Accessible Text";
		std::optional<TAccessibleText> Value;
		std::function<bool()> Current;
		std::function<TAccessibleTextAcceptResult(const TAccessibleText&)> Accept;
	};

	struct TAccessibleTextDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TAccessibleText> Value;
	};

	namespace Detail
	{
		struct TAccessibleTextDialogAccess;
	}

	class TAccessibleTextDialog final : public TForm
	{
	public:
		DCL_API explicit TAccessibleTextDialog(TConstructionKey);
		DCL_API TAccessibleTextDialogResult Execute(TForm&, const TAccessibleTextDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TAccessibleTextDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TAccessibleTextDialogAccess;
		friend class TPropertyGrid;
		DCL_API void Abort();
		DCL_API bool Current();
		DCL_API void Changed();
		DCL_API void ChangedCore();
		DCL_API void Accept();
		TComboBox* Mode_;
		TTextEdit* Text_;
		TLabel *Label_, *Help_, *Status_;
		TButton *Ok_, *Cancel_;
		TAccessibleTextDialogOptions Options_;
		std::optional<TAccessibleText> Candidate_;
		bool Executing_ = false, Aborted_ = false, Populating_ = false, ViewPending_ = false;
	};

	struct TCivilAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};
	enum class TCivilEditorRole
	{
		DateTime,
		Bound,
		Date,
		EndDate,
		SameAsStart,
		Time
	};

	struct TCivilEditorLimits
	{
		TCivilEditorRole Role = TCivilEditorRole::DateTime;
		TCivilDate Min{ 1753, 1, 1 }, Max{ 9998, 12, 31 };
		bool operator==(const TCivilEditorLimits&) const = default;
	};

	struct TCivilDialogOptions
	{
		TCivilEditorLimits Limits;
		std::wstring Title = L"Date and time";
		std::optional<TCivilPropertyValue> Value;
		std::function<bool()> Current;
		std::function<TCivilAcceptResult(const TCivilPropertyValue&)> Accept;
	};

	struct TCivilDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TCivilPropertyValue> Value;
	};

	namespace Detail
	{
		struct TCivilDialogAccess;
	}

	class TCivilDialog final : public TForm
	{
	public:
		DCL_API explicit TCivilDialog(TConstructionKey);
		DCL_API TCivilDialogResult Execute(TForm&, const TCivilDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TCivilDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TCivilDialogAccess;
		friend class TPropertyGrid;
		DCL_API void Abort();
		DCL_API bool Current();
		DCL_API void Changed();
		DCL_API void ChangedCore();
		DCL_API void Accept();
		TComboBox* Mode_;
		TTextEdit *Text_, *Time_;
		TLabel *Label_, *Help_, *TimeLabel_, *Status_;
		TButton *Ok_, *Cancel_;
		TCivilDialogOptions Options_;
		std::optional<TCivilPropertyValue> Candidate_;
		bool Executing_ = false, Aborted_ = false, Populating_ = false, ViewPending_ = false;
	};

	struct TFontStyleSummary
	{
		std::optional<bool> Bold, Italic, Underline, StrikeOut;
		bool operator==(const TFontStyleSummary&) const = default;
	};

	struct TFontAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TFontEditorDialogOptions
	{
		std::wstring Title = L"Font";
		std::optional<TFontValue> Value;
		std::optional<TFontValue> InheritedFont = TFontValue{ TSystemMessageFont{} };
		TFontStyleSummary Styles;
		std::function<bool()> Current;
		std::function<TFontAcceptResult(const TFontValue&)> Accept;
	};

	struct TFontEditorDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TFontValue> Value;
	};

	namespace Detail
	{
		struct TFontEditorDialogAccess;
	}

	class TFontEditorDialog final : public TForm
	{
	public:
		DCL_API explicit TFontEditorDialog(TConstructionKey);
		DCL_API TFontEditorDialogResult Execute(TForm&, const TFontEditorDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TFontEditorDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;

	private:
		friend struct Detail::TFontEditorDialogAccess;
		friend class TPropertyGrid;
		DCL_API void Abort();
		DCL_API bool Current();
		DCL_API void Changed();
		DCL_API void ChangedCore();
		DCL_API void Accept();
		DCL_API void RefreshCatalog();
		DCL_API void FilterCatalog();
		TRadioGroup* Mode_;
		TComboBox *Family_, *Size_, *Weight_;
		TCheckBox *Bold_, *Italic_, *Underline_, *StrikeOut_;
		std::array<TLabel*, 3> Labels_{};
		TLabel *Preview_, *Realized_, *Catalog_, *Status_;
		TButton *Ok_, *Cancel_;
		TFontEditorDialogOptions Options_;
		std::optional<TFontValue> Candidate_;
		std::vector<std::wstring> Families_;
		std::uint64_t CatalogGeneration_ = 0;
		bool Executing_ = false, Aborted_ = false, Populating_ = false, ViewPending_ = false, CatalogPending_ = false, NormalizePending_ = false;
	};

	struct TColorAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TColorEditorDialogOptions
	{
		std::wstring Title = L"Color";
		std::optional<TColorValue> Value, ParentColor;
		std::optional<TSystemColor> SemanticDefault;
		std::function<bool()> Current;
		std::function<TColorAcceptResult(const TColorValue&)> Accept;
	};

	struct TColorEditorDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TColorValue> Value;
	};

	namespace Detail
	{
		struct TColorEditorDialogAccess;
	}

	class TColorEditorDialog final : public TForm
	{
	public:
		DCL_API explicit TColorEditorDialog(TConstructionKey);
		DCL_API TColorEditorDialogResult Execute(TForm&, const TColorEditorDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TColorEditorDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;

	private:
		friend struct Detail::TColorEditorDialogAccess;
		friend class TPropertyGrid;
		DCL_API void Abort();
		DCL_API bool Current();
		DCL_API void Changed();
		DCL_API void ChangedCore();
		DCL_API void PopulateRgb(TRgbColor);
		DCL_API void HexChanged();
		DCL_API void BytesChanged();
		DCL_API void ChooseRgb();
		DCL_API void Accept();
		TRadioGroup* Mode_;
		TComboBox* Role_;
		TTextEdit* Hex_;
		std::array<TTextEdit*, 3> Bytes_{};
		std::array<TLabel*, 5> Labels_{};
		TCustomControl* Preview_;
		TLabel *Requested_, *Effective_, *Hint_, *Status_;
		TButton *Choose_, *Ok_, *Cancel_;
		TColorEditorDialogOptions Options_;
		std::optional<TColorValue> Candidate_;
		bool Executing_ = false, Aborted_ = false, Populating_ = false, ViewPending_ = false;
	};

	struct TPaintStyleAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TPaintStyleDialogOptions
	{
		std::wstring Title = L"Drawing Style";
		TPropertyDialogValue Value = TPenValue{};
		TColorEditorDialogOptions Color;
		std::function<bool()> Current;
		std::function<TPaintStyleAcceptResult(const TPropertyDialogValue&)> Accept;
	};

	struct TPaintStyleDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TPropertyDialogValue> Value;
	};

	namespace Detail
	{
		struct TPaintStyleDialogAccess;
	}
	class TPaintBox;

	class TPaintStyleDialog final : public TForm
	{
	public:
		DCL_API explicit TPaintStyleDialog(TConstructionKey);
		DCL_API TPaintStyleDialogResult Execute(TForm&, const TPaintStyleDialogOptions&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TPaintStyleDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend class TPropertyGrid;
		friend struct Detail::TPaintStyleDialogAccess;
		DCL_API void Abort();
		DCL_API bool Current();
		DCL_API void Changed();
		DCL_API void EditColor();
		DCL_API void Accept();
		TComboBox *Style_, *Mode_;
		TTextEdit* Width_;
		std::array<TLabel*, 3> Labels_{};
		TLabel* Status_;
		TButton *Color_, *Ok_, *Cancel_;
		TPaintBox* Preview_;
		TPropertyDialogValue Draft_ = TPenValue{};
		std::optional<TPropertyDialogValue> Candidate_;
		TPaintStyleDialogOptions Options_;
		TComponentRef<TColorEditorDialog> ColorDialog_;
		bool Pen_ = true, Populating_ = true, Executing_ = false;
	};

	struct TStringListDialogOptions
	{
		std::wstring Title = L"String List Editor";
		std::optional<TStringList> Value;
		std::function<bool()> Current;
		std::function<TStringListAcceptResult(const TStringList&)> Accept;
	};

	struct TStringListDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TStringList> Value;
	};

	namespace Detail
	{
		struct TStringListDialogAccess;
	}

	class TStringListDialog final : public TForm
	{
	public:
		DCL_API explicit TStringListDialog(TConstructionKey Key);
		DCL_API TStringListDialogResult Execute(TForm& Owner, const TStringListDialogOptions& Options, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TStringListDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize Client) override;

	private:
		friend struct Detail::TStringListDialogAccess;
		friend class TPropertyGrid;
		DCL_API void Abort();
		DCL_API void Changed();
		DCL_API void ChangedCore();
		bool ViewPending_ = false;
		DCL_API void Accept();
		DCL_API bool Current();
		TTextEdit* Text_;
		TLabel* Status_;
		TButton *Clear_, *Ok_, *Cancel_;
		std::exception_ptr OperationError_;
		TStringListDialogOptions Options_;
		std::optional<TStringList> Candidate_;
		bool Specified_ = false, Populating_ = false, Representable_ = true, Executing_ = false, Aborted_ = false;
	};

	class TFileDialog : public TComponent
	{
	public:
		DCL_API TFileDialogFilterCollection GetFilters() const;
		DCL_API void SetFilters(const TFileDialogFilterCollection& Value);
		DCL_API std::size_t GetFilterIndex() const;
		DCL_API void SetFilterIndex(std::size_t Value);
		DCL_API std::wstring_view GetTitle() const;
		DCL_API void SetTitle(std::wstring_view Value);
		DCL_API std::wstring_view GetFileName() const;
		DCL_API void SetFileName(std::wstring_view Value);
		DCL_API std::wstring_view GetDefaultExtension() const;
		DCL_API void SetDefaultExtension(std::wstring_view Value);
		DCL_API std::filesystem::path GetInitialFolder() const;
		DCL_API void SetInitialFolder(const std::filesystem::path& Value);
		DCL_API bool GetPathMustExist() const;
		DCL_API void SetPathMustExist(bool Value);
		DCL_API bool GetAddToRecent() const;
		DCL_API void SetAddToRecent(bool Value);
		DCL_API std::optional<GUID> GetClientGuid() const;
		DCL_API void SetClientGuid(std::optional<GUID> Value);
		DCL_API std::optional<std::filesystem::path> Execute(TForm& Owner);
		// Shell order from the last successful execution. FileName remains the configured initial text.
		DCL_API const std::vector<std::filesystem::path>& GetFiles() const;
		__declspec(property(get = GetFiles)) const std::vector<std::filesystem::path>& Files;
		using TIdentityClass = TFileDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		const TClassIdentity& GetClassIdentity() const override = 0;
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring_view Title;
		__declspec(property(get = GetFileName, put = SetFileName)) std::wstring_view FileName;
		__declspec(property(get = GetDefaultExtension, put = SetDefaultExtension)) std::wstring_view DefaultExtension;
		__declspec(property(get = GetInitialFolder, put = SetInitialFolder)) std::filesystem::path InitialFolder;
		__declspec(property(get = GetPathMustExist, put = SetPathMustExist)) bool PathMustExist;
		__declspec(property(get = GetAddToRecent, put = SetAddToRecent)) bool AddToRecent;
		__declspec(property(get = GetFilterIndex, put = SetFilterIndex)) std::size_t FilterIndex;
		__declspec(property(get = GetClientGuid, put = SetClientGuid)) std::optional<GUID> ClientGuid;

	protected:
		DCL_API TFileDialog(TConstructionKey Key, bool Save);
		DCL_API ~TFileDialog() noexcept override;
		DCL_API void PrepareDisposal() noexcept final;
		DCL_API bool GetFileOption() const;
		DCL_API void SetFileOption(bool Value);

	private:
		friend struct Detail::TFileDialogAccess;
		friend class TFileOpenDialog;
		DCL_API void ApplyConfiguration(Detail::TFileDialogConfiguration);
		const bool Save_;
		bool FileOption_;
		std::shared_ptr<const Detail::TFileDialogConfiguration> Configuration_;
		std::shared_ptr<Detail::TFileDialogState> State_;
	};

	class TFileOpenDialog : public TFileDialog
	{
	public:
		DCL_API explicit TFileOpenDialog(TConstructionKey Key);
		DCL_API bool GetFileMustExist() const;
		DCL_API void SetFileMustExist(bool Value);
		DCL_API bool GetAllowMultiSelect() const;
		DCL_API void SetAllowMultiSelect(bool Value);
		DCL_API bool GetPickFolders() const;
		DCL_API void SetPickFolders(bool Value);
		using TIdentityClass = TFileOpenDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetFileMustExist, put = SetFileMustExist)) bool FileMustExist;
		__declspec(property(get = GetAllowMultiSelect, put = SetAllowMultiSelect)) bool AllowMultiSelect;
		__declspec(property(get = GetPickFolders, put = SetPickFolders)) bool PickFolders;

	protected:
		DCL_API ~TFileOpenDialog() noexcept override;
	};

	class TFileSaveDialog : public TFileDialog
	{
	public:
		DCL_API explicit TFileSaveDialog(TConstructionKey Key);
		DCL_API bool GetOverwritePrompt() const;
		DCL_API void SetOverwritePrompt(bool Value);
		using TIdentityClass = TFileSaveDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetOverwritePrompt, put = SetOverwritePrompt)) bool OverwritePrompt;

	protected:
		DCL_API ~TFileSaveDialog() noexcept override;
	};
}
