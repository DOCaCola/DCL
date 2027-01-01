// PNG bytes are the independently prepared Rgba fixture, encoded here as a
// fixed JSON token with escaped slashes to detect decode/re-encode changes.
void UnknownImagePayload()
{
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Catalog = Builtins();
	{
		const auto Undecoded = UnknownRoot(R"({"Assets":[{"variants":[{"png":"iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9h"}]}]})");
		const auto Preserved = ReadForm(Undecoded, Catalog, {}, Policy);
		CHECK(WriteForm(Preserved, Catalog, {}, Policy).find(R"("png":"iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9h")") != std::string::npos);
		auto Bound = TFormLimits{};
		Bound.ImageDimension = 15;
		CHECK(Throws<TFormError>(
			[&]
			{
				ReadForm(Undecoded, Catalog, Bound, Policy);
			}));
		std::puts("OPAQUE_IMAGE_VALIDITY bounded_undecoded_source=preserved native_interpretation=deferred");
	}
	constexpr std::string_view PngToken =
		R"png("iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8\/9hAAAD5ElEQVR4nAXBCTQXBhgA8M\/DmHlJzhRGMpRCJA\/5wlJCU8+as0hyPhNJiG8SYTrkyDIpmRyFjMwcyciRUfvPbMhVGWJmIaJvvx9IuxrBTt9T5Hq6jCnuDRZc1oaOHB\/6pyifZauH0aRZGTx6XOj8YBbfnRRg16I0zIk4kIJ0CpuptCFsTDCjPdfOsk9eNabc+w\/Ka\/Xo9ydBvCwoRtWRcbCe0SC\/9558STwXK+X6oU9dkVa3O7G6WRra7O8G+KzCiu0aCEM66yGzb5l+fmXMw3NhKMoVoCM5QwfXb+EwTV\/M3lEADThKY\/aqLO7ihrons+FQWC+BwYAtHplIhOiFX+iWsBC3rt2NU8pRsFanhoyM59nF2gBjHYPhjkcptQdM8EyEJspcOA670vLI\/eYgg7mYI3jJXqJEtU4u3SaOz0w\/h4V9cbTBqZHRawVPBJtAcnQ4lSVVsiBzFpfydUGl3J+s6gvZt+Mlwj6DryjIIoPT7J7jQ2cpGPCxI6HQJNakVjyQKgxff4eUUXiOa3+sxaGmRRD51ZC0+0PY4e\/7GDo\/BXDY\/ShH+Ofg92f+hMfx8jR+9TBL5l5B\/ZIu+LJGgqJabDjveTy2DDXB5JsPJLVkyoYfRaCzTBXEfDpH4HHRB89n5MPd28PUVabMc3UuqNCeBWa9AvIck+aEWQcsWU2BHok2mlcQZSUNS7TQjwXv3XWUdGCJwa8yCC49KqbKrnHu+0sDV8c9Qf1tLtkI9XPgGkW8usEJqrXSqN+om8FSEjcf3A+2bgkU7NfM6eGAEPYijLKnKrjh3QyOiW4B8XW+pKtawIe2juIZE1XI2etGTYez+fWxXvwkSAb0Ir8gp8RUjkzvwJu3xABiP47iO\/I12L5pHmb0DEjGPJh32Zai+5EJiPPWpMKQ4\/w0Jg\/\/TRkE+etKZFpwhI89SMcLjc+g+OkagmTDOCzb0wgChxVacjVhFd9wtDpdCb5xs5R6WZcf5PjjH0WFsFL9ktSa1XhvjwcGDN6AK5N9VLUox5BxNAlqA1tp6KwwiyQgal87Bw55tRR6b5Gv1xpi\/ZMQGBXcJ7GRKd46o4WO709AuPhtuiE3xI\/UNyLkJV+hlqwunrwjgVIVNmDYEE\/OnU0c0\/cB81+ZQttcBE1zFa+TnEPj9dvBTTOQvtlRxD\/ga+y03wRQUpXFPY8FON8tDUoDDmQxkcLeC22YJCwK99da0m\/KsfxOpw6VjZfA0nonnXQM5W89yrEiYBp6I3QIqodzsX+6H2BZkTaLObGtbBoGq3VD+jZJ+sl0P7\/Yl4DCTs2g5QVkH2zOp6IjMSvpIdRlvqWRfH3+Hxex8NAmB0GMAAAAAElFTkSuQmCC")png";
	const auto Image = std::string(R"({"variants":[{"png":)") + std::string(PngToken) + "}]}";
	const auto Properties = std::string("{\"Assets\":[") + Image + "," + Image + "]}";
	const auto Source = UnknownRoot(Properties);
	const auto Document = ReadForm(Source, Catalog, {}, Policy);
	const auto Bytes = WriteForm(Document, Catalog, {}, Policy);
	CHECK(Bytes.find(Properties) != Bytes.npos);
	CHECK(ReadForm(Bytes, Catalog, {}, Policy) == Document);
	const auto Refuse = [&](const TFormLimits& Limits)
	{
		Error(
			[&]
			{
				WriteForm(Document, Catalog, Limits, Policy);
			},
			E::LimitExceeded, {}, false);
	};
	auto Limits = TFormLimits{};
	Limits.ImageDimension = 15;
	Refuse(Limits);
	Limits = {};
	Limits.PngBytes = 1052;
	Refuse(Limits);
	std::printf("7V_OPAQUE_IMAGES entries=2 png_bytes=2106 decoded_bytes=2048 exact_json=1\n");
}
