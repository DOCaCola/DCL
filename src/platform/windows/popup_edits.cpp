#include "cold_code.hpp"
#include <dcl/windows_popup_edits.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include <dcl/windows_accessibility.hpp>
#include <dcl/compiled_form_values.hpp>
#include "native_theme_access.hpp"
#include "color_mode.hpp"
#include "control_access.hpp"
#include "checked_item_rows.hpp"
#include "property_presentations.hpp"
#include <vssym32.h>
#include <commctrl.h>
#include <utility>
#include <numeric>
#include <unordered_map>

namespace Dcl
{
#include "command_root.hpp"
#include "prepared_stored_field.inc"

	namespace
	{
		class TDropForm final : public TForm
		{
		public:
			using TForm::TForm;

		protected:
			void ConfigureFrame(DWORD& Style, DWORD& ExStyle) const override
			{
				Style = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
				ExStyle = WS_EX_TOOLWINDOW;
			}
		};

		constexpr TChildGeometry FaceGeometry{ { 0, 0 }, 160, 24 };

		void CheckText(std::wstring_view Value)
		{
			if (Value.find(L'\0') != Value.npos)
				throw std::invalid_argument("Embedded null in popup text.");
		}

		void CheckWidth(std::int64_t N)
		{
			if (N < 0 || N > 32767)
				throw std::invalid_argument("Invalid drop-down width.");
		}

		void CheckField(std::int64_t N)
		{
			if (N < 0 || N > INT_MAX)
				throw std::invalid_argument("Invalid lookup field index.");
		}
	}

	struct TCustomPopupEdit::TPopup : std::enable_shared_from_this<TPopup>
	{
		TComponentRef<TCustomPopupEdit> Face;
		TComponentPtr<TDropForm> Form;
		TWinControl* Content = nullptr;

		explicit TPopup(TCustomPopupEdit& Owner)
			: Face(Owner)
			, Form(MakeComponent<TDropForm>(TConstructionContext(Owner.GetContext())))
		{
		}

		void Finish(bool Accept, bool Restore)
		{
			auto Keep = shared_from_this();
			if (!Face || Face.Get()->Popup_.get() != this)
				return;
			auto& C = *Face.Get();
			C.Popup_.reset();
			Form->SetVisible(false);
			if (!Face)
				return;
			if (Restore && C.GetHandle())
				SetFocus(C.GetHandle());
			if (!Face)
				return;
			Accept = Accept && !C.GetReadOnly();
			const bool Changed = Accept && Content && C.AcceptContent(*Content);
			C.RefreshFace();
			if (Face && C.IsApplicationReady())
			{
				if (Changed)
					C.Change_.Invoke();
				if (Face)
					C.Close_.Invoke(Accept);
			}
		}

