#include <dcl/form_files.hpp>
#include "form_file_document.hpp"
#ifdef _WINDOWS_
#error FormFiles public consumer must not receive Windows headers.
#endif
int main(int Count, char** Arguments)
{
	if (Count != 2)
	{
		return 2;
	}
	const auto Catalog = FileFixture::Catalog();
	const auto Document = FileFixture::Document();
	Dcl::SaveFormFile(Arguments[1], Document, Catalog);
	return Dcl::ReadFormFile(Arguments[1], Catalog) == Document ? 0 : 1;
}
