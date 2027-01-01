#include <dcl/windows_modern.hpp>
#include <dcl/package_abi.h>
#include <dcl/windows_ole.hpp>
#include <ranges>
#include <dcl/windows_action_bands.hpp>
#include <dcl/windows_button_groups.hpp>
#include "../../src/platform/windows/property_grid_choices.hpp"
#include "../../src/platform/windows/color_editor_values.hpp"
#include "../../src/platform/windows/scrolling_access.hpp"
#include "shell.hpp"
#include "../../src/form_files/form_path.hpp"
#include "../../src/persistence/authoring_limits.hpp"
#include "../../src/persistence/form_tab_order.hpp"
#include "../../src/persistence/module_reference.hpp"
#include "../core/page_containment.hpp"
#include "../../src/core/container_capacity.hpp"
#include "../../src/core/accessibility_access.hpp"
#include "../../src/platform/windows/window_geometry.hpp"
#include "../../src/platform/windows/control_access.hpp"
#include "../../src/platform/windows/editor_layout.hpp"
#include "../../src/platform/windows/list_data_dialog_access.hpp"
#include "text_conversion.hpp"
#include "preview_projection.hpp"
#include "../core/editing_eligibility.hpp"
#include "../core/child_adoption.hpp"
#include <dcl/windows_custom.hpp>
#include <dcl/component_graph.hpp>
#include <windowsx.h>
#include <dcl/designer_fragments.hpp>
#include <dcl/windows_layout_panels.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_band_controls.hpp>
#include "../core/panel_placement.hpp"
#include "../../src/platform/windows/clipboard.hpp"
#include "../../src/platform/windows/owned_forms_access.hpp"
#include "../../src/platform/windows/deferred_access.hpp"
#include "../../src/platform/windows/command_glyphs.hpp"
#include "../../src/platform/windows/layout_access.hpp"
#include "../../src/platform/windows/pages_access.hpp"
#include "../../src/platform/windows/tree_access.hpp"
#include "../../src/platform/windows/image_revision.hpp"
#include "../../src/platform/windows/image_edit_profile.hpp"
#include "../../src/core/component_metadata.hpp"
#include "../../src/persistence/component_closure.hpp"
#include "probe_ready.hpp"
#include "window_messages.hpp"
#include <commctrl.h>
#include "../../src/persistence/value_conversion.hpp"
#include "../../src/persistence/validation_dependencies.hpp"
#include "../../src/form_files/file_bytes.hpp"
#include "../../src/forms/capture_identity.hpp"
#include <algorithm>
#include <unordered_map>
#include <set>
#include <charconv>
#include <utility>
#include <system_error>

namespace DclDesigner
{
	using namespace Dcl;

	namespace
	{
		std::vector<TComponentPresentation> DesignerPresentations(std::span<const TComponentPresentation> Additional)
		{
			const auto Standard = TDesignerComponentCatalog::Builtins();
			std::vector<TComponentPresentation> Result(Standard.begin(), Standard.end());
			Result.insert(Result.end(), Additional.begin(), Additional.end());
			return Result;
		}

		bool Presentable(std::wstring_view Text)
		{
			return Text.find_first_of(std::wstring_view(L"\0\r\n", 3)) == Text.npos;
		}

		const TFormNode& Node(const TFormDocument& Document, std::string_view Id)
		{
			for (const auto& Value : Document.GetData().Nodes)
			{
				if (Value.Id == Id)
				{
					return Value;
				}
			}
			throw std::logic_error("Selected document ID is unavailable.");
		}

		std::wstring OwnerPath(const TFormDocument& Document, std::string Id)
		{
			std::wstring Path;
			for (;;)
			{
				const auto& Part = Node(Document, Id);
				const auto Label = Wide(Part.Name.empty() ? Part.Class : Part.Name);
				Path = Path.empty() ? Label : Label + L"/" + Path;
				const auto Owner = std::find_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
					[&](const auto& Parent)
					{
						return std::find(Parent.Components.begin(), Parent.Components.end(), Id) != Parent.Components.end();
					});
				if (Owner == Document.GetData().Nodes.end())
					break;
				Id = Owner->Id;
			}
			return Path;
		}

		TFormValue Value(const TFormNode& Node, const TClassDescriptor& Type, std::string_view Name)
		{
			for (const auto& Property : Node.Properties)
			{
				if (Property.Name == Name)
				{
					return Property.Value;
				}
			}
			const auto* Default = Type.FindDefault(Name);
			if (!Default)
			{
				throw std::logic_error("Inspector property has no default.");
			}
			return Detail::ConvertPropertyValue(*Default);
		}

		struct TDocumentPopup
		{
			const TFormNode* Provider = nullptr;
			const TFormNode* Unavailable = nullptr;
			std::string Menu;
		};

		TDocumentPopup EffectiveControlPopup(const TFormDocument& Document, const TFormClassCatalog& Catalog, const TFormNode& Source)
		{
			for (auto* Current = &Source; Current;)
			{
				if (Current->Opaque)
					return { nullptr, Current, {} };
				const auto& Type = Detail::RequireEditingClass(Catalog, *Current, "resolve inherited popup");
				if (Type.FindProperty("ContextMenu"))
				{
					const auto Menu = std::get<TDocumentReference>(Value(*Current, Type, "ContextMenu"));
					if (Menu.Id)
						return { Current, nullptr, *Menu.Id };
				}
				if (Type.IsA(TForm::StaticIdentity()) || !Current->Parent.Id)
					break;
				Current = &Node(Document, *Current->Parent.Id);
			}
			return {};
		}

		std::string MenuRootForNode(const TFormDocument& Document, std::string_view Id)
		{
			const auto& Nodes = Document.GetData().Nodes;
			auto Current = std::find_if(Nodes.begin(), Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Id;
				});
			if (Current == Nodes.end())
				return {};
			if (Current->Class == "TRibbon")
				return Current->Id;
			const bool Header = Current->Class == "TRibbonApplicationMenuBar" || Current->Class == "TRibbonQuickAccessToolbar";
			if ((Current->Class == "TRibbonPage" || Header) && Current->Parent.Id)
				return *Current->Parent.Id;
			if (Current->Class == "TRibbonGroup" && Current->Parent.Id)
			{
				const auto& Page = Node(Document, *Current->Parent.Id);
				return Page.Parent.Id.value_or("");
			}
			if (Current->Class == "TActionToolBar" || Current->Class == "TActionMainMenuBar" || Current->Class == "TPopupActionBar")
			{
				const auto& Type = Current->Class == "TPopupActionBar" ? TPopupActionBar::StaticClass() : TCustomActionBar::StaticClass();
				const auto Source = std::get<TDocumentReference>(Value(*Current, Type, "ActionBar"));
				if (!Source.Id)
					return {};
				Current = std::ranges::find(Nodes, *Source.Id, &TFormNode::Id);
				if (Current == Nodes.end())
					return {};
			}
			if (Current->Class != "TMainMenu" && Current->Class != "TContextMenu" && Current->Class != "TMenuItem" &&
				Current->Class != "TActionManager" && Current->Class != "TActionBarItem" && Current->Class != "TActionClientItem" &&
				Current->Class != "TAction")
				return {};
			for (;;)
			{
				if (Current->Class == "TMainMenu" || Current->Class == "TContextMenu" || Current->Class == "TActionManager")
					return Current->Id;
				const auto Owner = std::find_if(Nodes.begin(), Nodes.end(),
					[&](const auto& N)
					{
						return std::find(N.Components.begin(), N.Components.end(), Current->Id) != N.Components.end();
					});
				if (Owner == Nodes.end())
					return {};
				Current = Owner;
			}
		}

		std::string ToolbarForNode(const TFormDocument& Document, std::string_view Id)
		{
			const auto& Nodes = Document.GetData().Nodes;
			const auto At = std::find_if(Nodes.begin(), Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Id;
				});
			if (At == Nodes.end())
				return {};
			if (At->Class == "TToolBar")
				return At->Id;
			if (At->Class != "TToolBarButton")
				return {};
			for (const auto& N : Nodes)
				if (N.Class == "TToolBar" && std::find(N.Components.begin(), N.Components.end(), Id) != N.Components.end())
					return N.Id;
			return {};
		}

		std::size_t MenuKindImage(const TDesignerComponentCatalog& Catalog, TMenuItemKind Kind)
		{
			switch (Kind)
			{
				case TMenuItemKind::Command:
					return Catalog.Find("TMenuItem").ImageIndex;
				case TMenuItemKind::Separator:
					return Catalog.GetCount() + 1;
				case TMenuItemKind::Submenu:
					return Catalog.GetCount() + 2;
			}
			throw std::logic_error("Menu presentation kind is invalid.");
		}

		TFormDocument EmptyDocument(const TDesignerComponentEntry& Entry)
		{
			TFormDocument Result;
			auto& Data = Result.GetData();
			Data.Root = "00000000000000000000000000000001";
			auto& Root = Data.Nodes.emplace_back();
			Root.Id = Data.Root;
			Root.Class = Entry.Type->GetName();
			Root.Name = Entry.NameSeed + "1";
			if (Root.Class == "TDataModule")
				return Result;
			Root.HasParent = true;
			Root.Properties.emplace_back("Caption", Root.Name);
			auto Geometry = std::get<TControlGeometry>(*Entry.Type->FindDefault("Geometry"));
			if (auto* Form = std::get_if<TFormGeometry>(&Geometry))
				Form->ClientSize = { 400, 300 };
			else
				Geometry = TChildGeometry{ { 0, 0 }, 400, 300 };
			Root.Properties.emplace_back("Geometry", TControlGeometry{ Geometry });
			Data.ZOrder.emplace_back(Data.Root);
			return Result;
		}

		bool SamePath(const std::filesystem::path& A, const std::filesystem::path& B)
		{
			const auto Key = [](std::wstring_view Text)
			{
				bool Unc = false;
				if (Text.starts_with(L"\\\\?\\"))
				{
					Text.remove_prefix(4);
					if (Text.size() >= 4 && CompareStringOrdinal(Text.data(), 4, L"UNC\\", 4, TRUE) == CSTR_EQUAL)
					{
						Text.remove_prefix(4);
						Unc = true;
					}
				}
				else if (Text.starts_with(L"\\\\"))
				{
					Text.remove_prefix(2);
					Unc = true;
				}
				return std::pair{ Text, Unc };
			};
			const auto [First, FirstUnc] = Key(A.native());
			const auto [Second, SecondUnc] = Key(B.native());
			return FirstUnc == SecondUnc &&
				CompareStringOrdinal(First.data(), static_cast<int>(First.size()), Second.data(), static_cast<int>(Second.size()), TRUE) ==
				CSTR_EQUAL;
		}

		std::wstring Diagnostic(const TFormError& Error)
		{
			const auto& D = Error.GetDiagnostic();
			std::wstring Component;
			if (!D.ComponentId.empty())
				Component = L"\nComponent " + Wide(D.ComponentId) + L" (" + Wide(D.ComponentClass) + L")";
			auto Text =
				L"Document validation: " + Wide(D.Path) + Component + L"\nExpected " + Wide(D.Expected) + L"; received " + Wide(D.Actual) + L".";
			if (D.Cause)
				try
				{
					Text += L"\nValidation: " + ErrorText(D.Cause);
				}
				catch (...)
				{
					Text += L"\nValidation: nonstandard component validation failure.";
				}
			return Text + L" Correct the property value and accept again.";
		}

		struct TObsolete
		{
		};
	}

#include "preview_projection.inc"

	TCanvas::TCanvas(TConstructionKey Key, TDesignerShell& Shell)
		: TDesignSurface(Key)
		, Shell_(Shell)
	{
	}

	void TCanvas::DesignInput(const TDesignInput& Input)
	{
		if (auto* Shell = Shell_.Get())
		{
			Shell->CanvasInput(Input);
		}
	}

	bool TCanvas::CanSelectMenu(TComponentRef<TMenuItem> Item)
	{
		auto* Shell = Shell_.Get();
		return Shell && Shell->BeforeMenuSelection(Item);
	}

#include "deferred_views.inc"

