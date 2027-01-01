#pragma once
#include "test_support.hpp"
#include "../src/platform/windows/clipboard_test_access.hpp"
#include <set>
#include <map>
#include <string>
#include <cstring>
#include <functional>
#include <string_view>

namespace DclTests
{
	class TTestClipboardScope
	{
	public:
		enum class TFail
		{
			None,
			Register,
			Open,
			Empty,
			Set,
			Get,
			Allocate,
			Lock
		};
		inline static thread_local TTestClipboardScope* Current = nullptr;
		Dcl::Detail::TClipboardApi Table;
		HGLOBAL Memory = nullptr;
		IDataObject* OleData = nullptr;
		HWND Owner = nullptr, OpenOwner = nullptr;
		bool Opened = false, Present = false, Changed = false;
		unsigned Opens = 0, Closes = 0, Empties = 0, Transfers = 0, Allocations = 0, ApplicationFrees = 0, SystemFrees = 0;
		UINT Format = 0xc123;
		unsigned BusyOpens = 0;
		std::map<std::wstring, UINT> Formats{ { L"DCL.ComponentFragment.10", 0xc123 } };
		TFail Fail = TFail::None;
		std::set<HWND> Listeners;
		std::function<void()> DuringSet, DuringGet;
		std::exception_ptr CallbackError;

		TTestClipboardScope()
		{
			CHECK(!Current);
			Current = this;
			Table.Register = Register;
			Table.Available = Available;
			Table.Open = Open;
			Table.Empty = Empty;
			Table.Set = Set;
			Table.Get = Get;
			Table.GetOle = GetOle;
			Table.Close = Close;
			Table.Listen = Listen;
			Table.Unlisten = Unlisten;
			Table.Allocate = Allocate;
			Table.Free = Free;
			Table.Lock = Lock;
			Dcl::Detail::TClipboardTestAccess::ForbidNative(true);
			Dcl::Detail::TClipboardTestAccess::Install(&Table);
		}

		~TTestClipboardScope()
		{
			CHECK(!Opened && Listeners.empty());
			Clear();
			Dcl::Detail::TClipboardTestAccess::Install(nullptr);
			Dcl::Detail::TClipboardTestAccess::ForbidNative(false);
			Current = nullptr;
		}

		void Clear()
		{
			if (Memory)
			{
				CHECK(GlobalFree(Memory) == nullptr);
				Memory = nullptr;
				++SystemFrees;
			}
			Present = false;
			Owner = nullptr;
		}

		void Put(std::string_view Bytes)
		{
			CHECK(!Opened);
			Clear();
			Format = 0xc123;
			Memory = GlobalAlloc(GMEM_MOVEABLE, Bytes.size() + 1);
			CHECK(Memory);
			auto* P = static_cast<char*>(GlobalLock(Memory));
			CHECK(P);
			std::memcpy(P, Bytes.data(), Bytes.size());
			P[Bytes.size()] = 0;
			SetLastError(NO_ERROR);
			const auto Unlocked = GlobalUnlock(Memory);
			CHECK(Unlocked || GetLastError() == NO_ERROR);
			Present = true;
			Notify();
		}

		std::string Bytes() const
		{
			CHECK(Memory);
			const auto* P = static_cast<const char*>(GlobalLock(Memory));
			CHECK(P);
			std::string Result(P);
			SetLastError(NO_ERROR);
			const auto U = GlobalUnlock(Memory);
			CHECK(U || GetLastError() == NO_ERROR);
			return Result;
		}

		void Check()
		{
			if (CallbackError)
				std::rethrow_exception(CallbackError);
		}

	private:
		static bool Fault(TFail Kind)
		{
			auto& S = *Current;
			if (S.Fail != Kind)
				return false;
			S.Fail = TFail::None;
			SetLastError(ERROR_ACCESS_DENIED);
			return true;
		}

		void Notify()
		{
			for (const auto H : Listeners)
				CHECK(PostMessageW(H, WM_CLIPBOARDUPDATE, 0, 0));
		}

