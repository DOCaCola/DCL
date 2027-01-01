#pragma once
// Private tool implementation shared only with its focused tests.
#include "../../src/persistence/authoring_limits.hpp"
#include <dcl/form_files.hpp>
#include <dcl/form_components.hpp>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
#include <windows.h>

namespace DclBindings
{

	std::string ByteReader(std::string_view Name, std::string_view Bytes);

	class Error : public std::runtime_error
	{
	public:
		Error(std::string_view Phase, std::string_view Path, std::string_view Detail);
	};

	void CheckIdentifier(std::string_view Name, std::string_view Path);
	Dcl::TFormClassCatalog Catalog();
	enum class OutputKind
	{
		Header,
		HandlerDeclarations
	};

	struct TFormData
	{
		std::string Binary, Wide;

		static std::size_t Append(std::string& Block, std::string_view Bytes);
	};

	std::string FormLibrary(std::string_view Unit, std::string_view Documents, const TFormData&, std::string& Declarations);
	bool OwnsLibrary(std::string_view Unit, std::string_view Library);
	std::string RenderCompiled(const Dcl::TFormDocument&, const Dcl::TFormComponentSet&, TFormData*);
	std::string Render(const Dcl::TFormDocument& Document, std::string Unit,
		const Dcl::TFormComponentSet& Components = *Dcl::GetBuiltinFormComponents(), OutputKind Kind = OutputKind::Header,
		const Dcl::TEmbeddedForm* Source = nullptr, std::string* Library = nullptr);
	std::string Marker(std::string_view Unit);
	std::string ReadBytes(const std::filesystem::path& Path, std::size_t Limit);
	enum class Outcome
	{
		Unchanged,
		Written
	};

	struct Paths
	{
		std::filesystem::path Form, Root, Output;
	};

	Paths ResolvePaths(const Paths& Input, OutputKind Kind = OutputKind::Header);
	Outcome Publish(const Paths& Resolved, std::string_view Unit, std::string_view Candidate);
	Outcome Generate(
		const Paths& Input, std::shared_ptr<const Dcl::TFormComponentSet> Components = {}, OutputKind Kind = OutputKind::Header, bool CMake = false);
} // namespace DclBindings
