#include "test_support.hpp"
#include "native_fixture.hpp"
#include "visual_styles_images.hpp"
#include "runtime_executable_targets.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_design.hpp>
#include <commctrl.h>
#include <uxtheme.h>
#include <objbase.h>
#include <xmllite.h>
#include <shlwapi.h>
#include <array>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include <thread>

namespace DclTests::VisualStyles
{
	namespace
	{
		using namespace Dcl;

		template<class T>
		struct TRelease
		{
			void operator()(T* Value) const
			{
				if (Value)
					Value->Release();
			}
		};
		template<class T>
		using TComPtr = std::unique_ptr<T, TRelease<T>>;

		void Success(HRESULT Result)
		{
			if (FAILED(Result))
				throw std::runtime_error("Visual-styles XML operation failed.");
		}

		struct TImage
		{
			HMODULE Module;

			explicit TImage(const wchar_t* Path)
				: Module(LoadLibraryExW(Path, nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE))
			{
				if (!Module)
					throw std::system_error(GetLastError(), std::system_category(), "LoadLibraryEx manifest image");
			}

			~TImage()
			{
				if (!FreeLibrary(Module))
					std::terminate();
			}
		};

		struct TManifestResources
		{
			unsigned Names = 0, Languages = 0;
			bool IdOne = true;

			static BOOL CALLBACK Name(HMODULE, LPCWSTR, LPWSTR Name, LONG_PTR Data) noexcept
			{
				auto& Self = *reinterpret_cast<TManifestResources*>(Data);
				++Self.Names;
				Self.IdOne = Self.IdOne && IS_INTRESOURCE(Name) && LOWORD(reinterpret_cast<ULONG_PTR>(Name)) == 1;
				return TRUE;
			}

			static BOOL CALLBACK Language(HMODULE, LPCWSTR, LPCWSTR, WORD, LONG_PTR Data) noexcept
			{
				++reinterpret_cast<TManifestResources*>(Data)->Languages;
				return TRUE;
			}
		};