		static HRESULT WINAPI GetOle(IDataObject** Data)
		{
			*Data = Current->OleData;
			if (!*Data)
				return CLIPBRD_E_CANT_OPEN;
			(*Data)->AddRef();
			return S_OK;
		}

		static UINT WINAPI Register(LPCWSTR Name)
		{
			if (Fault(TFail::Register))
				return 0;
			auto& Names = Current->Formats;
			return Names.try_emplace(Name, 0xc123 + static_cast<UINT>(Names.size())).first->second;
		}

		static BOOL WINAPI Available(UINT F)
		{
			return F == Current->Format && Current->Present;
		}

		static BOOL WINAPI Open(HWND H)
		{
			auto& S = *Current;
			GUITHREADINFO G{ sizeof(G) };
			CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &G));
			CHECK(!(G.flags & GUI_POPUPMENUMODE));
			++S.Opens;
			if (S.BusyOpens)
			{
				--S.BusyOpens;
				SetLastError(ERROR_ACCESS_DENIED);
				return FALSE;
			}
			if (Fault(TFail::Open))
				return FALSE;
			CHECK(!S.Opened);
			S.Opened = true;
			S.OpenOwner = H;
			return TRUE;
		}

		static BOOL WINAPI Empty()
		{
			auto& S = *Current;
			++S.Empties;
			CHECK(S.Opened);
			if (Fault(TFail::Empty))
				return FALSE;
			S.Clear();
			S.Owner = S.OpenOwner;
			S.Changed = true;
			return TRUE;
		}

		static HANDLE WINAPI Set(UINT F, HANDLE H)
		{
			auto& S = *Current;
			CHECK(S.Opened && !S.Memory);
			if (Fault(TFail::Set))
				return nullptr;
			if (S.DuringSet)
			{
				try
				{
					S.DuringSet();
				}
				catch (...)
				{
					S.CallbackError = std::current_exception();
					SetLastError(ERROR_INVALID_DATA);
					return nullptr;
				}
			}
			S.Format = F;
			S.Memory = H;
			S.Present = true;
			++S.Transfers;
			return H;
		}

		static HANDLE WINAPI Get(UINT F)
		{
			CHECK(Current->Opened);
			if (Fault(TFail::Get))
				return nullptr;
			if (Current->DuringGet)
			{
				try
				{
					Current->DuringGet();
				}
				catch (...)
				{
					Current->CallbackError = std::current_exception();
					SetLastError(ERROR_INVALID_DATA);
					return nullptr;
				}
			}
			if (F != Current->Format || !Current->Present)
			{
				SetLastError(ERROR_NOT_FOUND);
				return nullptr;
			}
			return Current->Memory;
		}

		static BOOL WINAPI Close()
		{
			auto& S = *Current;
			CHECK(S.Opened);
			++S.Closes;
			S.Opened = false;
			S.OpenOwner = nullptr;
			if (S.Changed)
			{
				S.Changed = false;
				S.Notify();
			}
			return TRUE;
		}

		static BOOL WINAPI Listen(HWND H)
		{
			CHECK(Current->Listeners.insert(H).second);
			return TRUE;
		}

		static BOOL WINAPI Unlisten(HWND H)
		{
			CHECK(Current->Listeners.erase(H) == 1);
			return TRUE;
		}

		static HGLOBAL WINAPI Allocate(UINT Flags, SIZE_T Size)
		{
			if (Fault(TFail::Allocate))
				return nullptr;
			++Current->Allocations;
			return GlobalAlloc(Flags, Size);
		}

		static HGLOBAL WINAPI Free(HGLOBAL H)
		{
			++Current->ApplicationFrees;
			return GlobalFree(H);
		}

		static LPVOID WINAPI Lock(HGLOBAL H)
		{
			if (Fault(TFail::Lock))
				return nullptr;
			return GlobalLock(H);
		}
	};
}
