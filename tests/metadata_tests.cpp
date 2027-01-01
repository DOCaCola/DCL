#include <dcl/windows_popup_edits.hpp>
#include <dcl/windows_button_groups.hpp>
#include <dcl/windows_categories.hpp>
#include <dcl/windows_band_controls.hpp>
#include <dcl/windows_grid_editors.hpp>
#include <dcl/windows_data_grid.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include <dcl/windows_async_process.hpp>
#include <dcl/windows_timer.hpp>
#include <dcl/windows_application_events.hpp>
#include <dcl/windows_application_properties.hpp>
#include <dcl/windows_popup_notifier.hpp>
#include <dcl/windows_tray_icon.hpp>
#include <dcl/windows_balloon_hint.hpp>
#include <dcl/windows_idle_timer.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_color_lists.hpp>
#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_scrolling.hpp>
#include <dcl/windows_graphics.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_property_grid.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include "../src/platform/windows/callback_failure.hpp"
#include "../src/core/accessibility_access.hpp"
#include "../src/platform/windows/utf_conversion.hpp"
#include <dcl_example/meter.hpp>
#include "test_support.hpp"
#include "shape_image_document.hpp"
#include "image_variant_budget_fixtures.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include <dcl/windows.hpp>
#include <array>
#include <limits>
#include <cstdlib>

namespace DclTests::Metadata
{

	namespace
	{
		using namespace Dcl;
		using namespace DclTests;
		unsigned Instances = 0, Setters = 0, Destroyed = 0;

		class TProbe : public TComponent
		{
		public:
			explicit TProbe(TConstructionKey Key)
				: TComponent(Key)
			{
				++Instances;
			}

			unsigned char GetSmall() const
			{
				return Small_;
			}

			void SetSmall(unsigned char Value)
			{
				CheckMutable();
				++Setters;
				Small_ = Value;
				if (Dispose)
				{
					Dispose();
				}
			}

			bool GetFlag() const
			{
				return Flag_;
			}

			void SetFlag(bool Value)
			{
				CheckMutable();
				++Setters;
				Flag_ = Value;
			}

			TComponentRef<TComponent> GetTarget() const
			{
				return Target_;
			}

			void SetTarget(TComponentRef<TComponent> Value)
			{
				CheckMutable();
				if (auto* Target = Value.Get())
				{
					CheckRelationship(*Target);
				}
				++Setters;
				Target_ = Value;
			}

			std::function<void()> Dispose;

