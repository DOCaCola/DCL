#include "color_mode.hpp"
#include "native_color.hpp"
#include "../../core/presentation_values.hpp"
#include <algorithm>
#include <atomic>
#include <system_error>
#include <type_traits>
#include <utility>

namespace Dcl::Detail
{
	namespace
	{
		std::atomic<std::uint64_t> Created = 0, Destroyed = 0;
		constexpr std::array ColorIndices{ COLOR_WINDOW, COLOR_WINDOWTEXT, COLOR_BTNFACE, COLOR_BTNTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT,
			COLOR_GRAYTEXT, COLOR_INFOBK, COLOR_INFOTEXT, COLOR_HOTLIGHT, COLOR_3DSHADOW, COLOR_3DHIGHLIGHT };

		[[noreturn]] void ColorError(const char* Operation)
		{
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), Operation);
		}

		HBRUSH CreateNativeColorBrush(COLORREF Color)
		{
			const auto Brush = CreateSolidBrush(Color);
			if (!Brush)
				ColorError("CreateSolidBrush content color");
			++Created;
			return Brush;
		}
	}

	int NativeSystemColorIndex(TSystemColor Role)
	{
		const auto Index = static_cast<unsigned>(Role);
		if (Index >= ColorIndices.size())
			throw std::invalid_argument("Unknown system color role.");
		return ColorIndices[Index];
	}

	TNativeColorEnvironment ReadNativeColorEnvironment()
	{
		HIGHCONTRASTW Contrast{};
		Contrast.cbSize = sizeof(Contrast);
		if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0))
			ColorError("SystemParametersInfoW high contrast");
		TNativeColorEnvironment Result;
		Result.HighContrast = (Contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
		for (std::size_t I = 0; I < Result.Colors.size(); ++I)
			Result.Colors[I] = ::Dcl::SystemColor(ColorIndices[I]);
		return Result;
	}

	const TNativeColorEnvironment& CurrentNativeColorEnvironment()
	{
		static thread_local TNativeColorEnvironment Environment;
		static thread_local unsigned long long Revision = UINT64_MAX;
		const auto Current = NativePaletteRevision();
		if (Revision != Current)
		{
			Environment = ReadNativeColorEnvironment();
			Revision = Current;
		}
		return Environment;
	}

	COLORREF ResolveNativeColorToken(const TColorValue& Resolved, const TNativeColorEnvironment& Environment)
	{
		ValidateColorValue(Resolved);
		if (std::holds_alternative<TParentColor>(Resolved))
			throw std::invalid_argument("Resolve the visual Parent color before native preparation.");
		return std::visit(
			[&](const auto& Value) -> COLORREF
			{
				using V = std::decay_t<decltype(Value)>;
				if constexpr (std::is_same_v<V, TSystemColor>)
					return Environment.Colors[static_cast<unsigned>(Value)];
				else if constexpr (std::is_same_v<V, TRgbColor>)
					return RGB(Value.Red, Value.Green, Value.Blue);
				else
					throw std::logic_error("Native color projection contains unresolved Parent.");
			},
			Resolved);
	}

	TNativeColorProjection ProjectNativeColor(const TColorValue& Resolved, TSystemColor SemanticDefault, const TNativeColorEnvironment& Environment)
	{
		ValidateColorValue(Resolved);
		(void)NativeSystemColorIndex(SemanticDefault);
		if (std::holds_alternative<TParentColor>(Resolved))
			throw std::invalid_argument("Resolve the visual Parent color before native preparation.");
		TNativeColorProjection Result{ Environment.HighContrast ? TColorValue{ SemanticDefault } : Resolved, 0, Environment.HighContrast };
		Result.Color = ResolveNativeColorToken(Result.Effective, Environment);
		return Result;
	}

	TNativeColorCounts NativeColorCounts() noexcept
	{
		return { Created.load(), Destroyed.load() };
	}

	TNativeColorResource::TNativeColorResource(const TNativeColorProjection& Projection, std::uint64_t Epoch)
		: Projection_(Projection)
		, Epoch_(Epoch)
		, Handle_(CreateNativeColorBrush(Projection.Color))
	{
	}

	TNativeColorResource::~TNativeColorResource() noexcept
	{
		if (!DeleteObject(Handle_))
			NativeCleanupFailure();
		++Destroyed;
	}

	TNativeColorPool::TNativeColorPool()
		: TNativeColorPool(ReadNativeColorEnvironment())
	{
	}

	TNativeColorPool::TNativeColorPool(const TNativeColorEnvironment& Environment)
		: Environment_(Environment)
	{
	}

	void TNativeColorPool::CheckThread() const
	{
		Thread_.Check("Native color pool belongs to another UI thread.");
	}

	TNativeColorLease TNativeColorPool::Prepare(const TColorValue& Resolved, TSystemColor SemanticDefault)
	{
		CheckThread();
		const auto Projection = ProjectNativeColor(Resolved, SemanticDefault, Environment_);
		std::erase_if(Entries_,
			[](const auto& Entry)
			{
				return Entry.expired();
			});
		for (const auto& Entry : Entries_)
			if (auto Resource = Entry.lock())
				if (Resource->GetEpoch() == Epoch_ && Resource->GetProjection() == Projection)
					return Resource;
		auto Resource = std::make_shared<const TNativeColorResource>(Projection, Epoch_);
		Entries_.push_back(Resource);
		return Resource;
	}

	void TNativeColorPool::UpdateEnvironment(const TNativeColorEnvironment& Environment)
	{
		CheckThread();
		if (Epoch_ == UINT64_MAX)
			throw std::overflow_error("Native color environment epoch exhausted.");
		Environment_ = Environment;
		++Epoch_;
	}

	TNativeColorDcState::TNativeColorDcState(HDC Dc, TNativeColorLease Text, TNativeColorLease Background, TNativePaintLease Paint)
		: Text_(std::move(Text))
		, Background_(std::move(Background))
		, State_(Dc, std::move(Paint))
	{
		if (SetTextColor(Dc, Text_->GetProjection().Color) == CLR_INVALID)
			ColorError("SetTextColor content color");
		if (SetBkColor(Dc, Background_->GetProjection().Color) == CLR_INVALID)
			ColorError("SetBkColor content color");
	}
}
