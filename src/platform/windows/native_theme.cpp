#include "color_mode.hpp"
#include "native_theme.hpp"
#include "native_color.hpp"
#include "utf_conversion.hpp"
#include <algorithm>
#include <atomic>
#include <utility>

namespace Dcl::Detail
{
	struct TNativeThemeEpoch
	{
		std::uint64_t Value = 1;
	};

	namespace
	{
		std::atomic<std::uint64_t> Opened = 0, Closed = 0;

		void ValidateThemeClass(std::wstring_view Class)
		{
			(void)Utf8(Class);
			if (Class.empty() || Class.find(L'\0') != Class.npos)
				throw std::invalid_argument("A visual style class must be nonempty text without embedded NUL.");
		}

		HTHEME OpenNativeTheme(std::wstring_view Class, TDpi Dpi, TNativeThemeLookup Lookup)
		{
			const std::wstring Name(Class);
			const auto Handle = Lookup == TNativeThemeLookup::OptionalExact
				? OpenThemeDataForDpi(nullptr, Name.c_str(), Dpi.GetValue())
				: ::Dcl::Detail::OpenColorThemeForDpi(nullptr, Name.c_str(), Dpi.GetValue());
			if (Handle)
				++Opened;
			else if (Lookup == TNativeThemeLookup::ColorMode)
				throw std::runtime_error("OpenThemeDataForDpi failed in an available visual-style environment.");
			return Handle;
		}
	}

	TNativeThemeEnvironment ReadNativeThemeEnvironment()
	{
		return { !ReadNativeColorEnvironment().HighContrast && IsThemeActive() && IsAppThemed() };
	}

	TNativeThemeCounts NativeThemeCounts() noexcept
	{
		return { Opened.load(), Closed.load() };
	}

	TNativeThemeResource::TNativeThemeResource(
		std::wstring_view Class, TDpi Dpi, std::shared_ptr<const TNativeThemeEpoch> Generation, TNativeThemeLookup Lookup)
		: Lookup_(Lookup)
		, Class_(Class)
		, Dpi_(Dpi)
		, Generation_(std::move(Generation))
		, Epoch_(Generation_->Value)
		, Handle_(OpenNativeTheme(Class_, Dpi_, Lookup_))
	{
	}

	TNativeThemeResource::~TNativeThemeResource() noexcept
	{
		if (!Handle_)
			return;
		if (FAILED(CloseThemeData(Handle_)))
			NativeCleanupFailure();
		++Closed;
	}

	bool TNativeThemeResource::IsCurrent() const noexcept
	{
		return Generation_->Value == Epoch_;
	}

	HTHEME TNativeThemeResource::GetHandle() const
	{
		return Handle_;
	}

	bool TNativeThemeResource::DefinesPart(int Part) const
	{
		if (!IsCurrent())
			throw std::logic_error("Cannot prepare a part from a retired theme generation.");
		if (Part <= 0)
			throw std::invalid_argument("A visual-style part must be positive.");
		return IsThemePartDefined(GetHandle(), Part, 0) != FALSE;
	}

	void TNativeThemeResource::RequirePart(int Part) const
	{
		if (!DefinesPart(Part))
			throw std::invalid_argument("The custom-control visual-style part is undefined.");
	}

	TNativeThemePool::TNativeThemePool()
		: TNativeThemePool(ReadNativeThemeEnvironment())
	{
	}

	TNativeThemePool::TNativeThemePool(TNativeThemeEnvironment Environment)
		: Environment_(Environment)
		, Epoch_(std::make_shared<TNativeThemeEpoch>())
	{
	}

	void TNativeThemePool::CheckThread() const
	{
		Thread_.Check("Native theme pool belongs to another UI thread.");
	}

	TNativeThemeLease TNativeThemePool::Prepare(TDpi Dpi, std::wstring_view Class, TNativeThemeLookup Lookup)
	{
		CheckThread();
		ValidateThemeClass(Class);
		if (!Environment_.Enabled)
			return {};
		std::erase_if(Entries_,
			[](const auto& Entry)
			{
				return Entry.expired();
			});
		for (const auto& Entry : Entries_)
			if (auto Resource = Entry.lock())
				if (Resource->IsCurrent() && Resource->Lookup_ == Lookup && Resource->GetClass() == Class && Resource->GetDpi() == Dpi)
					return Resource;
		auto Resource = std::make_shared<const TNativeThemeResource>(Class, Dpi, Epoch_, Lookup);
		if (!Resource->GetHandle())
			return {};
		Entries_.push_back(Resource);
		return Resource;
	}

	void TNativeThemePool::UpdateEnvironment(TNativeThemeEnvironment Environment)
	{
		CheckThread();
		if (Epoch_->Value == UINT64_MAX)
			throw std::overflow_error("Native theme environment epoch exhausted.");
		++Epoch_->Value;
		Environment_ = Environment;
	}

	std::uint64_t TNativeThemePool::GetEpoch() const noexcept
	{
		return Epoch_->Value;
	}
}
