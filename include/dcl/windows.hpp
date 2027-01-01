#pragma once
#include <dcl/api.hpp>
#include <dcl/geometry.hpp>
#include <dcl/windows_dpi.hpp>
#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_clipboard.hpp>
#include <dcl/windows_input.hpp>
#include <dcl/windows_touch.hpp>

#include <dcl/metadata.hpp>
#include <dcl/windows_deferred_failure.hpp>
#include <exception>
#include <optional>
#include <windows.h>

struct IDataObject;

namespace Dcl
{

	template<>
	struct TEventCppType<TDpi>
	{
		static constexpr std::string_view Name = "Dcl::TDpi", Header = "dcl/geometry.hpp";
	};

	template<>
	struct TEventCppType<MSG>
	{
		static constexpr std::string_view Name = "MSG", Header = "windows.h";
	};

	struct TCustomInput;
	class TControl;
	class TGraphicControl;
	class TForm;
	class TWinControl;
	class TCustomTabs;
	class TContextMenu;
	class TButton;
	class TButtonControl;
	class TAction;
	class TDesignSurface;
	class TActionList;
	class TMainMenu;
	class TToolBar;
	class TStatusBar;
	class TToolBarButton;
	class TFileDialog;
	class TCustomControl;
	class TTreeView;
	class TComboBox;
	enum class TStackHorizontalPosition : unsigned char
	{
		Default,
		Left,
		Center,
		Right,
		Fill
	};
	enum class TStackVerticalPosition : unsigned char
	{
		Default,
		Top,
		Center,
		Bottom,
		Fill
	};
	class TPageControl;
	class TTabSheet;

	namespace Detail
	{
		struct TAnchorDesignLayout;
		struct TRelativePlacement;
		class TFormGraphCapture;
		struct TDockingAccess;
		struct TDockSitePolicy;
		struct TDockingState;
		struct TControlInputState;
		struct TControlInputAccess;
		struct TControlInputFrame;
		struct TGraphicAccess;
		struct TPaintCanvasState;
		struct TGraphicParentState;
		struct TNativeSession;
		struct THostedLayout;
		struct TNativeAccessibilityAccess;
		struct TNativeAccessibilityTestAccess;
		struct TImageAccess;
		struct TNativeThemeAccess;
		struct TNativeContentAccess;
		struct TNativeColorConsumer;
		struct TRequestedContentColors;
		struct TNativeContentColors;
		struct TNativeContentState;
		struct TFormEndpoint;
		struct TFormPresentation;
		struct TFormWindowIcons;
		struct TFormGeometryRequest;
		struct TFormAccess;
		struct TNativeMenu;
		struct TFormMnemonicAccess;
		struct TFormTestAccess;
		struct TWindowMessage;
		struct TNativeFontDelivery;
		struct TDesignAttachment;
		struct TDesignInputQuery;
		struct TModernControlAccess;
		struct TDesignAccess;
		struct TPreparedControlPresentation;
		struct TWidgetState;
		struct TWidgetAccess;
		struct TRangeAccess;
		struct TRangeState;
		struct TChildPlacement;
		struct TDatePickerAccess;
		struct TCalendarAccess;
		struct TPagerAccess;
		struct TSharedControlAccess;
		struct TControlAccess;
		struct TDeferredAccess;
		struct TCommandAccess;
		struct TFormCommands;
		struct TBarState;
		struct TNativeControlOwner;
		struct TChildViewport;
		struct TNativeControlOwnerAccess;
		struct TBarAccess;
		struct TPopupAccess;
		struct TButtonAccess;
		struct TSpeedButtonState;
		struct TCheckAccess;
		struct TEditAccess;
		struct TPickerAccess;
		struct TTextControlAccess;
		struct TCheckedItemsAccess;
		struct TButtonCheckState;
		struct TRadioGroupState;
		struct TNativeControlState;
		struct TLayoutAccess;
		struct TScrollingAccess;
		struct TScrollingState;
		struct TCustomState;
		struct TCustomAccess;
		struct TPropertyGridAccess;
		struct TLayoutTestAccess;
		struct TSplitterAccess;
		struct TCollectionAccess;
		struct TPageSheetState;
		struct TNativeFontView;
		struct TNativeFontAccess;
	}
	enum class TFormBorderStyle
	{
		Window,
		Dialog,
		ToolWindow,
		None,
		Single,
		SizeToolWindow
	};
	enum class TBorderStyle
	{
		None,
		Single
	};
	enum class TTextAlignment
	{
		Left,
		Center,
		Right
	};
	enum class TTextLayout
	{
		Top,
		Center,
		Bottom
	};
	enum class TEllipsisPosition
	{
		None,
		Path,
		End,
		Word
	};
	enum class TStaticBorderStyle
	{
		None,
		Single,
		Sunken
	};
	enum class TFormPlacement
	{
		Manual,
		CenterOwner,
		DefaultPosition,
		CenterScreen
	};
	enum class TFormStyle
	{
		Normal,
		MDIForm,
		MDIChild,
		StayOnTop
	};
	enum class TWindowState
	{
		Normal,
		Minimized,
		Maximized
	};
	enum class TTileMode
	{
		Horizontal,
		Vertical
	};
	enum class TBorderIcons : unsigned
	{
		None = 0,
		SystemMenu = 1,
		Minimize = 2,
		Maximize = 4,
		Help = 8
	};

	constexpr TBorderIcons operator|(TBorderIcons A, TBorderIcons B) noexcept
	{
		return static_cast<TBorderIcons>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}
	class TMenuItem;
	enum class TModalResult
	{
		Accepted,
		Cancelled,
		Aborted,
		Yes,
		No,
		AbortChoice,
		Retry,
		Ignore,
		All
	};
	enum class TButtonStyle
	{
		PushButton,
		SplitButton,
		CommandLink
	};

	enum class TButtonModalResult
	{
		None,
		Accepted,
		Cancelled,
		Yes,
		No,
		AbortChoice,
		Retry,
		Ignore,
		All
	};

	enum class TAnchors : unsigned
	{
		None = 0,
		Left = 1,
		Top = 2,
		Right = 4,
		Bottom = 8
	};

	constexpr TAnchors operator|(TAnchors A, TAnchors B) noexcept
	{
		return static_cast<TAnchors>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}
	enum class TCursor
	{
		Default,
		None,
		Arrow,
		IBeam,
		Wait,
		Cross,
		UpArrow,
		SizeNWSE,
		SizeNESW,
		SizeWE,
		SizeNS,
		SizeAll,
		No,
		Hand,
		AppStarting,
		Help,
		Pin,
		Person
	};
	enum class TAlign
	{
		None,
		Top,
		Bottom,
		Left,
		Right,
		Client
	};
	enum class TLayoutStatus
	{
		Ready,
		Overflow,
		Suspended,
		Failed
	};
	enum class TPresentationChangeFlags : unsigned
	{
		None = 0,
		Dpi = 1,
		Font = 2,
		Colors = 4,
		Theme = 8,
		Images = 16
	};

	constexpr TPresentationChangeFlags operator|(TPresentationChangeFlags A, TPresentationChangeFlags B) noexcept
	{
		return static_cast<TPresentationChangeFlags>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}

	constexpr TPresentationChangeFlags operator&(TPresentationChangeFlags A, TPresentationChangeFlags B) noexcept
	{
		return static_cast<TPresentationChangeFlags>(static_cast<unsigned>(A) & static_cast<unsigned>(B));
	}

	struct TPresentationChange
	{
		TPresentationChangeFlags Flags;
		TDpi Dpi;
		std::uint64_t Generation;
	};

	enum class TDragMode
	{
		Manual,
		Automatic
	};
	enum class TDragKind
	{
		Drag,
		Dock
	};
	enum class TDragState
	{
		Enter,
		Move,
		Leave
	};

	enum class TDragEffect : unsigned
	{
		None = 0,
		Copy = 1,
		Move = 2,
		Link = 4
	};

	constexpr TDragEffect operator|(TDragEffect A, TDragEffect B) noexcept
	{
		return static_cast<TDragEffect>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}

	constexpr TDragEffect operator&(TDragEffect A, TDragEffect B) noexcept
	{
		return static_cast<TDragEffect>(static_cast<unsigned>(A) & static_cast<unsigned>(B));
	}

	enum class TDropMode
	{
		Insert,
		Whole,
		None
	};

	struct TDropPosition
	{
		TDropMode Mode = TDropMode::None;
		int Index = -1;
		std::string_view Group;
	};

	namespace Detail
	{
		struct TDropTracking;
	}

	// Data and views are borrowed for the duration of a drag callback.
	class TDragData
	{
	public:
		TDragData(const TDragData&) = delete;
		TDragData& operator=(const TDragData&) = delete;
		DCL_API bool ContainsFormat(UINT Format) const;
		DCL_API std::optional<std::vector<std::byte>> GetData(UINT Format) const;
		DCL_API bool ContainsText() const;
		DCL_API std::wstring GetText() const;
		DCL_API bool ContainsFiles() const;
		DCL_API std::vector<std::wstring> GetFiles() const;

		std::span<const std::string> GetKeys() const noexcept
		{
			return Keys_;
		}

	private:
		friend struct Detail::TDropTracking;
		TDragData() = default;
		IDataObject* Object_ = nullptr;
		std::span<const std::string> Keys_;
	};

	struct TDragArgs
	{
		TControl* const Source;
		const TDragData& Data;
		const TPixelPoint ScreenPosition, ClientPosition;
		const TShiftState Shift;
		const TDragEffect AllowedEffects;
		TDragEffect Effect;
		TDropPosition DropPosition;
	};

