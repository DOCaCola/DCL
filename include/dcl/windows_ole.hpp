#pragma once
#include <dcl/windows_custom.hpp>
#include <filesystem>

namespace Dcl
{
	enum class TOleAutoActivate
	{
		Manual,
		GetFocus,
		DoubleClick
	};
	enum class TOleSizeMode
	{
		Clip,
		Center,
		Scale,
		Stretch,
		AutoSize
	};
	enum class TOleState
	{
		Empty,
		Loaded,
		Running,
		Open,
		InPlaceActive,
		UIActive
	};

	struct TOleVerb
	{
		LONG Id;
		std::wstring Name;
		DWORD Flags, Attributes;
	};

	struct TOleObjectMove
	{
		RECT Bounds;
	};

	template<>
	struct TEventCppType<TOleObjectMove>
	{
		static constexpr std::string_view Name = "Dcl::TOleObjectMove", Header = "dcl/windows_ole.hpp";
	};

	namespace Detail
	{
		struct TOleSite;
		struct TOleContent;
		struct TOleWrite;
	} // namespace Detail

	class TOleContainer : public TCustomControl
	{
	public:
		DCL_API explicit TOleContainer(TConstructionKey);
		using TIdentityClass = TOleContainer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void CreateObject(REFCLSID Class);
		DCL_API void CreateObject(std::wstring_view ClassName);
		DCL_API void CreateObjectFromFile(const std::filesystem::path&);
		DCL_API void CreateLinkToFile(const std::filesystem::path&);
		DCL_API bool InsertObjectDialog(HWND Owner = nullptr);
		DCL_API void DoVerb(LONG Verb);
		DCL_API std::vector<TOleVerb> GetVerbs() const;
		DCL_API void Close();
		DCL_API void DestroyObject();
		DCL_API void CopyToClipboard() const;
		DCL_API bool GetCanPaste() const;
		__declspec(property(get = GetCanPaste)) bool CanPaste;
		DCL_API bool Paste();
		DCL_API bool PasteSpecialDialog(HWND Owner = nullptr);
		DCL_API void SaveToFile(const std::filesystem::path&) const;
		DCL_API void LoadFromFile(const std::filesystem::path&);
		DCL_API TOleState GetState() const;
		DCL_API bool GetModified() const;
		DCL_API void SetModified(bool);
		DCL_API TOleAutoActivate GetAutoActivate() const;
		DCL_API void SetAutoActivate(TOleAutoActivate);
		DCL_API bool GetAllowInPlace() const;
		DCL_API void SetAllowInPlace(bool);
		DCL_API bool GetIconic() const;
		DCL_API void SetIconic(bool);
		DCL_API TOleSizeMode GetSizeMode() const;
		DCL_API void SetSizeMode(TOleSizeMode);
		DCL_API TBorderStyle GetBorderStyle() const;
		DCL_API void SetBorderStyle(TBorderStyle);
		DCL_API std::wstring GetObjectData() const;
		DCL_API void SetObjectData(std::wstring_view);
		DCL_API std::wstring GetLinkPath() const;
		DCL_API void SetLinkPath(std::wstring_view);
		DCL_API TEvent<>& GetOnActivate();
		DCL_API TEvent<>& GetOnDeactivate();
		DCL_API TEvent<const TOleObjectMove&>& GetOnObjectMove();
		__declspec(property(get = GetState)) TOleState State;
		__declspec(property(get = GetModified, put = SetModified)) bool Modified;
		__declspec(property(get = GetAutoActivate, put = SetAutoActivate)) TOleAutoActivate AutoActivate;
		__declspec(property(get = GetAllowInPlace, put = SetAllowInPlace)) bool AllowInPlace;
		__declspec(property(get = GetIconic, put = SetIconic)) bool Iconic;
		__declspec(property(get = GetSizeMode, put = SetSizeMode)) TOleSizeMode SizeMode;
		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;

	protected:
		DCL_API ~TOleContainer() noexcept override;
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool NativeMessage(UINT, WPARAM, LPARAM, LRESULT&) override;
		DCL_API void ReleaseInteraction() override;

	private:
		friend struct Detail::TOleWrite;
		friend struct Detail::TOleSite;
		std::unique_ptr<Detail::TOleContent> Content_;
		TOleAutoActivate Activation_ = TOleAutoActivate::DoubleClick;
		TOleSizeMode Size_ = TOleSizeMode::Clip;
		TBorderStyle Border_ = TBorderStyle::Single;
		bool InPlace_ = true, Iconic_ = false;
		TEvent<> Activate_, Deactivate_;
		TEvent<const TOleObjectMove&> Move_;
		void Replace(std::unique_ptr<Detail::TOleContent>);
		void Replace(std::unique_ptr<Detail::TOleContent>, bool AsIcon, HGLOBAL Picture);
		void RefreshExtent();
		RECT ObjectRect() const;
	};
} // namespace Dcl
