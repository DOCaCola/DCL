namespace Detail
{
	struct TPopupStamp
	{
		TComponentRef<TWinControl> Source;
		TComponentRef<TControl> Provider;
		HWND Window = nullptr;
		std::uint64_t Native = 0, Generation = 0, ProviderGeneration = 0, Meaning = 0, Input = 0;
		std::shared_ptr<TMenuState> Menu;
		TComponentRef<TControl> Region;
		std::uint64_t RegionParent = 0, RegionInput = 0, RegionPopup = 0;
	};

	struct TPopupMessageFrame
	{
		TNativeSession& Session;
		const TPopupStamp* Previous;
		const MSG* PreviousMessage;
		DCL_API TPopupMessageFrame(TNativeSession& Session, const TPopupStamp& Stamp, const MSG& Message);
		DCL_API ~TPopupMessageFrame();
	};

	struct TMenuActionScope
	{
		const TActionList* FormActions;
		const TComponent* Menu = nullptr;
		const TForm* Form = nullptr;
		const TControl* Moving = nullptr;
		TWinControl* Parent = nullptr;

		bool Includes(const TActionList* Actions) const;
	};

	struct TPopupAccess
	{
		static TPopupConsumer Consumer(TControl&);
		static TPopupConsumer Consumer(TToolBarButton&);
		struct TToolbarWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareToolbar(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void ValidateToolbar(TToolBarButton&, TComponentRef<TContextMenu>);
		static void PublishToolbar(TToolBarButton&, TComponentRef<TContextMenu>, const std::shared_ptr<const TPopupConsumers>& Removed,
			const std::shared_ptr<const TPopupConsumers>& Added) noexcept;
		struct TControlWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareControl(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareButtonDropDown(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static bool OtherSlotUses(TControl&, const TComponentRef<TContextMenu>& Slot);
		static void SetControlMenu(TControl&, TComponentRef<TContextMenu>& Slot, TComponentRef<TContextMenu> Value);
		static void ValidateControl(TControl&, TComponentRef<TContextMenu>);
		static void PublishControl(TControl&, TComponentRef<TContextMenu>& Slot, TComponentRef<TContextMenu>,
			const std::shared_ptr<const TPopupConsumers>& Removed, const std::shared_ptr<const TPopupConsumers>& Added) noexcept;
		DCL_API static void Register(TContextMenu&);
		DCL_API static TForm* Root(const TPopupConsumer&, const TControl* Override = nullptr, TWinControl* Parent = nullptr);
		DCL_API static TForm* Root(TControl&, const TControl* Override = nullptr, TWinControl* Parent = nullptr);
		DCL_API static void Validate(TContextMenu&, const TPopupConsumer&);
		DCL_API static void Validate(TContextMenu&, TControl&);
		DCL_API static void ValidateParent(TControl&, TWinControl*);
		DCL_API static void ValidateRootConfiguration(TForm&, TForm*, bool);
		DCL_API static void ValidateActions(TForm&, TActionList*);
		DCL_API static void ValidateAction(TMenuItem&, TComponentRef<TAction>);
		DCL_API static void ValidateAddition(const TMenuState&, TMenuItem&);
		DCL_API static std::shared_ptr<const TPopupConsumers> PrepareMeaning(const std::shared_ptr<TMenuState>&);
		DCL_API static void PublishMeaning(const std::shared_ptr<const TPopupConsumers>&) noexcept;
		DCL_API static void Set(TControl&, TComponentRef<TContextMenu>);
		DCL_API static void Set(TToolBarButton&, TComponentRef<TContextMenu>);
		DCL_API static void ConsumerDisposed(TControl&) noexcept;
		static void ConsumerDisposed(TToolBarButton&) noexcept;
		DCL_API static void PopupDisposed(TContextMenu&);
		DCL_API static TWinControl* Source(HWND);
		DCL_API static TControl* Provider(TControl&);
		DCL_API static TWinControl* LogicalSource(TWinControl&);
		DCL_API static std::uint64_t InputGeneration(TWinControl&);
		DCL_API static POINT Anchor(TWinControl&);
		static TComponentRef<TControl> GraphicRegion(TWinControl&, LPARAM);
		DCL_API static TPopupStamp Capture(const MSG&);
		DCL_API static bool Stale(const TPopupStamp&);

		struct TRequest
		{
			DCL_API bool Message(TWinControl&, HWND, WPARAM, LPARAM);
			DCL_API ~TRequest();

		private:
			TComponentRef<TControl> Forwarding;
		};

		DCL_API static void Purge(TWinControl&);
	};
}
