#pragma once
#include <dcl/form_files.hpp>
#include <array>

namespace FileFixture
{
	inline unsigned Factories = 0, Accessors = 0;

	inline const Dcl::TClassIdentity& Identity()
	{
		static const Dcl::TClassIdentity Value("DocumentRoot", &Dcl::TComponent::StaticIdentity());
		return Value;
	}

	inline const Dcl::TClassDescriptor& Type()
	{
		static const Dcl::TClassDescriptor Descriptor = []
		{
			using namespace Dcl;
			const std::array Properties{ TPropertyDescriptor(
											 "Text", TValueKind::String,
											 [](const TComponent&) -> TPropertyValue
											 {
												 ++Accessors;
												 throw std::logic_error("Unexpected live getter.");
											 },
											 [](TComponent&, const TPropertyValue&)
											 {
												 ++Accessors;
											 },
											 nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
											 [](TComponent&)
											 {
												 ++Accessors;
											 }),
				TPropertyDescriptor(
					"Number", TValueKind::Integer,
					[](const TComponent&) -> TPropertyValue
					{
						++Accessors;
						return std::int64_t{ 0 };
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
			const std::array Events{ TEventDescriptor("OnAction",
				[](TComponent&) -> TEvent<>&
				{
					++Accessors;
					throw std::logic_error("Unexpected live event accessor.");
				}) };
			const std::array<TPropertyAssignment, 2> Defaults{ { { "Text", TPropertyValue(std::in_place_type<std::string>, "") },
				{ "Number", std::int64_t{ 0 } } } };

			return TClassDescriptor(Identity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()),
				std::vector(Events.begin(), Events.end()), TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), {},
				TVisualCapabilities{ true, true, true });
		}();
		return Descriptor;
	}

	inline Dcl::TFormClassCatalog Catalog()
	{
		const std::array Types{ &Type() };
		Dcl::TClassRegistry Registry;
		Registry.Register(Dcl::TComponent::StaticClass(), nullptr);
		Registry.Register(
			Type(),
			+[](const Dcl::TConstructionContext&) -> Dcl::TComponentPtr<Dcl::TComponent>
			{
				++Factories;
				return {};
			});
		return Dcl::TFormClassCatalog(Registry, Types);
	}

	inline Dcl::TFormDocument Document()
	{
		using namespace Dcl;
		TFormDocument Document;
		auto& Data = Document.GetData();
		Data.Root = "00000000000000000000000000000001";
		auto& Node = Data.Nodes.emplace_back();
		Node.Id = Data.Root;
		Node.Class = "DocumentRoot";
		Node.Name = "Main";
		Node.HasParent = true;
		const TFormValue Text(std::in_place_type<std::string>, "Document ✓ 😀");
		Node.Properties.emplace_back("Text", Text);
		Node.Properties.emplace_back("Number", TFormValue(std::int64_t{ 9007199254740993 }));
		Node.Events.emplace_back("OnAction", "UncompiledDesignSymbol");
		Data.ZOrder.emplace_back(Node.Id);
		return NormalizeForm(Document, Catalog());
	}
}
