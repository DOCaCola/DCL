#include "../../src/persistence/module_reference.hpp"
#include "generator.hpp"
#include <map>
#include <set>
#include <algorithm>
#include <optional>
#include <system_error>

namespace DclBindings
{
	namespace
	{
		namespace Fs = std::filesystem;

		[[noreturn]] void Io(std::string_view Operation, const Fs::path& Path, DWORD Code)
		{
			const auto Text = Path.u8string();
			throw std::system_error(static_cast<int>(Code), std::system_category(),
				std::string(Operation) + ": " + std::string(reinterpret_cast<const char*>(Text.data()), Text.size()));
		}

		bool Missing(DWORD Code)
		{
			return Code == ERROR_FILE_NOT_FOUND || Code == ERROR_PATH_NOT_FOUND;
		}

		bool Equal(const Fs::path& A, const Fs::path& B)
		{
			const auto& X = A.native();
			const auto& Y = B.native();
			return CompareStringOrdinal(X.data(), static_cast<int>(X.size()), Y.data(), static_cast<int>(Y.size()), TRUE) == CSTR_EQUAL;
		}

		struct File
		{
			HANDLE Handle = INVALID_HANDLE_VALUE;

			~File()
			{
				if (Handle != INVALID_HANDLE_VALUE)
					CloseHandle(Handle);
			}

			void Close(const Fs::path& Path)
			{
				const auto H = Handle;
				Handle = INVALID_HANDLE_VALUE;
				if (!CloseHandle(H))
					Io("CloseHandle", Path, GetLastError());
			}
		};

		Fs::path Full(const Fs::path& P)
		{
			const auto& W = P.native();
			if (W.empty() || W.find(L'\0') != W.npos || W.starts_with(L"\\\\") || W.starts_with(L"//"))
				throw Error("paths", "/", "Expected ordinary local drive path");
			if (W.size() > 32760 ||
				!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, W.data(), static_cast<int>(W.size()), nullptr, 0, nullptr, nullptr))
				throw Error("paths", "/", "Expected bounded valid UTF-16 path");
			for (const auto& Part : P.relative_path())
			{
				const auto N = Part.native();
				if (N != L"." && N != L".." && !N.empty() && (N.back() == L'.' || N.back() == L' '))
					throw Error("paths", "/", "Trailing dot/space components are unsupported");
			}
			// Reject drive-relative paths; resolution otherwise uses the process working directory once.
			if (W.size() > 1 && W[1] == L':' && (W.size() < 3 || (W[2] != wchar_t{ 92 } && W[2] != L'/')))
				throw Error("paths", "/", "Drive-relative paths are unsupported");
			const DWORD Size = GetFullPathNameW(W.c_str(), 0, nullptr, nullptr);
			if (!Size)
				Io("GetFullPathNameW", P, GetLastError());
			std::wstring Buffer(Size, L'\0');
			const DWORD Count = GetFullPathNameW(W.c_str(), Size, Buffer.data(), nullptr);
			if (!Count || Count >= Size)
				Io("GetFullPathNameW", P, GetLastError());
			Buffer.resize(Count);
			Fs::path Out(Buffer);
			Out = Out.lexically_normal();
			if (Out.root_name().native().size() != 2)
				throw Error("paths", "/", "Expected local drive path");
			for (const auto& Part : Out.relative_path())
			{
				const auto N = Part.native();
				if (N.empty() || N.back() == L'.' || N.back() == L' ' || N.find_first_of(L":*?\"<>|") != N.npos ||
					std::any_of(N.begin(), N.end(),
						[](wchar_t C)
						{
							return C < 32;
						}))
					throw Error("paths", "/", "Unsupported path component/alternate stream");
				auto Stem = N.substr(0, N.find(L'.'));
				std::transform(Stem.begin(), Stem.end(), Stem.begin(),
					[](wchar_t C)
					{
						return C >= L'a' && C <= L'z' ? C - 32 : C;
					});
				if (Stem == L"CON" || Stem == L"PRN" || Stem == L"AUX" || Stem == L"NUL" ||
					(Stem.size() == 4 && (Stem.starts_with(L"COM") || Stem.starts_with(L"LPT")) &&
						((Stem[3] >= L'1' && Stem[3] <= L'9') || Stem[3] == 0x00b9 || Stem[3] == 0x00b2 || Stem[3] == 0x00b3)))
					throw Error("paths", "/", "Reserved device basename");
			}
			return Out;
		}

