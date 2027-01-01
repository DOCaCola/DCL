#pragma once
#include "test_support.hpp"
#include <dcl/windows_custom.hpp>
#include <functional>
#include <vssym32.h>

namespace DclTests
{
	class TCustomProbe final : public Dcl::TCustomControl
	{
	public:
		explicit TCustomProbe(Dcl::TConstructionKey K)
			: TCustomControl(K)
		{
		}

		unsigned Paints = 0, Inputs = 0, Characters = 0, Resizes = 0;
		bool Themed = false;
		std::function<void()> OnInput, OnResize, OnPaint;
		Dcl::TCustomInput LastInput{ Dcl::TCustomInputKind::Cancel };

	protected:
		void Paint(HDC Dc, const RECT&) override
		{
			++Paints;
			// Normal painting uses the back buffer. WM_PRINTCLIENT supplies the caller's DC.
			const DWORD Type = GetObjectType(Dc);
			CHECK(Type == OBJ_MEMDC || Type == OBJ_DC);
			if (OnPaint)
				OnPaint();
		}

		bool Input(const Dcl::TCustomInput& Value) override
		{
			++Inputs;
			if (Value.Kind == Dcl::TCustomInputKind::Character)
				++Characters;
			LastInput = Value;
			if (OnInput)
				OnInput();
			return true;
		}

		void Resize(Dcl::TPixelSize) override
		{
			++Resizes;
			if (OnResize)
				OnResize();
		}

		std::optional<Dcl::TThemeElement> GetThemeElement() const override
		{
			return Themed ? std::optional<Dcl::TThemeElement>({ L"REBAR", RP_SPLITTER }) : std::nullopt;
		}

		int GetThemeState() const override
		{
			return SPLITS_NORMAL;
		}
	};
}
