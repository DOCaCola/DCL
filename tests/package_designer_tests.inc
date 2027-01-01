struct TPackageMeterDesignerTag
{
	static const TComponentPackages& Profile()
	{
		static const auto P = LoadComponentPackages(std::array{ ::PackageFixturePaths::dcl_meter_package_test });
		return P;
	}

	static TDesignerHostOptions HostOptions()
	{
		TDesignerHostOptions O;
		O.Components = Profile().GetComponents();
		O.AdditionalPresentation = Profile().GetPresentation();
		return O;
	}
};

using TPackageMeterFixture = TDesignerFixture<TPackageMeterDesignerTag>;

struct TDependentPackageDesignerTag
{
	static const TComponentPackages& Profile()
	{
		static const auto P =
			LoadComponentPackages(std::array{ ::PackageFixturePaths::dcl_package_derived, ::PackageFixturePaths::dcl_meter_package_test });
		return P;
	}

	static TDesignerHostOptions HostOptions()
	{
		TDesignerHostOptions O;
		O.Components = Profile().GetComponents();
		O.AdditionalPresentation = Profile().GetPresentation();
		return O;
	}
};

void PackageDesignerFoundation()
{
	CustomDesignerFoundationFor<TPackageMeterDesignerTag>();
	TPackageMeterFixture F;
	const auto& Entry = Access::Catalog(*F.Shell).Find("TExampleMeter");
	const auto& Profile = TPackageMeterDesignerTag::Profile();
	CHECK(Entry.ResourceModule == Profile.GetPackages()[0].Module);
	CHECK(Profile.GetComponents()->GetRegistry().Find("TBalloonHint") == &TBalloonHint::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TBalloonHint").Type == &TBalloonHint::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TTrayIcon") == &TTrayIcon::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TTrayIcon").Type == &TTrayIcon::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TApplicationProperties") == &TApplicationProperties::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TPopupNotifier") == &TPopupNotifier::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TAsyncProcess") == &TAsyncProcess::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TDateTimePicker") == &TDateTimePicker::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TMonthCalendar") == &TMonthCalendar::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TBitBtn") == &TBitBtn::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TCheckListBox") == &TCheckListBox::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TCheckGroup") == &TCheckGroup::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TSpeedButton") == &TSpeedButton::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TToggleBox") == &TToggleBox::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("THTMLBrowserHelpViewer") == &THTMLBrowserHelpViewer::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("THTMLHelpDatabase") == &THTMLHelpDatabase::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TApplicationProperties").Type == &TApplicationProperties::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TPopupNotifier").Type == &TPopupNotifier::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TAsyncProcess").Type == &TAsyncProcess::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TDateTimePicker").Type == &TDateTimePicker::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TMonthCalendar").Type == &TMonthCalendar::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TBitBtn").Type == &TBitBtn::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TCheckListBox").Type == &TCheckListBox::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TCheckGroup").Type == &TCheckGroup::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TSpeedButton").Type == &TSpeedButton::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TToggleBox").Type == &TToggleBox::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("THTMLBrowserHelpViewer").Type == &THTMLBrowserHelpViewer::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("THTMLHelpDatabase").Type == &THTMLHelpDatabase::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TApplicationEvents") == &TApplicationEvents::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TApplicationEvents").Type == &TApplicationEvents::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TIdleTimer") == &TIdleTimer::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TIdleTimer").Type == &TIdleTimer::StaticClass());
	CHECK(Profile.GetComponents()->GetRegistry().Find("TTimer") == &TTimer::StaticClass());
	CHECK(Access::Catalog(*F.Shell).Find("TTimer").Type == &TTimer::StaticClass());
	const auto Id = PlaceCustom(F);
	CHECK(&Profile.GetComponents()->Describe(CustomPreview(F, Id)) == Entry.Type);
	CHECK(Entry.Type == Profile.GetComponents()->GetRegistry().Find("TExampleMeter"));
	CHECK(Entry.Type->GetBase() == &TCustomControl::StaticClass());
	CustomClean(F);
	std::puts("7U_PACKAGE_DESIGN_FOUNDATION actual_dll_descriptor=1 canonical_runtime_base=1 per_entry_module=1");
}

