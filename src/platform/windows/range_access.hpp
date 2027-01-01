#pragma once
#include <dcl/accessibility.hpp>
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_scrolling.hpp>
#include <dcl/component_graph.hpp>

namespace Dcl::Detail
{
	// The position domain and the validated tuple depend on the range class.
	enum class TRangeKind
	{
		Track,
		Progress,
		Spin,
		Scroll
	};

	struct TRangeValues;

	struct TRangeAccess
	{
		struct TWrite;
		static std::shared_ptr<TRangeState> State(const TWinControl&);
		static TUpDown* Spin(TControl&);
		static bool IsRange(const TWinControl&);
		static TRangeKind Kind(const TWinControl&);
		static bool HasRangeValue(const TWinControl&);
		static void ReadRange(const TWinControl&, TAccessibleSnapshot&);
		static DWORD Style(const TWinControl&);
		static void Created(TWinControl&);
		static void Releasing(TWinControl&);
		static void ChangedParent(TControl&, TWinControl* OldParent);
		static void Disposing(TControl&) noexcept;
		static void EligibilityChanged(TControl&);
		static void DraftChanged(TWinControl&);
		static void ValidateEditStyle(const TTextEdit&, bool Multiline);
		static bool Message(TProgressBar&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Notify(TUpDown&, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Notify(TTrackBar&, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Notify(TScrollBar&, UINT, WPARAM, LPARAM, LRESULT&);
		static void ValidateGraph(const TComponentGraphNode&, const TComponentGraphView&);
		static void Project(TWinControl&, const TRangeValues* Previous = nullptr);
		static void AssignBuddy(TUpDown&, HWND);
		static void Input(TWinControl&, int, bool Notify);
		static void Step(TUpDown&, int Delta);
		static void Scroll(TScrollBar&, TScrollCode, int TrackPosition);
		static void Write(TWinControl&, std::string_view, const TPropertyValue&, bool Reset = false);
		static void SetRange(TWinControl&, int, int, int, bool Reset = true);
		static void ValidateGroup(std::span<const TPropertyValue>);
		static void ValidateTrackGroup(std::span<const TPropertyValue>);
		static void ValidateScrollGroup(std::span<const TPropertyValue>);
		static void PatchGroup(std::span<const TPropertyValue>, std::span<TPropertyValue>, std::span<const std::string_view>);
		static void PatchTrackGroup(std::span<const TPropertyValue>, std::span<TPropertyValue>, std::span<const std::string_view>);
		static void PatchScrollGroup(std::span<const TPropertyValue>, std::span<TPropertyValue>, std::span<const std::string_view>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareRange(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareOption(TComponent&, std::string_view, const TPropertyValue&);
		static void SetTick(TTrackBar&, int);
	};
}
