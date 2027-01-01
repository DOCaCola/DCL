class TManifestReader final : public nlohmann::json_sax<nlohmann::json>
{
	enum class TKind
	{
		Root,
		Dependencies,
		Dependency,
		Abi
	};
	enum class TField
	{
		None,
		Format,
		Protocol,
		Id,
		Version,
		Requires,
		Abi,
		Sdk
	};

	struct TFrame
	{
		TKind Kind;
		unsigned Seen = 0;
		TField Field = TField::None;
	};

	TManifest& Manifest_;
	std::array<TFrame, 3> Frames_{};
	std::size_t Depth_ = 0, AbiCount_ = 0;
	std::array<std::uint32_t, 15> Abi_{};
	TRequirement Requirement_;
	bool Complete_ = false;

	[[noreturn]] static bool Bad(const char* Why)
	{
		throw std::invalid_argument(Why);
	}

	TFrame& Frame()
	{
		if (!Depth_)
			Bad("Unexpected manifest value.");
		return Frames_[Depth_ - 1];
	}

	void Push(TKind Kind)
	{
		if (Depth_ == Frames_.size())
			Bad("Package manifest nesting exceeds its schema depth.");
		Frames_[Depth_++] = { Kind };
	}

	TField Consume()
	{
		auto& F = Frame();
		if (F.Kind != TKind::Root && F.Kind != TKind::Dependency)
			Bad("Unexpected manifest scalar.");
		if (F.Field == TField::None)
			Bad("Manifest value has no member.");
		return std::exchange(F.Field, TField::None);
	}

public:
	explicit TManifestReader(TManifest& Manifest)
		: Manifest_(Manifest)
	{
	}

	bool Complete() const noexcept
	{
		return Complete_;
	}

	bool null() override
	{
		return Bad("Unexpected null in package manifest.");
	}

	bool boolean(bool) override
	{
		return Bad("Unexpected boolean in package manifest.");
	}

	bool number_integer(number_integer_t) override
	{
		return Bad("Manifest integer is outside uint32.");
	}

	bool number_unsigned(number_unsigned_t Value) override
	{
		if (Value > std::numeric_limits<std::uint32_t>::max())
			return Bad("Manifest integer is outside uint32.");
		if (Frame().Kind == TKind::Abi)
		{
			if (AbiCount_ == Abi_.size())
				return Bad("Invalid ABI manifest fields.");
			Abi_[AbiCount_++] = static_cast<std::uint32_t>(Value);
		}
		else if (Consume() != TField::Protocol || Value != DCL_PACKAGE_PROTOCOL_V1)
			return Bad("Unsupported package manifest protocol or integer member.");
		return true;
	}

	bool number_float(number_float_t, const string_t&) override
	{
		return Bad("Package manifest requires uint32 integers.");
	}

	bool string(string_t& Value) override
	{
		const auto Kind = Frame().Kind;
		switch (Consume())
		{
			case TField::Format:
				if (Value != "DCL.ComponentPackage")
					return Bad("Unsupported package manifest format.");
				break;
			case TField::Id:
				if (!Detail::ComponentPackageIdentifier(Value))
					return Bad("Invalid package/dependency ID.");
				(Kind == TKind::Root ? Manifest_.Id : Requirement_.Id) = Value;
				break;
			case TField::Version:
				if (!Version(Value))
					return Bad("Invalid package/dependency version.");
				(Kind == TKind::Root ? Manifest_.Version : Requirement_.Version) = Value;
				break;
			case TField::Sdk:
				if (Value.size() != 64 ||
					!std::all_of(Value.begin(), Value.end(),
						[](char C)
						{
							return (C >= '0' && C <= '9') || (C >= 'a' && C <= 'f');
						}))
					return Bad("Invalid SDK fingerprint.");
				std::copy(Value.begin(), Value.end(), Manifest_.Abi.SdkBuild);
				break;
			default:
				return Bad("Manifest member has the wrong value type.");
		}
		return true;
	}

	bool binary(binary_t&) override
	{
		return Bad("Unexpected binary in package manifest.");
	}

	bool start_object(std::size_t) override
	{
		if (!Depth_ && !Complete_)
			Push(TKind::Root);
		else if (Frame().Kind == TKind::Dependencies)
		{
			Requirement_ = {};
			Push(TKind::Dependency);
		}
		else
			return Bad("Package manifest object exceeds its schema depth or has the wrong type.");
		return true;
	}

	bool key(string_t& Key) override
	{
		auto& F = Frame();
		if (F.Field != TField::None)
			return Bad("Manifest member has no value.");
		if (F.Kind == TKind::Root)
		{
			if (Key == "format")
				F.Field = TField::Format;
			else if (Key == "protocol")
				F.Field = TField::Protocol;
			else if (Key == "id")
				F.Field = TField::Id;
			else if (Key == "version")
				F.Field = TField::Version;
			else if (Key == "requires")
				F.Field = TField::Requires;
			else if (Key == "abi")
				F.Field = TField::Abi;
			else if (Key == "sdk")
				F.Field = TField::Sdk;
			else
				return Bad("Unexpected manifest member.");
		}
		else if (F.Kind == TKind::Dependency)
		{
			if (Key == "id")
				F.Field = TField::Id;
			else if (Key == "version")
				F.Field = TField::Version;
			else
				return Bad("Unexpected dependency member.");
		}
		else
			return Bad("Unexpected manifest object member.");
		const auto Bit = 1u << static_cast<unsigned>(F.Field);
		if (F.Seen & Bit)
			return Bad("Duplicate manifest member.");
		F.Seen |= Bit;
		return true;
	}

	bool end_object() override
	{
		const auto F = Frame();
		if (F.Field != TField::None)
			return Bad("Manifest member has no value.");
		if (F.Kind == TKind::Root)
		{
			if (F.Seen != 0xFEu)
				return Bad("Missing manifest member.");
			Complete_ = true;
		}
		else if (F.Kind == TKind::Dependency)
		{
			constexpr auto Required = (1u << static_cast<unsigned>(TField::Id)) | (1u << static_cast<unsigned>(TField::Version));
			if (F.Seen != Required)
				return Bad("Missing dependency member.");
			if (std::any_of(Manifest_.Requires.begin(), Manifest_.Requires.end(),
					[&](const auto& Prior)
					{
						return Prior.Id == Requirement_.Id;
					}))
				return Bad("Duplicate package dependency.");
			Manifest_.Requires.push_back(std::move(Requirement_));
		}
		else
			return Bad("Unexpected manifest object end.");
		--Depth_;
		return true;
	}

	bool start_array(std::size_t) override
	{
		const auto Field = Consume();
		if (Field == TField::Requires)
			Push(TKind::Dependencies);
		else if (Field == TField::Abi)
			Push(TKind::Abi);
		else
			return Bad("Manifest member has the wrong array type.");
		return true;
	}

	bool end_array() override
	{
		const auto Kind = Frame().Kind;
		if (Kind == TKind::Abi)
		{
			if (AbiCount_ != Abi_.size())
				return Bad("Invalid ABI manifest fields.");
			const auto Sdk = std::to_array(Manifest_.Abi.SdkBuild);
			Manifest_.Abi = { Abi_[0], Abi_[1], Abi_[2], Abi_[3], Abi_[4], Abi_[5], Abi_[6], Abi_[7], Abi_[8], Abi_[9], Abi_[10], Abi_[11], Abi_[12],
				Abi_[13], Abi_[14], {} };
			std::copy(Sdk.begin(), Sdk.end(), Manifest_.Abi.SdkBuild);
		}
		else if (Kind != TKind::Dependencies)
			return Bad("Unexpected manifest array end.");
		--Depth_;
		return true;
	}

	bool parse_error(std::size_t, const std::string&, const nlohmann::json::exception&) override
	{
		return Bad("Invalid package manifest JSON.");
	}
};
