// Private presentation data and controls. None are added to the active catalog.
namespace
{
	thread_local const TClassDescriptor* PreviewFactoryDescriptor = nullptr;

	class TPreviewPlaceholder final : public TCustomControl
	{
	public:
		TPreviewPlaceholder(TConstructionKey Key, const TClassDescriptor& Descriptor)
			: TCustomControl(Key)
			, Descriptor_(Descriptor)
		{
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return Descriptor_.GetIdentity();
		}

	private:
		const TClassDescriptor& Descriptor_;

	protected:
		void Paint(HDC Dc, const RECT&) override
		{
			RECT Bounds{};
			if (!GetClientRect(GetHandle(), &Bounds))
				throw std::system_error(GetLastError(), std::system_category(), "Preview placeholder bounds");
			if (Bounds.right <= Bounds.left || Bounds.bottom <= Bounds.top)
				return;
			if (!FillRect(Dc, &Bounds, ::Dcl::SystemColorBrush(COLOR_BTNFACE)) || !FrameRect(Dc, &Bounds, ::Dcl::SystemColorBrush(COLOR_3DSHADOW)))
				throw std::runtime_error("Cannot paint preview placeholder.");
			Bounds.left += 5;
			Bounds.top += 4;
			Bounds.right -= 5;
			Bounds.bottom -= 4;
			const auto Text = GetCaption();
			SetBkMode(Dc, TRANSPARENT);
			::SetTextColor(Dc, ::Dcl::SystemColor(COLOR_WINDOWTEXT));
			DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Bounds, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
		}
	};

	std::string PreviewClassName(const TFormComponentSet& Origin)
	{
		std::string Name = "_DclDesignerPreview";
		std::size_t Index = 0;
		while (Origin.GetRegistry().Find(Name))
			Name = "_DclDesignerPreview" + std::to_string(++Index);
		return Name;
	}

	std::vector<TFormComponentRegistration> PreviewRegistrations(
		std::span<const TFormComponentRegistration> Original, const TClassDescriptor& Descriptor)
	{
		std::vector<TFormComponentRegistration> Entries(Original.begin(), Original.end());
		Entries.push_back({ &Descriptor, &typeid(TPreviewPlaceholder), "DclDesigner::TPreviewPlaceholder", "designer/app/preview_projection.hpp",
			+[](const TConstructionContext& Context) -> TComponentPtr<TComponent>
			{
				return MakeComponent<TPreviewPlaceholder>(Context, TDesignerPreviewFactoryScope::CurrentDescriptor());
			} });
		return Entries;
	}

	struct TPreviewComponents
	{
		std::shared_ptr<const TFormComponentSet> Origin;
		const TClassIdentity Identity;
		const TClassDescriptor Descriptor;
		std::shared_ptr<const TFormComponentSet> Projection;

		TPreviewComponents(std::shared_ptr<const TFormComponentSet> Origin, std::span<const TFormComponentRegistration> Registrations)
			: Origin(Origin)
			, Identity(PreviewClassName(*Origin), &TCustomControl::StaticIdentity(),
				  []
				  {
					  auto Traits = TCustomControl::StaticIdentity().GetTraits();
					  Traits.Construction = TClassConstruction::Concrete;
					  Traits.Visual.AcceptsChildren = true;
					  Traits.Layout = GetCustomControlLayoutMetadata().Capabilities;
					  return Traits;
				  }())
			, Descriptor(Identity, &TCustomControl::StaticClass(),
				  std::vector(GetCustomControlLayoutMetadata().Properties.begin(), GetCustomControlLayoutMetadata().Properties.end()), {},
				  TClassConstruction::Concrete,
				  std::vector(GetCustomControlLayoutMetadata().Defaults.begin(), GetCustomControlLayoutMetadata().Defaults.end()), {},
				  TVisualCapabilities{ true, true, false }, nullptr, nullptr, nullptr, {}, GetCustomControlLayoutMetadata().Capabilities)
			, Projection(CreateFullFormComponentSet(PreviewRegistrations(Registrations, Descriptor)))
		{
		}
	};

	template<class T>
	auto& PreviewNode(T& Document, std::string_view Id)
	{
		for (auto& N : Document.GetData().Nodes)
			if (N.Id == Id)
				return N;
		throw std::invalid_argument("Unknown preview component ID.");
	}

	std::optional<std::string_view> PreviewOwner(const TFormDocument& Document, std::string_view Id)
	{
		for (const auto& N : Document.GetData().Nodes)
			if (std::find(N.Components.begin(), N.Components.end(), Id) != N.Components.end())
				return N.Id;
		return {};
	}

