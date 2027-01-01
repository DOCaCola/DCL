#include "printer_access.hpp"
#include "native_thread.hpp"
#include <winspool.h>
#include <system_error>
#include <utility>

namespace Dcl
{
	namespace
	{
		[[noreturn]] void PrinterError(const char* Operation)
		{
			throw std::system_error(GetLastError(), std::system_category(), Operation);
		}

		std::wstring DefaultDevice()
		{
			DWORD Size = 0;
			GetDefaultPrinterW(nullptr, &Size);
			if (!Size)
				PrinterError("Get default printer");
			std::wstring Name(Size, L'\0');
			if (!GetDefaultPrinterW(Name.data(), &Size))
				PrinterError("Get default printer");
			Name.resize(Size - 1);
			return Name;
		}

		std::vector<BYTE> DeviceMode(std::wstring Name)
		{
			HANDLE Handle = nullptr;
			if (!OpenPrinterW(Name.data(), &Handle, nullptr))
				PrinterError("Open printer");

			struct TClose
			{
				HANDLE H;

				~TClose()
				{
					ClosePrinter(H);
				}
			} Close{ Handle };

			const LONG Size = DocumentPropertiesW(nullptr, Handle, Name.data(), nullptr, nullptr, 0);
			if (Size < static_cast<LONG>(sizeof(DEVMODEW)))
				PrinterError("Read printer configuration size");
			std::vector<BYTE> Bytes(Size);
			if (DocumentPropertiesW(nullptr, Handle, Name.data(), reinterpret_cast<DEVMODEW*>(Bytes.data()), nullptr, DM_OUT_BUFFER) != IDOK)
				PrinterError("Read printer configuration");
			return Bytes;
		}
	} // namespace

	struct TPrinter::TState
	{
		Detail::TNativeThreadAffinity Thread;
		std::wstring Device, Title = L"Document";
		std::vector<BYTE> Mode;
		HDC DC = nullptr;
		bool Printing = false;

		void Check() const
		{
			Thread.Check("Printer belongs to another thread.");
		}

		void Configure()
		{
			Check();
			if (Printing)
				throw std::logic_error("Cannot reconfigure an active print job.");
			if (DC)
				DeleteDC(std::exchange(DC, nullptr));
		}

		void Resolve()
		{
			Check();
			if (Mode.empty())
			{
				auto Name = Device.empty() ? DefaultDevice() : Device;
				auto Bytes = DeviceMode(Name);
				Device.swap(Name);
				Mode.swap(Bytes);
			}
		}

		DEVMODEW& Settings()
		{
			Resolve();
			return *reinterpret_cast<DEVMODEW*>(Mode.data());
		}

		~TState()
		{
			Thread.RequireCleanup();
			if (Printing)
				AbortDoc(DC);
			if (DC)
				DeleteDC(DC);
		}
	};

	TPrinter::TPrinter()
		: State_(std::make_unique<TState>())
	{
	}

	TPrinter::~TPrinter() = default;

	TPrinter& Printer()
	{
		thread_local TPrinter Instance;
		return Instance;
	}

