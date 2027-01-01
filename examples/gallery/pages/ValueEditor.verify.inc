class TValueEditorPageCheck final : public TValueEditorPage
{
public:
	using TValueEditorPage::TValueEditorPage;

protected:
	bool OptionApplied() override
	{
		return (Demo<TValueListEditor>("Profile").KeyOptions & static_cast<TValueKeyOptions>(TValueKeyOption::Edit)) != 0;
	}

	// The profile holds more settings than fit, so the wheel moves its top row and back.
	void VerifyExample() override
	{
		auto& profile = Demo<TValueListEditor>("Profile");
		const int top = profile.TopRow;
		TurnWheel(profile.GetHandle(), 1);
		if (profile.TopRow <= top)
			throw std::logic_error("The mouse wheel did not scroll the export profile");
		TurnWheel(profile.GetHandle(), -1);
		if (profile.TopRow != top)
			throw std::logic_error("Turning the wheel back did not return to the first settings");
	}
};