		void Open()
		{
			auto& C = *Face.Get();
			RECT R{};
			GetWindowRect(C.GetHandle(), &R);
			const auto Dpi = GetDpiForWindow(C.GetHandle());
			MONITORINFO M{ sizeof(M) };
			GetMonitorInfoW(MonitorFromRect(&R, MONITOR_DEFAULTTONEAREST), &M);
			const int Width = std::max(static_cast<int>(C.Width_), MulDiv(R.right - R.left, 96, Dpi));
			const int Height = C.Multiline() ? 160 : 200;
			Form->SetVisible(false);
			Form->SetWindowOwner(TComponentRef<TForm>(*Detail::ParentForm(C)));
			Form->SetGeometry(
				TFormGeometry{ { R.left, R.bottom }, { std::min(Width, MulDiv(M.rcWork.right - M.rcWork.left - 2, 96, Dpi)), Height } });
			Form->SetKeyPreview(true);
			Content = &C.CreateContent(*Form);
			Content->SetParent(Form.get());
			Content->SetAlign(TAlign::Client);
			Content->SetFont(C.GetFont());
			Form->GetOnKeyDown().BindRuntime(*Form,
				[this](TComponent&, TKeyEventArgs& A)
				{
					if (!Face)
						return;
					const bool Cancel = A.Key == VK_ESCAPE;
					const bool Accept = A.Key == VK_F4 || (A.Key == VK_UP && HasShiftState(A.Shift, TShiftState::Alt)) ||
						(A.Key == VK_RETURN && (!Face.Get()->Multiline() || HasShiftState(A.Shift, TShiftState::Control)));
					if (Cancel || Accept)
					{
						A.Key = 0;
						Finish(Accept, true);
					}
				});
			Form->GetOnDeactivate().BindRuntime(*Form,
				[Weak = weak_from_this()](TComponent&)
				{
					if (auto Open = Weak.lock())
						Open->Finish(true, false);
				});
			Form->Realize();
			RECT B{};
			GetWindowRect(Form->GetHandle(), &B);
			const int W = B.right - B.left, H = B.bottom - B.top;
			const int X = std::clamp(R.left, M.rcWork.left, std::max(M.rcWork.left, M.rcWork.right - W));
			const int Y = R.bottom + H <= M.rcWork.bottom ? R.bottom : std::max(M.rcWork.top, R.top - H);
			SetWindowPos(Form->GetHandle(), nullptr, X, Y, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
			Form->Show();
			if (Face && C.Popup_.get() == this)
				C.ActivateContent(*Content);
		}
	};

	TCustomPopupEdit::TCustomPopupEdit(TConstructionKey Key)
		: TCustomControl(Key, TCustomPaintStyle::Opaque)
		, Change_(*this)
		, Open_(*this)
		, Close_(*this)
	{
		SetGeometry(FaceGeometry);
	}

	TCustomPopupEdit::~TCustomPopupEdit() noexcept = default;

	TEvent<>& TCustomPopupEdit::GetOnChange() noexcept
	{
		return Change_;
	}

	TEvent<>& TCustomPopupEdit::GetOnDropDown() noexcept
	{
		return Open_;
	}

	TEvent<bool>& TCustomPopupEdit::GetOnCloseUp() noexcept
	{
		return Close_;
	}

	std::int64_t TCustomPopupEdit::GetDropDownWidth() const
	{
		GetContext().CheckThread();
		return Width_;
	}

	void TCustomPopupEdit::SetDropDownWidth(std::int64_t N)
	{
		CheckMutable();
		CheckWidth(N);
		Width_ = N;
	}

	bool TCustomPopupEdit::GetReadOnly() const
	{
		GetContext().CheckThread();
		return ReadOnly_;
	}

	void TCustomPopupEdit::ReadOnlyChanged(TComponent& Owner)
	{
		auto& Field = static_cast<TCustomPopupEdit&>(Owner);
		if (Field.GetPopupControl())
			Field.CloseUp(false);
		else
			Field.RefreshFace();
	}

	void TCustomPopupEdit::SetReadOnly(bool Value)
	{
		CheckMutable();
		if (ReadOnly_ == Value)
			return;
		ReadOnly_ = Value;
		ReadOnlyChanged(*this);
	}

	bool TCustomPopupEdit::GetDroppedDown() const
	{
		GetContext().CheckThread();
		return !!Popup_;
	}

	TWinControl* TCustomPopupEdit::GetPopupControl() const
	{
		return GetDroppedDown() ? Popup_->Content : nullptr;
	}

	void TCustomPopupEdit::RefreshFace()
	{
		Invalidate();
		if (IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{} });
	}

	void TCustomPopupEdit::Changed()
	{
		const TComponentRef<TCustomPopupEdit> Self(*this);
		RefreshFace();
		if (Self && IsApplicationReady())
			Change_.Invoke();
	}

