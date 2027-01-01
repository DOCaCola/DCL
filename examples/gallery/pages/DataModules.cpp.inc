// The data module. The Gallery loads it once at startup, before its main window and the pages, and keeps it until the end.
// It owns the flags, the color dialog, the actions and the context menu, so the handlers of the actions are here as well.
class TSharedImages : public TDataModule
{
public:
	using TDataModule::TDataModule;
	DclForm_SharedImages::Fields FormFields;

	// Every window that shows the flags can reach the module through the owner of the image list it uses.
	static TSharedImages& OwnerOf(TComponentRef<TImageList> flags)
	{
		return static_cast<TSharedImages&>(*flags.Get()->Owner);
	}

	// Called after an action has done its work, with the window in which the user chose it.
	std::function<void(TAction& action, std::wstring_view done, TForm& window)> ActionDone;

	void Handle_ChooseUrgentColor(TComponent& sender)
	{
		auto& window = WindowOf(sender);
		auto& dialog = *FormFields.Field_FlagColor.Get();
		if (!dialog.Execute(window))
			return;
		PaintUrgent(std::get<TRgbColor>(dialog.Color));
		ActionDone(static_cast<TAction&>(sender), L"The urgent flag has a new color", window);
	}

	void Handle_RestoreUrgentColor(TComponent& sender)
	{
		PaintUrgent(OriginalUrgent);
		ActionDone(static_cast<TAction&>(sender), L"The urgent flag has its original color", WindowOf(sender));
	}

	// AutoCheck has already switched the action, and with it every check box and menu item that is linked to it.
	void Handle_ResizeFlags(TComponent& sender)
	{
		auto& action = static_cast<TAction&>(sender);
		const int size = action.Checked ? 24 : 16;
		FormFields.Field_PriorityFlags.Get()->SetDisplaySize({ size, size });
		ActionDone(action, std::format(L"The flags are {} pixels wide", size), WindowOf(sender));
	}

	// The urgent flag is stored as a plain bitmap in several sizes. Each pixel gets the new color and keeps its transparency.
	// Replacing the picture repaints every control that uses the image list, and Enabled reaches every linked button and menu.
	void PaintUrgent(TRgbColor color)
	{
		auto& flags = *FormFields.Field_PriorityFlags.Get();
		const auto flag = flags.GetImages().GetAsset(UrgentFlag);
		std::vector<TImageEntry> sizes;
		for (std::size_t size = 0; size < flag.GetVariantCount(); ++size)
		{
			auto bitmap = std::get<TBitmapImageView>(flag.GetVariant(size).GetSource());
			std::vector<std::byte> pixels(bitmap.Pixels.begin(), bitmap.Pixels.end());
			for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4)
			{
				pixels[pixel] = std::byte{ color.Blue };
				pixels[pixel + 1] = std::byte{ color.Green };
				pixels[pixel + 2] = std::byte{ color.Red };
			}
			bitmap.Pixels = pixels;
			sizes.emplace_back(bitmap);
		}
		flags.ReplaceAsset(UrgentFlag, TImageAsset(sizes));
		FormFields.Field_FlagColor.Get()->Color = color;
		GetFormComponent<TAction>(*this, "FlagCommands.OriginalColor").Get()->Enabled = color != OriginalUrgent;
	}

private:
	static constexpr std::size_t UrgentFlag = 2;
	static constexpr TRgbColor OriginalUrgent{ 0xE0, 0x3A, 0x3E };

	// The module has no window of its own. ActionComponent is the button or check box that started the action, or a menu
	// item. PopupComponent is the control on which the user opened the menu.
	TForm& WindowOf(TComponent& action)
	{
		auto* source = static_cast<TAction&>(action).ActionComponent.Get();
		if (dynamic_cast<TMenuItem*>(source))
			source = FormFields.Field_FlagMenu.Get()->PopupComponent.Get();
		auto* window = &dynamic_cast<TWinControl&>(*source);
		while (window->GetParent())
			window = window->GetParent();
		return dynamic_cast<TForm&>(*window);
	}
};

// A second form with its own .dclForm file. Its list uses the shared image list and context menu, and its buttons and check
// box are linked to the shared actions. The form needs no code for them.
class TPriorityGuide : public TForm
{
public:
	using TForm::TForm;
	DclForm_PriorityGuide::Fields FormFields;

	void Handle_CloseClick(TComponent&)
	{
		Close();
	}
};

class TDataModulesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataModules::Fields FormFields;

	// The page logs the shared actions, also those the user chooses in the priority guide.
	void ConfigureExample() override
	{
		SharedImages().ActionDone = [this](TAction& action, std::wstring_view done, TForm& window)
		{
			Log(action, L"OnExecute", std::format(L"{}, chosen in {}", done, window.Caption));
		};
	}

	void Handle_OpenGuideClick(TComponent& sender)
	{
		if (!Guide)
		{
			const auto adapter = DclForm_PriorityGuide::MakeAdapter<TPriorityGuide>();
			TCompiledFormLoadOptions options;
			options.RuntimeAdapter = &adapter;
			Guide = DclForm_PriorityGuide::Load(GetContext(), options);
			auto& guide = Guide.GetRoot();
			guide.SetWindowOwner(TComponentRef<TForm>(HostForm()));
			// The guide first opens below the text, so the flags on the page stay in view.
			auto place = std::get<TFormGeometry>(guide.GetGeometry());
			place.DesktopPosition = Below(Demo<TLabel>("Explanation"));
			guide.SetGeometry(place);
		}
		Guide.GetRoot().Show();
		Log(sender, L"OnClick", L"The priority guide is open");
	}

	void LeavePage() override
	{
		if (Guide)
			Guide.GetRoot().Close();
	}

protected:
	TSharedImages& SharedImages()
	{
		return TSharedImages::OwnerOf(Demo<TTreeView>("ByPriority").GetImages());
	}

	TLoadedForm Guide;
};
