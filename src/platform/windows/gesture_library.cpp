#include <dcl/windows_gestures.hpp>
#include <dcl/persistence.hpp>
#include "../../form_files/file_bytes.hpp"
#include "../../persistence/gesture_library.hpp"

namespace Dcl
{
	std::string TGestureManager::ExportGestures() const
	{
		GetContext().CheckThread();
		return Detail::WriteGestureLibrary(Definitions_);
	}

	void TGestureManager::ImportGestures(std::string_view Utf8)
	{
		CheckMutable();
		const auto Incoming = Detail::ReadGestureLibrary(Utf8);
		const auto Existing = Definitions_.GetValues();
		std::vector<TGestureDefinition> Combined(Existing.begin(), Existing.end());
		for (const auto& Definition : Incoming.GetValues())
		{
			const auto Found = std::ranges::find(Existing, Definition.GestureID, &TGestureDefinition::GestureID);
			if (Found == Existing.end())
				Combined.push_back(Definition);
			else if (*Found != Definition)
				throw std::invalid_argument("A different custom gesture already uses this ID.");
		}
		if (Combined.size() != Existing.size())
			SetCustomGestures(TGestureDefinitions(Combined));
	}

	void TGestureManager::ExportToFile(const std::filesystem::path& File) const
	{
		Detail::WriteFileBytes(File, ExportGestures());
	}

	void TGestureManager::ImportFromFile(const std::filesystem::path& File)
	{
		CheckMutable();
		ImportGestures(Detail::ReadFileBytes(File, TFormLimits{}.InputBytes));
	}
}
