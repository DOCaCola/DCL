#pragma once
#include "text_edit_document.hpp"

namespace ComboFixture
{
	inline constexpr auto Root = TextEditFixture::Root;
	inline constexpr auto Combo = TextEditFixture::Edit;

	inline Dcl::TFormDocument Document(std::initializer_list<Dcl::TFormProperty> Properties = {}, std::initializer_list<Dcl::TFormEvent> Events = {})
	{
		auto Result = TextEditFixture::Document(Properties, Events);
		Result.GetData().Nodes[1].Class = "TComboBox";
		Result.GetData().Nodes[1].Name = "ComboBox1";
		return Result;
	}

	inline Dcl::TFormStringList Strings(std::initializer_list<std::string_view> Values)
	{
		return Dcl::TFormStringList(std::span<const std::string_view>(Values.begin(), Values.size()));
	}
}
