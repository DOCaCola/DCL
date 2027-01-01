#pragma once
#include <stdexcept>

namespace Dcl::Detail
{
	inline void NativeOperationResult(bool Result, const char* Operation)
	{
		if (!Result)
			throw std::runtime_error(Operation);
	}
	enum class TNativePublicationPurpose
	{
		SourceChange,
		Presentation
	};
	enum class TNativePresentationMode
	{
		Strict,
		Live
	};

	inline bool NativePresentationCurrent(bool Current, TNativePresentationMode Mode, const char* Message)
	{
		if (!Current && Mode == TNativePresentationMode::Strict)
			throw std::logic_error(Message);
		return Current;
	}
}
