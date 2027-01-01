#pragma once
#include <dcl/geometry.hpp>
#include <string>
#include <string_view>

namespace Dcl
{
	enum class TClassConstruction
	{
		Abstract,
		Concrete
	};

	struct TLayoutCapabilities
	{
		unsigned AlignMask = 0;
		bool SupportsOrder = false, SupportsMinWidth = false, SupportsMinHeight = false;
		bool ManagesChildren = false;

		bool HasMinima() const noexcept
		{
			return SupportsMinWidth || SupportsMinHeight;
		}

		bool operator==(const TLayoutCapabilities&) const = default;
	};

	struct TVisualCapabilities
	{
		bool Visual = false;
		bool AcceptsChildren = false;
		bool TopLevelOnly = false;
		bool Windowless = false;
		bool Frame = false;
		bool operator==(const TVisualCapabilities&) const = default;
	};

	struct TClassTraits
	{
		TClassConstruction Construction = TClassConstruction::Concrete;
		TVisualCapabilities Visual;
		TLayoutCapabilities Layout;
		std::string_view LogicalParentProperty;
		std::optional<TControlGeometry> Geometry;
		unsigned InputEvents = 0;
		bool TabStop = false;
		bool PublishesVisible = false;
		bool InspectsProperties = false;
		bool HostsNativeChildren = false;
	};

	class TClassIdentity
	{
	public:
		DCL_API TClassIdentity(std::string_view Name, const TClassIdentity* Base);
		DCL_API TClassIdentity(std::string_view Name, const TClassIdentity* Base, TClassTraits Traits);
		TClassIdentity(const TClassIdentity&) = delete;
		TClassIdentity& operator=(const TClassIdentity&) = delete;

		std::string_view GetName() const noexcept
		{
			return Name_;
		}

		const TClassIdentity* GetBase() const noexcept
		{
			return Base_;
		}

		const TClassTraits& GetTraits() const noexcept
		{
			return Traits_;
		}

		DCL_API void ValidateVisualParent(const TClassIdentity& Parent) const;
		DCL_API bool IsA(const TClassIdentity&) const noexcept;

	private:
		const std::string Name_;
		const TClassIdentity* const Base_;
		const TClassTraits Traits_;
	};
}
