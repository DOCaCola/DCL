#include <dcl/compiled_form_values.hpp>
#include "color_mode.hpp"
#include "edge_session.hpp"
#include <charconv>
#include <cmath>

namespace Dcl::Detail
{
	namespace
	{
		std::wstring ZoomText(double Value)
		{
			char Text[32];
			const auto Result = std::to_chars(std::begin(Text), std::end(Text), Value);
			return std::wstring(Text, Result.ptr);
		}

		double ParseZoom(const TPropertyValue& Value)
		{
			const auto& Wide = std::get<std::wstring>(Value);
			std::string Text;
			Text.reserve(Wide.size());
			for (const auto C : Wide)
			{
				if (C > 127)
					throw std::invalid_argument("Invalid zoom factor.");
				Text.push_back(static_cast<char>(C));
			}
			double Zoom{};
			const auto R = std::from_chars(Text.data(), Text.data() + Text.size(), Zoom);
			if (R.ec != std::errc{} || R.ptr != Text.data() + Text.size() || !std::isfinite(Zoom) || Zoom <= 0)
				throw std::invalid_argument("ZoomFactor must be finite and positive.");
			return Zoom;
		}
	} // namespace

	struct TEdgeBrowserData
	{
		TEdgeOptions Options;
		std::shared_ptr<TEdgeSession> Session;
		TEvent<> HistoryChanged;

		explicit TEdgeBrowserData(TEdgeBrowser& Browser)
			: HistoryChanged(Browser)
		{
		}

		void Apply()
		{
			if (Session)
				Session->Apply(Options);
		}

		TEdgeSession& Live() const
		{
			if (!Session)
				throw std::logic_error("WebView2 needs a realized runtime window.");
			return *Session;
		}

		template<auto Field>
		using TValue = std::remove_cvref_t<decltype(std::declval<TEdgeOptions>().*Field)>;

		template<auto Field>
		static TValue<Field> Decode(const TPropertyValue& V)
		{
			if constexpr (std::same_as<TValue<Field>, double>)
				return ParseZoom(V);
			else
				return std::get<TValue<Field>>(V);
		}

		template<auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TEdgeBrowser> Owner;
			TValue<Field> Before, After;

			TWrite(TEdgeBrowser& C, const TPropertyValue& V)
				: Owner(C)
				, Before(C.Data_->Options.*Field)
				, After(Decode<Field>(V))
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->Data_->Options.*Field == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Owner.Get()->Data_->Options.*Field, After);
			}

			void Complete() override
			{
				if (!Owner)
					return;
				if constexpr (std::same_as<TValue<Field>, std::wstring>)
				{
					if (Owner.Get()->Data_->Session && Before != Owner.Get()->Data_->Options.*Field)
						Owner.Get()->CreateWebView();
				}
				else if constexpr (std::same_as<TValue<Field>, double>)
				{
					Owner.Get()->SetZoomFactor(Owner.Get()->Data_->Options.ZoomFactor);
				}
				else
				{
					Owner.Get()->Data_->Apply();
				}
			}
		};

		template<auto Field, auto Set>
		static TPropertyDescriptor Property(const char* Name)
		{
			using C = TEdgeBrowser;
			return TPropertyDescriptor(
				Name, std::same_as<TValue<Field>, bool> ? TValueKind::Boolean : TValueKind::Utf16String,
				[](const TComponent& O) -> TPropertyValue
				{
					const auto& V = DescriptorReceiver<C>(O).Data_->Options.*Field;
					if constexpr (std::same_as<TValue<Field>, double>)
						return ZoomText(V);
					else
						return V;
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					(DescriptorReceiver<C>(O).*Set)(Decode<Field>(V));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					(void)Decode<Field>(V);
				},
				nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				{}, {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite<Field>>(DescriptorReceiver<C>(O), V.front());
				})
				.WithCategory(TPropertyCategory::Behavior);
		}
	};
} // namespace Dcl::Detail

namespace Dcl
{
	using Detail::EdgeCheck;

