namespace Detail
{
	std::string FileDialogGuidText(std::optional<GUID> Value)
	{
		if (!Value)
			return {};
		const auto& G = *Value;
		std::string Result;
		Result.reserve(36);
		constexpr char Hex[] = "0123456789abcdef";
		const auto Part = [&](std::uint32_t V, unsigned Digits)
		{
			for (unsigned I = Digits; I; --I)
				Result += Hex[(V >> ((I - 1) * 4)) & 15];
		};
		Part(G.Data1, 8);
		Result += '-';
		Part(G.Data2, 4);
		Result += '-';
		Part(G.Data3, 4);
		Result += '-';
		Part(G.Data4[0], 2);
		Part(G.Data4[1], 2);
		Result += '-';
		for (unsigned I = 2; I < 8; ++I)
			Part(G.Data4[I], 2);
		return Result;
	}

	std::optional<GUID> FileDialogGuidValue(std::string_view Text)
	{
		ValidateFileDialogGuid(Text);
		if (Text.empty())
			return {};
		const auto Part = [&](std::size_t At, unsigned Count)
		{
			std::uint32_t V = 0;
			for (unsigned I = 0; I < Count; ++I)
			{
				const char C = Text[At + I];
				V = V * 16 + static_cast<unsigned>(C <= '9' ? C - '0' : C - 'a' + 10);
			}
			return V;
		};
		GUID G{};
		G.Data1 = Part(0, 8);
		G.Data2 = static_cast<WORD>(Part(9, 4));
		G.Data3 = static_cast<WORD>(Part(14, 4));
		G.Data4[0] = static_cast<BYTE>(Part(19, 2));
		G.Data4[1] = static_cast<BYTE>(Part(21, 2));
		for (unsigned I = 2; I < 8; ++I)
			G.Data4[I] = static_cast<BYTE>(Part(24 + (I - 2) * 2, 2));
		return G;
	}

	void ValidateFileDialogFolder(const std::filesystem::path& Value, bool Document)
	{
		ValidateFileDialogText(Value.native(), Document);
		if (!Value.empty() && !Value.is_absolute())
			throw std::invalid_argument("Initial folder must be absolute.");
	}

	void ValidateFileDialogConfiguration(const TFileDialogConfiguration& C, bool Document)
	{
		ValidateFileDialogFilters(C.Filters, Document);
		if (C.Filters.GetCount() ? C.FilterIndex >= C.Filters.GetCount() : C.FilterIndex != 0)
			throw std::out_of_range("File dialog filter index unavailable.");
		for (const auto Text : { std::wstring_view(C.Title), std::wstring_view(C.FileName) })
			ValidateFileDialogText(Text, Document);
		ValidateFileDialogExtension(C.DefaultExtension, Document);
		ValidateFileDialogFolder(C.InitialFolder, Document);
	}

	TFileDialogConfiguration FileDialogConfigurationValues(std::span<const TPropertyValue> V)
	{
		const auto Index = std::get<std::int64_t>(V[1]);
		if (!std::in_range<std::size_t>(Index))
			throw std::out_of_range("File dialog filter index exceeds its range.");
		TFileDialogConfiguration C;
		C.Filters = std::get<TFileDialogFilterCollection>(V[0]);
		C.FilterIndex = static_cast<std::size_t>(Index);
		C.Title = std::get<std::wstring>(V[2]);
		C.FileName = std::get<std::wstring>(V[3]);
		C.DefaultExtension = std::get<std::wstring>(V[4]);
		C.InitialFolder = std::get<std::wstring>(V[5]);
		C.PathMustExist = std::get<bool>(V[6]);
		C.AddToRecent = std::get<bool>(V[7]);
		C.ClientGuid = FileDialogGuidValue(std::get<std::string>(V[8]));
		return C;
	}

	void TFileDialogAccess::Apply(TFileDialog& C, std::span<const TPropertyValue> Values)
	{
		C.ApplyConfiguration(FileDialogConfigurationValues(Values));
	}

	std::shared_ptr<const TFileDialogConfiguration> TFileDialogAccess::PrepareConfiguration(TFileDialogConfiguration Value)
	{
		ValidateFileDialogConfiguration(Value, false);
		return std::make_shared<const TFileDialogConfiguration>(std::move(Value));
	}

	void TFileDialogAccess::PublishConfiguration(TFileDialog& C, std::shared_ptr<const TFileDialogConfiguration>& Value) noexcept
	{
		C.Configuration_.swap(Value);
	}

	struct TFileDialogAccess::TConfigurationWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TFileDialog> Target;
		std::shared_ptr<const TFileDialogConfiguration> Before, After;

		TConfigurationWrite(TFileDialog& C, std::span<const TPropertyValue> Values)
			: Target(C)
			, Before(C.Configuration_)
			, After(PrepareConfiguration(FileDialogConfigurationValues(Values)))
		{
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->Configuration_ == Before;
		}

		void Publish() noexcept override
		{
			PublishConfiguration(*Target.Get(), After);
		}

		void Complete() override
		{
		}
	};

	struct TFileDialogAccess::TOptionWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TFileDialog> Target;
		bool Before, After;

		TOptionWrite(TFileDialog& C, bool Value)
			: Target(C)
			, Before(C.FileOption_)
			, After(Value)
		{
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->FileOption_ == Before;
		}

		void Publish() noexcept override
		{
			Target.Get()->FileOption_ = After;
		}

		void Complete() override
		{
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TFileDialogAccess::PrepareWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TConfigurationWrite>(DescriptorReceiver<TFileDialog>(C), Values);
	}

	std::unique_ptr<TPreparedPropertyWrite> TFileDialogAccess::PrepareOption(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TOptionWrite>(DescriptorReceiver<TFileDialog>(C), std::get<bool>(Values[0]));
	}
}

void TFileDialog::ApplyConfiguration(Detail::TFileDialogConfiguration Value)
{
	auto Prepared = Detail::TFileDialogAccess::PrepareConfiguration(std::move(Value));
	Detail::TFileDialogAccess::PublishConfiguration(*this, Prepared);
}
