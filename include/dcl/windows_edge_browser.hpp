#pragma once
#include <dcl/windows_custom.hpp>
#include <filesystem>
#include <ole2.h>

struct ICoreWebView2;
struct ICoreWebView2Environment;

namespace Dcl
{
	enum class TEdgePreviewFormat
	{
		PNG,
		JPEG
	};

	struct TEdgeNavigationStarting
	{
		std::wstring URI;
		std::uint64_t NavigationId;
		bool UserInitiated, Redirected, Cancel;
	};

	struct TEdgeNavigationResult
	{
		std::uint64_t NavigationId;
		bool Success;
		int WebErrorStatus;
	};

	struct TEdgeWebMessage
	{
		std::wstring Source, JSON;
	};

	struct TEdgeNewWindow
	{
		std::wstring URI;
		bool UserInitiated, Handled;
		ICoreWebView2* NewWindow = nullptr;
	};

	template<>
	struct TEventCppType<TEdgeNavigationStarting>
	{
		static constexpr std::string_view Name = "Dcl::TEdgeNavigationStarting", Header = "dcl/windows_edge_browser.hpp";
	};

	template<>
	struct TEventCppType<TEdgeNavigationResult>
	{
		static constexpr std::string_view Name = "Dcl::TEdgeNavigationResult", Header = "dcl/windows_edge_browser.hpp";
	};

	template<>
	struct TEventCppType<TEdgeWebMessage>
	{
		static constexpr std::string_view Name = "Dcl::TEdgeWebMessage", Header = "dcl/windows_edge_browser.hpp";
	};

	template<>
	struct TEventCppType<TEdgeNewWindow>
	{
		static constexpr std::string_view Name = "Dcl::TEdgeNewWindow", Header = "dcl/windows_edge_browser.hpp";
	};

	namespace Detail
	{
		struct TEdgeBrowserData;
	}

	class TEdgeBrowser : public TCustomControl
	{
	public:
		DCL_API explicit TEdgeBrowser(TConstructionKey);
		using TIdentityClass = TEdgeBrowser;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void CreateWebView();
		DCL_API void CloseWebView();
		DCL_API void Navigate(std::wstring_view URI);
		DCL_API void NavigateToString(std::wstring_view HTML);
		DCL_API void ExecuteScript(std::wstring_view Script);
		DCL_API void PostWebMessage(std::wstring_view Text);
		DCL_API void PostWebMessageAsJSON(std::wstring_view JSON);
		DCL_API bool GetCanGoBack() const;
		DCL_API bool GetCanGoForward() const;
		__declspec(property(get = GetCanGoBack)) bool CanGoBack;
		__declspec(property(get = GetCanGoForward)) bool CanGoForward;
		DCL_API TEvent<>& GetOnHistoryChanged();
		DCL_API void GoBack();
		DCL_API void GoForward();
		DCL_API void Refresh();
		DCL_API void Stop();
		DCL_API void CapturePreview(
			const std::filesystem::path&, TEdgePreviewFormat = TEdgePreviewFormat::PNG, std::function<void(HRESULT)> Completed = {});
		DCL_API std::wstring GetSource() const;
		DCL_API std::wstring GetDocumentTitle() const;
		// Native interfaces are borrowed until the controller closes.
		DCL_API ICoreWebView2* GetWebView() const;
		DCL_API ICoreWebView2Environment* GetEnvironment() const;
		DCL_API std::wstring GetUserDataFolder() const;
		DCL_API void SetUserDataFolder(std::wstring_view);
		__declspec(property(get = GetUserDataFolder, put = SetUserDataFolder)) std::wstring UserDataFolder;
		DCL_API std::wstring GetBrowserExecutableFolder() const;
		DCL_API void SetBrowserExecutableFolder(std::wstring_view);
		__declspec(property(get = GetBrowserExecutableFolder, put = SetBrowserExecutableFolder)) std::wstring BrowserExecutableFolder;
		DCL_API double GetZoomFactor() const;
		DCL_API void SetZoomFactor(double);
		__declspec(property(get = GetZoomFactor, put = SetZoomFactor)) double ZoomFactor;
		DCL_API bool GetDefaultContextMenusEnabled() const;
		DCL_API void SetDefaultContextMenusEnabled(bool);
		__declspec(property(get = GetDefaultContextMenusEnabled, put = SetDefaultContextMenusEnabled)) bool DefaultContextMenusEnabled;
		DCL_API bool GetDevToolsEnabled() const;
		DCL_API void SetDevToolsEnabled(bool);
		__declspec(property(get = GetDevToolsEnabled, put = SetDevToolsEnabled)) bool DevToolsEnabled;
		DCL_API bool GetScriptEnabled() const;
		DCL_API void SetScriptEnabled(bool);
		__declspec(property(get = GetScriptEnabled, put = SetScriptEnabled)) bool ScriptEnabled;
		DCL_API bool GetStatusBarEnabled() const;
		DCL_API void SetStatusBarEnabled(bool);
		__declspec(property(get = GetStatusBarEnabled, put = SetStatusBarEnabled)) bool StatusBarEnabled;
		DCL_API bool GetDefaultScriptDialogsEnabled() const;
		DCL_API void SetDefaultScriptDialogsEnabled(bool);
		__declspec(property(get = GetDefaultScriptDialogsEnabled, put = SetDefaultScriptDialogsEnabled)) bool DefaultScriptDialogsEnabled;
		DCL_API TEvent<HRESULT>& GetOnCreateWebViewCompleted();
		DCL_API TEvent<TEdgeNavigationStarting&>& GetOnNavigationStarting();
		DCL_API TEvent<const TEdgeNavigationResult&>& GetOnNavigationCompleted();
		DCL_API TEvent<const std::wstring&>& GetOnSourceChanged();
		DCL_API TEvent<const std::wstring&>& GetOnDocumentTitleChanged();
		DCL_API TEvent<const TEdgeWebMessage&>& GetOnWebMessageReceived();
		DCL_API TEvent<TEdgeNewWindow&>& GetOnNewWindowRequested();
		DCL_API TEvent<HRESULT, const std::wstring&>& GetOnExecuteScript();
		DCL_API TEvent<int>& GetOnProcessFailed();

	protected:
		DCL_API void NativeHandleCreated() override;

		DCL_API ~TEdgeBrowser() noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TEdgeBrowserData;
		std::unique_ptr<Detail::TEdgeBrowserData> Data_;
		TEvent<HRESULT> CreateWebViewCompleted_;
		TEvent<TEdgeNavigationStarting&> NavigationStarting_;
		TEvent<const TEdgeNavigationResult&> NavigationCompleted_;
		TEvent<const std::wstring&> SourceChanged_;
		TEvent<const std::wstring&> DocumentTitleChanged_;
		TEvent<const TEdgeWebMessage&> WebMessageReceived_;
		TEvent<TEdgeNewWindow&> NewWindowRequested_;
		TEvent<HRESULT, const std::wstring&> ExecuteScript_;
		TEvent<int> ProcessFailed_;
	};
} // namespace Dcl
