#pragma once
#include <dcl/designer_editing.hpp>
#include "../src/core/geometry_value.hpp"
#include <array>
#include <limits>

namespace EditingFixture
{
	using namespace Dcl;
	inline unsigned Factories = 0, Accessors = 0, Validations = 0;

	inline TComponentPtr<TComponent> RefuseLiveFactory(const TConstructionContext&)
	{
		++Factories;
		return {};
	}

	inline constexpr std::string_view Root = "00000000000000000000000000000001";
	inline constexpr std::string_view First = "00000000000000000000000000000002";
	inline constexpr std::string_view Second = "00000000000000000000000000000003";

	inline void ValidateGeometry(const TPropertyValue& Value)
	{
		++Validations;
		Detail::ValidateControlGeometryValue(std::get<TControlGeometry>(Value));
	}

	inline const TClassIdentity& BaseIdentity()
	{
		static const TClassIdentity Identity("EditingControl", &TComponent::StaticIdentity());
		return Identity;
	}

	inline const TClassDescriptor& Base()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Properties{ TPropertyDescriptor(
											 "Caption", TValueKind::String,
											 [](const TComponent&) -> TPropertyValue
											 {
												 ++Accessors;
												 throw std::logic_error("Live getter.");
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
					"Geometry", TValueKind::Geometry,
					[](const TComponent&) -> TPropertyValue
					{
						++Accessors;
						throw std::logic_error("Live geometry getter.");
					},
					[](TComponent&, const TPropertyValue&)
					{
						++Accessors;
					},
					nullptr, TPropertyRole::PersistentValue, &ValidateGeometry, nullptr,
					[](TComponent&)
					{
						++Accessors;
					}),
				TPropertyDescriptor(
					"Transient", TValueKind::Integer,
					[](const TComponent&) -> TPropertyValue
					{
						++Accessors;
						return std::int64_t{ 0 };
					},
					[](TComponent&, const TPropertyValue&)
					{
						++Accessors;
					}),
				TPropertyDescriptor(
					"ReadOnly", TValueKind::Integer,
					[](const TComponent&) -> TPropertyValue
					{
						++Accessors;
						return std::int64_t{ 0 };
					},
					nullptr) };
			const std::array<TPropertyAssignment, 2> Defaults{ { { "Caption", TPropertyValue(std::in_place_type<std::string>, "") },
				{ "Geometry", TControlGeometry(TChildGeometry{ { 10, 20 }, 80, 24 }) } } };

			return TClassDescriptor(BaseIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
				TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, false, false });
		}();
		return Type;
	}

	inline const TClassIdentity& FormIdentity()
	{
		static const TClassIdentity Identity("EditingForm", &BaseIdentity());
		return Identity;
	}

	inline const TClassDescriptor& Form()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			return TClassDescriptor(FormIdentity(), &Base(), {}, {}, TClassConstruction::Concrete,
				{ TPropertyAssignment{ "Geometry", TControlGeometry(TFormGeometry{ { 10, 20 }, { 80, 24 } }) } }, {},
				TVisualCapabilities{ true, true, true });
		}();
		return Type;
	}

	inline const TClassIdentity& ButtonIdentity()
	{
		static const TClassIdentity Identity("EditingButton", &BaseIdentity());
		return Identity;
	}

	inline const TClassDescriptor& Button()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Events{ TEventDescriptor("OnClick",
				[](TComponent&) -> TEvent<>&
				{
					++Accessors;
					throw std::logic_error("Live event accessor.");
				}) };

			return TClassDescriptor(ButtonIdentity(), &Base(), {}, std::vector(Events.begin(), Events.end()), TClassConstruction::Concrete);
		}();
		return Type;
	}

	inline TFormClassCatalog Catalog()
	{
		const std::array Types{ &Form(), &Button() };
		TClassRegistry Registry;
		Registry.Register(TComponent::StaticClass(), nullptr);
		Registry.Register(Base(), nullptr);
		Registry.Register(Form(), &RefuseLiveFactory);
		Registry.Register(Button(), &RefuseLiveFactory);
		return TFormClassCatalog(Registry, Types);
	}

	inline TFormDocument Document()
	{
		TFormDocument Result;
		auto& Data = Result.GetData();
		Data.Root = Root;
		auto& FormNode = Data.Nodes.emplace_back();
		FormNode.Id = Root;
		FormNode.Class = "EditingForm";
		FormNode.Name = "Main";
		FormNode.HasParent = true;
		FormNode.Components.emplace_back(First);
		FormNode.Components.emplace_back(Second);
		for (auto Id : { First, Second })
		{
			auto& Child = Data.Nodes.emplace_back();
			Child.Id = Id;
			Child.Class = "EditingButton";
			Child.Name = Id == First ? "Button1" : "Button2";
			Child.HasParent = true;
			Child.Parent = TDocumentReference(Root);
			Child.Events.emplace_back("OnClick", "OnApply");
		}
		auto& Order = Data.ZOrder.emplace_back(Root);
		Order.Children.emplace_back(First);
		Order.Children.emplace_back(Second);
		return NormalizeForm(Result, Catalog());
	}

	inline const TFormNode& Node(const TFormDocument& Document, std::string_view Id)
	{
		for (const auto& Entry : Document.GetData().Nodes)
		{
			if (Entry.Id == Id)
			{
				return Entry;
			}
		}
		throw std::logic_error("Missing fixture node.");
	}

	inline const TFormValue& Value(const TFormDocument& Document, std::string_view Id, std::string_view Name)
	{
		for (const auto& Property : Node(Document, Id).Properties)
		{
			if (Property.Name == Name)
			{
				return Property.Value;
			}
		}
		throw std::logic_error("Missing fixture property.");
	}

	inline TFormProperty Caption(std::string_view Text)
	{
		return TFormProperty("Caption", TFormValue(std::in_place_type<std::string>, Text));
	}

	inline void Change(TEditingSession& Session, std::string_view Name)
	{
		auto Edit = Session.BeginEdit(Name);
		Edit.Rename(First, Name);
		if (!Session.Commit(std::move(Edit)))
		{
			throw std::logic_error("Expected changed edit.");
		}
	}
}