			using TIdentityClass = TProbe;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TMetadataProbe", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					const std::array Properties{ MakeProperty<TProbe, std::int64_t, &TProbe::GetSmall, &TProbe::SetSmall>(
													 "Small", nullptr, TPropertyRole::PersistentValue),
						MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("Flag", nullptr, TPropertyRole::PersistentValue),
						MakeProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget, &TProbe::SetTarget>(
							"Target", &TComponent::StaticIdentity(), TPropertyRole::PersistentValue),
						MakeReadOnlyProperty<TProbe, std::int64_t, &TProbe::GetSmall>("ReadOnly"),
						MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("Runtime") };
					const std::array<TPropertyAssignment, 3> Defaults{ { { "Small", std::int64_t{ 42 } }, { "Flag", true },
						{ "Target", TComponentRef<TComponent>{} } } };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
						Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
				}();
				return Type;
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return StaticIdentity();
			}

		protected:
			~TProbe() noexcept override
			{
				++Destroyed;
			}

		private:
			unsigned char Small_ = 42;
			bool Flag_ = true;
			TComponentRef<TComponent> Target_;
		};

		class TBoundsProbe : public TPanel
		{
		public:
			explicit TBoundsProbe(TConstructionKey Key)
				: TPanel(Key)
			{
				++Instances;
			}

			unsigned BoundsCalls = 0, CaptionCalls = 0;

		protected:
			void ApplyNativePixelBounds(TPixelBounds Value) override
			{
				++BoundsCalls;
				TPanel::ApplyNativePixelBounds(Value);
			}

			void ApplyCaption(const std::wstring& Value) override
			{
				++CaptionCalls;
				TPanel::ApplyCaption(Value);
			}
		};

		class TImpostor : public TComponent
		{
		public:
			explicit TImpostor(TConstructionKey Key)
				: TComponent(Key)
			{
			}

			const TClassIdentity& GetClassIdentity() const override
			{
				return TProbe::StaticIdentity();
			}
		};

		class TThrowingPanel : public TBoundsProbe
		{
		public:
			explicit TThrowingPanel(TConstructionKey Key)
				: TBoundsProbe(Key)
			{
			}

		protected:
			void ApplyCaption(const std::wstring&) override
			{
				throw std::runtime_error("live setter failure");
			}
		};

		bool Equal(const TPropertyValue& A, const TPropertyValue& B)
		{
			if (A.index() != B.index())
			{
				return false;
			}
			return std::visit(
				[&](const auto& Value)
				{
					using T = std::decay_t<decltype(Value)>;
					if constexpr (std::same_as<T, TComponentRef<TComponent>>)
					{
						return Value.GetIdentity() == std::get<T>(B).GetIdentity();
					}
					else
					{
						return Value == std::get<T>(B);
					}
				},
				A);
		}

		void PresentationMetadata()
		{
			const std::array<TPropertyChoice, 2> Choices{ { { std::int64_t{ 1 }, L"One" }, { std::int64_t{ 2 }, L"Two" } } };
			const std::array Properties{ MakeProperty<TProbe, std::int64_t, &TProbe::GetSmall, &TProbe::SetSmall>(
				"Choice", nullptr, TPropertyRole::RuntimeOnly, nullptr, L"A choice", Choices) };
			const Dcl::TClassIdentity Type_Identity("Choices", &TComponent::StaticIdentity());
			const TClassDescriptor Type(
				Type_Identity, &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {}, Dcl::TClassConstruction::Abstract);
			const auto* P = Type.FindProperty("Choice");
			CHECK(P->GetChoices().size() == 2 && P->GetDescription() == L"A choice");
			P->Validate(std::int64_t{ 1 });
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					P->Validate(std::int64_t{ 3 });
				}));
			const std::array<TPropertyChoice, 2> Duplicate{ { { std::int64_t{ 1 }, L"One" }, { std::int64_t{ 1 }, L"Another" } } };
			const std::array Bad{ MakeProperty<TProbe, std::int64_t, &TProbe::GetSmall, &TProbe::SetSmall>(
				"Choice", nullptr, TPropertyRole::RuntimeOnly, nullptr, L"", Duplicate) };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Invalid_Identity("BadChoices", nullptr);
					TClassDescriptor Invalid(Invalid_Identity, nullptr, std::vector(Bad.begin(), Bad.end()), {}, Dcl::TClassConstruction::Abstract);
				}));
			CHECK(!TButton::StaticClass().FindEvent("OnClick")->GetDescription().empty());
		}

