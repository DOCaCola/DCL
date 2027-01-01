#pragma once
#include <dcl/metadata.hpp>
#include <functional>

namespace Dcl::Detail
{
	class TFormGraphLoader;
	class TPreparedDesignFormUpdate;

	class TDesignEditAdmission
	{
		friend class TFormGraphLoader;
		friend class TPreparedDesignFormUpdate;
		friend struct TPreparedEditAccess;

		explicit TDesignEditAdmission(TComponent& Root)
			: Root_(Root)
			, Construction_(Root.GetConstructionContext())
		{
		}

		TComponentRef<TComponent> Root_;
		TConstructionContext Construction_;
	};

	struct TPreparedDesignName
	{
		TComponentRef<TComponent> Target, Owner;
		std::string Before, After;
	};

	struct TPreparedEditAccess
	{
		// The final caller lease reads identities/revisions only, with no application callbacks.
		template<class T>
		static bool Apply(T& Edit, const std::function<bool()>& Current)
		{
			return Edit.ApplyGuarded(Current);
		}

		static TPreparedPropertyEdit PrepareDesign(
			const TDesignEditAdmission&, const TClassDescriptor&, TComponent&, std::span<const TPropertyAssignment>);
		static TPreparedDesignName PrepareName(const TDesignEditAdmission&, TComponent&, std::string_view);
		static void ApplyName(TPreparedDesignName&, const std::function<bool()>& Current);

	private:
		static void CheckDesign(const TDesignEditAdmission&, TComponent&);
	};
}
