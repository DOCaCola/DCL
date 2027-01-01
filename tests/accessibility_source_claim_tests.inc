struct TAccessibleDesignSourceTag
{
};

struct TAccessiblePreflightAdapter final : Detail::TNativeAccessibleSourceAdapter
{
	mutable unsigned Validations = 0;
	bool Refuse = true;
	bool ArgumentError = false;
	mutable std::function<void()> Reenter;

	void ValidateRequest(const Detail::TNativeAccessiblePresentationSource&, const TAccessibleRequest&) const override
	{
		++Validations;
		if (Reenter)
		{
			auto Action = std::exchange(Reenter, {});
			Action();
		}
		if (ArgumentError)
			throw std::invalid_argument("Native request argument is invalid.");
		if (Refuse)
			throw std::logic_error("Native request cannot be represented.");
	}
};

struct TAccessiblePreflightTag
{
};
