#include <dcl/windows_property_grid.hpp>
#include <dcl/forms.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_dialogs.hpp>
#include <filesystem>
#include <string_view>
#include <array>

void CompilePropertyGridApi(Dcl::TForm& Form)
{
	auto& Grid = Form.Create<Dcl::TPropertyGrid>();
	Grid.Parent = &Form;
	Dcl::TPropertyGridRow Row;
	Row.Key = "Example";
	Row.Name = L"Example";
	Row.Value = L"Value";
	Row.Description = L"An example property.";
	Grid.SetRows(std::array{ Row });
	Grid.SelectRow("Example");
	Grid.SetDivider(100);
	Grid.SetScrollOffset(0);
	(void)Grid.GetRowHeightPixels();
	(void)Grid.GetRowRect("Example");
	(void)Grid.GetSelectedRow();
	Grid.GetOnSelectionChange().BindRuntime(Form, [](Dcl::TComponent&) {});
	Grid.GetOnAccepted().BindRuntime(Form, [](Dcl::TComponent&) {});
	Grid.GetOnError().BindRuntime(Form, [](Dcl::TComponent&) {});
	Grid.CancelEdit();
	Grid.Clear();
}

// Independently compiled and linked public surface; runtime cases live in dcl_tests.
void CompileNativeBarsApi(Dcl::TForm& Form, HICON Icon)
{
	auto& Actions = Form.Create<Dcl::TActionList>();
	auto& Save = Actions.Add();
	Save.Caption = L"&Save";
	Save.ImageIndex = 0;
	Save.SetShortcut(Dcl::TShortcut{ 'S', true });
	Save.GetOnExecute().BindRuntime(Form, [](Dcl::TComponent&) {});
	Form.SetActionList(Dcl::TComponentRef<Dcl::TActionList>(Actions));
	auto& Images = Form.Create<Dcl::TImageList>();
	Images.AddIcon(Icon);
	(void)Images.AcquireNativeView(Dcl::TDpi(96)).GetHandle();
	(void)Images.GetCount();
	auto& Popup = Form.Create<Dcl::TContextMenu>();
	Popup.AddItem(Dcl::TMenuItemKind::Command).SetAction(Dcl::TComponentRef<Dcl::TAction>(Save));
	auto& Toolbar = Form.Create<Dcl::TToolBar>();
	Toolbar.Parent = &Form;
	Toolbar.ControlId = 0x401;
	Toolbar.SetImages(Dcl::TComponentRef<Dcl::TImageList>(Images));
	Toolbar.SetShowCaptions(true);
	auto& Item = Toolbar.AddItem(Dcl::TToolBarButtonStyle::DropDown);
	Item.SetAction(Dcl::TComponentRef<Dcl::TAction>(Save));
	Item.SetDropDownMenu(Dcl::TComponentRef<Dcl::TContextMenu>(Popup));
	auto& Status = Form.Create<Dcl::TStatusBar>();
	Status.Parent = &Form;
	Status.ControlId = 0x402;
	Status.SetPanels(std::array{ Dcl::TStatusBarPanel{ L"Document", 160 }, Dcl::TStatusBarPanel{ L"Ready", -1 } });
	Form.Realize();
	Toolbar.AutoSize();
	Status.AutoSize();
	(void)Toolbar.GetItemRect(0);
	(void)Item.GetNativeCommandId();
	(void)Status.GetPanelRect(1);
	Status.SetPanelText(1, L"Saved");
	Status.SetPanelWidth(0, 180);
	Toolbar.Rebuild();
	Status.Rebuild();
}

int GenerateBindingFixtures(const wchar_t* Directory);

void CompileNativeDialogsApi(Dcl::TForm& Form, const std::filesystem::path& Folder)
{
	auto& Open = Form.Create<Dcl::TFileOpenDialog>();
	Open.Title = L"Open";
	Open.FileName = L"example";
	Open.DefaultExtension = L"dclForm";
	Open.InitialFolder = Folder;
	Open.PathMustExist = true;
	Open.FileMustExist = true;
	Open.AllowMultiSelect = true;
	Open.PickFolders = false;
	Open.AddToRecent = false;
	Open.ClientGuid = std::nullopt;
	Open.SetFilters(Dcl::TFileDialogFilterCollection(std::array{ Dcl::TFileDialogFilter{ L"Forms", L"*.dclForm" } }));
	Open.FilterIndex = 0;
	(void)Open.GetFilters().Get(0);
	(void)Open.GetFilters().GetCount();
	(void)Open.Execute(Form);
	(void)Open.Files.size();
	auto& Save = Form.Create<Dcl::TFileSaveDialog>();
	Save.OverwritePrompt = true;
	(void)Save.Execute(Form);
}

int wmain(int Count, wchar_t** Arguments)
{
	if (Count != 3 || std::wstring_view(Arguments[1]) != L"--fixtures")
	{
		return 2;
	}
	return GenerateBindingFixtures(Arguments[2]);
}

void CompileMainMenuApi(Dcl::TForm& Form)
{
	auto& Menu = Form.Create<Dcl::TMainMenu>();
	auto& Item = Menu.AddItem(Dcl::TMenuItemKind::Command);
	Item.SetLocalPresentation(Dcl::TMenuItemKind::Command, L"Configured", false, true);
	Item.SetLocalCaption(Item.GetLocalCaption());
	Item.SetLocalEnabled(Item.GetLocalEnabled());
	Item.SetLocalChecked(Item.GetLocalChecked());
	Item.SetAction({});
	Item.GetOnClick().Clear();
	Item.SetLocalPresentation(Dcl::TMenuItemKind::Separator, L"", true, false);
	Item.SetKind(Dcl::TMenuItemKind::Submenu);
	Item.Create<Dcl::TMenuItem>();
	Form.SetMainMenu(Dcl::TComponentRef<Dcl::TMainMenu>(Menu));
	(void)Form.GetMainMenu();
}