#include "reference_deletion_metadata_tests.inc"

		void DefaultsAndCapabilities()
		{
			const auto Before = Instances;
			const auto& ProbeType = TProbe::StaticClass();
			const auto Prepared = ProbeType.PreparePersistentValues();
			CHECK(Instances == Before && Prepared.GetValues().size() == 3);
			CHECK(std::get<std::int64_t>(Prepared.Get("Small")) == 42);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Prepared.Get("Missing");
				}));
			CHECK(TComponent::StaticClass().FindProperty("Name")->GetRole() == TPropertyRole::Structural);
			CHECK(TComponent::StaticClass().FindProperty("Owner")->IsReadOnly());
			CHECK(!TComponent::StaticClass().GetVisualCapabilities().Visual);
			CHECK(TControl::StaticClass().GetVisualCapabilities().Visual);
			CHECK(TForm::StaticClass().GetVisualCapabilities().TopLevelOnly);
			CHECK(TPanel::StaticClass().GetVisualCapabilities().AcceptsChildren);
			CHECK(!TButton::StaticClass().GetVisualCapabilities().AcceptsChildren);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TForm::StaticClass().ValidateVisualParent(TPanel::StaticClass());
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TButton::StaticClass().ValidateVisualParent(TButton::StaticClass());
				}));
			TButton::StaticClass().ValidateVisualParent(TPanel::StaticClass());
			TLabel::StaticClass().ValidateVisualParent(TForm::StaticClass());
			const std::array Types{ &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(), &TLabel::StaticClass(),
				&TToolBar::StaticClass(), &TToolBarButton::StaticClass() };
			TUiContext Ui;
			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
			{
				const auto& Type = Registry.GetClass(I);
				for (const auto* Property : Type.GetEffectiveProperties())
				{
					if (Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
						continue;
					if (Property->GetName() == "Font" && Type.IsA(TControl::StaticIdentity()))
						CHECK(Property == TControl::StaticClass().FindProperty("Font"));
					bool HasProvider = Property->HasPreparedWrite();
					for (const auto* Group : Type.GetEffectiveGroups())
						for (const auto& Member : Group->GetMembers())
							if (Member == Property->GetName())
								HasProvider = Group->HasPreparedWrite();
					CHECK(HasProvider);
				}
			}
			for (const auto* Type : Types)
			{
				const auto Values = Type->PreparePersistentValues();
				CHECK(Instances == Before);
				auto Object = Registry.Create(Type->GetName(), TConstructionContext(Ui));
				for (const auto& Value : Values.GetValues())
				{
					CHECK(Equal(Type->FindProperty(Value.Name)->Get(*Object), Value.Value));
				}
			}
			CHECK(TForm::StaticClass().FindProperty("Geometry") == TControl::StaticClass().FindProperty("Geometry"));
			CHECK(std::get<TControlGeometry>(*TForm::StaticClass().FindDefault("Geometry")) ==
				TControlGeometry(TFormGeometry{ { 100, 100 }, { 640, 480 } }));
			CHECK(
				std::get<TControlGeometry>(*TButton::StaticClass().FindDefault("Geometry")) == TControlGeometry(TChildGeometry{ { 0, 0 }, 80, 24 }));
			for (const auto Name : { "Left", "Top", "Width", "Height" })
				CHECK(!TControl::StaticClass().FindProperty(Name));
			CHECK(!TForm::StaticClass().FindDefault("Parent"));
		}

		void PreparationAndApplication()
		{
			const auto& Type = TProbe::StaticClass();
			const auto Before = Instances;
			for (const auto Name : { "Missing", "Name", "Owner", "ReadOnly", "Runtime" })
			{
				const std::array<TPropertyAssignment, 1> Input{ { { Name, true } } };
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Type.PreparePersistentValues(Input);
					}));
			}
			const std::array<TPropertyAssignment, 2> Duplicate{ { { "Small", std::int64_t{ 2 } }, { "Small", std::int64_t{ 3 } } } };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Type.PreparePersistentValues(Duplicate);
				}));
			const std::array<TPropertyAssignment, 1> Wrong{ { { "Small", true } } };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Type.PreparePersistentValues(Wrong);
				}));
			const std::array<TPropertyAssignment, 1> Narrow{ { { "Small", std::int64_t{ 256 } } } };
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Type.PreparePersistentValues(Narrow);
				}));
			CHECK(Instances == Before && Setters == 0);

			CHECK(Instances == Before);
			CHECK(Setters == 0);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TControl::StaticClass().PreparePersistentValues(Wrong);
				}));
			const auto* Caption = TControl::StaticClass().FindProperty("Caption");
			for (const auto& Text : { std::wstring(1, wchar_t{ 0xD800 }), std::wstring(1, wchar_t{ 0xDC00 }), std::wstring(L"a\0b", 3) })
			{
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Caption->Validate(Text);
					}));
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						TControl::ValidateCaption(Text);
					}));
			}
			Caption->Validate(std::wstring(L"Unicode \U0001F600"));
			const auto* Geometry = TControl::StaticClass().FindProperty("Geometry");
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Geometry->Validate(TControlGeometry(TChildGeometry{ { 0, 0 }, -1, 24 }));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Geometry->Validate(TControlGeometry(TChildGeometry{ { INT_MAX, 0 }, 1, 24 }));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TControl::StaticClass().FindProperty("Visible")->Validate(std::int64_t{ 1 });
				}));
			TUiContext Ui;
			auto Object = MakeComponent<TProbe>(TConstructionContext(Ui));
			const auto InitialSetters = Setters;
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Type.PreparePersistentValues(Narrow);
				}));
			CHECK(Setters == InitialSetters && Object->GetSmall() == 42);
			auto Values = Type.PreparePersistentValues(std::array<TPropertyAssignment, 1>{ { { "Small", std::int64_t{ 255 } } } });
			Values.Apply(*Object);
			CHECK(Object->GetSmall() == 255 && Object->GetFlag() && Setters == InitialSetters + 3);
			auto WrongReceiver = MakeComponent<TComponent>(TConstructionContext(Ui));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Values.Apply(*WrongReceiver);
				}));
			CHECK(Setters == InitialSetters + 3);
			auto Impostor = MakeComponent<TImpostor>(TConstructionContext(Ui));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Values.Apply(*Impostor);
				}));
			CHECK(Setters == InitialSetters + 3);

			TLoadCoordinator A(Ui), B(Ui);
			auto Candidate = MakeComponent<TProbe>(A.GetConstructionContext());
			auto Same = MakeComponent<TComponent>(A.GetConstructionContext());
			auto Other = MakeComponent<TComponent>(B.GetConstructionContext());
			const std::array<TPropertyAssignment, 1> Ref{ { { "Target", TComponentRef<TComponent>(*Other) } } };
			auto ReferenceValues = Type.PreparePersistentValues(Ref);
			const auto PreFailure = Setters;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					ReferenceValues.Apply(*Candidate);
				}));
			CHECK(Setters == PreFailure && !Candidate->GetTarget());
			auto SameValues = Type.PreparePersistentValues(std::array<TPropertyAssignment, 1>{ { { "Target", TComponentRef<TComponent>(*Same) } } });
			SameValues.Apply(*Candidate);
			CHECK(Candidate->GetTarget().Get() == Same.get() && Candidate->IsLoading());
			Same.reset();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					SameValues.Apply(*Candidate);
				}));
			A.Abort();
			Type.PreparePersistentValues().Apply(*Candidate);
			CHECK(!Candidate->GetTarget() && Candidate->IsLoading());
			const auto BeforeDispose = Destroyed;
			Object->Dispose = [&]
			{
				Object.reset();
				CHECK(Destroyed == BeforeDispose);
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Values.Apply(*Object);
				}));
			CHECK(!Object && Destroyed == BeforeDispose + 1);
		}

		void BoundsGroup()
		{
			TUiContext Ui;
			auto Panel = MakeComponent<TBoundsProbe>(TConstructionContext(Ui));
			Panel->SetGeometry(Dcl::TChildGeometry{ { INT_MAX - 100, 0 }, 100, 20 });
			Panel->BoundsCalls = Panel->CaptionCalls = 0;
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					{
						auto Geometry = std::get<Dcl::TChildGeometry>(Panel->GetGeometry());
						Geometry.Width = 200;
						Panel->SetGeometry(Geometry);
					}
				}));
			const auto& Type = TPanel::StaticClass();
			const Dcl::TControlGeometry Expected = Dcl::TChildGeometry{ { 0, 0 }, 200, 100 };
			const std::array<TPropertyAssignment, 2> Input{ { { "Geometry", Expected }, { "Caption", std::wstring(L"Prepared") } } };
			const auto Values = Type.PreparePersistentValues(Input);
			CHECK(Panel->BoundsCalls == 0 && Panel->CaptionCalls == 0 && !Panel->HandleAllocated());
			Values.Apply(*Panel);
			CHECK(Panel->GetGeometry() == Expected && !Panel->GetNativeBounds());
			CHECK(Panel->BoundsCalls == 0 && Panel->CaptionCalls == 1 && Panel->Caption == L"Prepared");
			const std::array<TPropertyAssignment, 1> Bad{ { { "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { INT_MAX, 0 }, 1, 1 } } } } };
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Type.PreparePersistentValues(Bad);
				}));
			CHECK(Panel->BoundsCalls == 0 && Panel->CaptionCalls == 1 && !Panel->HandleAllocated());
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					TControl::ValidateGeometry(Dcl::TChildGeometry{ { INT_MAX, 0 }, 1, 1 });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Type.PreparePersistentValues(
						std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TFormGeometry{ { 0, 0 }, { 200, 100 } } } } });
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Type.PreparePersistentValues(
						std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 0, 0 }, 200, std::nullopt } } } });
				}));
			TLoadCoordinator Design(Ui, TConstructionMode::Design());
			auto Preview = MakeComponent<TBoundsProbe>(Design.GetConstructionContext());
			Values.Apply(*Preview);
			CHECK(Preview->BoundsCalls == 0 && Preview->IsLoading() && !Preview->HandleAllocated() && Preview->GetGeometry() == Expected);
			Design.Commit();
			CHECK(!Preview->IsApplicationReady());
			auto Throwing = MakeComponent<TThrowingPanel>(TConstructionContext(Ui));
			Throwing->SetGeometry(Dcl::TChildGeometry{ { 1, 2 }, 3, 4 });
			Throwing->BoundsCalls = 0;
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					Values.Apply(*Throwing);
				}));
			CHECK(Throwing->BoundsCalls == 0 && Throwing->GetCaption().empty());
			CHECK(Throwing->GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 1, 2 }, 3, 4 }) && !Throwing->GetNativeBounds());
		}

		class TTextProbe : public TComponent
		{
		public:
			explicit TTextProbe(TConstructionKey Key)
				: TComponent(Key)
			{
				++Instances;
			}

			std::string_view GetText() const
			{
				return Text_;
			}

			std::wstring_view GetWide() const
			{
				return Wide_;
			}

			void SetText(std::string_view Value)
			{
				CheckMutable();
				++Setters;
				Text_ = Value;
			}

			void SetWide(std::wstring_view Value)
			{
				CheckMutable();
				++Setters;
				Wide_ = Value;
			}

			using TIdentityClass = TTextProbe;

			static const Dcl::TClassIdentity& StaticIdentity()
			{
				static const Dcl::TClassIdentity Identity("TextProbe", &TComponent::StaticIdentity());
				return Identity;
			}

			static const TClassDescriptor& StaticClass()
			{
				static const Dcl::TClassDescriptor Type = []
				{
					const std::array Properties{ MakeProperty<TTextProbe, std::string, &TTextProbe::GetText, &TTextProbe::SetText>(
													 "Text", nullptr, TPropertyRole::PersistentValue),
						MakeProperty<TTextProbe, std::wstring, &TTextProbe::GetWide, &TTextProbe::SetWide>(
							"Wide", nullptr, TPropertyRole::PersistentValue) };
					const std::array<TPropertyAssignment, 2> Defaults{ { { "Text", std::string(160, 'x') },
						{ "Wide", std::wstring(160, L'\u03BB') } } };
					const std::array<std::string_view, 2> Members{ "Text", "Wide" };
					const std::array Groups{ TPropertyGroupDescriptor(
						"TextPair", Members,
						[](std::span<const TPropertyValue> Values)
						{
							if (std::get<std::string>(Values[0]).empty() || std::get<std::wstring>(Values[1]).empty())
							{
								throw std::invalid_argument("Text pair must be nonempty.");
							}
						},
						[](TComponent& Component, std::span<const TPropertyValue> Values)
						{
							auto& Object = Detail::DescriptorReceiver<TTextProbe>(Component);
							Object.SetText(std::get<std::string>(Values[0]));
							Object.SetWide(std::get<std::wstring>(Values[1]));
						},
						[](TComponent& Component)
						{
							(void)Detail::DescriptorReceiver<TTextProbe>(Component);
						}) };

					return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
						Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()));
				}();
				return Type;
			}

		private:
			std::string Text_;
			std::wstring Wide_;
		};

		void MalformedMetadata()
		{
			const auto& Base = TProbe::StaticClass();
			const auto BadDefault = [&](std::span<const TPropertyAssignment> Defaults)
			{
				return Throws<std::invalid_argument>(
					[&]
					{
						const Dcl::TClassIdentity Bad_Identity("Bad", &Base.GetIdentity());
						TClassDescriptor Bad(
							Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, std::vector(Defaults.begin(), Defaults.end()));
					});
			};
			CHECK(BadDefault(std::array<TPropertyAssignment, 1>{ { { "Missing", true } } }));
			CHECK(BadDefault(std::array<TPropertyAssignment, 1>{ { { "Runtime", true } } }));
			CHECK(BadDefault(std::array<TPropertyAssignment, 1>{ { { "ReadOnly", std::int64_t{ 1 } } } }));
			CHECK(BadDefault(std::array<TPropertyAssignment, 1>{ { { "Flag", std::int64_t{ 1 } } } }));
			CHECK(BadDefault(std::array<TPropertyAssignment, 2>{ { { "Flag", true }, { "Flag", false } } }));
			const std::array<TPropertyAssignment, 1> Narrow{ { { "Small", std::int64_t{ 256 } } } };
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &Base.GetIdentity());
					TClassDescriptor Bad(Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, std::vector(Narrow.begin(), Narrow.end()));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					MakeReadOnlyProperty<TProbe, std::int64_t, &TProbe::GetSmall>("Bad", nullptr, TPropertyRole::PersistentValue);
				}));
			const std::array Extra{ MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>(
				"Extra", nullptr, TPropertyRole::PersistentValue) };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &Base.GetIdentity());
					TClassDescriptor Bad(Bad_Identity, &Base, std::vector(Extra.begin(), Extra.end()), {}, Dcl::TClassConstruction::Concrete);
				}));
			const Dcl::TClassIdentity Abstract_Identity("Abstract", &Base.GetIdentity());
			TClassDescriptor Abstract(Abstract_Identity, &Base, std::vector(Extra.begin(), Extra.end()), {}, Dcl::TClassConstruction::Abstract);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Abstract.PreparePersistentValues();
				}));
			const auto Validate = +[](std::span<const TPropertyValue>) {};
			const auto Apply = +[](TComponent&, std::span<const TPropertyValue>) {};
			const auto Receiver = +[](TComponent& Object)
			{
				(void)Detail::DescriptorReceiver<TProbe>(Object);
			};
			const auto BadGroup = [&](std::span<const std::string_view> Members)
			{
				const std::array Groups{ TPropertyGroupDescriptor("Group", Members, Validate, Apply, Receiver) };
				return Throws<std::invalid_argument>(
					[&]
					{
						const Dcl::TClassIdentity Bad_Identity("Bad", &Base.GetIdentity());
						TClassDescriptor Bad(
							Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(Groups.begin(), Groups.end()));
					});
			};
			CHECK(BadGroup(std::array<std::string_view, 1>{ "Missing" }));
			CHECK(BadGroup(std::array<std::string_view, 1>{ "Runtime" }));
			CHECK(BadGroup(std::array<std::string_view, 2>{ "Flag", "Flag" }));
			const std::array<std::string_view, 2> First{ "Small", "Flag" }, Second{ "Flag", "Target" };
			const std::array FirstGroup{ TPropertyGroupDescriptor("First", First, Validate, Apply, Receiver) };
			const Dcl::TClassIdentity Grouped_Identity("Grouped", &Base.GetIdentity());
			TClassDescriptor Grouped(
				Grouped_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(FirstGroup.begin(), FirstGroup.end()));
			const std::array SecondGroup{ TPropertyGroupDescriptor("Second", Second, Validate, Apply, Receiver) };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &Grouped.GetIdentity());
					TClassDescriptor Bad(
						Bad_Identity, &Grouped, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(SecondGroup.begin(), SecondGroup.end()));
				}));
			const std::array DuplicateNames{ TPropertyGroupDescriptor("First", First, Validate, Apply, Receiver),
				TPropertyGroupDescriptor("First", Second, Validate, Apply, Receiver) };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &Base.GetIdentity());
					TClassDescriptor Bad(Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {},
						std::vector(DuplicateNames.begin(), DuplicateNames.end()));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TPropertyGroupDescriptor Bad("Bad", {}, Validate, Apply, Receiver);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", nullptr);
					TClassDescriptor Bad(
						Bad_Identity, nullptr, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, TVisualCapabilities{ false, true, false });
				}));
			const std::array<TPropertyAssignment, 1> BadCaption{ { { "Caption", std::wstring(1, wchar_t{ 0xD800 }) } } };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &TPanel::StaticIdentity());
					TClassDescriptor Bad(Bad_Identity, &TPanel::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract,
						std::vector(BadCaption.begin(), BadCaption.end()));
				}));
			const std::array<TPropertyAssignment, 1> BadBounds{ { { "Geometry", TControlGeometry(TChildGeometry{ { INT_MAX, 0 }, 200, 100 }) } } };
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					const Dcl::TClassIdentity Bad_Identity("Bad", &TPanel::StaticIdentity());
					TClassDescriptor Bad(Bad_Identity, &TPanel::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract,
						std::vector(BadBounds.begin(), BadBounds.end()));
				}));
			TUiContext Ui;
			auto Target = MakeComponent<TComponent>(TConstructionContext(Ui));
			CHECK(BadDefault(std::array<TPropertyAssignment, 1>{ { { "Target", TComponentRef<TComponent>(*Target) } } }));
			const auto* Reference = Base.FindProperty("Target");
			Reference->ValidateReferenceType(TForm::StaticClass());
			CHECK(Reference->GetReferenceType() == &TComponent::StaticIdentity());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Base.FindProperty("Flag")->ValidateReferenceType(Base);
				}));
			const auto TypedReference =
				MakeProperty<TProbe, TComponentRef<TComponent>, &TProbe::GetTarget, &TProbe::SetTarget>("TypedTarget", &TForm::StaticIdentity());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TypedReference.ValidateReferenceType(TPanel::StaticClass());
				}));
		}

