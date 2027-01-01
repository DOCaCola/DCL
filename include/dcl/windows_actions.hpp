#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <dcl/windows_images.hpp>
#include <optional>

namespace Dcl
{
	class TActionList;

	namespace Detail
	{
		struct TActionBandAccess;
		struct TActionConsumerLink;
		struct TCommandLinkAccess;
		struct TActionMembership;
		struct TPreparedCommandInvalidation;
		struct TCommandAccess;
		struct TCommandTestAccess;
	}

	using TActionId = std::uint16_t;

	struct TShortcut
	{
		std::uint16_t Key;
		bool Control = false, Shift = false, Alt = false;
		bool operator==(const TShortcut&) const = default;
	};

	template<>
	struct TEventCppType<TShortcut>
	{
		static constexpr std::string_view Name = "Dcl::TShortcut", Header = "dcl/windows_actions.hpp";
	};

	template<>
	struct TEventCppType<TAction>
	{
		static constexpr std::string_view Name = "Dcl::TAction", Header = "dcl/windows_actions.hpp";
	};

	class TAction : public TComponent
	{
	public:
		DCL_API explicit TAction(TConstructionKey Key);
		DCL_API TActionId GetActionId() const;
		DCL_API std::wstring_view GetCaption() const;
		DCL_API void SetCaption(std::wstring_view Value);
		DCL_API std::wstring_view GetCategory() const;
		DCL_API void SetCategory(std::wstring_view Value);
		__declspec(property(get = GetCategory, put = SetCategory)) std::wstring_view Category;
		DCL_API std::wstring_view GetHint() const;
		DCL_API void SetHint(std::wstring_view Value);
		DCL_API std::optional<TShortcut> GetShortcut() const;
		DCL_API void SetShortcut(std::optional<TShortcut> Value);
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		DCL_API bool GetEnabled() const;
		DCL_API void SetEnabled(bool Value);
		DCL_API std::int64_t GetGroupIndex() const;
		DCL_API void SetGroupIndex(std::int64_t Value);
		__declspec(property(get = GetGroupIndex, put = SetGroupIndex)) std::int64_t GroupIndex;
		DCL_API bool GetAutoCheck() const;
		DCL_API void SetAutoCheck(bool Value);
		__declspec(property(get = GetAutoCheck, put = SetAutoCheck)) bool AutoCheck;
		DCL_API bool GetChecked() const;
		DCL_API void SetChecked(bool Value);
		DCL_API TEvent<>& GetOnExecute() noexcept;
		DCL_API TEvent<>& GetOnUpdate() noexcept;
		DCL_API TComponentRef<TActionList> GetActionList() const;
		DCL_API TComponentRef<TComponent> GetActionComponent() const;
		__declspec(property(get = GetActionComponent)) TComponentRef<TComponent> ActionComponent;
		DCL_API bool Execute();
		DCL_API void Update();
		using TIdentityClass = TAction;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		__declspec(property(get = GetCaption, put = SetCaption)) std::wstring_view Caption;
		__declspec(property(get = GetHint, put = SetHint)) std::wstring_view Hint;
		__declspec(property(get = GetEnabled, put = SetEnabled)) bool Enabled;
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;

	protected:
		DCL_API ~TAction() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		friend struct Detail::TActionBandAccess;
		friend class TActionList;
		friend struct Detail::TCommandLinkAccess;
		Detail::TActionConsumerLink* Consumers_ = nullptr;
		friend class TButtonControl;
		friend struct Detail::TCommandAccess;
		void UpdateRequest(const std::function<bool()>& Current);
		DCL_API void Changed(const Detail::TPreparedCommandInvalidation&) noexcept;
		TActionId Id_ = 0;
		TComponentRef<TActionList> List_;
		TComponentRef<TComponent> ActionComponent_;
		std::wstring Category_;
		std::wstring Caption_ = L"", Hint_ = L"";
		std::optional<TShortcut> Shortcut_;
		std::int64_t GroupIndex_ = 0;
		int ImageIndex_ = -1;
		bool Enabled_ = true, Checked_ = false, AutoCheck_ = false, Executing_ = false, Updating_ = false;
		TEvent<> OnExecute_, OnUpdate_;
	};

	class TActionList : public TComponent
	{
	public:
		DCL_API explicit TActionList(TConstructionKey Key);
		DCL_API TAction& Add();
		DCL_API std::size_t GetActionCount() const;
		DCL_API TAction& GetAction(std::size_t Index) const;
		DCL_API TComponentRef<TAction> Find(TActionId Id) const;
		DCL_API bool Execute(TActionId Id);
		DCL_API void Update();
		DCL_API void Invalidate();
		DCL_API void RebuildAccelerators();
		// Module lists have no single form or accelerator table. Both getters return empty for them.
		DCL_API HACCEL GetAcceleratorHandle() const;
		DCL_API TComponentRef<TForm> GetForm() const;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		using TIdentityClass = TActionList;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TActionList() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent& Component) override;
		DCL_API void PrepareOwnedComponentRemoval(TComponent& Component) override;
		DCL_API void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components) override;
		DCL_API void OwnedComponentAdded(TComponent& Component) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent& Component) noexcept override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API virtual bool BeforeExecute(TActionId Id);

		virtual std::unique_ptr<TPreparedPropertyWrite> PrepareClientImageIndices(TComponentRef<TImageList>, Detail::TImageSourceChange*)
		{
			return {};
		}

	private:
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		friend struct Detail::TButtonAccess;
		friend struct Detail::TSpeedButtonState;
		friend struct Detail::TCommandAccess;
		friend class TAction;
		friend class TForm;
		friend struct Detail::TCommandTestAccess;
		friend struct Detail::TBarAccess;
		DCL_API bool ExecuteRequest(TActionId Id, bool Current, const std::shared_ptr<Detail::TFormCommands>& Origin, std::uint64_t Epoch,
			const std::function<bool()>& Valid, const std::function<bool()>& Operation, bool RequireEpoch = true,
			TComponentRef<TComponent> Source = {});
		DCL_API void Changed(const Detail::TPreparedCommandInvalidation&) noexcept;
		std::vector<TComponentRef<TAction>> Actions_ = std::vector<TComponentRef<TAction>>(0);
		std::unique_ptr<Detail::TActionMembership> Membership_;
		std::uint32_t NextId_ = 0x1000;
		std::uint64_t RequestSerial_ = 0;
		bool Updating_ = false;
		TComponentRef<TForm> Form_;
		TComponentRef<TImageList> Images_;
	};
}
