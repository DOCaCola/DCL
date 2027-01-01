#pragma once
#include <dcl/windows.hpp>
#include <dcl/windows_ranges.hpp>
#include <commdlg.h>
#include <commctrl.h>
#include <array>

struct IShellItem;

namespace Dcl
{
	namespace Detail
	{
		struct TDialogAccess;
		struct TTaskSession;
		struct TFindWindow;
	}

	class TCommonDialog : public TComponent
	{
	protected:
		DCL_API explicit TCommonDialog(TConstructionKey);
		virtual bool RunDialog(Detail::TDialogAccess&) = 0;

		virtual bool IsModeless() const noexcept
		{
			return false;
		}

		DCL_API void PrepareDisposal() noexcept override;

	public:
		using TIdentityClass = TCommonDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool Execute(TForm& Owner);

		HWND GetHandle() const noexcept
		{
			return Window_;
		}

		__declspec(property(get = GetHandle)) HWND Handle;

		TEvent<>& GetOnShow() noexcept
		{
			return OnShow_;
		}

		TEvent<>& GetOnClose() noexcept
		{
			return OnClose_;
		}

	private:
		friend struct Detail::TDialogAccess;
		friend struct Detail::TTaskSession;
		TEvent<> OnShow_;
		TEvent<> OnClose_;
		HWND Window_ = nullptr;
		bool Executing_ = false;
	};

	template<>
	struct TEventCppType<IShellItem>
	{
		static constexpr std::string_view Name = "IShellItem", Header = "shobjidl.h";
	};

	class TOpenDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TOpenDialog(TConstructionKey);
		using TIdentityClass = TOpenDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		const TStringList& GetFiles() const noexcept
		{
			return Files_;
		}

		__declspec(property(get = GetFiles)) TStringList Files;
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API const std::wstring& GetTitle() const;
		DCL_API void SetTitle(const std::wstring& Value);
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring Title;
		DCL_API const std::wstring& GetFileName() const;
		DCL_API void SetFileName(const std::wstring& Value);
		__declspec(property(get = GetFileName, put = SetFileName)) std::wstring FileName;
		DCL_API const std::wstring& GetDefaultExtension() const;
		DCL_API void SetDefaultExtension(const std::wstring& Value);
		__declspec(property(get = GetDefaultExtension, put = SetDefaultExtension)) std::wstring DefaultExtension;
		DCL_API const std::wstring& GetInitialFolder() const;
		DCL_API void SetInitialFolder(const std::wstring& Value);
		__declspec(property(get = GetInitialFolder, put = SetInitialFolder)) std::wstring InitialFolder;
		DCL_API const std::wstring& GetFilter() const;
		DCL_API void SetFilter(const std::wstring& Value);
		__declspec(property(get = GetFilter, put = SetFilter)) std::wstring Filter;
		DCL_API std::int64_t GetFilterIndex() const;
		DCL_API void SetFilterIndex(std::int64_t Value);
		__declspec(property(get = GetFilterIndex, put = SetFilterIndex)) std::int64_t FilterIndex;

		TEvent<bool&>& GetOnCanClose() noexcept
		{
			return OnCanClose_;
		}

		// The shell item is borrowed for this call. Include starts true for each item.
		TEvent<IShellItem&, bool&>& GetOnIncludeItem() noexcept
		{
			return OnIncludeItem_;
		}

		TEvent<>& GetOnTypeChange() noexcept
		{
			return OnTypeChange_;
		}

		TEvent<>& GetOnFolderChange() noexcept
		{
			return OnFolderChange_;
		}

