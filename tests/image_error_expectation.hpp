#pragma once
#include <dcl/image_collection.hpp>

namespace DclTests
{
	template<class F>
	bool NativeImageRefused(F&& Work)
	{
		try
		{
			Work();
		}
		catch (const Dcl::TImageError& Error)
		{
			return Error.GetCode() == Dcl::TImageErrorCode::NativeProjectionFailed;
		}
		catch (...)
		{
			return false;
		}
		return false;
	}
}
