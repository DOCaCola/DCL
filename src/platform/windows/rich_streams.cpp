#include <dcl/windows_text_controls.hpp>
#include <fstream>
#include <system_error>

namespace Dcl
{
	namespace
	{
		struct TRichStream
		{
			std::istream* Input = nullptr;
			std::ostream* Output = nullptr;
			std::exception_ptr Error;

			static DWORD CALLBACK Transfer(DWORD_PTR Cookie, BYTE* Data, LONG Size, LONG* Count) noexcept
			{
				auto& S = *reinterpret_cast<TRichStream*>(Cookie);
				*Count = 0;
				try
				{
					auto* Bytes = reinterpret_cast<char*>(Data);
					if (S.Input)
					{
						*Count = static_cast<LONG>(S.Input->rdbuf()->sgetn(Bytes, Size));
						if (S.Input->bad())
							throw std::ios_base::failure("Read rich edit stream");
					}
					else
					{
						S.Output->write(Bytes, Size);
						if (!*S.Output)
							throw std::ios_base::failure("Write rich edit stream");
						*Count = Size;
					}
					return 0;
				}
				catch (...)
				{
					S.Error = std::current_exception();
					return ERROR_GEN_FAILURE;
				}
			}

			void Send(HWND Window, bool PlainText)
			{
				EDITSTREAM Stream{ reinterpret_cast<DWORD_PTR>(this), 0, Transfer };
				const WPARAM Format = PlainText ? SF_TEXT | SF_USECODEPAGE | (static_cast<DWORD>(CP_UTF8) << 16) : SF_RTF;
				SendMessageW(Window, Input ? EM_STREAMIN : EM_STREAMOUT, Format, reinterpret_cast<LPARAM>(&Stream));
				if (Error)
					std::rethrow_exception(Error);
				if (Stream.dwError)
					throw std::system_error(Stream.dwError, std::system_category(), "Rich edit stream");
			}
		};

		CHARFORMAT2W Attributes(HWND Window, WPARAM Scope)
		{
			CHARFORMAT2W Format{ sizeof(Format) };
			SendMessageW(Window, EM_GETCHARFORMAT, Scope, reinterpret_cast<LPARAM>(&Format));
			return Format;
		}

		void SetAttributes(HWND Window, WPARAM Scope, const CHARFORMAT2W& Format)
		{
			auto Copy = Format;
			Copy.cbSize = sizeof(Copy);
			if (!SendMessageW(Window, EM_SETCHARFORMAT, Scope, reinterpret_cast<LPARAM>(&Copy)))
				throw std::runtime_error("Set rich edit character attributes");
		}
	} // namespace

	HWND TRichEdit::RichWindow()
	{
		GetContext().CheckThread();
		if (GetMode() != TCreationMode::Runtime)
			throw std::logic_error("Rich text I/O requires a runtime control.");
		if (!HandleAllocated())
			Realize();
		return GetHandle();
	}

	void TRichEdit::LoadFromStream(std::istream& Input)
	{
		TDispatchScope Scope(GetContext());
		TRichStream{ &Input }.Send(RichWindow(), PlainText_);
	}

	void TRichEdit::SaveToStream(std::ostream& Output)
	{
		TDispatchScope Scope(GetContext());
		TRichStream{ nullptr, &Output }.Send(RichWindow(), PlainText_);
	}

	void TRichEdit::LoadFromFile(const std::filesystem::path& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
			throw std::system_error(errno, std::generic_category(), "Open rich edit file");
		LoadFromStream(In);
	}

	void TRichEdit::SaveToFile(const std::filesystem::path& Path)
	{
		std::ofstream Out(Path, std::ios::binary);
		Out.exceptions(std::ios::badbit | std::ios::failbit);
		SaveToStream(Out);
		Out.close();
	}

	CHARFORMAT2W TRichEdit::GetSelAttributes()
	{
		return Attributes(RichWindow(), SCF_SELECTION);
	}

