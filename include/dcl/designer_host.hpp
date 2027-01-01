#pragma once
#include <dcl/forms.hpp>
#include <dcl/component_presentation.hpp>
#include <filesystem>

namespace DclDesigner
{
	struct TDesignerGridSettings
	{
		bool SnapToGrid = true, ShowGrid = false;
		int Spacing = 8;
		bool operator==(const TDesignerGridSettings&) const = default;
	};

	class TDesignerGridSettingsStore
	{
	public:
		virtual ~TDesignerGridSettingsStore() = default;
		virtual TDesignerGridSettings Load() const = 0;
		virtual void Save(const TDesignerGridSettings&) = 0;
	};

	std::shared_ptr<TDesignerGridSettingsStore> CreateDesignerGridSettingsStore(const std::filesystem::path& Path = {});

	// The designer's window layout as dock layout JSON; Load returns an empty
	// string when no layout has been saved.
	class TDesignerLayoutStore
	{
	public:
		virtual ~TDesignerLayoutStore() = default;
		virtual std::string Load() const = 0;
		virtual void Save(std::string_view Layout) = 0;
	};

	std::shared_ptr<TDesignerLayoutStore> CreateDesignerLayoutStore(const std::filesystem::path& Path = {});

	struct TDesignerHostOptions
	{
		std::shared_ptr<const Dcl::TFormComponentSet> Components;
		std::span<const TComponentPresentation> AdditionalPresentation;
		HINSTANCE ResourceModule = nullptr;
		std::filesystem::path InitialDocument;
		std::filesystem::path PackageConfigurationPath;
		std::shared_ptr<TDesignerGridSettingsStore> GridSettings;
		std::shared_ptr<TDesignerLayoutStore> LayoutSettings;
	};

	Dcl::TComponentPtr<Dcl::TForm> StartDesignerHost(const Dcl::TConstructionContext&, Dcl::TApplication&, const TDesignerHostOptions& Options = {},
		int ShowCommand = SW_SHOWNORMAL, bool ShowNative = true, HANDLE Ready = nullptr);
}
