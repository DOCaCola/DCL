#pragma once
#include "text_edit_document.hpp"

namespace ListFixture
{
	inline constexpr auto Root = TextEditFixture::Root;
	inline constexpr auto List = TextEditFixture::Edit;

	inline Dcl::TFormDocument Document(std::initializer_list<Dcl::TFormProperty> Properties = {}, std::initializer_list<Dcl::TFormEvent> Events = {})
	{
		auto Result = TextEditFixture::Document(Properties, Events);
		Result.GetData().Nodes[1].Class = "TListBox";
		Result.GetData().Nodes[1].Name = "ListBox1";
		return Result;
	}

	inline Dcl::TFormStringList Strings(std::initializer_list<std::string_view> Values)
	{
		return Dcl::TFormStringList(std::span<const std::string_view>(Values.begin(), Values.size()));
	}
}