	TControlGeometry PreviewGeometry(const TFormNode& Node, std::size_t Index, bool Root)
	{
		if (!Node.Opaque)
			for (const auto& Property : Node.Properties)
				if (Property.Name == "Geometry")
				{
					const auto& Geometry = std::get<TControlGeometry>(Property.Value);
					if (const auto* Form = std::get_if<TFormGeometry>(&Geometry))
						return *Form;
					if (const auto* Child = std::get_if<TChildGeometry>(&Geometry))
						return TChildGeometry{ Child->Position, Child->Width.value_or(180), Child->Height.value_or(72) };
				}
		if (Root)
			return TFormGeometry{ { 0, 0 }, { 640, 480 } };
		return TChildGeometry{ { 12 + static_cast<int>(Index % 4) * 28, 12 + static_cast<int>(Index % 5) * 24 }, 180, 72 };
	}

	std::string PreviewCaption(const TFormNode& Node, TPreviewKind Kind)
	{
		auto Label = DisplayWide(Node.Class);
		Label += L"\n" + Wide(Node.Name) + (Kind == TPreviewKind::Unavailable ? L"\nUnavailable" : L"\nPreview blocked");
		return Utf8(Label);
	}

	void ProjectPlaceholder(
		TFormNode& Node, const TFormNode& Original, TPreviewKind Kind, std::size_t Index, bool Root, std::string_view PlaceholderClass)
	{
		Node.Opaque.reset();
		Node.Properties.clear();
		Node.Events.clear();
		Node.Class = Root ? "TForm" : Original.HasParent ? std::string(PlaceholderClass) : "TComponent";
		if (!Original.HasParent)
			return;
		Node.Properties.emplace_back("Geometry", PreviewGeometry(Original, Index, Root));
		Node.Properties.emplace_back("Caption", PreviewCaption(Original, Kind));
	}

	std::string PreviewRefusal(const TFormError& Error, const TFormDocument& Original, std::span<const TPreviewEntry> Entries,
		std::span<const Detail::TFormValidationDependency> Dependencies)
	{
		const auto& D = Error.GetDiagnostic();
		const auto& Consumer = PreviewNode(Original, D.ComponentId);
		std::string Expected = D.Expected, Cause;
		if (D.Cause)
			try
			{
				std::rethrow_exception(D.Cause);
			}
			catch (const TComponentGraphError& Failure)
			{
				switch (Failure.GetKind())
				{
					case TComponentGraphErrorKind::Ownership:
						Expected = "Valid graph ownership";
						break;
					case TComponentGraphErrorKind::Property:
						Expected = "Valid graph property";
						break;
					case TComponentGraphErrorKind::Reference:
						Expected = "Compatible graph reference";
						break;
					case TComponentGraphErrorKind::Event:
						Expected = "Valid graph event";
						break;
				}
				Cause = "Graph validation rejected";
				if (!Failure.GetField().empty())
					Cause += " field " + std::string(Failure.GetField());
			}
			catch (const std::invalid_argument&)
			{
				Cause = "Component validation rejected the private representation";
			}
			catch (const std::exception&)
			{
				Cause = "Component validation failed for the private representation";
			}
			catch (...)
			{
				Cause = "Nonstandard component validation failure";
			}
		auto Text = "Preview blocked for " + Consumer.Name + " [" + Consumer.Id + "] class " + Consumer.Class + " at " + D.Path + ": " + Expected;
		if (!Cause.empty())
			Text += ". " + Cause + ".";
		const auto Append = [&](std::string_view Id, std::string_view Rule)
		{
			const auto& Entry = PreviewEntry(Entries, Id);
			if (Entry.Kind == TPreviewKind::Actual)
				return;
			const auto& Dependency = PreviewNode(Original, Id);
			Text += " " + std::string(Rule) + " needs " + Dependency.Name + " [" + Dependency.Id + "] class " + Dependency.Class +
				(Entry.Kind == TPreviewKind::Unavailable ? " (unavailable)." : " (preview blocked).");
		};
		if (const auto Owner = PreviewOwner(Original, Consumer.Id))
			Append(*Owner, "Owner");
		if (Consumer.Parent.Id)
			Append(*Consumer.Parent.Id, "Parent");
		for (const auto& Id : Consumer.Components)
			Append(Id, "Composition");
		for (const auto& P : Consumer.Properties)
			if (const auto* Ref = std::get_if<TDocumentReference>(&P.Value); Ref && Ref->Id)
				Append(*Ref->Id, P.Name);
		for (const auto& Dependency : Dependencies)
			if (Dependency.Consumer == Consumer.Id)
				Append(Dependency.Dependency, Dependency.Rule);
		return Text;
	}
}

