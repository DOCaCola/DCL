namespace Detail
{
	struct TImageDialogPreviewState
	{
		struct TFrame
		{
			TNativeImageView View;
			TImageProjectionInfo Info;

			explicit TFrame(const TNativeImageView& Native)
				: View(Native)
				, Info(TImageAccess::Describe(View, 0))
			{
			}
		};

		TComponentPtr<TImageList> Images;
		std::array<std::optional<TFrame>, 4> Frames;
		static constexpr std::array<unsigned, 4> Dpis{ 96, 120, 144, 192 };
	};

	namespace
	{
		std::shared_ptr<const TImageDialogPreviewState> PrepareImageDialogPreview(
			TUiContext& Ui, const TImageAsset& Asset, TPixelSize Source, TLogicalSize Display, TImageColorDepth Depth)
		{
			auto Result = std::make_shared<TImageDialogPreviewState>();
			Result->Images = MakeComponent<TImageList>(TConstructionContext(Ui), Source, Depth, Display);
			Result->Images->SetImages(TImageCollection(std::span(&Asset, 1)));
			for (std::size_t I = 0; I < Result->Frames.size(); ++I)
				Result->Frames[I].emplace(Result->Images->AcquireNativeView(TDpi(Result->Dpis[I])));
			return Result;
		}

		class TImageVariantPreview final : public TCustomControl
		{
		public:
			TImageVariantPreview(TConstructionKey Key, std::size_t Operand)
				: TCustomControl(Key)
				, Operand_(Operand)
			{
			}

			void SetProjection(std::shared_ptr<const TImageDialogPreviewState> State)
			{
				State_ = std::move(State);
				if (HandleAllocated())
					Invalidate();
			}

			void ClearProjection() noexcept
			{
				State_.reset();
			}

		protected:
			void Paint(HDC Dc, const RECT&) override
			{
				const auto State = State_;
				RECT Bounds{};
				ImageResult(GetClientRect(GetHandle(), &Bounds) != FALSE, "GetClientRect image preview failed.");
				const auto Step = std::max(1, LogicalToPixels(TLogicalSize{ 8, 8 }, *GetWindowDpi()).Width);
				for (int Y = 0; Y < Bounds.bottom; Y += Step)
					for (int X = 0; X < Bounds.right; X += Step)
					{
						RECT Cell{ X, Y, std::min<LONG>(X + Step, Bounds.right), std::min<LONG>(Y + Step, Bounds.bottom) };
						if (!FillRect(Dc, &Cell, ::Dcl::SystemColorBrush(((X / Step + Y / Step) & 1) ? COLOR_BTNFACE : COLOR_WINDOW)))
							ImageResult(false, "FillRect image preview background failed.");
					}
				if (State)
				{
					const auto& Frame = *State->Frames[Operand_];
					const auto Pixels = Frame.View.GetPixelSize();
					if (!ImageList_Draw(
							Frame.View.GetHandle(), 0, Dc, (Bounds.right - Pixels.Width) / 2, (Bounds.bottom - Pixels.Height) / 2, ILD_TRANSPARENT))
						ImageResult(false, "ImageList_Draw preview failed.");
				}
				ImageResult(FrameRect(Dc, &Bounds, ::Dcl::SystemColorBrush(COLOR_WINDOWTEXT)) != 0, "FrameRect image preview failed.");
			}

		private:
			const std::size_t Operand_;
			std::shared_ptr<const TImageDialogPreviewState> State_;
		};

		std::wstring ImageRepresentation(TImageKind Kind)
		{
			switch (Kind)
			{
				case TImageKind::Png:
					return L"PNG";
				case TImageKind::ColorIcon:
					return L"Color icon";
				case TImageKind::MonochromeIcon:
					return L"Monochrome icon";
				case TImageKind::Bitmap:
					return L"Bitmap";
			}
			throw std::invalid_argument("Unknown image representation.");
		}

		std::wstring ImageDimensions(TPixelSize Size)
		{
			return std::to_wstring(Size.Width) + L"\u00d7" + std::to_wstring(Size.Height);
		}
	}
}
