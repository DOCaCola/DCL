#pragma once
#include <set>
#include <array>
#include <optional>
#include <dcl/list_view_data.hpp>
#include <dcl/string_list.hpp>

namespace Dcl
{
	enum class TDataGridColumnKind
	{
		Text,
		Integer,
		Float,
		Currency,
		Date,
		Time,
		DateTime
	};
	inline constexpr std::array<std::wstring_view, 7> DataGridKindNames{ L"Text", L"Integer", L"Float", L"Currency", L"Date", L"Time", L"DateTime" };

	enum class TDataGridEditor
	{
		Automatic,
		ReadOnly,
		Text,
		Mask,
		Buttoned,
		Combo,
		ComboEx,
		Color,
		Number,
		NumericUpDown,
		Date,
		Calendar,
		Time,
		CheckCombo,
		Lookup,
		PopupMemo
	};
	inline constexpr std::array<std::wstring_view, 16> DataGridEditorNames{ L"Automatic", L"ReadOnly", L"Text", L"Mask", L"Buttoned", L"Combo",
		L"ComboEx", L"Color", L"Number", L"NumericUpDown", L"Date", L"Calendar", L"Time", L"CheckCombo", L"Lookup", L"PopupMemo" };

	enum class TDataGridPresentation
	{
		Text,
		CheckBox,
		Progress,
		Rating,
		Image,
		Color,
		Button,
		Hyperlink,
		Slider
	};
	inline constexpr std::array<std::wstring_view, 9> DataGridPresentationNames{ L"Text", L"CheckBox", L"Progress", L"Rating", L"Image", L"Color",
		L"Button", L"Hyperlink", L"Slider" };

	enum class TDataGridFooter
	{
		None,
		Sum,
		Average,
		Minimum,
		Maximum,
		Count,
		Text
	};
	inline constexpr std::array<std::wstring_view, 7> DataGridFooterNames{ L"None", L"Sum", L"Average", L"Minimum", L"Maximum", L"Count", L"Text" };

	struct TDataGridColumn
	{
		std::wstring Caption;
		int Width = 100, MinWidth = 24;
		std::optional<THeaderAlignment> Alignment;
		bool Visible = true, Frozen = false;
		// A negative field uses the collection index until the first display reorder.
		int Field = -1;
		TDataGridColumnKind Kind = TDataGridColumnKind::Text;
		std::wstring Format;
		bool WordWrap = false;
		TDataGridEditor Editor = TDataGridEditor::Automatic;
		TDataGridPresentation Presentation = TDataGridPresentation::Text;
		TDataGridFooter Footer = TDataGridFooter::None;
		std::wstring FooterText;
		bool Enabled = true, Selectable = true, Empty = false, VerticalHeader = false, AllowFilter = true;
		// Optional integer source field for the image preceding the text.
		int ImageField = -1;
		std::wstring Hint;

		TDataGridEditor GetEditor() const noexcept
		{
			using E = TDataGridEditor;
			if (Editor != E::Automatic)
				return Editor;
			constexpr std::array Defaults{ E::Text, E::NumericUpDown, E::Number, E::NumericUpDown, E::Date, E::Time, E::Text };
			return Defaults[static_cast<unsigned>(Kind)];
		}

		bool IsNumeric() const noexcept
		{
			return Kind == TDataGridColumnKind::Integer || Kind == TDataGridColumnKind::Float || Kind == TDataGridColumnKind::Currency;
		}

		THeaderAlignment GetAlignment() const noexcept
		{
			return Alignment.value_or(IsNumeric() ? THeaderAlignment::Right : THeaderAlignment::Left);
		}

		bool operator==(const TDataGridColumn&) const = default;
	};

	using TDataGridColumns = Detail::TListRecords<TDataGridColumn>;