	CHARFORMAT2W TRichEdit::GetDefAttributes()
	{
		return Attributes(RichWindow(), SCF_DEFAULT);
	}

	void TRichEdit::SetSelAttributes(const CHARFORMAT2W& Value)
	{
		SetAttributes(RichWindow(), SCF_SELECTION, Value);
	}

	void TRichEdit::SetDefAttributes(const CHARFORMAT2W& Value)
	{
		SetAttributes(RichWindow(), SCF_DEFAULT, Value);
	}

	PARAFORMAT2 TRichEdit::GetParagraph()
	{
		PARAFORMAT2 Format{ sizeof(Format) };
		SendMessageW(RichWindow(), EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&Format));
		return Format;
	}

	void TRichEdit::SetParagraph(const PARAFORMAT2& Value)
	{
		auto Format = Value;
		Format.cbSize = sizeof(Format);
		if (!SendMessageW(RichWindow(), EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&Format)))
			throw std::runtime_error("Set rich edit paragraph");
	}

	long TRichEdit::FindText(std::wstring_view Text, long Start, long Length, DWORD Flags)
	{
		if (Start < 0 || Length < 0)
			throw std::out_of_range("Invalid rich edit search range.");
		const std::wstring Needle(Text);
		const long End =
			Flags & FR_DOWN ? static_cast<long>(std::min<long long>(LONG_MAX, static_cast<long long>(Start) + Length)) : std::max(0L, Start - Length);
		FINDTEXTEXW Find{ { Start, End }, Needle.c_str(), {} };
		return static_cast<long>(SendMessageW(RichWindow(), EM_FINDTEXTEXW, Flags, reinterpret_cast<LPARAM>(&Find)));
	}

	void TRichEdit::Print(std::wstring_view Title, TPrinter& Device, const std::filesystem::path& Output)
	{
		const auto Window = RichWindow();
		Device.SetTitle(Title);
		Device.BeginDoc(Output);

		struct TFormatCache
		{
			HWND W;

			~TFormatCache()
			{
				SendMessageW(W, EM_FORMATRANGE, FALSE, 0);
			}
		} Cache{ Window };

		try
		{
			FORMATRANGE Range{};
			Range.hdcTarget = Range.hdc = Device.GetCanvas();
			const int X = GetDeviceCaps(Range.hdc, LOGPIXELSX), Y = GetDeviceCaps(Range.hdc, LOGPIXELSY);
			Range.rc = { 0, 0, MulDiv(Device.GetPageWidth(), 1440, X), MulDiv(Device.GetPageHeight(), 1440, Y) };
			Range.rcPage = { -MulDiv(GetDeviceCaps(Range.hdc, PHYSICALOFFSETX), 1440, X),
				-MulDiv(GetDeviceCaps(Range.hdc, PHYSICALOFFSETY), 1440, Y) };
			Range.rcPage.right = Range.rcPage.left + MulDiv(GetDeviceCaps(Range.hdc, PHYSICALWIDTH), 1440, X);
			Range.rcPage.bottom = Range.rcPage.top + MulDiv(GetDeviceCaps(Range.hdc, PHYSICALHEIGHT), 1440, Y);
			GETTEXTLENGTHEX Query{ GTL_PRECISE | GTL_NUMCHARS, 1200 };
			Range.chrg.cpMax = static_cast<long>(SendMessageW(Window, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&Query), 0));
			while (Range.chrg.cpMin < Range.chrg.cpMax)
			{
				const long Next = static_cast<long>(SendMessageW(Window, EM_FORMATRANGE, TRUE, reinterpret_cast<LPARAM>(&Range)));
				if (Next <= Range.chrg.cpMin)
					throw std::runtime_error("Rich text does not fit the printable page.");
				Range.chrg.cpMin = Next;
				if (Next < Range.chrg.cpMax)
					Device.NewPage();
			}
			Device.EndDoc();
		}
		catch (...)
		{
			if (Device.GetPrinting())
				Device.Abort();
			throw;
		}
	}
} // namespace Dcl