#include "gestures.inc"

	namespace
	{
		TScrollingWinControl* PreviewScrollView(TComponentRef<TComponent> Ref)
		{
			auto* Object = Ref.Get();
			return Object && Object->GetClassIdentity().IsA(TScrollingWinControl::StaticIdentity()) ? static_cast<TScrollingWinControl*>(Object)
																									: nullptr;
		}
	}

	class TDesignerActions final : public TActionList
	{
	public:
		TDesignerActions(TConstructionKey Key, TDesignerShell& Shell)
			: TActionList(Key)
			, Shell_(Shell)
		{
		}

	protected:
		bool BeforeExecute(TActionId Id) override
		{
			auto* Shell = Shell_.Get();
			return Shell && Shell->BeforeAction(Id);
		}

	private:
		TComponentRef<TDesignerShell> Shell_;
	};

	void TDesignerShell::BuildCommands()
	{
		CommandActions_ = &Create<TDesignerActions>(*this);
		CommandActions_->Name = "Commands";
		using K = TDesignerCommandKey;
		using C = TCommand;

		struct TEntry
		{
			K Key;
			C Command;
			const char* Name;
			const wchar_t* Caption;
			std::optional<TShortcut> Shortcut;
		};

		const std::array Entries{ TEntry{ K::New, C::New, "New", L"&New", TShortcut{ 'N', true } },
			TEntry{ K::NewModule, C::NewModule, "NewModule", L"New data &module", {} },
			TEntry{ K::AddModule, C::AddModule, "AddModule", L"Add data module...", {} },
			TEntry{ K::NewFrame, C::NewFrame, "NewFrame", L"New &frame", {} }, TEntry{ K::EditFrame, C::EditFrame, "EditFrame", L"Edit frame", {} },
			TEntry{ K::RevertFrame, C::RevertFrame, "RevertFrame", L"Revert to inherited value", {} },
			TEntry{ K::Open, C::Open, "Open", L"&Open...", TShortcut{ 'O', true } },
			TEntry{ K::Save, C::Save, "Save", L"&Save", TShortcut{ 'S', true } },
			TEntry{ K::SaveAs, C::SaveAs, "SaveAs", L"Save &As...", TShortcut{ 'S', true, true } }, TEntry{ K::Exit, C::Close, "Exit", L"E&xit", {} },
			TEntry{ K::Undo, C::Undo, "Undo", L"&Undo", TShortcut{ 'Z', true } },
			TEntry{ K::Redo, C::Redo, "Redo", L"&Redo", TShortcut{ 'Y', true } },
			TEntry{ K::Delete, C::Delete, "Delete", L"&Delete", TShortcut{ VK_DELETE } },
			TEntry{ K::BringFront, C::BringFront, "BringFront", L"Bring to &Front", {} },
			TEntry{ K::SendBack, C::SendBack, "SendBack", L"Send to &Back", {} },
			TEntry{ K::Properties, C::Properties, "Properties", L"&Properties", {} },
			TEntry{ K::Cut, C::Cut, "Cut", L"Cu&t", TShortcut{ 'X', true } }, TEntry{ K::Copy, C::Copy, "Copy", L"&Copy", TShortcut{ 'C', true } },
			TEntry{ K::Paste, C::Paste, "Paste", L"&Paste", TShortcut{ 'V', true } },
			TEntry{ K::MenuEditor, C::MenuEditor, "MenuEditor", L"Menu Editor...", {} },
			TEntry{ K::InsertObject, C::InsertObject, "InsertObject", L"Insert Object...", {} },
			TEntry{ K::ImageEditor, C::ImageEditor, "ImageEditor", L"Image List Editor...", {} },
			TEntry{ K::ToolbarEditor, C::ToolbarEditor, "ToolbarEditor", L"Toolbar Editor...", {} },
			TEntry{ K::TreeItems, C::TreeItems, "TreeItems", L"Tree Items...", {} },
			TEntry{ K::ListColumns, C::ListColumns, "ListColumns", L"List Columns...", {} },
			TEntry{ K::ListItems, C::ListItems, "ListItems", L"List Items...", {} },
			TEntry{ K::ListGroups, C::ListGroups, "ListGroups", L"List Groups...", {} },
			TEntry{ K::ListSpacing, C::ListSpacing, "ListSpacing", L"List Icon Spacing...", {} },
			TEntry{ K::FileFilters, C::FileFilters, "FileFilters", L"File Dialog Filters...", {} },
			TEntry{ K::Packages, C::Packages, "Packages", L"&Packages...", {} },
			TEntry{ K::MoveToParent, C::MoveToParent, "MoveToParent", L"Move to &parent...", {} },
			TEntry{ K::RevealSelection, C::RevealSelection, "RevealSelection", L"Reveal &component", TShortcut{ VK_F6 } },
			TEntry{ K::SnapToGrid, C::SnapToGrid, "SnapToGrid", L"&Snap to Grid", {} },
			TEntry{ K::ShowGrid, C::ShowGrid, "ShowGrid", L"Show &Grid", {} },
			TEntry{ K::GridSpacing, C::GridSpacing, "GridSpacing", L"Grid sp&acing...", {} },
			TEntry{ K::AddCheck, C::AddCheck, "AddCheck", L"Add Check", {} },
			TEntry{ K::AddCheckGroup, C::AddCheckGroup, "AddCheckGroup", L"Add Check Group", {} },
			TEntry{ K::AddDropDown, C::AddDropDown, "AddDropDown", L"Add DropDown", {} },
			TEntry{ K::OpenContextMenu, C::OpenContextMenu, "OpenContextMenu", L"Open Context Menu", {} },
			TEntry{ K::RibbonEditor, C::RibbonEditor, "RibbonEditor", L"Ribbon structure...", {} },
			TEntry{ K::AddRibbonGroup, C::AddRibbonGroup, "AddRibbonGroup", L"Add ribbon group", {} },
			TEntry{ K::AddPage, C::AddPage, "AddPage", L"Add Page", {} }, TEntry{ K::InsertPage, C::InsertPage, "InsertPage", L"Insert Page", {} },
			TEntry{ K::DeletePage, C::DeletePage, "DeletePage", L"Delete Page", {} },
			TEntry{ K::MovePageLeft, C::MovePageLeft, "MovePageLeft", L"Move Page Left", {} },
			TEntry{ K::MovePageRight, C::MovePageRight, "MovePageRight", L"Move Page Right", {} },
			TEntry{ K::SetActivePage, C::SetActivePage, "SetActivePage", L"Set as Active Page", {} },
			TEntry{ K::AddAction, C::AddAction, "AddAction", L"Add &Action", {} }, TEntry{ K::AddItem, C::AddItem, "AddItem", L"Add &Item", {} },
			TEntry{ K::AddSeparator, C::AddSeparator, "AddSeparator", L"Add &Separator", {} },
			TEntry{ K::AddSubmenu, C::AddSubmenu, "AddSubmenu", L"Add Sub&menu", {} }, TEntry{ K::MoveUp, C::MoveUp, "MoveUp", L"Move &Up", {} },
			TEntry{ K::MoveDown, C::MoveDown, "MoveDown", L"Move &Down", {} },
			TEntry{ K::RetryPreview, C::Retry, "RetryPreview", L"&Retry Preview", TShortcut{ VK_F5 } },
			TEntry{ K::Pointer, C::Pointer, "Pointer", L"&Pointer", {} },
			TEntry{ K::StatusDetails, C::StatusDetails, "StatusDetails", L"&Status details...", {} },
			TEntry{ K::ToggleToolbox, C::ToggleToolbox, "ToggleToolbox", L"T&oolbox", {} },
			TEntry{ K::ToggleComponents, C::ToggleComponents, "ToggleComponents", L"Co&mponents", {} },
			TEntry{ K::ToggleInspector, C::ToggleInspector, "ToggleInspector", L"&Inspector", {} },
			TEntry{ K::ToggleTray, C::ToggleTray, "ToggleTray", L"Component &tray", {} },
			TEntry{ K::ToggleDescription, C::ToggleDescription, "ToggleDescription", L"&Description", {} },
			TEntry{ K::ColorLight, C::ColorLight, "ColorLight", L"&Light", {} }, TEntry{ K::ColorDark, C::ColorDark, "ColorDark", L"&Dark", {} },
			TEntry{ K::ColorSystem, C::ColorSystem, "ColorSystem", L"&System", {} },
			TEntry{ K::ResetLayout, C::ResetLayout, "ResetLayout", L"Reset &Layout", {} },
			TEntry{ K::AlignLefts, C::AlignLefts, "AlignLefts", L"&Lefts", {} },
			TEntry{ K::AlignCenters, C::AlignCenters, "AlignCenters", L"&Centers", {} },
			TEntry{ K::AlignRights, C::AlignRights, "AlignRights", L"&Rights", {} }, TEntry{ K::AlignTops, C::AlignTops, "AlignTops", L"&Tops", {} },
			TEntry{ K::AlignMiddles, C::AlignMiddles, "AlignMiddles", L"&Middles", {} },
			TEntry{ K::AlignBottoms, C::AlignBottoms, "AlignBottoms", L"&Bottoms", {} },
			TEntry{ K::SameWidth, C::SameWidth, "SameWidth", L"&Width", {} }, TEntry{ K::SameHeight, C::SameHeight, "SameHeight", L"&Height", {} },
			TEntry{ K::SameSize, C::SameSize, "SameSize", L"&Both", {} },
			TEntry{ K::CenterHorizontally, C::CenterHorizontally, "CenterHorizontally", L"&Horizontally", {} },
			TEntry{ K::CenterVertically, C::CenterVertically, "CenterVertically", L"&Vertically", {} },
			TEntry{ K::About, C::About, "About", L"&About...", {} } };
		for (const auto& E : Entries)
		{
			auto& A = CommandActions_->Add();
			A.Name = E.Name;
			A.Caption = E.Caption;
			A.Hint = E.Caption;
			A.SetShortcut(E.Shortcut);
			A.GetOnExecute().BindRuntime(*this,
				[this, Command = E.Command](TComponent&)
				{
					Perform(Command);
				});
			A.GetOnUpdate().BindRuntime(*this,
				[this, Command = E.Command](TComponent& Sender)
				{
					Detail::FrameworkCallback(
						[&]
						{
							UpdateAction(static_cast<TAction&>(Sender), Command);
						});
				});
			CommandBindings_.push_back({ E.Key, E.Command, TComponentRef<TAction>(A), {} });
			if (E.Key == K::Exit)
			{
				ExitActionId_ = A.GetActionId();
			}
		}
		SetActionList(TComponentRef<TActionList>(*CommandActions_));
		MenuCommands_ = &Create<TActionManager>();
		MenuCommands_->Name = "MenuCommands";
		MenuCommands_->ActionList = TComponentRef<TActionList>(*CommandActions_);
		auto& MenuColors = Create<TFlatLightColorMap>();
		MenuColors.Name = "MenuColors";
		MenuCommands_->ColorMap = TComponentRef<TActionBarColorMap>(MenuColors);
		auto& Menu = MenuCommands_->AddActionBar();
		Menu.Name = "MainMenu";
		const auto AddCommand = [&](TActionClients& Parent, K Key)
		{
			for (auto& B : CommandBindings_)
			{
				if (B.Key != Key)
					continue;
				auto& Item = Parent.AddItem();
				Item.Action = B.Action;
				B.MenuItem = TComponentRef<TActionClientItem>(Item);
				return;
			}
			throw std::logic_error("Designer command is unavailable.");
		};
		// A client item without an action whose caption is "-" is a separator.
		const auto AddSeparator = [](TActionClients& Parent)
		{
			Parent.AddItem().Caption = L"-";
		};
		const auto AddHeading = [](TActionClients& Parent, std::wstring_view Caption) -> TActionClientItem&
		{
			auto& Item = Parent.AddItem();
			Item.Caption = Caption;
			return Item;
		};
		auto& File = AddHeading(Menu, L"&File");
		AddCommand(File, K::New);
		AddCommand(File, K::NewFrame);
		AddCommand(File, K::NewModule);
		AddCommand(File, K::AddModule);
		OpenModules_ = &AddHeading(File, L"Open data module");
		RemoveModules_ = &AddHeading(File, L"Remove data module");
		AddCommand(File, K::Open);
		AddSeparator(File);
		AddCommand(File, K::Save);
		AddCommand(File, K::SaveAs);
		AddSeparator(File);
		AddCommand(File, K::Exit);
		auto& Edit = AddHeading(Menu, L"&Edit");
		AddCommand(Edit, K::Undo);
		AddCommand(Edit, K::Redo);
		AddSeparator(Edit);
		AddCommand(Edit, K::MoveToParent);
		AddCommand(Edit, K::EditFrame);
		AddCommand(Edit, K::InsertObject);
		AddCommand(Edit, K::RevertFrame);
		AddCommand(Edit, K::Cut);
		AddCommand(Edit, K::Copy);
		AddCommand(Edit, K::Paste);
		AddSeparator(Edit);
		for (auto Key : { K::AddDropDown, K::OpenContextMenu, K::ToolbarEditor, K::TreeItems, K::ListColumns, K::ListItems, K::ListGroups,
				 K::ListSpacing, K::FileFilters, K::AddCheck, K::AddCheckGroup, K::MenuEditor, K::ImageEditor, K::AddAction, K::AddItem,
				 K::AddSeparator, K::AddSubmenu, K::MoveUp, K::MoveDown })
			AddCommand(Edit, Key);
		AddSeparator(Edit);
		AddCommand(Edit, K::RibbonEditor);
		auto& Pages = AddHeading(Edit, L"&Pages");
		for (auto Key : { K::AddPage, K::InsertPage, K::DeletePage, K::MovePageLeft, K::MovePageRight, K::SetActivePage })
			AddCommand(Pages, Key);
		AddCommand(Edit, K::Delete);
		AddCommand(Edit, K::Properties);
		AddSeparator(Edit);
		AddCommand(Edit, K::Pointer);
		auto& Format = AddHeading(Menu, L"F&ormat");
		auto& AlignMenu = AddHeading(Format, L"&Align");
		for (auto Key : { K::AlignLefts, K::AlignCenters, K::AlignRights })
			AddCommand(AlignMenu, Key);
		AddSeparator(AlignMenu);
		for (auto Key : { K::AlignTops, K::AlignMiddles, K::AlignBottoms })
			AddCommand(AlignMenu, Key);
		auto& SameSize = AddHeading(Format, L"Make Same &Size");
		for (auto Key : { K::SameWidth, K::SameHeight, K::SameSize })
			AddCommand(SameSize, Key);
		auto& Center = AddHeading(Format, L"&Center in Parent");
		for (auto Key : { K::CenterHorizontally, K::CenterVertically })
			AddCommand(Center, Key);
		AddSeparator(Format);
		AddCommand(Format, K::BringFront);
		AddCommand(Format, K::SendBack);
		const std::array FormatHints{ std::pair{ K::AlignLefts, L"Align the left edges with the primary selection" },
			std::pair{ K::AlignCenters, L"Align the horizontal centers with the primary selection" },
			std::pair{ K::AlignRights, L"Align the right edges with the primary selection" },
			std::pair{ K::AlignTops, L"Align the top edges with the primary selection" },
			std::pair{ K::AlignMiddles, L"Align the vertical centers with the primary selection" },
			std::pair{ K::AlignBottoms, L"Align the bottom edges with the primary selection" },
			std::pair{ K::SameWidth, L"Give the selection the width of the primary selection" },
			std::pair{ K::SameHeight, L"Give the selection the height of the primary selection" },
			std::pair{ K::SameSize, L"Give the selection the size of the primary selection" },
			std::pair{ K::CenterHorizontally, L"Center the selection horizontally in its parent" },
			std::pair{ K::CenterVertically, L"Center the selection vertically in its parent" },
			std::pair{ K::BringFront, L"Bring the selection in front of its siblings" },
			std::pair{ K::SendBack, L"Send the selection behind its siblings" } };
		for (const auto& [Key, Text] : FormatHints)
			for (auto& B : CommandBindings_)
				if (B.Key == Key)
					B.Action.Get()->Hint = Text;
		auto& Components = AddHeading(Menu, L"&Components");
		AddCommand(Components, K::Packages);
		auto& View = AddHeading(Menu, L"&View");
		AddCommand(View, K::RetryPreview);
		AddCommand(View, K::StatusDetails);
		AddCommand(View, K::RevealSelection);
		AddSeparator(View);
		AddCommand(View, K::SnapToGrid);
		AddCommand(View, K::ShowGrid);
		AddCommand(View, K::GridSpacing);
		AddSeparator(View);
		for (auto Key : { K::ToggleToolbox, K::ToggleComponents, K::ToggleInspector, K::ToggleTray, K::ToggleDescription })
			AddCommand(View, Key);
		AddSeparator(View);
		AddCommand(View, K::ResetLayout);
		auto& ColorMenu = AddHeading(View, L"Color &Mode");
		for (auto Key : { K::ColorLight, K::ColorDark, K::ColorSystem })
			AddCommand(ColorMenu, Key);
		auto& Help = AddHeading(Menu, L"&Help");
		AddCommand(Help, K::About);
		MainMenuBar_ = &Create<TActionMainMenuBar>();
		MainMenuBar_->Name = "MainMenuBar";
		MainMenuBar_->ActionBar = TComponentRef<TActionBarItem>(Menu);
		MainMenuBar_->Parent = this;
		MainMenuBar_->GetOnPopup().BindRuntime(*this,
			[this](TComponent&, TActionClientItem&)
			{
				Attempt();
				DrainAdornment();
			});
		OleEditorPopup_ = &CreateCommandPopup("OleEditorPopup");
		AddCommandItem(*OleEditorPopup_->ActionBar.Get(), TCommand::InsertObject);
		ImageEditorPopup_ = &CreateCommandPopup("ImageContext");
		AddCommandItem(*ImageEditorPopup_->ActionBar.Get(), TCommand::ImageEditor);
		TreeEditorPopup_ = &CreateCommandPopup("TreeEditorPopup");
		AddCommandItem(*TreeEditorPopup_->ActionBar.Get(), TCommand::TreeItems);
	}

	// Designer context menus are action popups drawn with the menu color map; each
	// one shows its own action bar of the menu command manager.
	TPopupActionBar& TDesignerShell::CreateCommandPopup(std::string_view Name)
	{
		auto& Items = MenuCommands_->AddActionBar();
		auto& Popup = Create<TPopupActionBar>();
		Popup.Name = Name;
		Popup.ActionBar = TComponentRef<TActionBarItem>(Items);
		return Popup;
	}

	void TDesignerShell::AddCommandItem(TActionClients& Parent, TCommand Command)
	{
		for (const auto& B : CommandBindings_)
		{
			if (B.Command == Command)
			{
				Parent.AddItem().Action = B.Action;
				return;
			}
		}
		throw std::logic_error("Designer command is unavailable.");
	}

	std::string TDesignerShell::ActionOwner() const
	{
		const auto Selected = Session_->GetSelection();
		if (Selected.size() != 1)
			return {};
		const auto& Document = Session_->GetSnapshot().GetDocument();
		const auto& Item = Node(Document, Selected.front());
		if (Item.Class == "TActionList")
			return Item.Id;
		if (Item.Class == "TActionManager" && !std::get<TDocumentReference>(Value(Item, TActionManager::StaticClass(), "ActionList")).Id)
			return Item.Id;
		if (Item.Class == "TAction")
			for (const auto& Owning : Document.GetData().Nodes)
				if ((Owning.Class == "TActionList" || Owning.Class == "TActionManager") &&
					std::find(Owning.Components.begin(), Owning.Components.end(), Item.Id) != Owning.Components.end())
					return Owning.Id;
		return {};
	}

	std::string TDesignerShell::ActionClientOwner() const
	{
		const auto Selected = Session_->GetSelection();
		if (Selected.size() != 1)
			return {};
		const auto& Item = Node(Session_->GetSnapshot().GetDocument(), Selected.front());
		const bool RibbonBar = Item.Class == "TRibbonGroup" || Item.Class == "TRibbonApplicationMenuBar" || Item.Class == "TRibbonQuickAccessToolbar";
		if (RibbonBar)
			return std::get<TDocumentReference>(Value(Item, *Catalog_.Find(Item.Class), "ActionBar")).Id.value_or("");
		if (Item.Class == "TActionManager" || Item.Class == "TActionBarItem" || Item.Class == "TActionClientItem")
			return Item.Id;
		return {};
	}

	std::string TDesignerShell::MenuOwner() const
	{
		const auto Selection = Session_->GetSelection();
		if (Selection.size() != 1)
			return {};
		const auto& Document = Session_->GetSnapshot().GetDocument();
		const auto& Item = Node(Document, Selection.front());
		if (Item.Class == "TMainMenu" || Item.Class == "TContextMenu" ||
			(Item.Class == "TMenuItem" &&
				std::get<std::int64_t>(Value(Item, Detail::RequireEditingClass(Catalog_, Item, "read component metadata"), "Kind")) ==
					static_cast<std::int64_t>(TMenuItemKind::Submenu)))
			return Item.Id;
		if (Item.Class == "TMenuItem")
			for (const auto& Owning : Document.GetData().Nodes)
				if (std::find(Owning.Components.begin(), Owning.Components.end(), Item.Id) != Owning.Components.end())
					return Owning.Id;
		return {};
	}

	std::string TDesignerShell::OrderedItemOwner() const
	{
		const auto Selection = Session_->GetSelection();
		if (Selection.size() != 1)
			return {};
		const auto& Document = Session_->GetSnapshot().GetDocument();
		const auto& Item = Node(Document, Selection.front());
		if (Item.Class == "TRibbonGroup")
			return Item.Parent.Id.value_or("");
		if (Item.Class != "TAction" && Item.Class != "TMenuItem" && Item.Class != "TToolBarButton" && Item.Class != "TActionBarItem" &&
			Item.Class != "TActionClientItem")
			return {};
		for (const auto& Owning : Document.GetData().Nodes)
			if (std::find(Owning.Components.begin(), Owning.Components.end(), Item.Id) != Owning.Components.end())
				return Owning.Id;
		return {};
	}

	// Managers whose Add Item command creates one of their owned entries.
	bool ManagerWithItems(std::string_view Class)
	{
		return Class == "TGestureManager" || Class == "TScreenTipsManager";
	}

	const std::vector<std::string>& EditorSiblingOrder(const TFormDocument& D, const std::string& Container, const std::string& Selected)
	{
		if (Node(D, Selected).Class == "TRibbonGroup")
			return std::ranges::find(D.GetData().ZOrder, Container, &TFormZOrder::Container)->Children;
		return Node(D, Container).Components;
	}

	bool TDesignerShell::CanMoveOwnedItem(int Direction) const
	{
		const auto OwnerId = OrderedItemOwner();
		if (OwnerId.empty())
			return false;
		const auto& Document = Session_->GetSnapshot().GetDocument();
		const auto& Id = Session_->GetSelection().front();
		const auto& Items = EditorSiblingOrder(Document, OwnerId, Id);
		const auto At = std::find(Items.begin(), Items.end(), Id);
		return Direction < 0 ? At != Items.begin() : At + 1 != Items.end();
	}