	void TEdgeBrowser::CreateWebView()
	{
		CheckMutable();
		if (GetMode() != TCreationMode::Runtime)
			throw std::logic_error("WebView2 requires a runtime window.");
		if (!HandleAllocated())
		{
			Realize();
			return;
		}
		CloseWebView();
		Detail::TEdgeCallbacks E;
		E.Created = [this](HRESULT R)
		{
			CreateWebViewCompleted_.Invoke(R);
		};
		E.Starting = [this](TEdgeNavigationStarting& V)
		{
			NavigationStarting_.Invoke(V);
		};
		E.Completed = [this](const TEdgeNavigationResult& V)
		{
			NavigationCompleted_.Invoke(V);
		};
		E.Source = [this](const std::wstring& V)
		{
			SourceChanged_.Invoke(V);
		};
		E.History = [this]
		{
			Data_->HistoryChanged.Invoke();
		};
		E.Title = [this](const std::wstring& V)
		{
			DocumentTitleChanged_.Invoke(V);
		};
		E.Message = [this](const TEdgeWebMessage& V)
		{
			WebMessageReceived_.Invoke(V);
		};
		E.NewWindow = [this](TEdgeNewWindow& V)
		{
			NewWindowRequested_.Invoke(V);
		};
		E.ProcessFailed = [this](int V)
		{
			ProcessFailed_.Invoke(V);
		};
		auto Session = std::make_shared<Detail::TEdgeSession>(*this, Data_->Options, std::move(E));
		Data_->Session = Session;
		Session->Start();
	}

	void TEdgeBrowser::CloseWebView()
	{
		GetContext().CheckThread();
		if (auto Session = std::exchange(Data_->Session, {}))
			Session->Close();
	}

	void TEdgeBrowser::ReleaseInteraction()
	{
		CloseWebView();
		TCustomControl::ReleaseInteraction();
	}

	bool TEdgeBrowser::NativeMessage(UINT M, WPARAM, LPARAM, LRESULT&)
	{
		auto Session = Data_->Session;
		if (Session && M == WM_SIZE)
			Session->Resize();
		if (Session && M == WM_SETFOCUS)
			Session->Focus();
		return false;
	}

	void TEdgeBrowser::PresentationChanged(const TPresentationChange& Change)
	{
		TCustomControl::PresentationChanged(Change);
		constexpr auto Scheme = TPresentationChangeFlags::Theme | TPresentationChangeFlags::Colors;
		if (Data_->Session && (Change.Flags & Scheme) != TPresentationChangeFlags::None)
			Data_->Session->ApplyColorScheme();
	}

