#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/metadata.hpp>
#include <functional>

namespace Dcl
{
	struct TImageListEditValue
	{
		TPixelSize SourceSize;
		TLogicalSize DisplaySize;
		TImageColorDepth Depth;
		TImageCollection Images;
		std::vector<std::optional<std::size_t>> OriginalToFinal = std::vector<std::optional<std::size_t>>(0);

		TImageListEditValue(TPixelSize Source, TLogicalSize Display, TImageColorDepth Color, TImageCollection Values = {},
			std::vector<std::optional<std::size_t>> Mapping = {})
			: SourceSize(Source)
			, DisplaySize(Display)
			, Depth(Color)
			, Images(std::move(Values))
			, OriginalToFinal(std::move(Mapping))
		{
		}

		bool operator==(const TImageListEditValue&) const = default;
	};

	struct TImageListEditRequest
	{
		TComponentRef<TImageList> Source;
		TImageListEditValue Value;
		bool ProfileEditable = true;
	};

	// Additional consumers declare their index semantics explicitly. Prepare must
	// retain every required identity and return a complete no-throw logical write.
	struct TImageRemapParticipant
	{
		TComponentRef<TComponent> Owner;
		std::function<std::unique_ptr<TPreparedPropertyWrite>(std::span<const TImageListEditRequest>)> Prepare;
	};
	class TPreparedImageListEdit;
	// Requests share one committed Runtime UI context. Registered DCL consumers
	// participate automatically; extra consumers declare Participants explicitly.
	DCL_API TPreparedImageListEdit PrepareImageListEdit(
		std::span<const TImageListEditRequest>, std::span<const TImageRemapParticipant> Participants = {});

	class TPreparedImageListEdit
	{
	public:
		DCL_API TPreparedImageListEdit(TPreparedImageListEdit&&) noexcept;
		DCL_API TPreparedImageListEdit& operator=(TPreparedImageListEdit&&) noexcept;
		DCL_API ~TPreparedImageListEdit();
		TPreparedImageListEdit(const TPreparedImageListEdit&) = delete;
		TPreparedImageListEdit& operator=(const TPreparedImageListEdit&) = delete;
		DCL_API bool HasChanges() const noexcept;
		DCL_API bool IsCurrent() const;
		DCL_API bool WasPublished() const noexcept;
		DCL_API void Apply();

	private:
		friend struct Detail::TPreparedEditAccess;
		struct TStorage;
		explicit TPreparedImageListEdit(std::unique_ptr<TStorage>);
		DCL_API bool ApplyGuarded(const std::function<bool()>&);
		std::unique_ptr<TStorage> Storage_;
		friend DCL_API TPreparedImageListEdit PrepareImageListEdit(std::span<const TImageListEditRequest>, std::span<const TImageRemapParticipant>);
	};
}
