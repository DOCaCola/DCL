namespace Detail
{
	struct TButtonContent : std::enable_shared_from_this<TButtonContent>
	{
		explicit TButtonContent(TControl& Owner)
			: Self(Owner)
		{
		}

		TPropertyReceiver<TControl> Self;
		TComponentRef<TImageList> Images;
		int Index = -1, Margin = -1, Spacing = 4;
		TButtonLayout Layout = TButtonLayout::Left;
		std::uint64_t Revision = 0;
		TNativeThemeLease Theme;
		std::optional<TNativeImageView> StockImage;
		TBitButtonKind StockKind = TBitButtonKind::Custom;
		std::optional<TNativeImageView> SourceImage;
		TComponentRef<TImageList> PaintedImages;
		std::uint64_t PaintedRevision = 0;
		void Paint(HDC, RECT, TDpi, TComponentRef<TAction>, std::wstring_view, int State, bool Flat, bool Focus, bool HidePrefix, bool WordWrap,
			TBitButtonKind Kind = TBitButtonKind::Custom);
		void DropImages();
		void Redraw();
		struct TWrite;
		template<class Button>
		static std::vector<TPropertyDescriptor> Properties();
		static void ValidateGraph(const TComponentGraphNode&, const TComponentGraphView&);
		std::shared_ptr<TPreparedImageClient> PrepareRemap(TImageSourceChange&, std::shared_ptr<TPreparedImageClient> = {});
		void Set(TComponentRef<TImageList>, int, TButtonLayout, int, int);
	};
} // namespace Detail