	inline void ValidateDataGridColumns(const TDataGridColumns& Columns)
	{
		bool Scrolling = false;
		for (const auto& C : Columns.GetValues())
		{
			if (C.Hint.find(L'\0') != C.Hint.npos)
				throw std::invalid_argument("Invalid data column hint.");
			if (C.Caption.find(L'\0') != C.Caption.npos || C.MinWidth < 1 || C.Width < C.MinWidth || static_cast<unsigned>(C.GetAlignment()) > 2 ||
				C.Field < -1 || C.ImageField < -1)
				throw std::invalid_argument("Invalid data column caption, width, alignment or field.");
			if (static_cast<unsigned>(C.Kind) >= DataGridKindNames.size() || C.Format.find(L'\0') != C.Format.npos)
				throw std::invalid_argument("Invalid data column kind or format.");
			using E = TDataGridEditor;
			if (static_cast<unsigned>(C.Footer) >= DataGridFooterNames.size() || C.FooterText.find(L'\0') != C.FooterText.npos)
				throw std::invalid_argument("Invalid data column footer.");
			if ((C.Footer == TDataGridFooter::Sum || C.Footer == TDataGridFooter::Average) && !C.IsNumeric())
				throw std::invalid_argument("This footer requires a numeric column.");
			using K = TDataGridColumnKind;
			using P = TDataGridPresentation;
			if (C.Presentation != P::Text)
			{
				if (C.ImageField >= 0)
					throw std::invalid_argument("Only text columns can have a leading image.");
				const bool Label = C.Presentation == P::Button || C.Presentation == P::Hyperlink;
				if (static_cast<unsigned>(C.Presentation) >= DataGridPresentationNames.size() || C.Kind != (Label ? K::Text : K::Integer))
					throw std::invalid_argument("The value kind does not match the column presentation.");
				if (C.Editor != E::Automatic && C.Editor != E::ReadOnly)
					throw std::invalid_argument("Graphical columns use direct input or ReadOnly.");
			}
			const auto Editor = C.GetEditor();
			const bool Allowed = Editor == E::ReadOnly || Editor == E::Text ||
				(C.Kind == K::Text && ((Editor >= E::Mask && Editor <= E::Color) || (Editor >= E::CheckCombo && Editor <= E::PopupMemo))) ||
				(Editor == E::NumericUpDown && (C.Kind == K::Integer || C.Kind == K::Currency)) || (Editor == E::Number && C.Kind == K::Float) ||
				((Editor == E::Date || Editor == E::Calendar) && C.Kind == K::Date) || (Editor == E::Time && C.Kind == K::Time);
			if (!Allowed)
				throw std::invalid_argument("The editor does not support this data column kind.");
			if (!C.Format.empty())
			{
				if (C.Kind == TDataGridColumnKind::Text)
					throw std::invalid_argument("Text columns have no display format.");
				if (C.IsNumeric() &&
					(C.Format.find_first_of(L"NFC") != 0 || C.Format.size() > 2 ||
						(C.Format.size() == 2 && (C.Format[1] < L'0' || C.Format[1] > L'9'))))
					throw std::invalid_argument("Use N, F or C and an optional digit for decimal places.");
				if (C.Kind == TDataGridColumnKind::DateTime && C.Format.find(L'|') == C.Format.npos)
					throw std::invalid_argument("Separate the date and time formats with |.");
			}
			if (C.Frozen && Scrolling)
				throw std::invalid_argument("Frozen columns must precede scrolling columns.");
			Scrolling = !C.Frozen;
		}
	}

	struct THeaderSection
	{
		std::wstring Text;
		int Width = 50, MinWidth = 0, MaxWidth = 10000;
		THeaderAlignment Alignment = THeaderAlignment::Left;
		int ImageIndex = -1;
		bool AllowClick = true;
		bool operator==(const THeaderSection&) const = default;
	};

	using THeaderSections = Detail::TListRecords<THeaderSection>;
	enum class TValueEditStyle
	{
		Simple,
		PickList,
		Ellipsis
	};

	struct TValueItemProp
	{
		std::wstring Key, EditMask;
		TValueEditStyle EditStyle = TValueEditStyle::Simple;
		TStringList PickList;
		bool ReadOnly = false;
		bool operator==(const TValueItemProp&) const = default;
	};

	using TValueItemProps = Detail::TListRecords<TValueItemProp>;

	inline void ValidateHeaderSections(const THeaderSections& Sections)
	{
		for (const auto& S : Sections.GetValues())
		{
			if (S.Text.find(L'\0') != S.Text.npos || S.MinWidth < 0 || S.Width < S.MinWidth || S.Width > S.MaxWidth ||
				static_cast<unsigned>(S.Alignment) > 2 || S.ImageIndex < -1)
				throw std::invalid_argument("Invalid header section caption, width, alignment or image.");
		}
	}

	inline void ValidateValueItemProps(const TValueItemProps& Props)
	{
		std::set<std::wstring_view> Keys;
		for (const auto& P : Props.GetValues())
		{
			if (P.Key.empty() || P.Key.find_first_of(L"=\r\n") != P.Key.npos || P.Key.find(L'\0') != P.Key.npos || !Keys.insert(P.Key).second ||
				static_cast<unsigned>(P.EditStyle) > 2)
				throw std::invalid_argument("Invalid or duplicate value editor key or edit style.");
		}
	}
} // namespace Dcl
