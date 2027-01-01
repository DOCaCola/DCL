#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_custom.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TSplitterState;
		struct TSplitterIndicator;
		struct TSplitterAccess;
		struct TModernControlAccess;
	}
	enum class TResizeStyle
	{
		None,
		Line,
		Update,
		Pattern
	};

	class TSplitter : public TCustomControl
	{
	public:
		DCL_API explicit TSplitter(TConstructionKey Key);
		DCL_API void SetPanes(TComponentRef<TControl> Edge, TComponentRef<TControl> Client);
		DCL_API void SetEdgePane(TComponentRef<TControl> Edge);
		DCL_API void SetClientPane(TComponentRef<TControl> Client);
		DCL_API TComponentRef<TControl> GetEdgePane() const;
		DCL_API TComponentRef<TControl> GetClientPane() const;
		DCL_API TResizeStyle GetResizeStyle() const;
		DCL_API void SetResizeStyle(TResizeStyle Value);
		__declspec(property(get = GetResizeStyle, put = SetResizeStyle)) TResizeStyle ResizeStyle;
		DCL_API bool GetIsResizing() const;
		DCL_API std::optional<int> GetProposedExtent() const;
		DCL_API void CancelResize();

		TEvent<int&, bool&>& GetOnCanResize() noexcept
		{
			return OnCanResize_;
		}

		DCL_API TEvent<>& GetOnMoved() noexcept;
		using TIdentityClass = TSplitter;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API ~TSplitter() noexcept override;
		DCL_API virtual void BeginResize();
		DCL_API virtual void ApplyExtent(int ProposedExtent);
		DCL_API bool Input(const TCustomInput& Value) override;
		DCL_API void Paint(HDC BorrowedDc, const RECT& UpdateRect) override;
		DCL_API std::optional<TThemeElement> GetThemeElement() const override;
		DCL_API int GetThemeState() const override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API HCURSOR GetClientCursor() const override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;
		DCL_API void ValidateAlign(TAlign Value) const override;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API void ApplyCaption(const std::wstring&) override;

	private:
		friend struct Detail::TSplitterAccess;
		friend struct Detail::TLayoutTestAccess;
		std::shared_ptr<Detail::TSplitterState> Split_;
		TEvent<int&, bool&> OnCanResize_;
		TEvent<> OnMoved_;
		TResizeStyle ResizeStyle_ = TResizeStyle::Line;
	};
}

namespace Dcl
{
	enum class TSplitOrientation
	{
		Horizontal,
		Vertical
	};
	enum class TFixedPanel
	{
		None,
		Panel1,
		Panel2
	};

	struct TSplitterMovingArgs
	{
		int Distance;
		bool Cancel = false;
	};

	template<>
	struct TEventCppType<TSplitterMovingArgs>
	{
		static constexpr std::string_view Name = "Dcl::TSplitterMovingArgs", Header = "dcl/windows_layout.hpp";
	};

