#pragma once
#include <dcl/windows_buttons.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TCheckedItemsAccess;
		struct TCheckedListState;
		struct TCheckGroupState;
	} // namespace Detail

	class TCheckListBox : public TListBox
	{
	public:
		DCL_API explicit TCheckListBox(TConstructionKey);
		using TListBox::SetItems;
		DCL_API void SetItems(std::span<const std::wstring_view> Items, const TIndexSet& Selected) override;
		DCL_API void SetItems(std::span<const std::wstring_view> Items, const TIndexSet& Selected, const TIndexSet& Checked, const TIndexSet& Grayed,
			const TIndexSet& Disabled);
		DCL_API void InsertItem(std::size_t Index, std::wstring_view Label);
		DCL_API void DeleteItem(std::size_t Index);
		DCL_API void MoveItem(std::size_t From, std::size_t To);
		DCL_API TIndexSet GetCheckedIndices() const;
		DCL_API void SetCheckedIndices(const TIndexSet&);
		DCL_API TIndexSet GetGrayedIndices() const;
		DCL_API void SetGrayedIndices(const TIndexSet&);
		DCL_API TIndexSet GetDisabledIndices() const;
		DCL_API void SetDisabledIndices(const TIndexSet&);
		DCL_API bool GetAllowGrayed() const;
		DCL_API void SetAllowGrayed(bool);
		DCL_API TEvent<int>& GetOnClickCheck() noexcept;
		__declspec(property(get = GetCheckedIndices, put = SetCheckedIndices)) TIndexSet CheckedIndices;
		__declspec(property(get = GetGrayedIndices, put = SetGrayedIndices)) TIndexSet GrayedIndices;
		__declspec(property(get = GetDisabledIndices, put = SetDisabledIndices)) TIndexSet DisabledIndices;
		__declspec(property(get = GetAllowGrayed, put = SetAllowGrayed)) bool AllowGrayed;
		using TIdentityClass = TCheckListBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API DWORD AdditionalWindowStyle() const noexcept override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API LRESULT DispatchWindowMessage(Detail::TWindowMessage& Event) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		~TCheckListBox() noexcept override = default;

	private:
		friend struct Detail::TCheckedItemsAccess;
		std::shared_ptr<Detail::TCheckedListState> Checks_;
		TEvent<int> OnClickCheck_;
	};

	class TCheckGroup : public TGroupBox
	{
	public:
		DCL_API explicit TCheckGroup(TConstructionKey);
		DCL_API TStringList GetItems() const;
		DCL_API void SetItems(std::span<const std::wstring_view> Items, const TIndexSet& Checked = {}, const TIndexSet& Disabled = {});
		DCL_API void InsertItem(std::size_t Index, std::wstring_view Label);
		DCL_API void DeleteItem(std::size_t Index);
		DCL_API void MoveItem(std::size_t From, std::size_t To);
		DCL_API TIndexSet GetCheckedIndices() const;
		DCL_API void SetCheckedIndices(const TIndexSet&);
		DCL_API TIndexSet GetDisabledIndices() const;
		DCL_API void SetDisabledIndices(const TIndexSet&);
		DCL_API int GetColumns() const;
		DCL_API void SetColumns(int);
		DCL_API TEvent<int>& GetOnItemClick() noexcept;
		__declspec(property(get = GetCheckedIndices, put = SetCheckedIndices)) TIndexSet CheckedIndices;
		__declspec(property(get = GetDisabledIndices, put = SetDisabledIndices)) TIndexSet DisabledIndices;
		__declspec(property(get = GetColumns, put = SetColumns)) int Columns;
		using TIdentityClass = TCheckGroup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::shared_ptr<Detail::TRadioGroupState> ChoiceItems() const override;
		~TCheckGroup() noexcept override = default;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TCheckedItemsAccess;
		friend struct Detail::TCheckAccess;
		DCL_API void SizeNativeIntrinsic() override;
		DCL_API void ProjectNativeIntrinsic() override;
		DCL_API bool NativeIntrinsicLayoutActive() const override;
		DCL_API bool NativeIntrinsicClientDependent() const override;
		std::shared_ptr<Detail::TCheckGroupState> Group_;
		TEvent<int> OnItemClick_;
	};
} // namespace Dcl