		std::optional<BY_HANDLE_FILE_INFORMATION> Identity(const Fs::path& P)
		{
			File F;
			F.Handle = CreateFileW(P.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
			if (F.Handle == INVALID_HANDLE_VALUE)
			{
				const auto Code = GetLastError();
				if (Missing(Code))
					return {};
				Io("CreateFileW (identity)", P, Code);
			}
			BY_HANDLE_FILE_INFORMATION I{};
			if (!GetFileInformationByHandle(F.Handle, &I))
				Io("GetFileInformationByHandle", P, GetLastError());
			F.Close(P);
			return I;
		}

		bool SameFile(const BY_HANDLE_FILE_INFORMATION& A, const BY_HANDLE_FILE_INFORMATION& B)
		{
			return A.dwVolumeSerialNumber == B.dwVolumeSerialNumber && A.nFileIndexHigh == B.nFileIndexHigh && A.nFileIndexLow == B.nFileIndexLow;
		}
	} // namespace

	std::string ReadBytes(const Fs::path& Path, std::size_t Limit)
	{
		File F;
		F.Handle = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (F.Handle == INVALID_HANDLE_VALUE)
			Io("CreateFileW (read)", Path, GetLastError());
		LARGE_INTEGER Size{};
		if (!GetFileSizeEx(F.Handle, &Size))
			Io("GetFileSizeEx", Path, GetLastError());
		if (Size.QuadPart < 0 || static_cast<unsigned long long>(Size.QuadPart) > Limit)
			throw Error("read", Path.string(), "File exceeds byte limit=" + std::to_string(Limit));
		std::string Bytes(static_cast<std::size_t>(Size.QuadPart), '\0');
		for (std::size_t Offset = 0; Offset < Bytes.size();)
		{
			DWORD Count = 0;
			const auto Wanted = static_cast<DWORD>((std::min)(Bytes.size() - Offset, std::size_t{ 1024 * 1024 }));
			if (!ReadFile(F.Handle, Bytes.data() + Offset, Wanted, &Count, nullptr))
				Io("ReadFile", Path, GetLastError());
			if (!Count)
				Io("ReadFile", Path, ERROR_HANDLE_EOF);
			Offset += Count;
		}
		F.Close(Path);
		return Bytes;
	}

	Paths ResolvePaths(const Paths& Input, OutputKind Kind)
	{
		Paths P{ Full(Input.Form), Full(Input.Root), Full(Input.Output) };
		if (!Equal(P.Form.extension(), L".dclForm"))
			throw Error("paths", "/form", "Expected a .dclForm input file");
		auto R = P.Root.begin(), O = P.Output.begin();
		for (; R != P.Root.end(); ++R, ++O)
			if (O == P.Output.end() || !Equal(*R, *O))
				throw Error("paths", "/output", "Output must be inside output-root");
		const auto Extension = Kind != OutputKind::HandlerDeclarations ? L".hpp" : L".inc";
		if (O == P.Output.end() || !Equal(P.Output.extension(), Extension))
			throw Error("paths", "/output",
				Kind != OutputKind::HandlerDeclarations ? "Expected descendant .hpp header" : "Expected descendant .inc handler declarations");
		if (Equal(P.Output, P.Form))
			throw Error("paths", "/output", "Input/output alias");
		for (auto A = P.Output; !A.empty(); A = A.parent_path())
		{
			const auto Attr = GetFileAttributesW(A.c_str());
			if (Attr == INVALID_FILE_ATTRIBUTES)
			{
				const auto Code = GetLastError();
				if (!Missing(Code))
					Io("GetFileAttributesW", A, Code);
			}
			else if ((Attr & FILE_ATTRIBUTE_REPARSE_POINT) || (A == P.Output && (Attr & FILE_ATTRIBUTE_DIRECTORY)) ||
				(A != P.Output && !(Attr & FILE_ATTRIBUTE_DIRECTORY)))
				throw Error("paths", "/output", "Unsupported destination/ancestor type or reparse point");
			if (A == A.root_path())
				break;
		}
		const auto Out = Identity(P.Output);
		if (Out)
		{
			const auto Source = Identity(P.Form);
			if (Source && SameFile(*Out, *Source))
				throw Error("paths", "/output", "Hard-link input/output alias");
		}
		return P;
	}