	TStringList TPrinter::GetPrinters() const
	{
		State_->Check();
		DWORD Bytes = 0, Count = 0;
		constexpr DWORD Flags = PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS;
		if (!EnumPrintersW(Flags, nullptr, 4, nullptr, 0, &Bytes, &Count) && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
			PrinterError("Enumerate printers");
		std::vector<BYTE> Storage;
		while (Bytes > Storage.size())
		{
			Storage.resize(Bytes);
			if (EnumPrintersW(Flags, nullptr, 4, Storage.data(), static_cast<DWORD>(Storage.size()), &Bytes, &Count))
				break;
			if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
				PrinterError("Enumerate printers");
		}
		const auto* Records = reinterpret_cast<const PRINTER_INFO_4W*>(Storage.data());
		std::vector<std::wstring_view> Names;
		for (DWORD I = 0; I < Count; ++I)
			Names.emplace_back(Records[I].pPrinterName);
		return TStringList(Names);
	}

	int TPrinter::GetPrinterIndex() const
	{
		const auto List = GetPrinters();
		if (!List.GetCount())
			return -1;
		const auto Device = Detail::TPrinterAccess::Device(*this);
		for (std::size_t I = 0; I < List.GetCount(); ++I)
			if (_wcsicmp(List.GetValues()[I].c_str(), Device.c_str()) == 0)
				return static_cast<int>(I);
		return -1;
	}

	void TPrinter::SetPrinterIndex(int Index)
	{
		auto Device = Index == -1 ? DefaultDevice() : std::wstring(GetPrinters().GetItem(static_cast<std::size_t>(Index)));
		auto Mode = DeviceMode(Device);
		State_->Configure();
		State_->Device.swap(Device);
		State_->Mode.swap(Mode);
	}

	std::wstring Detail::TPrinterAccess::Device(const TPrinter& P)
	{
		P.State_->Resolve();
		return P.State_->Device;
	}

	std::vector<BYTE> Detail::TPrinterAccess::Mode(const TPrinter& P)
	{
		P.State_->Resolve();
		return P.State_->Mode;
	}

	void Detail::TPrinterAccess::Select(TPrinter& P, std::wstring Device, const DEVMODEW& Mode)
	{
		const auto* Bytes = reinterpret_cast<const BYTE*>(&Mode);
		std::vector<BYTE> Copy(Bytes, Bytes + Mode.dmSize + Mode.dmDriverExtra);
		P.State_->Configure();
		P.State_->Device.swap(Device);
		P.State_->Mode.swap(Copy);
	}

	TPrinterOrientation TPrinter::GetOrientation() const
	{
		return State_->Settings().dmOrientation == DMORIENT_LANDSCAPE ? TPrinterOrientation::Landscape : TPrinterOrientation::Portrait;
	}

	void TPrinter::SetOrientation(TPrinterOrientation Value)
	{
		State_->Configure();
		auto& M = State_->Settings();
		M.dmFields |= DM_ORIENTATION;
		M.dmOrientation = Value == TPrinterOrientation::Landscape ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
	}

	int TPrinter::GetCopies() const
	{
		return std::max<short>(1, State_->Settings().dmCopies);
	}

	void TPrinter::SetCopies(int Value)
	{
		if (Value < 1 || Value > SHRT_MAX)
			throw std::out_of_range("Invalid printer copy count.");
		State_->Configure();
		auto& M = State_->Settings();
		M.dmFields |= DM_COPIES;
		M.dmCopies = static_cast<short>(Value);
	}

	std::wstring TPrinter::GetTitle() const
	{
		State_->Check();
		return State_->Title;
	}

	void TPrinter::SetTitle(std::wstring_view Value)
	{
		State_->Check();
		State_->Title = Value;
	}

	HDC TPrinter::GetCanvas()
	{
		auto& M = State_->Settings();
		if (!State_->DC)
		{
			State_->DC = CreateDCW(L"WINSPOOL", State_->Device.c_str(), nullptr, &M);
			if (!State_->DC)
				PrinterError("Create printer DC");
		}
		return State_->DC;
	}

	int TPrinter::GetPageWidth()
	{
		return GetDeviceCaps(GetCanvas(), HORZRES);
	}

	int TPrinter::GetPageHeight()
	{
		return GetDeviceCaps(GetCanvas(), VERTRES);
	}

	bool TPrinter::GetPrinting() const
	{
		State_->Check();
		return State_->Printing;
	}

	void TPrinter::BeginDoc(const std::filesystem::path& Output)
	{
		if (GetPrinting())
			throw std::logic_error("Print job already active.");
		DOCINFOW Info{ sizeof(Info), State_->Title.c_str(), Output.empty() ? nullptr : Output.c_str() };
		const HDC Dc = GetCanvas();
		if (StartDocW(Dc, &Info) <= 0)
			PrinterError("Start print document");
		State_->Printing = true;
		if (StartPage(Dc) <= 0)
		{
			const auto Error = GetLastError();
			Abort();
			throw std::system_error(Error, std::system_category(), "Start printed page");
		}
	}

	void TPrinter::NewPage()
	{
		if (!GetPrinting())
			throw std::logic_error("No active print job.");
		if (EndPage(State_->DC) <= 0 || StartPage(State_->DC) <= 0)
		{
			const auto Error = GetLastError();
			Abort();
			throw std::system_error(Error, std::system_category(), "Advance printed page");
		}
	}

	void TPrinter::EndDoc()
	{
		if (!GetPrinting())
			throw std::logic_error("No active print job.");
		if (EndPage(State_->DC) <= 0 || ::EndDoc(State_->DC) <= 0)
		{
			const auto Error = GetLastError();
			Abort();
			throw std::system_error(Error, std::system_category(), "Finish print document");
		}
		State_->Printing = false;
	}

	void TPrinter::Abort()
	{
		if (GetPrinting())
		{
			State_->Printing = false;
			if (AbortDoc(State_->DC) <= 0)
				PrinterError("Abort print document");
		}
	}
} // namespace Dcl