#include "property_withholding_tests.inc"

		void DeferredReferenceMetadata()
		{
			const auto& Type = TTreeNode::StaticClass();
			const auto* Parent = Type.FindProperty("ParentNode");
			CHECK(Parent && Parent->GetReferenceType() == &Type.GetIdentity());
			Parent->ValidateReferenceType(Type);
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Parent->ValidateReferenceType(TPanel::StaticClass());
				}));
			const auto Read = +[](const TComponent&) -> TPropertyValue
			{
				return TComponentRef<TComponent>{};
			};
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TPropertyDescriptor Bad("Bad", TValueKind::ComponentReference, Read, nullptr, &TComponent::StaticIdentity(),
						TPropertyRole::RuntimeOnly, nullptr, nullptr, nullptr, {}, {}, TReferenceLoadPhase::References, &TTreeNode::StaticIdentity);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TPropertyDescriptor Bad("Bad", TValueKind::Integer, Read, nullptr, nullptr, TPropertyRole::RuntimeOnly, nullptr, nullptr, nullptr,
						{}, {}, TReferenceLoadPhase::References, &TTreeNode::StaticIdentity);
				}));
			TUiContext Ui;
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Tree = Root->Create<TTreeView>();
			auto& N = Tree.AddNode({}, L"Node");
			auto& Panel = Root->Create<TPanel>();
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Parent->Set(N, TComponentRef<TComponent>(Panel));
				}));
			CHECK(!N.GetParentNode() && N.GetTreeView().Get() == &Tree);
			const auto& TreeType = TTreeView::StaticClass();
			const auto Before = Failures;
			CHECK(!TreeType.FindProperty("Caption") && TreeType.CanConstruct());
			CHECK(TreeType.FindProperty("Font") == TControl::StaticClass().FindProperty("Font"));
			CHECK(TreeType.GetLayoutCapabilities() == (TLayoutCapabilities{ 63, true, true, true }));
			CHECK(Tree.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 24 }) && Tree.GetMinWidth() == 0 &&
				Tree.GetMinHeight() == 0);
			CHECK(std::get<TControlGeometry>(*TreeType.FindDefault("Geometry")) == TControlGeometry(TChildGeometry{ { 0, 0 }, 80, 24 }));
			const auto* Images = TreeType.FindProperty("Images");
			const auto* Selected = TreeType.FindProperty("SelectedNode");
			CHECK(Images && Selected && Images->GetReferenceType() == &TImageList::StaticIdentity() &&
				Selected->GetReferenceType() == &Type.GetIdentity());
			CHECK(Images->GetReferenceLoadPhase() == TReferenceLoadPhase::Attachments &&
				Selected->GetReferenceLoadPhase() == TReferenceLoadPhase::Attachments &&
				Parent->GetReferenceLoadPhase() == TReferenceLoadPhase::References);
			CHECK(TreeType.FindEvent("OnSelectionChange") && TreeType.FindEvent("OnActivate") && Type.FindEvent("OnExpandedChange"));
			if (Failures != Before)
				throw TScenarioFailure{};
			std::printf(
				"7N_TREE_METADATA caption_withheld=1 effective_count=17 full_layout=1 constructor_defaults=1 typed_reference_phases=1 events=3\n");
		}

		void LogicalRelationshipMetadata()
		{
			const auto& Base = TProbe::StaticClass();
			const Dcl::TClassIdentity Related_Identity("Related", &Base.GetIdentity());
			const TClassDescriptor Related(
				Related_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, {}, {}, {}, "Target");
			const Dcl::TClassIdentity Inherited_Identity("Inherited", &Related.GetIdentity());
			const TClassDescriptor Inherited(Inherited_Identity, &Related, {}, {}, Dcl::TClassConstruction::Abstract);
			CHECK(Related.GetLogicalParentProperty() == "Target" && Inherited.GetLogicalParentProperty() == "Target");
			const auto Refuse = [&](const TClassDescriptor& Parent, std::string_view Key, std::span<const std::string_view> Withheld = {})
			{
				const Dcl::TClassIdentity Bad_Identity("BadRelation", &Parent.GetIdentity());
				TClassDescriptor Bad(
					Bad_Identity, &Parent, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Withheld, {}, {}, Key);
			};
			for (const auto Key : { "Missing", "Small", "ReadOnly", "Runtime" })
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Refuse(Base, Key);
					}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Refuse(Related, "Target");
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Refuse(Related, "Small");
				}));
			const std::array<std::string_view, 1> Withheld{ "Target" };
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Refuse(Related, "", Withheld);
				}));
			CHECK(TTreeNode::StaticClass().GetLogicalParentProperty() == "ParentNode");
			CHECK(TTreeNode::StaticClass().FindProperty("ParentNode")->GetReferenceType() == &TTreeNode::StaticIdentity());
			std::printf(
				"7N_LOGICAL_RELATION inherited=1 nonredeclared=1 nonwithheld=1 effective_mutable_persistent_reference=1 deferred_self_resolution_safe=1\n");
		}

		void OwnedTables()
		{
			const TClassIdentity Identity = []
			{
				const std::string ClassName = "OwnedDescriptorWithTemporaryTables";
				return TClassIdentity(ClassName, nullptr);
			}();
			const auto Type = [&]
			{
				const std::string PropertyName = "OwnedPersistentProperty", GroupName = "OwnedPropertyGroup";
				const std::wstring Description(80, L'd'), Label(80, L'c');
				const std::array Choices{ TPropertyChoice{ std::int64_t{ 1 }, Label } };
				std::vector<TPropertyDescriptor> Properties{ TPropertyDescriptor(
					PropertyName, TValueKind::Integer,
					[](const TComponent&) -> TPropertyValue
					{
						return std::int64_t{ 1 };
					},
					[](TComponent&, const TPropertyValue&) {}, nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, [](TComponent&) {},
					Description, Choices) };
				const std::array<std::string_view, 1> Members{ PropertyName };
				std::vector<TPropertyGroupDescriptor> Groups{ TPropertyGroupDescriptor(
					GroupName, Members, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {},
					[](TComponent&) {}) };
				std::vector<TPropertyAssignment> Defaults{ { PropertyName, std::int64_t{ 1 } } };
				return TClassDescriptor(
					Identity, nullptr, std::move(Properties), {}, TClassConstruction::Abstract, std::move(Defaults), std::move(Groups));
			}();
			const auto* Property = Type.FindProperty("OwnedPersistentProperty");
			CHECK(Type.GetName() == "OwnedDescriptorWithTemporaryTables" && Property);
			CHECK(Property->GetDescription() == std::wstring(80, L'd') && Property->GetChoices().front().Label == std::wstring(80, L'c'));
			CHECK(Type.GetDeclaredGroups().front().GetName() == "OwnedPropertyGroup" &&
				Type.GetDeclaredGroups().front().GetMembers().front() == "OwnedPersistentProperty");
			CHECK(std::get<std::int64_t>(*Type.FindDefault("OwnedPersistentProperty")) == 1 &&
				std::get<std::int64_t>(Type.PreparePersistentValues().Get("OwnedPersistentProperty")) == 1);
		}