	template<>
	struct TEventCppType<TDragArgs>
	{
		static constexpr std::string_view Name = "Dcl::TDragArgs", Header = "dcl/windows.hpp";
	};

	struct TDragObject
	{
		TControl& Source;
		TControl* Target = nullptr;
		TPixelPoint ScreenPosition{};
		TLogicalPoint Position{};
		TAlign DockSide = TAlign::Client;
		RECT DockRect{};
		HCURSOR DragCursor = nullptr;
		HCURSOR RejectCursor = nullptr;
		TDragEffect Effect = TDragEffect::None;
	};

	struct TDragOverArgs
	{
		TDragObject& Drag;
		TDragState State;
		bool Accept;
	};

	struct TDockSiteInfo
	{
		TControl& Client;
		RECT InfluenceRect;
		TPixelPoint ScreenPosition;
		bool CanDock;
	};

	struct TUnDockArgs
	{
		TControl& Client;
		TWinControl* NewTarget;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TDragObject>
	{
		static constexpr std::string_view Name = "Dcl::TDragObject", Header = "dcl/windows.hpp";
	};

	template<>
	struct TEventCppType<TDragOverArgs>
	{
		static constexpr std::string_view Name = "Dcl::TDragOverArgs", Header = "dcl/windows.hpp";
	};

	template<>
	struct TEventCppType<TDockSiteInfo>
	{
		static constexpr std::string_view Name = "Dcl::TDockSiteInfo", Header = "dcl/windows.hpp";
	};

	template<>
	struct TEventCppType<TUnDockArgs>
	{
		static constexpr std::string_view Name = "Dcl::TUnDockArgs", Header = "dcl/windows.hpp";
	};

	struct TControlHint
	{
		std::wstring Text;
		TPixelBounds ClientBounds;
		std::optional<TPixelPoint> ScreenPosition;
		std::optional<std::int64_t> Key = std::nullopt;
		static constexpr int DefaultMaxWidth = 400;
		int MaxWidth = DefaultMaxWidth;
		bool operator==(const TControlHint&) const = default;
	};

	struct TCompiledFormWrites;
	struct TCompiledFormReads;

	class TControl : public TComponent
	{
		friend struct TCompiledFormWrites;
		friend struct TCompiledFormReads;

	public:
		DCL_API TDragMode GetDragMode() const;
		DCL_API void SetDragMode(TDragMode Value);
		__declspec(property(get = GetDragMode, put = SetDragMode)) TDragMode DragMode;
		DCL_API TDragKind GetDragKind() const;
		DCL_API void SetDragKind(TDragKind Value);
		__declspec(property(get = GetDragKind, put = SetDragKind)) TDragKind DragKind;
		DCL_API int GetUndockWidth() const;
		DCL_API void SetUndockWidth(int Value);
		__declspec(property(get = GetUndockWidth, put = SetUndockWidth)) int UndockWidth;
		DCL_API int GetUndockHeight() const;
		DCL_API void SetUndockHeight(int Value);
		__declspec(property(get = GetUndockHeight, put = SetUndockHeight)) int UndockHeight;
		DCL_API int GetLRDockWidth() const;
		DCL_API void SetLRDockWidth(int Value);
		__declspec(property(get = GetLRDockWidth, put = SetLRDockWidth)) int LRDockWidth;
		DCL_API int GetTBDockHeight() const;
		DCL_API void SetTBDockHeight(int Value);
		__declspec(property(get = GetTBDockHeight, put = SetTBDockHeight)) int TBDockHeight;

		TTouchManager& GetTouch() noexcept
		{
			return Touch_;
		}

		const TTouchManager& GetTouch() const noexcept
		{
			return Touch_;
		}

		__declspec(property(get = GetTouch)) TTouchManager& Touch;

		DCL_API TEvent<const TMouseWheelArgs&, bool&>& GetOnMouseWheel() noexcept;
		DCL_API TEvent<const TContextPopupArgs&, bool&>& GetOnContextPopup() noexcept;
		DCL_API TEvent<>& GetOnResize() noexcept;
		DCL_API TEvent<TDpi, TDpi>& GetOnDpiChanged() noexcept;

		TEvent<const TGestureEventInfo&, bool&>& GetOnGesture() noexcept
		{
			return Touch_.Event_;
		}

		DCL_API TEvent<TDragObject&>& GetOnStartDrag() noexcept;
		DCL_API bool GetAllowDrop() const;
		DCL_API void SetAllowDrop(bool Value);
		__declspec(property(get = GetAllowDrop, put = SetAllowDrop)) bool AllowDrop;
		DCL_API TEvent<TDragArgs&>& GetOnDragEnter() noexcept;
		DCL_API TEvent<TDragArgs&>& GetOnDragOver() noexcept;
		DCL_API TEvent<TDragArgs&>& GetOnDragLeave() noexcept;
		DCL_API TEvent<TDragArgs&>& GetOnDragDrop() noexcept;
		DCL_API TEvent<TDragObject&>& GetOnEndDrag() noexcept;
		DCL_API TEvent<TDragObject&>& GetOnStartDock() noexcept;
		DCL_API TEvent<TDragObject&>& GetOnEndDock() noexcept;
		DCL_API HCURSOR GetDragCursor() const;
		DCL_API void SetDragCursor(HCURSOR Value);
		__declspec(property(get = GetDragCursor, put = SetDragCursor)) HCURSOR DragCursor;
		DCL_API void BeginDrag(bool Immediate = false, int Threshold = -1);
		DCL_API void EndDrag(bool Drop);
		DCL_API bool ManualDock(TWinControl& Site, TAlign Side = TAlign::Client, TControl* Beside = nullptr);
		DCL_API bool ManualFloat(TFormGeometry Bounds);
		DCL_API TWinControl* GetHostDockSite() const;
		DCL_API TAccessibleText GetAccessibleName() const;
		DCL_API void SetAccessibleName(const TAccessibleText& Value);
		DCL_API TAccessibleText GetAccessibleDescription() const;
		DCL_API void SetAccessibleDescription(const TAccessibleText& Value);
		DCL_API TAccessibleViewMembership GetAccessibleView() const;
		DCL_API void SetAccessibleView(TAccessibleViewMembership Value);
		__declspec(property(get = GetAccessibleView, put = SetAccessibleView)) TAccessibleViewMembership AccessibleView;
		DCL_API TAccessibleRole GetAccessibleRole() const;
		DCL_API void SetAccessibleRole(TAccessibleRole Value);
		__declspec(property(get = GetAccessibleName, put = SetAccessibleName)) TAccessibleText AccessibleName;
		__declspec(property(get = GetAccessibleDescription, put = SetAccessibleDescription)) TAccessibleText AccessibleDescription;
		__declspec(property(get = GetAccessibleRole, put = SetAccessibleRole)) TAccessibleRole AccessibleRole;

		DCL_API std::wstring_view GetCaption() const;
		DCL_API std::wstring_view GetLocalCaption() const;
		DCL_API void SetLocalCaption(std::wstring_view);
		DCL_API bool GetLocalEnabled() const;
		DCL_API void SetLocalEnabled(bool);
		DCL_API void SetCaption(std::wstring_view Value);
		DCL_API static void ValidateCaption(std::wstring_view Value);
		DCL_API static void ValidateGeometry(const TControlGeometry& Value);
		DCL_API static void ValidateSize(int Value);
		DCL_API TControlGeometry GetGeometry() const;
		DCL_API std::optional<TPixelBounds> GetNativeBounds() const;
		DCL_API void SetGeometry(const TControlGeometry& Value);
		DCL_API TFontValue GetFont() const;
		DCL_API void SetFont(const TFontValue& Value);
		__declspec(property(get = GetFont, put = SetFont)) TFontValue Font;
		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool Value);
		DCL_API bool GetEnabled() const;
		DCL_API void SetEnabled(bool Value);
		DCL_API TComponentRef<TContextMenu> GetContextMenu() const;
		DCL_API void SetContextMenu(TComponentRef<TContextMenu> Value);
		__declspec(property(get = GetContextMenu, put = SetContextMenu)) TComponentRef<TContextMenu> ContextMenu;
		DCL_API TWinControl* GetParent() const;
		DCL_API void SetParent(TWinControl* Value);
		DCL_API TComponentRef<TComponent> GetParentReference() const;
		DCL_API void SetParentReference(TComponentRef<TComponent> Value);
		DCL_API TAlign GetAlign() const;
		DCL_API void SetAlign(TAlign Value);
		DCL_API TAnchors GetAnchors() const;
		DCL_API void SetAnchors(TAnchors Value);
		__declspec(property(get = GetAnchors, put = SetAnchors)) TAnchors Anchors;
		DCL_API int GetMaxWidth() const;
		DCL_API void SetMaxWidth(int Value);
		__declspec(property(get = GetMaxWidth, put = SetMaxWidth)) int MaxWidth;
		DCL_API int GetMaxHeight() const;
		DCL_API void SetMaxHeight(int Value);
		__declspec(property(get = GetMaxHeight, put = SetMaxHeight)) int MaxHeight;
		DCL_API TCursor GetCursor() const;
		DCL_API void SetCursor(TCursor Value);
		__declspec(property(get = GetCursor, put = SetCursor)) TCursor Cursor;
		DCL_API virtual bool GetShowHint() const;
		DCL_API void SetShowHint(bool Value);
		__declspec(property(get = GetShowHint, put = SetShowHint)) bool ShowHint;
		DCL_API bool GetParentShowHint() const;
		DCL_API void SetParentShowHint(bool Value);
		__declspec(property(get = GetParentShowHint, put = SetParentShowHint)) bool ParentShowHint;
		DCL_API virtual std::wstring_view GetHint() const;
		DCL_API virtual void SetHint(std::wstring_view Value);
		__declspec(property(get = GetHint, put = SetHint)) std::wstring_view Hint;
		DCL_API std::wstring_view GetLocalHint() const;
		DCL_API virtual void SetLocalHint(std::wstring_view Value);
		DCL_API int GetLayoutOrder() const;
		DCL_API void SetLayoutOrder(int Value);
		DCL_API TInsets GetPadding() const;
		DCL_API void SetPadding(const TInsets& Value);
		DCL_API TInsets GetMargins() const;
		DCL_API void SetMargins(const TInsets& Value);
		DCL_API bool GetAlignWithMargins() const;
		DCL_API void SetAlignWithMargins(bool Value);
		__declspec(property(get = GetPadding, put = SetPadding)) TInsets Padding;
		__declspec(property(get = GetMargins, put = SetMargins)) TInsets Margins;
		__declspec(property(get = GetAlignWithMargins, put = SetAlignWithMargins)) bool AlignWithMargins;
		DCL_API int GetMinWidth() const;
		DCL_API void SetMinWidth(int Value);
		DCL_API int GetMinHeight() const;
		DCL_API void SetMinHeight(int Value);
		__declspec(property(get = GetAlign, put = SetAlign)) TAlign Align;
		__declspec(property(get = GetLayoutOrder, put = SetLayoutOrder)) int LayoutOrder;
		__declspec(property(get = GetMinWidth, put = SetMinWidth)) int MinWidth;
		__declspec(property(get = GetMinHeight, put = SetMinHeight)) int MinHeight;

		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;
		__declspec(property(get = GetEnabled, put = SetEnabled)) bool Enabled;
		__declspec(property(get = GetParent, put = SetParent)) TWinControl* Parent;

