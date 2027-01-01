namespace
{
	// A frame's imports are relative to its own file. Collect them separately
	// from the host's declarations, which determine the choices in the inspector.
	void ResolveDesignerModules(
		TFormDocument& Document, const std::filesystem::path& Path, const TFormClassCatalog& Catalog, std::vector<std::string> Stack = {})
	{
		auto& Data = Document.GetData();
		if (Data.Nodes.front().Class == "TDataModule")
			Stack.push_back(Data.Nodes.front().Name);
		const auto Collect = [&](const TFormDocument& Owner, const std::filesystem::path& File)
		{
			for (const auto& [Name, Relative] : Owner.GetData().Modules)
			{
				auto [It, First] = Data.ModuleSources.try_emplace(Name);
				if (!First)
					continue;
				auto& Source = It->second;
				Source.SourcePath = (File.parent_path() / Wide(Relative)).lexically_normal();
				try
				{
					if (std::ranges::find(Stack, Name) != Stack.end())
						throw std::invalid_argument("Cyclic data module reference.");
					auto Dependency =
						ReadFormFile(Source.SourcePath, Catalog, Dcl::Detail::AuthoringLimits, TFormDocumentPolicy::DesignerPreserveUnknown);
					const auto& Root = Dependency.GetData().Nodes.front();
					if (Root.Class != "TDataModule" || Root.Name != Name)
						throw std::invalid_argument("Expected data module " + Name + ".");
					ResolveDesignerModules(Dependency, Source.SourcePath, Catalog, Stack);
					Source.Definition = std::make_shared<const TFormDocument>(std::move(Dependency));
				}
				catch (const std::exception&)
				{
					Source.Error = L"Cannot open data module " + Source.SourcePath.native() + L". " + ErrorText(std::current_exception());
				}
			}
		};
		Collect(Document, Path);
		for (auto& Item : Data.Nodes)
			if (Item.Frame && Item.InheritedFrom.empty())
			{
				auto Definition = std::make_shared<TFormDocument>(*Item.Frame->Definition);
				ResolveDesignerModules(*Definition, Item.Frame->SourcePath, Catalog, Stack);
				const auto& Sources = Definition->GetData().ModuleSources;
				Data.ModuleSources.insert(Sources.begin(), Sources.end());
				Item.Frame->Definition = std::move(Definition);
			}
	}

	void LoadDesignerModules(const TFormDocument& Document, TUiContext& Context, const TFormClassCatalog& Catalog,
		const std::shared_ptr<const TFormComponentSet>& Components, std::vector<TComponentRef<TDataModule>>& Roots, std::vector<TLoadedForm>& Graphs)
	{
		for (const auto& [Name, Source] : Document.GetData().ModuleSources)
		{
			if (!Source.Definition ||
				std::ranges::any_of(Roots,
					[&](const auto& Root)
					{
						return Root.Get()->GetName() == Name;
					}))
				continue;
			LoadDesignerModules(*Source.Definition, Context, Catalog, Components, Roots, Graphs);
			auto Plan = PrepareDesignerPreview(*Source.Definition, Catalog, Components);
			TFormLoadOptions Options;
			Options.Limits = Dcl::Detail::AuthoringLimits;
			Options.Mode = TConstructionMode::Design();
			Options.Components = Plan.Components;
			Options.DesignModules = Roots;
			const TDesignerPreviewFactoryScope Factory(Plan.Components);
			Graphs.push_back(LoadForm(Context, Plan.Document, Options));
			Roots.emplace_back(Graphs.back().GetModuleRoot());
		}
	}

	struct TDocumentTarget
	{
		const TFormDocument* Document = nullptr;
		std::string Id;
	};

	TDocumentTarget ReferenceTarget(const TFormDocument& Document, const TDocumentReference& Ref)
	{
		if (Ref.Id)
			return { &Document, *Ref.Id };
		const auto& Sources = Document.GetData().ModuleSources;
		const auto It = Sources.find(Ref.Module);
		if (It == Sources.end() || !It->second.Definition)
			return {};
		const auto& Module = *It->second.Definition;
		const auto* Item = &Module.GetData().Nodes.front();
		for (std::string_view Path = Ref.Path;;)
		{
			const auto Dot = Path.find('.');
			const auto Child = std::ranges::find_if(Item->Components,
				[&](const auto& Id)
				{
					const auto& Name = Node(Module, Id).Name;
					const auto Part = Path.substr(0, Dot);
					return Name.size() == Part.size() && _strnicmp(Name.data(), Part.data(), Part.size()) == 0;
				});
			if (Child == Item->Components.end())
				return {};
			Item = &Node(Module, *Child);
			if (Dot == Path.npos)
				return { &Module, Item->Id };
			Path.remove_prefix(Dot + 1);
		}
	}

	TDocumentReference ReferenceFromToken(std::string_view Token)
	{
		if (const auto Dot = Token.find('.'); Dot != Token.npos)
			return TDocumentReference(Token.substr(0, Dot), Token.substr(Dot + 1));
		return Token.empty() ? TDocumentReference{} : TDocumentReference(Token);
	}

	bool AllowedInModule(const TDesignerComponentEntry& Entry)
	{
		if (Entry.IsVisual() || Dcl::Detail::RequiresCommandRoot(*Entry.Type))
			return false;
		try
		{
			Entry.Type->ValidateOwner(TDataModule::StaticClass());
			return true;
		}
		catch (const std::invalid_argument&)
		{
			return false;
		}
	}
}

