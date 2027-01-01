#pragma once
#include <dcl/windows_property_grid.hpp>

namespace Dcl::Detail
{
	RECT GridDropButton(HWND, RECT);
	void DrawGridDropButton(HWND, HDC, RECT, bool Pressed);

	// A borderless EDIT with a nonclient drop button. Both grid editors use the same popup and input rules.
	class TGridPickEdit : public TTextEdit
	{
	public:
		explicit TGridPickEdit(TConstructionKey Key);
		~TGridPickEdit() noexcept override;
		void Attach(TWinControl& Grid);
		void Install();
		void SetItems(std::span<const std::wstring_view>, std::optional<std::size_t>);
		DCL_API void SetSelectedIndex(std::optional<std::size_t>);
		DCL_API std::optional<std::size_t> GetCurrentIndex() const;
		DCL_API const TStringList& GetItems() const;
		DCL_API void SetDroppedDown(bool);
		DCL_API bool GetDroppedDown() const;
		DCL_API TListBox* GetPopupList() const;
		std::function<void()> Changed, Picked;
		std::vector<TPropertyChoicePreview> Previews;
		TComponentRef<TWinControl> PopupAccessibilityRoot;

	protected:
		DCL_API UINT GetDialogCode() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		TStringList Items_;
		std::optional<std::size_t> Index_;
		TComponentPtr<TForm> Popup_;
		TComponentRef<TListBox> List_;
		std::wstring Prefix_;
		DWORD LastKey_{};
		HWND Installed_{};
		bool ApplyPick(std::optional<std::size_t> Index);
		void Step(int Direction, bool Wrap);
		void Type(wchar_t);
		static LRESULT CALLBACK Procedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	};
}