		void InspectManifest(const TStyleImage& Image, const std::filesystem::path& Work)
		{
			TImage Loaded(Image.Path);
			TManifestResources Resources;
			CHECK(EnumResourceNamesW(Loaded.Module, RT_MANIFEST, TManifestResources::Name, reinterpret_cast<LONG_PTR>(&Resources)));
			CHECK(Resources.Names == 1 && Resources.IdOne);
			CHECK(EnumResourceLanguagesW(
				Loaded.Module, RT_MANIFEST, MAKEINTRESOURCEW(1), TManifestResources::Language, reinterpret_cast<LONG_PTR>(&Resources)));
			CHECK(Resources.Languages == 1);
			const auto Resource = FindResourceW(Loaded.Module, MAKEINTRESOURCEW(1), RT_MANIFEST);
			CHECK(Resource);
			const auto Size = SizeofResource(Loaded.Module, Resource);
			CHECK(Size && Size <= 64 * 1024);
			const auto Handle = LoadResource(Loaded.Module, Resource);
			const auto* Bytes = static_cast<const BYTE*>(LockResource(Handle));
			CHECK(Bytes);
			const auto Path = Work / (std::string(Image.Name) + ".manifest");
			std::ofstream Output(Path, std::ios::binary | std::ios::trunc);
			Output.write(reinterpret_cast<const char*>(Bytes), Size);
			Output.close();
			CHECK(Output);
			TComPtr<IStream> Stream(SHCreateMemStream(Bytes, Size));
			CHECK(Stream);
			IXmlReader* Raw = nullptr;
			Success(CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void**>(&Raw), nullptr));
			TComPtr<IXmlReader> Reader(Raw);
			Success(Reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit));
			Success(Reader->SetInput(Stream.get()));
			unsigned Common = 0, Compatibility = 0, PerMonitorV2 = 0;
			XmlNodeType Type{};
			HRESULT Result;
			while ((Result = Reader->Read(&Type)) == S_OK)
			{
				if (Type != XmlNodeType_Element)
					continue;
				UINT Depth = 0;
				Success(Reader->GetDepth(&Depth));
				CHECK(Depth < 32);
				const wchar_t* Name = nullptr;
				const wchar_t* Namespace = nullptr;
				Success(Reader->GetLocalName(&Name, nullptr));
				Success(Reader->GetNamespaceUri(&Namespace, nullptr));
				const std::wstring Local(Name), Ns(Namespace);
				CHECK(Local != L"dpiAware" && Local != L"longPathAware" && Local != L"activeCodePage" && Local != L"maxversiontested");
				std::map<std::wstring, std::wstring> Attributes;
				auto Attribute = Reader->MoveToFirstAttribute();
				while (Attribute == S_OK)
				{
					const wchar_t* Key = nullptr;
					const wchar_t* Value = nullptr;
					Success(Reader->GetLocalName(&Key, nullptr));
					Success(Reader->GetValue(&Value, nullptr));
					Attributes.emplace(Key, Value);
					Attribute = Reader->MoveToNextAttribute();
				}
				Success(Attribute);
				Success(Reader->MoveToElement());
				if (Local == L"dpiAwareness")
				{
					++PerMonitorV2;
					CHECK(Ns == L"http://schemas.microsoft.com/SMI/2016/WindowsSettings");
					XmlNodeType Content{};
					Success(Reader->Read(&Content));
					CHECK(Content == XmlNodeType_Text);
					const wchar_t* Value = nullptr;
					Success(Reader->GetValue(&Value, nullptr));
					CHECK(std::wstring_view(Value) == L"PerMonitorV2");
					Success(Reader->Read(&Content));
					CHECK(Content == XmlNodeType_EndElement);
				}
				if (Local == L"assemblyIdentity" && Ns == L"urn:schemas-microsoft-com:asm.v1" &&
					Attributes[L"name"] == L"Microsoft.Windows.Common-Controls")
				{
					++Common;
					CHECK(Attributes[L"version"] == L"6.0.0.0" && Attributes[L"type"] == L"win32" && Attributes[L"processorArchitecture"] == L"*" &&
						Attributes[L"language"] == L"*" && Attributes[L"publicKeyToken"] == L"6595b64144ccf1df");
				}
				if (Local == L"supportedOS" && Ns == L"urn:schemas-microsoft-com:compatibility.v1")
				{
					++Compatibility;
					CHECK(Attributes[L"Id"] == L"{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}");
				}
			}
			CHECK(Result == S_FALSE);
			CHECK(Common == 1u);
			CHECK(Compatibility == 1u);
			CHECK(PerMonitorV2 == 1u);
			CHECK(!std::filesystem::exists(std::filesystem::path(Image.Path).wstring() + L".manifest"));
			std::printf("MANIFEST image=%s resources=%u languages=%u common_controls=%u supported_os=%u per_monitor_v2=%u\n", Image.Name,
				Resources.Names, Resources.Languages, Common, Compatibility, PerMonitorV2);
		}

		HMODULE CommonControlsModule()
		{
			HMODULE Module = nullptr;
			CHECK(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(&InitCommonControlsEx), &Module));
			CHECK(Module && Module != GetModuleHandleW(nullptr));
			return Module;
		}

		void MappedVersion()
		{
			const auto Module = CommonControlsModule();
			std::array<wchar_t, 32768> Path{};
			CHECK(GetModuleFileNameW(Module, Path.data(), static_cast<DWORD>(Path.size())));
			CHECK(_wcsicmp(std::filesystem::path(Path.data()).filename().c_str(), L"comctl32.dll") == 0);
			const auto Resource = FindResourceW(Module, MAKEINTRESOURCEW(VS_VERSION_INFO), RT_VERSION);
			CHECK(Resource);
			const auto Size = SizeofResource(Module, Resource);
			CHECK(Size >= 92);
			const auto* Bytes = static_cast<const std::byte*>(LockResource(LoadResource(Module, Resource)));
			CHECK(Bytes);
			WORD Length = 0, ValueLength = 0;
			std::memcpy(&Length, Bytes, sizeof(Length));
			std::memcpy(&ValueLength, Bytes + 2, sizeof(ValueLength));
			CHECK(Length <= Size && ValueLength == sizeof(VS_FIXEDFILEINFO));
			constexpr wchar_t Key[] = L"VS_VERSION_INFO";
			CHECK(std::memcmp(Bytes + 6, Key, sizeof(Key)) == 0);
			constexpr auto Offset = (6 + sizeof(Key) + 3) & ~std::size_t{ 3 };
			CHECK(Offset + sizeof(VS_FIXEDFILEINFO) <= Length);
			VS_FIXEDFILEINFO Version{};
			std::memcpy(&Version, Bytes + Offset, sizeof(Version));
			CHECK(Version.dwSignature == 0xfeef04bd && HIWORD(Version.dwFileVersionMS) == 6);
			std::printf("MAPPED_COMCTL32 path=[%ls] version=%u.%u.%u.%u module=%p\n", Path.data(), HIWORD(Version.dwFileVersionMS),
				LOWORD(Version.dwFileVersionMS), HIWORD(Version.dwFileVersionLS), LOWORD(Version.dwFileVersionLS), Module);
		}

		struct TFixture
		{
			TUiContext Ui;
			TApplication Application{ Ui };
			TComponentPtr<TForm> Form = MakeComponent<TForm>(TConstructionContext(Ui));
			TButton& Button = Form->Create<TButton>();
			TTextEdit& Edit = Form->Create<TTextEdit>();
			TListBox& List = Form->Create<TListBox>();
			TLabel& Text = Form->Create<TLabel>();
			TDesignSurface& Surface = Form->Create<TDesignSurface>();
			TComponentPtr<TForm> Design = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
			TButton& Preview = Design->Create<TButton>();

			TFixture()
			{
				Form->Caption = L"DCL visual styles tests";
				Form->SetGeometry(Dcl::TFormGeometry{ { 70, 70 }, { 820, 600 } });
				Button.Parent = Form.get();
				Button.SetGeometry(Dcl::TChildGeometry{ { 10, 10 }, 120, 30 });
				Button.Caption = L"Button";
				Edit.Parent = Form.get();
				Edit.SetGeometry(Dcl::TChildGeometry{ { 10, 50 }, 240, 30 });
				Edit.Text = L"Edit";
				List.Parent = Form.get();
				List.SetGeometry(Dcl::TChildGeometry{ { 10, 90 }, 240, 100 });
				const std::array<std::wstring_view, 2> Rows{ L"First", L"Second" };
				List.SetItems(Rows, 0);
				Text.Parent = Form.get();
				Text.SetGeometry(Dcl::TChildGeometry{ { 10, 200 }, 240, 30 });
				Text.Caption = L"Static";
				Surface.Parent = Form.get();
				Surface.SetGeometry(Dcl::TChildGeometry{ { 270, 10 }, 500, 480 });
				Design->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 360, 260 } });
				Preview.Parent = Design.get();
				Preview.SetGeometry(Dcl::TChildGeometry{ { 10, 10 }, 120, 30 });
				RealizeHost(*Form, TDesktopPolicy::Hidden);
				Surface.Attach(*Design);
				Surface.RefreshView();
			}

			void CheckStyles()
			{
				CHECK(Detail::TStartupTestAccess::Observe().Calls == 1);
				CHECK(Detail::TStartupTestAccess::Observe().Succeeded);
				MappedVersion();
				const bool Active = IsThemeActive() != FALSE, Themed = IsAppThemed() != FALSE;
				HIGHCONTRASTW High{ sizeof(High) };
				CHECK(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(High), &High, 0));
				std::printf("THEME_SESSION active=%d app_themed=%d properties=%lu high_contrast=%d\n", Active, Themed, GetThemeAppProperties(),
					(High.dwFlags & HCF_HIGHCONTRASTON) != 0);
				for (auto* Control : std::array<TWinControl*, 5>{ &Button, &Edit, &List, &Text, &Preview })
				{
					std::printf("CONTROL_THEME hwnd=%p class=%s theme=%p\n", Control->GetHandle(), Control->GetClassIdentity().GetName().data(),
						GetWindowTheme(Control->GetHandle()));
				}
				if (Active)
				{
					CHECK(Themed);
					CHECK(GetWindowTheme(Button.GetHandle()) && GetWindowTheme(Preview.GetHandle()));
					CHECK(reinterpret_cast<HMODULE>(GetClassLongPtrW(Button.GetHandle(), GCLP_HMODULE)) == CommonControlsModule());
				}
				else
				{
					std::puts("THEME_SESSION_DISABLED: manifest/module verified; visible themed acceptance unverified.");
					CHECK(!Themed);
				}
			}
		};
	}

	int Manifest(const std::filesystem::path& Work)
	{
		Run("embedded visual-styles manifests",
			[&]
			{
				std::set<std::string_view> Inventory, RuntimeTargets;
				for (const auto& Image : StyleImages)
					CHECK(Inventory.insert(Image.Name).second);
				for (const auto* Target : RuntimeExecutableTargets)
					CHECK(RuntimeTargets.insert(Target).second);
				for (const auto Target : RuntimeTargets)
					if (!Inventory.contains(Target))
						std::fprintf(stderr, "MANIFEST_INVENTORY_MISSING target=%.*s\n", static_cast<int>(Target.size()), Target.data());
				for (const auto Target : Inventory)
					if (!RuntimeTargets.contains(Target))
						std::fprintf(stderr, "MANIFEST_INVENTORY_EXTRA target=%.*s\n", static_cast<int>(Target.size()), Target.data());
				CHECK(Inventory == RuntimeTargets);
				std::printf("MANIFEST_INVENTORY images=%zu runtime_executables=%zu exact=%d\n", Inventory.size(), RuntimeTargets.size(),
					Inventory == RuntimeTargets);
				std::filesystem::create_directories(Work);
				for (const auto& Image : StyleImages)
					InspectManifest(Image, Work);
			});
		return Failures ? 1 : 0;
	}

	int Runtime()
	{
		Run("native initialization and themed runtime/design buttons",
			[]
			{
				TFixture F;
				F.CheckStyles();
				const auto State = Detail::TStartupTestAccess::Observe();
				constexpr DWORD ExpectedClasses = ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_COOL_CLASSES | ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES |
					ICC_LISTVIEW_CLASSES | ICC_UPDOWN_CLASS | ICC_PROGRESS_CLASS | ICC_PAGESCROLLER_CLASS | ICC_DATE_CLASSES | ICC_HOTKEY_CLASS |
					ICC_USEREX_CLASSES | ICC_LINK_CLASS | ICC_ANIMATE_CLASS | ICC_INTERNET_CLASSES;
				CHECK(State.Classes == ExpectedClasses);
			});
		return Failures ? 1 : 0;
	}

	int Recreation()
	{
		Run("themed recreation and once-per-process initialization",
			[]
			{
				TFixture F;
				F.Surface.Detach();
				F.Form->ReleaseHandle();
				CHECK(!F.Button.HandleAllocated() && !F.Preview.HandleAllocated());
				RealizeHost(*F.Form, TDesktopPolicy::Hidden);
				F.Surface.Attach(*F.Design);
				F.Surface.RefreshView();
				F.CheckStyles();
				bool SuccessOnOtherThread = false;
				std::exception_ptr ThreadError;
				std::thread Other(
					[&]
					{
						try
						{
							TUiContext Ui;
							auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
							Form->Visible = false;
							Form->Realize();
							SuccessOnOtherThread = Detail::TStartupTestAccess::Observe().Calls == 1;
						}
						catch (...)
						{
							ThreadError = std::current_exception();
						}
					});
				Other.join();
				if (ThreadError)
					std::rethrow_exception(ThreadError);
				CHECK(SuccessOnOtherThread);
				CHECK(Detail::TStartupTestAccess::Observe().Calls == 1);
			});
		return Failures ? 1 : 0;
	}
}