bool TDesignerShell::IsModule() const
{
	return Session_ && Session_->GetSnapshot().GetDocument().GetData().Nodes.front().Class == "TDataModule";
}

void TDesignerShell::AddModule()
{
	std::optional<std::filesystem::path> Path;
	{
		TModalCommandScope Modal(*this);
		Path = FramePathDecision_ ? FramePathDecision_() : OpenDialog_->Execute(*this);
	}
	if (!Path)
		return;
	TFormModuleSource Source;
	Source.SourcePath = Detail::CanonicalFormPath(std::filesystem::absolute(*Path).lexically_normal());
	auto Module = ReadFormFile(Source.SourcePath, Catalog_, Dcl::Detail::AuthoringLimits, TFormDocumentPolicy::DesignerPreserveUnknown);
	const auto& Host = Session_->GetSnapshot().GetDocument().GetData().Nodes.front();
	ResolveDesignerModules(Module, Source.SourcePath, Catalog_, Host.Class == "TDataModule" ? std::vector{ Host.Name } : std::vector<std::string>{});
	Source.Definition = std::make_shared<const TFormDocument>(std::move(Module));
	const auto Relative = SavedPath_.empty() ? Source.SourcePath.filename() : Source.SourcePath.lexically_relative(SavedPath_.parent_path());
	if (Relative.empty())
		throw std::invalid_argument("The module and its host must share a filesystem root.");
	auto Edit = Session_->BeginEdit("Add data module");
	Edit.AddModule(Utf8(Relative.generic_wstring()), std::move(Source));
	Session_->Commit(std::move(Edit));
}

void TDesignerShell::SyncModuleMenu(TActionClientItem& Submenu, TCommand Command)
{
	const auto& Modules = Session_->GetSnapshot().GetDocument().GetData().Modules;
	while (Submenu.GetComponentCount() > Modules.size())
	{
		auto& Item = Submenu.GetItem(Submenu.GetComponentCount() - 1);
		const auto Action = Item.GetAction();
		Submenu.Erase(Item);
		CommandActions_->Erase(*Action.Get());
	}
	std::size_t Index = 0;
	for (const auto& [ModuleName, File] : Modules)
	{
		if (Index == Submenu.GetComponentCount())
		{
			auto& Action = CommandActions_->Add();
			Submenu.AddItem().Action = TComponentRef<TAction>(Action);
		}
		auto& Action = *Submenu.GetItem(Index++).GetAction().Get();
		const auto Label = Wide(ModuleName);
		if (Action.GetCaption() == Label)
			continue;
		Action.Caption = Label;
		Action.GetOnExecute().BindRuntime(*this,
			[this, ModuleName, Command](TComponent&)
			{
				Perform(Command, nullptr, ModuleName);
			});
	}
}