	void TEdgeBrowser::Paint(HDC Dc, const RECT&)
	{
		if (GetMode() == TCreationMode::Runtime)
			return;
		RECT R{};
		GetClientRect(GetHandle(), &R);
		FrameRect(Dc, &R, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
		DrawTextW(Dc, L"Edge Browser", -1, &R, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
	}

	void TEdgeBrowser::ExecuteScript(std::wstring_view Script)
	{
		CheckMutable();
		Data_->Live().Script(Script,
			[this](HRESULT R, const std::wstring& JSON)
			{
				ExecuteScript_.Invoke(R, JSON);
			});
	}

	void TEdgeBrowser::CapturePreview(const std::filesystem::path& File, TEdgePreviewFormat Format, std::function<void(HRESULT)> Done)
	{
		CheckMutable();
		Data_->Live().Capture(File, Format, std::move(Done));
	}

	void TEdgeBrowser::NativeHandleCreated()
	{
		if (GetMode() == TCreationMode::Runtime)
			CreateWebView();
	}

	TEdgeBrowser::TEdgeBrowser(TConstructionKey Key)
		: TCustomControl(Key)
		, Data_(std::make_unique<Detail::TEdgeBrowserData>(*this))
		, CreateWebViewCompleted_(*this)
		, NavigationStarting_(*this)
		, NavigationCompleted_(*this)
		, SourceChanged_(*this)
		, DocumentTitleChanged_(*this)
		, WebMessageReceived_(*this)
		, NewWindowRequested_(*this)
		, ExecuteScript_(*this)
		, ProcessFailed_(*this)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 300, 150 });
	}

	TEdgeBrowser::~TEdgeBrowser() noexcept = default;

	void TEdgeBrowser::Navigate(std::wstring_view Value)
	{
		CheckMutable();
		if (!HandleAllocated())
			Realize();
		if (!Data_->Session)
			CreateWebView();
		Data_->Live().Navigate(Value, false);
	}

	void TEdgeBrowser::NavigateToString(std::wstring_view Value)
	{
		CheckMutable();
		if (!HandleAllocated())
			Realize();
		if (!Data_->Session)
			CreateWebView();
		Data_->Live().Navigate(Value, true);
	}

	void TEdgeBrowser::PostWebMessage(std::wstring_view Value)
	{
		CheckMutable();
		const std::wstring Text(Value);
		EdgeCheck(Data_->Live().Require().PostWebMessageAsString(Text.c_str()), "Post WebView2 message");
	}

	void TEdgeBrowser::PostWebMessageAsJSON(std::wstring_view Value)
	{
		CheckMutable();
		const std::wstring Text(Value);
		EdgeCheck(Data_->Live().Require().PostWebMessageAsJson(Text.c_str()), "Post WebView2 message");
	}

	bool TEdgeBrowser::GetCanGoBack() const
	{
		GetContext().CheckThread();
		return Data_->Session && Data_->Session->CanGoBack();
	}

	bool TEdgeBrowser::GetCanGoForward() const
	{
		GetContext().CheckThread();
		return Data_->Session && Data_->Session->CanGoForward();
	}

	TEvent<>& TEdgeBrowser::GetOnHistoryChanged()
	{
		return Data_->HistoryChanged;
	}

	void TEdgeBrowser::GoBack()
	{
		CheckMutable();
		EdgeCheck(Data_->Live().Require().GoBack(), "WebView2 GoBack");
	}

	void TEdgeBrowser::GoForward()
	{
		CheckMutable();
		EdgeCheck(Data_->Live().Require().GoForward(), "WebView2 GoForward");
	}

	void TEdgeBrowser::Refresh()
	{
		CheckMutable();
		EdgeCheck(Data_->Live().Require().Reload(), "WebView2 Reload");
	}

	void TEdgeBrowser::Stop()
	{
		CheckMutable();
		EdgeCheck(Data_->Live().Require().Stop(), "WebView2 Stop");
	}

	ICoreWebView2Environment* TEdgeBrowser::GetEnvironment() const
	{
		GetContext().CheckThread();
		return Data_->Session ? Data_->Session->Environment.Get() : nullptr;
	}

	ICoreWebView2* TEdgeBrowser::GetWebView() const
	{
		GetContext().CheckThread();
		return Data_->Session ? Data_->Session->View.Get() : nullptr;
	}

	std::wstring TEdgeBrowser::GetSource() const
	{
		GetContext().CheckThread();
		return Data_->Live().Source();
	}

	std::wstring TEdgeBrowser::GetDocumentTitle() const
	{
		GetContext().CheckThread();
		return Data_->Live().Title();
	}

	std::wstring TEdgeBrowser::GetUserDataFolder() const
	{
		GetContext().CheckThread();
		return Data_->Options.UserDataFolder;
	}

	void TEdgeBrowser::SetUserDataFolder(std::wstring_view Value)
	{
		CheckMutable();
		if (Data_->Options.UserDataFolder == Value)
			return;
		Data_->Options.UserDataFolder = Value;
		if (Data_->Session)
			CreateWebView();
	}

	std::wstring TEdgeBrowser::GetBrowserExecutableFolder() const
	{
		GetContext().CheckThread();
		return Data_->Options.BrowserExecutableFolder;
	}

	void TEdgeBrowser::SetBrowserExecutableFolder(std::wstring_view Value)
	{
		CheckMutable();
		if (Data_->Options.BrowserExecutableFolder == Value)
			return;
		Data_->Options.BrowserExecutableFolder = Value;
		if (Data_->Session)
			CreateWebView();
	}

	double TEdgeBrowser::GetZoomFactor() const
	{
		GetContext().CheckThread();
		return Data_->Session ? Data_->Session->Zoom() : Data_->Options.ZoomFactor;
	}

	void TEdgeBrowser::SetZoomFactor(double Value)
	{
		CheckMutable();
		if (!std::isfinite(Value) || Value <= 0)
			throw std::invalid_argument("ZoomFactor must be finite and positive.");
		if (Data_->Session)
			Data_->Session->SetZoom(Value);
		Data_->Options.ZoomFactor = Value;
	}

	bool TEdgeBrowser::GetDefaultContextMenusEnabled() const
	{
		GetContext().CheckThread();
		return Data_->Options.DefaultContextMenusEnabled;
	}

	void TEdgeBrowser::SetDefaultContextMenusEnabled(bool Value)
	{
		CheckMutable();
		if (Data_->Options.DefaultContextMenusEnabled == Value)
			return;
		Data_->Options.DefaultContextMenusEnabled = Value;
		Data_->Apply();
	}

	bool TEdgeBrowser::GetDevToolsEnabled() const
	{
		GetContext().CheckThread();
		return Data_->Options.DevToolsEnabled;
	}

	void TEdgeBrowser::SetDevToolsEnabled(bool Value)
	{
		CheckMutable();
		if (Data_->Options.DevToolsEnabled == Value)
			return;
		Data_->Options.DevToolsEnabled = Value;
		Data_->Apply();
	}

	bool TEdgeBrowser::GetScriptEnabled() const
	{
		GetContext().CheckThread();
		return Data_->Options.ScriptEnabled;
	}

	void TEdgeBrowser::SetScriptEnabled(bool Value)
	{
		CheckMutable();
		if (Data_->Options.ScriptEnabled == Value)
			return;
		Data_->Options.ScriptEnabled = Value;
		Data_->Apply();
	}

	bool TEdgeBrowser::GetStatusBarEnabled() const
	{
		GetContext().CheckThread();
		return Data_->Options.StatusBarEnabled;
	}

	void TEdgeBrowser::SetStatusBarEnabled(bool Value)
	{
		CheckMutable();
		if (Data_->Options.StatusBarEnabled == Value)
			return;
		Data_->Options.StatusBarEnabled = Value;
		Data_->Apply();
	}

	bool TEdgeBrowser::GetDefaultScriptDialogsEnabled() const
	{
		GetContext().CheckThread();
		return Data_->Options.DefaultScriptDialogsEnabled;
	}

	void TEdgeBrowser::SetDefaultScriptDialogsEnabled(bool Value)
	{
		CheckMutable();
		if (Data_->Options.DefaultScriptDialogsEnabled == Value)
			return;
		Data_->Options.DefaultScriptDialogsEnabled = Value;
		Data_->Apply();
	}

	TEvent<HRESULT>& TEdgeBrowser::GetOnCreateWebViewCompleted()
	{
		return CreateWebViewCompleted_;
	}

	TEvent<TEdgeNavigationStarting&>& TEdgeBrowser::GetOnNavigationStarting()
	{
		return NavigationStarting_;
	}

	TEvent<const TEdgeNavigationResult&>& TEdgeBrowser::GetOnNavigationCompleted()
	{
		return NavigationCompleted_;
	}

	TEvent<const std::wstring&>& TEdgeBrowser::GetOnSourceChanged()
	{
		return SourceChanged_;
	}

	TEvent<const std::wstring&>& TEdgeBrowser::GetOnDocumentTitleChanged()
	{
		return DocumentTitleChanged_;
	}

	TEvent<const TEdgeWebMessage&>& TEdgeBrowser::GetOnWebMessageReceived()
	{
		return WebMessageReceived_;
	}

	TEvent<TEdgeNewWindow&>& TEdgeBrowser::GetOnNewWindowRequested()
	{
		return NewWindowRequested_;
	}

	TEvent<HRESULT, const std::wstring&>& TEdgeBrowser::GetOnExecuteScript()
	{
		return ExecuteScript_;
	}

	TEvent<int>& TEdgeBrowser::GetOnProcessFailed()
	{
		return ProcessFailed_;
	}

	const TClassIdentity& TEdgeBrowser::StaticIdentity()
	{
		static const TClassIdentity Id("TEdgeBrowser", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, false, false, false, false };
				Traits.Layout = { 63, true, true, true, false };
				Traits.TabStop = true;
				Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 300, 150 };
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TEdgeBrowser::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TEdgeBrowser::StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			using C = TEdgeBrowser;
			using D = Detail::TEdgeBrowserData;
			using O = Detail::TEdgeOptions;
			const auto& Layout = GetCustomControlLayoutMetadata();
			auto Props = Layout.Properties;
			auto Defaults = Layout.Defaults;
			Defaults.emplace_back("TabStop", true);
			Props.push_back(D::Property<&O::UserDataFolder, &C::SetUserDataFolder>("UserDataFolder"));
			Defaults.emplace_back("UserDataFolder", std::wstring{});
			Props.push_back(D::Property<&O::BrowserExecutableFolder, &C::SetBrowserExecutableFolder>("BrowserExecutableFolder"));
			Defaults.emplace_back("BrowserExecutableFolder", std::wstring{});
			Props.push_back(D::Property<&O::ZoomFactor, &C::SetZoomFactor>("ZoomFactor")
					.WithCompiledRead("Dcl::TCompiledFormReads::ZoomFactor")
					.WithCompiledWrite(TCompiledFormWrite::Operation)
					.WithWireFormat(TPropertyWireFormat::Number));
			Defaults.emplace_back("ZoomFactor", std::wstring(L"1"));
			Props.push_back(D::Property<&O::DefaultContextMenusEnabled, &C::SetDefaultContextMenusEnabled>("DefaultContextMenusEnabled"));
			Defaults.emplace_back("DefaultContextMenusEnabled", true);
			Props.push_back(D::Property<&O::DevToolsEnabled, &C::SetDevToolsEnabled>("DevToolsEnabled"));
			Defaults.emplace_back("DevToolsEnabled", true);
			Props.push_back(D::Property<&O::ScriptEnabled, &C::SetScriptEnabled>("ScriptEnabled"));
			Defaults.emplace_back("ScriptEnabled", true);
			Props.push_back(D::Property<&O::StatusBarEnabled, &C::SetStatusBarEnabled>("StatusBarEnabled"));
			Defaults.emplace_back("StatusBarEnabled", true);
			Props.push_back(D::Property<&O::DefaultScriptDialogsEnabled, &C::SetDefaultScriptDialogsEnabled>("DefaultScriptDialogsEnabled"));
			Defaults.emplace_back("DefaultScriptDialogsEnabled", true);
			Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 300, 150 } });
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
				{ MakeEvent<C, &C::GetOnHistoryChanged>("OnHistoryChanged", L"The browser reported a history change.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnCreateWebViewCompleted>(
						"OnCreateWebViewCompleted", L"The WebView2 environment and controller finished initialization.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnNavigationStarting>("OnNavigationStarting", L"Inspect or cancel the navigation request.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnNavigationCompleted>(
						"OnNavigationCompleted", L"The navigation finished with a result and web error status.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnSourceChanged>("OnSourceChanged", L"The current page URI changed.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnDocumentTitleChanged>("OnDocumentTitleChanged", L"The current document title changed.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnWebMessageReceived>("OnWebMessageReceived", L"A page sent a message to its host.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnNewWindowRequested>("OnNewWindowRequested", L"Handle a request to open another browser window.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnExecuteScript>("OnExecuteScript", L"A script finished with a result encoded as JSON.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnProcessFailed>("OnProcessFailed", L"A WebView2 process failed.")
						.WithCategory(TPropertyCategory::Behavior) },
				TClassConstruction::Concrete, std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
				std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
		}();
		return Type;
	}
} // namespace Dcl

void Dcl::TCompiledFormWrites::ZoomFactor(TEdgeBrowser& Control, const std::wstring& Value)
{
	Control.SetZoomFactor(Detail::ParseZoom(Value));
}

std::wstring Dcl::TCompiledFormReads::ZoomFactor(const TEdgeBrowser& C)
{
	return Detail::ZoomText(C.GetZoomFactor());
}