void PackageDesignerDocuments()
{
	CustomDesignerDocumentsFor<TPackageMeterDesignerTag>();
}

void PackageDesignerGeometry()
{
	CustomDesignerGeometryFor<TPackageMeterDesignerTag>();
}

void PackageDesignerReferences()
{
	TPackageMeterFixture F;
	auto& S = *F.Shell;
	const auto Id = PlaceCustom(F);
	auto Edit = F.Session().BeginEdit("Package-owned popup references");
	const auto Popup = Edit.Insert("TContextMenu", Id, {}, "MeterPopup", false);
	Edit.Insert("TMenuItem", Popup, {}, "MeterCommand", false, std::array{ TFormProperty("Caption", std::string("Package command")) });
	Edit.SetProperties(Id, std::array{ TFormProperty("ContextMenu", TDocumentReference(Popup)) });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	F.Select(Id);
	CHECK(F.Row("ContextMenu").Description.find(L"MeterPopup from " + DclDesigner::Wide(Node(F.Snapshot().GetDocument(), Id).Name)) !=
		std::wstring::npos);
	const auto Original = F.Snapshot();
	const auto Fragment = CopyComponents(F.Session());
	CHECK(Fragment.Nodes.size() == 3);
	CHECK(CustomPreview(F, Id).GetContextMenu().Get() == Access::Preview(S).GetReference<TContextMenu>(Popup).Get());
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto CopyId = Access::Selected(S);
	const auto& Copy = Node(F.Snapshot().GetDocument(), CopyId);
	CHECK(CopyId != Id);
	CHECK(Copy.Components.size() == 1);
	if (Copy.Components.size() != 1)
		throw std::logic_error("Pasted package popup closure is missing.");
	const auto CopiedPopup = Copy.Components[0];
	CHECK(CopiedPopup != Popup);
	CHECK(Node(F.Snapshot().GetDocument(), CopiedPopup).Class == "TContextMenu");
	CHECK(F.Row("ContextMenu")
			  .Description.find(DclDesigner::Wide(Node(F.Snapshot().GetDocument(), CopiedPopup).Name) + L" from " + DclDesigner::Wide(Copy.Name)) !=
		std::wstring::npos);
	CHECK(CustomPreview(F, CopyId).GetContextMenu().Get() == Access::Preview(S).GetReference<TContextMenu>(CopiedPopup).Get());
	CHECK(CustomPreview(F, CopyId).GetContextMenu().Get() != CustomPreview(F, Id).GetContextMenu().Get());
	CHECK(Node(F.Snapshot().GetDocument(), CopiedPopup).Components.size() == 1);
	const auto Pasted = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	const auto File = Directory / L"package-references.dclForm";
	F.Path(File);
	F.Click(K::Save);
	F.Click(K::New);
	CustomOpen(F, File);
	F.Select(CopyId);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument());
	CHECK(CustomPreview(F, CopyId).GetContextMenu().Get() == Access::Preview(S).GetReference<TContextMenu>(CopiedPopup).Get());
	CustomClean(F);
	std::puts("7U_PACKAGE_REFERENCES owned_popup_closure=3 serialized_clipboard=1 internal_reference_remapped=1 undo_redo=1 save_open=1");
}

std::array<COLORREF, 256> PackageResourcePixels(HINSTANCE Module, unsigned Id, HIMAGELIST Images = nullptr, int Index = 0)
{
	TImageBitmap Bitmap(16, 16);
	std::fill_n(Bitmap.Pixels, 256, 0x0035465au);
	if (Images)
		CHECK(ImageList_Draw(Images, Index, Bitmap.Dc, 0, 0, ILD_NORMAL));
	else
	{
		struct TIcon
		{
			HICON Value;

			~TIcon()
			{
				if (Value)
					CHECK(DestroyIcon(Value));
			}
		} Icon{ static_cast<HICON>(LoadImageW(Module, MAKEINTRESOURCEW(Id), IMAGE_ICON, 16, 16, 0)) };

		CHECK(Icon.Value);
		if (!Icon.Value)
			throw std::runtime_error("Expected package icon resource is missing.");
		CHECK(DrawIconEx(Bitmap.Dc, 0, 0, Icon.Value, 16, 16, 0, nullptr, DI_NORMAL));
	}
	CHECK(GdiFlush());
	std::array<COLORREF, 256> Pixels;
	for (unsigned I = 0; I < Pixels.size(); ++I)
		Pixels[I] = Bitmap.Pixel(I % 16, I / 16);
	return Pixels;
}

