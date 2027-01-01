TFormAccessibleText RawAccessibleText(const TRaw& Raw)
{
	if (Raw.Kind == RKind::Null)
		return TAutomaticAccessibleText{};
	Kind(Raw, RKind::String);
	try
	{
		Detail::ValidateAccessibleText(TExplicitAccessibleText{ DecodeUtf8(Raw.String, Raw.Path) });
	}
	catch (const std::logic_error&)
	{
		Fail(E::InvalidValue, Raw.Path, "Valid accessible text");
	}
	return TFormExplicitAccessibleText{ Raw.String };
}

TAccessibleRole RawAccessibleRole(const TRaw& Raw)
{
	Kind(Raw, RKind::String);
	for (unsigned I = 0; I <= static_cast<unsigned>(TAccessibleRole::ScrollBar); ++I)
	{
		const auto Role = static_cast<TAccessibleRole>(I);
		if (Raw.String == Detail::AccessibleRoleName(Role))
			return Role;
	}
	Fail(E::InvalidValue, Raw.Path, "Named accessible role", Raw.String);
}