		using TIdentityClass = TControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API TEvent<>& GetOnClick() noexcept;
		DCL_API TEvent<>& GetOnDblClick() noexcept;
		DCL_API TEvent<const TMouseEventArgs&>& GetOnMouseDown() noexcept;
		DCL_API TEvent<const TMouseEventArgs&>& GetOnMouseUp() noexcept;
		DCL_API TEvent<const TMouseMoveArgs&>& GetOnMouseMove() noexcept;
		DCL_API TEvent<>& GetOnMouseEnter() noexcept;
		DCL_API TEvent<>& GetOnMouseLeave() noexcept;
		DCL_API const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const override;
		// ClientPoint and ClientBounds are in device pixels relative to this control.
		DCL_API virtual std::optional<TControlHint> GetHintAt(TPixelPoint ClientPoint) const;

		virtual bool HintAvailable() const
		{
			return true;
		}

		virtual bool UpdateHintAction(TPixelPoint, TComponentRef<TAction>&)
		{
			return false;
		}

		virtual bool IsPresentationVisible() const
		{
			return true;
		}

		DCL_API void RefreshHint();
		DCL_API explicit TControl(TConstructionKey Key);
		DCL_API ~TControl() noexcept override;
		DCL_API void PrepareDisposal() noexcept final;
		DCL_API virtual void PrepareControlDisposal() noexcept;
		DCL_API virtual void ValidateAlign(TAlign Value) const;
		DCL_API virtual const std::wstring& EffectiveCaption() const;
		DCL_API virtual bool EffectiveEnabled() const;

		virtual std::wstring_view AccessibilityHint() const
		{
			return GetHint();
		}

		DCL_API virtual bool HasActionPresentation() const;

		DCL_API virtual void DispatchInputClick(const Detail::TControlInputFrame& Input);

		virtual std::span<const TComponentRef<TContextMenu>> DropDownMenus() const
		{
			return {};
		}

		virtual TGraphicControl* GraphicControl() noexcept
		{
			return nullptr;
		}

		virtual TWinControl* WindowControl() noexcept
		{
			return nullptr;
		}

		virtual const TWinControl* WindowControl() const noexcept
		{
			return nullptr;
		}

		virtual bool RefreshTabGroup(TWinControl*) const
		{
			return false;
		}

		virtual bool DeferRestoreGeometry()
		{
			return false;
		}

		virtual bool ExactNativeHeight() const
		{
			return false;
		}

		struct TAlignedWidths
		{
			int Width, Reserved;
		};

		virtual std::optional<TAlignedWidths> AlignedWidths(int, int, TDpi) const
		{
			return {};
		}

		virtual bool IsStackOverlay() const
		{
			return false;
		}

		DCL_API virtual void ValidateVisualParent(TWinControl* Value) const;
		DCL_API virtual void ValidateVisible(bool Value) const;
		DCL_API TColorValue GetBackgroundColor() const;
		DCL_API TColorValue GetTextColor() const;
		DCL_API void SetBackgroundColor(const TColorValue&);
		DCL_API void SetTextColor(const TColorValue&);
		__declspec(property(get = GetBackgroundColor, put = SetBackgroundColor)) TColorValue BackgroundColor;
		__declspec(property(get = GetTextColor, put = SetTextColor)) TColorValue TextColor;
		// A stable class capability, available before native creation.
		DCL_API virtual std::optional<TContentColorDefaults> GetContentColorDefaults() const;
		DCL_API static TPropertyDescriptor ContentColorProperty(bool Text, std::shared_ptr<const TPropertyPresentation>);
		DCL_API static TPropertyGroupDescriptor ContentColorGroup();
		virtual void ApplyCaption(const std::wstring&) = 0;
		DCL_API virtual std::optional<TLogicalSize> GetAutomaticSize() const;
		DCL_API virtual std::optional<TPixelSize> MeasureAutomaticSize(int AvailableWidth) const;
		virtual void ApplyNativePixelBounds(TPixelBounds) = 0;
		virtual void ApplyVisible(bool) = 0;
		virtual void ApplyEnabled(bool) = 0;
		DCL_API void SynchronizeNativePixelBounds(TPixelBounds Value) noexcept;

	private:
		DCL_API virtual void WriteLocalCaption(std::wstring_view);
		friend struct Detail::TAuthoredAccessibilityAccess;
		Detail::TAuthoredAccessibility Accessibility_;
		friend class TDesignSurface;
		friend class TWinControl;
		friend struct Detail::TFormMnemonicAccess;
		friend class TForm;
		friend struct Detail::TFormAccess;
		friend struct Detail::TFormTestAccess;
		friend struct Detail::TWidgetAccess;
		friend struct Detail::TRangeAccess;
		friend struct Detail::TDatePickerAccess;
		friend struct Detail::TCalendarAccess;
		friend struct Detail::TPagerAccess;
		template<class C, unsigned Mask>
		friend std::vector<TEventDescriptor> Detail::ControlInputEvents(std::span<const TEventDescriptor>);
		friend struct Detail::TControlInputAccess;
		friend struct Detail::TGraphicAccess;
		friend struct Detail::TPaintCanvasState;
		friend struct Detail::TControlInputFrame;
		friend struct Detail::TSpeedButtonState;
		friend struct Detail::TSharedControlAccess;
		friend struct Detail::TControlAccess;
		friend struct Detail::TNativeAccessibilityAccess;
		friend struct Detail::TDeferredAccess;
		friend struct Detail::TBarAccess;
		friend struct Detail::TNativeControlOwnerAccess;
		friend struct Detail::TPopupAccess;
		friend struct Detail::TButtonAccess;
		friend struct Detail::TEditAccess;
		friend struct Detail::TPickerAccess;
		friend struct Detail::TCheckAccess;
		friend struct Detail::TCheckedItemsAccess;
		friend struct Detail::TLayoutAccess;
		friend struct Detail::TScrollingAccess;
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TLayoutTestAccess;
		friend struct Detail::TPropertyGridAccess;
		friend struct Detail::TNativeFontAccess;
		friend struct Detail::TImageAccess;
		friend struct Detail::TNativeThemeAccess;
		friend struct Detail::TNativeContentAccess;
		friend struct Detail::TNativeColorConsumer;
		friend class TSplitter;
		friend struct Detail::TSplitterAccess;
		enum class TParentRelation
		{
			Ordinary,
			Intrinsic,
			Dock
		};
		DCL_API void SetParentCore(TWinControl* Value, TParentRelation Relation);
		TParentRelation ParentRelation_ = TParentRelation::Ordinary;
		DCL_API void DetachVisualParent() noexcept;
		TTouchManager Touch_;
		std::unique_ptr<Detail::TControlInputState> Input_;
		std::wstring Caption_ = L"";
		TFontValue Font_ = TParentFont{};
		std::uint64_t FontRevision_ = 0, ColorRevision_ = 0;
		std::unique_ptr<Detail::TRequestedContentColors> ContentColors_;
		TPixelBounds NativeBounds_;
		TControlGeometry Geometry_;
		std::uint64_t GeometryRevision_ = 0;
		std::uint64_t CaptionRevision_ = 0, VisibleRevision_ = 0, EnabledRevision_ = 0, ParentRevision_ = 0;
		friend class TStackPanel;
		TStackHorizontalPosition StackHorizontal_ = TStackHorizontalPosition::Default;
		TStackVerticalPosition StackVertical_ = TStackVerticalPosition::Default;
		friend class TRelativePanel;
		friend class TGridPanel;
		friend class TControlBar;
		void StoreDragMode(TDragMode);
		void StoreDragKind(TDragKind);
		friend struct Detail::TDockingAccess;
		friend struct Detail::TDockingState;
		friend class Detail::TFormGraphCapture;
		DCL_API TWinControl* AuthoredParent() const;
		DCL_API TPropertyValue CaptureDockProperty(const TPropertyDescriptor&) const;
		DCL_API std::vector<TControl*> AuthoredChildren() const;
		std::unique_ptr<Detail::TDockingState> Docking_;
		TLogicalPoint BandPosition_{ -1, -1 };
		std::unique_ptr<Detail::TRelativePlacement> RelativePlacement_;
		std::optional<TGridCell> GridCell_;
		TInsets Padding_{};
		TInsets Margins_{ 3, 3, 3, 3 };
		bool AlignWithMargins_ = false;
		TAnchors Anchors_ = TAnchors::Left | TAnchors::Top;
		std::optional<TLogicalSize> AnchorParentSize_;
		// The parent size stored in the document that loaded this control; the first layout measures
		// the anchor distances against the client the parent has at that size.
		std::shared_ptr<Detail::TAnchorDesignLayout> AnchorDesignParent_;
		int MaxWidth_ = 0, MaxHeight_ = 0;
		TCursor Cursor_ = TCursor::Default;
		std::wstring LocalHint_;
		bool ShowHint_ = false, ParentShowHint_ = true;
		TAlign Align_ = TAlign::None;
		int LayoutOrder_ = 0, MinWidth_ = 0, MinHeight_ = 0;
		TAccessiblePartId GraphicPart_ = 0;
		bool Windowless_ = false;
		bool Visible_ = true;
		bool Enabled_ = true;
		TWinControl* Parent_ = nullptr;
		TComponentRef<TContextMenu> ContextMenu_;
		std::uint64_t PopupGeneration_ = 1;
	};

