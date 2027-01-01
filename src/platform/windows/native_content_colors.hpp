#pragma once
#include "native_color.hpp"
#include "native_publication.hpp"
#include <dcl/windows.hpp>
#include <dcl/windows_colors.hpp>
#include <unordered_map>

namespace Dcl
{
	class TGroupBox;
}

namespace Dcl::Detail
{
	struct TPreparedNativeThemes;
	struct TPreparedNativeFontViews;

	struct TRequestedContentColors
	{
		TColorValue Background, Text;
	};

	// Content color metadata whose background default shows the parent's background.
	TContentColorMetadata ParentBackgroundMetadata(std::optional<TContentColorDefaults> Profile);

	struct TNativeContentColors
	{
		TContentColorDefaults Defaults;
		TColorValue ResolvedBackground, ResolvedText;
		TNativeColorLease Background, Text, DisabledText;
		// The solid color of a theme-drawn surface behind an animation, sampled on request.
		TNativeColorLease Surface;
		TComponentRef<TWinControl> Control;
		HWND Window = nullptr;
		std::uint64_t NativeGeneration = 0, Epoch = 0;
	};

	struct TNativeContentState
	{
		std::shared_ptr<TNativeContentColors> Current, Pending, Carried;
	};

	struct TPreparedNativeContent
	{
		struct TSource
		{
			TComponentRef<TControl> Control;
			std::uint64_t ColorRevision, ParentRevision;
		};

		struct TEntry
		{
			TComponentRef<TWinControl> Control;
			std::shared_ptr<TNativeContentColors> Previous, Next;
			std::shared_ptr<TNativeContentState> State;
			HWND Window;
			std::uint64_t NativeGeneration;
			std::vector<std::size_t> Sources;
			bool Published = false, Superseded = false;
		};

		std::vector<TSource> Sources;
		std::unordered_map<TComponentId, std::size_t> SourceIndex, EntryIndex;
		std::vector<TEntry> Entries;
		std::vector<std::size_t>* CollectingSources = nullptr;
		TNativePresentationMode Mode;
		std::shared_ptr<TPreparedNativeThemes> Themes;
		TComponentRef<TControl> Target, Reparent;
		TComponentRef<TWinControl> Parent;
		std::unique_ptr<TRequestedContentColors> Requested;
		std::optional<TRequestedContentColors> Proposed;
		bool Published = false, ParentPublished = false;
		std::uint64_t Epoch = 0;

		explicit TPreparedNativeContent(TNativePresentationMode Value)
			: Mode(Value)
		{
		}

		~TPreparedNativeContent() noexcept
		{
			for (const auto& E : Entries)
				if (E.State->Carried == E.Next)
					E.State->Carried.reset();
		}
	};

	struct TNativeColorMessage
	{
		std::shared_ptr<TNativeContentState> State;
		UINT Message;
		WPARAM Selector;
		COLORREF Requested;
		bool Consumed = false, Forwarded = false;
	};

	struct TNativeColorConsumer
	{
		std::shared_ptr<TNativeSession> Session;
		std::shared_ptr<TNativeContentColors> Entry;
		std::vector<std::shared_ptr<TNativeContentColors>> Published;
		TNativeColorConsumer* Previous;
		bool Delivery = false;
		std::optional<TNativeColorMessage> Message;
		explicit TNativeColorConsumer(TWinControl&);
		~TNativeColorConsumer() noexcept;
		TNativeColorConsumer(const TNativeColorConsumer&) = delete;
		TNativeColorConsumer& operator=(const TNativeColorConsumer&) = delete;
	};

	struct TNativeContentAccess
	{
		struct TWrite;
		static std::optional<TContentColorDefaults> Profile(const TControl&, TNativePresentationMode);
		static TColorValue Requested(const TControl&, bool Text);
		static TColorValue RequestedValue(const TControl&, bool, const TContentColorDefaults&);
		static TColorValue Resolve(const TControl&, bool Text, TPreparedNativeContent* = nullptr);
		static TColorValue ResolveKnown(const TControl&, bool, const TContentColorDefaults&, TPreparedNativeContent*);
		static void Source(const TControl&, TPreparedNativeContent&);
		static void Add(TControl&, TPreparedNativeContent&);
		static std::shared_ptr<TNativeContentColors> PrepareColor(TWinControl&, TPreparedNativeContent&);
		static std::shared_ptr<TNativeContentColors> Candidate(const TPreparedNativeContent*, const TWinControl&);
		static std::shared_ptr<const TNativeContentColors> View(const TWinControl&);
		static unsigned ConsumerCount(const TWinControl&);
		static void SourcesCurrent(const TPreparedNativeContent&);
		static bool SourceCurrent(const TPreparedNativeContent&, const TPreparedNativeContent::TSource&);
		static bool EntryCurrent(const TPreparedNativeContent&, const TPreparedNativeContent::TEntry&);
		static bool MessageCurrent(const TWinControl&, HWND, const TNativeColorConsumer&);
		static LRESULT SendColor(TWinControl&, const TNativeContentColors&, UINT, COLORREF);
		static TNativeColorConsumer* ObserveColor(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static LRESULT ColorDefault(TWinControl&, HWND, UINT, WPARAM, LPARAM, bool, TNativeColorConsumer&);
		static void Require(const std::shared_ptr<TPreparedNativeContent>&);
		static void ReserveConsumers(TNativeSession&, std::size_t);
		static void Publish(const std::shared_ptr<TPreparedNativeContent>&) noexcept;
		static bool Complete(const std::shared_ptr<TPreparedNativeContent>&);
		static std::shared_ptr<TPreparedNativeContent> PrepareViews(
			std::span<const TComponentRef<TWinControl>>, TDpi, TForm&, const std::shared_ptr<TPreparedNativeFontViews>&);
		static std::shared_ptr<TPreparedNativeContent> PrepareRefresh(
			std::span<const TComponentRef<TWinControl>>, TDpi, TForm&, TNativePresentationMode);
		static std::shared_ptr<TPreparedNativeContent> PrepareParent(TControl&, TWinControl*);
		static void ParentPublished(const std::shared_ptr<TPreparedNativeContent>&);
		static void Preparing(TWinControl&);
		static void Created(TWinControl&);
		static void Retire(TWinControl&) noexcept;
		static bool Current(const TWinControl&, const std::shared_ptr<TNativeContentColors>&);
		static bool Current(const TWinControl&, const TNativeContentColors&);
		static TNativePresentationMode DeliveryMode(const TWinControl&, const TNativeContentColors&);
		static bool DeliveryCurrent(bool, TNativePresentationMode, const char*);
		static bool ControlColor(TWinControl&, UINT, WPARAM, LPARAM, LRESULT&);
		static bool ThemedSurface(const TWinControl&);
		static bool InheritsThemedSurface(const TWinControl&);
		static COLORREF SurfaceColor(HWND);
		static bool PaintClient(TWinControl&, HDC);
		static void InvalidateResizedClient(TWinControl&, SIZE Previous, SIZE Next);
		static bool FillBackground(TWinControl&, HDC);
		static void PaintParentBackground(const TWinControl&, HDC, const RECT&);
		static void PaintPanel(TPanel&, HDC);
		static void PaintGroupBox(TGroupBox&, HDC);
		static void Set(TControl&, bool Text, const TColorValue&);
		static void SetPair(TControl&, const TRequestedContentColors&);
		static std::unique_ptr<TPreparedPropertyWrite> PreparePair(TControl&, const TRequestedContentColors&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareWrite(TControl&, bool Text, const TColorValue&);
	};
}
