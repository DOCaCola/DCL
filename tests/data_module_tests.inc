void DataModules()
{
	OnPrivateDesktop(
		[]
		{
			TUiContext Ui;
			TApplication App(Ui);
			const auto Types = GetBuiltinFormComponents();
			const auto& Catalog = Types->GetCatalog();
			const auto Source = DclForm_Directory::GetSource();
			const auto Document = ReadForm(Source, Catalog);
			const auto LoadError = [&](auto&& Load)
			{
				try
				{
					Load();
				}
				catch (const TFormLoadError& Error)
				{
					CHECK(Error.GetDiagnostic().Phase == TFormLoadPhase::References);
					return std::string(Error.what());
				}
				CHECK(false);
				return std::string{};
			};
			CHECK(LoadError(
					  [&]
					  {
						  DclForm_Directory::Load(Ui);
					  })
					  .find("Shared") != std::string::npos);
			CHECK(LoadError(
					  [&]
					  {
						  LoadForm(Ui, Document);
					  })
					  .find("Shared") != std::string::npos);
			for (bool Compiled : { false, true })
			{
				auto Unused = Compiled ? DclForm_Unused::Load(Ui) : LoadForm(Ui, DclForm_Unused::GetSource());
				CHECK(CaptureForm(Unused).GetDocument().GetData().Modules.at("Shared") == "Shared.dclForm");
				auto Module = LoadShared(Ui, Compiled);
				CHECK(LoadError(
						  [&]
						  {
							  LoadShared(Ui, !Compiled);
						  })
						  .find("Shared") != std::string::npos);
				auto* Icons = GetFormComponent<TImageList>(Module.GetModuleRoot(), "Icons").Get();
				const auto Stored = WriteForm(CaptureForm(Module).GetDocument(), Catalog);
				CHECK(Stored.find("TDataModule") != std::string::npos && Stored.find("Pulse") != std::string::npos);
				const auto Unlisted =
					R"({"version":10,"root":{"class":"TForm","name":"Root","components":[{"class":"TTreeView","name":"Items","parent":"Root"}]}})";
				auto Local = LoadForm(Ui, Unlisted);
				GetFormComponent<TTreeView>(Local.GetRoot(), "Items").Get()->SetImages(TComponentRef<TImageList>(*Icons));
				CHECK(Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm(Local);
					}));
				const auto OnlyFrame =
					R"({"version":10,"root":{"class":"TForm","name":"Root","components":[{"class":"TFrame","name":"Page","parent":"Root","frame":"frames/Section.dclForm"}]}})";
				auto FrameHost = LoadForm(Ui, TEmbeddedForm{ OnlyFrame, Source.ReadFrame });
				CHECK(GetFormComponent<TTreeView>(FrameHost.GetRoot(), "Page.Items").Get()->GetImages().Get() == Icons);
				CHECK(CaptureForm(FrameHost).GetDocument().GetData().Modules.empty());
				auto Host = LoadForm(Ui, Source);
				auto Other = DclForm_Directory::Load(Ui);
				auto& A = Host.GetRoot();
				auto& B = Other.GetRoot();
				auto* People = GetFormComponent<TTreeView>(A, "People").Get();
				auto* Items = GetFormComponent<TTreeView>(B, "Details.Items").Get();
				CHECK(People->GetImages().Get() == Icons && Items->GetImages().Get() == Icons);
				for (const auto* View : { &Host, &Other })
				{
					const auto Saved = WriteForm(CaptureForm(*View).GetDocument(), Catalog);
					CHECK(Saved == WriteForm(Document, Catalog));
					CHECK(Saved.find("monoIcon") == std::string::npos);
				}
				A.Realize();
				B.Realize();
				const auto Dpi = *A.GetWindowDpi();
				Detail::TFormTestAccess::SetPreviousDpi(A, TDpi{ Dpi.Value == 144 ? 96u : 144u });
				RECT R{};
				CHECK(GetWindowRect(A.GetHandle(), &R));
				SendMessageW(A.GetHandle(), WM_DPICHANGED, MAKELONG(Dpi.Value, Dpi.Value), reinterpret_cast<LPARAM>(&R));
				App.ProcessMessages();
				App.SetColorMode(Compiled ? TColorMode::Light : TColorMode::Dark);
				App.ProcessMessages();
				CHECK(People->GetImages().Get() == Icons && Items->GetImages().Get() == Icons);
				const auto HasImage = [](TTreeView* Tree)
				{
					return SendMessageW(Tree->GetHandle(), TVM_GETIMAGELIST, TVSIL_NORMAL, 0) != 0;
				};
				CHECK(HasImage(People) && HasImage(Items));
				const auto Bad =
					R"({"version":10,"modules":{"Other":"other.dclForm","Shared":"Shared.dclForm"},"root":{"class":"TForm","name":"Root","components":[
                {"class":"TTreeView","name":"A","parent":"Root","properties":{"Images":{"$ref":"Missing","module":"Shared"}}},
                {"class":"TTreeView","name":"B","parent":"Root","properties":{"Images":{"$ref":"Clock","module":"Shared"}}}]}})";
				const auto Errors = LoadError(
					[&]
					{
						LoadForm(Ui, Bad);
					});
				CHECK(!Errors.empty() && Errors.back() != '\n');
				CHECK(Errors.find("Other") == std::string::npos && Errors.find("Shared.Missing") != std::string::npos &&
					Errors.find("Shared.Clock") != std::string::npos && Errors.find("TImageList") != std::string::npos);
				Module = {};
				CHECK(!People->GetImages() && !Items->GetImages());
				CHECK(!HasImage(People) && !HasImage(Items));
			}
			auto Base = LoadForm(Ui, R"({"version":10,"modules":{"Other":"other.dclForm"},"root":{"class":"TDataModule","name":"Base",
"components":[{"class":"TImageList","name":"Icons"}]}})");
			auto Derived = LoadForm(Ui, R"({"version":10,"modules":{"Base":"Base.dclForm"},"root":{"class":"TDataModule","name":"Derived",
"components":[{"class":"TImageList","name":"Icons"},{"class":"TBalloonHint","name":"Hint","properties":{"Images":{"$ref":"Icons","module":"Base"}}}]}})");
			Base = {};
			const auto Dependent = R"({"version":10,"modules":{"Derived":"Derived.dclForm"},"root":{"class":"TDataModule","name":"Base",
