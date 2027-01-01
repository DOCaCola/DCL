#pragma once
#include <dcl/windows_popup_edits.hpp>
#include <dcl/windows_edits.hpp>
#include <dcl/windows_pickers.hpp>

namespace Dcl::Detail
{
	// A choice keeps the row identity even when two captions have the same text.
	struct TCellChoice
	{
		int Index = -1;
		std::wstring Text;
		bool operator==(const TCellChoice&) const = default;
	};

	using TCellEditorValue = std::variant<std::wstring, double, TDecimal, TCellChoice, TCivilDate, TCivilDateTime, TColorValue>;

	class TCellEditor;

	class TCellEditors
	{
	public:
		DCL_API explicit TCellEditors(TWinControl& Host);
		DCL_API virtual ~TCellEditors();
		TCellEditors(const TCellEditors&) = delete;

		// Prepare returns the hidden control for column-specific setup. Show starts a fresh draft.
		template<class T>
		DCL_API T& Prepare();
		DCL_API void Show(TPixelBounds Cell, const TCellEditorValue& Value);
		DCL_API void Move(TPixelBounds Cell);
		DCL_API void Hide();
		void Release();
		HWND InputWindow() const;
		std::optional<std::wstring> DraftText() const;
		void Replace(const TCellEditorValue&);
		static constexpr UINT CheckFocus = WM_APP + 0x589;
		bool OwnsFocus() const;
		DCL_API TWinControl* Active() const noexcept;
		DCL_API std::optional<TCellEditorValue> Read() const;

	protected:
		virtual void EditorChanged() = 0;
		virtual void EditorKey(UINT Key, bool Shift) = 0;

	private:
		friend class TCellEditor;
		TWinControl& Host_;
		TComponentPtr<TPanel> Clip_;
		std::vector<std::unique_ptr<TCellEditor>> Editors_;
		TCellEditor* Current_ = nullptr;
		bool Editing_ = false;
	};
}
