TTrendSeries TTrendGraph::GetSeries() const
{
	GetContext().CheckThread();
	return Style_.Series;
}

void TTrendGraph::SetSeries(const TTrendSeries& Value)
{
	CheckMutable();
	Detail::ValidateTrendSeries(Value);
	if (Value == Style_.Series)
		return;
	Style_.Series = Value;
	StyleChanged();
}

TTrendScale TTrendGraph::GetScale() const
{
	GetContext().CheckThread();
	return Style_.Scale;
}

void TTrendGraph::SetScale(const TTrendScale& Value)
{
	CheckMutable();
	Detail::ValidateTrendScale(Value);
	if (Value == Style_.Scale)
		return;
	Style_.Scale = Value;
	StyleChanged();
}

TOptionalTrendReferenceLine TTrendGraph::GetReferenceLine() const
{
	GetContext().CheckThread();
	return Style_.ReferenceLine;
}

void TTrendGraph::SetReferenceLine(const TOptionalTrendReferenceLine& Value)
{
	CheckMutable();
	Detail::ValidateTrendReferenceLine(Value);
	if (Style_.ReferenceLine == Value)
		return;
	Style_.ReferenceLine = Value;
	StyleChanged();
}

int TTrendGraph::GetGridRows() const
{
	GetContext().CheckThread();
	return Style_.GridRows;
}

void TTrendGraph::SetGridRows(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid GridRows.");
	if (Value == Style_.GridRows)
		return;
	Style_.GridRows = Value;
	StyleChanged();
}

int TTrendGraph::GetGridSpacingSamples() const
{
	GetContext().CheckThread();
	return Style_.GridSpacingSamples;
}

void TTrendGraph::SetGridSpacingSamples(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid GridSpacingSamples.");
	if (Value == Style_.GridSpacingSamples)
		return;
	Style_.GridSpacingSamples = Value;
	StyleChanged();
}

bool TTrendGraph::GetScrollGrid() const
{
	GetContext().CheckThread();
	return Style_.ScrollGrid;
}

void TTrendGraph::SetScrollGrid(bool Value)
{
	CheckMutable();

	if (Value == Style_.ScrollGrid)
		return;
	Style_.ScrollGrid = Value;
	StyleChanged();
}

TColorValue TTrendGraph::GetBackgroundColor() const
{
	GetContext().CheckThread();
	return Style_.BackgroundColor;
}

void TTrendGraph::SetBackgroundColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateTrendColor(Value);
	if (Value == Style_.BackgroundColor)
		return;
	Style_.BackgroundColor = Value;
	StyleChanged();
}

TColorValue TTrendGraph::GetGridColor() const
{
	GetContext().CheckThread();
	return Style_.GridColor;
}

void TTrendGraph::SetGridColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateTrendColor(Value);
	if (Value == Style_.GridColor)
		return;
	Style_.GridColor = Value;
	StyleChanged();
}

TColorValue TTrendGraph::GetFrameColor() const
{
	GetContext().CheckThread();
	return Style_.FrameColor;
}

void TTrendGraph::SetFrameColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateTrendColor(Value);
	if (Value == Style_.FrameColor)
		return;
	Style_.FrameColor = Value;
	StyleChanged();
}

bool TTrendGraph::GetShowFrame() const
{
	GetContext().CheckThread();
	return Style_.ShowFrame;
}

void TTrendGraph::SetShowFrame(bool Value)
{
	CheckMutable();

	if (Value == Style_.ShowFrame)
		return;
	Style_.ShowFrame = Value;
	StyleChanged();
}

int TTrendGraph::GetVisibleSamples() const
{
	GetContext().CheckThread();
	return Style_.VisibleSamples;
}

void TTrendGraph::SetVisibleSamples(int Value)
{
	CheckMutable();
	if (Value < 2)
		throw std::invalid_argument("Invalid VisibleSamples.");
	if (Value == Style_.VisibleSamples)
		return;
	Style_.VisibleSamples = Value;
	StyleChanged();
}

TTrendRendering TTrendGraph::GetRendering() const
{
	GetContext().CheckThread();
	return Style_.Rendering;
}

void TTrendGraph::SetRendering(TTrendRendering Value)
{
	CheckMutable();
	if (Value != TTrendRendering::Aliased && Value != TTrendRendering::Antialiased)
		throw std::invalid_argument("Unknown trend rendering mode.");
	if (Value == Style_.Rendering)
		return;
	Style_.Rendering = Value;
	StyleChanged();
}

struct TTrendGraph::TMetadata
{
	static void Published(TComponent& Owner)
	{
		static_cast<TTrendGraph&>(Owner).StyleChanged();
	}

