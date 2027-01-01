#pragma once
#include <dcl/windows_edge_browser.hpp>
#include <WebView2.h>
#include <wrl.h>

namespace Dcl::Detail
{
	struct TEdgeOptions
	{
		std::wstring UserDataFolder, BrowserExecutableFolder;
		double ZoomFactor = 1.0;
		bool DefaultContextMenusEnabled = true;
		bool DevToolsEnabled = true;
		bool ScriptEnabled = true;
		bool StatusBarEnabled = true;
		bool DefaultScriptDialogsEnabled = true;
	};

	struct TEdgeCallbacks
	{
		std::function<void(HRESULT)> Created;
		std::function<void(TEdgeNavigationStarting&)> Starting;
		std::function<void(const TEdgeNavigationResult&)> Completed;
		std::function<void(const std::wstring&)> Source, Title;
		std::function<void(const TEdgeWebMessage&)> Message;
		std::function<void(TEdgeNewWindow&)> NewWindow;
		std::function<void(int)> ProcessFailed;
		std::function<void()> History;
	};

	class TEdgeSession : public std::enable_shared_from_this<TEdgeSession>
	{
	public:
		TEdgeSession(TWinControl&, const TEdgeOptions&, TEdgeCallbacks);
		~TEdgeSession();
		void Start();
		void Close();
		void Resize();
		void Focus();
		void SetScriptDialogs(bool);
		double Zoom() const;
		void SetZoom(double);
		void Apply(const TEdgeOptions&);
		void ApplyColorScheme();
		void Navigate(std::wstring_view Value, bool HTML = false);
		void Script(std::wstring_view, std::function<void(HRESULT, const std::wstring&)>);
		void Capture(const std::filesystem::path&, TEdgePreviewFormat, std::function<void(HRESULT)>);
		bool CanGoBack() const;
		bool CanGoForward() const;
		std::wstring Source() const;
		std::wstring Title() const;
		ICoreWebView2& Require() const;
		Microsoft::WRL::ComPtr<ICoreWebView2> View;
		Microsoft::WRL::ComPtr<ICoreWebView2Environment> Environment;
		HRESULT CreationResult = E_PENDING;

	private:
		TComponentRef<TWinControl> Owner_;
		TEdgeOptions Options_;
		TEdgeCallbacks Events_;
		Microsoft::WRL::ComPtr<ICoreWebView2Controller> Controller_;
		bool Closed_ = false;

		struct TNavigation
		{
			std::wstring Value;
			bool HTML;
		};

		std::optional<TNavigation> Pending_;
		template<class Interface, class F>
		auto Handler(F);
		void ControllerReady(HRESULT, ICoreWebView2Controller*);
		void CreationFinished(HRESULT);
		void Subscribe();
	};

	void EdgeCheck(HRESULT, const char* Operation);
	HRESULT EdgeRuntimeVersion(const std::wstring& Folder);
} // namespace Dcl::Detail