	class TWinControl : public TControl
	{
	public:
		DCL_API bool GetDockSite() const;
		DCL_API void SetDockSite(bool Value);
		__declspec(property(get = GetDockSite, put = SetDockSite)) bool DockSite;
		DCL_API bool GetUseDockManager() const;
		DCL_API void SetUseDockManager(bool Value);
		__declspec(property(get = GetUseDockManager, put = SetUseDockManager)) bool UseDockManager;
		DCL_API TEvent<TDockSiteInfo&>& GetOnGetSiteInfo() noexcept;
		DCL_API TEvent<TDragOverArgs&>& GetOnDockOver() noexcept;
		DCL_API TEvent<TDragObject&>& GetOnDockDrop() noexcept;
		DCL_API TEvent<TUnDockArgs&>& GetOnUnDock() noexcept;
		DCL_API std::string SaveDockLayout() const;
		DCL_API void RestoreDockLayout(std::string_view Json);
		friend struct Detail::TDockingAccess;
		friend struct Detail::TDockingState;
		DCL_API HWND GetHandle() const;
		DCL_API bool HandleAllocated() const;
		DCL_API std::optional<TDpi> GetWindowDpi() const;
		DCL_API void Realize();
		DCL_API void ReleaseHandle();
		DCL_API virtual void RecreateHandle();
		DCL_API void ClearNativeFontOverride();
		DCL_API std::size_t GetControlCount() const;
		DCL_API TControl& GetControl(std::size_t Index) const;
		DCL_API void ReorderControls(std::span<const TComponentRef<TControl>> Order);
		DCL_API std::int64_t GetTabOrder() const;
		DCL_API void SetTabOrder(std::int64_t Value);
		__declspec(property(get = GetTabOrder, put = SetTabOrder)) std::int64_t TabOrder;
		DCL_API bool GetTabStop() const;
		DCL_API void SetTabStop(bool Value);
		__declspec(property(get = GetTabStop, put = SetTabStop)) bool TabStop;
		DCL_API std::uint16_t GetControlId() const;
		DCL_API void SetControlId(std::uint16_t Value);
		DCL_API void BeginLayoutUpdate();
		DCL_API void EndLayoutUpdate();
		DCL_API void Realign();
		DCL_API bool GetLayoutPending() const;
		DCL_API TLayoutStatus GetLayoutStatus() const;
		DCL_API std::optional<TPixelSize> GetMinimumClientPixelSize() const;
		__declspec(property(get = GetControlId, put = SetControlId)) std::uint16_t ControlId;
		using TIdentityClass = TWinControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API TEvent<TKeyEventArgs&>& GetOnKeyDown() noexcept;
		DCL_API TEvent<TKeyEventArgs&>& GetOnKeyUp() noexcept;
		DCL_API TEvent<TKeyPressArgs&>& GetOnKeyPress() noexcept;
		DCL_API TEvent<>& GetOnEnter() noexcept;
		DCL_API TEvent<>& GetOnExit() noexcept;
		DCL_API TBorderStyle GetClientBorderStyle() const;
		DCL_API void SetClientBorderStyle(TBorderStyle Value);
		DCL_API static TPropertyDescriptor ClientBorderProperty(void (*CheckReceiver)(TComponent&));
		enum class TConstructionModes
		{
			RuntimeOnly,
			RuntimeAndDesign
		};
		enum class TNativeKind
		{
			Form,
			Panel,
			Button,
			GroupBox,
			RadioGroup,
			Label,
			TextEdit,
			ListBox,
			ToolBar,
			StatusBar,
			TreeView,
			ListView,
			ComboBox,
			TabControl,
			PageControl,
			Custom,
			TrackBar,
			ProgressBar,
			UpDown,
			ScrollBar,
			PageScroller,
			DateTimePicker,
			MonthCalendar,
			CompoundEdit,
			HotKey,
			ColorBox,
			ColorListBox,
			ComboBoxEx,
			LinkLabel,
			RichEdit,
			CoolBar,
			Header,
			Animate,
			IPAddress
		};
		DCL_API TWinControl(TConstructionKey Key, TNativeKind Kind, TConstructionModes Modes);
		DCL_API ~TWinControl() noexcept override;
		DCL_API void PrepareControlDisposal() noexcept final;
		DCL_API void CheckRealizationReady() const;
		// Native creation text pairs with ApplyCaption for subsequent changes.
		DCL_API virtual const wchar_t* NativeCreationText() const;
		DCL_API void ApplyCaption(const std::wstring&) override;

		// A control presented in a popup keeps its logical parent while the popup hosts its window.
		virtual HWND NativeParentWindow() const
		{
			return GetParent() ? GetParent()->GetHandle() : nullptr;
		}

		DCL_API void ApplyNativePixelBounds(TPixelBounds) override;
		DCL_API void ApplyVisible(bool) override;

		virtual void ChildDetached(TControl&) noexcept
		{
		}

		virtual bool PresentsChild(const TWinControl&) const
		{
			return true;
		}

		virtual TForm* FormWindow() noexcept
		{
			return nullptr;
		}

		virtual HWND AdditionalTabStop() const
		{
			return nullptr;
		}

		virtual bool EffectiveTabStop() const
		{
			return GetTabStop();
		}

		DCL_API void ApplyEnabled(bool) override;
		DCL_API virtual bool Input(const TCustomInput& Value);
		// Extension point for native messages not consumed by core control handling.
		friend struct Detail::TChildViewport;

		virtual Detail::TChildViewport* ChildViewport() const noexcept
		{
			return nullptr;
		}

		TWinControl* WindowControl() noexcept final
		{
			return this;
		}

		const TWinControl* WindowControl() const noexcept final
		{
			return this;
		}

		virtual std::shared_ptr<Detail::TRangeState> NativeRange() const noexcept
		{
			return {};
		}

		virtual DWORD AdditionalWindowStyle() const noexcept
		{
			return 0;
		}

		virtual void NativeChildCreated(TWinControl&)
		{
		}

		virtual void ValidateChildParent(const TControl&, TWinControl*) const
		{
		}

		virtual void PrepareChildPlacement(const TControl&, Detail::TChildPlacement&) const
		{
		}

		virtual void ApplyChildPlacement(const Detail::TChildPlacement&)
		{
		}

		DCL_API virtual void NativeHandleCreated();
		DCL_API virtual void NativeHandleReleasing();
		DCL_API virtual void NativeHandleRealized();
		DCL_API virtual void NativeHandleDestroyed();

		// Release retained drawing resources only. Called for a hidden visual subtree.
		virtual void ReleaseHiddenPaintResources() noexcept
		{
		}

		virtual bool DrawsNativeClient() const noexcept
		{
			return false;
		}

		DCL_API virtual bool PaintBufferedClient(HDC Dc);
		DCL_API virtual HWND CreateWindowHandle(CREATESTRUCTW Params);
		DCL_API virtual void DestroyWindowHandle(HWND Window);
		DCL_API virtual LRESULT DefaultWindowMessage(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass);

		virtual bool BeginItemDrag(TPixelPoint)
		{
			return false;
		}

		virtual std::vector<TPropertyAssignment> SaveChildPlacement(const TControl&) const
		{
			return {};
		}

		virtual void RestoreChildPlacement(TControl&, std::span<const TPropertyAssignment>)
		{
		}

		virtual std::shared_ptr<Detail::TRadioGroupState> ChoiceItems() const
		{
			return {};
		}

		virtual RECT ContentInsets() const
		{
			return {};
		}

		virtual void AdjustLayoutClient(RECT&) const
		{
		}

		virtual bool NeedsNativeLayoutMetrics() const
		{
			return false;
		}

		virtual bool MeasureChildren() const
		{
			return true;
		}

		virtual std::optional<std::size_t> ChildInsertionIndex(TPixelPoint, const TControl*) const
		{
			return {};
		}

		// Unit vector of a keyboard reorder step. Zero means the layout does not use steps.
		virtual TPixelPoint ChildOrderDirection() const
		{
			return {};
		}

