#pragma once
#include <dcl/component.hpp>

namespace Dcl::Detail
{
	// Model writes may address their receiver during its constructor. Get() stays
	// publication-gated for native projection, notifications and stored links.
	template<class T>
	class TPropertyReceiver : public TComponentRef<T>
	{
	public:
		using TComponentRef<T>::TComponentRef;

		static bool HasModel(const TComponentRef<T>& Ref)
		{
			return Ref.GetBindingTarget() != nullptr;
		}

		const TComponentRef<T>& PublishedRef() const noexcept
		{
			return *this;
		}

		T* Model() const
		{
			return this->GetBindingTarget();
		}
	};
}
