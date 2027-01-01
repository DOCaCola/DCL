#include "desktop_policy.hpp"
#include <dcl/forms.hpp>
#include "test_support.hpp"
#include <array>
#include <fstream>
#include <sstream>
#include "typed_event_document.hpp"
#include "native_range_document.hpp"

namespace DclTests::CaptureConsumer
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		constexpr char RootId[] = "00000000000000000000000000000001";
		constexpr char PanelId[] = "00000000000000000000000000000002";
		constexpr char ButtonId[] = "00000000000000000000000000000003";
		constexpr char StatusId[] = "00000000000000000000000000000004";
		std::string FieldStatus = StatusId;
		std::string FieldButton = ButtonId;

		TFormClassCatalog Catalog()
		{
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass() };
			return TFormClassCatalog(Types);
		}

		std::string FindId(const TFormDocument& Document, std::string_view Name)
		{
			for (const auto& Node : Document.GetData().Nodes)
			{
				if (Node.Name == Name)
				{
					return std::string(Node.Id);
				}
			}
			throw std::logic_error("Expected captured node missing.");
		}

		const TFormNode& Node(const TFormDocument& Document, std::string_view Id)
		{
			for (const auto& Entry : Document.GetData().Nodes)
			{
				if (Entry.Id == Id)
				{
					return Entry;
				}
			}
			throw std::logic_error("Expected ID missing.");
		}

		class TBehavior final : public TForm
		{
		public:
			explicit TBehavior(TConstructionKey Key)
				: TForm(Key)
			{
			}

			TComponentRef<TButton> Button;
			TComponentRef<TLabel> Status;
			const TLoadedForm* LoadedSeed = nullptr;
			TCapturedForm CapturedInHandler;
			unsigned Clicks = 0;

			void Apply(TComponent& Sender)
			{
				CHECK(&Sender == Button.Get());
				Status.Get()->Caption = L"Button clicks: " + std::to_wstring(++Clicks);
				if (LoadedSeed)
				{
					CapturedInHandler = CaptureForm(*LoadedSeed);
				}
			}
		};

		void Register(TBehavior&, THandlerTable<TBehavior>& Table)
		{
			Table.Register<&TBehavior::Apply>("OnApply");
		}

		void Fields(TBehavior& Root, const TFormLookup& Lookup)
		{
			Root.Button = Lookup.GetReference<TButton>(FieldButton);
			Root.Status = Lookup.GetReference<TLabel>(FieldStatus);
		}

		void Consumer()
		{
			std::ifstream Input(std::string(DCL_FIXTURES) + "/ownership-parent.dclForm", std::ios::binary);
			std::ostringstream Text;
			Text << Input.rdbuf();
			CHECK(Input && !Text.str().empty());
			const auto Source = ReadForm(Text.str(), Catalog());
			const auto SourceBytes = WriteForm(Source, Catalog());
			TUiContext Context;
			TApplication Application(Context);
			const TTypedFormRuntimeAdapter<TBehavior> Adapter(&Register, &Fields);
			TFormLoadOptions Options;
			Options.Components = Dcl::GetBuiltinFormComponents();
			Options.RuntimeAdapter = &Adapter;
			auto Loaded = LoadForm(Context, Source, Options);
			auto& Root = dynamic_cast<TBehavior&>(Loaded.GetRoot());
			auto& Button = *Root.Button.Get();
			auto& Panel = *Loaded.GetReference<TPanel>(PanelId).Get();
			Root.Name = "RenamedForm";
			Button.Name = "RenamedButton";
			Root.Caption = L"Captured ✓ 😀";
			Root.SetGeometry(Dcl::TFormGeometry{ { 120, 80 }, { 620, 400 } });
			Button.SetGeometry(Dcl::TChildGeometry{ { 20, 35 }, 110, 32 });
			Button.Enabled = false;
			Root.Adopt(Panel.Extract(Button));
			auto& NewParent = Root.Create<TPanel>();
			NewParent.Name = "NewParent";
			NewParent.SetGeometry(Dcl::TChildGeometry{ { 300, 20 }, 200, 100 });
			NewParent.Parent = &Root;
			Button.Parent = &NewParent;
			Root.Erase(*Root.Status.Get());
			auto& NewStatus = Root.Create<TLabel>();
			NewStatus.Name = "NewStatus";
			NewStatus.Parent = &Root;
			NewStatus.Caption = L"Changed status";
			Root.Status = TComponentRef<TLabel>(NewStatus);
			auto& Added = Root.Create<TComponent>();
			Added.Name = "NewData";
			std::vector<TComponentRef<TControl>> Order(0);
			for (std::size_t I = Root.GetControlCount(); I > 0; --I)
			{
				Order.emplace_back(Root.GetControl(I - 1));
			}
			Root.ReorderControls(Order);
			auto Capture = CaptureForm(Loaded);
			const auto ParentId = FindId(Capture.GetDocument(), "NewParent");
			const auto NewStatusId = FindId(Capture.GetDocument(), "NewStatus");
			const auto AddedId = FindId(Capture.GetDocument(), "NewData");
			CHECK(Capture.GetReference<TButton>(ButtonId).Get() == &Button);
			CHECK(Node(Capture.GetDocument(), ButtonId).Name == "RenamedButton");
			CHECK(Node(Capture.GetDocument(), ButtonId).Parent.Id == ParentId);
			CHECK(Node(Capture.GetDocument(), RootId).Components[1] == ButtonId);
			CHECK(Node(Capture.GetDocument(), PanelId).Components.empty());
			for (const auto& Visual : Capture.GetDocument().GetData().ZOrder)
			{
				if (Visual.Container == RootId)
				{
					CHECK(Visual.Children.size() == Order.size());
					for (std::size_t I = 0; I < Order.size(); ++I)
					{
						CHECK(Capture.GetReference(Visual.Children[I]).Get() == Order[I].Get());
					}
				}
			}
			CHECK(ParentId == "00000000000000000000000000000005");
			CHECK(NewStatusId == "00000000000000000000000000000006");
			CHECK(AddedId == "00000000000000000000000000000007");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Capture.GetReference(StatusId);
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Loaded.GetReference(StatusId);
				}));
			CHECK(Loaded.GetSource() == Source && WriteForm(Loaded.GetSource(), Catalog()) == SourceBytes);
			auto CaptureAgain = CaptureForm(Capture);
			CHECK(CaptureAgain.GetDocument() == Capture.GetDocument());
			ShowHost(Root);
			const auto Handle = Button.GetHandle();
			const auto Identity = Button.GetIdentity();
			Root.RecreateHandle();
			CHECK(Capture.GetReference<TButton>(ButtonId).Get()->GetIdentity() == Identity);
			CHECK(Button.HandleAllocated() && Handle != nullptr);
			Button.Enabled = true;
			Root.LoadedSeed = &Loaded;
			SendMessageW(Button.GetHandle(), BM_CLICK, 0, 0);
			CHECK(Root.Clicks == 1 && Root.CapturedInHandler);
			const auto& HandlerDoc = Root.CapturedInHandler.GetDocument();
			CHECK(Node(HandlerDoc, ButtonId).Events[0].Symbol == "OnApply");
			CHECK(Capture.GetReference<TLabel>(NewStatusId).Get()->GetCaption() == L"Button clicks: 1");
			Button.GetOnClick().Clear();
			const auto Cleared = CaptureForm(Loaded);
			CHECK(Node(Cleared.GetDocument(), ButtonId).Events.empty());
			CHECK(Node(Loaded.GetSource(), ButtonId).Events[0].Symbol == "OnApply");
			CHECK(PostMessageW(Root.GetHandle(), WM_CLOSE, 0, 0));
			CHECK(Application.Run(Root) == 0);
			const auto Bytes = WriteForm(HandlerDoc, Catalog());
			const auto Parsed = ReadForm(Bytes, Catalog());
			CHECK(WriteForm(Parsed, Catalog()) == Bytes);
			FieldStatus = FindId(Parsed, "NewStatus");
			FieldButton = FindId(Parsed, "RenamedButton");
			auto Reloaded = LoadForm(Context, Parsed, Options);
			auto& Reopened = dynamic_cast<TBehavior&>(Reloaded.GetRoot());
			CHECK(Reopened.Name == "RenamedForm" && Reopened.GetCaption() == L"Captured ✓ 😀");
			CHECK(Reopened.Button.Get()->Owner == &Reopened);
			CHECK(Reopened.Button.Get()->Parent == Reloaded.GetReference<TPanel>(FindId(Parsed, "NewParent")).Get());
			CHECK(Reopened.GetGeometry() == Dcl::TControlGeometry(Dcl::TFormGeometry{ { 120, 80 }, { 620, 400 } }));
			CHECK(Reopened.Button.Get()->GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 20, 35 }, 110, 32 }));
			CHECK(!Reopened.GetNativeBounds() && !Reopened.Button.Get()->GetNativeBounds());
			ShowHost(Reopened);
			SendMessageW(Reopened.Button.Get()->GetHandle(), BM_CLICK, 0, 0);
			CHECK(Reopened.Clicks == 1 && Reopened.Status.Get()->GetCaption() == L"Button clicks: 1");
			CHECK(PostMessageW(Reopened.GetHandle(), WM_CLOSE, 0, 0));
			CHECK(Application.Run(Reopened) == 0);
			auto Moved = std::move(Capture);
			CHECK(!Capture && Moved);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Capture.GetDocument();
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Moved.GetReference<TButton>(NewStatusId);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Moved.GetReference("Missing");
				}));
			const auto Snapshot = Moved.GetDocument();
			const auto Borrowed = Moved.GetReference(ButtonId);
			Loaded = TLoadedForm{};
			CHECK(!Borrowed && Moved.GetDocument() == Snapshot);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Moved.GetReference(ButtonId);
				}));
			CHECK(Throws<TFormCaptureError>(
				[&]
				{
					CaptureForm(Moved);
				}));
		}
	}

	void TypedPublicCapture()
	{
		using namespace Dcl;
		using namespace DclTestEvents;
		TUiContext Ui;
		const TTypedFormRuntimeAdapter<TFormReceiver> Adapter(&DclTestEvents::Register, &DclTestEvents::BindFields);
		TFormLoadOptions O;
		O.Components = Components();
		O.RuntimeAdapter = &Adapter;
		auto Loaded = LoadForm(Ui, Document(), O);
		auto& Root = dynamic_cast<TFormReceiver&>(Loaded.GetRoot());
		Fire(*Root.Field.Get());
		CHECK(Root.Calls == 8);
		TFormCaptureOptions C;
		C.Components = O.Components;
		const auto Captured = CaptureForm(Loaded, C);
		CHECK(Captured.GetDocument() == Loaded.GetSource());
		auto Again = LoadForm(Ui, WriteForm(Captured.GetDocument(), O.Components->GetCatalog()), O);
		CHECK(Again.GetSource() == Loaded.GetSource());
	}

	int Entry()
	{
		DclTests::Run("independent public Runtime capture consumer", Consumer);
		DclTests::Run("independent typed named capture consumer", TypedPublicCapture);
		DclTests::Run("independent production range capture",
			[]
			{
				using namespace Dcl;
				TUiContext Ui;
				const TTypedFormRuntimeAdapter<DclRangeTests::TReceiver> Adapter(&DclRangeTests::Register);
				TFormLoadOptions O;
				O.Components = GetBuiltinFormComponents();
				O.RuntimeAdapter = &Adapter;
				auto Loaded = LoadForm(Ui, DclRangeTests::Document(), O);
				const auto C = CaptureForm(Loaded);
				CHECK(C.GetDocument() == Loaded.GetSource());
				O.Mode = TConstructionMode::Design();
				auto Design = LoadForm(Ui, WriteForm(C.GetDocument(), O.Components->GetCatalog()), O);
				CHECK(Design.GetSource() == C.GetDocument() &&
					Design.GetReference<TUpDown>(DclRangeTests::SpinId).Get()->GetAssociate().Get() ==
						Design.GetReference(DclRangeTests::BuddyId).Get());
			});
		std::printf("%u checks, %u failures\n", DclTests::Checks, DclTests::Failures);
		return DclTests::Failures ? 1 : 0;
	}

} // namespace DclTests::CaptureConsumer
