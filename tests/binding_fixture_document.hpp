#pragma once
#include <dcl/forms.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <cstdio>

namespace BindingFixtures
{
	inline Dcl::TFormClassCatalog FixtureCatalog()
	{
		const std::array Types{ &Dcl::TComponent::StaticClass(), &Dcl::TForm::StaticClass(), &Dcl::TPanel::StaticClass(),
			&Dcl::TButton::StaticClass(), &Dcl::TLabel::StaticClass(), &Dcl::TListBox::StaticClass(), &Dcl::TCheckBox::StaticClass(),
			&Dcl::TGroupBox::StaticClass(), &Dcl::TRadioButton::StaticClass(), &Dcl::TRadioGroup::StaticClass() };
		return Dcl::TFormClassCatalog(Types);
	}

	inline constexpr char ButtonId[] = "00000000000000000000000000000003";
	inline constexpr char StatusId[] = "00000000000000000000000000000004";

	inline std::string Raw(const std::filesystem::path& P)
	{
		std::ifstream F(P, std::ios::binary);
		if (!F)
			throw std::runtime_error("Fixture read failed");
		return { std::istreambuf_iterator<char>(F), std::istreambuf_iterator<char>() };
	}

	inline void Write(const std::filesystem::path& P, std::string_view Bytes)
	{
		std::filesystem::create_directories(P.parent_path());
		if (std::filesystem::exists(P) && Raw(P) == Bytes)
			return;
		std::ofstream F(P, std::ios::binary | std::ios::trunc);
		F.write(Bytes.data(), Bytes.size());
		F.close();
		if (!F)
			throw std::runtime_error("Fixture write failed");
	}

	inline Dcl::TFormDocument Small()
	{
		auto D = Dcl::ReadForm(Raw(std::filesystem::path(DCL_FIXTURES) / "ownership-parent.dclForm"), FixtureCatalog());
		// All of this remains form data, including text that looks like C++.
		const std::string Text = "✓ 😀 quotes \" ; } // #include <missing>\n#error invalid source\n";
		for (auto& Property : D.GetData().Nodes[0].Properties)
			if (Property.Name == "Caption")
				Property.Value = Text;
		Dcl::TFormNode List;
		List.Id = "00000000000000000000000000000005";
		List.Class = "TListBox";
		List.Name = "MultiChoice";
		List.HasParent = true;
		List.Parent = Dcl::TDocumentReference(D.GetData().Root);
		List.Properties = { { "Items", Dcl::TFormStringList(std::array<std::string_view, 3>{ "a", "b", "c" }) },
			{ "SelectionMode", std::int64_t{ 3 } }, { "SelectedIndices", Dcl::TIndexSet{ 0, 2 } } };
		D.GetData().Nodes[0].Components.push_back(List.Id);
		for (auto& Order : D.GetData().ZOrder)
			if (Order.Container == D.GetData().Root)
				Order.Children.push_back(List.Id);
		D.GetData().Nodes.push_back(std::move(List));
		{
			Dcl::TFormNode N;
			N.Id = "00000000000000000000000000000006";
			N.Class = "TCheckBox";
			N.Name = "Check";
			N.HasParent = true;
			N.Parent = Dcl::TDocumentReference(D.GetData().Root);
			N.Properties = { { "State", std::int64_t{ 2 } } };
			D.GetData().Nodes[0].Components.push_back(N.Id);
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == D.GetData().Root)
					O.Children.push_back(N.Id);
			D.GetData().Nodes.push_back(std::move(N));
		}
		{
			Dcl::TFormNode N;
			N.Id = "00000000000000000000000000000007";
			N.Class = "TGroupBox";
			N.Name = "Frame";
			N.HasParent = true;
			N.Parent = Dcl::TDocumentReference(D.GetData().Root);
			D.GetData().Nodes[0].Components.push_back(N.Id);
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == D.GetData().Root)
					O.Children.push_back(N.Id);
			D.GetData().ZOrder.emplace_back(N.Id);
			D.GetData().Nodes.push_back(std::move(N));
		}
		{
			Dcl::TFormNode N;
			N.Id = "00000000000000000000000000000008";
			N.Class = "TRadioButton";
			N.Name = "Radio";
			N.HasParent = true;
			N.Parent = Dcl::TDocumentReference("00000000000000000000000000000007");
			N.Properties = { { "Checked", true } };
			D.GetData().Nodes[0].Components.push_back(N.Id);
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == "00000000000000000000000000000007")
					O.Children.push_back(N.Id);
			D.GetData().Nodes.push_back(std::move(N));
		}
		{
			Dcl::TFormNode N;
			N.Id = "00000000000000000000000000000009";
			N.Class = "TRadioGroup";
			N.Name = "Choices";
			N.HasParent = true;
			N.Parent = Dcl::TDocumentReference(D.GetData().Root);
			N.Properties = { { "Items", Dcl::TFormStringList(std::array<std::string_view, 2>{ "one", "two" }) }, { "ItemIndex", std::int64_t{ 1 } } };
			D.GetData().Nodes[0].Components.push_back(N.Id);
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == D.GetData().Root)
					O.Children.push_back(N.Id);
			D.GetData().Nodes.push_back(std::move(N));
		}
		return Dcl::NormalizeForm(D, FixtureCatalog());
	}

	inline Dcl::TFormDocument Large(std::size_t Target)
	{
		using namespace Dcl;
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = "00000000000000000000000000000001";
		auto& R = Data.Nodes.emplace_back();
		R.Id = Data.Root;
		R.Class = "TForm";
		R.Name = "Large";
		R.HasParent = true;
		Data.ZOrder.emplace_back(Data.Root);
		for (unsigned I = 2; I <= 17; ++I)
		{
			char Id[33];
			std::snprintf(Id, sizeof(Id), "%032x", I);
			Data.Nodes.front().Components.emplace_back(Id);
			Data.ZOrder.front().Children.emplace_back(Id);
			auto& N = Data.Nodes.emplace_back();
			N.Id = Id;
			N.Class = "TLabel";
			N.Name = "Text" + std::to_string(I);
			N.HasParent = true;
			N.Parent = TDocumentReference(Data.Root);
			N.Properties.emplace_back("Caption", TFormValue(std::string("a")));
		}
		const auto Base = WriteForm(D, FixtureCatalog()).size();
		if (Target < Base)
			throw std::invalid_argument("Fixture target below overhead");
		auto Remaining = Target - Base;
		for (std::size_t I = 1; I < Data.Nodes.size() && Remaining; ++I)
		{
			const auto Count = (std::min)(std::size_t{ 1024 * 1024 - 1 }, Remaining);
			Data.Nodes[I].Properties[0].Value = std::string(Count + 1, 'a');
			Remaining -= Count;
		}
		if (Remaining)
			throw std::invalid_argument("Fixture cannot reach target");
		return NormalizeForm(D, FixtureCatalog());
	}
} // namespace BindingFixtures