#include "package_icon_pixels.inc"

void PackageDesignerResources()
{
	TDesignerFixture<TDependentPackageDesignerTag> F;
	const auto& Profile = TDependentPackageDesignerTag::Profile();
	const auto& Catalog = Access::Catalog(*F.Shell);
	CHECK(Profile.GetPackages().size() == 2);
	CHECK(Profile.GetComponents()->GetBindings().size() == GetBuiltinFormComponents()->GetBindings().size() + 2);

	unsigned Placeable = 0;
	for (std::size_t I = 0; I < Catalog.GetCount(); ++I)
		Placeable += Catalog.GetEntry(I).IsPlaceable() ? 1 : 0;
	CHECK(F.Control<TListView>("Toolbox").GetItems().GetCount() == 2 * Placeable + 1);
	const auto& Toolbox = F.Control<TListView>("Toolbox");
	const auto Pages = Toolbox.GetGroups().GetValues();
	CHECK(std::ranges::find(Pages, L"Application", &TListViewGroup::Text) > std::ranges::find(Pages, L"Legacy", &TListViewGroup::Text));
	CHECK(Toolbox.FindItem("#all:TExampleMeter") && Toolbox.FindItem("TExampleMeter")->GroupKey == "page:Application");
	const auto& Base = Catalog.Find("TExampleMeter");
	const auto& Derived = Catalog.Find("TDerivedPackageMeter");
	CHECK(Base.IconResource == 1001 && Derived.IconResource == 1001);
	CHECK(Base.ResourceModule == Profile.GetPackages()[0].Module);
	CHECK(Derived.ResourceModule == Profile.GetPackages()[1].Module);
	CHECK(Base.ResourceModule != Derived.ResourceModule);
	const auto ExpectedBase = PackageResourcePixels(Base.ResourceModule, 1001);
	const auto ExpectedDerived = PackageResourcePixels(Derived.ResourceModule, 1001);
	CHECK(ExpectedBase != ExpectedDerived);
	const auto ImagesView = F.Control<TImageList>("ClassImages").AcquireNativeView(TDpi(96));
	const auto Images = ImagesView.GetHandle();
	CheckPackageIconPixels(Profile.GetPackages()[0].Path, Images, static_cast<int>(Base.ImageIndex), ExpectedBase,
		PackageResourcePixels(nullptr, 0, Images, static_cast<int>(Base.ImageIndex)));
	CheckPackageIconPixels(Profile.GetPackages()[1].Path, Images, static_cast<int>(Derived.ImageIndex), ExpectedDerived,
		PackageResourcePixels(nullptr, 0, Images, static_cast<int>(Derived.ImageIndex)));
	CHECK(PackageResourcePixels(nullptr, 0, Images, static_cast<int>(Derived.ImageIndex)) == ExpectedDerived);
	for (const auto Class : { "TForm", "TButton", "TMainMenu" })
		CHECK(Catalog.Find(Class).ResourceModule == GetModuleHandleW(nullptr));
	CHECK(F.Control<TImageList>("CommandImages").GetCount() == static_cast<std::size_t>(Detail::TCommandGlyph::Count));
	CustomClean(F);
	std::printf(
		"7U_PACKAGE_RESOURCES profile=32/28/28/22/23 base_module=%p derived_module=%p same_id=1001 distinct_pixels=1 shell_images_exact=1 stock_modules=1\n",
		Base.ResourceModule, Derived.ResourceModule);
}
