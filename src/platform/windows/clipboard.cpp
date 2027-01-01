#include "clipboard.hpp"
#include <dcl/windows_clipboard.hpp>
#include "clipboard_test_access.hpp"
#include <algorithm>
#include <cstring>
#include <exception>
#include <limits>
#include <system_error>

namespace Dcl::Detail
{
	TClipboardError::TClipboardError(int Code, std::string_view Operation)
		: std::system_error(Code, std::system_category(), std::string(Operation))
		, Operation_(Operation)
	{
	}

	std::string_view TClipboardError::GetOperation() const noexcept
	{
		return Operation_;
	}

	namespace
	{
		const TClipboardApi Native;
		thread_local const TClipboardApi* Override = nullptr;
		thread_local bool Forbidden = false;

		const TClipboardApi& Api()
		{
			if (!Override && Forbidden)
				throw std::logic_error("Native interactive clipboard access is forbidden in this test scope.");
			return Override ? *Override : Native;
		}

		[[noreturn]] void Error(const char* Operation)
		{
			throw TClipboardError(static_cast<int>(GetLastError()), Operation);
		}

		void Cleanup(bool Okay) noexcept
		{
			if (!Okay)
			{
				OutputDebugStringW(L"DCL: clipboard native cleanup failed.\n");
				std::terminate();
			}
		}

		struct TOpen
		{
			const TClipboardApi& A;

			TOpen(const TClipboardApi& A, HWND Window, unsigned Retries = 0)
				: A(A)
			{
				while (!A.Open(Window))
				{
					const DWORD Code = GetLastError();
					if ((Code != ERROR_ACCESS_DENIED && Code != ERROR_BUSY) || !Retries)
						throw TClipboardError(static_cast<int>(Code), "Clipboard unchanged: OpenClipboard");
					--Retries;
					Sleep(10);
				}
			}

			HGLOBAL Data(UINT Format) const
			{
				const auto Handle = A.Get(Format);
				if (!Handle)
					Error("Clipboard unchanged: GetClipboardData");
				return Handle;
			}

			~TOpen()
			{
				Cleanup(A.Close() != FALSE);
			}
		};

		struct TMemory
		{
			const TClipboardApi& A;
			HGLOBAL Handle;

			~TMemory()
			{
				if (Handle)
					Cleanup(A.Free(Handle) == nullptr);
			}
		};

		struct TLock
		{
			const TClipboardApi& A;
			HGLOBAL Handle;
			void* Data;

			TLock(const TClipboardApi& A, HGLOBAL Handle)
				: A(A)
				, Handle(Handle)
				, Data(A.Lock(Handle))
			{
				if (!Data)
					Error("Clipboard unchanged: GlobalLock");
			}

			std::size_t Size() const
			{
				const auto Bytes = A.Size(Handle);
				if (!Bytes)
					Error("Clipboard unchanged: GlobalSize");
				return Bytes;
			}

			~TLock()
			{
				SetLastError(NO_ERROR);
				const auto Result = A.Unlock(Handle);
				Cleanup(Result != FALSE || GetLastError() == NO_ERROR);
			}
		};

		constexpr unsigned OpenRetries = 5;

		void Publish(HWND Owner, UINT Format, std::span<const std::byte> Bytes, std::size_t TerminatorBytes, unsigned Retries)
		{
			const auto& A = Api();
			if (Bytes.size() > (std::numeric_limits<std::size_t>::max)() - TerminatorBytes)
				throw std::overflow_error("Clipboard size overflow.");
			TMemory Memory{ A, A.Allocate(GMEM_MOVEABLE | GMEM_ZEROINIT, Bytes.size() + TerminatorBytes) };
			if (!Memory.Handle)
				Error("Clipboard unchanged: GlobalAlloc");
			if (!Bytes.empty())
			{
				TLock Locked(A, Memory.Handle);
				std::memcpy(Locked.Data, Bytes.data(), Bytes.size());
			}
			TOpen Open(A, Owner, Retries);
			if (!A.Empty())
				Error("Clipboard publication failed: EmptyClipboard");
			if (!A.Set(Format, Memory.Handle))
				Error("Clipboard emptied but not published: SetClipboardData");
			Memory.Handle = nullptr;
		}

		void CheckRegisteredFormat(UINT Format)
		{
			if (Format < 0xc000 || Format > 0xffff)
				throw std::invalid_argument("Binary clipboard data requires a registered format.");
		}

	}

