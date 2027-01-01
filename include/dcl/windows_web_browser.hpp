#pragma once
#include <dcl/windows_custom.hpp>
#include <ole2.h>
#include <exdisp.h>
#include <wrl/client.h>

namespace Dcl
{
	enum class TBrowserEngine
	{
		IEOnly,
		EdgeIfAvailable,
		EdgeOnly
	};

	struct TBrowserNavigation
	{
		Microsoft::WRL::ComPtr<IDispatch> Source;
		std::wstring URL;
	};

	struct TBrowserBeforeNavigate : TBrowserNavigation
	{
		long Flags;
		std::wstring TargetFrame;
		// The request body is borrowed for the duration of the callback.
		const VARIANT& PostData;
		std::wstring Headers;
		bool Cancel;
	};

	struct TBrowserNewWindow
	{
		Microsoft::WRL::ComPtr<IDispatch> Browser;
		bool Cancel;
	};

	template<>
	struct TEventCppType<TBrowserNavigation>
	{
		static constexpr std::string_view Name = "Dcl::TBrowserNavigation", Header = "dcl/windows_web_browser.hpp";
	};

	template<>
	struct TEventCppType<TBrowserBeforeNavigate>
	{
		static constexpr std::string_view Name = "Dcl::TBrowserBeforeNavigate", Header = "dcl/windows_web_browser.hpp";
	};

	template<>
	struct TEventCppType<TBrowserNewWindow>
	{
		static constexpr std::string_view Name = "Dcl::TBrowserNewWindow", Header = "dcl/windows_web_browser.hpp";
	};

	namespace Detail
	{
		struct TWebBrowserHost;
	}

	class TWebBrowser : public TCustomControl
	{
	public:
		DCL_API explicit TWebBrowser(TConstructionKey);
		using TIdentityClass = TWebBrowser;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TBrowserEngine GetSelectedEngine() const;
		DCL_API void SetSelectedEngine(TBrowserEngine);
		DCL_API std::wstring GetEdgeUserDataFolder() const;
		DCL_API void SetEdgeUserDataFolder(std::wstring_view);
		DCL_API std::wstring GetEdgeBrowserExecutableFolder() const;
		DCL_API void SetEdgeBrowserExecutableFolder(std::wstring_view);
		DCL_API TEvent<HRESULT>& GetOnCreateWebViewCompleted();
		__declspec(property(get = GetSelectedEngine, put = SetSelectedEngine)) TBrowserEngine SelectedEngine;
		__declspec(property(get = GetEdgeUserDataFolder, put = SetEdgeUserDataFolder)) std::wstring EdgeUserDataFolder;
		__declspec(property(get = GetEdgeBrowserExecutableFolder, put = SetEdgeBrowserExecutableFolder)) std::wstring EdgeBrowserExecutableFolder;
		DCL_API void Navigate(std::wstring_view URL);
		DCL_API bool GetCanGoBack() const;
		DCL_API bool GetCanGoForward() const;
		__declspec(property(get = GetCanGoBack)) bool CanGoBack;
		__declspec(property(get = GetCanGoForward)) bool CanGoForward;
		DCL_API TEvent<>& GetOnHistoryChanged();
		DCL_API void GoBack();
		DCL_API void GoForward();
		DCL_API void GoHome();
		DCL_API void Refresh();
		DCL_API void Stop();
		DCL_API std::wstring GetLocationURL() const;
		DCL_API std::wstring GetLocationName() const;
		DCL_API bool GetBusy() const;
		DCL_API READYSTATE GetReadyState() const;
		DCL_API Microsoft::WRL::ComPtr<IDispatch> GetDocument() const;
		DCL_API bool GetSilent() const;
		DCL_API bool GetOffline() const;
		DCL_API void SetSilent(bool);
		DCL_API void SetOffline(bool);
		__declspec(property(get = GetLocationURL)) std::wstring LocationURL;
		__declspec(property(get = GetLocationName)) std::wstring LocationName;
		__declspec(property(get = GetBusy)) bool Busy;
		__declspec(property(get = GetReadyState)) READYSTATE ReadyState;
		__declspec(property(get = GetDocument)) Microsoft::WRL::ComPtr<IDispatch> Document;
		__declspec(property(get = GetSilent, put = SetSilent)) bool Silent;
		__declspec(property(get = GetOffline, put = SetOffline)) bool Offline;
		DCL_API TEvent<TBrowserBeforeNavigate&>& GetOnBeforeNavigate2();
		DCL_API TEvent<const TBrowserNavigation&>& GetOnNavigateComplete2();
		DCL_API TEvent<const TBrowserNavigation&>& GetOnDocumentComplete();
		DCL_API TEvent<const std::wstring&>& GetOnTitleChange();
		DCL_API TEvent<long, bool>& GetOnCommandStateChange();
		DCL_API TEvent<TBrowserNewWindow&>& GetOnNewWindow2();
		DCL_API TEvent<const std::wstring&>& GetOnStatusTextChange();
		DCL_API TEvent<long, long>& GetOnProgressChange();

	protected:
		DCL_API void NativeHandleCreated() override;

		DCL_API ~TWebBrowser() noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TWebBrowserHost;
		friend class TWinControl;
		void OpenHost();
		Microsoft::WRL::ComPtr<IWebBrowser2> Browser() const;
		bool Silent_ = false;
		bool Offline_ = false;
		std::unique_ptr<Detail::TWebBrowserHost> Host_;
		TEvent<TBrowserBeforeNavigate&> BeforeNavigate2_;
		TEvent<const TBrowserNavigation&> NavigateComplete2_;
		TEvent<const TBrowserNavigation&> DocumentComplete_;
		TEvent<const std::wstring&> TitleChange_;
		TEvent<long, bool> CommandStateChange_;
		TEvent<TBrowserNewWindow&> NewWindow2_;
		TEvent<const std::wstring&> StatusTextChange_;
		TEvent<long, long> ProgressChange_;
	};
} // namespace Dcl
