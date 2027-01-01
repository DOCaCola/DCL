#pragma once
#include "../core/property_receiver.hpp"
#include <dcl/forms.hpp>
#include <algorithm>
#include <limits>

namespace Dcl::Detail
{
	struct TDocumentCounter
	{
		std::uint64_t High = 0, Low = 0;

		std::string Next(std::span<const std::string> Reserved)
		{
			for (;;)
			{
				if (Low == std::numeric_limits<std::uint64_t>::max())
				{
					if (High == std::numeric_limits<std::uint64_t>::max())
					{
						throw std::overflow_error("Document ID counter exhausted.");
					}
					++High;
					Low = 0;
				}
				else
				{
					++Low;
				}
				char Text[32];
				constexpr char Hex[] = "0123456789abcdef";
				for (unsigned I = 0; I < 16; ++I)
				{
					Text[I] = Hex[(High >> ((15 - I) * 4)) & 15];
					Text[I + 16] = Hex[(Low >> ((15 - I) * 4)) & 15];
				}
				const std::string_view Id(Text, 32);
				if (std::find(Reserved.begin(), Reserved.end(), Id) == Reserved.end())
				{
					return std::string(Id);
				}
			}
		}
	};

	struct TCaptureAssociation
	{
		std::string Id;
		TComponentRef<TComponent> Reference;
		const TClassDescriptor* Type = nullptr;

		TCaptureAssociation()
			: Id("")
		{
		}

		TCaptureAssociation(std::string_view Id, TComponentRef<TComponent> Reference, const TClassDescriptor* Type)
			: Id(Id)
			, Reference(Reference)
			, Type(Type)
		{
		}

		TCaptureAssociation(const TCaptureAssociation&) = default;
	};

	inline TDocumentReference CaptureReference(
		const TComponentRef<TComponent>& Reference, std::span<const TCaptureAssociation> Entries, const TPropertyDescriptor& Property)
	{
		if (!TPropertyReceiver<TComponent>::HasModel(Reference))
		{
			return TDocumentReference();
		}
		auto* Target = Reference.Get();
		if (!Target || !Target->IsApplicationReady() || Target->GetMode() != TCreationMode::Runtime)
		{
			throw std::logic_error("Persistent reference is incomplete or inactive.");
		}
		for (const auto& Entry : Entries)
		{
			if (Entry.Reference.Get() == Target)
			{
				Property.ValidateReferenceType(*Entry.Type);
				return TDocumentReference(Entry.Id);
			}
		}
		throw std::logic_error("Persistent reference points outside the captured ownership closure.");
	}
}
