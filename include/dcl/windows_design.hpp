#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <cstdint>
#include <vector>

namespace Dcl
{
	class TMenuItem;
	class TPreparedDesignGrid;

	namespace Detail
	{
		struct TDesignTestAccess;
		struct TDesignGridData;
		struct TDesignAdornmentCell;
	}

	// Immutable logical configuration; never part of the attached form document.
	class TDesignGrid
	{
	public:
		DCL_API explicit TDesignGrid(bool Visible = false, int Spacing = 8);

	private:
		friend class TDesignSurface;
		friend struct Detail::TDesignAccess;
		bool Visible_;
		int Spacing_;
	};

	enum class TDesignAdornmentUpdate
	{
		Rebind,
		Feedback,
		RebindEmpty
	};

	enum class TDesignInputKind
	{
		PointerDown,
		PointerUp,
		PointerMove,
		PointerWheel,
		KeyDown,
		ContextMenu,
		Cancel,
		MenuSelect,
		ViewChanged
	};

	struct TDesignInput
	{
		TDesignInputKind Kind = TDesignInputKind::Cancel;
		TComponentRef<TWinControl> Target;
		TComponentRef<TMenuItem> MenuItem;
		TComponentRef<TComponent> HitPart;
		TLogicalPoint SurfacePosition{};
		TLogicalPoint FormPosition{};
		TPixelPoint ScreenPosition{};
		UINT Button = 0;
		UINT Key = 0;
		int WheelDelta = 0;
		bool Shift = false;
		bool Control = false;
		bool Alt = false;
		std::uint64_t Generation = 0;
	};

	// Logical preview intent, independent of canonical document selection.
	struct TDesignMenuPreviewState
	{
		TComponentRef<TComponent> Source;
		std::vector<TComponentRef<TMenuItem>> Path;
		TComponentRef<TMenuItem> Selected;
		bool ExpandSelected = false;
		TLogicalPoint PopupPosition{};
	};

	// Runtime canvas. The application separately owns the stable attached Design graph.
	class TDesignSurface : public TPanel
	{
	public:
		DCL_API explicit TDesignSurface(TConstructionKey Key);
		using TIdentityClass = TDesignSurface;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void Attach(TForm& Root);
		DCL_API void RefreshView();
		DCL_API void OpenContextMenu(TComponentRef<TContextMenu> Menu, TLogicalPoint SurfacePosition, TComponentRef<TMenuItem> Selected = {});
		DCL_API void CloseContextMenu();
		DCL_API TComponentRef<TContextMenu> GetOpenContextMenu() const;
		DCL_API void SuspendView();
		DCL_API void Detach();
		DCL_API TComponentRef<TForm> GetAttachedForm() const;
		DCL_API bool IsViewActive() const;
		DCL_API std::uint64_t GetViewGeneration() const;
		DCL_API TLogicalPoint GetViewOrigin() const;
		DCL_API void SetViewOrigin(TLogicalPoint Origin);
		DCL_API TLogicalSize GetFormClientSize() const;
		DCL_API std::optional<TPixelSize> GetFormClientPixelSize() const;
		DCL_API TLogicalPoint SurfaceToForm(TLogicalPoint Point) const;
		DCL_API TLogicalPoint FormToSurface(TLogicalPoint Point) const;
		DCL_API TLogicalPoint SurfacePixelsToLogical(TPixelPoint Point) const;
		DCL_API TPixelPoint SurfaceToPixels(TLogicalPoint Point) const;
		DCL_API void BeginCapture();
		DCL_API void EndCapture();

	protected:
		DCL_API ~TDesignSurface() noexcept override;
		DCL_API void SetAdornment(std::span<const Detail::TDesignAdornmentCell> Cells, TDesignAdornmentUpdate Update);
		DCL_API void SetGrid(const TDesignGrid& Grid);
		DCL_API TPreparedDesignGrid PrepareGrid(const TDesignGrid& Grid);
		DCL_API TDesignMenuPreviewState CaptureMenuPreview() const;
		DCL_API void RestoreMenuPreview(const TDesignMenuPreviewState& State);
		DCL_API virtual void DesignInput(const TDesignInput& Input);
		DCL_API virtual bool CanSelectMenu(TComponentRef<TMenuItem> Item);
		DCL_API virtual HCURSOR GetDesignCursor() const;

		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result) override;
		DCL_API void ApplyNativePixelBounds(TPixelBounds Bounds) override;
		DCL_API void ApplyVisible(bool Value) override;
		DCL_API void ApplyEnabled(bool Value) override;

	private:
		DCL_API void NativeWindowDestroying() override;
		friend struct Detail::TDesignAccess;
		friend struct Detail::TDesignTestAccess;
		friend struct Detail::TFormAccess;
		friend class TPreparedDesignGrid;
		std::shared_ptr<Detail::TDesignAttachment> Attachment_;
		TDesignGrid Grid_;
		std::shared_ptr<const Detail::TDesignGridData> GridView_;
		std::uint64_t GridRevision_ = 0;
		TLogicalPoint Origin_{ 16, 16 };
		std::uint64_t Generation_ = 0;
	};

	class TPreparedDesignGrid
	{
	public:
		DCL_API ~TPreparedDesignGrid();
		TPreparedDesignGrid(const TPreparedDesignGrid&) = delete;
		TPreparedDesignGrid& operator=(const TPreparedDesignGrid&) = delete;
		DCL_API TPreparedDesignGrid(TPreparedDesignGrid&&) noexcept;
		DCL_API TPreparedDesignGrid& operator=(TPreparedDesignGrid&&) noexcept;
		DCL_API bool IsCurrent() const;
		DCL_API void Apply();

	private:
		friend class TDesignSurface;
		struct TStorage;
		DCL_API explicit TPreparedDesignGrid(std::unique_ptr<TStorage>);
		std::unique_ptr<TStorage> Storage_;
	};
} // namespace Dcl
