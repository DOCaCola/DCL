#include "generator.hpp"
#include <bcrypt.h>
#include <array>
#include <cstring>
#include <format>

namespace DclBindings
{
	namespace
	{
		void CheckSize(std::size_t Size)
		{
			if (Size > UINT32_MAX)
				throw Error("form data", "/", "Form data exceeds the 32-bit COFF size or archive offset range");
		}

		std::string Prefix(std::string_view Unit)
		{
			return "DclFormData1_" + std::to_string(Unit.size()) + "_" + std::string(Unit) + "_";
		}

		std::string Digest(std::string_view Bytes)
		{
			CheckSize(Bytes.size());
			std::array<UCHAR, 32> Hash;
			if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(Bytes.data())),
					static_cast<ULONG>(Bytes.size()), Hash.data(), static_cast<ULONG>(Hash.size())) < 0)
				throw Error("form data", "/", "Cannot derive the data symbol");
			std::string Result;
			for (auto Byte : Hash)
				Result += std::format("{:02x}", Byte);
			return Result;
		}

		struct TMember
		{
			std::string Name, Symbol;
			std::string_view Bytes;
		};

		template<typename T>
		void Write(std::string& Out, const T& Value)
		{
			Out.append(reinterpret_cast<const char*>(&Value), sizeof(Value));
		}

		void Header(std::string& Out, std::string_view Name, std::size_t Size)
		{
			CheckSize(Out.size() + sizeof(IMAGE_ARCHIVE_MEMBER_HEADER) + Size + (Size % 2));
			Out += std::format("{:<16}{:<12}{:<6}{:<6}{:<8}{:<10}" IMAGE_ARCHIVE_END, Name, 0, 0, 0, 100644, Size);
		}

		// Each object has one read-only section and one external symbol at its start.
		void Object(std::string& Out, const TMember& Part)
		{
			constexpr DWORD Start = sizeof(IMAGE_FILE_HEADER) + sizeof(IMAGE_SECTION_HEADER);
			const auto Size = Start + Part.Bytes.size() + sizeof(IMAGE_SYMBOL) + sizeof(DWORD) + Part.Symbol.size() + 1;
			Header(Out, Part.Name, Size);
			IMAGE_FILE_HEADER File{};
			File.Machine = IMAGE_FILE_MACHINE_AMD64;
			File.NumberOfSections = 1;
			File.PointerToSymbolTable = Start + static_cast<DWORD>(Part.Bytes.size());
			File.NumberOfSymbols = 1;
			Write(Out, File);
			IMAGE_SECTION_HEADER Section{};
			std::memcpy(Section.Name, ".rdata", 6);
			Section.SizeOfRawData = static_cast<DWORD>(Part.Bytes.size());
			Section.PointerToRawData = Start;
			Section.Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_ALIGN_16BYTES;
			Write(Out, Section);
			Out += Part.Bytes;
			IMAGE_SYMBOL Symbol{};
			Symbol.N.Name.Long = sizeof(DWORD);
			Symbol.SectionNumber = 1;
			Symbol.StorageClass = IMAGE_SYM_CLASS_EXTERNAL;
			Write(Out, Symbol);
			Write(Out, static_cast<DWORD>(sizeof(DWORD) + Part.Symbol.size() + 1));
			Out += Part.Symbol;
			Out += '\0';
			if (Size % 2)
				Out += '\n';
		}

		std::string Archive(const std::vector<TMember>& Parts)
		{
			// Members are in symbol order. The first linker index uses big-endian
			// offsets. The second uses little-endian offsets and one-based indices.
			std::string Names;
			for (const auto& Part : Parts)
				Names += Part.Symbol + '\0';
			const auto Count = static_cast<DWORD>(Parts.size());
			std::string Out = IMAGE_ARCHIVE_START;
			Header(Out, "/", sizeof(DWORD) * (1 + Count) + Names.size());
			Write(Out, _byteswap_ulong(Count));
			const auto First = Out.size();
			Out.append(Count * sizeof(DWORD), '\0');
			Out += Names;
			if (Out.size() % 2)
				Out += '\n';
			Header(Out, "/", sizeof(DWORD) * (2 + Count) + sizeof(WORD) * Count + Names.size());
			Write(Out, Count);
			const auto Second = Out.size();
			Out.append(Count * sizeof(DWORD), '\0');
			Write(Out, Count);
			for (WORD I = 1; I <= Count; ++I)
				Write(Out, I);
			Out += Names;
			if (Out.size() % 2)
				Out += '\n';
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto Offset = static_cast<DWORD>(Out.size());
				const auto Reversed = _byteswap_ulong(Offset);
				std::memcpy(Out.data() + First + I * sizeof(DWORD), &Reversed, sizeof(DWORD));
				std::memcpy(Out.data() + Second + I * sizeof(DWORD), &Offset, sizeof(DWORD));
				Object(Out, Parts[I]);
			}
			return Out;
		}
	}

	std::size_t TFormData::Append(std::string& Block, std::string_view Bytes)
	{
		const auto Offset = Block.size();
		CheckSize(Offset + Bytes.size());
		Block += Bytes;
		return Offset;
	}

	bool OwnsLibrary(std::string_view Unit, std::string_view Library)
	{
		constexpr auto CountAt = IMAGE_ARCHIVE_START_SIZE + sizeof(IMAGE_ARCHIVE_MEMBER_HEADER);
		if (!Library.starts_with(IMAGE_ARCHIVE_START IMAGE_ARCHIVE_LINKER_MEMBER) || Library.size() < CountAt + sizeof(DWORD))
			return false;
		DWORD Count;
		std::memcpy(&Count, Library.data() + CountAt, sizeof(Count));
		const auto Names = CountAt + sizeof(DWORD) * (1ull + _byteswap_ulong(Count));
		return Names < Library.size() && Library.substr(Names).starts_with(Prefix(Unit));
	}

	std::string FormLibrary(std::string_view Unit, std::string_view Documents, const TFormData& Data, std::string& Declarations)
	{
		std::vector<TMember> Parts;
		const auto Add = [&](std::string Name, std::string_view Type, std::string_view Bytes)
		{
			if (Bytes.empty())
				return;
			auto Symbol = Prefix(Unit) + Name + "_" + Digest(Bytes);
			Declarations += "\t\textern \"C\" const " + std::string(Type) + " " + Symbol + "[];\n";
			Declarations += "\t\tinline constexpr auto " + Name + "Data = " + Symbol + ";\n";
			Parts.push_back({ Name + ".obj/", std::move(Symbol), Bytes });
		};
		Add("Binary", "char", Data.Binary);
		Add("Document", "char", Documents);
		Add("Wide", "wchar_t", Data.Wide);
		// A build graph needs a link input even when the form becomes small.
		if (Parts.empty())
			Parts.push_back({ "inline.obj/", Prefix(Unit) + "Inline", std::string_view("\0", 1) });
		return Archive(Parts);
	}
}
