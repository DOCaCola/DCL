#define UNKNOWN_PACKAGE_CHECK(E)                                                                                                                     \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

class TDesignerUserData
{
	std::wstring Before_;

public:
	explicit TDesignerUserData(const Fs::path& Value)
	{
		const auto Size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
		UNKNOWN_PACKAGE_CHECK(Size);
		Before_.resize(Size);
		UNKNOWN_PACKAGE_CHECK(GetEnvironmentVariableW(L"LOCALAPPDATA", Before_.data(), Size) == Size - 1);
		Before_.resize(Size - 1);
		UNKNOWN_PACKAGE_CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", Value.c_str()));
	}

	~TDesignerUserData()
	{
		if (!SetEnvironmentVariableW(L"LOCALAPPDATA", Before_.c_str()))
			std::terminate();
	}
};

template<unsigned Phase>
struct TSettingsDesignerTag
{
	struct TState
	{
		Detail::TResolvedPackageSelection Selection;
		TComponentPackages Packages;
	};

	static const TState& State()
	{
		static const auto State = []
		{
			Detail::TPackageOptions Options;
			if constexpr (Phase == 2)
				Options.Selection = Detail::TPackageSelection::Disabled;
			auto Selection = Options.Resolve(true);
			auto Packages = LoadComponentPackages(Selection.Paths, {}, {}, Selection.ExpectedIds);
			return TState{ std::move(Selection), std::move(Packages) };
		}();
		return State;
	}

	static TDesignerHostOptions HostOptions()
	{
		const auto& Profile = State();
		TDesignerHostOptions Options;
		Options.Components = Profile.Packages.GetComponents();
		Options.AdditionalPresentation = Profile.Packages.GetPresentation();
		Options.PackageConfigurationPath = Profile.Selection.SettingsPath;
		return Options;
	}
};

