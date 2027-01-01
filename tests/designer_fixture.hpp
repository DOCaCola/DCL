#pragma once
#include "designer_test_access.hpp"
#include <memory>
#include <vector>
#include "fixture_groups.hpp"
#include "native_fixture.hpp"
#include "designer_grid_fixture.hpp"

namespace DclTests
{
	template<class Tag>
	class TDesignerFixtureLease
	{
		struct TEnvironment
		{
			Dcl::TUiContext Ui;
			Dcl::TApplication App{ Ui };
			Dcl::TComponentPtr<DclDesigner::TDesignerShell> Shell;
			bool Leased = false, Visible = false;
			DclDesigner::TDesignerTestAccess::TInitialShellView InitialView{};

			void ResetForScenario()
			{
				if (Shell && !Shell->HandleAllocated())
					DclDesigner::TDesignerTestAccess::RequireNoDeferredPreparation(*Shell);
				if (!Shell || !Shell->HandleAllocated())
				{
					DclDesigner::TDesignerHostOptions Options;
					if constexpr (requires { Tag::HostOptions(); })
						Options = Tag::HostOptions();
					Options.GridSettings = std::make_shared<TMemoryDesignerGridSettings>();
					Options.LayoutSettings = std::make_shared<TMemoryDesignerLayoutStore>();
					Shell = Dcl::MakeComponent<DclDesigner::TDesignerShell>(Dcl::TConstructionContext(Ui), Options);
					Shell->InstallDeferredFailureHandler(App);
					Shell->Start(SW_SHOWNOACTIVATE, false);
					InitialView = DclDesigner::TDesignerTestAccess::InitialShellView(*Shell);
				}
				else
					DclDesigner::TDesignerTestAccess::ResetForScenario(*Shell, InitialView);
				if (Visible)
					RealizeHost(*Shell, TDesktopPolicy::Visible);
				else
					ApplyDesktop(Shell->GetHandle(), TDesktopPolicy::Hidden);
			}
		};

	public:
		explicit TDesignerFixtureLease(bool Visible)
		{
			if (!Registered_)
			{
				TFixtureGroups::Register(ReleaseAll);
				Registered_ = true;
			}
			for (auto& Slot : Pool_)
				if (Slot && !Slot->Leased && Slot->Visible == Visible)
				{
					Environment_ = Slot.get();
					break;
				}
			if (!Environment_)
			{
				Pool_.push_back(std::make_unique<TEnvironment>());
				Environment_ = Pool_.back().get();
				Environment_->Visible = Visible;
			}
			Callbacks_.Enter(Environment_->App);
			Environment_->ResetForScenario();
			Environment_->Leased = true;
		}

		~TDesignerFixtureLease() noexcept
		{
			auto& E = *Environment_;
			E.Leased = false;
			if (E.Shell)
			{
				CHECK(!DclDesigner::TDesignerTestAccess::DeferredPreparationArmed(*E.Shell));
			}
			if (E.Shell && !E.Visible)
			{
				CHECK(!IsWindowVisible(E.Shell->GetHandle()));
			}
			if (E.Shell && IsIconic(E.Shell->GetHandle()))
				E.Shell.reset();
			Callbacks_.CheckCompletion("designer fixture completion");
			Callbacks_.Exit();
			if (E.App.GetLastException())
			{
				for (auto& Slot : Pool_)
					if (Slot.get() == &E)
					{
						Slot.reset();
						break;
					}
			}
		}

		Dcl::TUiContext& Ui()
		{
			return Environment_->Ui;
		}

		Dcl::TApplication& App()
		{
			return Environment_->App;
		}

		Dcl::TComponentPtr<DclDesigner::TDesignerShell>& Shell()
		{
			return Environment_->Shell;
		}

	private:
		static void ReleaseAll()
		{
			for (const auto& Slot : Pool_)
				if (Slot && Slot->Leased)
					throw std::logic_error("Designer fixture lease survived its scenario.");
			Pool_.clear();
		}

		inline static bool Registered_ = false;
		inline static std::vector<std::unique_ptr<TEnvironment>> Pool_;
		TEnvironment* Environment_ = nullptr;
		TNativeCallbackScope Callbacks_;
	};
}