	namespace
	{
		bool Changed(const Fs::path& Path, std::string_view Candidate, std::string_view Prefix, std::string_view LibraryUnit = {})
		{
			if (const auto Existing = Identity(Path))
			{
				if (Existing->dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT) || Existing->nNumberOfLinks != 1)
					throw Error("write", "/output", "Directory, reparse or hard-linked destination");
				const auto Previous = ReadBytes(Path, SIZE_MAX);
				if (!(LibraryUnit.empty() ? Previous.starts_with(Prefix) : OwnsLibrary(LibraryUnit, Previous)))
					throw Error("ownership", "/output", "Existing output is not owned by this tool/version/unit");
				return Previous != Candidate;
			}
			return true;
		}

		void Write(const Fs::path& Path, std::string_view Candidate)
		{
			Fs::create_directories(Path.parent_path());
			File F;
			F.Handle = CreateFileW(Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (F.Handle == INVALID_HANDLE_VALUE)
				Io("CreateFileW (write)", Path, GetLastError());
			for (std::size_t Offset = 0; Offset < Candidate.size();)
			{
				DWORD Count = 0;
				const auto Wanted = static_cast<DWORD>((std::min)(Candidate.size() - Offset, std::size_t{ 1024 * 1024 }));
				if (!WriteFile(F.Handle, Candidate.data() + Offset, Wanted, &Count, nullptr))
					Io("WriteFile", Path, GetLastError());
				if (!Count)
					Io("WriteFile", Path, ERROR_WRITE_FAULT);
				Offset += Count;
			}
			F.Close(Path);
		}

		struct TModuleFiles
		{
			const Dcl::TEmbeddedForm& Source;
			const Dcl::TFormClassCatalog& Catalog;
			std::map<std::string, std::pair<Fs::path, Dcl::TFormDocument>> Modules;
			std::set<std::string> Stack;

			static Fs::path Relative(const Fs::path& Directory, const std::string& Text)
			{
				return (Directory / Fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(Text.data()), Text.size()))).lexically_normal();
			}

			void Read(const std::string& Name, const Fs::path& File)
			{
				if (Stack.contains(Name))
					throw Error("module", Name, "Cyclic data module reference");
				if (const auto It = Modules.find(Name); It != Modules.end())
				{
					if (It->second.first != File)
						throw Error("module", Name, "Different files use the same module name");
					return;
				}
				const Dcl::TEmbeddedForm Input{ Source.ReadFrame(File), [&](const Fs::path& Path)
					{
						return Source.ReadFrame((File.parent_path() / Path).lexically_normal());
					} };
				auto Definition = Dcl::ReadForm(Input, Catalog, Dcl::Detail::AuthoringLimits);
				const auto& Root = Definition.GetData().Nodes.front();
				if (Root.Class != "TDataModule" || Root.Name != Name)
					throw Error("module", Name, "Expected a TDataModule with this name");
				Check(Definition.GetData(), File.parent_path());
				Modules.try_emplace(Name, File, std::move(Definition));
			}