std::string UnknownPackageBytes(const Fs::path& Path)
{
	std::ifstream File(Path, std::ios::binary);
	UNKNOWN_PACKAGE_CHECK(File.good());
	return { std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
}

void UnknownPackageWorkflow()
{
	namespace Data = UnknownPackageFixture;
	const auto Library = ::PackageFixturePaths::dcl_meter_package_test;
	UNKNOWN_PACKAGE_CHECK(!GetModuleHandleW(Library.filename().c_str()));
	const TDesignerUserData Environment(Directory / L"local");
	const auto Settings = DefaultComponentPackageConfigurationPath();
	Fs::create_directories(Settings.parent_path());
	const auto Input = Directory / L"input.dclForm", Saved = Directory / L"disabled-saved.dclForm", Restored = Directory / L"restored.dclForm";
	const auto Bad = Directory / L"invalid-restored.dclForm";
	{
		std::ofstream Out(Input, std::ios::binary);
		Out << Data::Text();
		Out.close();
		UNKNOWN_PACKAGE_CHECK(Out.good());
	}
	const auto Configure = [&](bool Enabled)
	{
		WriteComponentPackageConfiguration(Settings, { { { "dcl.example.meter", Library, Enabled } } });
	};
	Configure(false);
	{
		TDesignerFixture<TSettingsDesignerTag<0>> F;
		auto& S = *F.Shell;
		const auto& Profile = TSettingsDesignerTag<0>::State();
		UNKNOWN_PACKAGE_CHECK(Profile.Selection.SettingsPath == Settings && Profile.Packages.GetPackages().empty());
		UNKNOWN_PACKAGE_CHECK(!GetModuleHandleW(Library.filename().c_str()));
		CustomOpen(F, Input);
		F.Select(Data::Meter);
		Access::Settle(S);
		const auto Original = F.Snapshot();
		UNKNOWN_PACKAGE_CHECK(Node(Original.GetDocument(), Data::Meter).Opaque && Node(Original.GetDocument(), Data::Second).Opaque);
		UNKNOWN_PACKAGE_CHECK(F.Control<TPropertyGrid>("PropertiesGrid").FindRow("opaque:class")->Value == L"TExampleMeter");
		UNKNOWN_PACKAGE_CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Level"));
		F.Type("Name", L"MeterRenamed");
		F.Commit();
		F.Select(Data::Button);
		F.Type("Caption", L"Known after");
		F.Type("Geometry.x", L"48");
		F.Type("Geometry.width", L"180");
		F.Type("OnClick", L"KnownClick");
		F.Commit();
		Access::Settle(S);
		F.Select(Data::List);
		bool Opened = false;
		ListEdit(F, TListDataEditorKind::Items,
			[&](auto& E)
			{
				Opened = true;
				UNKNOWN_PACKAGE_CHECK(Access::ListEditorReady(E) && !IsWindowVisible(E.GetHandle()));
				ListSelect(E, 0);
				ListField(E, "ItemText", L"Edited item");
				ListButton(E, "ListOK");
			});
		UNKNOWN_PACKAGE_CHECK(Opened);
		F.Path(Saved);
		F.Click(K::SaveAs);
		UNKNOWN_PACKAGE_CHECK(!F.Session().IsContentModified());
		const auto Bytes = UnknownPackageBytes(Saved);
		for (const auto Span : { Data::MeterClass, Data::MeterProperties, Data::MeterEvents, Data::SecondProperties, Data::SecondEvents })
			UNKNOWN_PACKAGE_CHECK(Bytes.find(Span) != Bytes.npos);
		UNKNOWN_PACKAGE_CHECK(Node(F.Snapshot().GetDocument(), Data::Meter).Opaque == Node(Original.GetDocument(), Data::Meter).Opaque);
		UNKNOWN_PACKAGE_CHECK(Node(F.Snapshot().GetDocument(), Data::Second).Opaque == Node(Original.GetDocument(), Data::Second).Opaque);
		UNKNOWN_PACKAGE_CHECK(ListDocumentItems(F.Snapshot().GetDocument(), Data::List).Get(0).Text == "Edited item");
		Configure(true);
		F.Click(K::RetryPreview);
		F.Select(Data::Meter);
		UNKNOWN_PACKAGE_CHECK(!Access::Catalog(S).GetFormCatalog().Find("TExampleMeter") && Node(F.Snapshot().GetDocument(), Data::Meter).Opaque);
		UNKNOWN_PACKAGE_CHECK(!GetModuleHandleW(Library.filename().c_str()));
		CustomClean(F);
	}
	{
		TDesignerFixture<TSettingsDesignerTag<1>> F;
		auto& S = *F.Shell;
		const auto& Profile = TSettingsDesignerTag<1>::State();
		UNKNOWN_PACKAGE_CHECK(Profile.Selection.SettingsPath == Settings && Profile.Packages.GetPackages().size() == 1);
		UNKNOWN_PACKAGE_CHECK(GetModuleHandleW(Library.filename().c_str()) == Profile.Packages.GetPackages()[0].Module);
		CustomOpen(F, Saved);
		F.Select(Data::Meter);
		Access::Settle(S);
		auto& Meter = CustomPreview(F, Data::Meter);
		auto& Second = CustomPreview(F, Data::Second);
		const auto& Type = Profile.Packages.GetComponents()->Describe(Meter);
		UNKNOWN_PACKAGE_CHECK(&Type == Profile.Packages.GetComponents()->GetCatalog().Find("TExampleMeter"));
		// The test executable and the loaded package each define their own meter identity.
		UNKNOWN_PACKAGE_CHECK(&Type.GetIdentity() != &DclExample::TMeter::StaticIdentity());
		UNKNOWN_PACKAGE_CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Access::Preview(S).GetReference<DclExample::TMeter>(Data::Meter);
			}));
		const TMeterProperties Fields{ Type };
		UNKNOWN_PACKAGE_CHECK(!Node(F.Snapshot().GetDocument(), Data::Meter).Opaque && !Node(F.Snapshot().GetDocument(), Data::Second).Opaque);
		UNKNOWN_PACKAGE_CHECK(Fields.Level(Meter) == 67 && Fields.Emphasized(Meter) && Meter.GetCaption() == L"Package meter");
		UNKNOWN_PACKAGE_CHECK(Fields.Level(Second) == 31 && !Fields.Emphasized(Second) && Second.GetCaption() == L"Second meter");
		UNKNOWN_PACKAGE_CHECK(Fields.Binding(Meter) == TEventBindingKind::Empty);
		UNKNOWN_PACKAGE_CHECK(
			Node(F.Snapshot().GetDocument(), Data::Meter).Name == "MeterRenamed" && F.Row("OnLevelChange").Value == L"MeterChanged");
		const auto Button = Access::Preview(S).GetReference<TButton>(Data::Button);
		UNKNOWN_PACKAGE_CHECK(Button.Get()->GetCaption() == L"Known after" &&
			std::get<Dcl::TChildGeometry>(Button.Get()->GetGeometry()).Position.X == 48 &&
			std::get<Dcl::TChildGeometry>(Button.Get()->GetGeometry()).Width.value() == 180);
		UNKNOWN_PACKAGE_CHECK(
			Node(F.Snapshot().GetDocument(), Data::Button).Events == std::vector<TFormEvent>{ TFormEvent("OnClick", "KnownClick") });
		UNKNOWN_PACKAGE_CHECK(Access::Preview(S).GetReference<TListView>(Data::List).Get()->GetItems().Get(0).Text == L"Edited item");
		F.Type("Level", L"73");
		F.Type("OnLevelChange", L"RestoredMeterChanged");
		F.Commit();
		Access::Settle(S);
		UNKNOWN_PACKAGE_CHECK(Fields.Level(CustomPreview(F, Data::Meter)) == 73 && F.Row("OnLevelChange").Value == L"RestoredMeterChanged");
		F.Path(Restored);
		F.Click(K::SaveAs);
		const auto Stable = F.Snapshot();
		const auto History = F.Session().GetUndoCount(), Redo = F.Session().GetRedoCount();
		const auto Selection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
		const auto Path = Access::Path(S);
		const auto Native = Access::Preview(S).GetReference(Data::Meter);
		auto Invalid = UnknownPackageBytes(Saved);
		constexpr std::string_view Before = R"("Level":67)", After = R"("Level":101)";
		const auto At = Invalid.find(Before);
		UNKNOWN_PACKAGE_CHECK(At != Invalid.npos);
		Invalid.replace(At, Before.size(), After);
		{
			std::ofstream Out(Bad, std::ios::binary);
			Out << Invalid;
			Out.close();
			UNKNOWN_PACKAGE_CHECK(Out.good());
		}
		bool Exact = false;
		try
		{
			ReadForm(Invalid, Profile.Packages.GetComponents()->GetCatalog(), {}, TFormDocumentPolicy::DesignerPreserveUnknown);
		}
		catch (const TFormError& Error)
		{
			const auto& D = Error.GetDiagnostic();
			Exact = D.ComponentId == Data::Meter && D.ComponentClass == "TExampleMeter" && D.Path == "/root/components/0/properties/Level" && D.Cause;
		}
		UNKNOWN_PACKAGE_CHECK(Exact);
		CustomOpen(F, Bad);
		Access::Settle(S);
		UNKNOWN_PACKAGE_CHECK(
			&F.Snapshot().GetDocument() == &Stable.GetDocument() && F.Session().GetUndoCount() == History && F.Session().GetRedoCount() == Redo);
		UNKNOWN_PACKAGE_CHECK(std::equal(F.Session().GetSelection().begin(), F.Session().GetSelection().end(), Selection.begin(), Selection.end()));
		UNKNOWN_PACKAGE_CHECK(
			Access::Path(S) == Path && Native && Access::Preview(S).GetReference(Data::Meter).GetIdentity() == Native.GetIdentity());
		UNKNOWN_PACKAGE_CHECK(!Node(F.Snapshot().GetDocument(), Data::Meter).Opaque && Fields.Level(CustomPreview(F, Data::Meter)) == 73);
		UNKNOWN_PACKAGE_CHECK(F.Status().find(L"TExampleMeter") != std::wstring::npos && F.Status().find(Wide(Data::Meter)) != std::wstring::npos);
		UNKNOWN_PACKAGE_CHECK(F.Status().find(L"/root/components/0/properties/Level") != std::wstring::npos &&
			F.Status().find(L"between 0 and 100") != std::wstring::npos);
		CustomClean(F);
	}
	{
		TDesignerFixture<TSettingsDesignerTag<2>> F;
		CustomOpen(F, Saved);
		F.Select(Data::Meter);
		UNKNOWN_PACKAGE_CHECK(TSettingsDesignerTag<2>::State().Packages.GetPackages().empty());
		UNKNOWN_PACKAGE_CHECK(
			Node(F.Snapshot().GetDocument(), Data::Meter).Opaque && !Access::Catalog(*F.Shell).GetFormCatalog().Find("TExampleMeter"));
		CustomClean(F);
	}
	GeneratedProcess::UnknownPackageSavedStartup(Settings, Saved);
	std::printf(
		"7V_PACKAGE_WORKFLOW settings=per-user disabled_first=unloaded meters=2 spans=exact known_property_geometry_event_collection=edited rename=1 next_session=typed meter_edit=1 invalid_restore=id_class_path_cause_retained absent_profile=preserved saved=[%ls]\n",
		Saved.c_str());
}

#undef UNKNOWN_PACKAGE_CHECK