	void TClipboardTestAccess::Install(const TClipboardApi* Value)
	{
		if (Value && Override)
			throw std::logic_error("Overlapping clipboard test scope.");
		Override = Value;
	}

	void TClipboardTestAccess::ForbidNative(bool Value)
	{
		Forbidden = Value;
	}

	UINT ClipboardFormat(std::wstring_view Name)
	{
		const auto& A = Api();
		const auto Id = A.Register(std::wstring(Name).c_str());
		if (!Id)
			Error("RegisterClipboardFormatW");
		return Id;
	}

	HRESULT ClipboardOleData(IDataObject** Data)
	{
		return Api().GetOle(Data);
	}

	bool ClipboardAvailable(UINT Format)
	{
		return Api().Available(Format) != FALSE;
	}

	void ClipboardListen(HWND Owner)
	{
		if (!Api().Listen(Owner))
			Error("AddClipboardFormatListener");
	}

	void ClipboardUnlisten(HWND Owner)
	{
		Cleanup(Api().Unlisten(Owner) != FALSE);
	}

	void ClipboardPublish(HWND Owner, UINT Format, std::string_view Bytes)
	{
		Publish(Owner, Format, std::as_bytes(std::span(Bytes)), 1, 0);
	}

	std::string ClipboardRead(HWND Owner, UINT Format, std::size_t MaxBytes)
	{
		const auto& A = Api();
		TOpen Open(A, Owner);
		TLock Locked(A, Open.Data(Format));
		const auto Size = Locked.Size();
		const auto Limit = MaxBytes < Size ? MaxBytes + 1 : Size;
		const auto* Bytes = static_cast<const char*>(Locked.Data);
		const auto* End = static_cast<const char*>(std::memchr(Bytes, 0, Limit));
		if (!End || End == Bytes)
			throw std::invalid_argument("Clipboard fragment is empty, unterminated or oversized.");
		return std::string(Bytes, End);
	}
}

namespace Dcl
{
	bool TClipboard::ContainsText() const
	{
		return ContainsFormat(CF_UNICODETEXT);
	}

	void TClipboard::Clear()
	{
		const auto& A = Detail::Api();
		Detail::TOpen Open(A, OwnerWindow(), Detail::OpenRetries);
		if (!A.Empty())
			Detail::Error("EmptyClipboard");
	}

	void TClipboard::SetText(std::wstring_view Value)
	{
		if (Value.find(L'\0') != Value.npos)
			throw std::invalid_argument("Clipboard text contains an embedded null.");
		Detail::Publish(OwnerWindow(), CF_UNICODETEXT, std::as_bytes(std::span(Value)), sizeof(wchar_t), Detail::OpenRetries);
	}

	std::wstring TClipboard::GetText() const
	{
		const auto& A = Detail::Api();
		Detail::TOpen Open(A, OwnerWindow(), Detail::OpenRetries);
		if (!A.Available(CF_UNICODETEXT))
			return {};
		Detail::TLock Locked(A, Open.Data(CF_UNICODETEXT));
		const auto* First = static_cast<const wchar_t*>(Locked.Data);
		const auto* Limit = First + Locked.Size() / sizeof(wchar_t);
		const auto* End = std::find(First, Limit, L'\0');
		if (End == Limit)
			throw Detail::TClipboardError(ERROR_INVALID_DATA, "Unterminated CF_UNICODETEXT");
		return { First, End };
	}

	void TClipboard::SetData(UINT Format, std::span<const std::byte> Bytes)
	{
		Detail::CheckRegisteredFormat(Format);
		if (Bytes.empty())
			throw std::invalid_argument("A native clipboard memory block requires at least one byte.");
		Detail::Publish(OwnerWindow(), Format, Bytes, 0, Detail::OpenRetries);
	}

	std::optional<std::vector<std::byte>> TClipboard::GetData(UINT Format) const
	{
		Detail::CheckRegisteredFormat(Format);
		const auto& A = Detail::Api();
		Detail::TOpen Open(A, OwnerWindow(), Detail::OpenRetries);
		if (!A.Available(Format))
			return std::nullopt;
		Detail::TLock Locked(A, Open.Data(Format));
		const auto* First = static_cast<const std::byte*>(Locked.Data);
		return std::vector<std::byte>(First, First + Locked.Size());
	}
}
