class TDragDropPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DragDrop::Fields FormFields;

	// A control receives drag events only while AllowDrop is on.
	void Handle_OptionClick(TComponent& sender)
	{
		const bool allow = !OptionChecked();
		Demo<TListView>("Files").AllowDrop = allow;
		Demo<TTextEdit>("Text").AllowDrop = allow;
		Demo<TListBox>("OpenTasks").AllowDrop = allow;
		Demo<TListBox>("DoneTasks").AllowDrop = allow;
		Log(sender, L"OnClick", allow ? L"AllowDrop on" : L"AllowDrop off");
	}

	// OnDragEnter decides whether a control takes the drag by setting Effect. The later moves keep that answer, so a control that
	// accepts everywhere needs no OnDragOver handler.
	void Handle_FilesDragEnter(TComponent& sender, TDragArgs& drag)
	{
		Answer(sender, drag, drag.Data.ContainsFiles() ? TDragEffect::Copy : TDragEffect::None);
	}

	void Handle_TextDragEnter(TComponent& sender, TDragArgs& drag)
	{
		Answer(sender, drag, drag.Data.ContainsText() ? TDragEffect::Copy : TDragEffect::None);
	}

	void Handle_TaskDragEnter(TComponent& sender, TDragArgs& drag)
	{
		Answer(sender, drag, IsTask(drag) && drag.Source != &sender ? TDragEffect::Move : TDragEffect::None);
	}

	// A drag inside the program goes on after it has left a control. A drag from another program may not come back.
	void Handle_DragLeave(TComponent& sender, TDragArgs& drag)
	{
		ShowDrag(drag.Source ? Offered(drag) : L"Nothing", L"No control under the pointer");
		Log(sender, L"OnDragLeave", Offered(drag));
	}

	// The list shows the names and folders and leaves the files where they are, so the drop is a copy.
	void Handle_FilesDrop(TComponent& sender, TDragArgs& drop)
	{
		std::vector<TListViewItem> rows;
		for (const std::filesystem::path path : drop.Data.GetFiles())
		{
			const auto name = path.has_filename() ? path.filename() : path;
			rows.push_back({ .Key = std::to_string(rows.size()), .Text = name.wstring(), .SubItems = { path.parent_path().wstring() } });
		}
		Demo<TListView>("Files").SetItems(TListItemCollection(rows));
		Finish(sender, L"OnDragDrop", Offered(drop) + L" listed");
	}

	void Handle_TextDrop(TComponent& sender, TDragArgs& drop)
	{
		Demo<TTextEdit>("Text").Caption = drop.Data.GetText();
		Finish(sender, L"OnDragDrop", L"Text shown");
	}

	// The task lists use DragMode Automatic, so pressing the button on a task and moving the pointer starts a drag. The press has
	// already selected the task.
	void Handle_TaskDragStart(TComponent& sender, TDragObject&)
	{
		const auto& list = static_cast<TListBox&>(sender);
		const auto index = list.GetCurrentIndex();
		task = index ? list.GetItem(*index) : L"";
		ShowDrag(TaskName(), L"No control under the pointer");
		Log(sender, L"OnStartDrag", TaskName());
	}

	void Handle_TaskDrop(TComponent& sender, TDragArgs& drop)
	{
		auto& source = static_cast<TListBox&>(*drop.Source);
		auto& target = static_cast<TListBox&>(sender);
		auto remaining = Tasks(source), tasks = Tasks(target);
		remaining.erase(remaining.begin() + *source.GetCurrentIndex());
		tasks.push_back(task);
		SetTasks(source, remaining, std::nullopt);
		SetTasks(target, tasks, tasks.size() - 1);
		Log(sender, L"OnDragDrop", task + L" added");
	}

	// Every drag that started ends here, also a cancelled one. Effect tells whether a control took the task.
	void Handle_TaskDragEnd(TComponent& sender, TDragObject& drag)
	{
		Finish(sender, L"OnEndDrag", task + (drag.Effect == TDragEffect::Move ? L" moved" : L" stayed in its list"));
	}

protected:
	std::wstring task;

	// Accepts or refuses a drag and shows the answer. The source limits the effects it allows, so the answer respects them.
	void Answer(TComponent& sender, TDragArgs& drag, TDragEffect effect)
	{
		drag.Effect = drag.AllowedEffects & effect;
		const std::wstring answer = drag.Effect == TDragEffect::None ? L"Refused"
			: drag.Effect == TDragEffect::Copy                       ? L"Accepted as a copy"
																	 : L"Accepted as a move";
		ShowDrag(Offered(drag), answer);
		Log(sender, L"OnDragEnter", Offered(drag) + L": " + answer);
	}

	bool IsTask(const TDragArgs& drag)
	{
		return !task.empty() && (drag.Source == &Demo<TListBox>("OpenTasks") || drag.Source == &Demo<TListBox>("DoneTasks"));
	}

	std::wstring TaskName() const
	{
		return task.empty() ? L"No task" : L"Task " + task;
	}

	std::wstring Offered(const TDragArgs& drag) const
	{
		if (drag.Source)
			return TaskName();
		if (drag.Data.ContainsFiles())
		{
			const auto count = drag.Data.GetFiles().size();
			return count == 1 ? L"1 file" : std::format(L"{} files", count);
		}
		return drag.Data.ContainsText() ? L"Text" : L"Another format";
	}

	void ShowDrag(std::wstring_view offered, std::wstring_view answer)
	{
		Demo<TLabel>("Offered").Caption = offered;
		Demo<TLabel>("Answer").Caption = answer;
	}

	void Finish(TComponent& sender, std::wstring_view event, const std::wstring& result)
	{
		ShowDrag(L"Nothing", L"No control under the pointer");
		Demo<TLabel>("Result").Caption = result;
		Log(sender, event, result);
	}

	static std::vector<std::wstring> Tasks(const TListBox& list)
	{
		std::vector<std::wstring> tasks;
		for (std::size_t index = 0; index < list.GetItemCount(); ++index)
			tasks.emplace_back(list.GetItem(index));
		return tasks;
	}

	static void SetTasks(TListBox& list, const std::vector<std::wstring>& tasks, std::optional<std::size_t> selected)
	{
		const std::vector<std::wstring_view> labels(tasks.begin(), tasks.end());
		list.SetItems(labels, selected);
	}
};