TDesignerPreviewFactoryScope::TDesignerPreviewFactoryScope(std::shared_ptr<const TFormComponentSet> Components)
	: Components_(std::move(Components))
	, Previous_(PreviewFactoryDescriptor)
{
	const TClassDescriptor* Descriptor = nullptr;
	for (const auto& Binding : Components_->GetBindings())
		if (*Binding.CppIdentity == typeid(TPreviewPlaceholder))
		{
			Descriptor = Binding.Type;
			break;
		}
	PreviewFactoryDescriptor = Descriptor;
}

TDesignerPreviewFactoryScope::~TDesignerPreviewFactoryScope() noexcept
{
	PreviewFactoryDescriptor = Previous_;
}

const TClassDescriptor& TDesignerPreviewFactoryScope::CurrentDescriptor()
{
	if (!PreviewFactoryDescriptor)
		throw std::logic_error("Private preview factory requires its owning descriptor scope.");
	return *PreviewFactoryDescriptor;
}

const TPreviewEntry& PreviewEntry(std::span<const TPreviewEntry> Entries, std::string_view Id)
{
	for (const auto& Entry : Entries)
		if (Entry.OriginalId == Id)
			return Entry;
	throw std::invalid_argument("Unknown preview mapping.");
}

void HostFramePreview(TDesignerPreviewPlan& Plan)
{
	auto& Data = Plan.Document.GetData();
	if (Data.Nodes.front().Class != "TFrame")
		return;
	auto& Frame = Data.Nodes.front();
	const auto Geometry = std::ranges::find(Frame.Properties, "Geometry", &TFormProperty::Name);
	auto Bounds = std::get<TChildGeometry>(std::get<TControlGeometry>(Geometry->Value));
	const auto Size = TLogicalSize{ Bounds.Width.value_or(400), Bounds.Height.value_or(300) };
	TFormNode Host;
	Host.Class = "TForm";
	Host.Name = "FramePreview";
	Host.HasParent = true;
	std::vector<std::string> Used;
	for (const auto& Node : Data.Nodes)
		Used.push_back(Node.Id);
	Host.Id = Dcl::Detail::TDocumentCounter{}.Next(Used);
	Host.Properties.emplace_back("Geometry", TControlGeometry{ TFormGeometry{ { 0, 0 }, Size } });
	Host.Components.push_back(Frame.Id);
	Bounds.Position = { 0, 0 };
	Geometry->Value = TControlGeometry{ Bounds };
	Frame.Parent = TDocumentReference(Host.Id);
	Data.ZOrder.emplace_back(Host.Id).Children.push_back(Frame.Id);
	Data.Root = Host.Id;
	Data.Nodes.insert(Data.Nodes.begin(), Host);
}