	void TCustomPopupEdit::DropDown()
	{
		CheckMutable();
		if (Popup_ || !GetHandle() || !GetEnabled() || !IsApplicationReady() || GetMode() == TCreationMode::Design)
			return;
		TDispatchScope Scope(GetContext());
		const TComponentRef<TCustomPopupEdit> Self(*this);
		auto P = std::make_shared<TPopup>(*this);
		Popup_ = P;
		try
		{
			// Establish the field in its form's focus path before the owned popup takes focus.
			if (GetFocus() != GetHandle())
				SetFocus(GetHandle());
			if (!Self || Popup_ != P)
				return;
			Open_.Invoke();
			if (Self && Popup_ == P)
				P->Open();
		}
		catch (...)
		{
			if (Self && Popup_ == P)
				Popup_.reset();
			throw;
		}
		if (Self && Popup_ == P)
			RefreshFace();
	}

	void TCustomPopupEdit::CloseUp(bool Accept)
	{
		CheckMutable();
		TDispatchScope Scope(GetContext());
		if (Popup_)
			Popup_->Finish(Accept, true);
	}

	void TCustomPopupEdit::ActivateContent(TWinControl& Content)
	{
		SetFocus(Content.GetHandle());
	}

	void TCustomPopupEdit::ReleaseInteraction()
	{
		Popup_.reset();
	}

	bool TCustomPopupEdit::Step(int)
	{
		return false;
	}

	bool TCustomPopupEdit::Multiline() const
	{
		return false;
	}

	UINT TCustomPopupEdit::GetDialogCode() const
	{
		return DLGC_WANTARROWS | (Multiline() ? DLGC_WANTCHARS : 0);
	}