		virtual bool ArrangeHostedChildren(Detail::THostedLayout&)
		{
			return false;
		}

		virtual void AlignClientArea(const RECT&)
		{
		}

		DCL_API virtual bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result);
		// Notifications sent by a native child to its parent are reflected to the source.
		DCL_API bool NativeNotificationsEnabled() const;

		virtual bool NativeDataRequest(NMHDR&, LRESULT&)
		{
			return false;
		}

		DCL_API virtual bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result);
		DCL_API virtual bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result);
		DCL_API virtual UINT GetDialogCode() const;

		struct TResizeRedraw
		{
			bool Horizontal = true;
			bool Vertical = true;
		};

		// Axes on which existing client pixels depend on the new size.
		DCL_API virtual TResizeRedraw GetResizeRedraw() const noexcept;

		// An edge width in pixels limits resize damage to the moving edges.
		virtual std::optional<int> GetResizeEdgeWidth() const
		{
			return {};
		}

		DCL_API virtual LRESULT DispatchWindowMessage(Detail::TWindowMessage& Message);
		DCL_API virtual void Resize(TPixelSize ClientSize);
		DCL_API virtual void PresentationChanged(const TPresentationChange& Change);

		virtual std::optional<SIZE> DesignPageChrome(const TControl&) const
		{
			return {};
		}

		DCL_API virtual TPixelSize GetContentMinimumPixelSize() const;

	private:
		void StoreDockSite(bool);
		void StoreUseDockManager(bool);
		friend struct Detail::TFormMnemonicAccess;

		friend struct Detail::TDesignConstruction;

		virtual bool FilterDesignInput(const Detail::TDesignInputQuery&) const
		{
			return false;
		}

		virtual bool NativeSetFont(WPARAM, LPARAM, LRESULT&, const Detail::TNativeFontDelivery&)
		{
			return false;
		}

		virtual bool NativeQuery(HWND, UINT, WPARAM, LPARAM, LRESULT&)
		{
			return false;
		}

		virtual void NativeWindowDestroying()
		{
		}

		DCL_API virtual wchar_t CaptionMnemonic() const;
		DCL_API virtual TComponentRef<TWinControl> MnemonicTarget(std::span<const TComponentRef<TWinControl>>) const;
		DCL_API virtual void ExecuteMnemonic(TWinControl&);
		DCL_API virtual void ApplyNativeContentColors(const Detail::TNativeContentColors&);
		DCL_API virtual bool EraseNativeContentBackground(HDC);
		DCL_API virtual bool HasNativePresentationWork() const noexcept;
		DCL_API virtual std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi Dpi);
		DCL_API virtual Detail::TDockSitePolicy DockSitePolicy() const;

		virtual TCustomTabs* DockTabs()
		{
			return nullptr;
		}

		virtual const TCustomTabs* DockTabs() const
		{
			return nullptr;
		}

		virtual bool PreparePopupPoint(POINT, bool)
		{
			return true;
		}

		DCL_API virtual TWinControl* NativePopupSource(TWinControl& Candidate);
		DCL_API virtual std::uint64_t NativePopupGeneration() const;
		DCL_API virtual std::optional<RECT> NativePopupAnchor() const;
		DCL_API virtual void SizeNativeIntrinsic();
		DCL_API virtual void ProjectNativeIntrinsic();
		DCL_API virtual bool NativeIntrinsicLayoutActive() const;
		DCL_API virtual bool NativeIntrinsicClientDependent() const;
		friend class TControl;
		friend class TTabSheet;
		friend class TPageControl;
		friend class TForm;
		friend struct Detail::TFormAccess;
		friend struct Detail::TFormTestAccess;
		friend class TApplication;
		friend struct Detail::TNativeSession;
		friend class TFileDialog;
		friend class TDesignSurface;
		friend struct Detail::TDesignAccess;
		template<class C, unsigned Mask>
		friend std::vector<TEventDescriptor> Detail::ControlInputEvents(std::span<const TEventDescriptor>);
		friend struct Detail::TControlInputAccess;
		friend struct Detail::TGraphicAccess;
		friend struct Detail::TPaintCanvasState;
		friend struct Detail::TControlInputFrame;
		friend struct Detail::TControlAccess;
		friend struct Detail::TWidgetAccess;
		friend struct Detail::TRangeAccess;
		friend struct Detail::TDatePickerAccess;
		friend struct Detail::TCalendarAccess;
		friend struct Detail::TPagerAccess;
		friend struct Detail::TDeferredAccess;
		friend struct Detail::TBarAccess;
		friend struct Detail::TNativeControlOwnerAccess;
		friend struct Detail::TPopupAccess;
		friend struct Detail::TButtonAccess;
		friend struct Detail::TEditAccess;
		friend struct Detail::TPickerAccess;
		friend struct Detail::TTextControlAccess;
		friend struct Detail::TCheckAccess;
		friend struct Detail::TCheckedItemsAccess;
		friend struct Detail::TLayoutAccess;
		friend struct Detail::TScrollingAccess;
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TCustomAccess;
		friend struct Detail::TNativeAccessibilityAccess;
		friend struct Detail::TPropertyGridAccess;
		friend struct Detail::TNativeFontAccess;
		friend struct Detail::TImageAccess;
		friend struct Detail::TNativeThemeAccess;
		friend struct Detail::TNativeContentAccess;
		friend struct Detail::TNativeColorConsumer;
		friend struct Detail::TLayoutTestAccess;
		friend class TSplitter;
		friend class TSplitView;
		friend struct Detail::TSplitterAccess;
		DCL_API void ApplyZOrder(std::span<TControl* const> Order);
		friend class TToolBar;
		friend class TStatusBar;
		friend class TToolBarButton;
		DCL_API void SynchronizeZOrder();
		void RetireDestroyedWindow();
		DCL_API void ReleaseNative();
		DCL_API void Cleanup() noexcept;
		DCL_API void MarkNativeSuppressed(int Delta) noexcept;
		DCL_API void CreateHandle();
		DCL_API void RealizeNative(bool PublishCreated);
		void RealizeTree(bool PublishCreated, bool VisibleChildrenOnly);
		DCL_API void ValidateControlId(std::uint16_t Value, TWinControl* Parent) const;
		LRESULT HandleWindowMessage(Detail::TWindowMessage& Event);
		TWinControl* NotificationSource(HWND Child) const;
		DCL_API LRESULT ProcessMessage(HWND, UINT, WPARAM, LPARAM, bool Subclass);
		DCL_API static LRESULT CALLBACK WindowProcedure(HWND, UINT, WPARAM, LPARAM);
		DCL_API static LRESULT CALLBACK SubclassProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		DCL_API static LRESULT Callback(TWinControl&, HWND, UINT, WPARAM, LPARAM, bool);

		bool HasClientEdge() const;
		static void ProjectClientBorder(TComponent&);
		const TNativeKind Kind_;
		std::shared_ptr<Detail::TNativeSession> Session_;
		bool NativePublished_ = false;
		bool DeferredRetired_ = false;
		std::uint64_t DeferredRecoveryTurn_ = 0;
		TDeferredFailureSource DeferredSource_ = TDeferredFailureSource::ControlViews;
		std::shared_ptr<Detail::TDesignAttachment> Design_;
		std::shared_ptr<Detail::TWidgetState> Widget_;
		std::shared_ptr<Detail::TNativeControlOwner> NativeOwner_;
		std::shared_ptr<Detail::TNativeControlState> NativeState_;
		std::shared_ptr<Detail::TCustomState> Custom_;
		std::shared_ptr<Detail::TPageSheetState> Sheet_;
		std::shared_ptr<Detail::TNativeFontView> NativeFont_;
		std::shared_ptr<Detail::TNativeContentState> NativeContent_;

		bool PresentedByParent() const
		{
			return !Parent_ || Parent_->PresentsChild(*this);
		}

		static void ProjectTabStop(TComponent& Owner);
		bool TabStop_;
		std::uint16_t ControlId_ = 0;
		std::vector<TControl*> Controls_;
		HWND Handle_ = nullptr;
		std::uint64_t NativeGeneration_ = 0;
		int Suppressed_ = 0;
		bool ApplyingBounds_ = false;
		bool Creating_ = false;
		std::exception_ptr CreationFailure_;
	};

	namespace Detail
	{
		template<class C, unsigned Mask>
		std::vector<TEventDescriptor> ControlInputEvents(std::span<const TEventDescriptor> Own)
		{
			std::vector<TEventDescriptor> Result;
			Result.reserve(Own.size() + 12);
			for (const auto& Event : Own)
				Result.push_back(Event);
			if constexpr (Mask & InputClick)
				Result.push_back(MakeEvent<C, &TControl::GetOnClick>(
					"OnClick", L"After an accepted control activation. Native semantic owners preserve their selection and Action ordering."));
			if constexpr (Mask & InputDoubleClick)
				Result.push_back(MakeEvent<C, &TControl::GetOnDblClick>(
					"OnDblClick", L"On the second double-click down, before its mouse-down event. No second synthetic click is raised."));
			if constexpr (Mask & InputMouseDown)
				Result.push_back(MakeEvent<C, &TControl::GetOnMouseDown>(
					"OnMouseDown", L"After native pointer-down handling. Read the button, modifier snapshot and signed client pixel position."));
			if constexpr (Mask & InputMouseUp)
				Result.push_back(MakeEvent<C, &TControl::GetOnMouseUp>(
					"OnMouseUp", L"After native pointer-up handling and any accepted click. Read the button, modifiers and client pixels."));
			if constexpr (Mask & InputMouseMove)
				Result.push_back(MakeEvent<C, &TControl::GetOnMouseMove>("OnMouseMove",
					L"After pointer movement, including captured positions outside the client. Read the modifiers and client pixels."));
			if constexpr (Mask & InputMouseEnter)
				Result.push_back(MakeEvent<C, &TControl::GetOnMouseEnter>(
					"OnMouseEnter", L"When the pointer enters this logical control, before its first inside mouse-move event."));
			if constexpr (Mask & InputMouseLeave)
				Result.push_back(MakeEvent<C, &TControl::GetOnMouseLeave>(
					"OnMouseLeave", L"When the pointer leaves this logical control. Inner native windows do not duplicate logical transitions."));
			if constexpr (Mask & InputEnter)
				Result.push_back(
					MakeEvent<C, &TWinControl::GetOnEnter>("OnEnter", L"When logical focus enters this control from outside its focused ancestry."));
			if constexpr (Mask & InputExit)
				Result.push_back(
					MakeEvent<C, &TWinControl::GetOnExit>("OnExit", L"When logical focus leaves this control, from the old leaf outward."));
			if constexpr (Mask & InputKeyDown)
				Result.push_back(MakeEvent<C, &TWinControl::GetOnKeyDown>(
					"OnKeyDown", L"Before native key-down handling. Change Key or set it to zero to consume."));
			if constexpr (Mask & InputKeyUp)
				Result.push_back(
					MakeEvent<C, &TWinControl::GetOnKeyUp>("OnKeyUp", L"Before native key-up handling. Change Key or set it to zero to consume."));
			if constexpr (Mask & InputKeyPress)
				Result.push_back(MakeEvent<C, &TWinControl::GetOnKeyPress>(
					"OnKeyPress", L"Before native UTF-16 character handling. Change Character or set it to zero to consume."));
			return Result;
		}
	}

	// Native viewport scrolling over authored child geometry. AutoScroll and the
	// two axis values are authored metadata; the scroll origin is view state.
	class TScrollingWinControl : public TWinControl
	{
	public:
		DCL_API TLogicalPoint GetScrollOffset() const;
		DCL_API void SetScrollOffset(TLogicalPoint);
		DCL_API TLogicalSize GetScrollExtent() const;
		DCL_API void ScrollInView(TControl& Descendant);
		using TIdentityClass = TScrollingWinControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API TScrollingWinControl(TConstructionKey, TNativeKind, TConstructionModes, bool InitialAutoScroll);
		DCL_API ~TScrollingWinControl() noexcept override;

		TResizeRedraw GetResizeRedraw() const noexcept override
		{
			return { false, false };
		}

		// Turning AutoScroll on clears both ranges; a range write turns it off.
		DCL_API bool GetAutoScroll() const;
		DCL_API void SetAutoScroll(bool);
		__declspec(property(get = GetAutoScroll, put = SetAutoScroll)) bool AutoScroll;
		DCL_API TControlScrollBarValue GetHorzScrollBar() const;
		DCL_API void SetHorzScrollBar(const TControlScrollBarValue&);
		__declspec(property(get = GetHorzScrollBar, put = SetHorzScrollBar)) TControlScrollBarValue HorzScrollBar;
		DCL_API TControlScrollBarValue GetVertScrollBar() const;
		DCL_API void SetVertScrollBar(const TControlScrollBarValue&);
		__declspec(property(get = GetVertScrollBar, put = SetVertScrollBar)) TControlScrollBarValue VertScrollBar;

	private:
		friend struct Detail::TScrollingAccess;
		std::shared_ptr<Detail::TScrollingState> Scrolling_;
	};

	class TForm : public TScrollingWinControl
	{
	public:
		using TScrollingWinControl::GetAutoScroll;
		using TScrollingWinControl::SetAutoScroll;
		using TScrollingWinControl::AutoScroll;
		using TScrollingWinControl::GetHorzScrollBar;
		using TScrollingWinControl::SetHorzScrollBar;
		using TScrollingWinControl::HorzScrollBar;
		using TScrollingWinControl::GetVertScrollBar;
		using TScrollingWinControl::SetVertScrollBar;
		using TScrollingWinControl::VertScrollBar;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API TEvent<>& GetOnShow() noexcept;
		DCL_API TEvent<>& GetOnShown() noexcept;
		DCL_API TEvent<TDpi, TDpi>& GetOnBeforeDpiChange() noexcept;
		DCL_API TEvent<>& GetOnHide() noexcept;
		DCL_API TEvent<>& GetOnActivate() noexcept;
		DCL_API TEvent<>& GetOnDeactivate() noexcept;
		DCL_API TEvent<>& GetOnClose() noexcept;
		DCL_API TEvent<>& GetOnMenuStart() noexcept;
		DCL_API TEvent<>& GetOnMenuComplete() noexcept;
		DCL_API bool GetKeyPreview() const;
		DCL_API void SetKeyPreview(bool);
		__declspec(property(get = GetKeyPreview, put = SetKeyPreview)) bool KeyPreview;
		// The caption, taskbar and task switcher icon of the Runtime window. Without
		// an image the window shows the first icon resource of the executable.
		DCL_API TImageCollection GetIcon() const;
		DCL_API void SetIcon(const TImageCollection& Value);
		__declspec(property(get = GetIcon, put = SetIcon)) TImageCollection Icon;
		DCL_API explicit TForm(TConstructionKey Key);
		DCL_API void SetGeometry(const TFormGeometry& Value);
		DCL_API void RecreateHandle() override;
		DCL_API void Show(int Command = SW_SHOWNORMAL);
		DCL_API bool CloseQuery();

		TEvent<bool&>& GetOnCloseQuery() noexcept
		{
			return OnCloseQuery_;
		}

		DCL_API void Close();
		DCL_API TComponentRef<TForm> GetWindowOwnerReference() const;
		// WindowOwner and UseOwnerCommands are live host composition. The other
		// window options and default/cancel references are authored form metadata.
		DCL_API void SetWindowOwner(TComponentRef<TForm> Value);
		DCL_API bool GetShowTitleBar() const;
		DCL_API void SetShowTitleBar(bool Value);
		__declspec(property(get = GetShowTitleBar, put = SetShowTitleBar)) bool ShowTitleBar;
		DCL_API TFormBorderStyle GetBorderStyle() const;
		DCL_API void SetBorderStyle(TFormBorderStyle Value);
		DCL_API TFormPlacement GetPlacement() const;
		DCL_API void SetPlacement(TFormPlacement Value);
		DCL_API TFormStyle GetFormStyle() const;
		DCL_API void SetFormStyle(TFormStyle Value);
		__declspec(property(get = GetFormStyle, put = SetFormStyle)) TFormStyle FormStyle;
		DCL_API TBorderIcons GetBorderIcons() const;
		DCL_API void SetBorderIcons(TBorderIcons Value);
		__declspec(property(get = GetBorderIcons, put = SetBorderIcons)) TBorderIcons BorderIcons;
		DCL_API TWindowState GetWindowState() const;
		DCL_API void SetWindowState(TWindowState Value);
		__declspec(property(get = GetWindowState, put = SetWindowState)) TWindowState WindowState;
		DCL_API TTileMode GetTileMode() const;
		DCL_API void SetTileMode(TTileMode Value);
		__declspec(property(get = GetTileMode, put = SetTileMode)) TTileMode TileMode;
		DCL_API bool GetShowInTaskbar() const;
		DCL_API void SetShowInTaskbar(bool Value);
		__declspec(property(get = GetShowInTaskbar, put = SetShowInTaskbar)) bool ShowInTaskbar;
		DCL_API bool GetAlphaBlend() const;
		DCL_API void SetAlphaBlend(bool Value);
		__declspec(property(get = GetAlphaBlend, put = SetAlphaBlend)) bool AlphaBlend;
		DCL_API std::int64_t GetAlphaBlendValue() const;
		DCL_API void SetAlphaBlendValue(std::int64_t Value);
		__declspec(property(get = GetAlphaBlendValue, put = SetAlphaBlendValue)) std::int64_t AlphaBlendValue;
		DCL_API bool GetTransparentColor() const;
		DCL_API void SetTransparentColor(bool Value);
		__declspec(property(get = GetTransparentColor, put = SetTransparentColor)) bool TransparentColor;
		DCL_API TColorValue GetTransparentColorValue() const;
		DCL_API void SetTransparentColorValue(TColorValue Value);
		__declspec(property(get = GetTransparentColorValue, put = SetTransparentColorValue)) TColorValue TransparentColorValue;
		DCL_API TComponentRef<TMenuItem> GetWindowMenu() const;
		DCL_API void SetWindowMenu(TComponentRef<TMenuItem> Value);
		__declspec(property(get = GetWindowMenu, put = SetWindowMenu)) TComponentRef<TMenuItem> WindowMenu;
		DCL_API TComponentRef<TForm> GetActiveMDIChild() const;
		DCL_API std::vector<TComponentRef<TForm>> GetMDIChildren() const;
		DCL_API std::size_t GetMDIChildCount() const;
		__declspec(property(get = GetActiveMDIChild)) TComponentRef<TForm> ActiveMDIChild;
		__declspec(property(get = GetMDIChildCount)) std::size_t MDIChildCount;
		DCL_API void Cascade();
		DCL_API void Tile();
		DCL_API void ArrangeIcons();
		DCL_API void Next();
		DCL_API void Previous();
		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TFormBorderStyle BorderStyle;
		__declspec(property(get = GetPlacement, put = SetPlacement)) TFormPlacement Placement;
		DCL_API bool GetUseOwnerCommands() const;
		DCL_API void SetUseOwnerCommands(bool Value);
		DCL_API TComponentRef<TWinControl> GetConfiguredActiveControl() const;
		DCL_API TComponentRef<TWinControl> GetActiveControl() const;
		DCL_API void SetActiveControl(TComponentRef<TWinControl> Value);
		__declspec(property(get = GetActiveControl, put = SetActiveControl)) TComponentRef<TWinControl> ActiveControl;
		DCL_API TComponentRef<TButton> GetDefaultButton() const;
		DCL_API void SetDefaultButton(TComponentRef<TButton> Value);
		DCL_API TComponentRef<TButton> GetCancelButton() const;
		DCL_API void SetCancelButton(TComponentRef<TButton> Value);
		DCL_API TModalResult ShowModal(TForm& Owner, int ShowCommand = SW_SHOWNORMAL);
		DCL_API void FinishModal(TModalResult Result);
		DCL_API TComponentRef<TActionList> GetActionList() const;
		DCL_API void SetActionList(TComponentRef<TActionList> Value);
		DCL_API TComponentRef<TMainMenu> GetMainMenu() const;
		DCL_API bool GetNativePopupActive() const;
		DCL_API bool GetDialogActive() const;
		DCL_API void SetMainMenu(TComponentRef<TMainMenu> Value);
		using TIdentityClass = TForm;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool PreparePopupPoint(POINT, bool) override;
		DCL_API void NativeHandleRealized() override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;

		TForm* FormWindow() noexcept final
		{
			return this;
		}

		DCL_API virtual void ConfigureFrame(DWORD& Style, DWORD& ExStyle) const;
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API void DestroyWindowHandle(HWND Window) override;
		DCL_API LRESULT DefaultWindowMessage(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, bool Subclass) override;
		DCL_API bool DeferRestoreGeometry() override;
		DCL_API void AlignClientArea(const RECT& Remaining) override;

		virtual bool CloseCompanion()
		{
			return false;
		}

		DCL_API LRESULT DispatchWindowMessage(Detail::TWindowMessage& Event) override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API bool EraseNativeContentBackground(HDC) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		// Call when application state changes the meaning of previously queued commands.
		DCL_API void InvalidateCommandContext();

	private:
		static void DiscardCreationMenu(HWND Window, Detail::TNativeMenu& Menu) noexcept;
		bool HasDirectMainMenu() const noexcept;
		bool NeedsMainMenuAttachment(HWND Window, HMENU Menu) const noexcept;
		void InstallMainMenu(HWND Window, HMENU Menu);
		void VerifyMainMenu(HWND Window, HMENU Menu) const;
		void ReleaseMainMenu(HWND Window, Detail::TNativeMenu* Menu, bool Destroyed);
		void RefreshMainMenu();
		DCL_API void NativeWindowDestroying() override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
		friend struct Detail::TNativeFontAccess;
		friend struct Detail::TImageAccess;
		friend struct Detail::TNativeThemeAccess;
		friend struct Detail::TNativeContentAccess;
		friend struct Detail::TNativeColorConsumer;
		friend struct Detail::TCommandAccess;
		friend struct Detail::TFormMnemonicAccess;
		friend struct Detail::TFormAccess;
		friend struct Detail::TFormTestAccess;
		friend struct Detail::TNativeAccessibilityAccess;
		TComponentRef<TForm> WindowOwner_;
		TFormBorderStyle BorderStyle_ = TFormBorderStyle::Window;
		TFormPlacement Placement_ = TFormPlacement::Manual;
		TFormStyle FormStyle_ = TFormStyle::Normal;
		TBorderIcons BorderIcons_ = TBorderIcons::SystemMenu | TBorderIcons::Minimize | TBorderIcons::Maximize;
		TWindowState WindowState_ = TWindowState::Normal;
		TTileMode TileMode_ = TTileMode::Horizontal;
		bool ShowInTaskbar_ = true;
		bool AlphaBlend_ = false;
		std::int64_t AlphaBlendValue_ = 255;
		bool TransparentColor_ = false;
		TColorValue TransparentColorValue_ = TSystemColor::ControlFace;
		TComponentRef<TMenuItem> WindowMenu_{};
		bool UseOwnerCommands_ = false;
		TComponentRef<TButton> DefaultButton_, CancelButton_;
		TImageCollection Icon_;
		std::shared_ptr<Detail::TFormWindowIcons> WindowIcons_;

		struct TNativePresentation
		{
			Detail::TFormGeometryRequest* GeometryRequest = nullptr;
			std::uint64_t GeometryRequestSerial = 0;
		} NativePresentation_;

		void NotifyVisibility(bool Showing);
		void NotifyActivation(bool Active);
		std::shared_ptr<Detail::TFormEndpoint> Endpoint_;
		std::shared_ptr<Detail::TFormPresentation> Presentation_;
		TComponentRef<TActionList> ActionList_;
		TEvent<> OnMenuStart_, OnMenuComplete_;
		TEvent<bool&> OnCloseQuery_;
		TComponentRef<TMainMenu> MainMenu_;
		std::shared_ptr<Detail::TFormCommands> Commands_;
	};

	class TFloatingDockSite : public TForm
	{
	public:
		using TForm::TForm;

	protected:
		DCL_API Detail::TDockSitePolicy DockSitePolicy() const override;
		// The host needs its client's minimum from creation on, before the client docks into it.
		DCL_API TPixelSize GetContentMinimumPixelSize() const override;
	};

	enum class TPanelBevel
	{
		None,
		Lowered,
		Raised
	};

	class TPanel : public TWinControl
	{
	protected:
		DCL_API std::optional<int> GetResizeEdgeWidth() const override;
		DCL_API RECT ContentInsets() const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TPanel(TConstructionKey Key);
		DCL_API TTextAlignment GetAlignment() const;
		DCL_API void SetAlignment(TTextAlignment Value);
		__declspec(property(get = GetAlignment, put = SetAlignment)) TTextAlignment Alignment;
		DCL_API TTextLayout GetVerticalAlignment() const;
		DCL_API void SetVerticalAlignment(TTextLayout Value);
		__declspec(property(get = GetVerticalAlignment, put = SetVerticalAlignment)) TTextLayout VerticalAlignment;
		DCL_API bool GetFullRepaint() const;
		DCL_API void SetFullRepaint(bool Value);
		__declspec(property(get = GetFullRepaint, put = SetFullRepaint)) bool FullRepaint;
		DCL_API TPanelBevel GetBevelOuter() const;
		DCL_API void SetBevelOuter(TPanelBevel Value);
		DCL_API TPanelBevel GetBevelInner() const;
		DCL_API void SetBevelInner(TPanelBevel Value);
		DCL_API int GetBevelWidth() const;
		DCL_API void SetBevelWidth(int Value);
		DCL_API bool GetShowCaption() const;
		DCL_API void SetShowCaption(bool Value);
		__declspec(property(get = GetBevelOuter, put = SetBevelOuter)) TPanelBevel BevelOuter;
		__declspec(property(get = GetBevelInner, put = SetBevelInner)) TPanelBevel BevelInner;
		__declspec(property(get = GetBevelWidth, put = SetBevelWidth)) int BevelWidth;
		__declspec(property(get = GetShowCaption, put = SetShowCaption)) bool ShowCaption;

	protected:
		DCL_API TPanel(TConstructionKey Key, TNativeKind Kind);

		// Construction default of derived classes, applied before the window exists.
		void InitializeShowCaption(bool Caption) noexcept
		{
			ShowCaption_ = Caption;
		}

	public:
		using TIdentityClass = TPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API bool EraseNativeContentBackground(HDC) override;
		DCL_API void ApplyCaption(const std::wstring&) override;

	private:
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
		friend struct Detail::TNativeContentAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		TTextAlignment Alignment_ = TTextAlignment::Center;
		TTextLayout VerticalAlignment_ = TTextLayout::Center;
		TPanelBevel BevelOuter_ = TPanelBevel::None;
		TPanelBevel BevelInner_ = TPanelBevel::None;
		int BevelWidth_ = 1;
		bool ShowCaption_ = true;
		bool FullRepaint_ = true;
	};

	class TFrame : public TPanel
	{
	public:
		DCL_API explicit TFrame(TConstructionKey Key);
		using TIdentityClass = TFrame;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
	};

	class TButtonControl : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		DCL_API TEvent<>& GetOnClick() noexcept;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction>);
		DCL_API std::wstring_view GetHint() const override;
		DCL_API void SetHint(std::wstring_view) override;
		DCL_API void SetLocalHint(std::wstring_view) override;
		DCL_API bool GetWordWrap() const;
		DCL_API void SetWordWrap(bool Value);
		__declspec(property(get = GetWordWrap, put = SetWordWrap)) bool WordWrap;
		using TIdentityClass = TButtonControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API explicit TButtonControl(TConstructionKey Key, TNativeKind Kind);

		DCL_API std::wstring_view AccessibilityHint() const override;

		virtual void FinishButtonClick(TForm&, bool)
		{
		}

		virtual Detail::TButtonCheckState* ButtonCheck() noexcept
		{
			return nullptr;
		}

		virtual const Detail::TButtonCheckState* ButtonCheck() const noexcept
		{
			return nullptr;
		}

		DCL_API std::optional<TControlHint> GetHintAt(TPixelPoint Point) const override;
		DCL_API bool HintAvailable() const override;
		DCL_API virtual DWORD NativeButtonType() const;
		DCL_API virtual bool UsesActionImage() const;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API const std::wstring& EffectiveCaption() const override;
		DCL_API bool EffectiveEnabled() const override;
		DCL_API bool HasActionPresentation() const override;

	private:
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API wchar_t CaptionMnemonic() const override;
		DCL_API void ExecuteMnemonic(TWinControl&) override;

	protected:
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::TButtonAccess;
		friend struct Detail::TEditAccess;
		friend struct Detail::TPickerAccess;
		friend struct Detail::TCheckAccess;
		friend struct Detail::TCheckedItemsAccess;
		DCL_API bool HasNativePresentationWork() const noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi Dpi) override;
		TComponentRef<TAction> Action_;
		bool WordWrap_ = false;
	};

	class TButton : public TButtonControl
	{
	public:
		DCL_API explicit TButton(TConstructionKey Key);
		DCL_API TButtonStyle GetStyle() const;
		DCL_API void SetStyle(TButtonStyle Value);
		__declspec(property(get = GetStyle, put = SetStyle)) TButtonStyle Style;
		DCL_API std::wstring_view GetCommandLinkHint() const;
		DCL_API void SetCommandLinkHint(std::wstring_view Value);
		__declspec(property(get = GetCommandLinkHint, put = SetCommandLinkHint)) std::wstring_view CommandLinkHint;
		DCL_API bool GetElevationRequired() const;
		DCL_API void SetElevationRequired(bool Value);
		__declspec(property(get = GetElevationRequired, put = SetElevationRequired)) bool ElevationRequired;
		DCL_API TComponentRef<TContextMenu> GetDropDownMenu() const;
		DCL_API void SetDropDownMenu(TComponentRef<TContextMenu> Value);
		__declspec(property(get = GetDropDownMenu, put = SetDropDownMenu)) TComponentRef<TContextMenu> DropDownMenu;
		DCL_API TEvent<>& GetOnDropDownClick() noexcept;
		DCL_API TButtonModalResult GetModalResult() const;
		DCL_API void SetModalResult(TButtonModalResult Value);
		__declspec(property(get = GetModalResult, put = SetModalResult)) TButtonModalResult ModalResult;
		using TIdentityClass = TButton;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void FinishButtonClick(TForm& Form, bool Modal) override;
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend class TWinControl;
		friend struct Detail::TPopupAccess;
		friend struct Detail::TModernControlAccess;
		DCL_API std::span<const TComponentRef<TContextMenu>> DropDownMenus() const override;
		DCL_API DWORD NativeButtonType() const override;
		DCL_API bool UsesActionImage() const override;
		void Refresh();
		void ProjectNote();
		static void ProjectStyle(TComponent& Target);
		void DropDown(const RECT& Bounds);
		std::wstring CommandLinkHint_;
		bool ElevationRequired_ = false;
		TButtonStyle Style_ = TButtonStyle::PushButton;
		TComponentRef<TContextMenu> DropDownMenu_;
		TEvent<> OnDropDownClick_;
	};

	class TLabel : public TWinControl
	{
	protected:
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	public:
		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TLabel(TConstructionKey Key);
		DCL_API TTextAlignment GetAlignment() const;
		DCL_API void SetAlignment(TTextAlignment Value);
		__declspec(property(get = GetAlignment, put = SetAlignment)) TTextAlignment Alignment;
		DCL_API TTextLayout GetLayout() const;
		DCL_API void SetLayout(TTextLayout Value);
		__declspec(property(get = GetLayout, put = SetLayout)) TTextLayout Layout;
		DCL_API TEllipsisPosition GetEllipsisPosition() const;
		DCL_API void SetEllipsisPosition(TEllipsisPosition Value);
		__declspec(property(get = GetEllipsisPosition, put = SetEllipsisPosition)) TEllipsisPosition EllipsisPosition;
		DCL_API bool GetShowAccelChar() const;
		DCL_API void SetShowAccelChar(bool Value);
		__declspec(property(get = GetShowAccelChar, put = SetShowAccelChar)) bool ShowAccelChar;
		DCL_API bool GetWordWrap() const;
		DCL_API void SetWordWrap(bool Value);
		__declspec(property(get = GetWordWrap, put = SetWordWrap)) bool WordWrap;
		DCL_API bool GetAutoSize() const;
		DCL_API void SetAutoSize(bool Value);
		__declspec(property(get = GetAutoSize, put = SetAutoSize)) bool AutoSize;
		DCL_API TComponentRef<TWinControl> GetFocusControl() const;
		DCL_API void SetFocusControl(TComponentRef<TWinControl> Value);
		__declspec(property(get = GetFocusControl, put = SetFocusControl)) TComponentRef<TWinControl> FocusControl;
		DCL_API TStaticBorderStyle GetBorderStyle() const;
		DCL_API void SetBorderStyle(TStaticBorderStyle Value);
		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TStaticBorderStyle BorderStyle;
		using TIdentityClass = TLabel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

		TResizeRedraw GetResizeRedraw() const noexcept override
		{
			return { WordWrap_ || Alignment_ != TTextAlignment::Left || EllipsisPosition_ != TEllipsisPosition::None, Layout_ != TTextLayout::Top };
		}

		DCL_API std::optional<TPixelSize> MeasureAutomaticSize(int AvailableWidth) const override;
		DCL_API void NativeHandleCreated() override;
		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		DCL_API void ApplyCaption(const std::wstring& Value) override;

	private:
		DCL_API wchar_t CaptionMnemonic() const override;
		DCL_API TComponentRef<TWinControl> MnemonicTarget(std::span<const TComponentRef<TWinControl>>) const override;
		DCL_API void ExecuteMnemonic(TWinControl& Target) override;
		HWND MnemonicWindow() const;
		static void FocusControlChanged(TComponent& Target);
		TComponentRef<TWinControl> FocusControl_;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		TTextAlignment Alignment_ = TTextAlignment::Left;
		TTextLayout Layout_ = TTextLayout::Top;
		TEllipsisPosition EllipsisPosition_ = TEllipsisPosition::None;
		bool ShowAccelChar_ = true;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		UINT CaptionFlags() const;
		void PaintCaption(HDC Dc) const;
		static void ProjectAutoSize(TComponent& Target);
		bool WordWrap_ = false, AutoSize_ = false;
		static void ProjectBorder(TComponent& Target);
		TStaticBorderStyle BorderStyle_ = TStaticBorderStyle::None;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
	};

	class TScreen
	{
	public:
		DCL_API TCursor GetCursor() const;
		DCL_API void SetCursor(TCursor Value);
		__declspec(property(get = GetCursor, put = SetCursor)) TCursor Cursor;

	private:
		friend struct Detail::TNativeSession;
		TScreen(const TScreen&) = delete;
		TScreen& operator=(const TScreen&) = delete;

		explicit TScreen(Detail::TNativeSession& Session)
			: Session_(Session)
		{
		}

		Detail::TNativeSession& Session_;
	};

	class TApplication
	{
	public:
		DCL_API explicit TApplication(TUiContext& Context);
		DCL_API TColorMode GetColorMode() const;
		DCL_API void SetColorMode(TColorMode Value);
		__declspec(property(get = GetColorMode, put = SetColorMode)) TColorMode ColorMode;
		DCL_API bool IsDarkModeEnabled() const;
		DCL_API TEvent<>& GetOnColorModeChanged();
		DCL_API std::wstring_view GetTitle() const;
		DCL_API void SetTitle(std::wstring_view Value);
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring_view Title;
		DCL_API bool GetStopOnException() const;
		DCL_API void SetStopOnException(bool Value);
		__declspec(property(get = GetStopOnException, put = SetStopOnException)) bool StopOnException;
		DCL_API void Terminate();
		DCL_API bool GetHintShortCuts() const;
		DCL_API void SetHintShortCuts(bool Value);
		__declspec(property(get = GetHintShortCuts, put = SetHintShortCuts)) bool HintShortCuts;
		DCL_API int GetHintPause() const;
		DCL_API void SetHintPause(int Value);
		__declspec(property(get = GetHintPause, put = SetHintPause)) int HintPause;
		DCL_API int GetHintHidePause() const;
		DCL_API void SetHintHidePause(int Value);
		__declspec(property(get = GetHintHidePause, put = SetHintHidePause)) int HintHidePause;
		DCL_API int GetHintShortPause() const;
		DCL_API void SetHintShortPause(int Value);
		__declspec(property(get = GetHintShortPause, put = SetHintShortPause)) int HintShortPause;
		DCL_API std::wstring_view GetHint() const;
		__declspec(property(get = GetHint)) std::wstring_view Hint;
		DCL_API TEvent<>& GetOnHint();
		DCL_API TEvent<std::wstring&, bool&>& GetOnShowHint();
		DCL_API TClipboard& GetClipboard() const;
		__declspec(property(get = GetClipboard)) TClipboard& Clipboard;
		DCL_API TScreen& GetScreen() const;
		__declspec(property(get = GetScreen)) TScreen& Screen;
		DCL_API int MessageBox(std::wstring_view Text, std::wstring_view Caption, UINT Flags = MB_OK);
		DCL_API void ProcessMessages();
		DCL_API int Run(TForm& Form);
		DCL_API bool RequestHelp(std::wstring_view Keyword);
		DCL_API std::exception_ptr GetLastException() const;
		DCL_API TDeferredFailureEvent& GetOnDeferredFailure() noexcept;
		DCL_API std::optional<TDeferredFailure> GetLastDeferredFailure() const;

	private:
		TUiContext& Context_;
		std::shared_ptr<Detail::TNativeSession> Session_;
	};

	DCL_API void RegisterWindowsClasses(TClassRegistry& Registry);

} // namespace Dcl
