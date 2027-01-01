#pragma once
#include <dcl/windows_grids.hpp>
#include <dcl/windows_images.hpp>
#include <array>

namespace Dcl
{
	enum class TOutlineStyle
	{
		Text,
		PlusMinusText,
		PictureText,
		PlusMinusPictureText,
		TreeText,
		TreePictureText
	};
	enum class TOutlineGlyph
	{
		Plus,
		Minus,
		Open,
		Closed,
		Leaf
	};

	struct TOutlineNode
	{
		std::wstring Text;
		int Level;
		int Parent;
		bool Expanded;
	};

	struct TOutlineDrawArgs
	{
		int Index;
		HDC Dc;
		RECT Bounds;
		bool Selected;
	};

	template<>
	struct TEventCppType<TOutlineDrawArgs>
	{
		static constexpr std::string_view Name = "Dcl::TOutlineDrawArgs", Header = "dcl/windows_outline.hpp";
	};

	namespace Detail
	{
		struct TModernControlAccess;
	}

	class TOutline : public TDrawGrid
	{
	public:
		DCL_API explicit TOutline(TConstructionKey);
		using TIdentityClass = TOutline;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API virtual TStringList GetLines() const;
		DCL_API virtual void SetLines(const TStringList&);
		__declspec(property(get = GetLines, put = SetLines)) TStringList Lines;
		DCL_API int GetItemCount() const;
		DCL_API const TOutlineNode& GetNode(int Index) const;
		DCL_API int GetSelectedIndex() const;
		DCL_API void SetSelectedIndex(int Index);
		DCL_API std::wstring GetFullPath(int Index) const;
		DCL_API virtual void SetExpanded(int Index, bool Value);
		DCL_API void FullExpand();
		DCL_API void FullCollapse();
		DCL_API TOutlineStyle GetOutlineStyle() const;
		DCL_API void SetOutlineStyle(TOutlineStyle);
		__declspec(property(get = GetOutlineStyle, put = SetOutlineStyle)) TOutlineStyle OutlineStyle;
		DCL_API std::wstring GetItemSeparator() const;
		DCL_API void SetItemSeparator(const std::wstring&);
		__declspec(property(get = GetItemSeparator, put = SetItemSeparator)) std::wstring ItemSeparator;
		DCL_API TImageCollection GetPicture(TOutlineGlyph) const;
		DCL_API void SetPicture(TOutlineGlyph, const TImageCollection&);

		TImageCollection GetPicturePlus() const
		{
			return GetPicture(TOutlineGlyph::Plus);
		}

		void SetPicturePlus(const TImageCollection& Value)
		{
			SetPicture(TOutlineGlyph::Plus, Value);
		}

		__declspec(property(get = GetPicturePlus, put = SetPicturePlus)) TImageCollection PicturePlus;

		TImageCollection GetPictureMinus() const
		{
			return GetPicture(TOutlineGlyph::Minus);
		}

		void SetPictureMinus(const TImageCollection& Value)
		{
			SetPicture(TOutlineGlyph::Minus, Value);
		}

		__declspec(property(get = GetPictureMinus, put = SetPictureMinus)) TImageCollection PictureMinus;

		TImageCollection GetPictureOpen() const
		{
			return GetPicture(TOutlineGlyph::Open);
		}

		void SetPictureOpen(const TImageCollection& Value)
		{
			SetPicture(TOutlineGlyph::Open, Value);
		}

		__declspec(property(get = GetPictureOpen, put = SetPictureOpen)) TImageCollection PictureOpen;

		TImageCollection GetPictureClosed() const
		{
			return GetPicture(TOutlineGlyph::Closed);
		}

		void SetPictureClosed(const TImageCollection& Value)
		{
			SetPicture(TOutlineGlyph::Closed, Value);
		}

		__declspec(property(get = GetPictureClosed, put = SetPictureClosed)) TImageCollection PictureClosed;

		TImageCollection GetPictureLeaf() const
		{
			return GetPicture(TOutlineGlyph::Leaf);
		}

		void SetPictureLeaf(const TImageCollection& Value)
		{
			SetPicture(TOutlineGlyph::Leaf, Value);
		}

		__declspec(property(get = GetPictureLeaf, put = SetPictureLeaf)) TImageCollection PictureLeaf;

		TEvent<int>& GetOnExpand() noexcept
		{
			return OnExpand_;
		}

		TEvent<int>& GetOnCollapse() noexcept
		{
			return OnCollapse_;
		}

		TEvent<const TOutlineDrawArgs&>& GetOnDrawItem() noexcept
		{
			return OnDrawItem_;
		}

	protected:
		DCL_API virtual bool Branch(int) const;
		DCL_API void ReplaceNodes(std::vector<TOutlineNode>, int Selected);
		DCL_API std::wstring CellText(TGridCoord) const override;
		DCL_API void DrawCellContent(TGridDrawArgs&) override;
		DCL_API bool Input(const TCustomInput&) override;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TModernControlAccess;
		void Refresh();
		TStringList Lines_, AppliedLines_;
		void Rebuild(int Selected);
		void ExpandAll(bool);

		std::vector<TOutlineNode> Nodes_;
		std::vector<int> VisibleNodes_;
		TOutlineStyle Style_ = TOutlineStyle::TreePictureText;
		std::wstring Separator_ = L"\\";
		TImageCollection PicturePlus_, PictureMinus_, PictureOpen_, PictureClosed_, PictureLeaf_;
		static const std::array<TImageCollection TOutline::*, 5> Pictures_;
		std::array<TImageCollection, 5> ViewPictures_;
		std::array<std::optional<TNativeImageView>, 5> Views_;
		TEvent<int> OnExpand_, OnCollapse_;
		TEvent<const TOutlineDrawArgs&> OnDrawItem_;
	};
} // namespace Dcl