	bool TCustomPopupEdit::NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		// A click back on the face must reach PointerDown before deactivation dismisses the popup.
		if (Message == WM_MOUSEACTIVATE && Popup_ && HIWORD(L) == WM_LBUTTONDOWN)
		{
			Result = MA_NOACTIVATE;
			return true;
		}
		if (Message == WM_SETFOCUS || Message == WM_KILLFOCUS || Message == WM_UPDATEUISTATE)
			Invalidate();
		return TCustomControl::NativeMessage(Message, W, L, Result);
	}

	bool TCustomPopupEdit::Input(const TCustomInput& V)
	{
		using K = TCustomInputKind;
		if (V.Kind == K::PointerDown && V.Button == TPointerButton::Left)
		{
			if (Popup_)
				CloseUp(true);
			else
				DropDown();
			return true;
		}
		if (V.Kind == K::KeyDown)
		{
			if (V.Key == VK_F4 || ((V.Key == VK_DOWN || V.Key == VK_UP) && V.Alt) || (V.Key == VK_SPACE && !Multiline()))
			{
				DropDown();
				return true;
			}
			if (V.Key == VK_UP || V.Key == VK_DOWN)
				return !ReadOnly_ && Step(V.Key == VK_UP ? -1 : 1);
		}
		return TCustomControl::Input(V);
	}

	void TCustomPopupEdit::Paint(HDC Dc, const RECT& Damage)
	{
		const auto H = GetHandle();
		const auto Dpi = GetDpiForWindow(H);
		const bool Dark = Detail::DarkModeEnabled(), Active = GetEnabled(), Focus = GetFocus() == H || Popup_;
		const bool Hosted = Detail::TControlAccess::IsCellEditor(*this);
		RECT R{};
		GetClientRect(H, &R);
		const auto Theme = Detail::TNativeThemeAccess::Pool(*this).Prepare(
			TDpi(Dpi), Dark ? L"DarkMode_CFD::ComboBox" : L"ComboBox", Detail::TNativeThemeLookup::OptionalExact);
		if (!Hosted)
		{
			if (Theme)
				DrawThemeBackground(Theme->GetHandle(), Dc, CP_BORDER, !Active ? CBB_DISABLED : Focus ? CBB_FOCUSED : CBB_NORMAL, &R, &Damage);
			else
				FrameRect(Dc, &R, GetSysColorBrush(COLOR_WINDOWFRAME));
			const int Frame = MulDiv(1, Dpi, 96);
			InflateRect(&R, -Frame, -Frame);
		}
		SetDCBrushColor(Dc, Dark ? Detail::DarkViewBackground : GetSysColor(COLOR_WINDOW));
		FillRect(Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		RECT Arrow = R;
		Arrow.left = std::max(R.left, R.right - GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi));
		if (Theme)
			DrawThemeBackground(Theme->GetHandle(), Dc, CP_DROPDOWNBUTTONRIGHT,
				!Active      ? CBXSR_DISABLED
					: Popup_ ? CBXSR_PRESSED
					: Focus  ? CBXSR_HOT
							 : CBXSR_NORMAL,
				&Arrow, &Damage);
		else
			DrawFrameControl(Dc, &Arrow, DFC_SCROLL, DFCS_SCROLLDOWN | (!Active ? DFCS_INACTIVE : 0));
		R.right = Arrow.left;
		if (Focus && !Hosted && !(SendMessageW(H, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
			DrawFocusRect(Dc, &R);
		InflateRect(&R, -MulDiv(4, Dpi, 96), 0);
		auto Text = GetText();
		std::replace_if(
			Text.begin(), Text.end(),
			[](wchar_t C)
			{
				return C == L'\r' || C == L'\n';
			},
			L' ');
		SetBkMode(Dc, TRANSPARENT);
		::SetTextColor(Dc, !Active ? GetSysColor(COLOR_GRAYTEXT) : Dark ? Detail::DarkViewText : GetSysColor(COLOR_WINDOWTEXT));
		DrawTextW(Dc, Text.c_str(), -1, &R, DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER);
	}

	namespace
	{
		class TPopupPeer : public TWinControlAccessiblePeer
		{
			TCustomPopupEdit& Owner;

		public:
			explicit TPopupPeer(TCustomPopupEdit& C, TAccessibleRole Role = TAccessibleRole::ComboBox)
				: TWinControlAccessiblePeer(C, Role, true, false)
				, Owner(C)
			{
			}

			TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
			{
				auto P = TWinControlAccessiblePeer::GetPatterns(Id);
				P.Add(TAccessiblePattern::Value);
				P.Add(TAccessiblePattern::ExpandCollapse);
				return P;
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
			{
				auto S = TWinControlAccessiblePeer::ReadState(Id);
				S.Value = Owner.GetText();
				S.ReadOnly = true;
				S.Expand = Owner.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
				return S;
			}

			void Execute(const TAccessibleRequest& R) override
			{
				if (R.Operation == TAccessibleOperation::Expand)
					Owner.DropDown();
				else if (R.Operation == TAccessibleOperation::Collapse)
					Owner.CloseUp(true);
				else
					TWinControlAccessiblePeer::Execute(R);
			}
		};

		class TMemoPeer final : public TPopupPeer
		{
			TPopupMemoEdit& Memo;

		public:
			explicit TMemoPeer(TPopupMemoEdit& C)
				: TPopupPeer(C, TAccessibleRole::Edit)
				, Memo(C)
			{
			}

			TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
			{
				auto S = TPopupPeer::ReadState(Id);
				S.ReadOnly = Memo.GetReadOnly();
				if (auto* Edit = Memo.GetPopupControl())
					S.Value = static_cast<TTextEdit*>(Edit)->GetEditText();
				return S;
			}

			void Execute(const TAccessibleRequest& R) override
			{
				if (R.Operation != TAccessibleOperation::SetValue)
					return TPopupPeer::Execute(R);
				if (Memo.GetReadOnly())
					throw std::logic_error("The popup memo is read-only.");
				const auto& V = std::get<std::wstring>(R.Argument);
				if (auto* Edit = Memo.GetPopupControl())
					static_cast<TTextEdit*>(Edit)->SetText(V);
				else if (Memo.GetText() != V)
				{
					Memo.SetText(V);
					Memo.GetOnChange().Invoke();
				}
			}
		};
	}

	std::unique_ptr<TAccessiblePeer> TCustomPopupEdit::CreateAccessibilityPeer()
	{
		return std::make_unique<TPopupPeer>(*this);
	}

	std::unique_ptr<TAccessiblePeer> TPopupMemoEdit::CreateAccessibilityPeer()
	{
		return std::make_unique<TMemoPeer>(*this);
	}

	TCheckComboBox::TCheckComboBox(TConstructionKey Key)
		: TCustomPopupEdit(Key)
	{
	}

	TStringList TCheckComboBox::GetItems() const
	{
		GetContext().CheckThread();
		return Data_.Items;
	}

	TIndexSet TCheckComboBox::GetCheckedIndices() const
	{
		GetContext().CheckThread();
		return Data_.Checked;
	}

	TIndexSet TCheckComboBox::GetDisabledIndices() const
	{
		GetContext().CheckThread();
		return Data_.Disabled;
	}

	namespace
	{
		void ValidateChecks(const TStringList& Items, const TIndexSet& Checks, const TIndexSet& Disabled)
		{
			Detail::TCheckedItemSets{ Checks, {}, Disabled }.Validate(Items.GetCount());
			for (const auto& S : Items.GetValues())
				CheckText(S);
		}
	}

	namespace
	{
		TIndexSet PopupDisabledItems(const TCheckComboBox& Box)
		{
			if (!Box.GetReadOnly())
				return Box.GetDisabledIndices();
			std::vector<std::size_t> All(Box.GetItems().GetCount());
			std::iota(All.begin(), All.end(), std::size_t{ 0 });
			return TIndexSet(All);
		}
	}

	void TCheckComboBox::SetChecks(const TStringList& Items, const TIndexSet& Checks, const TIndexSet& Disabled)
	{
		CheckMutable();
		ValidateChecks(Items, Checks, Disabled);
		Data_ = { Items, Checks, Disabled };
		if (auto* Body = GetPopupControl())
		{
			const std::vector<std::wstring_view> Rows(Items.GetValues().begin(), Items.GetValues().end());
			static_cast<TCheckListBox*>(Body)->SetItems(Rows, {}, Checks, {}, PopupDisabledItems(*this));
		}
		RefreshFace();
	}

	void TCheckComboBox::SetItems(const TStringList& V)
	{
		SetChecks(V, {}, {});
	}

	void TCheckComboBox::SetCheckedIndices(const TIndexSet& V)
	{
		SetChecks(Data_.Items, V, Data_.Disabled);
	}

	void TCheckComboBox::SetDisabledIndices(const TIndexSet& V)
	{
		SetChecks(Data_.Items, Data_.Checked, V);
	}

	std::wstring TCheckComboBox::GetText() const
	{
		GetContext().CheckThread();
		return Detail::CheckedSummary(Data_.Items, Data_.Checked);
	}

	void TCheckComboBox::SetText(std::wstring_view Text)
	{
		CheckMutable();
		std::vector<std::size_t> Indices;
		std::unordered_map<std::wstring_view, std::size_t> Labels;
		for (std::size_t I = 0; I < Data_.Items.GetCount(); ++I)
			if (!Labels.emplace(Data_.Items.GetItem(I), I).second)
				throw std::invalid_argument("Text assignment requires unique check combo labels.");
		while (!Text.empty())
		{
			std::wstring S;
			if (Text.front() == L'"')
			{
				Text.remove_prefix(1);
				for (;;)
				{
					const auto I = Text.find(L'"');
					if (I == Text.npos)
						throw std::invalid_argument("Unclosed choice label.");
					S += Text.substr(0, I);
					Text.remove_prefix(I + 1);
					if (!Text.starts_with(L'"'))
						break;
					S += L'"';
					Text.remove_prefix(1);
				}
			}
			else
			{
				const auto I = Text.find(L',');
				S = Text.substr(0, I);
				Text.remove_prefix(S.size());
			}
			auto At = Labels.find(S);
			if (At == Labels.end())
				throw std::invalid_argument("Unknown choice label.");
			Indices.push_back(At->second);
			if (Text.empty())
				break;
			if (Text.front() != L',')
				throw std::invalid_argument("Expected a comma between choices.");
			Text.remove_prefix(1);
			if (Text.starts_with(L' '))
				Text.remove_prefix(1);
			if (Text.empty())
				throw std::invalid_argument("Missing choice label.");
		}
		SetCheckedIndices(TIndexSet(Indices));
	}

	TWinControl& TCheckComboBox::CreateContent(TForm& Form)
	{
		auto& L = Form.Create<TCheckListBox>();
		const auto Values = Data_.Items.GetValues();
		const std::vector<std::wstring_view> Rows(Values.begin(), Values.end());
		L.SetItems(Rows, {}, Data_.Checked, {}, PopupDisabledItems(*this));
		for (std::size_t I = 0; I < Rows.size(); ++I)
			if (!Data_.Disabled.Contains(I))
			{
				L.SetSelectedIndex(I);
				break;
			}
		return L;
	}

	bool TCheckComboBox::AcceptContent(TWinControl& C)
	{
		const auto Checked = static_cast<TCheckListBox&>(C).GetCheckedIndices();
		return std::exchange(Data_.Checked, Checked) != Checked;
	}

	int TLookupSource::FindKey(std::wstring_view Key) const
	{
		const int N = GetRowCount();
		for (int I = 0; I < N; ++I)
			if (GetKey(I) == Key)
				return I;
		return -1;
	}

	TLookupComboBox::TLookupComboBox(TConstructionKey Key)
		: TCustomPopupEdit(Key)
	{
	}

	void TLookupComboBox::SetSource(std::shared_ptr<const TLookupSource> V)
	{
		CheckMutable();
		if (V && (V->GetRowCount() < 0 || !V->GetColumns().GetCount()))
			throw std::invalid_argument("Lookup requires columns and a valid row count.");
		if (GetPopupControl())
		{
			const TComponentRef<TLookupComboBox> Self(*this);
			CloseUp(false);
			if (!Self)
				return;
		}
		Source_ = std::move(V);
		Row_ = -1;
		RefreshFace();
	}

	std::shared_ptr<const TLookupSource> TLookupComboBox::GetSource() const
	{
		GetContext().CheckThread();
		return Source_;
	}

	std::wstring TLookupComboBox::GetKeyValue() const
	{
		GetContext().CheckThread();
		return Key_;
	}

	void TLookupComboBox::SetKeyValue(const std::wstring& V)
	{
		CheckMutable();
		CheckText(V);
		Key_ = V;
		RefreshFace();
	}

	std::int64_t TLookupComboBox::GetListFieldIndex() const
	{
		GetContext().CheckThread();
		return Field_;
	}

	void TLookupComboBox::SetListFieldIndex(std::int64_t V)
	{
		CheckMutable();
		CheckField(V);
		Field_ = V;
		RefreshFace();
	}

	int TLookupComboBox::CurrentRow() const
	{
		if (!Source_ || Key_.empty())
			return -1;
		if (Row_ < 0 || Row_ >= Source_->GetRowCount() || Source_->GetKey(Row_) != Key_)
			Row_ = Source_->FindKey(Key_);
		return Row_;
	}

	std::wstring TLookupComboBox::GetText() const
	{
		const auto S = GetSource();
		const int I = CurrentRow();
		if (I < 0)
			return {};
		return S->GetText(I, Field_ < static_cast<std::int64_t>(S->GetColumns().GetCount()) ? static_cast<int>(Field_) : 0);
	}

	bool TLookupComboBox::Choose(int I)
	{
		if (!Source_ || I < 0 || I >= Source_->GetRowCount())
			return false;
		auto Key = Source_->GetKey(I);
		CheckText(Key);
		if (Key.empty())
			throw std::invalid_argument("Lookup keys cannot be empty.");
		Row_ = I;
		if (Key == Key_)
			return false;
		Key_ = std::move(Key);
		return true;
	}

	bool TLookupComboBox::Step(int Direction)
	{
		auto S = GetSource();
		if (!S)
			return false;
		const auto I = CurrentRow();
		if (Choose(I < 0 ? 0 : I + Direction))
			Changed();
		return true;
	}

	TWinControl& TLookupComboBox::CreateContent(TForm& Form)
	{
		auto& L = Form.Create<TListView>();
		L.SetStyle(TListViewStyle::Report);
		L.SetOwnerData(true);
		L.SetMultiSelect(false);
		L.SetHideSelection(false);
		const auto S = GetSource();
		if (S)
		{
			L.SetColumns(S->GetColumns());
			L.GetOnData().BindRuntime(Form,
				[S](TComponent&, TListDataArgs& A)
				{
					if (A.Text.empty())
						return;
					const auto V = S->GetText(A.Row, A.Column);
					const auto N = std::min(A.Text.size() - 1, V.size());
					std::copy_n(V.begin(), N, A.Text.begin());
					A.Text[N] = 0;
				});
			L.SetItemCount(S->GetRowCount());
		}
		L.GetOnMouseUp().BindRuntime(Form,
			[Self = TComponentRef<TLookupComboBox>(*this), &L](TComponent&, const TMouseEventArgs& A)
			{
				if (A.Button != TMouseButton::Left || !Self)
					return;
				LVHITTESTINFO Hit{};
				Hit.pt = { A.ClientPosition.X, A.ClientPosition.Y };
				if (SendMessageW(L.GetHandle(), LVM_SUBITEMHITTEST, 0, reinterpret_cast<LPARAM>(&Hit)) >= 0)
					Self.Get()->CloseUp(true);
			});
		return L;
	}

	void TLookupComboBox::ActivateContent(TWinControl& C)
	{
		auto& L = static_cast<TListView&>(C);
		if (const auto I = CurrentRow(); I >= 0)
		{
			L.SetSelectedRows(std::array{ I });
			L.SetFocusedRow(I);
			L.EnsureVisible(I);
		}
		TCustomPopupEdit::ActivateContent(C);
	}

	bool TLookupComboBox::AcceptContent(TWinControl& C)
	{
		auto Rows = static_cast<TListView&>(C).GetSelectedRows();
		return !Rows.empty() && Choose(Rows.front());
	}

	TPopupMemoEdit::TPopupMemoEdit(TConstructionKey Key)
		: TCustomPopupEdit(Key)
	{
	}

	std::wstring TPopupMemoEdit::GetText() const
	{
		GetContext().CheckThread();
		return Text_;
	}

	void TPopupMemoEdit::SetText(const std::wstring& V)
	{
		CheckMutable();
		CheckText(V);
		Text_ = V;
		if (auto* C = GetPopupControl())
			static_cast<TTextEdit*>(C)->SetText(V);
		RefreshFace();
	}

	bool TPopupMemoEdit::Multiline() const
	{
		return true;
	}

	TWinControl& TPopupMemoEdit::CreateContent(TForm& Form)
	{
		auto& E = Form.Create<TTextEdit>();
		E.SetMultiline(true);
		E.SetReadOnly(GetReadOnly());
		E.SetText(Text_);
		E.SetBorder(false);
		return E;
	}

	bool TPopupMemoEdit::AcceptContent(TWinControl& C)
	{
		auto Draft = static_cast<TTextEdit&>(C).GetEditText();
		if (Text_ == Draft)
			return false;
		Text_ = std::move(Draft);
		return true;
	}

	bool TPopupMemoEdit::Input(const TCustomInput& V)
	{
		if (!GetReadOnly() && V.Kind == TCustomInputKind::Character && V.Key >= 32 && (!V.Control || V.Alt))
		{
			const TComponentRef<TPopupMemoEdit> Self(*this);
			DropDown();
			if (Self && GetPopupControl())
				SendMessageW(GetPopupControl()->GetHandle(), WM_CHAR, V.Key, 1);
			return true;
		}
		return TCustomPopupEdit::Input(V);
	}

	DCL_BEGIN_COLD_CODE
#include "popup_edit_metadata.inc"
	DCL_END_COLD_CODE
}
