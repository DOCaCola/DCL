#include "edge_session.hpp"
#include "color_mode.hpp"
#include <shlwapi.h>
#include <shlobj.h>
#include <system_error>

namespace Dcl::Detail
{
	using Microsoft::WRL::Callback;
	using Microsoft::WRL::ComPtr;

	void EdgeCheck(HRESULT Result, const char* Operation)
	{
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), Operation);
	}

	namespace
	{
		template<class F>
		HRESULT EdgeCall(F&& Call) noexcept
		{
			try
			{
				Call();
				return S_OK;
			}
			catch (const std::system_error& Error)
			{
				return HRESULT_FROM_WIN32(Error.code().value());
			}
			catch (const std::bad_alloc&)
			{
				return E_OUTOFMEMORY;
			}
			catch (...)
			{
				return E_FAIL;
			}
		}

		std::wstring DefaultProfile()
		{
			PWSTR Folder = nullptr;
			EdgeCheck(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &Folder), "Find local browser data directory");
			const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> Directory(Folder, CoTaskMemFree);
			std::wstring Module(32768, wchar_t{});
			const auto Length = GetModuleFileNameW(nullptr, Module.data(), static_cast<DWORD>(Module.size()));
			if (!Length || Length == Module.size())
				throw std::system_error(GetLastError(), std::system_category(), "Read application path");
			Module.resize(Length);
			return (std::filesystem::path(Folder) / (std::filesystem::path(Module).filename().wstring() + L".WebView2")).wstring();
		}

		template<class C, class Getter>
		std::wstring EdgeString(C* Value, Getter Get)
		{
			LPWSTR Raw = nullptr;
			EdgeCheck((Value->*Get)(&Raw), "Read WebView2 text");
			std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> Text(Raw, CoTaskMemFree);
			return Raw ? Raw : L"";
		}
	} // namespace

	HRESULT EdgeRuntimeVersion(const std::wstring& Folder)
	{
		LPWSTR Version = nullptr;
		auto Result = GetAvailableCoreWebView2BrowserVersionString(Folder.empty() ? nullptr : Folder.c_str(), &Version);
		CoTaskMemFree(Version);
		return Result;
	}

	TEdgeSession::TEdgeSession(TWinControl& Owner, const TEdgeOptions& Options, TEdgeCallbacks Events)
		: Owner_(Owner)
		, Options_(Options)
		, Events_(std::move(Events))
	{
	}

	TEdgeSession::~TEdgeSession()
	{
		Close();
	}

	void TEdgeSession::Close()
	{
		Closed_ = true;
		if (Controller_)
			Controller_->Close();
		View.Reset();
		Controller_.Reset();
		Environment.Reset();
	}

	template<class Interface, class F>
	auto TEdgeSession::Handler(F Body)
	{
		return Callback<Interface>(
			[Weak = weak_from_this(), Body = std::move(Body)](auto... Args) mutable -> HRESULT
			{
				auto Self = Weak.lock();
				if (!Self || Self->Closed_ || !Self->Owner_)
					return S_OK;
				return EdgeCall(
					[&]
					{
						TDispatchScope Scope(Self->Owner_.Get()->GetContext());
						Body(*Self, Args...);
					});
			});
	}

	void TEdgeSession::Start()
	{
		std::wstring Profile = Options_.UserDataFolder;
		if (Profile.empty())
		{
			const auto R = EdgeCall(
				[&]
				{
					Profile = DefaultProfile();
				});
			if (FAILED(R))
			{
				CreationFinished(R);
				return;
			}
		}
		const auto Result = CreateCoreWebView2EnvironmentWithOptions(
			Options_.BrowserExecutableFolder.empty() ? nullptr : Options_.BrowserExecutableFolder.c_str(), Profile.c_str(), nullptr,
			Handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
				[](TEdgeSession& S, HRESULT R, ICoreWebView2Environment* Env)
				{
					if (FAILED(R))
					{
						S.CreationFinished(R);
						return;
					}
					S.Environment = Env;
					const auto H = Env->CreateCoreWebView2Controller(S.Owner_.Get()->GetHandle(),
						S.Handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
							 [](TEdgeSession& V, HRESULT Code, ICoreWebView2Controller* Controller)
							 {
								 V.ControllerReady(Code, Controller);
							 })
							.Get());
					if (FAILED(H))
						S.CreationFinished(H);
				})
				.Get());
		if (FAILED(Result))
			CreationFinished(Result);
	}

	void TEdgeSession::ControllerReady(HRESULT Result, ICoreWebView2Controller* Controller)
	{
		if (SUCCEEDED(Result))
		{
			Result = EdgeCall(
				[&]
				{
					Controller_ = Controller;
					EdgeCheck(Controller_->get_CoreWebView2(&View), "Get WebView2 controller view");
					Apply(Options_);
					ApplyColorScheme();
					SetZoom(Options_.ZoomFactor);
					Resize();
					Subscribe();
					EdgeCheck(Controller_->put_IsVisible(TRUE), "Show WebView2 child");
				});
		}
		CreationFinished(Result);
	}

	void TEdgeSession::CreationFinished(HRESULT Result)
	{
		CreationResult = Result;
		if (FAILED(Result))
			Close();
		if (Events_.Created)
			Events_.Created(Result);
		auto Pending = std::exchange(Pending_, {});
		if (Pending && !Closed_)
			Navigate(Pending->Value, Pending->HTML);
	}

	void TEdgeSession::Subscribe()
	{
		// Closing the controller revokes its event handlers. Each also holds only a weak session.
		EventRegistrationToken Token{};
		EdgeCheck(View->add_NavigationStarting(Handler<ICoreWebView2NavigationStartingEventHandler>(
												   [](TEdgeSession& S, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* A)
												   {
													   if (!S.Events_.Starting)
														   return;
													   TEdgeNavigationStarting E{};
													   E.URI = EdgeString(A, &ICoreWebView2NavigationStartingEventArgs::get_Uri);
													   BOOL User{}, Redirect{}, Cancel{};
													   EdgeCheck(A->get_NavigationId(&E.NavigationId), "Read navigation ID");
													   EdgeCheck(A->get_IsUserInitiated(&User), "Read navigation origin");
													   EdgeCheck(A->get_IsRedirected(&Redirect), "Read navigation redirect");
													   EdgeCheck(A->get_Cancel(&Cancel), "Read navigation cancellation");
													   E.UserInitiated = User != FALSE;
													   E.Redirected = Redirect != FALSE;
													   E.Cancel = Cancel != FALSE;
													   S.Events_.Starting(E);
													   if (E.Cancel != (Cancel != FALSE))
														   EdgeCheck(A->put_Cancel(E.Cancel), "Cancel navigation");
												   })
												   .Get(),
					  &Token),
			"Subscribe to WebView2 navigation");
		EdgeCheck(View->add_NavigationCompleted(Handler<ICoreWebView2NavigationCompletedEventHandler>(
													[](TEdgeSession& S, ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* A)
													{
														if (!S.Events_.Completed)
															return;
														TEdgeNavigationResult E{};
														BOOL Success{};
														COREWEBVIEW2_WEB_ERROR_STATUS Error{};
														EdgeCheck(A->get_NavigationId(&E.NavigationId), "Read completed navigation ID");
														EdgeCheck(A->get_IsSuccess(&Success), "Read navigation result");
														EdgeCheck(A->get_WebErrorStatus(&Error), "Read navigation error");
														E.Success = Success != FALSE;
														E.WebErrorStatus = Error;
														S.Events_.Completed(E);
													})
													.Get(),
					  &Token),
			"Subscribe to WebView2 navigation completion");
		EdgeCheck(View->add_SourceChanged(Handler<ICoreWebView2SourceChangedEventHandler>(
											  [](TEdgeSession& S, ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*)
											  {
												  if (S.Events_.Source)
													  S.Events_.Source(S.Source());
											  })
											  .Get(),
					  &Token),
			"Subscribe to WebView2 source");
		EdgeCheck(View->add_DocumentTitleChanged(Handler<ICoreWebView2DocumentTitleChangedEventHandler>(
													 [](TEdgeSession& S, ICoreWebView2*, IUnknown*)
													 {
														 if (S.Events_.Title)
															 S.Events_.Title(S.Title());
													 })
													 .Get(),
					  &Token),
			"Subscribe to WebView2 title");
		EdgeCheck(View->add_WebMessageReceived(Handler<ICoreWebView2WebMessageReceivedEventHandler>(
												   [](TEdgeSession& S, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* A)
												   {
													   if (!S.Events_.Message)
														   return;
													   S.Events_.Message({ EdgeString(A, &ICoreWebView2WebMessageReceivedEventArgs::get_Source),
														   EdgeString(A, &ICoreWebView2WebMessageReceivedEventArgs::get_WebMessageAsJson) });
												   })
												   .Get(),
					  &Token),
			"Subscribe to WebView2 messages");
		EdgeCheck(View->add_NewWindowRequested(Handler<ICoreWebView2NewWindowRequestedEventHandler>(
												   [](TEdgeSession& S, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* A)
												   {
													   if (!S.Events_.NewWindow)
														   return;
													   BOOL User{}, Handled{};
													   EdgeCheck(A->get_IsUserInitiated(&User), "Read new window origin");
													   EdgeCheck(A->get_Handled(&Handled), "Read new window handling");
													   TEdgeNewWindow E{ EdgeString(A, &ICoreWebView2NewWindowRequestedEventArgs::get_Uri),
														   User != FALSE, Handled != FALSE };
													   S.Events_.NewWindow(E);
													   if (E.NewWindow)
														   EdgeCheck(A->put_NewWindow(E.NewWindow), "Assign new WebView2 window");
													   EdgeCheck(A->put_Handled(E.Handled || E.NewWindow), "Handle new WebView2 window");
												   })
												   .Get(),
					  &Token),
			"Subscribe to new WebView2 windows");
		EdgeCheck(View->add_ProcessFailed(Handler<ICoreWebView2ProcessFailedEventHandler>(
											  [](TEdgeSession& S, ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* A)
											  {
												  COREWEBVIEW2_PROCESS_FAILED_KIND Kind{};
												  EdgeCheck(A->get_ProcessFailedKind(&Kind), "Read WebView2 process failure");
												  if (S.Events_.ProcessFailed)
													  S.Events_.ProcessFailed(Kind);
											  })
											  .Get(),
					  &Token),
			"Subscribe to WebView2 process failures");
		EdgeCheck(View->add_HistoryChanged(Handler<ICoreWebView2HistoryChangedEventHandler>(
											   [](TEdgeSession& S, ICoreWebView2*, IUnknown*)
											   {
												   S.Events_.History();
											   })
											   .Get(),
					  &Token),
			"Subscribe to WebView2 history");
	}

	void TEdgeSession::Apply(const TEdgeOptions& Options)
	{
		Options_ = Options;
		if (!View)
			return;
		ComPtr<ICoreWebView2Settings> Settings;
		EdgeCheck(View->get_Settings(&Settings), "Read WebView2 settings");
		EdgeCheck(Settings->put_AreDefaultContextMenusEnabled(Options.DefaultContextMenusEnabled), "Set browser context menus");
		EdgeCheck(Settings->put_AreDevToolsEnabled(Options.DevToolsEnabled), "Set browser developer tools");
		EdgeCheck(Settings->put_IsScriptEnabled(Options.ScriptEnabled), "Set browser scripts");
		EdgeCheck(Settings->put_IsStatusBarEnabled(Options.StatusBarEnabled), "Set browser status bar");
		EdgeCheck(Settings->put_AreDefaultScriptDialogsEnabled(Options.DefaultScriptDialogsEnabled), "Set browser script dialogs");
	}

	// A page without a background of its own shows the white canvas a browser gives it. Pages that
	// declare a color scheme or query the preferred one follow the application's color mode.
	void TEdgeSession::ApplyColorScheme()
	{
		if (!Controller_)
			return;
		ComPtr<ICoreWebView2Controller2> Background;
		EdgeCheck(Controller_.As(&Background), "Query WebView2 background color");
		EdgeCheck(Background->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{ 255, 255, 255, 255 }), "Set WebView2 background color");
		ComPtr<ICoreWebView2_13> Profiled;
		EdgeCheck(View.As(&Profiled), "Query WebView2 profile");
		ComPtr<ICoreWebView2Profile> Profile;
		EdgeCheck(Profiled->get_Profile(&Profile), "Read WebView2 profile");
		const auto Scheme = DarkModeEnabled() ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK : COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT;
		EdgeCheck(Profile->put_PreferredColorScheme(Scheme), "Set WebView2 color scheme");
	}

	double TEdgeSession::Zoom() const
	{
		double Value = Options_.ZoomFactor;
		if (Controller_)
			EdgeCheck(Controller_->get_ZoomFactor(&Value), "Read browser zoom");
		return Value;
	}

	void TEdgeSession::SetZoom(double Value)
	{
		if (Controller_)
			EdgeCheck(Controller_->put_ZoomFactor(Value), "Set browser zoom");
		Options_.ZoomFactor = Value;
	}

	void TEdgeSession::SetScriptDialogs(bool Enabled)
	{
		Options_.DefaultScriptDialogsEnabled = Enabled;
		if (!View)
			return;
		ComPtr<ICoreWebView2Settings> Settings;
		EdgeCheck(View->get_Settings(&Settings), "Read WebView2 settings");
		EdgeCheck(Settings->put_AreDefaultScriptDialogsEnabled(Enabled), "Set browser script dialogs");
	}

	void TEdgeSession::Resize()
	{
		if (!Controller_)
			return;
		RECT R{};
		GetClientRect(Owner_.Get()->GetHandle(), &R);
		EdgeCheck(Controller_->put_Bounds(R), "Resize WebView2");
	}

	void TEdgeSession::Focus()
	{
		if (Controller_)
			EdgeCheck(Controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC), "Focus WebView2");
	}

	ICoreWebView2& TEdgeSession::Require() const
	{
		if (!View)
			EdgeCheck(FAILED(CreationResult) ? CreationResult : E_UNEXPECTED, "WebView2 is unavailable");
		return *View.Get();
	}

	bool TEdgeSession::CanGoBack() const
	{
		BOOL Back{};
		if (View)
			EdgeCheck(View->get_CanGoBack(&Back), "Read browser back state");
		return Back != FALSE;
	}

	bool TEdgeSession::CanGoForward() const
	{
		BOOL Forward{};
		if (View)
			EdgeCheck(View->get_CanGoForward(&Forward), "Read browser forward state");
		return Forward != FALSE;
	}

	std::wstring TEdgeSession::Source() const
	{
		return EdgeString(&Require(), &ICoreWebView2::get_Source);
	}

	std::wstring TEdgeSession::Title() const
	{
		return EdgeString(&Require(), &ICoreWebView2::get_DocumentTitle);
	}

	void TEdgeSession::Navigate(std::wstring_view Value, bool HTML)
	{
		if (!View && !Closed_)
		{
			Pending_ = TNavigation{ std::wstring(Value), HTML };
			return;
		}
		Pending_.reset();
		const std::wstring Text(Value);
		auto& V = Require();
		EdgeCheck(HTML ? V.NavigateToString(Text.c_str()) : V.Navigate(Text.c_str()), "Navigate WebView2");
	}

	void TEdgeSession::Script(std::wstring_view Script, std::function<void(HRESULT, const std::wstring&)> Completed)
	{
		const std::wstring Text(Script);
		EdgeCheck(Require().ExecuteScript(Text.c_str(),
					  Handler<ICoreWebView2ExecuteScriptCompletedHandler>(
						  [Completed = std::move(Completed)](TEdgeSession&, HRESULT R, LPCWSTR JSON)
						  {
							  Completed(R, JSON ? JSON : L"");
						  })
						  .Get()),
			"Execute WebView2 script");
	}

	void TEdgeSession::Capture(const std::filesystem::path& File, TEdgePreviewFormat Format, std::function<void(HRESULT)> Completed)
	{
		if (Format != TEdgePreviewFormat::PNG && Format != TEdgePreviewFormat::JPEG)
			throw std::invalid_argument("Invalid preview format.");
		auto& V = Require();
		ComPtr<IStream> Stream;
		EdgeCheck(
			SHCreateStreamOnFileEx(File.c_str(), STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE, FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &Stream),
			"Open browser preview output");
		const auto Kind =
			Format == TEdgePreviewFormat::PNG ? COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG : COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG;
		EdgeCheck(V.CapturePreview(Kind, Stream.Get(),
					  Handler<ICoreWebView2CapturePreviewCompletedHandler>(
						  [Stream, Completed = std::move(Completed)](TEdgeSession&, HRESULT R) mutable
						  {
							  if (SUCCEEDED(R))
								  R = Stream->Commit(STGC_DEFAULT);
							  Stream.Reset();
							  if (Completed)
								  Completed(R);
						  })
						  .Get()),
			"Capture WebView2 preview");
	}
} // namespace Dcl::Detail
