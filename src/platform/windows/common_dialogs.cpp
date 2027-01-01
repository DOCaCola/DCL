#include "native_icon_asset.hpp"
#include "color_mode.hpp"
#include "common_dialog_native.hpp"
#include "common_dialog_api.hpp"
#include "question_test_access.hpp"
#include "../../core/presentation_values.hpp"
#include "owned_forms_access.hpp"
#include "native_color.hpp"
#include "native_font.hpp"
#include "printer_access.hpp"
#include <dcl/windows_metadata_rows.hpp>
#include <shobjidl.h>
#include <wrl/client.h>
#include <system_error>
#include <limits>

namespace Dcl
{
#include "prepared_stored_field.inc"

	namespace
	{
		template<std::int64_t Min, std::int64_t Max>
		void ValidateDialogNumber(const TPropertyValue& V)
		{
			const auto Value = std::get<std::int64_t>(V);
			if (Value < Min || Value > Max)
				throw std::out_of_range("Dialog property outside its supported range.");
		}
	} // namespace
} // namespace Dcl

#include "common_dialog_metadata.inc"

namespace Dcl::Detail
{
	namespace
	{
		constexpr wchar_t ContextKey[] = L"DCL.CommonDialog.Context";

		void CheckNative(BOOL Accepted, const char* Operation)
		{
			if (!Accepted)
				if (const DWORD Code = Detail::CommonDialogApi().ExtendedError())
					throw std::system_error(Code, std::system_category(), Operation);
		}

		DWORD Flags(std::int64_t Value, DWORD Allowed)
		{
			if (Value & ~static_cast<std::int64_t>(Allowed))
				throw std::invalid_argument("Unsupported native dialog option.");
			return static_cast<DWORD>(Value);
		}

		constexpr wchar_t DialogOwnerKey[] = L"Dcl.CommonDialog.Owner";
		constexpr wchar_t TaskDialogKey[] = L"Dcl.CommonDialog.Task";
	} // namespace

	void RefreshCommonDialogColors(HWND Owner)
	{
		EnumThreadWindows(
			GetCurrentThreadId(),
			[](HWND W, LPARAM Parent) -> BOOL
			{
				if (GetPropW(W, DialogOwnerKey) == reinterpret_cast<HWND>(Parent))
				{
					ApplyWindowTreeColorMode(W, true);
					if (GetPropW(W, TaskDialogKey))
						ApplyTaskDialogTheme(W);
					RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
				}
				return TRUE;
			},
			reinterpret_cast<LPARAM>(Owner));
	}

	void TDialogAccess::Shown(HWND W)
	{
		SetPropW(W, DialogOwnerKey, Owner.Get()->GetHandle());
		if (DarkModeEnabled())
			ApplyWindowTreeColorMode(W);
		Window = W;
		Dialog.Get()->Window_ = W;
		Dialog.Get()->GetOnShow().Invoke();
	}

	void TDialogAccess::Closed()
	{
		Window = nullptr;
		if (Dialog)
		{
			Dialog.Get()->Window_ = nullptr;
			Dialog.Get()->GetOnClose().Invoke();
		}
	}

	DWORD TDialogAccess::FileFlags(const TOpenDialog& D)
	{
		constexpr DWORD Allowed = OFN_READONLY | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_SHOWHELP | OFN_NOVALIDATE |
			OFN_ALLOWMULTISELECT | OFN_EXTENSIONDIFFERENT | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_CREATEPROMPT | OFN_SHAREAWARE |
			OFN_NOREADONLYRETURN | OFN_NOTESTFILECREATE | OFN_NODEREFERENCELINKS | OFN_ENABLESIZING | OFN_DONTADDTORECENT | OFN_FORCESHOWHIDDEN |
			OFN_NONETWORKBUTTON;
		auto Result = Flags(D.Options, Allowed) | OFN_EXPLORER | OFN_ENABLEHOOK;
		if (D.OnIncludeItem_.GetBindingKind() != TEventBindingKind::Empty)
			Result |= OFN_ENABLEINCLUDENOTIFY;
		return Result;
	}

	TStringList TDialogAccess::FileNames(std::span<const wchar_t> Buffer, bool Multiple)
	{
		std::vector<std::wstring> Names;
		while (!Buffer.empty() && Buffer.front())
		{
			const auto End = std::ranges::find(Buffer, L'\0');
			if (End == Buffer.end())
				throw std::invalid_argument("Unterminated file dialog result.");
			Names.emplace_back(Buffer.data(), End - Buffer.begin());
			Buffer = Buffer.subspan(Names.back().size() + 1);
			if (!Multiple)
				break;
		}
		if (Names.size() > 1)
		{
			const std::filesystem::path Dir = Names.front();
			Names.erase(Names.begin());
			for (auto& Name : Names)
				Name = (Dir / Name).native();
		}
		return TStringList(std::vector<std::wstring_view>(Names.begin(), Names.end()));
	}

