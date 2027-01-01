#include "../../src/platform/windows/component_presentation_validation.hpp"
#include "component_catalog.hpp"
#include "text_conversion.hpp"
#include "../core/editing_eligibility.hpp"
#include "stock_toolbox.hpp"
#include <algorithm>
#include <array>
#include <system_error>

namespace DclDesigner
{
	std::span<const TComponentPresentation> TDesignerComponentCatalog::Builtins()
	{
		return Toolbox::StockComponents();
	}

	TDesignerComponentCatalog::TDesignerComponentCatalog(
		const Dcl::TClassRegistry& Registry, HINSTANCE Module, std::span<const TComponentPresentation> Presentation)
	{
		std::vector<const Dcl::TClassDescriptor*> Classes(0);
		Entries_.reserve(Presentation.size());
		Classes.reserve(Presentation.size());
		unsigned Roots = 0;
		for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
		{
			const auto& Type = Registry.GetClass(I);
			const auto Found = std::find_if(Presentation.begin(), Presentation.end(),
				[&](const auto& P)
				{
					return P.ClassName == Type.GetName();
				});
			if (Found == Presentation.end())
				continue;
			if (std::count_if(Presentation.begin(), Presentation.end(),
					[&](const auto& P)
					{
						return P.ClassName == Type.GetName();
					}) != 1)
				throw std::invalid_argument("Duplicate component presentation.");
			auto Normalized = *Found;
			Normalized.ResourceModule = Found->ResourceModule ? Found->ResourceModule : (Module ? Module : GetModuleHandleW(nullptr));
			Dcl::Detail::ValidateComponentPresentation(Registry, Type, Normalized);
			const auto Caps = Type.GetVisualCapabilities();
			if (Caps.TopLevelOnly)
			{
				Root_ = Entries_.size();
				++Roots;
			}

			// A provider can join a stock page or order its own pages after the stock ones.
			const auto Page = Toolbox::PageIndex(Found->Category);
			const std::uint64_t Order =
				Page < std::size(Toolbox::ToolboxPages) ? Page : std::size(Toolbox::ToolboxPages) + std::uint64_t{ Found->CategoryOrder };
			Entries_.push_back({ &Type, std::wstring(Found->DisplayName), std::wstring(Found->Category), Order, Found->IconResource,
				std::string(Found->NameSeed), Entries_.size(), std::wstring(Found->PlacementCaption), Found->ToolboxPlaceable, Found->TrayItem,
				Normalized.ResourceModule, Found->Tags, Found->Keywords });
			auto& Tags = Entries_.back().Tags;
			if (Caps.AcceptsChildren)
				Tags.emplace_back(L"Container");
			if (Found->TrayItem && !Caps.Visual)
				Tags.emplace_back(L"Nonvisual");
			Classes.push_back(&Type);
		}
		if (Entries_.size() != Presentation.size())
			throw std::invalid_argument("Component presentation names an unregistered class.");
		if (Roots != 1)
			throw std::invalid_argument("Designer catalog requires exactly one root class.");
		Forms_.emplace(Registry, Classes);
	}

	const TDesignerComponentEntry& TDesignerComponentCatalog::Find(std::string_view ClassName) const
	{
		for (const auto& Entry : Entries_)
			if (Entry.Type->GetName() == ClassName)
				return Entry;
		throw std::invalid_argument("Document class is outside the designer component catalog.");
	}

	std::wstring TDesignerComponentCatalog::NodeDisplayName(const Dcl::TFormNode& Node) const
	{
		return Node.Opaque ? DisplayWide(Node.Class) + L" (unavailable)" : RequireNodeEntry(Node, "display class").DisplayName;
	}

	std::size_t TDesignerComponentCatalog::NodeImageIndex(const Dcl::TFormNode& Node) const
	{
		return Node.Opaque ? Find("TComponent").ImageIndex : RequireNodeEntry(Node, "display icon").ImageIndex;
	}

	bool TDesignerComponentCatalog::IsTrayNode(const Dcl::TFormNode& Node) const
	{
		return Node.Opaque ? !Node.HasParent : RequireNodeEntry(Node, "display component tray").TrayItem;
	}

	const TDesignerComponentEntry& TDesignerComponentCatalog::RequireNodeEntry(const Dcl::TFormNode& Node, std::string_view Operation) const
	{
		(void)Dcl::Detail::RequireEditingClass(GetFormCatalog(), Node, Operation);
		return Find(Node.Class);
	}
}
