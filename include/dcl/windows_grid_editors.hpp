#pragma once
#include <dcl/windows_grids.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/grid_collections.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct THeaderAccess;
		struct TValueEditorAccess;
	} // namespace Detail
	enum class THeaderStyle
	{
		Buttons,
		Flat
	};
	enum class THeaderTrackState
	{
		Begin,
		Move,
		End
	};

	struct THeaderSectionArgs
	{
		int Section, Width, Order;
		THeaderTrackState TrackState = THeaderTrackState::Move;
		bool Allow = true;
	};

	struct TValueValidateArgs
	{
		TGridCoord Cell;
		std::wstring Key, Value;
		bool Allow = true;
	};

	struct TValuePickListArgs
	{
		std::wstring Key;
		TStringList Items;
	};

	struct TValueButtonArgs
	{
		std::wstring Key, Value;
	};

	template<>
	struct TEventCppType<THeaderSectionArgs>
	{
		static constexpr std::string_view Name = "Dcl::THeaderSectionArgs", Header = "dcl/windows_grid_editors.hpp";
	};

	template<>
	struct TEventCppType<TValueValidateArgs>
	{
		static constexpr std::string_view Name = "Dcl::TValueValidateArgs", Header = "dcl/windows_grid_editors.hpp";
	};

	template<>
	struct TEventCppType<TValuePickListArgs>
	{
		static constexpr std::string_view Name = "Dcl::TValuePickListArgs", Header = "dcl/windows_grid_editors.hpp";
	};

	template<>
	struct TEventCppType<TValueButtonArgs>
	{
		static constexpr std::string_view Name = "Dcl::TValueButtonArgs", Header = "dcl/windows_grid_editors.hpp";
	};

	class THeaderControl : public TWinControl
	{
	public:
		DCL_API explicit THeaderControl(TConstructionKey);
		using TIdentityClass = THeaderControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API THeaderSections GetSections() const;
		DCL_API void SetSections(const THeaderSections&);
		__declspec(property(get = GetSections, put = SetSections)) THeaderSections Sections;
		DCL_API THeaderStyle GetStyle() const;
		DCL_API void SetStyle(THeaderStyle);
		__declspec(property(get = GetStyle, put = SetStyle)) THeaderStyle Style;
		DCL_API bool GetHotTrack() const;
		DCL_API void SetHotTrack(bool);
		__declspec(property(get = GetHotTrack, put = SetHotTrack)) bool HotTrack;
		DCL_API bool GetDragReorder() const;
		DCL_API void SetDragReorder(bool);
		__declspec(property(get = GetDragReorder, put = SetDragReorder)) bool DragReorder;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList>);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TEvent<THeaderSectionArgs&>& GetOnSectionClick();
		DCL_API TEvent<THeaderSectionArgs&>& GetOnSectionResize();
		DCL_API TEvent<THeaderSectionArgs&>& GetOnSectionDrag();
		DCL_API TEvent<THeaderSectionArgs&>& GetOnSectionTrack();
		DCL_API void SetSection(std::size_t Index, const THeaderSection&);
		DCL_API void AddSection(const THeaderSection&);

	protected:
		DCL_API void NativeHandleCreated() override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::THeaderAccess;
		THeaderSections Sections_;
		THeaderStyle Style_ = THeaderStyle::Buttons;
		bool HotTrack_ = false, DragReorder_ = false, Updating_ = false;
		TComponentRef<TImageList> Images_;
		std::optional<TNativeImageView> View_;
		TEvent<THeaderSectionArgs&> Click_, Resize_, Drag_, Track_;
	};
	enum class TValueKeyOption : unsigned
	{
		Edit = 1,
		Add = 2,
		Delete = 4,
		Unique = 8
	};
	using TValueKeyOptions = unsigned;
	enum class TValueDisplayOption : unsigned
	{
		ColumnTitles = 1,
		AutoColResize = 2,
		KeyColFixed = 4
	};
	using TValueDisplayOptions = unsigned;

	constexpr TValueKeyOptions operator|(TValueKeyOption A, TValueKeyOption B)
	{
		return static_cast<unsigned>(A) | static_cast<unsigned>(B);
	}

	constexpr TValueKeyOptions operator|(TValueKeyOptions A, TValueKeyOption B)
	{
		return A | static_cast<unsigned>(B);
	}

	constexpr TValueDisplayOptions operator|(TValueDisplayOption A, TValueDisplayOption B)
	{
		return static_cast<unsigned>(A) | static_cast<unsigned>(B);
	}

	constexpr TValueDisplayOptions operator|(TValueDisplayOptions A, TValueDisplayOption B)
	{
		return A | static_cast<unsigned>(B);
	}

	class TValueListEditor : public TDrawGrid
	{
	public:
		DCL_API explicit TValueListEditor(TConstructionKey);
		using TIdentityClass = TValueListEditor;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TStringList GetStrings() const;
		DCL_API void SetStrings(const TStringList&);
		__declspec(property(get = GetStrings, put = SetStrings)) TStringList Strings;
		DCL_API TStringList GetTitleCaptions() const;
		DCL_API void SetTitleCaptions(const TStringList&);
		__declspec(property(get = GetTitleCaptions, put = SetTitleCaptions)) TStringList TitleCaptions;
		DCL_API TValueKeyOptions GetKeyOptions() const;
		DCL_API void SetKeyOptions(TValueKeyOptions);
		__declspec(property(get = GetKeyOptions, put = SetKeyOptions)) TValueKeyOptions KeyOptions;
		DCL_API TValueDisplayOptions GetDisplayOptions() const;
		DCL_API void SetDisplayOptions(TValueDisplayOptions);
		__declspec(property(get = GetDisplayOptions, put = SetDisplayOptions)) TValueDisplayOptions DisplayOptions;
		DCL_API TValueItemProps GetItemProps() const;
		DCL_API void SetItemProps(const TValueItemProps&);
		__declspec(property(get = GetItemProps, put = SetItemProps)) TValueItemProps ItemProps;
		DCL_API TEvent<TValueValidateArgs&>& GetOnValidate();
		DCL_API TEvent<TValuePickListArgs&>& GetOnGetPickList();
		DCL_API TEvent<TValueButtonArgs&>& GetOnEditButtonClick();
		DCL_API TValueItemProp GetItemProp(std::wstring_view Key) const;
		DCL_API void SetItemProp(const TValueItemProp&);

	protected:
		DCL_API std::wstring CellText(TGridCoord) const override;
		DCL_API bool CanEdit(TGridCoord) const override;
		DCL_API void StoreText(TGridCoord, const std::wstring&) override;
		DCL_API HWND CreateCellEditor(TGridCoord, const RECT&, const std::wstring&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API bool ValidateEdit(TGridCoord, std::wstring&) override;
		DCL_API void EditButton(TGridCoord) override;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TValueEditorAccess;
		void Project();
		TStringList Strings_, Titles_;
		TValueKeyOptions Keys_ = 0;
		TValueDisplayOptions Display_ = 7;
		TValueItemProps Props_;
		TEvent<TValueValidateArgs&> Validate_;
		TEvent<TValuePickListArgs&> GetPickList_;
		TEvent<TValueButtonArgs&> EditButtonClick_;
	};
} // namespace Dcl