	template<auto Member, auto Get, auto Set>
	static void Add(std::vector<TPropertyDescriptor>& Props, std::vector<TPropertyAssignment>& Defaults, const TTrendStyle& Initial, const char* Name,
		const wchar_t* Description)
	{
		using V = std::remove_cvref_t<decltype(Initial.*Member)>;
		using Encoded = std::conditional_t<std::same_as<V, int>, std::int64_t, V>;
		auto Validate = +[]([[maybe_unused]] const TPropertyValue& Value)
		{
			if constexpr (std::same_as<V, int>)
			{
				constexpr int Minimum = Member == &TTrendStyle::VisibleSamples ? 2 : 0;
				const auto N = std::get<Encoded>(Value);
				if (N < Minimum || !std::in_range<int>(N))
					throw std::invalid_argument("Invalid trend graph dimension.");
			}
			else if constexpr (std::same_as<V, TColorValue>)
			{
				Detail::ValidateTrendColor(std::get<V>(Value));
			}
		};
		auto Prepare =
			+[](TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
		{
			auto& Graph = Detail::DescriptorReceiver<TTrendGraph>(Owner);
			return std::make_unique<Detail::TPreparedStoredField<V, Published>>(
				Graph, Graph.Style_.*Member, static_cast<V>(std::get<Encoded>(Values.front())));
		};
		auto P = MakeProperty<TTrendGraph, Encoded, Get, Set>(Name, nullptr, TPropertyRole::PersistentValue, Validate, Description, {}, Prepare)
					 .WithCategory(TPropertyCategory::Appearance);
		if constexpr (std::same_as<V, TTrendSeries>)
			Props.push_back(P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::TrendSeries)));
		else if constexpr (std::same_as<V, TOptionalTrendReferenceLine>)
			Props.push_back(P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::TrendReferenceLine)));
		else if constexpr (std::same_as<V, TTrendScale>)
			Props.push_back(P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::TrendScale)));
		else if constexpr (std::same_as<V, TColorValue>)
			Props.push_back(P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)));
		else
			Props.push_back(std::move(P));
		Defaults.emplace_back(Name, static_cast<Encoded>(Initial.*Member));
	}
};

const TClassDescriptor& TTrendGraph::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TTrendGraph;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		const TTrendStyle Initial;
		const std::array Modes{ TPropertyChoice{ std::int64_t{ 0 }, L"Aliased" }, TPropertyChoice{ std::int64_t{ 1 }, L"Antialiased" } };
		Props.push_back(TPropertyDescriptor(
			"Rendering", TValueKind::Integer,
			[](const TComponent& O) -> TPropertyValue
			{
				return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetRendering());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetRendering(static_cast<TTrendRendering>(std::get<std::int64_t>(V)));
			},
			nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& V)
			{
				auto N = std::get<std::int64_t>(V);
				if (N < 0 || N > 1)
					throw std::invalid_argument("Unknown trend rendering mode.");
			},
			nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Draw lines and fill edges with stair steps or antialiased.", Modes, TReferenceLoadPhase::References, nullptr,
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Graph = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<TTrendRendering, TMetadata::Published>>(
					Graph, Graph.Style_.Rendering, static_cast<TTrendRendering>(std::get<std::int64_t>(V.front())));
			}).WithCategory(TPropertyCategory::Appearance));
		Defaults.emplace_back("Rendering", static_cast<std::int64_t>(Initial.Rendering));
		TMetadata::Add<&TTrendStyle::Series, &C::GetSeries, &C::SetSeries>(
			Props, Defaults, Initial, "Series", L"Line and fill styles in history series order.");
		TMetadata::Add<&TTrendStyle::ReferenceLine, &C::GetReferenceLine, &C::SetReferenceLine>(
			Props, Defaults, Initial, "ReferenceLine", L"A horizontal marker at a percentage of the vertical scale.");
		TMetadata::Add<&TTrendStyle::Scale, &C::GetScale, &C::SetScale>(Props, Defaults, Initial, "Scale", L"Vertical range and automatic scaling.");
		TMetadata::Add<&TTrendStyle::GridRows, &C::GetGridRows, &C::SetGridRows>(
			Props, Defaults, Initial, "GridRows", L"Number of horizontal grid divisions.");
		TMetadata::Add<&TTrendStyle::GridSpacingSamples, &C::GetGridSpacingSamples, &C::SetGridSpacingSamples>(
			Props, Defaults, Initial, "GridSpacingSamples", L"Sample intervals between vertical grid lines. Zero hides them.");
		TMetadata::Add<&TTrendStyle::ScrollGrid, &C::GetScrollGrid, &C::SetScrollGrid>(
			Props, Defaults, Initial, "ScrollGrid", L"Scroll the vertical grid as samples arrive.");
		TMetadata::Add<&TTrendStyle::BackgroundColor, &C::GetBackgroundColor, &C::SetBackgroundColor>(
			Props, Defaults, Initial, "BackgroundColor", L"Plot background color.");
		TMetadata::Add<&TTrendStyle::GridColor, &C::GetGridColor, &C::SetGridColor>(Props, Defaults, Initial, "GridColor", L"Grid line color.");
		TMetadata::Add<&TTrendStyle::FrameColor, &C::GetFrameColor, &C::SetFrameColor>(Props, Defaults, Initial, "FrameColor", L"Border color.");
		TMetadata::Add<&TTrendStyle::ShowFrame, &C::GetShowFrame, &C::SetShowFrame>(
			Props, Defaults, Initial, "ShowFrame", L"Draw a border around the graph.");
		TMetadata::Add<&TTrendStyle::VisibleSamples, &C::GetVisibleSamples, &C::SetVisibleSamples>(
			Props, Defaults, Initial, "VisibleSamples", L"Number of sample slots across the plot.");
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 100 } });
		std::vector<TEventDescriptor> Events{ MakeEvent<C, &C::GetOnScaleChange>(
			"OnScaleChange", L"Raised when the effective scale maximum changes.") };
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props), std::move(Events), TClassConstruction::Concrete,
			std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}