#include "pages.inc"
#include "data_modules.inc"
#include "palette.inc"
#include "chrome.inc"
#include "status.inc"
#include "format.inc"
#include "band_editor.inc"
#include "button_collection_editor.inc"
#include "inspector.inc"
#include "layout.inc"
#include "browser.inc"
#include "change_effects.inc"
#include "geometry_controller.inc"

#include "menu_editor.inc"
#include "toolbar_editor.inc"
#include "image_editor.inc"
#include "tree_editor.inc"
#include "list_editor.inc"
#include "context.inc"
#include "parent_picker.inc"
#include "grid_spacing.inc"
#include "clipboard.inc"

	std::optional<TColorMode> TDesignerShell::CommandColorMode(TCommand Command)
	{
		switch (Command)
		{
			case TCommand::ColorLight:
				return TColorMode::Light;
			case TCommand::ColorDark:
				return TColorMode::Dark;
			case TCommand::ColorSystem:
				return TColorMode::System;
			default:
				return {};
		}
	}

	bool TDesignerShell::BeforeAction(TActionId Id)
	{
		Attempt();
		if (!Self_ || !Session_ || Busy_ || NativeAdornmentWork_)
		{
			return false;
		}
		if (Context_ && !ContextCurrent())
			return false;
		for (auto* Menu : { OpenModules_, RemoveModules_ })
			for (std::size_t Index = 0; Index < Menu->GetComponentCount(); ++Index)
				if (Menu->GetItem(Index).GetAction().Get()->GetActionId() == Id)
					return QuestionPhase_ == TQuestionPhase::Idle && !GetDialogActive();
		for (const auto& A : AncestorActions_)
			if (A && A.Get()->GetActionId() == Id)
				return ContextCurrent() && QuestionPhase_ == TQuestionPhase::Idle;
		for (const auto& B : CommandBindings_)
			if (B.Action && B.Action.Get()->GetActionId() == Id)
			{
				if (B.Command == TCommand::Delete && !CanDelete())
				{
					Status(L"The root form cannot be deleted. Select a component.", TStatusKind::Error);
					return false;
				}
				return QuestionPhase_ == TQuestionPhase::Idle && !GetDialogActive();
			}
		return false;
	}

	void TDesignerShell::UpdateAction(TAction& Action, TCommand Command)
	{
		bool Available = Self_ && Session_ && !NativeAdornmentWork_;
		Available = Available && QuestionPhase_ == TQuestionPhase::Idle && !ModalCommandDepth_;
		if (Available && Command == TCommand::Undo)
		{
			Available = Session_->GetUndoCount() || HasPendingProperty();
		}
		if (Available && Command == TCommand::Redo)
		{
			Available = Session_->GetRedoCount() != 0;
		}
		if (Available && (Command == TCommand::EditFrame || Command == TCommand::RevertFrame))
		{
			const auto Selection = Session_->GetSelection();
			Available = Selection.size() == 1;
			if (Available)
			{
				const auto& N = Node(Session_->GetSnapshot().GetDocument(), Selection.front());
				Available = N.Frame.has_value() || !N.InheritedFrom.empty();
			}
		}
		if (Available && Command == TCommand::Delete)
			Available = CanDelete();
		if (Available && Command == TCommand::MoveToParent)
			Available = CanMoveToParent();
		if (Available && Command == TCommand::RevealSelection)
			Available = Preview_ && Canvas_->IsViewActive() && !Session_->GetSelection().empty();
		if (Available && (Command == TCommand::BringFront || Command == TCommand::SendBack))
			Available = !PrepareOrder(Command == TCommand::BringFront).empty();
		if (Available && Command >= TCommand::AlignLefts && Command <= TCommand::CenterVertically)
			Available = CanFormat(Command);
		if (Available && Command == TCommand::InsertObject)
		{
			const auto Selected = Session_->GetSelection();
			Available = Selected.size() == 1 && Node(Session_->GetSnapshot().GetDocument(), Selected.front()).Class == "TOleContainer";
		}
		if (Available && (Command == TCommand::RibbonEditor || Command == TCommand::AddRibbonGroup))
		{
			const auto Selection = Session_->GetSelection();
			const auto& D = Session_->GetSnapshot().GetDocument();
			const auto Root = Selection.size() == 1 ? MenuRootForNode(D, Selection.front()) : std::string{};
			Available = !Root.empty() && Node(D, Root).Class == "TRibbon";
			if (Available && Command == TCommand::AddRibbonGroup)
				Available = !PageTarget().second.empty();
		}
		if (Available && Command == TCommand::ImageEditor)
			Available = Session_->GetSelection().size() == 1 &&
				Node(Session_->GetSnapshot().GetDocument(), Session_->GetSelection().front()).Class == "TImageList";
		if (Available && Command == TCommand::FileFilters)
			Available = !FileDialogTarget().empty();
		if (Available && Command == TCommand::MenuEditor)
			Available = Session_->GetSelection().size() == 1 && !ContainingMenu(Session_->GetSelection().front()).empty();
		if (Available && Command == TCommand::MenuEditor)
			Available = HasActualPreview(ContainingMenu(Session_->GetSelection().front()));
		if (Available &&
			(Command == TCommand::ListColumns || Command == TCommand::ListItems || Command == TCommand::ListGroups ||
				Command == TCommand::ListSpacing))
			Available = !ListTarget().empty() && HasAvailableImageSources(ListTarget()) && Canvas_->IsViewActive();
		if (Available && Command == TCommand::TreeItems)
			Available = !TreeTarget().empty() && HasAvailableImageSources(TreeTarget()) && Canvas_->IsViewActive();
		if (Available &&
			(Command == TCommand::ToolbarEditor || Command == TCommand::AddCheck || Command == TCommand::AddCheckGroup ||
				Command == TCommand::AddDropDown))
			Available = Session_->GetSelection().size() == 1 && !ContainingToolbar(Session_->GetSelection().front()).empty();
		if (Available && Command == TCommand::ToolbarEditor)
			Available = HasActualPreview(ContainingToolbar(Session_->GetSelection().front()));
		if (Available && Command == TCommand::OpenContextMenu)
			Available = Session_->GetSelection().size() == 1 && Preview_ && Canvas_->IsViewActive() &&
				!ResolveContextMenu(Session_->GetSelection().front()).empty();
		if (Available && Command == TCommand::OpenContextMenu)
			Available = HasActualPreview(ResolveContextMenu(Session_->GetSelection().front()));
		if (Command == TCommand::OpenContextMenu && Session_)
		{
			const auto Selection = Session_->GetSelection();
			Action.Hint = Selection.size() == 1 && Node(Session_->GetSnapshot().GetDocument(), Selection.front()).Opaque
				? L"Popup menu commands require the unavailable class's metadata."
				: Action.GetCaption();
		}
		if (Available && Command == TCommand::AddAction)
			Available = !ActionOwner().empty();
		if (Available && (Command == TCommand::AddItem || Command == TCommand::AddSeparator || Command == TCommand::AddSubmenu))
			Available = (Command == TCommand::AddItem &&
							(!ActionClientOwner().empty() ||
								(Session_->GetSelection().size() == 1 &&
									ManagerWithItems(Node(Session_->GetSnapshot().GetDocument(), Session_->GetSelection().front()).Class)))) ||
				!MenuOwner().empty() ||
				(!ContainingToolbar(Session_->GetSelection().empty() ? "" : Session_->GetSelection().front()).empty() &&
					Command != TCommand::AddSubmenu);
		if (Available && (Command == TCommand::MoveUp || Command == TCommand::MoveDown))
			Available = CanMoveOwnedItem(Command == TCommand::MoveUp ? -1 : 1);
		if (Available && Command == TCommand::Properties)
			Available = !Session_->GetSelection().empty();
		if (Available && Command == TCommand::Cut)
			Available = CanDelete() && CanCopy();
		if (Available && Command == TCommand::Copy)
			Available = CanCopy();
		if (Available && Command == TCommand::Paste)
			Available = ClipboardFormat_ && Detail::ClipboardAvailable(ClipboardFormat_);
		if (Available && Command == TCommand::StatusDetails)
			Available = !StatusMessage_.empty();
		if (Available && Command >= TCommand::AddPage && Command <= TCommand::SetActivePage)
			Available = PageCommandAvailable(Command);
		if (Command == TCommand::ToggleTray && IsModule())
			Available = false;
		Action.Enabled = Available;
		bool Checked = Command == TCommand::Pointer && ArmedClass_.empty();
		if (Command >= TCommand::ToggleToolbox && Command <= TCommand::ToggleTray)
			Checked = Tools_[static_cast<unsigned>(Command) - static_cast<unsigned>(TCommand::ToggleToolbox)]->GetVisible();
		if (Command == TCommand::ToggleDescription)
			Checked = DescriptionPane_->GetVisible();
		if (Command == TCommand::SnapToGrid)
			Checked = SnapToGrid_;
		if (Command == TCommand::ShowGrid)
			Checked = ShowGrid_;
		if (const auto Mode = CommandColorMode(Command))
			Checked = *Mode == TApplication(GetContext()).GetColorMode();
		Action.Checked = Checked;
		for (const auto& [C, Ref] : ActionButtons_)
			if (C == Command && Ref)
			{
				Ref.Get()->Enabled = Available;
				CheckLive();
			}
	}

	TDesignerShell::TDesignerShell(TConstructionKey Key, const TDesignerHostOptions& Options)
		: TForm(Key)
		, FormComponents_(Options.Components ? Options.Components : GetBuiltinFormComponents())
		, PackageSettingsPath_(Options.PackageConfigurationPath)
		, ResourceModule_(Options.ResourceModule ? Options.ResourceModule : GetModuleHandleW(nullptr))
		, ComponentCatalog_(FormComponents_->GetRegistry(), ResourceModule_, DesignerPresentations(Options.AdditionalPresentation))
		, Catalog_(ComponentCatalog_.GetFormCatalog())
		, Self_(*this)
	{
		GridSettings_ = Options.GridSettings ? Options.GridSettings : CreateDesignerGridSettingsStore();
		const auto GridPreference = GridSettings_->Load();
		(void)TGeometryGrid(GridPreference.SnapToGrid, GridPreference.Spacing);
		SnapToGrid_ = GridPreference.SnapToGrid;
		ShowGrid_ = GridPreference.ShowGrid;
		GridSpacing_ = GridPreference.Spacing;
		Name = "Designer";
		Caption = L"Direct Component Library Designer";
		SetGeometry(TFormGeometry{ { 30, 30 }, { 1240, 850 } });
		OpenDialog_ = &Create<TFileOpenDialog>();
		OpenDialog_->Name = "OpenDialog";
		SaveDialog_ = &Create<TFileSaveDialog>();
		SaveDialog_->Name = "SaveDialog";
		const GUID Client{ 0x52d0fdab, 0x7a85, 0x4a38, { 0xb2, 0x6f, 0xcb, 0xe1, 0xbc, 0xa7, 0xd2, 0x10 } };
		for (TFileDialog* Dialog : { static_cast<TFileDialog*>(OpenDialog_), static_cast<TFileDialog*>(SaveDialog_) })
		{
			Dialog->SetClientGuid(Client);
			Dialog->DefaultExtension = L"dclForm";
			Dialog->SetFilters(TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Direct Component Forms", L"*.dclForm" } }));
		}
		OpenDialog_->Title = L"Open Direct Component Form";
		SaveDialog_->Title = L"Save Direct Component Form As";
		MessageDialog_ = &Create<TTaskDialog>();
		MessageDialog_->Name = "MessageDialog";
		MessageDialog_->CommonButtons = TDCBF_OK_BUTTON;
		CreateLayout();
		LayoutSettings_ = Options.LayoutSettings ? Options.LayoutSettings : CreateDesignerLayoutStore();
		ToolboxFilter_ = &Create<TSearchBox>();
		ToolboxFilter_->Name = "ToolboxFilter";
		ToolboxFilter_->Parent = Tools_[0];
		ToolboxFilter_->Align = TAlign::Top;
		ToolboxFilter_->SetClearButton(true);
		ToolboxFilter_->SetTextHint(L"Search Toolbox");
		ToolboxFilter_->SetHint(L"Filter by name, keyword or #tag");
		ToolboxFilter_->GetOnChange().BindRuntime(*this,
			[this](TComponent&)
			{
				BuildToolbox();
			});
		Toolbox_ = &Create<TDesignerList>(*this);
		Toolbox_->Name = "Toolbox";
		Toolbox_->Parent = Tools_[0];
		Toolbox_->Align = TAlign::Client;
		Toolbox_->MinHeight = 96;
		Toolbox_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				ToolboxSelect();
			});
		Toolbox_->GetOnActivate().BindRuntime(*this,
			[this](TComponent&)
			{
				ToolboxActivate();
			});
		Toolbox_->GetOnItemDrag().BindRuntime(*this,
			[this](TComponent&)
			{
				ToolboxDrag();
			});
		BrowserProjection_ = &Create<TComboBox>();
		BrowserProjection_->Name = "BrowserProjection";
		BrowserProjection_->Parent = Tools_[1];
		BrowserProjection_->SetGeometry(TChildGeometry{ { 0, 0 }, 160, std::nullopt });
		BrowserProjection_->Align = TAlign::Top;
		BrowserProjection_->MinWidth = 140;
		BrowserProjection_->SetItems(std::array<std::wstring_view, 2>{ L"Ownership", L"Visual Parents" }, 0);
		Components_ = &Create<TDesignerBrowser>(*this);
		Components_->Name = "Components";
		Components_->Parent = Tools_[1];
		Components_->Align = TAlign::Client;
		Components_->MinHeight = 96;
		BrowserProjection_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				ChangeProjection();
			});
		Components_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				ListSelect();
			});
		Components_->GetOnActivate().BindRuntime(*this,
			[this](TComponent&)
			{
				ActivateBrowserMenu();
			});
		Canvas_ = &Create<TCanvas>(*this);
		Canvas_->Name = "Canvas";
		Canvas_->Parent = Viewport_;
		Canvas_->Align = TAlign::Client;
		Canvas_->SetBackgroundColor(TSystemColor::Window);
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			auto& Bar = Create<TScrollBar>();
			Bar.Name = Axis == 0 ? "CanvasHorizontalScroll" : "CanvasVerticalScroll";
			Bar.Kind = Axis == 0 ? TScrollBarKind::Horizontal : TScrollBarKind::Vertical;
			Bar.Parent = Viewport_;
			Bar.SetGeometry(TChildGeometry{ { 0, 0 }, 17, 17 });
			Bar.Align = Axis == 0 ? TAlign::Bottom : TAlign::Right;
			Bar.Visible = false;
			Bar.GetOnScroll().BindRuntime(*this,
				[this, Axis](TComponent&, TScrollBarScrollArgs& Args)
				{
					ScrollCanvas(Axis, Args.Position);
				});
			CanvasScrollBars_[Axis] = &Bar;
		}
		Canvas_->Grid(TDesignGrid(ShowGrid_, GridSpacing_));
		Tray_ = &Create<TDesignerList>(*this, TListViewStyle::Icon);
		Tray_->Name = "ComponentTray";
		Tray_->Parent = Tools_[3];
		Tray_->Align = TAlign::Client;
		Tray_->SetMultiSelect(true);
		Tray_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				TraySelect();
			});
		Tray_->GetOnActivate().BindRuntime(*this,
			[this](TComponent&)
			{
				ActivateTrayMenu();
			});
		Tray_->GetOnBackgroundClick().BindRuntime(*this,
			[this](TComponent&)
			{
				TrayBackground();
			});
		PreviewState_ = &Create<TTextEdit>();
		PreviewState_->Name = "PreviewState";
		PreviewState_->Parent = Viewport_;
		PreviewState_->Multiline = true;
		PreviewState_->ReadOnly = true;
		PreviewState_->VerticalScroll = true;
		PreviewState_->Border = false;
		PreviewState_->SetBackgroundColor(TSystemColor::ControlFace);
		PreviewState_->Visible = false;
		PreviewState_->LayoutOrder = -1;
		PreviewState_->Align = TAlign::Client;
		PreviewState_->SetGeometry(TChildGeometry{ { 0, 0 }, 80, 64 });

		ComponentSelector_ = &Create<TComboBox>();
		ComponentSelector_->Name = "ComponentSelector";
		ComponentSelector_->Parent = InspectorContent_;
		ComponentSelector_->SetGeometry(TChildGeometry{ { 0, 0 }, 180, std::nullopt });
		ComponentSelector_->Align = TAlign::Top;
		ComponentSelector_->MinWidth = 220;
		ComponentSelector_->LayoutOrder = 0;
		ComponentSelector_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				SelectorSelect();
			});
		for (auto* Grid : { PropertiesGrid_, EventsGrid_ })
		{
			Grid->GetOnSelectionChange().BindRuntime(*this,
				[this](TComponent&)
				{
					DeferredProjection(TDeferredFailureSource::Status,
						[&]
						{
							DescribeProperty();
						});
				});
			Grid->GetOnError().BindRuntime(*this,
				[this](TComponent&)
				{
					DeferredProjection(TDeferredFailureSource::Status,
						[&]
						{
							DescribeProperty();
						});
				});
			Grid->GetOnAccepted().BindRuntime(*this,
				[this](TComponent&)
				{
					TWork Work(*this);
					DescriptionDirty_ = true;
				});
		}
		BuildCommands();
		CreateChrome();
		DeclareShellOrder();
	}

	TButton& TDesignerShell::Button(std::string_view Name, std::wstring_view Caption, TWinControl& Parent, int Width, TCommand Command)
	{
		auto& Result = Create<TButton>();
		Result.Name = Name;
		Result.Caption = Caption;
		Result.Parent = &Parent;
		Result.SetGeometry(TChildGeometry{ { 0, 0 }, Width, 30 });
		Result.MinWidth = Width;
		Result.MinHeight = 30;
		Result.ControlId = static_cast<std::uint16_t>(0x0500 + ActionButtons_.size());
		Result.GetOnClick().BindRuntime(*this,
			[this, Command](TComponent&)
			{
				Execute(Command);
			});
		Actions_.push_back(&Result);
		ActionButtons_.emplace_back(Command, TComponentRef<TButton>(Result));
		return Result;
	}

	TLabel& TDesignerShell::Label(std::string_view Name, std::wstring_view Caption, TWinControl& Parent, int Height)
	{
		auto& Result = Create<TLabel>();
		Result.Name = Name;
		Result.Caption = Caption;
		Result.Parent = &Parent;
		Result.SetGeometry(TChildGeometry{ { 0, 0 }, 0, Height });
		Result.MinHeight = Height;
		Result.Align = TAlign::Top;
		return Result;
	}

	void TDesignerShell::Start(int ShowCommand, bool ShowNative, HANDLE ProbeReady, const std::filesystem::path& InitialDocument)
	{
		Attempt();
		ProbeReady_ = ProbeReady;
		ProbeStartupDispatched_ = false;
		TDispatchScope Dispatch(GetContext());
		{
			TWork Work(*this);
			Visible = false;
			Realize();
			CheckLive();
			if (!SetWindowSubclass(GetHandle(), CloseHook, 1, reinterpret_cast<DWORD_PTR>(this)))
			{
				throw std::runtime_error("Cannot install the designer close hook.");
			}
			ClipboardFormat_ = Detail::ClipboardFormat(L"DCL.ComponentFragment.10");
			Detail::ClipboardListen(GetHandle());
			ClipboardListening_ = true;
			for (std::size_t I = 0; I < ComponentCatalog_.GetCount(); ++I)
				ClassImages_->AddIconResource(
					ComponentCatalog_.GetEntry(I).ResourceModule, MAKEINTRESOURCEW(ComponentCatalog_.GetEntry(I).IconResource));
			for (std::size_t I = 0; I < ComponentCatalog_.GetCount(); ++I)
				TrayImages_->AddIconResource(
					ComponentCatalog_.GetEntry(I).ResourceModule, MAKEINTRESOURCEW(ComponentCatalog_.GetEntry(I).IconResource));
			ClassImages_->AddIconResource(ResourceModule_, MAKEINTRESOURCEW(IDI_DCL_POINTER));
			TrayImages_->AddIconResource(ResourceModule_, MAKEINTRESOURCEW(IDI_DCL_POINTER));
			ClassImages_->AddIconResource(ResourceModule_, MAKEINTRESOURCEW(IDI_DCL_MENU_SEPARATOR));
			ClassImages_->AddIconResource(ResourceModule_, MAKEINTRESOURCEW(IDI_DCL_MENU_SUBMENU));
			Components_->SetImages(TComponentRef<TImageList>(*ClassImages_));
			Toolbox_->SetSmallImages(TComponentRef<TImageList>(*ClassImages_));
			Tray_->SetSmallImages(TComponentRef<TImageList>(*ClassImages_));
			Tray_->SetLargeImages(TComponentRef<TImageList>(*TrayImages_));
			BuildToolbox();
			Replacement_ = PrepareReplacement(InitialDocument);
			if (!Replacement_)
				throw std::runtime_error("Cannot prepare the initial designer document.");
			InstallReplacement();
			if (!CommandImages_)
			{
				std::array<Detail::TCommandGlyph, static_cast<std::size_t>(Detail::TCommandGlyph::Count)> Glyphs;
				for (std::size_t I = 0; I < Glyphs.size(); ++I)
					Glyphs[I] = static_cast<Detail::TCommandGlyph>(I);
				CommandImages_ = &Detail::CreateCommandImages(*this, "CommandImages", Glyphs);
			}
			Toolbar_->SetImages(TComponentRef<TImageList>(*CommandImages_));
			InspectorToolbar_->SetImages(TComponentRef<TImageList>(*CommandImages_));
			// Font writes resolve the parent chain, so they wait until the shell is constructed.
			DescriptionLabel_->SetFont(BoldMessageFont());
			ToolboxName_->SetFont(BoldMessageFont());
			MenuCommands_->Images = TComponentRef<TImageList>(*CommandImages_);
			// Menu items show the glyph of their action, which indexes the action list's images.
			CommandActions_->Images = TComponentRef<TImageList>(*CommandImages_);
			if (!InitialDocument.empty())
				Status(IsModule() ? L"Opened data module." : L"Opened form.");
			else
				Status(L"New unsaved form. Choose a component in the toolbox, then click the form.");
			InitializeLayout();
			if (ShowNative)
			{
				Show(ShowCommand);
				CheckLive();
			}
		}
		CheckLive();
		if (ProbeReady_ && !PostMessageW(GetHandle(), ProbeStartupMessage, 0, 0))
		{
			throw std::system_error(GetLastError(), std::system_category(), "Designer probe startup message");
		}
	}

	bool TDesignerShell::IsCommandReady() const
	{
		if (!(Self_ && Session_ && !Busy_ && !RestoreQueued_ && !NativeAdornmentWork_ && !LayoutPending_ && !Sizing_ && !LayoutFailed_ &&
				!GetLayoutPending() && !GetNativePopupActive() && !GetDialogActive() && QuestionPhase_ == TQuestionPhase::Idle && HandleAllocated()))
			return false;
		return !DescriptionSplitter_->GetIsResizing();
	}

	void TDesignerShell::SignalProbeReady() const noexcept
	{
		if (ProbeReady_ && ProbeStartupDispatched_ && IsCommandReady())
		{
			TProbeReadyEvent::Signal(ProbeReady_);
		}
	}

	LRESULT CALLBACK TDesignerShell::CloseHook(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Shell = *reinterpret_cast<TDesignerShell*>(Data);
		const auto Self = Shell.Self_;
		TDispatchScope Dispatch(Shell.GetContext());
		if (Message == WM_DESTROY)
		{
			try
			{
				if (Shell.ActiveTreeEditor_)
					Shell.ActiveTreeEditor_.Get()->Abort();
				if (Shell.ActiveListEditor_)
					Detail::TListDataDialogAccess::Abort(*Shell.ActiveListEditor_.Get());
				Shell.CancelTransition(true);
				Shell.CloseMenuEditors();
				Shell.CloseToolbarEditors();
				Shell.ModelSubscription_.Reset();
				Shell.InvalidateContext();
				if (Shell.ClipboardListening_)
				{
					Detail::ClipboardUnlisten(Window);
					Shell.ClipboardListening_ = false;
				}
			}
			catch (...)
			{
				std::terminate();
			}
		}
		if (Message == WM_CLIPBOARDUPDATE)
		{
			if (Shell.Session_ && !Shell.Busy_ && !Shell.NativeAdornmentWork_)
				Shell.CommandActions_->Update();
			return 0;
		}
		const auto Internal = [&](const auto& Work) noexcept
		{
			Shell.DeferredProjection(TDeferredFailureSource::Continuations, Work);
		};
		if (Message == ModelErrorMessage)
		{
			Shell.DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Shell.ShowModelError();
				});
			return 0;
		}
		if (Message == QueryToolbarCommandId)
		{
			for (const auto& B : Shell.CommandBindings_)
				if (static_cast<WPARAM>(B.Key) == WParam && B.ToolItem)
					return B.ToolItem.Get()->GetNativeCommandId();
			return 0;
		}
		if (Message == QueryControlWindow)
		{
			for (const auto& B : Shell.CommandBindings_)
				if (static_cast<WPARAM>(B.Key) == WParam)
					for (const auto& [Command, Button] : Shell.ActionButtons_)
						if (Command == B.Command && Button)
							return reinterpret_cast<LRESULT>(Button.Get()->GetHandle());
			return 0;
		}
		if (Message == QueryWidgetWindow)
		{
			for (std::size_t I = 0; I < Shell.GetComponentCount(); ++I)
			{
				auto& Component = Shell.GetComponent(I);
				if (!Component.GetClassIdentity().IsA(TWinControl::StaticIdentity()))
					continue;
				auto& Control = static_cast<TWinControl&>(Component);
				if (Control.GetControlId() == WParam)
					return reinterpret_cast<LRESULT>(Control.GetHandle());
			}
			return 0;
		}
		if (Message == QueryPaneWindow && WParam < Shell.Tools_.size())
			return reinterpret_cast<LRESULT>(Shell.Tools_[WParam]->GetHandle());
		if (Message == QuerySplitterWindow && WParam == 0)
			return reinterpret_cast<LRESULT>(Shell.DescriptionSplitter_->GetHandle());
		if (Message == ProbeStartupMessage)
		{
			Shell.SettleLayout();
			Shell.DrainAdornment();
			Shell.ProbeStartupDispatched_ = true;
			Shell.SignalProbeReady();
			return 0;
		}
		if (Message == QueryCommandReady)
		{
			const auto Ready = Shell.IsCommandReady();
			if (Ready)
			{
				Shell.SignalProbeReady();
			}
			return Ready;
		}
		if (Message == RestoreAdornmentMessage)
		{
			Internal(
				[&]
				{
					Shell.Execute(TCommand::Restore);
				});
			return 0;
		}
		if (Message == WM_ENTERSIZEMOVE)
		{
			Shell.Sizing_ = true;
			Shell.DeferredProjection(TDeferredFailureSource::Layout,
				[&]
				{
					Shell.Execute(TCommand::Basis);
				});
		}
		if (Message == WM_EXITSIZEMOVE)
		{
			Shell.Attempt();
			Shell.Sizing_ = false;
			Shell.RequestLayoutRebind();
		}
		if (Message == WM_WINDOWPOSCHANGING)
		{
			const auto* P = reinterpret_cast<WINDOWPOS*>(LParam);
			RECT Current{};
			if (!GetWindowRect(Window, &Current))
				throw std::system_error(GetLastError(), std::system_category(), "Designer position basis");
			const bool ChangedSize = !(P->flags & SWP_NOSIZE) && (P->cx != Current.right - Current.left || P->cy != Current.bottom - Current.top);
			const bool ChangedOrigin = !(P->flags & SWP_NOMOVE) && (P->x != Current.left || P->y != Current.top);
			if (ChangedOrigin && !ChangedSize)
				Shell.DeferredProjection(TDeferredFailureSource::Layout,
					[&]
					{
						Shell.Execute(TCommand::Basis);
					});
		}
		if (Message == ImageEditorMessage)
		{
			const auto Serial = static_cast<std::uint64_t>(WParam);
			if (Serial == Shell.ImageEditorSerial_)
				Shell.ImageEditorQueued_ = false;
			Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Continuations);
			try
			{
				Shell.ShowImageEditor(Serial);
			}
			catch (...)
			{
				if (Self)
				{
					if (Serial == Shell.ImageEditorSerial_ && Shell.ImageEditorRequest_)
						Detail::TFormAccess::ReportDeferred(Shell, std::current_exception(), TDeferredFailureSource::Continuations);
					else
						Detail::TFormAccess::Report(Shell, std::current_exception());
				}
			}
			return 0;
		}
		if (Message == WM_CONTEXTMENU && Shell.OpenEditorContext(reinterpret_cast<HWND>(WParam), POINT{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) }))
		{
			CompleteNativeDispatch(Self, Message);
			return 0;
		}
		if (Message == WM_CONTEXTMENU && Shell.OpenTreeContext(reinterpret_cast<HWND>(WParam), POINT{ GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) }))
		{
			CompleteNativeDispatch(Self, Message);
			return 0;
		}
		if (Message == QuestionMessage)
		{
			const auto Serial = static_cast<std::uint64_t>(WParam);
			if (Serial == Shell.QuestionSerial_)
				Shell.QuestionQueued_ = false;
			Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Continuations);
			try
			{
				Shell.ShowQuestion(Serial);
			}
			catch (...)
			{
				if (Self)
				{
					if (Serial == Shell.QuestionSerial_ && Shell.QuestionPhase_ == TQuestionPhase::Pending)
						Detail::TFormAccess::ReportDeferred(Shell, std::current_exception(), TDeferredFailureSource::Continuations);
					else
						Detail::TFormAccess::Report(Shell, std::current_exception());
				}
			}
			return 0;
		}
		if (Message == WM_CLOSE)
		{
			// Route through an existing DCL callback boundary for lifetime/error handling.
			SendMessageW(Window, WM_COMMAND, MAKEWPARAM(Shell.ExitActionId_, 1), 0);
			return 0;
		}
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, CloseHook, Id);
		}
		const auto Result = DefSubclassProc(Window, Message, WParam, LParam);
		CompleteNativeDispatch(Self, Message);
		return Result;
	}

	void TDesignerShell::CompleteNativeDispatch(const TComponentRef<TDesignerShell>& Self, UINT Message)
	{
		if (Self && (Message == WM_THEMECHANGED || Message == WM_SETTINGCHANGE))
		{
			Self.Get()->DeferredProjection(TDeferredFailureSource::Layout,
				[&]
				{
					Self.Get()->Attempt();
					Self.Get()->CoordinateLayout();
				});
		}
		if (Self)
		{
			Self.Get()->DeferredProjection(TDeferredFailureSource::Continuations,
				[&]
				{
					Self.Get()->ScheduleQuestion();
					Self.Get()->ScheduleImageEditor();
				});
			Self.Get()->SignalProbeReady();
		}
	}

	void TDesignerShell::CheckLive() const
	{
		if (!Self_)
		{
			throw TObsolete{};
		}
	}

	void TDesignerShell::Expected(std::exception_ptr Error) noexcept
	{
		OperationError_ = std::move(Error);
		DeferredProjection(TDeferredFailureSource::Continuations,
			[&]
			{
				if (Transition_ != TTransition::None || SaveJob_)
					CancelTransition();
			});
		DeferredProjection(TDeferredFailureSource::Status,
			[&]
			{
				try
				{
					std::rethrow_exception(OperationError_);
				}
				catch (const TFormError& Failure)
				{
					Status(Diagnostic(Failure), TStatusKind::Error);
				}
				catch (const std::exception&)
				{
					Status(ErrorText(std::current_exception()), TStatusKind::Error);
				}
			});
	}

	TDesignerShell::TPresentation TDesignerShell::PrepareModelPresentation(TEditingSession& Session) const
	{
		TPresentation Result;
		Result.Snapshot = Session.GetSnapshot();
		Result.Policy = Session.GetDocumentPolicy();
		Result.Provider = FormComponents_;
		const auto& Document = Result.Snapshot.GetDocument();
		const auto Selection = Session.GetSelection();
		Result.SelectedId = Selection.empty() ? "" : Selection.back();
		Result.Targets.assign(Selection.begin(), Selection.end());
		Result.Ids.reserve(Document.GetData().Nodes.size());
		Result.Rows.reserve(Document.GetData().Nodes.size());
		for (const auto& Item : Document.GetData().Nodes)
		{
			if (Item.Id == Result.SelectedId)
			{
				Result.Selected = Result.Ids.size();
			}
			Result.Ids.push_back(Item.Id);
			Result.Rows.push_back(Wide(Item.Name) + L" : " + ComponentCatalog_.NodeDisplayName(Item));
		}
		for (std::size_t I = 0; I < Result.Rows.size(); ++I)
		{
			const auto& Item = Node(Document, Result.Ids[I]);
			if (std::count_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
					[&](const auto& Other)
					{
						return Other.Name == Item.Name && Other.Class == Item.Class;
					}) < 2)
				continue;
			const auto Path = OwnerPath(Document, Item.Id);
			Result.Rows[I] += L" — " + Path;
		}
		BuildModelInspectorRows(Result);
		return Result;
	}

	TDesignerShell::TPresentation TDesignerShell::PreparePresentation(TEditingSession& Session) const
	{
		auto Result = PrepareModelPresentation(Session);
		DecoratePreviewPresentation(Result);
		return Result;
	}

	bool TDesignerShell::IsCurrentPresentation(const TPresentation& Presentation) const
	{
		const auto Snapshot = Session_->GetSnapshot();
		const auto Targets = Session_->GetSelection();
		return &Presentation.Snapshot.GetDocument() == &Snapshot.GetDocument() && std::ranges::equal(Presentation.Targets, Targets) &&
			Presentation.Policy == Session_->GetDocumentPolicy() && Presentation.Provider == FormComponents_;
	}

	bool TDesignerShell::HasActualPreview(std::string_view Id) const
	{
		if (!Preview_ || !PreviewOriginal_)
			return false;
		const auto At = std::find_if(PreviewEntries_.begin(), PreviewEntries_.end(),
			[&](const auto& Entry)
			{
				return Entry.OriginalId == Id;
			});
		return At != PreviewEntries_.end() && At->Kind == TPreviewKind::Actual;
	}

	bool TDesignerShell::HasAvailableImageSources(std::string_view Id) const
	{
		if (!HasActualPreview(Id))
			return false;
		const auto& N = Node(Session_->GetSnapshot().GetDocument(), Id);
		for (const auto Key : ImageSourceKeys(N))
		{
			const auto Ref = std::get<TDocumentReference>(Value(N, Detail::RequireEditingClass(Catalog_, N, "open collection editor"), Key));
			if ((Ref.Id && !HasActualPreview(*Ref.Id)) ||
				(!Ref.Module.empty() && !ReferenceTarget(Session_->GetSnapshot().GetDocument(), Ref).Document))
				return false;
		}
		return true;
	}

	TComponentRef<TComponent> TDesignerShell::PreviewReference(std::string_view Id) const
	{
		return Preview_.GetReference(PreviewEntry(PreviewEntries_, Id).ProjectionId);
	}

	TDesignerShell::TProjection TDesignerShell::PrepareProjection(TEditingSession& Session, bool LoadGraph)
	{
		TProjection Result;
		Result.Presentation = PrepareModelPresentation(Session);
		try
		{
			if (std::exchange(FailPreview_, false))
			{
				throw std::runtime_error("Injected preview preparation failure.");
			}
			auto Plan = PrepareDesignerPreview(Result.Presentation.Snapshot.GetDocument(), Catalog_, FormComponents_);
			const auto& Document = Result.Presentation.Snapshot.GetDocument();
			if (!LoadGraph && Document.GetData().Nodes.front().Class != "TDataModule")
			{
				Result.Retained = std::move(Plan);
				return Result;
			}
			TFormLoadOptions Options;
			Options.Limits = Dcl::Detail::AuthoringLimits;
			Options.Mode = TConstructionMode::Design();
			std::vector<TComponentRef<TDataModule>> Roots;
			LoadDesignerModules(Document, GetContext(), Catalog_, FormComponents_, Roots, Result.Modules);
			Options.DesignModules = Roots;
			Options.Components = Plan.Components;
			const TDesignerPreviewFactoryScope Factory(Plan.Components);
			Result.Graph = LoadForm(GetContext(), Plan.Document, Options);
			for (const auto& Entry : Plan.Entries)
				if (Entry.Kind == TPreviewKind::Actual &&
					std::find(Entry.OmittedReferences.begin(), Entry.OmittedReferences.end(), "Target") != Entry.OmittedReferences.end())
				{
					auto* Object = Result.Graph.GetReference(Entry.ProjectionId).Get();
					if (!Object || !Object->GetClassIdentity().IsA(TPropertyGrid::StaticIdentity()))
						continue;
					auto* Grid = static_cast<TPropertyGrid*>(Object);
					const auto& Source = Node(Result.Presentation.Snapshot.GetDocument(), Entry.OriginalId);
					const auto Reference = std::get<TDocumentReference>(Value(Source, TPropertyGrid::StaticClass(), "Target"));
					const auto& Target = Node(Result.Presentation.Snapshot.GetDocument(), *Reference.Id);
					TPropertyGridRow Row;
					Row.Key = "metadata:unavailable";
					Row.Name = L"Target";
					Row.ReadOnly = true;
					Row.Value = L"Metadata unavailable: " + Wide(Target.Class);
					Row.Description = L"The configured Target's metadata is unavailable in this preview. Its authored reference is preserved.";
					Grid->SetRows(std::array{ Row });
				}
			Result.Entries = std::move(Plan.Entries);
		}
		catch (const TFormLoadError&)
		{
			Result.Failure = PreviewFailure_ = std::current_exception();
			Result.Error = L"Preview unavailable: " + ErrorText(PreviewFailure_) + L" Use Retry preview.";
		}
		catch (const std::runtime_error&)
		{
			Result.Failure = PreviewFailure_ = std::current_exception();
			Result.Error = L"Preview unavailable: " + ErrorText(PreviewFailure_) + L" Use Retry preview.";
		}
		return Result;
	}

	void TDesignerShell::FrameCommand(TCommand Command)
	{
		const auto Selection = Session_->GetSelection();
		if (Selection.size() != 1)
			return;
		const auto Snapshot = Session_->GetSnapshot();
		const auto& Document = Snapshot.GetDocument();
		const auto& Target = Node(Document, Selection.front());
		if (Command == TCommand::EditFrame)
		{
			auto* Instance = &Target;
			while (!Instance->Frame)
			{
				const auto OwnerNode = std::ranges::find_if(Document.GetData().Nodes,
					[&](const auto& N)
					{
						return std::ranges::find(N.Components, Instance->Id) != N.Components.end();
					});
				if (OwnerNode == Document.GetData().Nodes.end())
					return;
				Instance = &*OwnerNode;
			}
			OpenDocument(Instance->Frame->SourcePath);
			return;
		}
		const bool Events = EventsShown_;
		const auto* Row = (Events ? EventsGrid_ : PropertiesGrid_)->GetSelectedRow();
		if (!Row)
			return;
		std::string Key;
		if (Events && Row->Key.starts_with("event:"))
			Key = Row->Key.substr(6);
		else if (!Events && Display_.Metadata)
		{
			const auto* Plan = Display_.Metadata->Find(Row->Key);
			if (Plan && Plan->GetProperty())
				Key = Plan->GetProperty()->GetName();
		}
		if (Key.empty())
			return;
		auto Edit = Session_->BeginEdit("Revert frame override");
		Edit.RevertFrameValue(Target.Id, Key, Events);
		Session_->Commit(std::move(Edit));
	}

	void TDesignerShell::Open()
	{
		std::optional<std::filesystem::path> Path;
		try
		{
			TModalCommandScope Modal(*this);
			Path = OpenDialog_->Execute(*this);
		}
		catch (const std::system_error&)
		{
			CheckLive();
			if (Transition_ != TTransition::None)
				CancelTransition();
			Expected(std::current_exception());
			return;
		}
		CheckLive();
		if (!Path)
		{
			Status(L"Open cancelled; current document retained.");
			return;
		}
		OpenDocument(*Path);
	}

	void TDesignerShell::OpenDocument(const std::filesystem::path& Path)
	{
		if (auto Replacement = PrepareReplacement(Path))
			RequestTransition(TTransition::Replace, std::move(Replacement));
	}

	std::unique_ptr<TDesignerShell::TReplacement> TDesignerShell::PrepareReplacement(const std::filesystem::path& Path, std::string_view RootClass)
	{
		auto Result = std::make_unique<TReplacement>();
		TEditingSessionOptions Options;
		Options.Limits = Dcl::Detail::AuthoringLimits;
		Options.InitiallySaved = !Path.empty();
		Options.DocumentPolicy = TFormDocumentPolicy::DesignerPreserveUnknown;
		Result->Path = Path.empty() ? Path : Detail::CanonicalFormPath(std::filesystem::absolute(Path).lexically_normal());
		std::optional<TFormDocument> Document;
		if (Path.empty())
			Document = EmptyDocument(ComponentCatalog_.Find(RootClass));
		else
		{
			try
			{
				Document = ReadFormFile(Result->Path, Catalog_, Dcl::Detail::AuthoringLimits, Options.DocumentPolicy);
				ResolveDesignerModules(*Document, Result->Path, Catalog_);
			}
			catch (const std::system_error&)
			{
				Expected(std::current_exception());
				return {};
			}
			catch (const std::length_error&)
			{
				Expected(std::current_exception());
				return {};
			}
		}
		Result->Session = std::make_unique<TEditingSession>(*Document, Catalog_, Options);
		const std::array<std::string_view, 1> Selection{ Result->Session->GetSnapshot().GetDocument().GetData().Root };
		Result->Session->Select(Selection);
		Result->Projection = PrepareProjection(*Result->Session);
		if (!Result->Projection.Graph)
		{
			throw std::invalid_argument("Replacement preview preparation failed; current document retained.");
		}
		return Result;
	}

	void TDesignerShell::Present(TProjection&& Projection, const TShellEffectPlan* Effects)
	{
		auto AppliedEffects = Effects ? *Effects : TShellEffectPlan{};
		if (Effects)
			Effects = &AppliedEffects;
		const auto PublicationSelf = Self_;
		const auto PublicationSession = SessionSerial_;
		const auto PublicationSource = Projection.Presentation.Snapshot;
		const auto CheckPublication = [&]
		{
			CheckLive();
			if (Effects && (PublicationSession != SessionSerial_ || &Session_->GetSnapshot().GetDocument() != &PublicationSource.GetDocument()))
				throw TObsolete{};
		};
		const auto MenuPreview = Canvas_->CaptureMenu();
		using TMenuNode = std::pair<std::string, std::string>;
		std::vector<std::pair<TMenuNode, TLogicalPoint>> ScrollViews;
		if (Preview_)
			for (const auto& Item : Preview_.GetSource().GetData().Nodes)
				if (const auto* View = PreviewScrollView(Preview_.GetReference(Item.Id)))
					ScrollViews.push_back({ { Item.Id, Item.Class }, View->GetScrollOffset() });
		const auto Identify = [&](TComponentId Identity) -> TMenuNode
		{
			if (Identity && Preview_)
				for (const auto& N : Preview_.GetSource().GetData().Nodes)
					if (Preview_.GetReference(N.Id).GetIdentity() == Identity)
						return { N.Id, N.Class };
			return {};
		};
		const auto MenuSource = Identify(MenuPreview.Source.GetIdentity());
		std::vector<TMenuNode> MenuPath;
		MenuPath.reserve(MenuPreview.Path.size());
		for (const auto& Item : MenuPreview.Path)
			MenuPath.push_back(Identify(Item.GetIdentity()));
		if (Preview_)
			std::erase_if(PreviewPages_,
				[&](const auto& P)
				{
					const auto& New = Projection.Presentation.Snapshot.GetDocument();
					const auto At = std::find_if(New.GetData().Nodes.begin(), New.GetData().Nodes.end(),
						[&](const auto& N)
						{
							return N.Id == P.first && Detail::IsPageStack(N.Class);
						});
					if (At == New.GetData().Nodes.end())
						return true;
					const auto& Old = Node(Preview_.GetSource(), P.first);
					return Value(Old, Detail::RequireEditingClass(Catalog_, Old, "read component metadata"), Detail::ActivePageProperty(Old.Class)) !=
						Value(*At, Detail::RequireEditingClass(Catalog_, *At, "compare page selection"), Detail::ActivePageProperty(At->Class));
				});
		InvalidateContext();
		CancelArmed();
		CancelGesture();
		AdornmentError_.clear();
		Advance(DocumentSerial_);
		Advance(SelectionSerial_);
		Scene_ = {};
		RestorePending_ = true;
		// Invalidate input mapping before retiring native windows (which may dispatch sent messages).
		auto PreviousPresentation = std::move(Display_);
		Display_ = {};
		std::optional<Detail::TPreparedDesignFormUpdate> Retained;
		bool KeepGraph = false;
		if (Effects && AppliedEffects.FullReason == TShellFullReason::None && Projection.Retained && Preview_)
		{
			const auto Current = [PublicationSelf, PublicationSession, PublicationSource]
			{
				auto* Shell = PublicationSelf.Get();
				return Shell && Shell->SessionSerial_ == PublicationSession &&
					&Shell->Session_->GetSnapshot().GetDocument() == &PublicationSource.GetDocument();
			};
			Retained.emplace(
				Detail::PrepareDesignFormUpdate(Preview_, Projection.Retained->Document, Projection.Retained->Components, *Canvas_, Current));
			if (Retained->GetReason() == Detail::TDesignUpdateReason::None)
				KeepGraph = Retained->Apply();
			CheckPublication();
			AppliedEffects.AppliedGroups = Retained->GetAppliedGroups();
			AppliedEffects.DeferredGroups = Retained->GetDeferredGroups();
			AppliedEffects.RetryPasses = Retained->GetRetryPasses();
			AppliedEffects.Recreations = Retained->GetRecreationCount();
			AppliedEffects.Provider = Retained->GetProvider();
			AppliedEffects.InPlace = KeepGraph;
			if (KeepGraph)
				Projection.Entries = std::move(Projection.Retained->Entries);
			else
				switch (Retained->GetReason())
				{
					case Detail::TDesignUpdateReason::Unavailable:
						AppliedEffects.FullReason = TShellFullReason::Unavailable;
						break;
					case Detail::TDesignUpdateReason::Topology:
						AppliedEffects.FullReason = TShellFullReason::Topology;
						break;
					case Detail::TDesignUpdateReason::Opaque:
						AppliedEffects.FullReason = TShellFullReason::Opaque;
						break;
					case Detail::TDesignUpdateReason::Document:
						AppliedEffects.FullReason = TShellFullReason::Document;
						break;
					case Detail::TDesignUpdateReason::Provider:
						AppliedEffects.FullReason = TShellFullReason::Provider;
						break;
					case Detail::TDesignUpdateReason::Namespace:
						AppliedEffects.FullReason = TShellFullReason::Namespace;
						break;
					case Detail::TDesignUpdateReason::MissingProvider:
						AppliedEffects.FullReason = TShellFullReason::MissingProvider;
						break;
					case Detail::TDesignUpdateReason::Stale:
						AppliedEffects.FullReason = TShellFullReason::StaleView;
						break;
					case Detail::TDesignUpdateReason::InPlaceRefused:
						AppliedEffects.FullReason = TShellFullReason::InPlaceRefused;
						break;
					case Detail::TDesignUpdateReason::InPlaceCallbackFailure:
						AppliedEffects.FullReason = TShellFullReason::InPlaceCallbackFailure;
						break;
					case Detail::TDesignUpdateReason::None:
						throw std::logic_error("Retained update failed without a reason.");
				}
		}
		if (!KeepGraph)
		{
			Canvas_->Detach();
			CheckLive();
			Retained.reset();
			Preview_ = {};
			if (Projection.Retained && !Projection.Failure)
				Projection = PrepareProjection(*Session_);
			CheckPublication();
		}
		if (!Effects || Effects->FullReason != TShellFullReason::None)
		{
			SyncBrowser(Projection.Presentation);
			SyncTray(Projection.Presentation);
			SyncModuleMenu(*OpenModules_, TCommand::OpenModule);
			SyncModuleMenu(*RemoveModules_, TCommand::RemoveModule);
		}
		else
		{
			if (Effects->Browser || Effects->Selector)
				SyncBrowserLabels(Projection.Presentation, *Effects);
			if (Effects->Tray)
			{
				SyncTray(Projection.Presentation);
			}
		}
		CheckPublication();
		if (!KeepGraph)
		{
			Preview_ = std::move(Projection.Graph);
			PreviewModules_ = std::move(Projection.Modules);
		}
		PreviewOriginal_ = Projection.Presentation.Snapshot;
		PreviewEntries_ = std::move(Projection.Entries);
		if (Preview_ && !IsModule())
		{
			try
			{
				if (!KeepGraph)
				{
					Canvas_->Attach(Preview_.GetRoot());
					CheckLive();
					Canvas_->RefreshView();
					CheckLive();
				}
				RestorePages();
				CheckLive();
				for (const auto& [Previous, Origin] : ScrollViews)
				{
					const auto& Nodes = Preview_.GetSource().GetData().Nodes;
					const auto At = std::find_if(Nodes.begin(), Nodes.end(),
						[&](const auto& N)
						{
							return N.Id == Previous.first && N.Class == Previous.second;
						});
					if (At != Nodes.end())
						if (auto* View = PreviewScrollView(Preview_.GetReference(At->Id)))
						{
							View->SetScrollOffset(Origin);
							CheckLive();
						}
				}
				const auto Resolve = [&](const TMenuNode& Before) -> TComponentRef<TComponent>
				{
					if (Before.first.empty())
						return {};
					const auto& Nodes = Preview_.GetSource().GetData().Nodes;
					const auto Found = std::find_if(Nodes.begin(), Nodes.end(),
						[&](const auto& N)
						{
							return N.Id == Before.first && N.Class == Before.second;
						});
					return Found == Nodes.end() ? TComponentRef<TComponent>{} : Preview_.GetReference(Found->Id);
				};
				TDesignMenuPreviewState Restored;
				Restored.Source = Resolve(MenuSource);
				Restored.PopupPosition = MenuPreview.PopupPosition;
				Restored.ExpandSelected = MenuPreview.ExpandSelected;
				if (Restored.Source && Restored.Source.Get()->GetClassIdentity().IsA(TMainMenu::StaticIdentity()) &&
					Preview_.GetRoot().GetMainMenu().Get() != Restored.Source.Get())
					Restored.Source = {};
				if (Restored.Source)
				{
					auto* PathOwner = Restored.Source.Get();
					for (std::size_t Level = 0; Level < MenuPath.size(); ++Level)
					{
						const auto Ref = Resolve(MenuPath[Level]);
						if (!Ref || Ref.Get()->GetOwner() != PathOwner || !Ref.Get()->GetClassIdentity().IsA(TMenuItem::StaticIdentity()))
							break;
						auto* Item = static_cast<TMenuItem*>(Ref.Get());
						if (Level + 1 < MenuPath.size() && Item->GetKind() != TMenuItemKind::Submenu)
							break;
						Restored.Path.emplace_back(*Item);
						PathOwner = Item;
					}
					if (Restored.Path.size() == MenuPath.size())
					{
						if (MenuPreview.Selected.GetIdentity() && !Restored.Path.empty())
							Restored.Selected = Restored.Path.back();
					}
					else
						Restored.ExpandSelected = !Restored.Path.empty();
					Canvas_->RestoreMenu(Restored);
					CheckLive();
				}
			}
			catch (const std::exception&)
			{
				Projection.Failure = PreviewFailure_ = std::current_exception();
				Canvas_->Detach();
				CheckLive();
				Preview_ = {};
				Projection.Error = L"Preview unavailable: " + ErrorText(PreviewFailure_) + L" Use Retry preview.";
			}
		}
		CheckLive();
		if (!IsCurrentPresentation(Projection.Presentation))
			Projection.Presentation = PrepareModelPresentation(*Session_);
		try
		{
			auto Decorated = Projection.Presentation;
			DecoratePreviewPresentation(Decorated);
			Projection.Presentation = std::move(Decorated);
		}
		catch (const std::exception&)
		{
			Projection.Failure = PreviewFailure_ = std::current_exception();
			Canvas_->Detach();
			CheckLive();
			Preview_ = {};
			Projection.Error = L"Preview unavailable: " + ErrorText(PreviewFailure_) + L" Use Retry preview.";
		}
		CheckPublication();
		if (Effects && (BrowserStale_ || SelectorStale_))
		{
			if (BrowserFailure_)
				std::rethrow_exception(BrowserFailure_);
			if (SelectorFailure_)
				std::rethrow_exception(SelectorFailure_);
			throw std::logic_error("Selective browser publication did not produce a current view.");
		}
		SyncSelection(Projection.Presentation, !Effects || PreviousPresentation.Targets != Projection.Presentation.Targets);
		CheckPublication();
		if (Effects && (BrowserStale_ || SelectorStale_))
			throw std::runtime_error("Shell selection publication failed.");
		auto Applied = Effects ? *Effects : TShellEffectPlan{};
		if (Effects && Applied.FullReason == TShellFullReason::None)
		{
			Applied.Properties = !SameInspectorRows(PreviousPresentation.Properties, Projection.Presentation.Properties);
			Applied.Events = !SameInspectorRows(PreviousPresentation.Events, Projection.Presentation.Events);
			if (PreviousPresentation.Targets != Projection.Presentation.Targets)
				Applied.Properties = Applied.Events = true;
		}
		UpdateInspector(Projection.Presentation, Effects ? &Applied : nullptr);
		LastEffects_ = std::move(Applied);
		Display_ = std::move(Projection.Presentation);
		CheckPublication();
		SyncMenuEditors();
		SyncToolbarEditors();
		CheckPublication();
		if (Retained && KeepGraph)
			Retained->Publish();
		if (Preview_ && !IsModule())
			Detail::PublishDesignFormOrigin(Preview_, *Canvas_);
		PreviewError_ = std::move(Projection.Error);
		PreviewFailure_ = std::move(Projection.Failure);
		ProjectionError_ = {};
		StatusDirty_ = true;
		if (!PreviewError_.empty())
		{
			Status(PreviewError_, TStatusKind::Error);
		}
		LayoutFailed_ = false;
		UpdatePreviewState();
		UpdateDocumentState();
		CheckPublication();
	}

	void TDesignerShell::CompletePreviewRecovery()
	{
		if (Preview_ && PreviewError_.empty())
			ModelError_ = {};
	}

	void TDesignerShell::Refresh()
	{
		Present(PrepareProjection(*Session_));
	}

	void TDesignerShell::InstallReplacement()
	{
		InvalidateCommandContext();
		if (ActiveTreeEditor_)
			ActiveTreeEditor_.Get()->Abort();
		if (ActiveListEditor_)
			Detail::TListDataDialogAccess::Abort(*ActiveListEditor_.Get());
		PreviewPages_.clear();
		if (Canvas_->IsViewActive())
			Canvas_->RestoreMenu({});
		CloseMenuEditors();
		CloseToolbarEditors();
		ImageEditorRequest_.reset();
		ImageEditorQueued_ = false;
		Advance(SessionSerial_);
		auto Replacement = std::move(Replacement_);
		PropertiesGrid_->CancelEdit();
		EventsGrid_->CancelEdit();
		ModelSubscription_.Reset();
		const bool WasModule = IsModule();
		Session_.swap(Replacement->Session);
		SavedPath_.swap(Replacement->Path);
		ObserveSession();
		CancelArmed();
		if (WasModule != IsModule())
		{
			if (!WasModule)
			{
				Viewport_->Visible = false;
				Tray_->Parent = Centre_;
				if (LayoutReady_)
					HideModuleTray();
			}
			else
			{
				Tray_->Parent = Tools_[3];
				Viewport_->Visible = true;
				Tools_[3]->Visible = TrayWasVisible_;
			}
			BuildToolbox();
		}
		CheckLive();
		Present(std::move(Replacement->Projection));
	}

	void TDesignerShell::UpdateDocumentState()
	{
		UpdateSelectionStatus();
		CheckLive();
	}

	bool TDesignerShell::BeforeMenuSelection(TComponentRef<TMenuItem> Item)
	{
		if (Busy_ || NativeAdornmentWork_ || LayoutFailed_ || QuestionPhase_ != TQuestionPhase::Idle || !Preview_ || !Canvas_->IsViewActive() ||
			!Item)
			return false;
		const auto Self = Self_;
		Attempt();
		TWork Work(*this);
		if (!AcceptPendingProperty() || !Self || !Item)
			return false;
		const auto Snapshot = Session_->GetSnapshot();
		for (const auto& Node : Snapshot.GetDocument().GetData().Nodes)
			if (Node.Class == "TMenuItem" && HasActualPreview(Node.Id) &&
				Preview_.GetReference<TMenuItem>(Node.Id).GetIdentity() == Item.GetIdentity())
				return true;
		return false;
	}

	void TDesignerShell::CanvasInput(const TDesignInput& Input)
	{
		TDispatchScope Dispatch(GetContext());
		if (Input.Kind == TDesignInputKind::ContextMenu)
		{
			OpenContext(Input);
			return;
		}
		if (Input.Kind == TDesignInputKind::ViewChanged)
		{
			CancelGesture();
			QueueAdornment();
			return;
		}
		if (Input.Kind == TDesignInputKind::Cancel)
		{
			const bool Deferred = (Gesture_ || Completing_) && !Busy_ && !NativeAdornmentWork_ &&
				(Input.Generation != Scene_.NativeGeneration || !Canvas_->IsViewActive());
			const bool WasToolDrag = ToolDrag_;
			CancelGesture();
			if (WasToolDrag)
			{
				CancelArmed();
				Status(L"Placement cancelled.");
			}
			if (Deferred)
			{
				QueueAdornment();
			}
			else
			{
				DrainAdornment();
			}
			return;
		}
		if (Input.Kind == TDesignInputKind::KeyDown && (Input.Key == VK_ESCAPE || Input.Key == VK_TAB))
		{
			if (Input.Key == VK_TAB)
			{
				Attempt();
				TabPending_ = true;
				TabPrevious_ = Input.Shift;
			}
			else if (!Busy_)
			{
				if (Gesture_ || Completing_ || !ArmedClass_.empty())
					Execute(TCommand::Pointer);
				else
				{
					Attempt();
					TWork Work(*this);
					SelectParent();
				}
			}
			else
				Attempt();
			DrainAdornment();
			return;
		}
		if (Input.Kind == TDesignInputKind::PointerDown &&
			(Input.Button == WM_LBUTTONDOWN || Input.Button == WM_RBUTTONDOWN || Input.Button == WM_NCRBUTTONDOWN))
			ConsumeContext_ = false;
		if (Input.Kind == TDesignInputKind::PointerDown && (Gesture_ || ToolDrag_))
		{
			ConsumeContext_ = Input.Button == WM_RBUTTONDOWN || Input.Button == WM_NCRBUTTONDOWN;
			CancelGesture();
			DrainAdornment();
			return;
		}
		if (Input.Kind == TDesignInputKind::PointerUp && (Gesture_ || ToolDrag_) && (Busy_ || NativeAdornmentWork_))
		{
			CancelGesture();
			return;
		}
		if (Busy_ || NativeAdornmentWork_ || LayoutPending_ || Sizing_ || LayoutFailed_ || !AdornmentError_.empty() ||
			QuestionPhase_ != TQuestionPhase::Idle || !Preview_ || !Canvas_->IsViewActive() || Input.Generation != Canvas_->GetViewGeneration())
		{
			if ((Gesture_ || ToolDrag_) && (!Canvas_->IsViewActive() || Input.Generation != Canvas_->GetViewGeneration()))
			{
				CancelGesture();
				DrainAdornment();
			}
			return;
		}
		TWork Work(*this);
		try
		{
			if (Input.Kind == TDesignInputKind::PointerWheel)
			{
				const auto Point = MapPoint(HWND_DESKTOP, Canvas_->GetHandle(), { Input.ScreenPosition.X, Input.ScreenPosition.Y });
				const auto Id = HitVisual(Point);
				if (!Id.empty() && HasActualPreview(Id))
					if (auto* C = PreviewVisual(Preview_.GetReference(Id)))
					{
						auto* ViewportParent = Detail::TControlAccess::Window(*C);
						if (!ViewportParent)
							ViewportParent = C->GetParent();
						for (; ViewportParent; ViewportParent = ViewportParent->GetParent())
						{
							LRESULT Result = 0;
							if (Detail::TScrollingAccess::Message(*ViewportParent, ViewportParent->GetHandle(), Input.Button,
									MAKEWPARAM(0, static_cast<WORD>(Input.WheelDelta)), 0, Result))
								return;
						}
					}
				return;
			}
			if (Input.Kind == TDesignInputKind::KeyDown && Input.Control &&
				(Input.Key == VK_LEFT || Input.Key == VK_RIGHT || Input.Key == VK_UP || Input.Key == VK_DOWN))
			{
				NudgeSelection(Input.Key, Input.Shift);
				return;
			}
			if (Input.Kind == TDesignInputKind::KeyDown && Input.Shift && !Input.Control && !Input.Alt &&
				(Input.Key == VK_LEFT || Input.Key == VK_RIGHT || Input.Key == VK_UP || Input.Key == VK_DOWN))
			{
				ResizeSelection(Input.Key);
				return;
			}
			if (Input.HitPart && Input.HitPart.Get()->GetClassIdentity().IsA(TToolBarButton::StaticIdentity()))
			{
				const auto Snapshot = Session_->GetSnapshot();
				for (const auto& N : Snapshot.GetDocument().GetData().Nodes)
					if (N.Class == "TToolBarButton" && HasActualPreview(N.Id) &&
						Preview_.GetReference(N.Id).GetIdentity() == Input.HitPart.GetIdentity())
					{
						Attempt();
						RequestSelection(N.Id);
						return;
					}
				return;
			}
			if (Input.Kind == TDesignInputKind::MenuSelect)
			{
				if (!Input.MenuItem)
					return;
				const auto Snapshot = Session_->GetSnapshot();
				for (const auto& Node : Snapshot.GetDocument().GetData().Nodes)
					if (Node.Class == "TMenuItem" && HasActualPreview(Node.Id) &&
						Preview_.GetReference<TMenuItem>(Node.Id).GetIdentity() == Input.MenuItem.GetIdentity())
					{
						RequestSelection(Node.Id);
						return;
					}
				return;
			}
			if (ToolDrag_)
			{
				if (Input.Kind == TDesignInputKind::PointerMove || (Input.Kind == TDesignInputKind::PointerUp && Input.Button == WM_LBUTTONUP))
				{
					ToolDragPointer(Input);
				}
				return;
			}
			if (Gesture_)
			{
				if (Input.Kind == TDesignInputKind::PointerMove || (Input.Kind == TDesignInputKind::PointerUp && Input.Button == WM_LBUTTONUP))
				{
					GesturePointer(Input);
				}
				return;
			}
			if (Input.Kind != TDesignInputKind::PointerDown || Input.Button != WM_LBUTTONDOWN)
			{
				return;
			}
			const auto SurfacePixelPoint = MapPoint(HWND_DESKTOP, Canvas_->GetHandle(), { Input.ScreenPosition.X, Input.ScreenPosition.Y });

			auto Grip = TGrip::None;
			if (ArmedClass_.empty() && Scene_.Snapshot && Scene_.Selected && ValidScene(Scene_))
			{
				Grip = Scene_.Shape.Hit(SurfacePixelPoint);
				if (Scene_.Root && Grip == TGrip::Move)
				{
					Grip = TGrip::None;
				}
			}
			auto Id = Grip != TGrip::None ? Scene_.Id : HitVisual(SurfacePixelPoint);
			if (!ArmedClass_.empty())
			{
				const auto& Entry = ComponentCatalog_.Find(ArmedClass_);
				if (Entry.IsVisual() && Id.empty())
				{
					Status(L"Choose a container in the form.", TStatusKind::Error);
					return;
				}
				Attempt();
				if (!AcceptPendingProperty())
					return;
				PlaceAt(Entry, SurfacePixelPoint);
				return;
			}
			if (Id.empty())
				return;
			if (Id != Display_.SelectedId)
			{
				Attempt();
				RequestSelection(Id);
				return;
			}
			if (HasPendingProperty())
			{
				Attempt();
				if (AcceptPendingProperty())
					Status(L"Property accepted; press again to drag.");
				return;
			}
			if (Grip == TGrip::None && !Scene_.Root)
			{
				Grip = TGrip::Move;
			}
			if (Grip != TGrip::None)
			{
				BeginGesture(SurfacePixelPoint, Grip);
			}
		}
		catch (const std::invalid_argument&)
		{
			if (!Self_)
			{
				return;
			}
			OperationError_ = std::current_exception();
			CancelGesture();
			Status(ErrorText(OperationError_), TStatusKind::Error);
		}
		catch (const std::out_of_range&)
		{
			if (!Self_)
			{
				return;
			}
			OperationError_ = std::current_exception();
			CancelGesture();
			Status(ErrorText(OperationError_), TStatusKind::Error);
		}
		catch (const std::logic_error&)
		{
			if (!Self_)
			{
				return;
			}
			OperationError_ = std::current_exception();
			CancelGesture();
			Status(L"Gesture cancelled: " + ErrorText(OperationError_), TStatusKind::Error);
		}
		catch (const std::runtime_error&)
		{
			if (!Self_)
			{
				return;
			}
			OperationError_ = std::current_exception();
			AdornmentFailure(ErrorText(OperationError_));
		}
		catch (const TFormError& E)
		{
			OperationError_ = std::current_exception();
			CancelGesture();
			Status(Diagnostic(E), TStatusKind::Error);
		}
		catch (const TObsolete&)
		{
		}
	}

