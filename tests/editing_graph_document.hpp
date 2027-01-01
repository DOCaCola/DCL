#pragma once
#include "editing_document.hpp"

namespace GraphFixture
{
	using namespace Dcl;
	using namespace EditingFixture;

	inline const TClassIdentity& PanelIdentity()
	{
		static const TClassIdentity Identity("EditingPanel", &BaseIdentity());
		return Identity;
	}

	inline const TClassDescriptor& Panel()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			return TClassDescriptor(PanelIdentity(), &Base(), {}, {}, TClassConstruction::Concrete, {}, {}, TVisualCapabilities{ true, true, false });
		}();
		return Type;
	}

	inline const TClassIdentity& DataIdentity()
	{
		static const TClassIdentity Identity("EditingData", &TComponent::StaticIdentity());
		return Identity;
	}

	inline const TClassDescriptor& DataType()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Properties{ TPropertyDescriptor(
											 "Link", TValueKind::ComponentReference,
											 [](const TComponent&) -> TPropertyValue
											 {
												 ++Accessors;
												 return TComponentRef<TComponent>{};
											 },
											 [](TComponent&, const TPropertyValue&)
											 {
												 ++Accessors;
											 },
											 &PanelIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
											 [](TComponent&)
											 {
												 ++Accessors;
											 }),
				TPropertyDescriptor(
					"Text", TValueKind::Utf16String,
					[](const TComponent&) -> TPropertyValue
					{
						++Accessors;
						return TPropertyValue(std::in_place_type<std::wstring>, L"");
					},
					[](TComponent&, const TPropertyValue&)
					{
						++Accessors;
					},
					nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent&)
					{
						++Accessors;
					}) };
			const std::array<TPropertyAssignment, 2> Defaults{ { { "Link", TComponentRef<TComponent>{} },
				{ "Text", TPropertyValue(std::in_place_type<std::wstring>, L"Default ✓ 😀") } } };

			return TClassDescriptor(DataIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
		}();
		return Type;
	}

	inline TFormClassCatalog Classes()
	{
		const std::array Types{ &Form(), &Button(), &Panel(), &DataType() };
		TClassRegistry Registry;
		Registry.Register(TComponent::StaticClass(), nullptr);
		Registry.Register(Base(), nullptr);
		Registry.Register(Form(), &RefuseLiveFactory);
		Registry.Register(Button(), &RefuseLiveFactory);
		Registry.Register(Panel(), &RefuseLiveFactory);
		Registry.Register(DataType(), &RefuseLiveFactory);
		return TFormClassCatalog(Registry, Types);
	}

	inline constexpr std::string_view PanelId = "00000000000000000000000000000004";
	inline constexpr std::string_view DataId = "00000000000000000000000000000005";

	inline TFormDocument Graph()
	{
		auto Result = Document();
		auto& Data = Result.GetData();
		Data.Nodes[0].Components.emplace_back(PanelId);
		Data.Nodes[0].Components.emplace_back(DataId);
		auto& Container = Data.Nodes.emplace_back();
		Container.Id = PanelId;
		Container.Class = "EditingPanel";
		Container.Name = "Panel1";
		Container.HasParent = true;
		Container.Parent = TDocumentReference(Root);
		auto& Nonvisual = Data.Nodes.emplace_back();
		Nonvisual.Id = DataId;
		Nonvisual.Class = "EditingData";
		Nonvisual.Name = "Data1";
		Nonvisual.Properties.emplace_back("Link", TFormValue(std::in_place_type<TDocumentReference>, PanelId));
		Data.Nodes[1].Parent = TDocumentReference(PanelId);
		Data.ZOrder[0].Children.clear();
		Data.ZOrder[0].Children.emplace_back(Second);
		Data.ZOrder[0].Children.emplace_back(PanelId);
		Data.ZOrder.emplace_back(PanelId).Children.emplace_back(First);
		return NormalizeForm(Result, Classes());
	}

	inline const TFormZOrder& Visual(const TFormDocument& Document, std::string_view Id)
	{
		for (const auto& Entry : Document.GetData().ZOrder)
		{
			if (Entry.Container == Id)
			{
				return Entry;
			}
		}
		throw std::logic_error("Missing visual order.");
	}

	inline TFormProperty Link(std::optional<std::string_view> Id)
	{
		if (Id)
		{
			return TFormProperty("Link", TFormValue(std::in_place_type<TDocumentReference>, *Id));
		}
		return TFormProperty("Link", TFormValue(std::in_place_type<TDocumentReference>));
	}
}
