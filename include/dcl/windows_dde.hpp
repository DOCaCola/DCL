#pragma once
#include <dcl/windows.hpp>
#include <ddeml.h>

namespace Dcl
{
	enum class TDdeConnectMode
	{
		Automatic,
		Manual
	};

	enum class TDdeTextFormat
	{
		Ansi,
		Unicode
	};

	struct TDdeMacro
	{
		TStringList Lines;
	};

	template<>
	struct TEventCppType<TDdeMacro>
	{
		static constexpr std::string_view Name = "Dcl::TDdeMacro", Header = "dcl/windows_dde.hpp";
	};

	namespace Detail
	{
		struct TDdeService;
		struct TDdeWrite;
	} // namespace Detail

	class TDdeClientConv final : public TComponent
	{
	public:
		DCL_API explicit TDdeClientConv(TConstructionKey);
		using TIdentityClass = TDdeClientConv;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool SetLink(std::wstring_view Service, std::wstring_view Topic);
		DCL_API bool OpenLink();
		DCL_API void CloseLink();
		DCL_API bool IsConnected() const;
		DCL_API std::wstring RequestData(std::wstring_view Item) const;
		DCL_API bool PokeData(std::wstring_view Item, std::wstring_view Data) const;
		DCL_API bool ExecuteMacro(std::wstring_view Command) const;
		DCL_API bool PasteLink();
		DCL_API std::wstring_view GetDdeService() const;
		DCL_API void SetDdeService(std::wstring_view);
		__declspec(property(get = GetDdeService, put = SetDdeService)) std::wstring_view DdeService;
		DCL_API std::wstring_view GetDdeTopic() const;
		DCL_API void SetDdeTopic(std::wstring_view);
		__declspec(property(get = GetDdeTopic, put = SetDdeTopic)) std::wstring_view DdeTopic;
		DCL_API TDdeConnectMode GetConnectMode() const;
		DCL_API void SetConnectMode(TDdeConnectMode);
		__declspec(property(get = GetConnectMode, put = SetConnectMode)) TDdeConnectMode ConnectMode;
		DCL_API TDdeTextFormat GetTextFormat() const;
		DCL_API void SetTextFormat(TDdeTextFormat);
		__declspec(property(get = GetTextFormat, put = SetTextFormat)) TDdeTextFormat TextFormat;
		DCL_API bool GetFormatChars() const;
		DCL_API void SetFormatChars(bool);
		__declspec(property(get = GetFormatChars, put = SetFormatChars)) bool FormatChars;
		DCL_API TEvent<>& GetOnOpen();
		DCL_API TEvent<>& GetOnClose();

	protected:
		DCL_API ~TDdeClientConv() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TDdeService;
		friend struct Detail::TDdeWrite;
		void Reconnect();
		std::shared_ptr<Detail::TDdeService> Manager_;
		std::wstring Service_, Topic_;
		TDdeConnectMode Mode_ = TDdeConnectMode::Automatic;
		TDdeTextFormat TextFormat_ = TDdeTextFormat::Ansi;
		bool Format_ = false;
		HCONV Conversation_ = nullptr;
		TEvent<> Open_;
		TEvent<> Close_;
	};

	class TDdeServerConv final : public TComponent
	{
	public:
		DCL_API explicit TDdeServerConv(TConstructionKey);
		using TIdentityClass = TDdeServerConv;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API static std::wstring GetServiceName();
		DCL_API TEvent<>& GetOnOpen();
		DCL_API TEvent<>& GetOnClose();
		DCL_API TEvent<const TDdeMacro&>& GetOnExecuteMacro();

	protected:
		DCL_API ~TDdeServerConv() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TDdeService;
		friend struct Detail::TDdeWrite;
		std::shared_ptr<Detail::TDdeService> Manager_;

		TEvent<> Open_;
		TEvent<> Close_;
		TEvent<const TDdeMacro&> ExecuteMacro_;
	};

	class TDdeClientItem final : public TComponent
	{
	public:
		DCL_API explicit TDdeClientItem(TConstructionKey);
		using TIdentityClass = TDdeClientItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring GetText() const;
		DCL_API const TStringList& GetLines() const;
		DCL_API bool PasteLink();
		__declspec(property(get = GetText)) std::wstring Text;
		__declspec(property(get = GetLines)) TStringList Lines;
		DCL_API TComponentRef<TDdeClientConv> GetDdeConv() const;
		DCL_API void SetDdeConv(TComponentRef<TDdeClientConv>);
		__declspec(property(get = GetDdeConv, put = SetDdeConv)) TComponentRef<TDdeClientConv> DdeConv;
		DCL_API std::wstring_view GetDdeItem() const;
		DCL_API void SetDdeItem(std::wstring_view);
		__declspec(property(get = GetDdeItem, put = SetDdeItem)) std::wstring_view DdeItem;
		DCL_API TEvent<>& GetOnChange();

	protected:
		DCL_API ~TDdeClientItem() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TDdeService;
		friend struct Detail::TDdeWrite;
		std::shared_ptr<Detail::TDdeService> Manager_;
		TComponentRef<TDdeClientConv> Conv_;
		std::wstring Item_;
		HCONV Subscription_{};
		HSZ SubscriptionName_{};
		UINT SubscriptionFormat_{};
		TStringList Lines_;
		TEvent<> Change_;
	};

	class TDdeServerItem final : public TComponent
	{
	public:
		DCL_API explicit TDdeServerItem(TConstructionKey);
		using TIdentityClass = TDdeServerItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void CopyToClipboard() const;
		DCL_API TComponentRef<TDdeServerConv> GetServerConv() const;
		DCL_API void SetServerConv(TComponentRef<TDdeServerConv>);
		__declspec(property(get = GetServerConv, put = SetServerConv)) TComponentRef<TDdeServerConv> ServerConv;
		DCL_API const TStringList& GetLines() const;
		DCL_API void SetLines(const TStringList&);
		__declspec(property(get = GetLines, put = SetLines)) TStringList Lines;
		DCL_API std::wstring GetText() const;
		DCL_API void SetText(std::wstring_view);
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;
		DCL_API TEvent<>& GetOnChange();
		DCL_API TEvent<>& GetOnPokeData();

	protected:
		DCL_API ~TDdeServerItem() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TDdeService;
		friend struct Detail::TDdeWrite;
		std::shared_ptr<Detail::TDdeService> Manager_;
		TComponentRef<TDdeServerConv> Conv_;
		TStringList Lines_;
		TEvent<> Change_;
		TEvent<> PokeData_;
	};
} // namespace Dcl
