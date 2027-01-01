#pragma once
#include "pages.hpp"

namespace Gallery
{
	struct TStudioSettings
	{
		std::wstring DisplayName = L"Studio operator";
		bool ShowTotals = true;
		bool CapacityAlert = true;
	};

	struct TStudioSession
	{
		TStudioSettings Settings;
		std::filesystem::path LayoutFile;
		std::string SavedLayout;
	};

	class TShowcaseWindow : public TForm
	{
	public:
		using TForm::TForm;
		virtual void Configure(TStudioSession&) = 0;

		virtual void Opened()
		{
		}

		virtual void VerifyExample() = 0;

		virtual bool Modal() const
		{
			return false;
		}
	};

	// A sample application of the App samples page. A search for its title or tags finds that page.
	struct TShowcase
	{
		std::string Name;
		std::wstring Title;
		std::vector<std::wstring> Tags;
		std::function<TLoadedForm(TUiContext&)> Load;
	};

	std::vector<TShowcase> ShowcaseCatalog();
} // namespace Gallery
