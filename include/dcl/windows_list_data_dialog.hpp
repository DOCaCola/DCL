#pragma once
#include <dcl/windows_dialogs.hpp>
#include <stdexcept>

namespace Dcl
{
	enum class TListDataEditorKind
	{
		Columns,
		Items,
		Groups,
		Spacing
	};
	class TListDataDraft;

	struct TListDataDraftPreparation
	{
		std::shared_ptr<const TListDataDraft> Draft;
		std::wstring Error;
	};

	// An immutable typed draft. Adapters may retain their own validation model;
	// the Runtime editor reads and edits only GetValue().
	class TListDataDraft
	{
	public:
		DCL_API virtual ~TListDataDraft();
		virtual const TListDataEditValue& GetValue() const noexcept = 0;
		DCL_API TListDataDraftPreparation Prepare(const TListDataEditValue&) const;

	protected:
		virtual TListDataDraftPreparation DoPrepare(const TListDataEditValue&) const = 0;

	private:
		friend class TListDataDialog;

		TListDataDraftPreparation PrepareForDialog(const TListDataEditValue& V) const
		{
			auto R = DoPrepare(V);
			if (static_cast<bool>(R.Draft) == !R.Error.empty())
				throw std::logic_error("Draft provider must return a candidate or a refusal reason.");
			return R;
		}
	};

	DCL_API std::shared_ptr<const TListDataDraft> MakeListDataDraft(const TListDataEditValue&);

	struct TListDataAcceptResult
	{
		bool Accepted = true;
		std::wstring Error;
	};

	struct TListDataDialogOptions
	{
		std::wstring Title, TargetName;
		TListDataEditorKind Kind = TListDataEditorKind::Items;
		std::shared_ptr<const TListDataDraft> Draft;
		std::array<TComponentRef<TImageList>, 2> Images;
		std::function<bool()> Current;
		std::function<TListDataAcceptResult(const TListDataEditValue&)> Accept;
	};

	struct TListDataDialogResult
	{
		TModalResult Result = TModalResult::Cancelled;
		std::optional<TListDataEditValue> Value;
	};

	namespace Detail
	{
		struct TListDataDialogAccess;
		enum class TProjectionContext;
	}

	class TListDataDialog final : public TForm
	{
	public:
		DCL_API TListDataDialog(TConstructionKey, const TListDataDialogOptions&);
		DCL_API TListDataDialogResult Execute(TForm&, int ShowCommand = SW_SHOWNORMAL);

	protected:
		~TListDataDialog() noexcept override = default;
		DCL_API void Resize(TPixelSize) override;

	private:
		friend struct Detail::TListDataDialogAccess;
		friend class TPropertyGrid;
		DCL_API bool Current();
		bool ContextCurrent();
		DCL_API void Abort();
		DCL_API void Project();
		DCL_API void ProjectCore();
		DCL_API void Populate();
		DCL_API void Selected();
		DCL_API void FieldsChanged();
		DCL_API void ConfiguredChanged(bool);
		DCL_API void Command(unsigned);
		DCL_API void ChooseImage(unsigned);
		DCL_API void EditSubItems();
		DCL_API void UpdateCommands();
		DCL_API void UpdateCommands(Detail::TProjectionContext);
		DCL_API void Accept();
		DCL_API void Refuse(std::wstring_view);
		using TCellDeclarations = std::vector<std::vector<unsigned char>>;
		DCL_API std::shared_ptr<const TListDataDraft> Prepare(const TListDataEditValue&) const;
		DCL_API void Publish(std::shared_ptr<const TListDataDraft>, std::optional<std::size_t>, std::optional<TCellDeclarations> Cells = {});
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		TListDataDialogOptions Options_;
		TComponentRef<TForm> Owner_;
		TListDataEditorKind Kind_;
		std::vector<std::string> GroupsChoices_, KeyChoices_;
		enum class TReassign
		{
			Unchosen,
			Group,
			DeleteItems,
			ClearGroups,
			AssignNew
		};

		struct TReassignChoice
		{
			TReassign Kind;
			std::string Key;
		};

		std::vector<TReassignChoice> ReassignChoices_;

		struct TSource
		{
			TComponentRef<TImageList> Ref;
			std::uint64_t Revision = 0;
			TImageCollection Data;
			TPixelSize SourceSize{ 16, 16 };
			TLogicalSize DisplaySize{ 16, 16 };
			TImageColorDepth Depth = TImageColorDepth::Color32;
		} Sources_[2];

		std::exception_ptr OperationError_;
		std::shared_ptr<const TListDataDraft> Draft_;
		std::optional<TListDataEditValue> Accepted_;
		std::optional<std::size_t> Selection_;
		TCellDeclarations DeclaredCells_;
		TListView* Rows_ = nullptr;
		TToolBar* Tools_ = nullptr;
		TActionList* Actions_ = nullptr;
		TImageList *CommandImages_ = nullptr, *PreviewImages_[2]{};
		std::vector<TAction*> Commands_;
		TTextEdit *Key_ = nullptr, *Text_ = nullptr, *Number_ = nullptr, *Height_ = nullptr;
		TComboBox *Alignment_ = nullptr, *Sort_ = nullptr;
		TComboBox *Group_ = nullptr, *ItemEnabled_ = nullptr, *Collapsible_ = nullptr, *Collapsed_ = nullptr, *Selected_ = nullptr,
				  *Focused_ = nullptr, *Reassign_ = nullptr, *Automatic_ = nullptr;
		TButton *SubItems_ = nullptr, *Ok_ = nullptr, *Cancel_ = nullptr;
		std::vector<TWinControl*> Fields_;
		std::vector<TLabel*> Labels_;
		TLabel* Status_ = nullptr;
		std::function<void(TForm&)> InitialHook_, RefusalHook_;
		std::function<void(TListDataDialog&)> OpenedHook_;
		std::function<void(std::exception_ptr)> ActorError_;
		bool Projecting_ = false, FieldsValid_ = true, Ready_ = false, Accepting_ = false, Executing_ = false, Attempted_ = false;
		int ShowCommand_ = SW_SHOWNORMAL;
	};
}
