#pragma once
#include <dcl/trend_history.hpp>
#include <dcl/windows_custom.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TTrendPaintAccess;
		class TCustomPaintBitmap;
		struct TNativeColorEnvironment;
	}

	class TTrendRenderer
	{
		struct TCache;

	public:
		class TBatch
		{
		public:
			TBatch(const TBatch&) = delete;
			TBatch& operator=(const TBatch&) = delete;
			DCL_API ~TBatch();
			DCL_API void Paint(const RECT& GraphBounds, const TTrendHistory&, const TTrendStyle&);
			DCL_API void End();

		private:
			friend class TTrendRenderer;
			explicit TBatch(std::shared_ptr<TCache>);
			std::shared_ptr<TCache> Cache_;
		};

		DCL_API TBatch Begin(HDC, const RECT& DeviceBounds, TTrendRendering, TDpi);
		TTrendRenderer(const TTrendRenderer&) = delete;
		TTrendRenderer& operator=(const TTrendRenderer&) = delete;
		DCL_API TTrendRenderer();
		DCL_API ~TTrendRenderer();
		DCL_API void Paint(HDC, const RECT& DeviceBounds, const TTrendHistory&, const TTrendStyle&, TDpi);
		DCL_API void Reset() noexcept;

	private:
		friend struct Detail::TTrendPaintAccess;
		friend class TTrendImage;
		TBatch Begin(
			HDC, const RECT&, TTrendRendering, TDpi, const Detail::TNativeColorEnvironment&, std::shared_ptr<Detail::TCustomPaintBitmap> Image = {});
		std::shared_ptr<TCache> Cache_;
	};

	// A client-sized trend image with its own renderer and per-cell history. Coordinates are device pixels.
	class TTrendImage
	{
	public:
		DCL_API TTrendImage();
		DCL_API ~TTrendImage();
		TTrendImage(const TTrendImage&) = delete;
		TTrendImage& operator=(const TTrendImage&) = delete;

		// A changed size creates a blank image. A zero width or height releases its storage.
		DCL_API bool Resize(TPixelSize Size);
		DCL_API void Clear(COLORREF Background);
		DCL_API TTrendRenderer::TBatch Begin(TTrendRendering, TDpi);
		DCL_API void Present(HDC Destination, const RECT& Update) const;
		DCL_API void Reset() noexcept;

	private:
		friend struct Detail::TTrendPaintAccess;
		friend class TTrendGraph;
		TTrendRenderer Renderer_;
		std::shared_ptr<Detail::TCustomPaintBitmap> Bitmap_;
		TPixelSize Size_;
	};

	class TTrendGraph : public TCustomControl
	{
	public:
		DCL_API explicit TTrendGraph(TConstructionKey);
		DCL_API ~TTrendGraph() noexcept override;
		using TIdentityClass = TTrendGraph;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API void SetHistory(std::shared_ptr<const TTrendHistory>);
		DCL_API void HistoryChanged();
		DCL_API double GetEffectiveMaximum() const;
		__declspec(property(get = GetEffectiveMaximum)) double EffectiveMaximum;
		DCL_API TEvent<double>& GetOnScaleChange() noexcept;
		__declspec(property(get = GetOnScaleChange)) TEvent<double>& OnScaleChange;
		DCL_API TAccessibleText GetAccessibleValue() const;
		DCL_API void SetAccessibleValue(const TAccessibleText&);
		__declspec(property(get = GetAccessibleValue, put = SetAccessibleValue)) TAccessibleText AccessibleValue;
		DCL_API TTrendSeries GetSeries() const;
		DCL_API void SetSeries(const TTrendSeries&);
		__declspec(property(get = GetSeries, put = SetSeries)) TTrendSeries Series;
		DCL_API TTrendScale GetScale() const;
		DCL_API void SetScale(const TTrendScale&);
		__declspec(property(get = GetScale, put = SetScale)) TTrendScale Scale;
		DCL_API TOptionalTrendReferenceLine GetReferenceLine() const;
		DCL_API void SetReferenceLine(const TOptionalTrendReferenceLine&);
		__declspec(property(get = GetReferenceLine, put = SetReferenceLine)) TOptionalTrendReferenceLine ReferenceLine;
		DCL_API TTrendRendering GetRendering() const;
		DCL_API void SetRendering(TTrendRendering);
		__declspec(property(get = GetRendering, put = SetRendering)) TTrendRendering Rendering;
		DCL_API int GetGridRows() const;
		DCL_API void SetGridRows(int);
		__declspec(property(get = GetGridRows, put = SetGridRows)) int GridRows;
		DCL_API int GetGridSpacingSamples() const;
		DCL_API void SetGridSpacingSamples(int);
		__declspec(property(get = GetGridSpacingSamples, put = SetGridSpacingSamples)) int GridSpacingSamples;
		DCL_API bool GetScrollGrid() const;
		DCL_API void SetScrollGrid(bool);
		__declspec(property(get = GetScrollGrid, put = SetScrollGrid)) bool ScrollGrid;
		DCL_API TColorValue GetBackgroundColor() const;
		DCL_API void SetBackgroundColor(const TColorValue&);
		__declspec(property(get = GetBackgroundColor, put = SetBackgroundColor)) TColorValue BackgroundColor;
		DCL_API TColorValue GetGridColor() const;
		DCL_API void SetGridColor(const TColorValue&);
		__declspec(property(get = GetGridColor, put = SetGridColor)) TColorValue GridColor;
		DCL_API TColorValue GetFrameColor() const;
		DCL_API void SetFrameColor(const TColorValue&);
		__declspec(property(get = GetFrameColor, put = SetFrameColor)) TColorValue FrameColor;
		DCL_API bool GetShowFrame() const;
		DCL_API void SetShowFrame(bool);
		__declspec(property(get = GetShowFrame, put = SetShowFrame)) bool ShowFrame;
		DCL_API int GetVisibleSamples() const;
		DCL_API void SetVisibleSamples(int);
		__declspec(property(get = GetVisibleSamples, put = SetVisibleSamples)) int VisibleSamples;

	protected:
		DCL_API void Paint(HDC, const RECT&) override;
		DCL_API void ReleaseHiddenPaintResources() noexcept override;
		DCL_API void NativeHandleDestroyed() override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TTrendPaintAccess;
		struct TMetadata;
		struct TBitmap;
		class TPeer;
		const TTrendHistory& DisplayHistory() const;
		void StyleChanged();
		std::unique_ptr<TBitmap> Bitmap_;
		TTrendStyle Style_;
		std::shared_ptr<const TTrendHistory> History_;
		TAccessibleText AccessibleValue_;
		double Maximum_ = 100;
		bool Dirty_ = true;
		TEvent<double> OnScaleChange_;
	};
}
