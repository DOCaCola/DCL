#include <dcl/windows_bars.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include "desktop_policy.hpp"
#include "test_support.hpp"
#include <dcl/forms.hpp>
#include "../src/forms/capture_identity.hpp"
#include "../src/persistence/value_conversion.hpp"
#include <array>
#include <functional>
#include <limits>

namespace DclTests::Capture
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;

		TFormClassCatalog Catalog()
		{
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TActionList::StaticClass(),
				&TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(),
				&TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			return TFormClassCatalog(Types);
		}

		std::string IdOf(const TCapturedForm& Capture, std::string_view Name)
		{
			for (const auto& Entry : Capture.GetDocument().GetData().Nodes)
			{
				if (Entry.Name == Name)
				{
					return std::string(Entry.Id);
				}
			}
			throw std::logic_error("Expected name missing.");
		}

		void Expect(const std::function<void()>& Operation, TFormCaptureCode Code, std::string_view Id = {})
		{
			try
			{
				Operation();
				CHECK(false);
			}
			catch (const TFormCaptureError& Error)
			{
				CHECK(Error.GetDiagnostic().Code == Code);
				CHECK(Error.GetDiagnostic().Path.empty() || Error.GetDiagnostic().Path.front() == '/');
				if (!Id.empty())
				{
					CHECK(Error.GetDiagnostic().ComponentId == Id);
				}
			}
		}

		auto Root(TUiContext& Context)
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Context));
			Form->Name = "Main";
			return Form;
		}

		void Identity()
		{
			Detail::TDocumentCounter Counter;
			const std::array<std::string, 3> Reserved{ "00000000000000000000000000000001", "00000000000000000000000000000002",
				"00000000000000000000000000000000" };
			CHECK(Counter.Next(Reserved) == "00000000000000000000000000000003");
			Counter.Low = std::numeric_limits<std::uint64_t>::max();
			Counter.High = 4;
			CHECK(Counter.Next({}) == "00000000000000050000000000000000");
			Counter.High = std::numeric_limits<std::uint64_t>::max();
			Counter.Low = std::numeric_limits<std::uint64_t>::max() - 1;
			CHECK(Counter.Next({}) == "ffffffffffffffffffffffffffffffff");
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					Counter.Next({});
				}));
			CHECK(Counter.High == std::numeric_limits<std::uint64_t>::max() && Counter.Low == Counter.High);
			TUiContext Context;
			auto Form = Root(Context);
			auto& A = Form->Create<TComponent>();
			A.Name = "A";
			auto& B = Form->Create<TComponent>();
			B.Name = "B";
			auto Initial = CaptureForm(*Form);
			CHECK(IdOf(Initial, "Main") == "00000000000000000000000000000001");
			const auto AId = IdOf(Initial, "A");
			const auto BId = IdOf(Initial, "B");
			A.Name = "Renamed";
			B.Adopt(Form->Extract(A));
			auto Changed = CaptureForm(Initial);
			CHECK(IdOf(Changed, "Renamed") == AId && IdOf(Changed, "B") == BId);
			auto Departed = B.Extract(A);
			auto Excluding = CaptureForm(Changed);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Excluding.GetReference(AId);
				}));
			Form->Adopt(std::move(Departed));
			auto Returning = CaptureForm(Excluding);
			CHECK(IdOf(Returning, "Renamed") != AId);
			const auto Issued = IdOf(Returning, "Renamed");
			const auto Ref = Returning.GetReference(Issued);
			Form->Erase(A);
			CHECK(!Ref);
			auto Removed = CaptureForm(Returning);
			auto& New = Form->Create<TComponent>();
			New.Name = "Renamed";
			auto Added = CaptureForm(Removed);
			CHECK(IdOf(Added, "Renamed") != Issued && IdOf(Added, "Renamed") != AId);
			auto Moving = std::move(Added);

			Added = std::move(Moving);

			CHECK(Added && !Moving && Added.GetReference(IdOf(Added, "Renamed")).Get() == &New);
			// Seed a loaded graph with reservations at zero, one and the maximum.
			auto Seed = Initial.GetDocument();
			auto& Data = Seed.GetData();
			Data.Root = "ffffffffffffffffffffffffffffffff";
			Data.Nodes[0].Id = Data.Root;
			Data.Nodes[1].Id = "00000000000000000000000000000000";
			Data.Nodes[2].Id = "00000000000000000000000000000001";
			Data.Nodes[0].Components = { Data.Nodes[1].Id, Data.Nodes[2].Id };
			Data.ZOrder[0].Container = Data.Root;
			auto Loaded = LoadForm(Context, Seed);
			auto& Extra = Loaded.GetRoot().Create<TComponent>();
			Extra.Name = "Extra";
			auto Capture = CaptureForm(Loaded);
			CHECK(IdOf(Capture, "Extra") == "00000000000000000000000000000002");
			CHECK(IdOf(Capture, "Main") == Data.Root);
			Loaded.GetRoot().Erase(*Loaded.GetReference(Data.Nodes[2].Id).Get());
			auto WithoutOne = CaptureForm(Capture);
			auto& More = Loaded.GetRoot().Create<TComponent>();
			More.Name = "More";
			auto Next = CaptureForm(WithoutOne);
			CHECK(IdOf(Next, "More") == "00000000000000000000000000000003");
			CHECK(Loaded.GetSource() == NormalizeForm(Seed, Catalog()));
			TFormCaptureOptions Limit;
			Limit.Components = GetBuiltinFormComponents();
			Limit.Limits.Components = 1;
			CHECK(Throws<TFormError>(
				[&]
				{
					CaptureForm(Next, Limit);
				}));
			auto Retry = CaptureForm(Next);
			CHECK(Retry.GetDocument() == Next.GetDocument());
		}

		class TBehavior : public TForm
		{
		public:
			explicit TBehavior(TConstructionKey Key)
				: TForm(Key)
			{
			}

			void Notify(TComponent&)
			{
			}
		};

		class TDerivedBehavior : public TBehavior
		{
		public:
			explicit TDerivedBehavior(TConstructionKey Key)
				: TBehavior(Key)
			{
			}
		};

		class TCustomButton : public TButton
		{
		public:
			explicit TCustomButton(TConstructionKey Key)
				: TButton(Key)
			{
			}
		};

		class TCustomList : public TListBox
		{
		public:
			explicit TCustomList(TConstructionKey Key)
				: TListBox(Key)
			{
			}
		};

		std::function<void(TForm&)> DescriptorAction;
		unsigned BehaviorDestroyed = 0;

		class TObserved : public TBehavior
		{
		public:
			explicit TObserved(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				if (DescriptorAction)
				{
					DescriptorAction(*const_cast<TObserved*>(this));
				}
				return TForm::StaticIdentity();
			}

		protected:
			~TObserved() noexcept override
			{
				++BehaviorDestroyed;
			}
		};

		class TWrongWire : public TBehavior
		{
		public:
			explicit TWrongWire(TConstructionKey Key)
				: TBehavior(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return TPanel::StaticIdentity();
			}
		};

		class TIncomplete : public TForm
		{
		public:
			explicit TIncomplete(TConstructionKey Key)
				: TForm(Key)
			{
				CHECK(Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm<TIncomplete>(*this);
					}));
			}
		};

		class TDrainObserver : public TComponent
		{
		public:
			TDrainObserver(TConstructionKey Key, TForm& Target, bool& Rejected)
				: TComponent(Key)
				, Target_(Target)
				, Rejected_(Rejected)
			{
			}

		protected:
			~TDrainObserver() noexcept override
			{
				try
				{
					(void)CaptureForm(Target_);
				}
				catch (const TFormCaptureError& Error)
				{
					Rejected_ = Error.GetDiagnostic().Code == TFormCaptureCode::RetirementDraining;
				}
			}

		private:
			TForm& Target_;
			bool& Rejected_;
		};

		void Failure()
		{
			TUiContext Context, OtherContext;
			auto Behavior = MakeComponent<TBehavior>(TConstructionContext(Context));
			Behavior->Name = "Behavior";
			auto& Button = Behavior->Create<TButton>();
			Button.Name = "Button";
			Button.Parent = Behavior.get();
			Expect(
				[&]
				{
					CaptureForm(*Behavior);
				},
				TFormCaptureCode::UnsupportedClass);
			Expect(
				[&]
				{
					CaptureForm<TForm>(*Behavior);
				},
				TFormCaptureCode::UnsupportedClass);
			auto Valid = CaptureForm<TBehavior>(*Behavior);
			const auto Baseline = Valid.GetDocument();
			CHECK(Valid);
			auto Derived = MakeComponent<TDerivedBehavior>(TConstructionContext(Context));
			Derived->Name = "Derived";
			Expect(
				[&]
				{
					CaptureForm<TBehavior>(*Derived);
				},
				TFormCaptureCode::UnsupportedClass);
			CHECK(CaptureForm<TDerivedBehavior>(*Derived));
			auto Wrong = MakeComponent<TWrongWire>(TConstructionContext(Context));
			Wrong->Name = "Wrong";
			Expect(
				[&]
				{
					CaptureForm<TWrongWire>(*Wrong);
				},
				TFormCaptureCode::UnsupportedClass);
			auto Incomplete = MakeComponent<TIncomplete>(TConstructionContext(Context));
			Incomplete->Name = "Complete";
			CHECK(CaptureForm<TIncomplete>(*Incomplete));
			THandlerTable<TBehavior> Table(*Behavior);
			Table.Register<&TBehavior::Notify>("OnApply");
			Button.GetOnClick().BindNamed(Table, "OnApply");
			auto Named = CaptureForm(Valid);
			CHECK(Named.GetDocument().GetData().Nodes[1].Events[0].Symbol == "OnApply");
			Button.GetOnClick().Bind<&TBehavior::Notify>(*Behavior);
			Expect(
				[&]
				{
					CaptureForm(Named);
				},
				TFormCaptureCode::InvalidBinding);
			Button.GetOnClick().BindRuntime(*Behavior, [](TComponent&) {});
			Expect(
				[&]
				{
					CaptureForm(Named);
				},
				TFormCaptureCode::InvalidBinding);
			auto Other = MakeComponent<TBehavior>(TConstructionContext(Context));
			Other->Name = "Other";
			THandlerTable<TBehavior> External(*Other);
			External.Register<&TBehavior::Notify>("Outside");
			Button.GetOnClick().BindNamed(External, "Outside");
			Expect(
				[&]
				{
					CaptureForm(Named);
				},
				TFormCaptureCode::InvalidBinding);
			Other.reset();
			Expect(
				[&]
				{
					CaptureForm(Named);
				},
				TFormCaptureCode::InvalidBinding);
			auto& ReceiverChild = Behavior->Create<TComponent>();
			ReceiverChild.Name = "ReceiverChild";
			THandlerTable<TComponent> ChildTable(ReceiverChild);
			ChildTable.Register<&TComponent::Erase>("ChildReceiver");
			Button.GetOnClick().BindNamed(ChildTable, "ChildReceiver");
			Expect(
				[&]
				{
					CaptureForm(Named);
				},
				TFormCaptureCode::InvalidBinding);
			Button.GetOnClick().Clear();
			Behavior->Erase(ReceiverChild);
			auto& ChildReceiver = Behavior->Create<TBehavior>();
			ChildReceiver.Name = "Nested";
			// Nested forms are rejected before event inspection.
			Expect(
				[&]
				{
					CaptureForm<TBehavior>(*Behavior);
				},
				TFormCaptureCode::UnsupportedClass);
			Behavior->Erase(ChildReceiver);
			Button.GetOnClick().Clear();
			Table.Register<&TBehavior::Notify>(std::string(1, static_cast<char>(0xff)));
			Button.GetOnClick().BindNamed(Table, std::string(1, static_cast<char>(0xff)));
			CHECK(Throws<TFormError>(
				[&]
				{
					CaptureForm(Named);
				}));
			Button.GetOnClick().Clear();
			auto Empty = CaptureForm(Named);
			CHECK(Empty.GetDocument().GetData().Nodes[1].Events.empty());
			CHECK(Named.GetDocument().GetData().Nodes[1].Events.size() == 1 && Valid.GetDocument() == Baseline);
			Table.Register<&TBehavior::Notify>(std::string(257, 'x'));
			Button.GetOnClick().BindNamed(Table, std::string(257, 'x'));
			CHECK(Throws<TFormError>(
				[&]
				{
					CaptureForm(Empty);
				}));
			Button.GetOnClick().Clear();
			auto& Custom = Behavior->Create<TCustomButton>();
			Custom.Name = "Custom";
			Custom.Parent = Behavior.get();
			Expect(
				[&]
				{
					CaptureForm(Empty);
				},
				TFormCaptureCode::UnsupportedClass);
			Behavior->Erase(Custom);
			auto& CustomList = Behavior->Create<TCustomList>();
			CustomList.Name = "CustomList";
			CustomList.Parent = Behavior.get();
			Expect(
				[&]
				{
					CaptureForm(Empty);
				},
				TFormCaptureCode::UnsupportedClass);
			Behavior->Erase(CustomList);
			auto& Nested = Behavior->Create<TForm>();
			Nested.Name = "Nested";
			Expect(
				[&]
				{
					CaptureForm(Empty);
				},
				TFormCaptureCode::UnsupportedClass);
			Behavior->Erase(Nested);
			auto Outside = Root(Context);
			Button.Parent = Outside.get();
			Expect(
				[&]
				{
					CaptureForm(Empty);
				},
				TFormCaptureCode::InvalidRelationship);
			Button.Parent = nullptr;
			CHECK(Throws<TFormError>(
				[&]
				{
					CaptureForm(Empty);
				}));
			Button.Parent = Behavior.get();
			auto Foreign = MakeComponent<TButton>(TConstructionContext(Context));
			Foreign->Name = "Foreign";
			Foreign->Parent = Behavior.get();
			Expect(
				[&]
				{
					CaptureForm(Empty);
				},
				TFormCaptureCode::InvalidRelationship);
			Foreign.reset();
			auto& Unnamed = Behavior->Create<TComponent>();
			CHECK(Throws<TFormError>(
				[&]
				{
					CaptureForm(Empty);
				}));
			Behavior->Erase(Unnamed);
			auto Owner = MakeComponent<TComponent>(TConstructionContext(Context));
			auto Owned = Root(Context);
			auto* OwnedPointer = Owned.get();
			Owner->Adopt(std::move(Owned));
			Expect(
				[&]
				{
					CaptureForm(*OwnedPointer);
				},
				TFormCaptureCode::InvalidRelationship);
			TLoadCoordinator Pending(Context);
			auto Loading = MakeComponent<TForm>(Pending.GetConstructionContext());
			Loading->Name = "Loading";
			Expect(
				[&]
				{
					CaptureForm(*Loading);
				},
				TFormCaptureCode::InvalidState);
			Pending.Abort();
			Expect(
				[&]
				{
					CaptureForm(*Loading);
				},
				TFormCaptureCode::InvalidState);
			bool WrongThread = false;
			std::thread Worker(
				[&]
				{
					WrongThread = Throws<std::logic_error>(
						[&]
						{
							CaptureForm(Empty);
						});
				});
			Worker.join();
			CHECK(WrongThread);
			TFormLoadOptions DesignOptions;
			DesignOptions.Components = Dcl::GetBuiltinFormComponents();
			DesignOptions.Mode = TConstructionMode::Design();
			auto DesignDoc = Named.GetDocument();
			DesignDoc.GetData().Nodes[1].Events[0].Symbol = "UncompiledDesignSymbol";
			auto Design = LoadForm(Context, DesignDoc, DesignOptions);
			ShowHost(Design.GetRoot());
			CHECK(Design.GetReference<TButton>(DesignDoc.GetData().Nodes[1].Id).Get()->GetOnClick().GetBindingKind() == TEventBindingKind::Empty);
			Expect(
				[&]
				{
					CaptureForm(Design);
				},
				TFormCaptureCode::InvalidState);
			Expect(
				[&]
				{
					CaptureForm(Design.GetRoot());
				},
				TFormCaptureCode::InvalidState);
			Expect(
				[&]
				{
					CaptureForm<TForm>(Design.GetRoot());
				},
				TFormCaptureCode::InvalidState);
			const auto DesignBytes = WriteForm(Design.GetSource(), Catalog());
			CHECK(ReadForm(DesignBytes, Catalog()) == NormalizeForm(DesignDoc, Catalog()));
			CHECK(Design.GetSource().GetData().Nodes[1].Events[0].Symbol == "UncompiledDesignSymbol");
			Design.GetRoot().Close();
			bool DrainRejected = false;
			{
				auto Temporary = MakeComponent<TDrainObserver>(TConstructionContext(Context), *Outside, DrainRejected);
			}
			CHECK(DrainRejected && CaptureForm(*Outside));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					CaptureForm(TLoadedForm{});
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					CaptureForm(TCapturedForm{});
				}));
		}

		class TReferenceProbe : public TComponent
		{
		public:
			explicit TReferenceProbe(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			TComponentRef<TComponent> GetTarget() const
			{
				return Target;
			}

			TComponentRef<TComponent> Target;
		};

		void References()
		{
			TUiContext Context;
			auto Target = MakeComponent<TButton>(TConstructionContext(Context));
			const auto Property =
				MakeReadOnlyProperty<TReferenceProbe, TComponentRef<TComponent>, &TReferenceProbe::GetTarget>("Target", &TButton::StaticIdentity());
			const std::array<Detail::TCaptureAssociation, 1> Entries{ Detail::TCaptureAssociation(
				"00000000000000000000000000000001", TComponentRef<TComponent>(*Target), &TButton::StaticClass()) };
			const auto Ref = TComponentRef<TComponent>(*Target);
			CHECK(!Detail::CaptureReference({}, Entries, Property).Id);
			CHECK(Detail::CaptureReference(Ref, Entries, Property).Id == Entries[0].Id);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Detail::CaptureReference(Ref, {}, Property);
				}));
			const auto WrongType = MakeReadOnlyProperty<TReferenceProbe, TComponentRef<TComponent>, &TReferenceProbe::GetTarget>(
				"PanelTarget", &TPanel::StaticIdentity());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Detail::CaptureReference(Ref, Entries, WrongType);
				}));
			Target.reset();
			CHECK(Ref.GetIdentity() != 0 && !Ref);
			CHECK(Detail::CaptureReference(Ref, Entries, Property) == TDocumentReference{});
			TLoadCoordinator Coordinator(Context);
			auto Pending = MakeComponent<TButton>(Coordinator.GetConstructionContext());
			const auto PendingRef = TComponentRef<TComponent>(*Pending);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Detail::CaptureReference(PendingRef, {}, Property);
				}));
			// Private canonical conversion; invalid wide input cannot be installed
			// through ordinary built-in Caption setters.
			const TPropertyValue InvalidWide(std::in_place_type<std::wstring>, 1, wchar_t{ 0xd800 });
			CHECK(Throws<TFormError>(
				[&]
				{
					Detail::ConvertPropertyValue(InvalidWide);
				}));
			const TPropertyValue Wide(std::in_place_type<std::wstring>, L"Text ✓ 😀");
			CHECK(std::get<std::string>(Detail::ConvertPropertyValue(Wide)) == "Text ✓ 😀");
			CHECK(std::get<std::int64_t>(Detail::ConvertPropertyValue(TPropertyValue(std::int64_t{ 9007199254740993 }))) == 9007199254740993);
		}

		void Callbacks()
		{
			TUiContext Context;
			auto Observed = MakeComponent<TObserved>(TConstructionContext(Context));
			Observed->Name = "Observed";
			auto& Child = Observed->Create<TComponent>();
			Child.Name = "Child";
			auto Previous = CaptureForm<TObserved>(*Observed);
			const auto Snapshot = Previous.GetDocument();
			const auto ChildId = IdOf(Previous, "Child");
			DescriptorAction = [](TForm&)
			{
				throw std::runtime_error("descriptor failure");
			};
			Expect(
				[&]
				{
					CaptureForm(Previous);
				},
				TFormCaptureCode::DescriptorFailure);
			CHECK(Previous.GetDocument() == Snapshot && Previous.GetReference(ChildId).Get() == &Child);
			DescriptorAction = [](TForm& Root)
			{
				(void)CaptureForm<TObserved>(Root);
			};
			Expect(
				[&]
				{
					CaptureForm(Previous);
				},
				TFormCaptureCode::RecursiveCapture);
			DescriptorAction = {};
			CHECK(CaptureForm(Previous).GetDocument() == Snapshot);
			TUiContext OtherContext;
			auto Other = Root(OtherContext);
			bool OtherCaptured = false;
			DescriptorAction = [&](TForm&)
			{
				OtherCaptured = static_cast<bool>(CaptureForm(*Other));
			};
			CHECK(CaptureForm(Previous) && OtherCaptured);
			DescriptorAction = {};
			const auto ChildRef = TComponentRef<TComponent>(Child);
			DescriptorAction = [&](TForm& Root)
			{
				Root.Erase(Child);
			};
			Expect(
				[&]
				{
					CaptureForm(Previous);
				},
				TFormCaptureCode::Disposed, ChildId);
			CHECK(!ChildRef && Previous.GetDocument() == Snapshot);
			DescriptorAction = {};
			auto Without = CaptureForm(Previous);
			CHECK(Without.GetDocument().GetData().Nodes.size() == 1);
			const auto Before = BehaviorDestroyed;
			const auto RootRef = TComponentRef<TForm>(*Observed);
			DescriptorAction = [&](TForm&)
			{
				Observed.reset();
			};
			Expect(
				[&]
				{
					CaptureForm(Previous);
				},
				TFormCaptureCode::Disposed);
			CHECK(!RootRef && BehaviorDestroyed == Before + 1);
			DescriptorAction = {};
			CHECK(Previous.GetDocument() == Snapshot);
			CHECK(Throws<TFormCaptureError>(
				[&]
				{
					CaptureForm(Previous);
				}));
			for (const bool ThrowAfterDisposal : { false, true })
			{
				auto Victim = MakeComponent<TObserved>(TConstructionContext(Context));
				Victim->Name = "Victim";
				const auto Weak = TComponentRef<TForm>(*Victim);
				auto Seed = CaptureForm<TObserved>(*Victim);
				const auto Destructions = BehaviorDestroyed;
				{
					TDispatchScope Outer(Context);
					DescriptorAction = [&](TForm&)
					{
						Victim.reset();
						CHECK(!Weak && BehaviorDestroyed == Destructions);
						if (ThrowAfterDisposal)
						{
							throw std::runtime_error("disposed then threw");
						}
					};
					Expect(
						[&]
						{
							CaptureForm(Seed);
						},
						TFormCaptureCode::Disposed);
					CHECK(!Weak && BehaviorDestroyed == Destructions);
					DescriptorAction = {};
				}
				CHECK(BehaviorDestroyed == Destructions + 1);
			}
		}

		class TDeferredErase : public TComponent
		{
		public:
			TDeferredErase(TConstructionKey Key, TForm& Root, TComponent& Target, unsigned& Cleanups)
				: TComponent(Key)
				, Root_(Root)
				, Target_(Target)
				, Cleanups_(Cleanups)
			{
			}

		protected:
			~TDeferredErase() noexcept override
			{
				++Cleanups_;
				if (auto* Root = Root_.Get(); Root && Target_.Get())
				{
					Root->Erase(*Target_.Get());
				}
			}

		private:
			TComponentRef<TForm> Root_;
			TComponentRef<TComponent> Target_;
			unsigned& Cleanups_;
		};

		void DeferredDescriptorCleanup()
		{
			TUiContext Context;
			for (const bool ThrowLookup : { false, true })
			{
				auto Value = MakeComponent<TObserved>(TConstructionContext(Context));
				Value->Name = "Value";
				auto& Child = Value->Create<TComponent>();
				Child.Name = "Child";
				auto Seed = CaptureForm<TObserved>(*Value);
				unsigned Cleanups = 0;
				DescriptorAction = [&](TForm& Root)
				{
					auto Temporary = MakeComponent<TDeferredErase>(Root.GetConstructionContext(), Root, Child, Cleanups);
					CHECK(Cleanups == 0);
					if (ThrowLookup)
					{
						throw std::runtime_error("lookup then cleanup");
					}
				};
				Expect(
					[&]
					{
						CaptureForm(Seed);
					},
					ThrowLookup ? TFormCaptureCode::DescriptorFailure : TFormCaptureCode::Disposed);
				CHECK(Cleanups == 1 && Value->GetComponentCount() == 0);
				DescriptorAction = {};
				CHECK(CaptureForm(Seed).GetDocument().GetData().Nodes.size() == 1);
			}
			// Caller dispatch owns future cleanup. No forced drain, and the returned
			// document stays a snapshot when hostile cleanup later expires a weak entry.
			auto Value = MakeComponent<TObserved>(TConstructionContext(Context));
			Value->Name = "Value";
			auto& Child = Value->Create<TComponent>();
			Child.Name = "Child";
			auto Seed = CaptureForm<TObserved>(*Value);
			const auto ChildId = IdOf(Seed, "Child");
			unsigned Cleanups = 0;
			TCapturedForm Captured;
			{
				TDispatchScope Outer(Context);
				DescriptorAction = [&](TForm& Root)
				{
					auto Temporary = MakeComponent<TDeferredErase>(Root.GetConstructionContext(), Root, Child, Cleanups);
				};
				Captured = CaptureForm(Seed);
				CHECK(Cleanups == 0 && Captured.GetReference(ChildId).Get() == &Child);
				DescriptorAction = {};
			}
			CHECK(Cleanups == 1 && Captured.GetDocument().GetData().Nodes.size() == 2);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Captured.GetReference(ChildId);
				}));
		}

	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Scenario = Argv[1];
		if (Scenario == "identity")
		{
			Run("capture identity", Identity);
			Run("private reference conversion", References);
		}
		else if (Scenario == "failure")
		{
			Run("strict capture rejection", Failure);
			Run("hostile callback lifetime safety", Callbacks);
			Run("descriptor deferred cleanup", DeferredDescriptorCleanup);
		}
		else if (Scenario == "allocation")
		{
		}
		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Capture