	class TSplitContainer : public TCustomControl
	{
	public:
		DCL_API explicit TSplitContainer(TConstructionKey Key);
		using TIdentityClass = TSplitContainer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TPanel& GetPanel1() const;
		DCL_API TPanel& GetPanel2() const;
		__declspec(property(get = GetPanel1)) TPanel& Panel1;
		__declspec(property(get = GetPanel2)) TPanel& Panel2;
		DCL_API TSplitOrientation GetOrientation() const;
		DCL_API void SetOrientation(TSplitOrientation Value);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TSplitOrientation Orientation;
		DCL_API int GetSplitterDistance() const;
		DCL_API void SetSplitterDistance(int Value);
		__declspec(property(get = GetSplitterDistance, put = SetSplitterDistance)) int SplitterDistance;
		DCL_API int GetSplitterWidth() const;
		DCL_API void SetSplitterWidth(int Value);
		__declspec(property(get = GetSplitterWidth, put = SetSplitterWidth)) int SplitterWidth;
		DCL_API TFixedPanel GetFixedPanel() const;
		DCL_API void SetFixedPanel(TFixedPanel Value);
		__declspec(property(get = GetFixedPanel, put = SetFixedPanel)) TFixedPanel FixedPanel;
		DCL_API int GetPanel1MinSize() const;
		DCL_API void SetPanel1MinSize(int Value);
		__declspec(property(get = GetPanel1MinSize, put = SetPanel1MinSize)) int Panel1MinSize;
		DCL_API int GetPanel2MinSize() const;
		DCL_API void SetPanel2MinSize(int Value);
		__declspec(property(get = GetPanel2MinSize, put = SetPanel2MinSize)) int Panel2MinSize;
		DCL_API bool GetPanel1Collapsed() const;
		DCL_API void SetPanel1Collapsed(bool Value);
		__declspec(property(get = GetPanel1Collapsed, put = SetPanel1Collapsed)) bool Panel1Collapsed;
		DCL_API bool GetPanel2Collapsed() const;
		DCL_API void SetPanel2Collapsed(bool Value);
		__declspec(property(get = GetPanel2Collapsed, put = SetPanel2Collapsed)) bool Panel2Collapsed;
		DCL_API bool GetIsSplitterFixed() const;
		DCL_API void SetIsSplitterFixed(bool Value);
		__declspec(property(get = GetIsSplitterFixed, put = SetIsSplitterFixed)) bool IsSplitterFixed;

		TEvent<TSplitterMovingArgs&>& GetOnSplitterMoving() noexcept
		{
			return Moving_;
		}

		TEvent<int>& GetOnSplitterMoved() noexcept
		{
			return Moved_;
		}

	protected:
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void ValidateChildParent(const TControl& Child, TWinControl* Parent) const override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API HCURSOR GetClientCursor() const override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void CancelInteraction() override;
		DCL_API void ReleaseInteraction() override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API void PrepareOwnedComponentRemoval(TComponent&) override;
		DCL_API bool PresentsChild(const TWinControl& Child) const override;
		DCL_API bool EffectiveTabStop() const override;

	private:
		friend struct Detail::TLayoutAccess;
		friend struct Detail::TModernControlAccess;
		void Refresh();
		enum class TCollapsedPanel
		{
			None,
			First,
			Second
		};
		TCollapsedPanel Collapsed_ = TCollapsedPanel::None;

		bool Collapsed() const
		{
			return Collapsed_ != TCollapsedPanel::None;
		}

		TCollapsedPanel WithCollapse(TCollapsedPanel Panel, bool Value) const;
		void SetCollapsed(TCollapsedPanel Panel, bool Value);
		static void ProjectCollapse(TComponent& Owner);
		int ResolveDistance(int Available) const;
		std::pair<std::optional<RECT>, std::optional<RECT>> ArrangePanels(RECT Area, TDpi Dpi, bool Measure);
		int PlaceDivider(int Available, bool Measure);
		void PreviewDistance(int Value);
		void CommitPreview();
		RECT DividerBounds() const;
		bool DividerAt(TPixelPoint Point) const;
		void Relayout();
		TSplitOrientation Orientation_ = TSplitOrientation::Vertical;
		int SplitterDistance_ = 50;
		int SplitterWidth_ = 4;
		TFixedPanel FixedPanel_ = TFixedPanel::None;
		int Panel1MinSize_ = 25;
		int Panel2MinSize_ = 25;
		bool IsSplitterFixed_ = false;
		std::optional<int> Basis_;
		int BasisDistance_ = 50;
		int Available_ = 0, Current_ = 50;
		std::optional<int> GrabOffset_, Preview_;
		std::shared_ptr<Detail::TSplitterIndicator> Indicator_;
		TEvent<TSplitterMovingArgs&> Moving_;
		TEvent<int> Moved_;
	};
}