TDesignerPreviewPlan PrepareDesignerPreview(
	const TFormDocument& Input, const TFormClassCatalog& Catalog, std::shared_ptr<const TFormComponentSet> Components)
{
	const auto Validated = Detail::NormalizePreservedWithDependencies(Input, Catalog, {});
	const auto& Source = Validated.Document;
	TDesignerPreviewPlan Plan;
	Plan.Components = Components;
	Plan.Document = Source;
	Plan.Entries.reserve(Source.GetData().Nodes.size());
	bool Opaque = false;
	for (const auto& N : Source.GetData().Nodes)
	{
		auto& Entry = Plan.Entries.emplace_back();
		Entry.OriginalId = N.Id;
		Entry.ProjectionId = N.Id;
		if (N.Opaque)
		{
			Opaque = true;
			Entry.Kind = TPreviewKind::Unavailable;
			Entry.Reason = "Class " + N.Class + " is unavailable.";
		}
	}
	if (!Opaque)
	{
		HostFramePreview(Plan);
		return Plan;
	}
	std::vector<TFormComponentRegistration> Registrations;
	const auto Builtin = GetBuiltinFormComponents();
	for (const auto& B : Components->GetBindings())
		if (!Builtin->FindClass(B.Type->GetName()))
			Registrations.push_back({ B.Type, B.CppIdentity, B.CppType, B.Header, Components->GetRegistry().GetFactory(*B.Type), B.DefaultFactory,
				B.FactorySymbol, B.FactoryHeader });
	const auto Lease = std::make_shared<TPreviewComponents>(Components, Registrations);
	Plan.Components = std::shared_ptr<const TFormComponentSet>(Lease, Lease->Projection.get());
	const auto Marked = [&](std::string_view Id)
	{
		return PreviewEntry(Plan.Entries, Id).Kind != TPreviewKind::Actual;
	};
	const auto Affected = [&](const TFormNode& Node)
	{
		if (Node.Parent.Id && Marked(*Node.Parent.Id))
			return true;
		if (const auto Owner = PreviewOwner(Source, Node.Id); Owner && Marked(*Owner))
			return true;
		for (const auto& Child : Node.Components)
			if (Marked(Child))
				return true;
		for (const auto& P : Node.Properties)
			if (const auto* Ref = std::get_if<TDocumentReference>(&P.Value); Ref && Ref->Id && Marked(*Ref->Id))
				return true;
		return std::any_of(Validated.Dependencies.begin(), Validated.Dependencies.end(),
			[&](const auto& Dependency)
			{
				return Dependency.Consumer == Node.Id && Marked(Dependency.Dependency);
			});
	};
	// Each additional pass marks a previously actual consumer as blocked.
	// No native graph is built until the complete presentation data validates.
	for (;;)
	{
		auto Candidate = Source;
		bool Rebuild = false;
		for (std::size_t I = 0; I < Plan.Entries.size(); ++I)
		{
			auto& Entry = Plan.Entries[I];
			auto& N = Candidate.GetData().Nodes[I];
			Entry.OmittedReferences.clear();
			if (Entry.Kind != TPreviewKind::Actual)
			{
				ProjectPlaceholder(N, Source.GetData().Nodes[I], Entry.Kind, I, N.Id == Source.GetData().Root, Lease->Identity.GetName());
				if (N.Parent.Id && !Marked(*N.Parent.Id))
				{
					auto& Nodes = Candidate.GetData().Nodes;
					auto Container = std::ranges::find(Nodes, *N.Parent.Id, &TFormNode::Id);
					if (Detail::IsGridParent(Catalog, *Container))
					{
						const auto& Original = Source.GetData().Nodes[I];
						auto Preferred = Detail::DocumentCell(Original);
						if (Original.Opaque)
						{
							for (const auto& Property : Original.Opaque->GetProperties())
							{
								int Position;
								const auto Text = Property.GetJson();
								const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Position);
								if (Error != std::errc{} || End != Text.data() + Text.size())
									continue;
								if (Property.GetName() == "Column")
									Preferred.Column = Position;
								if (Property.GetName() == "Row")
									Preferred.Row = Position;
								if (Property.GetName() == "ColumnSpan" && Position > 0)
									Preferred.ColumnSpan = Position;
								if (Property.GetName() == "RowSpan" && Position > 0)
									Preferred.RowSpan = Position;
							}
						}
						Detail::PlaceDocumentChild(Candidate.GetData(), *Container, N, Preferred);
					}
				}
				if (N.HasParent &&
					std::none_of(Candidate.GetData().ZOrder.begin(), Candidate.GetData().ZOrder.end(),
						[&](const auto& Order)
						{
							return Order.Container == N.Id;
						}))
					Candidate.GetData().ZOrder.emplace_back(N.Id);
				continue;
			}
			for (auto& P : N.Properties)
				if (auto* Ref = std::get_if<TDocumentReference>(&P.Value); Ref && Ref->Id && Marked(*Ref->Id))
				{
					const auto* Property = Detail::RequireEditingClass(Catalog, N, "prepare preview").FindProperty(P.Name);
					const auto* Default = Detail::RequireEditingClass(Catalog, N, "prepare preview").FindDefault(P.Name);
					const auto* Reference = Default ? std::get_if<TComponentRef<TComponent>>(Default) : nullptr;
					if (!Reference || Reference->GetIdentity())
					{
						Entry.Kind = TPreviewKind::Blocked;
						Entry.Reason = "Preview blocked: " + P.Name + " has no valid empty reference default.";
						Rebuild = true;
						break;
					}
					Property->Validate(*Default);
					P.Value = TDocumentReference{};
					Entry.OmittedReferences.push_back(P.Name);
				}
		}
		// A newly blocked consumer is rebuilt as a placeholder on the next pass.
		if (Rebuild)
			continue;
		try
		{
			Plan.Document = NormalizeForm(Candidate, Plan.Components->GetCatalog());
			HostFramePreview(Plan);
			return Plan;
		}
		catch (const TFormError& Error)
		{
			const auto& Id = Error.GetDiagnostic().ComponentId;
			const auto At = std::find_if(Plan.Entries.begin(), Plan.Entries.end(),
				[&](const auto& Entry)
				{
					return Entry.OriginalId == Id;
				});
			if (At == Plan.Entries.end() || At->Kind != TPreviewKind::Actual || !Affected(PreviewNode(Source, Id)))
				throw;
			At->Reason = PreviewRefusal(Error, Source, Plan.Entries, Validated.Dependencies);
			At->Kind = TPreviewKind::Blocked;
		}
	}
}