#include "metadata_write_tests.inc"
#include "accessibility_authored_tests.inc"
#include "accessibility_peer_core_tests.inc"
#include "metadata_rows_tests.inc"
	} // namespace

	int Entry()
	{
		Run("class-owned accessibility peer core", AccessibilityPeerCore);
		Run("authored accessibility atomic metadata", AuthoredAccessibility);
		Run("metadata owns temporary tables and names", OwnedTables);
		Run("prepared live property write boundaries", PreparedWrites);
		Run("declared pure validation refusal boundary", DeclaredValidationRefusals);
		Run("shared metadata row planning", MetadataRowPlanning);
		Run("compound Geometry fields preserve each selected object", GeometryMetadataRows);
		Run("scroll bar record members preserve each selected object", ScrollBarMetadataRows);
		Run("typed Font rows and visual-parent preview basis", FontMetadataRows);
		Run("typed Shape styles and bounded Picture rows", ShapeImageMetadataRows);
		Run("logical relationship metadata", LogicalRelationshipMetadata);
		Run("explicit group replacement and unchanged effective groups", GroupReplacement);
		Run("deferred self reference metadata and invalid resolver combinations", DeferredReferenceMetadata);
		Run("Pages metadata, factories and intrinsic exclusions", PageMetadata);
		Run("inherited property withholding and unchanged effective order", PropertyWithholding);
		Run("presentation metadata", PresentationMetadata);
		Run("declarative reference deletion metadata", ReferenceDeletionMetadata);
		Run("defaults and pure capabilities", DefaultsAndCapabilities);
		Run("preparation and application boundaries", PreparationAndApplication);
		Run("completed bounds group", BoundsGroup);
		Run("malformed metadata", MalformedMetadata);

		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Metadata
