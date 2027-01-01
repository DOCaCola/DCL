#pragma once
#include "Gallery.hpp"
#include "showcases.hpp"
#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_list_view.hpp>
#include <map>
#include <optional>

namespace Gallery
{
	class TGallery final : public TForm
	{
	public:
		using TForm::TForm;
		DclForm_Gallery::Fields FormFields;
		void Initialize(const std::filesystem::path& studioLayout, std::size_t first);
		void ExerciseShowcases(const std::filesystem::path& capture = {});
		void CaptureAbout(const std::filesystem::path& capture);
		void RestoreLayout(std::string_view saved);
		void ShowPage(std::size_t index);
		void Verify(std::optional<std::size_t> only);
		void DemonstrateOption();

		void PrepareCapture()
		{
			static_cast<TExamplePage&>(Loaded[Current].GetFrameRoot()).PrepareCapture();
		}

		std::span<const TPageEntry> Pages() const
		{
			return Catalog;
		}

	private:
		void OpenShowcase(std::size_t index, const std::function<void(TShowcaseWindow&)>& exercise = {});
		void VerifySamples(bool navigation);
		void ShowAbout();
		TStudioSession Studio;
		std::vector<TShowcase> Showcases;
		std::vector<TLoadedForm> Windows;
		TLoadedForm AboutBox;
		void BuildCommands();
		void RebuildTree();
		void Search(std::wstring text);
		void Log(TComponent& sender, std::wstring_view event, std::wstring_view details);
		void ClearLog();
		void PauseLog();
		void UpdateCommands();
		std::vector<TPageEntry> Catalog;
		std::vector<TLoadedForm> Loaded;
		std::size_t Current = 0;
		std::vector<TComponentRef<TTreeNode>> Nodes;
		std::map<std::string, TAction*, std::less<>> Commands;
		TToolBarButton* ColorModeButton = nullptr;
		std::vector<TListViewItem> Rows;
		unsigned long long Sequence = 0;
		bool Paused = false, Selecting = false;
		std::string DefaultLayout;
	};

	void Pump(TApplication&);
	int OnPrivateDesktop(const std::function<int()>& work);
	void Capture(HWND window, const std::filesystem::path& path);
} // namespace Gallery
