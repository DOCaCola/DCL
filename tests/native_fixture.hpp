#pragma once
#include "../src/platform/windows/window_geometry.hpp"
#include <dcl/windows.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <memory>
#include <vector>
#include "fixture_groups.hpp"
#include "desktop_policy.hpp"
#include "test_support.hpp"
#include "native_callback.hpp"

namespace DclTests
{
	// A group keeps its application/context and C++ host; each lease owns fresh children.
	// Native release removes scenario subclasses and retires input before reuse.
	template<class Tag, bool RetainHost = false>
	class TNativeFixtureLease
	{
		struct TEnvironment
		{
			Dcl::TUiContext Ui;
			Dcl::TApplication App{ Ui };
			Dcl::TComponentPtr<Dcl::TForm> Host;
			bool Leased = false;

			void ResetForScenario()
			{
				if (!Host)
					Host = Dcl::MakeComponent<Dcl::TForm>(Dcl::TConstructionContext(Ui));
				if constexpr (!RetainHost)
					Host->Visible = false;
				Host->Enabled = true;
				Host->SetGeometry(Dcl::TFormGeometry{ { 100, 100 }, { 640, 480 } });
				Host->Caption = L"";
			}
		};

	public:
		explicit TNativeFixtureLease(std::string_view ExpectedCallbackFailure = {})
			: Callbacks_(ExpectedCallbackFailure)
		{
			if (!Registered_)
			{
				TFixtureGroups::Register(ReleaseAll);
				Registered_ = true;
			}
			for (auto& Slot : Pool_)
				if (Slot && !Slot->Leased)
				{
					Environment_ = Slot.get();
					break;
				}
			if (!Environment_)
			{
				Pool_.push_back(std::make_unique<TEnvironment>());
				Environment_ = Pool_.back().get();
			}
			Callbacks_.Enter(Environment_->App);
			Environment_->ResetForScenario();
			Environment_->Leased = true;
			if constexpr (RetainHost)
				CheckCleanHost(*Environment_);
		}

		~TNativeFixtureLease() noexcept
		{
			auto& E = *Environment_;
			try
			{
				if (E.Host)
				{
					if constexpr (!RetainHost)
						E.Host->ReleaseHandle();
					ClearPopupAttachments(*E.Host);
					E.Host->SetMainMenu({});
					E.Host->SetActionList({});
					while (E.Host->GetComponentCount())
						E.Host->Erase(E.Host->GetComponent(E.Host->GetComponentCount() - 1));
				}
				if constexpr (RetainHost)
					CheckCleanHost(E);
				E.Leased = false;
				Callbacks_.CheckCompletion("native fixture completion");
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
			catch (...)
			{
				std::terminate();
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

		Dcl::TComponentPtr<Dcl::TForm>& Host()
		{
			return Environment_->Host;
		}

		void ExpectReported(std::exception_ptr Error) noexcept
		{
			Callbacks_.ExpectReported(Error);
		}

	private:
		static void ClearPopupAttachments(Dcl::TComponent& Owner)
		{
			if (auto* Control = dynamic_cast<Dcl::TControl*>(&Owner))
				Control->SetContextMenu({});
			if (auto* Item = dynamic_cast<Dcl::TToolBarButton*>(&Owner))
				Item->SetDropDownMenu({});
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
				ClearPopupAttachments(Owner.GetComponent(I));
		}

		static void CheckCleanHost(TEnvironment& E)
		{
			if (E.Host && E.Host->HandleAllocated())
			{
				CHECK(!GetWindow(E.Host->GetHandle(), GW_CHILD) && E.Host->GetComponentCount() == 0);
			}
		}

		static void ReleaseAll()
		{
			for (const auto& Slot : Pool_)
				if (Slot && Slot->Leased)
					throw std::logic_error("Native fixture lease survived its scenario.");
			Pool_.clear();
		}

		inline static bool Registered_ = false;
		inline static std::vector<std::unique_ptr<TEnvironment>> Pool_;
		TEnvironment* Environment_ = nullptr;
		TNativeCallbackScope Callbacks_;
	};
}
