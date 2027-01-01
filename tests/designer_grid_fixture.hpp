#pragma once
#include <dcl/designer_host.hpp>
#include "../src/form_files/file_bytes.hpp"

namespace DclTests
{
	class TMemoryDesignerGridSettings final : public DclDesigner::TDesignerGridSettingsStore
	{
	public:
		DclDesigner::TDesignerGridSettings Value{ false, false, 8 };
		bool RefuseSave = false;

		DclDesigner::TDesignerGridSettings Load() const override
		{
			return Value;
		}

		void Save(const DclDesigner::TDesignerGridSettings& Settings) override
		{
			if (RefuseSave)
				throw Dcl::Detail::TFileOperationError("grid settings test", {}, ERROR_ACCESS_DENIED);
			Value = Settings;
		}
	};

	class TMemoryDesignerLayoutStore final : public DclDesigner::TDesignerLayoutStore
	{
	public:
		std::string Value;

		std::string Load() const override
		{
			return Value;
		}

		void Save(std::string_view Layout) override
		{
			Value = Layout;
		}
	};
}