#include "questions.inc"

	void TDesignerShell::OpenPackageManager()
	{
		const auto Path = PackageSettingsPath_.empty() ? DefaultComponentPackageConfigurationPath() : PackageSettingsPath_;
		auto Manager = MakeComponent<TPackageManager>(TConstructionContext(GetContext()), Path);
		Manager->Opened_ = std::exchange(PackageManagerOpened_, nullptr);
		TModalCommandScope Modal(*this);
		const auto Result = Manager->Execute(*this, IsWindowVisible(GetHandle()) ? SW_SHOWNORMAL : SW_HIDE);
		CheckLive();
		Status(Result == TModalResult::Accepted ? L"Package configuration saved. Changes apply next launch." : L"Package configuration unchanged.");
	}

	void TDesignerShell::RequestTransition(TTransition Transition, std::unique_ptr<TReplacement> Replacement)
	{
		Transition_ = Transition;
		Replacement_ = std::move(Replacement);
		if (Session_->IsContentModified())
		{
			Advance(QuestionSerial_);
			QuestionSnapshot_ = Session_->GetSnapshot();
			QuestionSessionSerial_ = SessionSerial_;
			SetQuestionPhase(TQuestionPhase::Pending);
			ScheduleQuestion();
		}
		else
		{
			FinishTransition();
		}
	}

	void TDesignerShell::FinishTransition()
	{
		const auto Transition = std::exchange(Transition_, TTransition::None);
		SaveJob_.reset();
		SetQuestionPhase(TQuestionPhase::Idle, Transition == TTransition::Close);
		QuestionSnapshot_ = {};
		if (Transition == TTransition::Replace)
		{
			InstallReplacement();
			if (IsModule())
				Status(SavedPath_.empty() ? L"New unsaved data module." : L"Opened data module.");
			else
				Status(SavedPath_.empty() ? L"New unsaved form." : L"Opened form.");
		}
		else if (Transition == TTransition::Close)
		{
			SaveLayout();
			Canvas_->Detach();
			CheckLive();
			Preview_ = {};
			Display_ = {};
			Close();
		}
	}

	void TDesignerShell::CancelTransition(bool Retiring)
	{
		Advance(QuestionSerial_);
		Transition_ = TTransition::None;
		Replacement_.reset();
		SaveJob_.reset();
		SetQuestionPhase(TQuestionPhase::Idle, Retiring);
		QuestionQueued_ = false;
		QuestionRetryBlocked_ = false;
		QuestionSnapshot_ = {};
	}

	void TDesignerShell::Save(bool SaveAs)
	{
		const auto Source = Self_;
		const auto SourceSession = SessionSerial_;
		const auto RequestSerial = QuestionSerial_;
		const bool NewPath = SaveAs || SavedPath_.empty();
		auto Path = SavedPath_;
		if (NewPath)
		{
			const auto& Data = Session_->GetSnapshot().GetDocument().GetData();
			SaveDialog_->FileName = SavedPath_.empty() ? Wide(Node(Session_->GetSnapshot().GetDocument(), Data.Root).Name) + Detail::FormExtension
													   : SavedPath_.filename().native();
			if (!SavedPath_.empty())
				SaveDialog_->InitialFolder = SavedPath_.parent_path();
			std::optional<std::filesystem::path> Chosen;
			try
			{
				TModalCommandScope Modal(*this);
				Chosen = SavePathDecision_ ? SavePathDecision_() : SaveDialog_->Execute(*this);
			}
			catch (const std::system_error&)
			{
				if (!Source || SessionSerial_ != SourceSession || QuestionSerial_ != RequestSerial)
					return;
				if (Transition_ != TTransition::None)
					CancelTransition();
				Expected(std::current_exception());
				return;
			}
			if (!Source || SessionSerial_ != SourceSession || QuestionSerial_ != RequestSerial)
				return;
			if (!Chosen)
			{
				if (Transition_ != TTransition::None)
					CancelTransition();
				Status(L"Save cancelled; document retained.");
				return;
			}
			Path = *Chosen;
		}
		if (QuestionPhase_ == TQuestionPhase::Saving && !QuestionCurrent(QuestionSerial_))
		{
			CancelTransition();
			Status(L"Save choice became obsolete; the current document is retained.");
			return;
		}
		SaveDocument(std::move(Path));
	}

	void TDesignerShell::SaveDocument(std::filesystem::path Path)
	{
		Path = Detail::CanonicalFormPath(std::filesystem::absolute(Path).lexically_normal());
		const auto Snapshot = Session_->GetSnapshot();
		auto Marker = Session_->PrepareSavedMarker(Snapshot);
		auto Success = L"Saved: " + Path.native();
		std::unique_ptr<TReplacement> ReplacementAfterSave;
		if (Transition_ == TTransition::Replace && !Replacement_->Path.empty() && SamePath(Path, Replacement_->Path))
		{
			// Opening the save destination must show the bytes about to be published,
			// rather than marking the earlier prepared file contents as saved.
			ReplacementAfterSave = std::make_unique<TReplacement>();
			ReplacementAfterSave->Path = Path;
			TEditingSessionOptions Options;
			Options.Limits = Dcl::Detail::AuthoringLimits;
			Options.InitiallySaved = true;
			Options.DocumentPolicy = Session_->GetDocumentPolicy();
			ReplacementAfterSave->Session = std::make_unique<TEditingSession>(Snapshot.GetDocument(), Catalog_, Options);
			const std::array<std::string_view, 1> Selection{ Snapshot.GetDocument().GetData().Root };
			ReplacementAfterSave->Session->Select(Selection);
			ReplacementAfterSave->Projection = PrepareProjection(*ReplacementAfterSave->Session);
			if (!ReplacementAfterSave->Projection.Graph)
			{
				throw std::invalid_argument("Cannot prepare the newly saved Open document; current document retained.");
			}
		}
		SaveJob_.emplace(
			TSaveJob{ Snapshot, Marker, std::move(Path), std::move(Success), std::move(ReplacementAfterSave), Session_->GetDocumentPolicy() });
		WriteSave();
	}

	bool TDesignerShell::WriteSave()
	{
		const auto Self = Self_;
		const auto SessionSerial = SessionSerial_;
		const auto Serial = QuestionSerial_;
		const bool Transition = Transition_ != TTransition::None;
		auto Job = std::move(*SaveJob_);
		SaveJob_.reset();
		try
		{
			SaveFormFile(Job.Path, Job.Snapshot.GetDocument(), Catalog_, Dcl::Detail::AuthoringLimits, Job.Policy);
		}
		catch (const std::system_error&)
		{
			if (Self && SessionSerial_ == SessionSerial && QuestionSerial_ == Serial)
			{
				CancelTransition();
				Expected(std::current_exception());
			}
			return false;
		}
		if (!Self || SessionSerial_ != SessionSerial)
			return false;
		Job.Marker.Publish();
		SavedPath_.swap(Job.Path);
		if (QuestionSerial_ != Serial)
			return true;
		if (Transition && !QuestionCurrent(Serial))
		{
			CancelTransition();
			Status(L"Saved submitted content; newer document changes are retained.");
			UpdateDocumentState();
			return true;
		}
		if (Job.ReplacementAfterSave)
			Replacement_ = std::move(Job.ReplacementAfterSave);
		Status(Job.Success);
		SetQuestionPhase(TQuestionPhase::Idle);
		UpdateDocumentState();
		if (Transition_ != TTransition::None)
		{
			if (!AcceptPendingProperty() || !QuestionCurrent(Serial))
			{
				CancelTransition();
				return true;
			}
			FinishTransition();
		}
		return true;
	}

	void TDesignerShell::Execute(TCommand Command)
	{
		if (Command == TCommand::Restore)
		{
			RestoreQueued_ = false;
			if (!Busy_ && !NativeAdornmentWork_ && !Sizing_)
			{
				const bool Layout = DeferredProjection(TDeferredFailureSource::Layout,
					[&]
					{
						SettleLayout();
					});
				if (Layout)
					DeferredProjection(TDeferredFailureSource::Adornments,
						[&]
						{
							DrainAdornment();
						});
				DeferredProjection(TDeferredFailureSource::Status,
					[&]
					{
						UpdateSelectionStatus();
					});
				Detail::TFormAccess::UpdateCommandsNoThrow(*this);
				SignalProbeReady();
			}
			return;
		}
		const bool HadGesture = Gesture_.has_value() || Completing_;
		if (Command == TCommand::Basis)
		{
			Attempt();
			if (HadGesture || LayoutReady_)
			{
				RequestLayoutRebind();
			}
			return;
		}
		for (const auto& B : CommandBindings_)
			if (B.Command == Command && B.Action)
			{
				CommandActions_->Execute(B.Action.Get()->GetActionId());
				return;
			}
	}

	void TDesignerShell::Perform(TCommand Command, const std::filesystem::path* DocumentPath, std::string Module)
	{
		if (Busy_ || CompletingCommands_)
			return;
		if (QuestionPhase_ != TQuestionPhase::Idle || GetDialogActive())
			return;
		TDispatchScope Dispatch(GetContext());
		TWork Work(*this);
		try
		{
			if (Command == TCommand::Basis)
			{
				return;
			}
			if (Command == TCommand::StatusDetails)
			{
				ShowStatusDetails();
				return;
			}
			if (Command == TCommand::About)
			{
				ShowAbout();
				return;
			}
			if (Command == TCommand::Packages)
			{
				OpenPackageManager();
				return;
			}
			RestorePending_ = true;
			if (Command == TCommand::Pointer)
			{
				CancelGesture();
				CancelArmed();
				Status(L"Pointer selected.");
				return;
			}
			if (Command == TCommand::SnapToGrid)
			{
				ApplyGridSettings({ !SnapToGrid_, ShowGrid_, GridSpacing_ });
				return;
			}
			if (Command == TCommand::ShowGrid)
			{
				ApplyGridSettings({ SnapToGrid_, !ShowGrid_, GridSpacing_ });
				return;
			}
			if (Command == TCommand::GridSpacing)
			{
				OpenGridSpacing();
				return;
			}
			const auto RetryArmed = Command == TCommand::Retry ? ArmedClass_ : std::string{};
			if (!AcceptPendingProperty())
				return;
			if (Command != TCommand::Retry)
				CancelArmed();
			if (Command >= TCommand::ToggleToolbox && Command <= TCommand::ToggleTray)
			{
				auto& Tool = *Tools_[static_cast<unsigned>(Command) - static_cast<unsigned>(TCommand::ToggleToolbox)];
				CoordinateLayout(
					[&]
					{
						Tool.Visible = !Tool.GetVisible();
					});
				Status(L"Tool visibility changed.");
				return;
			}
			if (Command == TCommand::ToggleDescription)
			{
				CoordinateLayout(
					[&]
					{
						const bool Visible = !DescriptionPane_->GetVisible();
						DescriptionPane_->Visible = Visible;
						DescriptionSplitter_->Visible = Visible;
					});
				Status(L"Description visibility changed.");
				return;
			}
			if (const auto Mode = CommandColorMode(Command))
			{
				TApplication(GetContext()).SetColorMode(*Mode);
				return;
			}
			if (Command == TCommand::ResetLayout)
			{
				ResetLayout();
				Status(L"Window layout reset to the default.");
				return;
			}
			switch (Command)
			{
				case TCommand::InsertObject:
				{
					const std::string Id(Session_->GetSelection().front());
					auto Edit = Session_->BeginEdit("Insert OLE object");
					auto Object = MakeComponent<TOleContainer>(TConstructionContext(GetContext()));
					{
						TModalCommandScope Modal(*this);
						if (!Object->InsertObjectDialog(GetHandle()))
							break;
					}
					CheckLive();
					Edit.SetProperties(Id,
						std::array{ TFormProperty("ObjectData", Utf8(Object->GetObjectData())),
							TFormProperty("LinkPath", Utf8(Object->GetLinkPath())), TFormProperty("Iconic", Object->GetIconic()) });
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::ImageEditor:
					if (Session_->GetSelection().size() == 1)
						QueueImageEditor(Session_->GetSelection().front());
					break;
				case TCommand::ToolbarEditor:
					if (Session_->GetSelection().size() == 1)
						OpenToolbarEditor(Session_->GetSelection().front());
					break;
				case TCommand::TreeItems:
					OpenTreeItems();
					break;
				case TCommand::AlignLefts:
				case TCommand::AlignCenters:
				case TCommand::AlignRights:
				case TCommand::AlignTops:
				case TCommand::AlignMiddles:
				case TCommand::AlignBottoms:
				case TCommand::SameWidth:
				case TCommand::SameHeight:
				case TCommand::SameSize:
				case TCommand::CenterHorizontally:
				case TCommand::CenterVertically:
					ApplyFormat(Command);
					break;
				case TCommand::ListColumns:
					OpenListEditor(TListDataEditorKind::Columns);
					break;
				case TCommand::ListItems:
					OpenListEditor(TListDataEditorKind::Items);
					break;
				case TCommand::ListGroups:
					OpenListEditor(TListDataEditorKind::Groups);
					break;
				case TCommand::ListSpacing:
					OpenListEditor(TListDataEditorKind::Spacing);
					break;
				case TCommand::FileFilters:
					OpenFileFilters();
					break;
				case TCommand::MoveToParent:
					OpenParentPicker();
					break;
				case TCommand::RevealSelection:
					RevealSelection();
					break;
				case TCommand::OpenContextMenu:
					if (Session_->GetSelection().size() == 1)
						OpenContextMenu(Session_->GetSelection().front());
					break;
				case TCommand::RibbonEditor:
					if (Session_->GetSelection().size() == 1)
						OpenMenuEditor(Session_->GetSelection().front());
					break;
				case TCommand::AddRibbonGroup:
				{
					const auto [Ribbon, Page] = PageTarget();
					if (Page.empty())
						break;
					auto Edit = Session_->BeginEdit("Add ribbon group");
					const auto Group =
						Edit.Insert("TRibbonGroup", Page, Page, "RibbonGroup", true, std::array{ TFormProperty("Caption", std::string("Group")) });
					AttachRibbonBar(Edit, Ribbon, Group);
					Edit.SetResultSelection(std::array<std::string_view, 1>{ Group });
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::MenuEditor:
					if (Session_->GetSelection().size() == 1)
						OpenMenuEditor(Session_->GetSelection().front());
					break;
				case TCommand::AddPage:
				case TCommand::InsertPage:
				case TCommand::DeletePage:
				case TCommand::MovePageLeft:
				case TCommand::MovePageRight:
				case TCommand::SetActivePage:
					PerformPageCommand(Command);
					break;
				case TCommand::OpenModule:
				{
					const auto Path = Session_->GetSnapshot().GetDocument().GetData().ModuleSources.at(Module).SourcePath;
					OpenDocument(Path);
					break;
				}
				case TCommand::RemoveModule:
				{
					auto Edit = Session_->BeginEdit("Remove data module");
					Edit.RemoveModule(Module);
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::AddModule:
					AddModule();
					break;
				case TCommand::NewModule:
					RequestTransition(TTransition::Replace, PrepareReplacement({}, "TDataModule"));
					break;
				case TCommand::NewFrame:
					RequestTransition(TTransition::Replace, PrepareReplacement({}, "TFrame"));
					break;
				case TCommand::EditFrame:
				case TCommand::RevertFrame:
					FrameCommand(Command);
					break;
				case TCommand::New:
					RequestTransition(TTransition::Replace, PrepareReplacement());
					break;
				case TCommand::Open:
					if (DocumentPath)
						OpenDocument(*DocumentPath);
					else
						Open();
					break;
				case TCommand::Close:
					RequestTransition(TTransition::Close);
					break;
				case TCommand::Save:
					if (DocumentPath)
						SaveDocument(*DocumentPath);
					else
						Save(false);
					break;
				case TCommand::SaveAs:
					if (DocumentPath)
						SaveDocument(*DocumentPath);
					else
						Save(true);
					break;
				case TCommand::Undo:
					Session_->Undo();
					break;
				case TCommand::Redo:
					Session_->Redo();
					break;
				case TCommand::Delete:
				{
					if (!CanDelete())
						throw std::invalid_argument("The root form cannot be deleted. Select a component.");
					std::vector<std::string_view> Ids;
					for (const auto& Id : Session_->GetSelection())
						Ids.push_back(Id);
					DeleteComponents(Ids);
					break;
				}
				case TCommand::BringFront:
				case TCommand::SendBack:
				{
					const auto Orders = PrepareOrder(Command == TCommand::BringFront);
					if (Orders.empty())
						break;
					auto Edit = Session_->BeginEdit(Command == TCommand::BringFront ? "Bring to Front" : "Send to Back");
					for (const auto& [ContainerId, Rows] : Orders)
					{
						std::vector<std::string_view> Order(Rows.begin(), Rows.end());
						Edit.Reorder(ContainerId, Order);
					}
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::AddAction:
				{
					const auto OwnerId = ActionOwner();
					if (OwnerId.empty())
						throw std::invalid_argument("Select an Action List or one of its actions.");
					auto Edit = Session_->BeginEdit("Add Action");
					const auto Id = Edit.Insert("TAction", OwnerId, {}, "Action", true);
					Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::AddCheck:
				case TCommand::AddCheckGroup:
				case TCommand::AddDropDown:
				case TCommand::AddItem:
				case TCommand::AddSeparator:
				case TCommand::AddSubmenu:
				{
					const auto Selected = Session_->GetSelection();
					const auto Bar = Selected.size() == 1 ? ContainingToolbar(Selected.front()) : std::string("");
					if (!Bar.empty() && Command != TCommand::AddSubmenu)
					{
						const std::int64_t Kind = Command == TCommand::AddSeparator ? 1
							: Command == TCommand::AddCheck                         ? 2
							: Command == TCommand::AddCheckGroup                    ? 3
							: Command == TCommand::AddDropDown                      ? 4
																					: 0;
						auto Edit = Session_->BeginEdit("Add Toolbar Button");
						const auto Id = Edit.Insert("TToolBarButton", Bar, {},
							Kind == 1       ? "Separator"
								: Kind == 2 ? "Check"
								: Kind == 3 ? "CheckGroup"
								: Kind == 4 ? "DropDown"
											: "ToolBarButton",
							true, std::array{ TFormProperty("Style", Kind) });
						Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
						Session_->Commit(std::move(Edit));
						break;
					}
					const auto SelectedClass =
						Selected.size() == 1 ? Node(Session_->GetSnapshot().GetDocument(), Selected.front()).Class : std::string{};
					if (Command == TCommand::AddItem && ManagerWithItems(SelectedClass))
					{
						const bool Tips = SelectedClass == "TScreenTipsManager";
						auto Edit = Session_->BeginEdit(Tips ? "Add Screen Tip" : "Add Gesture Assignment");
						const auto Id = Edit.Insert(
							Tips ? "TScreenTipItem" : "TGestureBinding", Selected.front(), {}, Tips ? "ScreenTip" : "GestureAssignment", true);
						Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
						Session_->Commit(std::move(Edit));
						break;
					}
					if (const auto OwnerId = ActionClientOwner(); Command == TCommand::AddItem && !OwnerId.empty())
					{
						const bool AddBar = Node(Session_->GetSnapshot().GetDocument(), OwnerId).Class == "TActionManager";
						auto Edit = Session_->BeginEdit(AddBar ? "Add Action Bar" : "Add Action Client");
						const auto Id =
							Edit.Insert(AddBar ? "TActionBarItem" : "TActionClientItem", OwnerId, {}, AddBar ? "ActionBar" : "Client", true);
						Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
						Session_->Commit(std::move(Edit));
						break;
					}
					const auto OwnerId = MenuOwner();
					if (OwnerId.empty())
						throw std::invalid_argument("Select a Main Menu, Context Menu, Submenu or one of their leaf items.");
					const auto ItemKind = Command == TCommand::AddSeparator ? TMenuItemKind::Separator
						: Command == TCommand::AddSubmenu                   ? TMenuItemKind::Submenu
																			: TMenuItemKind::Command;
					const auto Kind = static_cast<std::int64_t>(ItemKind);
					const auto NameSeed = ItemKind == TMenuItemKind::Separator ? "Separator"
						: ItemKind == TMenuItemKind::Submenu                   ? "Submenu"
																			   : "MenuItem";
					auto Edit = Session_->BeginEdit(Kind == 1 ? "Add Separator" : Kind == 2 ? "Add Submenu" : "Add Menu Item");
					const std::array Patch{ TFormProperty("Kind", Kind) };
					const auto Id = Edit.Insert("TMenuItem", OwnerId, {}, NameSeed, true, Patch);
					Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::MoveUp:
				case TCommand::MoveDown:
				{
					const int Direction = Command == TCommand::MoveUp ? -1 : 1;
					if (!CanMoveOwnedItem(Direction))
						break;
					const auto OwnerId = OrderedItemOwner();
					const std::string Id(Session_->GetSelection().front());
					const auto& Document = Session_->GetSnapshot().GetDocument();
					const auto& Items = EditorSiblingOrder(Document, OwnerId, Id);
					const auto Position = static_cast<std::size_t>(std::find(Items.begin(), Items.end(), Id) - Items.begin());
					auto Edit = Session_->BeginEdit(Direction < 0 ? "Move Up" : "Move Down");
					const auto Next = Direction < 0 ? Position - 1 : Position + 1;
					if (Node(Document, Id).Class == "TRibbonGroup")
					{
						std::vector<std::string_view> Order(Items.begin(), Items.end());
						std::swap(Order[Position], Order[Next]);
						Edit.Reorder(OwnerId, Order);
					}
					else
					{
						Edit.MoveOwner(Id, OwnerId, Next);
					}
					Edit.SetResultSelection(std::array<std::string_view, 1>{ Id });
					Session_->Commit(std::move(Edit));
					break;
				}
				case TCommand::Properties:
					FocusProperties();
					break;
				case TCommand::Copy:
				case TCommand::Cut:
				case TCommand::Paste:
				{
					try
					{
						if (Command == TCommand::Paste)
							PasteClipboard();
						else
							CopyOrCut(Command == TCommand::Cut);
					}
					catch (const std::system_error&)
					{
						if (Self_)
							Expected(std::current_exception());
					}
					break;
				}
				case TCommand::Pointer:
					break;
				case TCommand::Retry:
				{
					const auto& Armed = RetryArmed;
					if (LayoutFailed_)
					{
						LayoutFailed_ = false;
						CoordinateLayout();
					}
					if (!LayoutFailed_)
					{
						Refresh();
						CompletePreviewRecovery();
						if (!Armed.empty())
						{
							Toolbox_->SetSelectedKey(Armed);
							SetArmed(Armed);
						}
						else if (Canvas_->IsViewActive())
							Status(L"Preview restored from the document.");
					}
					break;
				}
				default:
					break;
			}
			CheckLive();
		}
		catch (const TFormError&)
		{
			Expected(std::current_exception());
		}
		catch (const Detail::TFileOperationError&)
		{
			Expected(std::current_exception());
		}
		catch (const std::filesystem::filesystem_error&)
		{
			Expected(std::current_exception());
		}
		catch (const std::invalid_argument&)
		{
			Expected(std::current_exception());
		}
		catch (const std::out_of_range&)
		{
			Expected(std::current_exception());
		}
		catch (const TObsolete&)
		{
		}
	}
}