			void Check(const Dcl::TFormDocumentData& Data, const Fs::path& Directory)
			{
				const auto& Root = Data.Nodes.front();
				if (Root.Class == "TDataModule")
					Stack.insert(Root.Name);
				for (const auto& [Name, File] : Data.Modules)
					Read(Name, Relative(Directory, File));
				for (const auto& Node : Data.Nodes)
				{
					if (Node.Frame && Node.InheritedFrom.empty())
						Check(Node.Frame->Definition->GetData(), Relative(Directory, Node.Frame->File).parent_path());
					for (const auto& P : Node.Properties)
					{
						const auto* R = std::get_if<Dcl::TDocumentReference>(&P.Value);
						if (!R || R->Module.empty())
							continue;
						const auto Location = Node.Name + "." + P.Name;
						const auto Label = R->Module + "." + R->Path;
						if (!Data.Modules.contains(R->Module))
						{
							if (Dcl::Detail::InheritsReference(Data, Node, P.Name, *R))
								continue;
							throw Error("module", Location, "Undeclared module in " + Label);
						}
						const auto& Target = Modules.at(R->Module).second.GetData();
						const auto* Parent = &Target.Nodes.front();
						for (std::string_view Path = R->Path;;)
						{
							const auto Dot = Path.find('.');
							const auto Part = Path.substr(0, Dot);
							const auto It = std::ranges::find_if(Target.Nodes,
								[&](const auto& Child)
								{
									return Child.Name.size() == Part.size() && !_strnicmp(Child.Name.c_str(), Part.data(), Part.size()) &&
										std::ranges::find(Parent->Components, Child.Id) != Parent->Components.end();
								});
							if (It == Target.Nodes.end())
								throw Error("module", Location, "Missing component " + Label);
							Parent = &*It;
							if (Dot == Path.npos)
								break;
							Path.remove_prefix(Dot + 1);
						}
						const auto* Property = Catalog.PropertyClass(Data, Node).FindProperty(P.Name);
						if (const auto* Required = Property->GetReferenceType(); Required && !Catalog.Find(Parent->Class)->IsA(*Required))
							throw Error("module", Location, Label + " requires " + std::string(Required->GetName()) + ", found " + Parent->Class);
					}
				}
				if (Root.Class == "TDataModule")
					Stack.erase(Root.Name);
			}
		};

		std::string Dependency(const Fs::path& Path)
		{
			std::string Text;
			for (char8_t C : Path.lexically_normal().generic_u8string())
			{
				if (C == ' ' || C == '#')
					Text += '\\';
				if (C == '$')
					Text += '$';
				Text += static_cast<char>(C);
			}
			return Text;
		}
	}

	Outcome Publish(const Paths& P, std::string_view Unit, std::string_view Candidate)
	{
		if (!Candidate.starts_with(Marker(Unit)))
			throw Error("write", "/", "Invalid candidate ownership/size");
		if (!Changed(P.Output, Candidate, Marker(Unit)))
			return Outcome::Unchanged;
		Write(P.Output, Candidate);
		return Outcome::Written;
	}

	Outcome Generate(const Paths& Input, std::shared_ptr<const Dcl::TFormComponentSet> Components, OutputKind Kind, bool CMake)
	{
		if (!Components)
			Components = Dcl::GetBuiltinFormComponents();
		const auto P = ResolvePaths(Input, Kind);
		const auto Limit = Dcl::Detail::AuthoringLimits.InputBytes;
		std::map<Fs::path, std::string> SourceFiles;
		Dcl::TEmbeddedForm Source{ ReadBytes(P.Form, Limit), [&](const Fs::path& File)
			{
				auto [It, Inserted] = SourceFiles.try_emplace(File);
				if (Inserted)
					It->second = ReadBytes(P.Form.parent_path() / File, Limit);
				return It->second;
			} };
		const auto Form = Dcl::ReadForm(Source, Components->GetCatalog(), Dcl::Detail::AuthoringLimits);
		TModuleFiles{ Source, Components->GetCatalog(), {}, {} }.Check(Form.GetData(), {});
		auto Stem = P.Output.stem();
		if (Kind == OutputKind::HandlerDeclarations && Equal(Stem.extension(), L".handlers"))
			Stem = Stem.stem();
		const auto Utf8 = Stem.u8string();
		const std::string Unit(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
		const auto Path = P.Output.u8string();
		CheckIdentifier(Unit, std::string_view(reinterpret_cast<const char*>(Path.data()), Path.size()));
		std::string Library;
		const auto Candidate = Render(Form, Unit, *Components, Kind, &Source, &Library);
		if (Kind == OutputKind::HandlerDeclarations || (!CMake && Library.empty()))
			return Publish(P, Unit, Candidate);
		if (Library.empty())
		{
			std::string Unused;
			Library = FormLibrary(Unit, {}, {}, Unused);
		}

		const Fs::path Archive(P.Output.native() + L".lib");
		const Fs::path Depfile(P.Output.native() + L".d");
		const auto Rule = Dependency(P.Output) + ".stamp: ";
		std::string Dependencies;
		if (CMake)
		{
			Dependencies = Rule + Dependency(P.Form);
			for (const auto& Entry : SourceFiles)
				Dependencies += " " + Dependency(P.Form.parent_path() / Entry.first);
			Dependencies += "\n";
		}
		const bool HeaderChanged = Changed(P.Output, Candidate, Marker(Unit));
		const bool ArchiveChanged = Changed(Archive, Library, {}, Unit);
		const bool DependenciesChanged = CMake && Changed(Depfile, Dependencies, Rule);
		if (ArchiveChanged)
			Write(Archive, Library);
		if (DependenciesChanged)
			Write(Depfile, Dependencies);
		if (HeaderChanged)
			Write(P.Output, Candidate);
		return HeaderChanged || ArchiveChanged || DependenciesChanged ? Outcome::Written : Outcome::Unchanged;
	}
} // namespace DclBindings
