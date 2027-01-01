int GeometryInteger(const TRaw& Object, std::string_view Key)
{
	const auto& Value = Required(Object, Key);
	Kind(Value, RKind::Integer);
	if (!std::in_range<int>(Value.Integer))
		Fail(E::IntegerRange, Value.Path, "32-bit coordinate");
	return static_cast<int>(Value.Integer);
}

TControlGeometry RawGeometry(const TRaw& Raw, TControlGeometry Value)
{
	const auto Read = [&](std::string_view Key, int& Coordinate)
	{
		if (Find(Raw, Key))
			Coordinate = GeometryInteger(Raw, Key);
	};
	if (auto* C = std::get_if<TChildGeometry>(&Value))
	{
		Fields(Raw, { "x", "y", "width", "height" });
		Read("x", C->Position.X);
		Read("y", C->Position.Y);
		const auto Extent = [&](std::string_view Key, std::optional<int>& Size)
		{
			if (const auto* V = Find(Raw, Key))
			{
				if (V->Kind == RKind::Null)
					Size.reset();
				else
					Size = GeometryInteger(Raw, Key);
			}
		};
		Extent("width", C->Width);
		Extent("height", C->Height);
	}
	else if (auto* F = std::get_if<TFormGeometry>(&Value))
	{
		Fields(Raw, { "x", "y", "clientWidth", "clientHeight" });
		Read("x", F->DesktopPosition.X);
		Read("y", F->DesktopPosition.Y);
		Read("clientWidth", F->ClientSize.Width);
		Read("clientHeight", F->ClientSize.Height);
	}
	else
		Fields(Raw, {});
	try
	{
		Detail::ValidateControlGeometryValue(Value);
	}
	catch (const std::logic_error&)
	{
		Fail(E::InvalidValue, Raw.Path, "Valid geometry", {}, {}, std::current_exception());
	}
	return Value;
}
