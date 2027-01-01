#pragma once
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_printer.hpp>
#include <richedit.h>
#include <commdlg.h>
#include <iosfwd>

namespace Dcl
{
	namespace Detail
	{
		struct TTextControlAccess;
		class TLinkPeer;
	} // namespace Detail
	enum class TSysLinkType
	{
		URL,
		ID
	};

	template<>
	struct TEventCppType<TSysLinkType>
	{
		static constexpr std::string_view Name = "Dcl::TSysLinkType", Header = "dcl/windows_text_controls.hpp";
	};
	enum class TScrollBars
	{
		None,
		Horizontal,
		Vertical,
		Both
	};

	class TLinkLabel : public TWinControl
	{
	public:
		using TControl::BackgroundColor;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::TextColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseUp;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API explicit TLinkLabel(TConstructionKey);
		DCL_API TEvent<const std::wstring&, TSysLinkType>& GetOnLinkClick() noexcept;
		using TIdentityClass = TLinkLabel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TTextControlAccess;
		friend class Detail::TLinkPeer;
		DCL_API void ActivateLink(int);
		std::uint64_t LinkRevision_ = 0;
		TEvent<const std::wstring&, TSysLinkType> LinkClick_;
	};

	struct TRichEditLink
	{
		std::wstring Text;
		TTextSelection Range;
		TMouseButton Button;
	};

	template<>
	struct TEventCppType<TRichEditLink>
	{
		static constexpr std::string_view Name = "Dcl::TRichEditLink", Header = "dcl/windows_text_controls.hpp";
	};

	class TRichEdit : public TWinControl
	{
	public:
		TBorderStyle GetBorderStyle() const
		{
			return GetClientBorderStyle();
		}

		void SetBorderStyle(TBorderStyle Value)
		{
			SetClientBorderStyle(Value);
		}

		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseUp;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API explicit TRichEdit(TConstructionKey);
		DCL_API const TStringList& GetLines() const;
		DCL_API void SetLines(const TStringList&);
		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool);
		DCL_API bool GetWordWrap() const;
		DCL_API void SetWordWrap(bool);
		DCL_API TScrollBars GetScrollBars() const;
		DCL_API void SetScrollBars(TScrollBars);
		DCL_API int GetMaxLength() const;
		DCL_API void SetMaxLength(int);
		DCL_API bool GetPlainText() const;
		DCL_API void SetPlainText(bool);
		DCL_API void LoadFromStream(std::istream&);
		DCL_API void SaveToStream(std::ostream&);
		DCL_API void LoadFromFile(const std::filesystem::path&);
		DCL_API void SaveToFile(const std::filesystem::path&);
		DCL_API CHARFORMAT2W GetSelAttributes();
		DCL_API void SetSelAttributes(const CHARFORMAT2W&);
		DCL_API CHARFORMAT2W GetDefAttributes();
		DCL_API void SetDefAttributes(const CHARFORMAT2W&);
		DCL_API PARAFORMAT2 GetParagraph();
		DCL_API void SetParagraph(const PARAFORMAT2&);
		DCL_API long FindText(std::wstring_view Text, long Start, long Length, DWORD Flags = FR_DOWN);
		DCL_API void Print(std::wstring_view Title, TPrinter& Device = Printer(), const std::filesystem::path& Output = {});
		__declspec(property(get = GetSelAttributes, put = SetSelAttributes)) CHARFORMAT2W SelAttributes;
		__declspec(property(get = GetDefAttributes, put = SetDefAttributes)) CHARFORMAT2W DefAttributes;
		__declspec(property(get = GetParagraph, put = SetParagraph)) PARAFORMAT2 Paragraph;
		DCL_API TTextSelection GetSelection() const;
		DCL_API void SetSelection(TTextSelection);
		DCL_API TEvent<>& GetOnChange() noexcept;
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<const TRichEditLink&>& GetOnLinkClick() noexcept;
		DCL_API bool GetDetectUrls() const;
		DCL_API void SetDetectUrls(bool Value);
		__declspec(property(get = GetDetectUrls, put = SetDetectUrls)) bool DetectUrls;
		__declspec(property(get = GetLines, put = SetLines)) TStringList Lines;
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		__declspec(property(get = GetWordWrap, put = SetWordWrap)) bool WordWrap;
		__declspec(property(get = GetScrollBars, put = SetScrollBars)) TScrollBars ScrollBars;
		__declspec(property(get = GetMaxLength, put = SetMaxLength)) int MaxLength;
		__declspec(property(get = GetPlainText, put = SetPlainText)) bool PlainText;
		using TIdentityClass = TRichEdit;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void NativeHandleReleasing() override;
		DCL_API void NativeHandleCreated() override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TTextControlAccess;
		using TControl::Caption;
		using TControl::GetCaption;
		using TControl::SetCaption;
		DCL_API HWND RichWindow();
		std::string SavedRtf_;
		mutable TStringList Lines_;
		std::size_t TextLength_ = 0;
		mutable bool LinesDirty_ = false;
		bool ReadOnly_ = false, WordWrap_ = true, PlainText_ = false, DetectUrls_ = false, Updating_ = false;
		int MaxLength_ = 0;
		TScrollBars ScrollBars_ = TScrollBars::None;
		TTextSelection Selection_;
		TEvent<> Change_, SelectionChange_;
		TEvent<const TRichEditLink&> LinkClick_;
	};
} // namespace Dcl
