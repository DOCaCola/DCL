#pragma once
#include <dcl/windows_actions.hpp>
#include <filesystem>

namespace Dcl
{
	class TGestureListView;

	namespace Detail
	{
		struct TGestureControlAccess;
	}

	class TGestureBinding final : public TComponent
	{
	public:
		DCL_API explicit TGestureBinding(TConstructionKey Key);
		using TIdentityClass = TGestureBinding;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TControl> GetControl() const;
		DCL_API void SetControl(TComponentRef<TControl>);
		DCL_API int GetGestureID() const;
		DCL_API void SetGestureID(int);
		DCL_API TComponentRef<TAction> GetAction() const;
		DCL_API void SetAction(TComponentRef<TAction>);
		__declspec(property(get = GetControl, put = SetControl)) TComponentRef<TControl> Control;
		__declspec(property(get = GetAction, put = SetAction)) TComponentRef<TAction> Action;
		__declspec(property(get = GetGestureID, put = SetGestureID)) int GestureID;

	private:
		TComponentRef<TControl> Control_;
		TComponentRef<TAction> Action_;
		int Id_ = 1;
	};

	class TGestureManager final : public TComponent
	{
	public:
		DCL_API explicit TGestureManager(TConstructionKey Key);

		using TIdentityClass = TGestureManager;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TGestureDefinitions GetCustomGestures() const;
		DCL_API void SetCustomGestures(const TGestureDefinitions&);
		// Versioned UTF-8 data contains custom definitions only. Import merges by ID.
		DCL_API std::string ExportGestures() const;
		DCL_API void ImportGestures(std::string_view Utf8);
		DCL_API void ExportToFile(const std::filesystem::path& File) const;
		DCL_API void ImportFromFile(const std::filesystem::path& File);
		DCL_API int GetSensitivity() const;
		DCL_API void SetSensitivity(int);
		DCL_API TGestureBinding& AssignGesture(TControl&, int GestureID, TAction* Action = nullptr);
		DCL_API int Recognize(const TControl&, std::span<const TGesturePoint>) const;
		DCL_API bool Dispatch(TControl&, const TGestureEventInfo&);
		DCL_API bool ProcessStroke(TControl&, std::span<const TGesturePoint>);
		DCL_API static const TGestureDefinitions& StandardGestures();
		__declspec(property(get = GetCustomGestures, put = SetCustomGestures)) TGestureDefinitions CustomGestures;
		__declspec(property(get = GetSensitivity, put = SetSensitivity)) int Sensitivity;

	private:
		friend struct Detail::TGestureControlAccess;
		std::vector<TComponentRef<TGestureListView>> Lists_;
		TGestureDefinitions Definitions_;
		int Sensitivity_ = 80;

	protected:
		DCL_API void PrepareDisposal() noexcept override;
	};
} // namespace Dcl
