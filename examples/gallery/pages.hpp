#pragma once
#include <dcl/forms.hpp>
#include <functional>

namespace Dcl
{
	class TDataGrid;
	struct TGridCoord;
}

namespace Gallery
{
	using namespace Dcl;
	using TLog = std::function<void(TComponent&, std::wstring_view, std::wstring_view)>;

	struct TPageEntry
	{
		std::wstring Category, Title, Description;
		std::string Name;
		std::vector<std::wstring> Terms, Tags;
		std::function<TLoadedForm(TUiContext&)> Load;
		std::string FormSource, HandlerSource;
		bool Matches(std::wstring_view query) const;
	};

	std::vector<TPageEntry> PageCatalog();
	// Loads the data module of the Data modules page. It has to exist before the page loads, and as long as the page.
	TLoadedForm LoadSharedImages(TUiContext& ui);

	class TExamplePage : public TFrame
	{
	public:
		using TFrame::TFrame;
		void Connect(const TPageEntry&, TLog, std::function<void(std::wstring)> search, std::function<void(std::string_view)> openSample);
		// Puts the page on its host page. The example area keeps the size it has in the stored frame as its minimum and
		// scrolls inside a scroll box when the window is smaller. The options stay docked at the right and scroll vertically.
		void Place(TWinControl& host);
		void Verify();
		void ToggleOption();

		// A page without options has no Options panel, and its example area takes the full width.
		virtual bool HasOptions() const
		{
			return true;
		}

		virtual void PrepareCapture()
		{
		}

		void SetPageActive(bool value)
		{
			if (active == value)
				return;
			active = value;
			if (value)
				EnterPage();
			else
				LeavePage();
		}

	protected:
		template<class T>
		T& Control(std::string_view path)
		{
			return *GetFormComponent<T>(*this, path).Get();
		}

		template<class T>
		T& Demo(std::string_view name)
		{
			return Control<T>("Views.Example.Demo." + std::string(name));
		}

		bool active = false;

		virtual void EnterPage()
		{
		}

		virtual void LeavePage()
		{
		}

		TForm& HostForm();
		static TPixelPoint Below(TWinControl& control);
		// Sends one wheel message to the control, at the center of its window, as the wheel under the pointer does.
		// Positive notches turn the wheel toward the user, which scrolls down. A fraction of a notch is what a precision
		// touchpad or a free-spinning wheel sends.
		static void TurnWheel(HWND window, double notches);
		// Paints the window's client area into a bitmap and reads the color of one pixel.
		static COLORREF PaintedColor(HWND window, POINT point);
		// Checks the page's "Smooth scrolling" option at the top of a grid. The check starts on the given cell, and the key
		// moves from it to a cell in the first row.
		void VerifySmoothScroll(TDataGrid& grid, TGridCoord start, UINT key);
		bool OptionChecked();
		void Log(TComponent& sender, std::wstring_view event, std::wstring_view details);
		// Opens the sample application with the given name, or brings its open window to the front.
		void OpenSample(std::string_view name);

		virtual bool OptionApplied()
		{
			return false;
		}

		// The details of the most recent Log call and the number of calls, read by the page checks.
		std::wstring LoggedDetails;
		std::size_t LoggedCount = 0;

		virtual void ConfigureExample()
		{
		}

		virtual void VerifyExample()
		{
		}

	private:
		TLog Logger;
		std::function<void(std::string_view)> SampleOpener;
	};
} // namespace Gallery