"components":[{"class":"TBalloonHint","name":"Hint","properties":{"Images":{"$ref":"Icons","module":"Derived"}}}]}})";
			CHECK(LoadError(
					  [&]
					  {
						  LoadForm(Ui, Dependent);
					  })
					  .find("Cyclic") != std::string::npos);
			const auto Cycle = R"({"version":10,"modules":{"Shared":"self.dclForm"},"root":{"class":"TDataModule","name":"Shared",
"components":[{"class":"TBalloonHint","name":"Hint","properties":{"Images":{"$ref":"Icons","module":"Shared"}}}]}})";
			CHECK(LoadError(
					  [&]
					  {
						  LoadForm(Ui, Cycle);
					  })
					  .find("Cyclic") != std::string::npos);
			for (const auto* Forbidden : { "TButton", "TActionManager", "TPopupActionBar" })
			{
				const auto Text = std::string(R"({"version":10,"root":{"class":"TDataModule","name":"Shared","components":[{"class":")") + Forbidden +
					R"(","name":"Item"}]}})";
				CHECK(Throws<TFormError>(
					[&]
					{
						ReadForm(Text, Catalog);
					}));
			}
			return 0;
		});
}

void ModuleCommands()
{
	OnPrivateDesktop(
		[]
		{
			TUiContext Ui;
			TApplication App(Ui);
			auto Module = LoadShared(Ui, true);
			auto& Shared = Module.GetModuleRoot();
			auto& List = *GetFormComponent<TActionList>(Shared, "Commands").Get();
			auto& Action = List.GetAction(0);
			auto Menu = GetFormComponent<TMainMenu>(Shared, "Menu");
			auto Popup = GetFormComponent<TContextMenu>(Shared, "Popup");
			const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
			auto Document = ReadForm(DclForm_CommandHost::GetSource(), Catalog);
			auto First = DclForm_CommandHost::Load(Ui);
			CHECK(WriteForm(CaptureForm(First).GetDocument(), Catalog) == WriteForm(Document, Catalog));
			std::erase_if(Document.GetData().Nodes.front().Properties,
				[](const auto& P)
				{
					return P.Name == "MainMenu";
				});
			auto Second = LoadForm(Ui, Document);
			CHECK(WriteForm(CaptureForm(Second).GetDocument(), Catalog) == WriteForm(Document, Catalog));
			auto& A = First.GetRoot();
			auto& B = Second.GetRoot();
			auto CheckA = GetFormComponent<TCheckBox>(A, "Check");
			auto CheckB = GetFormComponent<TCheckBox>(B, "Check");
			CHECK(A.GetActionList().Get() == &List && B.GetActionList().Get() == &List);
			CHECK(CheckA.Get()->GetContextMenu().Get() == Popup.Get() && CheckB.Get()->GetContextMenu().Get() == Popup.Get());
			CHECK(A.GetMainMenu().Get() == Menu.Get());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					B.SetMainMenu(Menu);
				}));
			A.Show(SW_SHOWNOACTIVATE);
			B.Show(SW_SHOWNOACTIVATE);
			App.ProcessMessages();
			const auto Table = [](TForm& F)
			{
				return Detail::TCommandTestAccess::Accelerators(F);
			};
			CHECK(!List.GetForm() && !List.GetAcceleratorHandle() && Table(A) && Table(B) && Table(A) != Table(B));
			List.RebuildAccelerators();
			auto& Extra = List.Add();
			Extra.SetShortcut(TShortcut{ 'P', true });
			CHECK(CopyAcceleratorTableW(Table(A), nullptr, 0) == 2 && CopyAcceleratorTableW(Table(B), nullptr, 0) == 2);
			List.Extract(Extra).reset();
			CHECK(CopyAcceleratorTableW(Table(A), nullptr, 0) == 1 && CopyAcceleratorTableW(Table(B), nullptr, 0) == 1);
			int Updates = 0;
			Action.GetOnUpdate().BindRuntime(Shared,
				[&](TComponent&)
				{
					++Updates;
					CHECK(PostMessageW(A.GetHandle(), WM_NULL, 0, 0));
				});
			using P = Detail::TFormTestAccess;
			P::WithPump(
				A,
				+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& Count = *static_cast<int*>(Data);
					int Quit = 0;
					for (int I = 0; !Count && I < 256; ++I)
						CHECK(P::PumpStep(F, Pump, Quit));
				},
				&Updates);
			CHECK(Updates == 1);
			Action.GetOnUpdate().Clear();
			CHECK(Table(A) && Table(B));
			Action.Caption = L"Run";
			Action.Enabled = false;
			Action.Checked = true;
			for (auto* Host : { &A, &B })
			{
				auto W = GetFormComponent<TCheckBox>(*Host, "Check").Get()->GetHandle();
				wchar_t Text[16]{};
				CHECK(GetWindowTextW(W, Text, 16) == 3 && std::wstring_view(Text) == L"Run" && !IsWindowEnabled(W));
				CHECK(SendMessageW(W, BM_GETCHECK, 0, 0) == BST_CHECKED);
				auto Bar = GetFormComponent<TToolBar>(*Host, "Tools").Get()->GetHandle();
				TBBUTTON Tool{};
				CHECK(SendMessageW(Bar, TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Tool)) && Tool.iBitmap == 0 && !(Tool.fsState & TBSTATE_ENABLED));
			}
			Action.Enabled = true;
			Action.Checked = false;
			const auto BeforeA = Table(A), BeforeB = Table(B);
			const auto Chord = Action.GetShortcut();
			for (bool Prepared : { false, true })
			{
				Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate, 1);
				CHECK(Throws<std::system_error>(
					[&]
					{
						if (Prepared)
							Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Shortcut", std::wstring(L"Ctrl+R") } });
						else
							Action.SetShortcut(TShortcut{ 'R', true });
					}));
				CHECK(Table(A) == BeforeA && Table(B) == BeforeB && Action.GetShortcut() == Chord);
			}
			Action.SetShortcut(TShortcut{ 'R', true });
			for (auto* Host : { &A, &B })
			{
				ACCEL Entry{};
				CHECK(CopyAcceleratorTableW(Table(*Host), &Entry, 1) == 1 && Entry.key == 'R');
			}
			int Calls = 0;
			TComponentRef<TComponent> Invoker;
			Action.GetOnExecute().BindRuntime(Shared,
				[&](TComponent& Sender)
				{
					CHECK(&Sender == &Action);
					Invoker = Action.GetActionComponent();
					++Calls;
					CHECK(!Action.Execute() && Action.GetActionComponent().Get() == Invoker.Get());
				});
			const auto Key = [&](TForm& Host, UINT Letter)
			{
				TScopedKeyboardState Keys;
				std::array<BYTE, 256> State{};
				State[VK_CONTROL] = 0x80;
				Keys.Set(State);
				SetFocus(Host.GetHandle());
				CHECK(PostMessageW(Host.GetHandle(), WM_KEYDOWN, Letter, 0));
				App.ProcessMessages();
			};
			CHECK(Action.Execute() && Calls == 1 && !Invoker);
			CHECK(IsWindowEnabled(CheckB.Get()->GetHandle()));
			SetFocus(CheckB.Get()->GetHandle());
			NativeSendMessage(CheckB.Get()->GetHandle(), BM_CLICK, 0, 0);
			CHECK(Calls == 2 && Invoker.Get() == CheckB.Get() && !Action.GetActionComponent());
			Key(A, 'R');
			CHECK(Calls == 3 && Invoker.Get() == &Menu.Get()->GetItem(0));
			Key(B, 'R');
			CHECK(Calls == 4 && !Invoker);
			auto Pending = Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Shortcut", std::wstring(L"Ctrl+W") } });
			B.SetActionList({});
			CHECK(!Pending.IsCurrent());
			Key(B, 'R');
			CHECK(Calls == 4);
			auto& Local = A.Create<TActionList>();
			auto& Other = Local.Add();
			Other.SetShortcut(TShortcut{ 'R', true });
			int LocalCalls = 0;
			Other.GetOnExecute().BindRuntime(A,
				[&](TComponent&)
				{
					++LocalCalls;
				});
			A.SetActionList(TComponentRef<TActionList>(Local));
			Key(A, 'R');
			CHECK(Calls == 5 && LocalCalls == 0 && Invoker.Get() == &Menu.Get()->GetItem(0));
			Other.SetShortcut(TShortcut{ 'G', true });
			Key(A, 'G');
			CHECK(LocalCalls == 1);
			A.SetActionList(TComponentRef<TActionList>(List));
			B.SetActionList(TComponentRef<TActionList>(List));
			const auto OpenPopup = [&](TForm& F)
			{
				TNativeMenuInput Native(F.GetHandle(),
					[&]() -> TContextMenu&
					{
						return *Popup.Get();
					});
				Native.Choose = L"Run\tCtrl+R";
				const auto Before = Calls;
				CHECK(Popup.Get()->Popup(F, { 50, 80 }));
				Native.Check();
				CHECK(Calls == Before + 1 && Invoker.Get() == &Popup.Get()->GetItem(0));
			};
			OpenPopup(A);
			OpenPopup(B);
			A.RecreateHandle();
			const auto Dpi = *A.GetWindowDpi();
			Detail::TFormTestAccess::SetPreviousDpi(A, TDpi{ Dpi.Value == 144 ? 96u : 144u });
			RECT R{};
			CHECK(GetWindowRect(A.GetHandle(), &R));
			SendMessageW(A.GetHandle(), WM_DPICHANGED, MAKELONG(Dpi.Value, Dpi.Value), reinterpret_cast<LPARAM>(&R));
			App.ProcessMessages();
			CHECK(Table(A) && Table(B) && Menu.Get()->GetHandle() == GetMenu(A.GetHandle()));
			App.SetColorMode(TColorMode::Dark);
			App.ProcessMessages();
			OpenPopup(A);
			A.Close();
			CHECK(!A.GetHandle() && A.GetMainMenu().Get() == Menu.Get() && Menu.Get()->GetForm().Get() == &A);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					B.SetMainMenu(Menu);
				}));
			A.Show(SW_SHOWNOACTIVATE);
			CHECK(Menu.Get()->GetHandle() && GetMenu(A.GetHandle()) == Menu.Get()->GetHandle());
			A.SetMainMenu({});
			CHECK(!Menu.Get()->GetForm() && !GetMenu(A.GetHandle()));
			B.SetMainMenu(Menu);
			CHECK(Menu.Get()->GetHandle() && GetMenu(B.GetHandle()) == Menu.Get()->GetHandle());
			B.SetMainMenu({});
			A.SetMainMenu(Menu);
			First = {};
			CHECK(!Menu.Get()->GetForm());
			B.SetMainMenu(Menu);
			Action.Caption = L"After";
			CHECK(Menu.Get()->GetHandle() && Menu.Get()->GetItem(0).GetCaption() == L"After");
			Module = {};
			App.ProcessMessages();
			CHECK(!B.GetActionList() && !B.GetMainMenu() && !CheckB.Get()->GetAction() && !CheckB.Get()->GetContextMenu());
			CHECK(!Table(B));
			CHECK(!GetMenu(B.GetHandle()));
			CHECK(!App.GetLastException());
			return 0;
		});
}