		TEvent<>& GetOnSelectionChange() noexcept
		{
			return OnSelectionChange_;
		}

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		std::wstring Title_;
		std::wstring FileName_;
		std::wstring DefaultExtension_;
		std::wstring InitialFolder_;
		std::wstring Filter_;
		std::int64_t FilterIndex_;
		TEvent<bool&> OnCanClose_;
		TEvent<IShellItem&, bool&> OnIncludeItem_;
		TEvent<> OnTypeChange_;
		TEvent<> OnFolderChange_;
		TEvent<> OnSelectionChange_;
		TStringList Files_;
	};

	class TSaveDialog : public TOpenDialog
	{
	public:
		DCL_API explicit TSaveDialog(TConstructionKey);
		using TIdentityClass = TSaveDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
	};

	class TOpenPictureDialog : public TOpenDialog
	{
	public:
		DCL_API explicit TOpenPictureDialog(TConstructionKey);
		using TIdentityClass = TOpenPictureDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
	};

	class TSavePictureDialog : public TOpenPictureDialog
	{
	public:
		DCL_API explicit TSavePictureDialog(TConstructionKey);
		using TIdentityClass = TSavePictureDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
	};

	class TOpenTextFileDialog : public TOpenDialog
	{
	public:
		DCL_API explicit TOpenTextFileDialog(TConstructionKey);
		using TIdentityClass = TOpenTextFileDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API const TStringList& GetEncodings() const;
		DCL_API void SetEncodings(const TStringList& Value);
		__declspec(property(get = GetEncodings, put = SetEncodings)) TStringList Encodings;
		DCL_API std::int64_t GetEncodingIndex() const;
		DCL_API void SetEncodingIndex(std::int64_t Value);
		__declspec(property(get = GetEncodingIndex, put = SetEncodingIndex)) std::int64_t EncodingIndex;
		DCL_API bool GetShowEncodingList() const;
		DCL_API void SetShowEncodingList(bool Value);
		__declspec(property(get = GetShowEncodingList, put = SetShowEncodingList)) bool ShowEncodingList;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		TStringList Encodings_;
		std::int64_t EncodingIndex_;
		bool ShowEncodingList_;
	};

	class TSaveTextFileDialog : public TOpenTextFileDialog
	{
	public:
		DCL_API explicit TSaveTextFileDialog(TConstructionKey);
		using TIdentityClass = TSaveTextFileDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
	};

	class TFontDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TFontDialog(TConstructionKey);
		using TIdentityClass = TFontDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API const TFontValue& GetFont() const;
		DCL_API void SetFont(const TFontValue& Value);
		__declspec(property(get = GetFont, put = SetFont)) TFontValue Font;
		DCL_API const TColorValue& GetFontColor() const;
		DCL_API void SetFontColor(const TColorValue& Value);
		__declspec(property(get = GetFontColor, put = SetFontColor)) TColorValue FontColor;
		DCL_API std::int64_t GetMinFontSize() const;
		DCL_API void SetMinFontSize(std::int64_t Value);
		__declspec(property(get = GetMinFontSize, put = SetMinFontSize)) std::int64_t MinFontSize;
		DCL_API std::int64_t GetMaxFontSize() const;
		DCL_API void SetMaxFontSize(std::int64_t Value);
		__declspec(property(get = GetMaxFontSize, put = SetMaxFontSize)) std::int64_t MaxFontSize;

		TEvent<>& GetOnApply() noexcept
		{
			return OnApply_;
		}

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		TFontValue Font_;
		TColorValue FontColor_;
		std::int64_t MinFontSize_;
		std::int64_t MaxFontSize_;
		TEvent<> OnApply_;
	};

	class TColorDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TColorDialog(TConstructionKey);
		using TIdentityClass = TColorDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		std::array<COLORREF, 16> CustomColors{};
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API const TColorValue& GetColor() const;
		DCL_API void SetColor(const TColorValue& Value);
		__declspec(property(get = GetColor, put = SetColor)) TColorValue Color;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		TColorValue Color_;
	};

	class TPrinterSetupDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TPrinterSetupDialog(TConstructionKey);
		using TIdentityClass = TPrinterSetupDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
	};

	class TPrintDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TPrintDialog(TConstructionKey);
		using TIdentityClass = TPrintDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API std::int64_t GetCopies() const;
		DCL_API void SetCopies(std::int64_t Value);
		__declspec(property(get = GetCopies, put = SetCopies)) std::int64_t Copies;
		DCL_API std::int64_t GetFromPage() const;
		DCL_API void SetFromPage(std::int64_t Value);
		__declspec(property(get = GetFromPage, put = SetFromPage)) std::int64_t FromPage;
		DCL_API std::int64_t GetToPage() const;
		DCL_API void SetToPage(std::int64_t Value);
		__declspec(property(get = GetToPage, put = SetToPage)) std::int64_t ToPage;
		DCL_API std::int64_t GetMinPage() const;
		DCL_API void SetMinPage(std::int64_t Value);
		__declspec(property(get = GetMinPage, put = SetMinPage)) std::int64_t MinPage;
		DCL_API std::int64_t GetMaxPage() const;
		DCL_API void SetMaxPage(std::int64_t Value);
		__declspec(property(get = GetMaxPage, put = SetMaxPage)) std::int64_t MaxPage;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		std::int64_t Copies_;
		std::int64_t FromPage_;
		std::int64_t ToPage_;
		std::int64_t MinPage_;
		std::int64_t MaxPage_;
	};

	class TPageSetupDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TPageSetupDialog(TConstructionKey);
		using TIdentityClass = TPageSetupDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API std::int64_t GetMarginLeft() const;
		DCL_API void SetMarginLeft(std::int64_t Value);
		__declspec(property(get = GetMarginLeft, put = SetMarginLeft)) std::int64_t MarginLeft;
		DCL_API std::int64_t GetMarginRight() const;
		DCL_API void SetMarginRight(std::int64_t Value);
		__declspec(property(get = GetMarginRight, put = SetMarginRight)) std::int64_t MarginRight;
		DCL_API std::int64_t GetMarginTop() const;
		DCL_API void SetMarginTop(std::int64_t Value);
		__declspec(property(get = GetMarginTop, put = SetMarginTop)) std::int64_t MarginTop;
		DCL_API std::int64_t GetMarginBottom() const;
		DCL_API void SetMarginBottom(std::int64_t Value);
		__declspec(property(get = GetMarginBottom, put = SetMarginBottom)) std::int64_t MarginBottom;
		DCL_API std::int64_t GetPageWidth() const;
		DCL_API void SetPageWidth(std::int64_t Value);
		__declspec(property(get = GetPageWidth, put = SetPageWidth)) std::int64_t PageWidth;
		DCL_API std::int64_t GetPageHeight() const;
		DCL_API void SetPageHeight(std::int64_t Value);
		__declspec(property(get = GetPageHeight, put = SetPageHeight)) std::int64_t PageHeight;

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		std::int64_t MarginLeft_;
		std::int64_t MarginRight_;
		std::int64_t MarginTop_;
		std::int64_t MarginBottom_;
		std::int64_t PageWidth_;
		std::int64_t PageHeight_;
	};

	class TFindDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TFindDialog(TConstructionKey);
		using TIdentityClass = TFindDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API ~TFindDialog() noexcept override;
		DCL_API void CloseDialog();
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API const std::wstring& GetFindText() const;
		DCL_API void SetFindText(const std::wstring& Value);
		__declspec(property(get = GetFindText, put = SetFindText)) std::wstring FindText;

		TEvent<>& GetOnFind() noexcept
		{
			return OnFind_;
		}

	protected:
		DCL_API virtual void NotifyFind(const FINDREPLACEW& Native);

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;

		bool IsModeless() const noexcept final
		{
			return true;
		}

		friend struct Detail::TDialogAccess;
		std::int64_t Options_;
		std::wstring FindText_;
		TEvent<> OnFind_;
		friend struct Detail::TFindWindow;
		std::shared_ptr<Detail::TFindWindow> Find_;
		void PrepareDisposal() noexcept override;
	};

	class TReplaceDialog : public TFindDialog
	{
	public:
		DCL_API explicit TReplaceDialog(TConstructionKey);
		using TIdentityClass = TReplaceDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API const std::wstring& GetReplaceText() const;
		DCL_API void SetReplaceText(const std::wstring& Value);
		__declspec(property(get = GetReplaceText, put = SetReplaceText)) std::wstring ReplaceText;

		TEvent<>& GetOnReplace() noexcept
		{
			return OnReplace_;
		}

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		DCL_API void NotifyFind(const FINDREPLACEW& Native) override;
		friend struct Detail::TDialogAccess;
		std::wstring ReplaceText_;
		TEvent<> OnReplace_;
	};

	enum class TTaskDialogIcon
	{
		None,
		Warning,
		Error,
		Information,
		Shield
	};

	class TTaskDialog : public TCommonDialog
	{
	public:
		DCL_API explicit TTaskDialog(TConstructionKey);
		using TIdentityClass = TTaskDialog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		int GetModalResult() const noexcept
		{
			return Result_;
		}

		int GetRadioButton() const noexcept
		{
			return Radio_;
		}

		bool GetVerified() const noexcept
		{
			return Verified_;
		}

		__declspec(property(get = GetModalResult)) int ModalResult;
		__declspec(property(get = GetRadioButton)) int RadioButton;
		__declspec(property(get = GetVerified)) bool Verified;
		DCL_API const std::wstring& GetCaption() const;
		DCL_API void SetCaption(const std::wstring& Value);
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring Caption;
		DCL_API const std::wstring& GetTitle() const;
		DCL_API void SetTitle(const std::wstring& Value);
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring Title;
		DCL_API const std::wstring& GetText() const;
		DCL_API void SetText(const std::wstring& Value);
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;
		DCL_API const std::wstring& GetExpandedText() const;
		DCL_API void SetExpandedText(const std::wstring& Value);
		__declspec(property(get = GetExpandedText, put = SetExpandedText)) std::wstring ExpandedText;
		DCL_API const std::wstring& GetFooterText() const;
		DCL_API void SetFooterText(const std::wstring& Value);
		__declspec(property(get = GetFooterText, put = SetFooterText)) std::wstring FooterText;
		DCL_API const std::wstring& GetVerificationText() const;
		DCL_API void SetVerificationText(const std::wstring& Value);
		__declspec(property(get = GetVerificationText, put = SetVerificationText)) std::wstring VerificationText;
		DCL_API std::int64_t GetOptions() const;
		DCL_API void SetOptions(std::int64_t Value);
		__declspec(property(get = GetOptions, put = SetOptions)) std::int64_t Options;
		DCL_API std::int64_t GetCommonButtons() const;
		DCL_API void SetCommonButtons(std::int64_t Value);
		__declspec(property(get = GetCommonButtons, put = SetCommonButtons)) std::int64_t CommonButtons;
		DCL_API const TStringList& GetButtons() const;
		DCL_API void SetButtons(const TStringList& Value);
		__declspec(property(get = GetButtons, put = SetButtons)) TStringList Buttons;
		DCL_API const TStringList& GetRadioButtons() const;
		DCL_API void SetRadioButtons(const TStringList& Value);
		__declspec(property(get = GetRadioButtons, put = SetRadioButtons)) TStringList RadioButtons;
		DCL_API std::int64_t GetDefaultButton() const;
		DCL_API void SetDefaultButton(std::int64_t Value);
		__declspec(property(get = GetDefaultButton, put = SetDefaultButton)) std::int64_t DefaultButton;
		DCL_API std::int64_t GetDefaultRadioButton() const;
		DCL_API void SetDefaultRadioButton(std::int64_t Value);
		__declspec(property(get = GetDefaultRadioButton, put = SetDefaultRadioButton)) std::int64_t DefaultRadioButton;
		DCL_API std::int64_t GetProgressMax() const;
		DCL_API void SetProgressMax(std::int64_t Value);
		__declspec(property(get = GetProgressMax, put = SetProgressMax)) std::int64_t ProgressMax;
		DCL_API std::int64_t GetProgressPosition() const;
		DCL_API void SetProgressPosition(std::int64_t Value);
		__declspec(property(get = GetProgressPosition, put = SetProgressPosition)) std::int64_t ProgressPosition;
		DCL_API TTaskDialogIcon GetMainIcon() const;
		DCL_API void SetMainIcon(TTaskDialogIcon Value);
		__declspec(property(get = GetMainIcon, put = SetMainIcon)) TTaskDialogIcon MainIcon;
		DCL_API TTaskDialogIcon GetFooterIcon() const;
		DCL_API void SetFooterIcon(TTaskDialogIcon Value);
		__declspec(property(get = GetFooterIcon, put = SetFooterIcon)) TTaskDialogIcon FooterIcon;

		DCL_API TProgressBarState GetProgressState() const;
		DCL_API void SetProgressState(TProgressBarState Value);
		__declspec(property(get = GetProgressState, put = SetProgressState)) TProgressBarState ProgressState;
		DCL_API std::int64_t GetMarqueeSpeed() const;
		DCL_API void SetMarqueeSpeed(std::int64_t Value);
		__declspec(property(get = GetMarqueeSpeed, put = SetMarqueeSpeed)) std::int64_t MarqueeSpeed;
		DCL_API const TIndexSet& GetDisabledButtons() const;
		DCL_API void SetDisabledButtons(const TIndexSet& Value);
		__declspec(property(get = GetDisabledButtons, put = SetDisabledButtons)) TIndexSet DisabledButtons;
		DCL_API const TIndexSet& GetElevationRequiredButtons() const;
		DCL_API void SetElevationRequiredButtons(const TIndexSet& Value);
		__declspec(property(get = GetElevationRequiredButtons, put = SetElevationRequiredButtons)) TIndexSet ElevationRequiredButtons;
		DCL_API const TImageCollection& GetCustomMainIcon() const;
		DCL_API void SetCustomMainIcon(const TImageCollection& Value);
		__declspec(property(get = GetCustomMainIcon, put = SetCustomMainIcon)) TImageCollection CustomMainIcon;
		DCL_API const TImageCollection& GetCustomFooterIcon() const;
		DCL_API void SetCustomFooterIcon(const TImageCollection& Value);
		__declspec(property(get = GetCustomFooterIcon, put = SetCustomFooterIcon)) TImageCollection CustomFooterIcon;
		DCL_API void SetButtonEnabled(int ModalResult, bool Enabled);
		DCL_API void SetButtonElevationRequired(int ModalResult, bool Required);
		DCL_API void Close(int ModalResult);
		DCL_API void Navigate(TTaskDialog& Page);

		TEvent<int, bool&>& GetOnButtonClicked() noexcept
		{
			return OnButtonClicked_;
		}

		TEvent<int>& GetOnRadioButtonClicked() noexcept
		{
			return OnRadioButtonClicked_;
		}

		TEvent<bool>& GetOnExpanded() noexcept
		{
			return OnExpanded_;
		}

		TEvent<const std::wstring&>& GetOnHyperlinkClicked() noexcept
		{
			return OnHyperlinkClicked_;
		}

		TEvent<bool>& GetOnVerificationClicked() noexcept
		{
			return OnVerificationClicked_;
		}

		TEvent<unsigned int, bool&>& GetOnTimer() noexcept
		{
			return OnTimer_;
		}

	private:
		DCL_API bool RunDialog(Detail::TDialogAccess&) override;
		friend struct Detail::TDialogAccess;
		friend struct Detail::TTaskSession;
		std::wstring Caption_;
		std::wstring Title_;
		std::wstring Text_;
		std::wstring ExpandedText_;
		std::wstring FooterText_;
		std::wstring VerificationText_;
		std::int64_t Options_;
		std::int64_t CommonButtons_;
		TStringList Buttons_;
		TStringList RadioButtons_;
		std::int64_t DefaultButton_;
		std::int64_t DefaultRadioButton_;
		std::int64_t ProgressMax_;
		std::int64_t ProgressPosition_;
		std::int64_t MainIcon_;
		std::int64_t FooterIcon_;
		std::int64_t ProgressState_ = 0, MarqueeSpeed_ = 0;
		TIndexSet DisabledButtons_, ElevationRequiredButtons_;
		TImageCollection CustomMainIcon_, CustomFooterIcon_;
		Detail::TTaskSession* Session_ = nullptr;
		enum class TUpdate
		{
			Caption,
			Title,
			Text,
			ExpandedText,
			FooterText,
			FooterIcon,
			ProgressMode,
			ProgressMax,
			ProgressPosition,
			ProgressState,
			MarqueeSpeed,
			Buttons
		};
		void Project(TUpdate Field);

		template<TUpdate Field>
		static void CompleteField(TComponent& Target)
		{
			static_cast<TTaskDialog&>(Target).Project(Field);
		}

		TEvent<int, bool&> OnButtonClicked_;
		TEvent<int> OnRadioButtonClicked_;
		TEvent<bool> OnExpanded_;
		TEvent<const std::wstring&> OnHyperlinkClicked_;
		TEvent<bool> OnVerificationClicked_;
		TEvent<unsigned int, bool&> OnTimer_;
		int Result_ = 0, Radio_ = 0;
		bool Verified_ = false;
	};

}
