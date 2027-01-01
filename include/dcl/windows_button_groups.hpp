#pragma once
#include <dcl/windows_actions.hpp>
#include <dcl/windows_custom.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TButtonListAccess;
		struct TButtonItemLink;
		class TButtonListPeer;
		struct TButtonListParts;
	} // namespace Detail
	class TButtonItem;
	class TButtonCategory;
	class TCustomButtonList;
	enum class TButtonFlow
	{
		Vertical,
		Horizontal
	};
	enum class TButtonGroupOption : unsigned
	{
		AllowReorder = 1,
		FullSize = 2,
		GroupStyle = 4,
		ShowCaptions = 8
	};
	enum class TCategoryButtonOption : unsigned
	{
		AllowReorder = 1,
		AllowCopyingButtons = 2,
		FullSize = 4,
		GradientFill = 8,
		ShowCaptions = 16,
		VerticalCategoryCaptions = 32,
		BoldCaptions = 64,
		UsePlusMinus = 128,
		CaptionOnlyBorder = 256
	};

	constexpr bool HasButtonOption(unsigned Flags, TButtonGroupOption Option) noexcept
	{
		return (Flags & static_cast<unsigned>(Option)) != 0;
	}

	constexpr bool HasButtonOption(unsigned Flags, TCategoryButtonOption Option) noexcept
	{
		return (Flags & static_cast<unsigned>(Option)) != 0;
	}

	constexpr unsigned operator|(unsigned Flags, TButtonGroupOption Flag) noexcept
	{
		return Flags | static_cast<unsigned>(Flag);
	}

	constexpr unsigned operator|(TButtonGroupOption Left, TButtonGroupOption Right) noexcept
	{
		return static_cast<unsigned>(Left) | Right;
	}

	constexpr unsigned operator|(unsigned Flags, TCategoryButtonOption Flag) noexcept
	{
		return Flags | static_cast<unsigned>(Flag);
	}

	constexpr unsigned operator|(TCategoryButtonOption Left, TCategoryButtonOption Right) noexcept
	{
		return static_cast<unsigned>(Left) | Right;
	}

	template<>
	struct TEventCppType<TButtonItem>
	{
		static constexpr std::string_view Name = "Dcl::TButtonItem", Header = "dcl/windows_button_groups.hpp";
	};

	template<>
	struct TEventCppType<TButtonCategory>
	{
		static constexpr std::string_view Name = "Dcl::TButtonCategory", Header = "dcl/windows_button_groups.hpp";
	};

	class TButtonItem : public TComponent
	{
	public:
		DCL_API explicit TButtonItem(TConstructionKey);
		using TIdentityClass = TButtonItem;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetCaption() const;
		DCL_API void SetCaption(std::wstring_view Value);
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction> Value);
		__declspec(property(get = GetAction, put = SetAction)) TComponentRef<TAction> Action;
		DCL_API std::wstring_view EffectiveCaption() const;
		DCL_API int EffectiveImageIndex() const;
		DCL_API bool CanExecute() const;

	protected:
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		std::wstring Caption_;
		int ImageIndex_ = -1;
		TComponentRef<TAction> Action_;
		std::shared_ptr<Detail::TButtonItemLink> Link_;
		friend struct Detail::TButtonListAccess;
	};

	struct TButtonHotArgs
	{
		TComponentRef<TButtonItem> Previous, Current;
	};

	template<>
	struct TEventCppType<TButtonHotArgs>
	{
		static constexpr std::string_view Name = "Dcl::TButtonHotArgs", Header = "dcl/windows_button_groups.hpp";
	};

	class TButtonCategory : public TComponent
	{
	public:
		DCL_API explicit TButtonCategory(TConstructionKey);
		using TIdentityClass = TButtonCategory;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetCaption() const;
		DCL_API void SetCaption(std::wstring_view Value);
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		DCL_API bool GetCollapsed() const;
		DCL_API void SetCollapsed(bool Value);
		__declspec(property(get = GetCollapsed, put = SetCollapsed)) bool Collapsed;

		std::size_t GetItemCount() const
		{
			return GetComponentCount();
		}

		DCL_API TButtonItem& AddItem();
		DCL_API TButtonItem& GetItem(std::size_t) const;
		DCL_API void MoveItem(std::size_t From, std::size_t To);

	protected:
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent&) noexcept override;

	private:
		friend class TCategoryButtons;
		DCL_API void MoveHere(TButtonItem& Item, std::size_t Position);
		DCL_API void CopyHere(const TButtonItem& Item, std::size_t Position);
		std::wstring Caption_;
		bool Collapsed_ = false;
		friend struct Detail::TButtonListAccess;
	};

	class TCustomButtonList : public TCustomControl
	{
	public:
		using TIdentityClass = TCustomButtonList;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API int GetButtonWidth() const;
		DCL_API void SetButtonWidth(int Value);
		__declspec(property(get = GetButtonWidth, put = SetButtonWidth)) int ButtonWidth;
		DCL_API int GetButtonHeight() const;
		DCL_API void SetButtonHeight(int Value);
		__declspec(property(get = GetButtonHeight, put = SetButtonHeight)) int ButtonHeight;
		DCL_API int GetBorderWidth() const;
		DCL_API void SetBorderWidth(int Value);
		__declspec(property(get = GetBorderWidth, put = SetBorderWidth)) int BorderWidth;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TComponentRef<TButtonItem> GetSelectedItem() const;
		DCL_API TComponentRef<TComponent> GetHotItem() const;
		DCL_API RECT GetEntryRect(const TComponent& Entry) const;

	protected:
		DCL_API explicit TCustomButtonList(TConstructionKey Key, unsigned Options);
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void CancelInteraction() override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent&) noexcept override;

		bool IsHeader(const TComponent& Entry) const
		{
			return HasCategories() && Entry.GetOwner() == this;
		}

		DCL_API void FocusEntry(TComponent& Entry);
		DCL_API bool ActivateButton(TButtonItem& Button, bool Select);
		virtual void ActivateEntry(TComponent& Entry) = 0;
		virtual void HotButtonChanged(TButtonItem* Previous, TButtonItem* Current) = 0;
		virtual void DropEntry(TComponent& Start, TComponent& Target, bool Copy) = 0;
		virtual bool HasCategories() const noexcept = 0;
		unsigned Options_;
		TButtonFlow Flow_ = TButtonFlow::Vertical;

	private:
		friend class Detail::TButtonListPeer;

		struct TCell
		{
			TComponent* Entry;
			RECT Bounds;
		};

		friend struct Detail::TButtonListParts;
		struct TLayout;
		TComponent* EntryAt(POINT) const;
		DCL_API void Activate(TComponent& Entry);
		void SetHotEntry(TComponentRef<TComponent> Entry);
		void Scroll(int Position);
		int Width_ = 24, Height_ = 24, Border_ = 0, Offset_ = 0;
		TComponentRef<TImageList> Images_;
		TComponentRef<TComponent> Hot_, Focused_, Pressed_;
		TComponentRef<TButtonItem> Selected_;
		TPixelPoint Down_{};
		friend struct Detail::TButtonListAccess;
	};

	class TButtonGroup : public TCustomButtonList
	{
	public:
		DCL_API explicit TButtonGroup(TConstructionKey);
		using TIdentityClass = TButtonGroup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API unsigned GetOptions() const;
		DCL_API void SetOptions(unsigned Value);
		__declspec(property(get = GetOptions, put = SetOptions)) unsigned Options;

		std::size_t GetItemCount() const
		{
			return GetComponentCount();
		}

		DCL_API TButtonItem& AddItem();
		DCL_API TButtonItem& GetItem(std::size_t) const;
		DCL_API void MoveItem(std::size_t From, std::size_t To);
		DCL_API TEvent<int>& GetOnButtonClicked();

		TEvent<int>& GetOnHotButton() noexcept
		{
			return HotButton_;
		}

		TEvent<int, int>& GetOnReorderButton() noexcept
		{
			return ReorderButton_;
		}

	protected:
		DCL_API void ActivateEntry(TComponent& Entry) override;
		DCL_API void HotButtonChanged(TButtonItem* Previous, TButtonItem* Current) override;
		DCL_API void DropEntry(TComponent& Start, TComponent& Target, bool Copy) override;

		bool HasCategories() const noexcept override
		{
			return false;
		}

		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		TEvent<int> Click_;
		TEvent<int> HotButton_;
		TEvent<int, int> ReorderButton_;
		friend struct Detail::TButtonListAccess;
	};

	class TCategoryButtons : public TCustomButtonList
	{
	public:
		DCL_API explicit TCategoryButtons(TConstructionKey);
		using TIdentityClass = TCategoryButtons;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API unsigned GetButtonOptions() const;
		DCL_API void SetButtonOptions(unsigned Value);
		__declspec(property(get = GetButtonOptions, put = SetButtonOptions)) unsigned ButtonOptions;
		DCL_API TButtonFlow GetButtonFlow() const;
		DCL_API void SetButtonFlow(TButtonFlow Value);
		__declspec(property(get = GetButtonFlow, put = SetButtonFlow)) TButtonFlow ButtonFlow;

		std::size_t GetCategoryCount() const
		{
			return GetComponentCount();
		}

		DCL_API TButtonCategory& AddCategory();
		DCL_API TButtonCategory& GetCategory(std::size_t) const;
		DCL_API void MoveCategory(std::size_t From, std::size_t To);
		DCL_API TEvent<TButtonItem&>& GetOnButtonClicked();
		DCL_API TEvent<TButtonCategory&, bool>& GetOnCategoryCollapse();

		TEvent<const TButtonHotArgs&>& GetOnHotButton() noexcept
		{
			return HotButton_;
		}

		TEvent<TButtonCategory&>& GetOnCategoryClicked() noexcept
		{
			return CategoryClicked_;
		}

		TEvent<TButtonItem&, TButtonCategory&, TButtonCategory&>& GetOnReorderButton() noexcept
		{
			return ReorderButton_;
		}

		TEvent<TButtonCategory&, TButtonCategory&>& GetOnReorderCategory() noexcept
		{
			return ReorderCategory_;
		}

	protected:
		DCL_API void ActivateEntry(TComponent& Entry) override;
		DCL_API void HotButtonChanged(TButtonItem* Previous, TButtonItem* Current) override;
		DCL_API void DropEntry(TComponent& Start, TComponent& Target, bool Copy) override;

		bool HasCategories() const noexcept override
		{
			return true;
		}

		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		TEvent<TButtonItem&> Click_;
		TEvent<TButtonCategory&, bool> Collapse_;
		TEvent<const TButtonHotArgs&> HotButton_;
		TEvent<TButtonCategory&> CategoryClicked_;
		TEvent<TButtonItem&, TButtonCategory&, TButtonCategory&> ReorderButton_;
		TEvent<TButtonCategory&, TButtonCategory&> ReorderCategory_;
		friend struct Detail::TButtonListAccess;
	};
} // namespace Dcl