	void TDialogAccess::PreviewFile(HWND Parent)
	{
		std::array<wchar_t, 32768> Path{};
		const auto Length = SendMessageW(Parent, CDM_GETFILEPATH, Path.size(), reinterpret_cast<LPARAM>(Path.data()));
		if (Length <= 0 || static_cast<std::size_t>(Length) > Path.size())
			Path[0] = 0;
		RECT Bounds{};
		GetClientRect(Extra, &Bounds);
		const auto Thumbnail = [](const wchar_t* FileName, SIZE Pixels) -> HBITMAP
		{
			Microsoft::WRL::ComPtr<IShellItemImageFactory> Image;
			HBITMAP Bitmap = nullptr;
			if (SUCCEEDED(SHCreateItemFromParsingName(FileName, nullptr, IID_PPV_ARGS(&Image))))
				Image->GetImage(Pixels, SIIGBF_THUMBNAILONLY, &Bitmap);
			return Bitmap;
		};
		if (Preview.Select(Path.data(), { Bounds.right, Bounds.bottom }, GetDpiForWindow(Extra), Thumbnail))
			InvalidateRect(Extra, nullptr, FALSE);
	}

	UINT_PTR CALLBACK TDialogAccess::FileHook(HWND Hook, UINT Message, WPARAM, LPARAM Data)
	{
		if (Message == WM_INITDIALOG)
		{
			auto& S = *reinterpret_cast<TDialogAccess*>(reinterpret_cast<OPENFILENAMEW*>(Data)->lCustData);
			SetPropW(Hook, ContextKey, &S);
			return S.Callback(
				[&]() -> LRESULT
				{
					const auto Add = [&](const wchar_t* Class, const wchar_t* Caption, DWORD Style, RECT Bounds)
					{
						MapDialogRect(Hook, &Bounds);
						auto Child = CreateWindowExW(0, Class, Caption, WS_CHILD | WS_VISIBLE | Style, Bounds.left, Bounds.top,
							Bounds.right - Bounds.left, Bounds.bottom - Bounds.top, Hook, nullptr, GetModuleHandleW(nullptr), nullptr);
						if (!Child)
							throw std::system_error(GetLastError(), std::system_category(), "Create file dialog accessory");
						SendMessageW(Child, WM_SETFONT, SendMessageW(GetParent(Hook), WM_GETFONT, 0, 0), FALSE);
						return Child;
					};
					if (S.Picture)
					{
						S.Extra = Add(L"STATIC", nullptr, SS_OWNERDRAW, { 3, 2, 137, 70 });
					}
					else if (auto* Text = S.Encoding.Get())
					{
						Add(L"STATIC", L"&Encoding", 0, { 3, 5, 48, 19 });
						S.Extra = Add(WC_COMBOBOXW, nullptr, WS_TABSTOP | CBS_DROPDOWNLIST, { 50, 2, 164, 82 });
						for (const auto& Name : Text->GetEncodings().GetValues())
							SendMessageW(S.Extra, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Name.c_str()));
						SendMessageW(S.Extra, CB_SETCURSEL, Text->EncodingIndex, 0);
					}
					return 0;
				});
		}
		auto* S = static_cast<TDialogAccess*>(GetPropW(Hook, ContextKey));
		if (S && Message == WM_DRAWITEM)
		{
			const auto& Item = *reinterpret_cast<DRAWITEMSTRUCT*>(Data);
			if (Item.hwndItem != S->Extra)
				return FALSE;
			FillRect(Item.hDC, &Item.rcItem, ::Dcl::SystemColorBrush(COLOR_WINDOW));
			if (S->Preview.Get())
			{
				BITMAP Bitmap{};
				GetObjectW(S->Preview.Get(), sizeof(Bitmap), &Bitmap);
				const HDC Source = CreateCompatibleDC(Item.hDC);
				const auto Previous = SelectObject(Source, S->Preview.Get());
				BitBlt(Item.hDC, (Item.rcItem.right - Bitmap.bmWidth) / 2, (Item.rcItem.bottom - Bitmap.bmHeight) / 2, Bitmap.bmWidth,
					Bitmap.bmHeight, Source, 0, 0, SRCCOPY);
				SelectObject(Source, Previous);
				DeleteDC(Source);
			}
			return TRUE;
		}
		if (!S || Message != WM_NOTIFY)
			return 0;
		const auto Code = reinterpret_cast<const NMHDR*>(Data)->code;
		return S->Callback(
			[&]() -> LRESULT
			{
				auto& D = static_cast<TOpenDialog&>(*S->Dialog.Get());
				switch (Code)
				{
					case CDN_INITDONE:
						S->Shown(GetParent(Hook));
						break;
					case CDN_INCLUDEITEM:
					{
						const auto& N = *reinterpret_cast<const OFNOTIFYEXW*>(Data);
						if (!N.pidl || D.GetOnIncludeItem().GetBindingKind() == TEventBindingKind::Empty)
							return TRUE;
						Microsoft::WRL::ComPtr<IShellItem> Item;
						const auto Result = SHCreateItemWithParent(
							nullptr, static_cast<IShellFolder*>(N.psf), static_cast<PCUITEMID_CHILD>(N.pidl), IID_PPV_ARGS(&Item));
						if (FAILED(Result))
							throw std::system_error(Result, std::system_category(), "Resolve file dialog item");
						bool Include = true;
						D.GetOnIncludeItem().Invoke(*Item.Get(), Include);
						return Include;
					}
					case CDN_FOLDERCHANGE:
						D.GetOnFolderChange().Invoke();
						break;
					case CDN_TYPECHANGE:
						D.FilterIndex = reinterpret_cast<const OFNOTIFYW*>(Data)->lpOFN->nFilterIndex;
						D.GetOnTypeChange().Invoke();
						break;
					case CDN_SELCHANGE:
						if (S->Picture)
							S->PreviewFile(GetParent(Hook));
						D.GetOnSelectionChange().Invoke();
						break;
					case CDN_FILEOK:
					{
						const auto& P = *reinterpret_cast<const OFNOTIFYW*>(Data)->lpOFN;
						D.Files_ = FileNames(std::span<const wchar_t>(P.lpstrFile, P.nMaxFile), (P.Flags & OFN_ALLOWMULTISELECT) != 0);
						D.FileName = std::wstring(D.Files_.GetItem(0));
						bool Allow = true;
						D.GetOnCanClose().Invoke(Allow);
						if (!Allow)
						{
							SetWindowLongPtrW(Hook, DWLP_MSGRESULT, TRUE);
							return TRUE;
						}
						if (auto* T = S->Encoding.Get(); T && S->Extra)
						{
							const auto Index = SendMessageW(S->Extra, CB_GETCURSEL, 0, 0);
							if (Index != CB_ERR)
								T->EncodingIndex = Index;
						}
						break;
					}
				}
				return 0;
			});
	}

	bool TDialogAccess::File(TOpenPictureDialog& D, bool Save)
	{
		Picture = true;
		return File(static_cast<TOpenDialog&>(D), Save);
	}

	bool TDialogAccess::File(TOpenTextFileDialog& D, bool Save)
	{
		if (D.ShowEncodingList)
			Encoding = TComponentRef<TOpenTextFileDialog>(D);
		return File(static_cast<TOpenDialog&>(D), Save);
	}

	bool TDialogAccess::File(TOpenDialog& D, bool Save)
	{
		const auto Title = D.GetTitle(), Dir = D.GetInitialFolder(), Ext = D.GetDefaultExtension();
		auto Filter = D.GetFilter();
		if (!Filter.empty() && std::ranges::count(Filter, L'|') % 2 != 1)
			throw std::invalid_argument("File filter needs caption and pattern pairs.");
		std::ranges::replace(Filter, L'|', L'\0');
		Filter.push_back(L'\0');
		std::vector<wchar_t> Buffer(std::max<std::size_t>(65536, D.GetFileName().size() + 2));
		std::ranges::copy(D.GetFileName(), Buffer.begin());
		OPENFILENAMEW P{ sizeof(P) };
		P.hwndOwner = Owner.Get()->GetHandle();
		P.Flags = FileFlags(D);
		P.lpstrTitle = Title.empty() ? nullptr : Title.c_str();
		P.lpstrInitialDir = Dir.empty() ? nullptr : Dir.c_str();
		P.lpstrDefExt = Ext.empty() ? nullptr : Ext.c_str();
		P.lpstrFilter = Filter.size() > 1 ? Filter.c_str() : nullptr;
		P.nFilterIndex = static_cast<DWORD>(D.FilterIndex);
		P.lpstrFile = Buffer.data();
		P.nMaxFile = static_cast<DWORD>(Buffer.size());
		P.lCustData = reinterpret_cast<LPARAM>(this);
		P.lpfnHook = FileHook;

		struct alignas(DWORD) TTemplate
		{
			DLGTEMPLATE Dialog;
			WORD Menu, Class, Title;
		};

		std::unique_ptr<void, decltype(&GlobalFree)> Memory(nullptr, GlobalFree);
		if (Picture || Encoding)
		{
			Memory.reset(GlobalAlloc(GPTR, sizeof(TTemplate)));
			if (!Memory)
				throw std::bad_alloc();
			auto& Template = *static_cast<TTemplate*>(Memory.get());
			Template.Dialog.style = WS_CHILD | DS_CONTROL | WS_CLIPSIBLINGS;
			Template.Dialog.cx = 170;
			Template.Dialog.cy = Picture ? 75 : 24;
			P.Flags |= OFN_ENABLETEMPLATEHANDLE;
			P.hInstance = reinterpret_cast<HINSTANCE>(&Template);
		}
		const BOOL Accept = Save ? Detail::CommonDialogApi().SaveFile(&P) : Detail::CommonDialogApi().OpenFile(&P);
		CheckNative(Accept, "File dialog");
		if (!Dialog || !Accept)
			return false;
		D.Files_ = FileNames(Buffer, (P.Flags & OFN_ALLOWMULTISELECT) != 0);
		D.FileName = std::wstring(D.Files_.GetItem(0));
		D.FilterIndex = P.nFilterIndex;
		return true;
	}

	namespace
	{
		COLORREF SelectedDialogColor(const TColorValue& Value)
		{
			const auto Color = std::holds_alternative<TParentColor>(Value) ? TColorValue(TSystemColor::WindowText) : Value;
			return ResolveNativeColorToken(Color, ReadNativeColorEnvironment());
		}

		TRgbColor DialogColor(COLORREF Value)
		{
			return { GetRValue(Value), GetGValue(Value), GetBValue(Value) };
		}

		// The common font chooser owner-draws its five combo boxes. Keep the font
		// and style previews and the actual color swatch in the displayed choice.
		bool DrawFontChoice(HWND Dialog, const DRAWITEMSTRUCT& Item)
		{
			if (Item.CtlType != ODT_COMBOBOX || Item.CtlID < cmb1 || Item.CtlID > cmb5)
				return false;
			const bool Selected = (Item.itemState & ODS_SELECTED) != 0;
			FillRect(Item.hDC, &Item.rcItem, SystemColorBrush(Selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
			const auto Length = SendMessageW(Item.hwndItem, CB_GETLBTEXTLEN, Item.itemID, 0);
			if (Length == CB_ERR)
				return true;
			std::wstring Text(static_cast<size_t>(Length) + 1, wchar_t{});
			SendMessageW(Item.hwndItem, CB_GETLBTEXT, Item.itemID, reinterpret_cast<LPARAM>(Text.data()));
			const int State = SaveDC(Item.hDC);
			RECT R = Item.rcItem;
			const int Gap = MulDiv(3, GetDpiForWindow(Dialog), 96);
			R.left += Gap;
			const auto DefaultFont = reinterpret_cast<HFONT>(SendMessageW(Item.hwndItem, WM_GETFONT, 0, 0));
			if (DefaultFont)
				SelectObject(Item.hDC, DefaultFont);
			HFONT PreviewFont{};
			if (Item.CtlID == cmb1 || Item.CtlID == cmb2)
			{
				LOGFONTW Font{};
				GetObjectW(GetCurrentObject(Item.hDC, OBJ_FONT), sizeof(Font), &Font);
				if (Item.CtlID == cmb1)
				{
					wcsncpy_s(Font.lfFaceName, Text.c_str(), _TRUNCATE);
				}
				else
				{
					GetDlgItemTextW(Dialog, cmb1, Font.lfFaceName, LF_FACESIZE);

					struct TStyle
					{
						std::wstring_view Name;
						LOGFONTW& Font;
					} Style{ std::wstring_view(Text.c_str()), Font };

					// Font style names and simulated styles are localized by the font mapper.
					EnumFontFamiliesExW(
						Item.hDC, &Font,
						[](const LOGFONTW* Entry, const TEXTMETRICW*, DWORD, LPARAM Value) -> int
						{
							auto& S = *reinterpret_cast<TStyle*>(Value);
							if (S.Name != reinterpret_cast<const ENUMLOGFONTEXW*>(Entry)->elfStyle)
								return 1;
							S.Font.lfWeight = Entry->lfWeight;
							S.Font.lfItalic = Entry->lfItalic;
							return 0;
						},
						reinterpret_cast<LPARAM>(&Style), 0);
				}
				PreviewFont = CreateFontIndirectW(&Font);
				if (PreviewFont)
					SelectObject(Item.hDC, PreviewFont);
			}
			else if (Item.CtlID == cmb4)
			{
				RECT Swatch{ R.left, R.top + 1, R.left + MulDiv(24, GetDpiForWindow(Dialog), 96), R.bottom - 1 };
				FrameRect(Item.hDC, &Swatch, SystemColorBrush(COLOR_3DSHADOW));
				InflateRect(&Swatch, -1, -1);
				SetDCBrushColor(Item.hDC, static_cast<COLORREF>(SendMessageW(Item.hwndItem, CB_GETITEMDATA, Item.itemID, 0)));
				FillRect(Item.hDC, &Swatch, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				R.left = Swatch.right + Gap;
			}
			SetTextColor(Item.hDC, SystemColor(Selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
			SetBkMode(Item.hDC, TRANSPARENT);
			DrawTextW(Item.hDC, Text.c_str(), static_cast<int>(Length), &R, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			if ((Item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS)
				DrawFocusRect(Item.hDC, &Item.rcItem);
			RestoreDC(Item.hDC, State);
			if (PreviewFont)
				DeleteObject(PreviewFont);
			return true;
		}

		TExplicitFont DialogFont(const LOGFONTW& Value, int Points64)
		{
			return { Value.lfFaceName, Points64, static_cast<int>(Value.lfWeight), Value.lfItalic != 0, Value.lfUnderline != 0,
				Value.lfStrikeOut != 0 };
		}
	} // namespace

	template<class T>
	UINT_PTR CALLBACK TDialogAccess::Hook(HWND W, UINT M, WPARAM A, LPARAM L)
	{
		if (M == WM_INITDIALOG)
		{
			auto* S = reinterpret_cast<TDialogAccess*>(reinterpret_cast<T*>(L)->lCustData);
			SetPropW(W, ContextKey, S);
			return S->Callback(
				[&]() -> LRESULT
				{
					S->Shown(W);
					return 0;
				});
		}
		if constexpr (std::is_same_v<T, CHOOSEFONTW>)
		{
			if (M == WM_DRAWITEM && DarkModeEnabled())
			{
				auto* S = static_cast<TDialogAccess*>(GetPropW(W, ContextKey));
				if (S)
					return S->Callback(
						[&]() -> LRESULT
						{
							return DrawFontChoice(W, *reinterpret_cast<DRAWITEMSTRUCT*>(L));
						});
			}
			if (M == WM_COMMAND && LOWORD(A) == psh3)
			{
				auto* S = static_cast<TDialogAccess*>(GetPropW(W, ContextKey));
				if (S)
					return S->Callback(
						[&]() -> LRESULT
						{
							LOGFONTW Log{};
							SendMessageW(W, WM_CHOOSEFONT_GETLOGFONT, 0, reinterpret_cast<LPARAM>(&Log));
							auto& D = static_cast<TFontDialog&>(*S->Dialog.Get());
							D.Font = DialogFont(Log, MulDiv(-Log.lfHeight, 72 * 64, GetDpiForWindow(W)));
							auto Colors = GetDlgItem(W, cmb4);
							const auto Index = SendMessageW(Colors, CB_GETCURSEL, 0, 0);
							if (Index != CB_ERR)
								D.FontColor = DialogColor(static_cast<COLORREF>(SendMessageW(Colors, CB_GETITEMDATA, Index, 0)));
							D.GetOnApply().Invoke();
							return TRUE;
						});
			}
		}
		return 0;
	}

	bool TDialogAccess::Font(TFontDialog& D)
	{
		const HWND Parent = Owner.Get()->GetHandle();
		auto Log = ProjectNativeFont(
			std::holds_alternative<TParentFont>(D.GetFont()) ? TFontValue(TSystemMessageFont{}) : D.GetFont(), TDpi(GetDpiForWindow(Parent)));
		CHOOSEFONTW P{ sizeof(P) };
		P.hwndOwner = Parent;
		P.lpLogFont = &Log;
		P.rgbColors = SelectedDialogColor(D.GetFontColor());
		P.Flags = Flags(D.Options,
					  CF_EFFECTS | CF_APPLY | CF_ANSIONLY | CF_FIXEDPITCHONLY | CF_FORCEFONTEXIST | CF_NOSIMULATIONS | CF_SCALABLEONLY | CF_TTONLY |
						  CF_NOVERTFONTS | CF_NOSCRIPTSEL | CF_SCRIPTSONLY | CF_SHOWHELP | CF_LIMITSIZE | CF_WYSIWYG | CF_SCREENFONTS) |
			CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_ENABLEHOOK;
		P.nSizeMin = static_cast<int>(D.MinFontSize);
		P.nSizeMax = static_cast<int>(D.MaxFontSize);
		if (P.nSizeMin || P.nSizeMax)
			P.Flags |= CF_LIMITSIZE;
		P.lpfnHook = Hook<CHOOSEFONTW>;
		P.lCustData = reinterpret_cast<LPARAM>(this);
		const auto Accept = Detail::CommonDialogApi().Font(&P);
		CheckNative(Accept, "ChooseFont");
		if (!Accept || !Dialog)
			return false;
		D.Font = DialogFont(Log, MulDiv(P.iPointSize, 64, 10));
		D.FontColor = DialogColor(P.rgbColors);
		return true;
	}

	bool TDialogAccess::Color(TColorDialog& D)
	{
		CHOOSECOLORW P{ sizeof(P) };
		P.hwndOwner = Owner.Get()->GetHandle();
		P.rgbResult = SelectedDialogColor(D.GetColor());
		auto Custom = D.CustomColors;
		P.lpCustColors = Custom.data();
		P.Flags = Flags(D.Options, CC_FULLOPEN | CC_PREVENTFULLOPEN | CC_SHOWHELP | CC_SOLIDCOLOR | CC_ANYCOLOR) | CC_RGBINIT | CC_ENABLEHOOK;
		P.lpfnHook = Hook<CHOOSECOLORW>;
		P.lCustData = reinterpret_cast<LPARAM>(this);
		const auto Accept = Detail::CommonDialogApi().Color(&P);
		CheckNative(Accept, "ChooseColor");
		if (!Accept || !Dialog)
			return false;
		D.Color = DialogColor(P.rgbResult);
		D.CustomColors = Custom;
		return true;
	}

	namespace
	{
		struct TLockedGlobal
		{
			HGLOBAL Handle;
			void* Data;

			explicit TLockedGlobal(HGLOBAL H)
				: Handle(H)
				, Data(GlobalLock(H))
			{
				if (!Data)
					throw std::system_error(GetLastError(), std::system_category(), "Lock printer settings");
			}

			~TLockedGlobal()
			{
				GlobalUnlock(Handle);
			}
		};

		template<class T>
		struct TPrinterHandles
		{
			T& Params;

			explicit TPrinterHandles(T& P)
				: Params(P)
			{
			}

			~TPrinterHandles()
			{
				GlobalFree(Params.hDevMode);
				GlobalFree(Params.hDevNames);
			}

			void Load()
			{
				auto Bytes = TPrinterAccess::Mode(Printer());
				auto Device = TPrinterAccess::Device(Printer());
				Params.hDevMode = GlobalAlloc(GHND, Bytes.size());
				const auto Header = sizeof(DEVNAMES) / sizeof(wchar_t);
				Params.hDevNames = GlobalAlloc(GHND, sizeof(DEVNAMES) + (Device.size() + 2) * sizeof(wchar_t));
				TLockedGlobal Mode(Params.hDevMode), Names(Params.hDevNames);
				std::memcpy(Mode.Data, Bytes.data(), Bytes.size());
				auto* N = static_cast<DEVNAMES*>(Names.Data);
				N->wDeviceOffset = static_cast<WORD>(Header);
				N->wDriverOffset = N->wOutputOffset = static_cast<WORD>(Header + Device.size() + 1);
				std::ranges::copy(Device, static_cast<wchar_t*>(Names.Data) + Header);
			}

			void Apply()
			{
				TLockedGlobal Mode(Params.hDevMode), Names(Params.hDevNames);
				const auto Offset = static_cast<DEVNAMES*>(Names.Data)->wDeviceOffset;
				TPrinterAccess::Select(Printer(), static_cast<wchar_t*>(Names.Data) + Offset, *static_cast<DEVMODEW*>(Mode.Data));
			}
		};
	} // namespace

	bool TDialogAccess::Print(TPrintDialog* D)
	{
		PRINTDLGW P{ sizeof(P) };
		TPrinterHandles Handles(P);
		Handles.Load();
		P.hwndOwner = Owner.Get()->GetHandle();
		P.lCustData = reinterpret_cast<LPARAM>(this);
		if (D)
		{
			P.Flags = Flags(D->Options,
						  PD_SELECTION | PD_PAGENUMS | PD_NOSELECTION | PD_NOPAGENUMS | PD_COLLATE | PD_PRINTTOFILE | PD_DISABLEPRINTTOFILE |
							  PD_HIDEPRINTTOFILE | PD_SHOWHELP | PD_NOWARNING | PD_USEDEVMODECOPIESANDCOLLATE) |
				PD_ENABLEPRINTHOOK;
			P.lpfnPrintHook = Hook<PRINTDLGW>;
			P.nFromPage = static_cast<WORD>(D->FromPage);
			P.nToPage = static_cast<WORD>(D->ToPage);
			P.nMinPage = static_cast<WORD>(D->MinPage);
			P.nMaxPage = static_cast<WORD>(D->MaxPage);
			P.nCopies = static_cast<WORD>(D->Copies);
		}
		else
		{
			P.Flags = PD_PRINTSETUP | PD_ENABLESETUPHOOK;
			P.lpfnSetupHook = Hook<PRINTDLGW>;
		}
		const auto Accept = Detail::CommonDialogApi().Print(&P);
		CheckNative(Accept, "PrintDlg");
		if (!Accept || !Dialog)
			return false;
		Handles.Apply();
		if (D)
		{
			D->Options = P.Flags & ~PD_ENABLEPRINTHOOK;
			D->Copies = P.nCopies;
			D->FromPage = P.nFromPage;
			D->ToPage = P.nToPage;
		}
		return true;
	}

	bool TDialogAccess::Page(TPageSetupDialog& D)
	{
		PAGESETUPDLGW P{ sizeof(P) };
		TPrinterHandles Handles(P);
		Handles.Load();
		P.hwndOwner = Owner.Get()->GetHandle();
		P.lCustData = reinterpret_cast<LPARAM>(this);
		P.Flags = Flags(D.Options,
					  PSD_INTHOUSANDTHSOFINCHES | PSD_INHUNDREDTHSOFMILLIMETERS | PSD_DISABLEMARGINS | PSD_DISABLEORIENTATION | PSD_DISABLEPAPER |
						  PSD_DISABLEPRINTER | PSD_SHOWHELP | PSD_NOWARNING) |
			PSD_ENABLEPAGESETUPHOOK | PSD_MARGINS;
		P.lpfnPageSetupHook = Hook<PAGESETUPDLGW>;
		P.rtMargin = { static_cast<LONG>(D.MarginLeft), static_cast<LONG>(D.MarginTop), static_cast<LONG>(D.MarginRight),
			static_cast<LONG>(D.MarginBottom) };
		const auto Accept = Detail::CommonDialogApi().PageSetup(&P);
		CheckNative(Accept, "PageSetupDlg");
		if (!Accept || !Dialog)
			return false;
		Handles.Apply();
		D.MarginLeft = P.rtMargin.left;
		D.MarginTop = P.rtMargin.top;
		D.MarginRight = P.rtMargin.right;
		D.MarginBottom = P.rtMargin.bottom;
		D.PageWidth = P.ptPaperSize.x;
		D.PageHeight = P.ptPaperSize.y;
		return true;
	}

#include "task_dialog.inc"
} // namespace Dcl::Detail

namespace Dcl::Detail
{
	namespace
	{
		constexpr wchar_t FindWindowKey[] = L"DCL.ModelessFind";

		UINT FindMessage()
		{
			static const UINT Id = RegisterWindowMessageW(FINDMSGSTRINGW);
			if (!Id)
				throw std::system_error(GetLastError(), std::system_category(), "Register find message");
			return Id;
		}
	} // namespace

	TFindWindow::TFindWindow(TFindDialog& D, TForm& F)
		: Access(D, F)
		, Parent(F.GetHandle())
		, Message(FindMessage())
	{
	}

	TFindWindow::~TFindWindow()
	{
		if (Parent)
			RemoveWindowSubclass(Parent, OwnerProc, reinterpret_cast<UINT_PTR>(this));
	}

	void TFindWindow::Attach()
	{
		if (!SetWindowSubclass(Parent, OwnerProc, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)))
			throw std::system_error(GetLastError(), std::system_category(), "Subclass find dialog owner");
	}

	LRESULT CALLBACK TFindWindow::OwnerProc(HWND W, UINT M, WPARAM A, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
	{
		auto* Receiver = reinterpret_cast<TFindWindow*>(Data);
		if (M != WM_NCDESTROY && M != Receiver->Message)
			return DefSubclassProc(W, M, A, L);
		auto S = Receiver->shared_from_this();
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, OwnerProc, Id);
			S->Parent = nullptr;
		}
		if (M != S->Message || L != reinterpret_cast<LPARAM>(&S->Native))
			return DefSubclassProc(W, M, A, L);
		try
		{
			if (auto* D = static_cast<TFindDialog*>(S->Access.Dialog.Get()))
			{
				TDispatchScope Scope(D->GetContext());
				if (S->Native.Flags & FR_DIALOGTERM)
				{
					RemovePropW(S->Window, FindWindowKey);
					S->Window = nullptr;
					S->Access.Closed();
				}
				else
				{
					constexpr DWORD State = FR_DOWN | FR_WHOLEWORD | FR_MATCHCASE | FR_FINDNEXT | FR_REPLACE | FR_REPLACEALL;
					D->Options = (D->Options & ~State) | (S->Native.Flags & State);
					D->FindText = S->Native.lpstrFindWhat;
					D->NotifyFind(S->Native);
				}
			}
		}
		catch (...)
		{
			if (S->Access.Owner)
				TFormAccess::Report(*S->Access.Owner.Get(), std::current_exception());
		}
		return 0;
	}

	bool TDialogAccess::Find(TFindDialog& D, const std::wstring* Replacement)
	{
		if (D.Find_ && D.Find_->Window)
			return true;
		auto S = std::make_shared<TFindWindow>(D, *Owner.Get());
		auto& P = S->Native;
		P.Flags = Flags(D.Options,
					  FR_DOWN | FR_WHOLEWORD | FR_MATCHCASE | FR_FINDNEXT | FR_REPLACE | FR_REPLACEALL | FR_SHOWHELP | FR_NOUPDOWN | FR_NOMATCHCASE |
						  FR_NOWHOLEWORD | FR_HIDEUPDOWN | FR_HIDEMATCHCASE | FR_HIDEWHOLEWORD) &
			~(FR_FINDNEXT | FR_REPLACE | FR_REPLACEALL);
		P.hwndOwner = S->Parent;
		auto Fill = [](auto& Buffer, const std::wstring& Text)
		{
			if (Text.size() >= Buffer.size())
				throw std::length_error("Find dialog text exceeds its native buffer.");
			std::ranges::copy(Text, Buffer.begin());
		};
		Fill(S->Search, D.GetFindText());
		P.lpstrFindWhat = S->Search.data();
		P.wFindWhatLen = static_cast<WORD>(S->Search.size());
		if (Replacement)
		{
			Fill(S->Replace, *Replacement);
			P.lpstrReplaceWith = S->Replace.data();
			P.wReplaceWithLen = static_cast<WORD>(S->Replace.size());
		}
		S->Attach();
		S->Window = Replacement ? Detail::CommonDialogApi().Replace(&P) : Detail::CommonDialogApi().Find(&P);
		if (!S->Window)
		{
			CheckNative(FALSE, "Find/replace dialog");
			return false;
		}
		D.Find_ = S;
		if (!SetPropW(S->Window, FindWindowKey, S.get()))
		{
			const auto Code = GetLastError();
			DestroyWindow(S->Window);
			throw std::system_error(Code, std::system_category(), "Register modeless find window");
		}
		try
		{
			S->Access.Shown(S->Window);
		}
		catch (...)
		{
			if (S->Window)
				DestroyWindow(S->Window);
			throw;
		}
		return true;
	}

	bool RouteFindDialogMessage(MSG& M)
	{
		HWND Root = M.hwnd ? GetAncestor(M.hwnd, GA_ROOT) : nullptr;
		auto* State = static_cast<TFindWindow*>(GetPropW(Root, FindWindowKey));
		if (!State)
			return false;
		if (!IsWindowEnabled(Root))
			return true;
		auto Keep = State->shared_from_this();
		if (!IsDialogMessageW(Root, &M))
		{
			TranslateMessage(&M);
			DispatchMessageW(&M);
		}
		return true;
	}
} // namespace Dcl::Detail

namespace Dcl
{
	void TFindDialog::CloseDialog()
	{
		GetContext().CheckThread();
		auto S = Find_;
		if (S && S->Window)
			SendMessageW(S->Window, WM_CLOSE, 0, 0);
	}

	void TFindDialog::PrepareDisposal() noexcept
	{
		if (Find_ && Find_->Window)
			DestroyWindow(Find_->Window);
		Find_.reset();
		TCommonDialog::PrepareDisposal();
	}

	TFindDialog::~TFindDialog() noexcept = default;

	void TTaskDialog::Close(int ModalResult)
	{
		CheckMutable();
		if (ModalResult <= 0)
			throw std::out_of_range("Invalid task dialog button ID.");
		if (Session_)
			SendMessageW(Session_->Host.Window, TDM_CLICK_BUTTON, ModalResult, 0);
	}

	void TTaskDialog::Navigate(TTaskDialog& Page)
	{
		CheckMutable();
		CheckRelationship(Page);
		if (!Session_ || Session_->ActiveTask.Get() != this || Page.GetMode() != TCreationMode::Runtime || !Page.IsApplicationReady())
			throw std::logic_error("Navigation requires an active task dialog and a ready runtime page.");
		Session_->Navigate(Page);
	}

	void TTaskDialog::Project(TUpdate Field)
	{
		if (!Session_ || Session_->ActiveTask.Get() != this)
			return;
		const HWND W = GetHandle();
		auto TextElement = [W](TASKDIALOG_ELEMENTS Element, const std::wstring& Value)
		{
			SendMessageW(W, TDM_SET_ELEMENT_TEXT, Element, reinterpret_cast<LPARAM>(Value.c_str()));
		};
		switch (Field)
		{
			case TUpdate::Caption:
				SetWindowTextW(W, Caption_.c_str());
				break;
			case TUpdate::Text:
				TextElement(TDE_CONTENT, Text_);
				break;
			case TUpdate::Title:
				TextElement(TDE_MAIN_INSTRUCTION, Title_);
				break;
			case TUpdate::ExpandedText:
				TextElement(TDE_EXPANDED_INFORMATION, ExpandedText_);
				break;
			case TUpdate::FooterText:
				TextElement(TDE_FOOTER, FooterText_);
				break;
			case TUpdate::FooterIcon:
				if (!Session_->CurrentPage->FooterIcon)
					SendMessageW(W, TDM_UPDATE_ICON, TDIE_ICON_FOOTER, reinterpret_cast<LPARAM>(Detail::TTaskPage::StockIcon(GetFooterIcon())));
				break;
			case TUpdate::ProgressMode:
			{
				if (!(Options_ & (TDF_SHOW_PROGRESS_BAR | TDF_SHOW_MARQUEE_PROGRESS_BAR)))
					break;
				const bool Marquee = (Options_ & TDF_SHOW_MARQUEE_PROGRESS_BAR) != 0;
				SendMessageW(W, TDM_SET_MARQUEE_PROGRESS_BAR, Marquee, 0);
				if (Marquee)
					Project(TUpdate::MarqueeSpeed);
				else
				{
					Project(TUpdate::ProgressMax);
					Project(TUpdate::ProgressPosition);
				}
				Project(TUpdate::ProgressState);
				break;
			}
			case TUpdate::ProgressMax:
				SendMessageW(W, TDM_SET_PROGRESS_BAR_RANGE, 0, MAKELPARAM(0, ProgressMax_));
				break;
			case TUpdate::ProgressPosition:
				SendMessageW(W, TDM_SET_PROGRESS_BAR_POS, ProgressPosition_, 0);
				break;
			case TUpdate::ProgressState:
			{
				constexpr std::array States{ PBST_NORMAL, PBST_ERROR, PBST_PAUSED };
				SendMessageW(W, TDM_SET_PROGRESS_BAR_STATE, States[static_cast<std::size_t>(ProgressState_)], 0);
				break;
			}
			case TUpdate::MarqueeSpeed:
				if (Options_ & TDF_SHOW_MARQUEE_PROGRESS_BAR)
					SendMessageW(W, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, MarqueeSpeed_);
				break;
			case TUpdate::Buttons:
			{
				auto Apply = [W](TIndexSet& Previous, const TIndexSet& Next, UINT Message, bool WhenPresent)
				{
					for (auto Id : Previous.GetValues())
						if (!Next.Contains(Id))
							SendMessageW(W, Message, Id, !WhenPresent);
					for (auto Id : Next.GetValues())
						if (!Previous.Contains(Id))
							SendMessageW(W, Message, Id, WhenPresent);
					Previous = Next;
				};
				Apply(Session_->DisabledButtons, DisabledButtons_, TDM_ENABLE_BUTTON, false);
				Apply(Session_->ElevatedButtons, ElevationRequiredButtons_, TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE, true);
				break;
			}
		}
	}

	bool TOpenDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, false);
	}

	bool TSaveDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, true);
	}

	bool TOpenPictureDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, false);
	}

	bool TSavePictureDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, true);
	}

	bool TOpenTextFileDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, false);
	}

	bool TSaveTextFileDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.File(*this, true);
	}

	bool TFontDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Font(*this);
	}

	bool TColorDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Color(*this);
	}

	bool TTaskDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Task(*this);
	}

	bool TPageSetupDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Page(*this);
	}

	bool TPrinterSetupDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Print(nullptr);
	}

	bool TPrintDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Print(this);
	}

	bool TFindDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Find(*this, nullptr);
	}

	bool TReplaceDialog::RunDialog(Detail::TDialogAccess& State)
	{
		return State.Find(*this, &GetReplaceText());
	}

	void TFindDialog::NotifyFind(const FINDREPLACEW& Native)
	{
		if (Native.Flags & FR_FINDNEXT)
			GetOnFind().Invoke();
	}

	void TReplaceDialog::NotifyFind(const FINDREPLACEW& Native)
	{
		ReplaceText = Native.lpstrReplaceWith;
		if (Native.Flags & FR_FINDNEXT)
			TFindDialog::NotifyFind(Native);
		else if (Native.Flags & (FR_REPLACE | FR_REPLACEALL))
			GetOnReplace().Invoke();
	}

	void TCommonDialog::PrepareDisposal() noexcept
	{
		if (Executing_ && Window_)
			PostMessageW(Window_, WM_CLOSE, 0, 0);
		TComponent::PrepareDisposal();
	}

	bool TCommonDialog::Execute(TForm& Owner)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		CheckRelationship(Owner);
		if (GetMode() != TCreationMode::Runtime || Owner.GetMode() != TCreationMode::Runtime || !IsApplicationReady() ||
			!Owner.IsApplicationReady() || !Owner.HandleAllocated())
			throw std::logic_error("Common dialog requires a ready runtime component and a realized owner.");
		if (Executing_)
			throw std::logic_error("Dialog already executing.");
		Detail::TDialogAccess State(*this, Owner);
		Executing_ = true;

		struct TExecution
		{
			bool& Executing;

			~TExecution()
			{
				Executing = false;
			}
		} Execution{ Executing_ };

		if (IsModeless())
			return RunDialog(State);
		auto Modal = Detail::TFormAccess::BeginNativeDialog(Owner);

		struct TModalGuard
		{
			std::shared_ptr<Detail::TModalFrame> Frame;

			~TModalGuard()
			{
				Detail::TFormAccess::EndNativeDialog(Frame);
			}
		} Guard{ Modal };

		Detail::TCallbackLoopBarrier Barrier;
		if (!State.Dialog || !State.Owner)
			return false;
		bool Result = false;
		try
		{
			Result = RunDialog(State);
		}
		catch (...)
		{
			if (State.Window)
				State.Closed();
			throw;
		}
		if (State.Window)
			State.Closed();
		if (State.Error)
			std::rethrow_exception(State.Error);
		return Result;
	}
} // namespace Dcl
