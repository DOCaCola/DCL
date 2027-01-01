#include "command_glyph_oracle.hpp"
#include "test_support.hpp"
#include "file_filters_input.hpp"
#include "modal_completion.hpp"
#include "accessibility_failure_observation.hpp"
#include "desktop_policy.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include <functional>
#include <chrono>

namespace DclTests::FileFilters
{
	namespace
	{
		using namespace Dcl;
		std::function<void(TFileFiltersDialog&)> Actor;
		unsigned ActorCalls = 0;
		bool Continue = false;

		void Opened(TFileFiltersDialog& D)
		{
			TModalCompletion Completion(D);
			++ActorCalls;
			Continue = false;
			const auto Call = Actor;
			Call(D);
			if (Continue)
				Completion.Dialog = {};
		}

		void Arm(std::function<void(TFileFiltersDialog&)> Call)
		{
			Actor = std::move(Call);
			ActorCalls = 0;
			FilterAccess::Opened(Opened);
		}

		TFileDialogFilterEditValue Initial()
		{
			return { TFileDialogFilterCollection(std::array{
						 TFileDialogFilter{ L"Same", L"*.one" }, TFileDialogFilter{ L"Same", L"*.two" }, TFileDialogFilter{ L"Third", L"*.three" } }),
				1 };
		}

		bool AddEnabled(TFileFiltersDialog& D)
		{
			auto& Tools = FilterAccess::Toolbar(D);
			TBBUTTON Button{};
			FILTER_CHECK(NativeSendMessage(Tools.GetHandle(), TB_GETBUTTON, 0, reinterpret_cast<LPARAM>(&Button)));
			const auto State = NativeSendMessage(Tools.GetHandle(), TB_GETSTATE, Button.idCommand, 0);
			FILTER_CHECK(State != -1);
			const bool Enabled = (State & TBSTATE_ENABLED) != 0;
			FILTER_CHECK(Enabled == Tools.GetItem(0).GetAction().Get()->GetEnabled());
			return Enabled;
		}

		void Behavior()
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Design = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
			const auto Components = Design->GetComponentCount();
			FILTER_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Design->Create<TFileFiltersDialog>();
				}));
			FILTER_CHECK(Design->GetComponentCount() == Components && !Design->HandleAllocated() && !App.GetLastException());
			auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
			Owner->Visible = false;
			Owner->Realize();
			auto Dialog = MakeComponent<TFileFiltersDialog>(TConstructionContext(Ui));
			unsigned Accepted = 0;
			TFileFiltersDialogOptions Options;
			Options.Value = Initial();
			Options.Current = []
			{
				return true;
			};
			Options.Accept = [&](const TFileDialogFilterEditValue&)
			{
				++Accepted;
				return TFileFiltersAcceptResult{};
			};
			const auto Original = Options.Value;
			auto Invalid = Options;
			Invalid.Value.FilterIndex = 3;
			FILTER_CHECK(Throws<std::out_of_range>(
				[&]
				{
					Dialog->Execute(*Owner, Invalid, SW_HIDE);
				}));
			FILTER_CHECK(!Dialog->HandleAllocated() && Options.Value == Original && !Accepted);
			TUiContext Other;
			auto Foreign = MakeComponent<TForm>(TConstructionContext(Other));
			FILTER_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Dialog->Execute(*Foreign, Options, SW_HIDE);
				}));
			FILTER_CHECK(!Dialog->HandleAllocated() && !Accepted);
			Arm(
				[&](TFileFiltersDialog& D)
				{
					FILTER_CHECK(!IsWindowEnabled(Owner->GetHandle()) && !IsWindowVisible(D.GetHandle()));
					FILTER_CHECK(D.GetWindowOwnerReference().Get() == Owner.get() && FilterAccess::Toolbar(D).GetItemCount() == 4);
					CommandGlyphOracle::CheckToolbar(FilterAccess::Toolbar(D),
						{ { 0, 0, "menu-add-item.ico" }, { 1, 1, "delete.ico" }, { 2, 2, "menu-move-up.ico" }, { 3, 3, "menu-move-down.ico" } });
					FILTER_CHECK(FilterAccess::Grid(D).GetColumns().GetCount() == 2 && FilterAccess::Grid(D).GetSelectedKey() == "2");
					FILTER_CHECK(FilterAccess::Configured(D).GetCurrentIndex() == 1);
					FilterTool(D, 2);
					FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 0 && FilterAccess::Draft(D).Filters.Get(0).Pattern == L"*.two");
					FILTER_CHECK(FilterAccess::Grid(D).GetSelectedKey() == "2");
					FilterTool(D, 3);
					FILTER_CHECK(FilterAccess::Draft(D) == Original);
					FilterChoice(D, 0);
					FilterText(FilterAccess::Caption(D), L"Duplicate");
					FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 0);
					FilterChoice(D, 1);
					const auto Valid = FilterAccess::Draft(D);
					FilterText(FilterAccess::Pattern(D), L"*.one;;*.two");
					FILTER_CHECK(FilterAccess::Draft(D) == Valid && !FilterAccess::Ok(D).GetEnabled());
					FILTER_CHECK(FilterAccess::Error(D) != nullptr);
					FilterText(FilterAccess::Pattern(D), L"*.ready; literal *");
					FILTER_CHECK(FilterAccess::Ok(D).GetEnabled() && FilterAccess::Draft(D).FilterIndex == 1);
					DWORD Start = 0, End = 0;
					NativeSendMessage(
						FilterAccess::Pattern(D).GetHandle(), EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
					FILTER_CHECK(Start == 18 && End == 18);
					FilterChoice(D, 2);
					FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 2);
					auto& Rows = FilterAccess::Grid(D);
					NativeSendMessage(Rows.GetHandle(), WM_KEYDOWN, VK_END, 0);
					NativeSendMessage(Rows.GetHandle(), WM_KEYUP, VK_END, 0);
					FILTER_CHECK(Rows.GetSelectedKey() == "3");
					FilterTool(D, 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 2 && FilterAccess::Draft(D).FilterIndex == 1);
					FilterTool(D, 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 1 && FilterAccess::Draft(D).FilterIndex == 0);
					FilterTool(D, 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 0 && FilterAccess::Draft(D).FilterIndex == 0);
					FILTER_CHECK(!FilterAccess::Configured(D).GetEnabled());
					FilterTool(D, 0);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 1 && FilterAccess::Draft(D).FilterIndex == 0);
					FilterText(FilterAccess::Caption(D), L"Images");
					FilterText(FilterAccess::Pattern(D), L"*.png;*.ico");
					NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Result = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Result.Result == TModalResult::Accepted);
			FILTER_CHECK(Result.Value.has_value());
			FILTER_CHECK(Accepted == 1);
			FILTER_CHECK(Result.Value->Filters.Get(0) == (TFileDialogFilter{ L"Images", L"*.png;*.ico" }) && Result.Value->FilterIndex == 0);
			FILTER_CHECK(Options.Value == Original && IsWindowEnabled(Owner->GetHandle()));
			Arm(
				[](TFileFiltersDialog& D)
				{
					FilterTool(D, 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 2 && FilterAccess::Draft(D).FilterIndex == 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.Get(1).Pattern == L"*.three");
					NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Deleted = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(Deleted.Result == TModalResult::Cancelled);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Accepted == 1);
			Arm(
				[](TFileFiltersDialog& D)
				{
					FilterTool(D, 0);
					NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Cancelled = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(Cancelled.Result == TModalResult::Cancelled);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Accepted == 1);
			bool Current = true;
			Options.Current = [&]
			{
				return Current;
			};
			Arm(
				[&](TFileFiltersDialog& D)
				{
					Current = false;
					NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Stale = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(Stale.Result == TModalResult::Aborted);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Accepted == 1);
			Options.Current = []
			{
				return true;
			};
			Options.Accept = [&](const auto&)
			{
				++Accepted;
				return TFileFiltersAcceptResult{ false, L"Explicit test refusal" };
			};
			Arm(
				[](TFileFiltersDialog& D)
				{
					NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
					FILTER_CHECK(D.GetDialogActive() && FilterAccess::Status(D) == L"Explicit test refusal");
					NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Refused = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(Refused.Result == TModalResult::Cancelled);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Accepted == 2);
			auto Disposed = MakeComponent<TForm>(TConstructionContext(Ui));
			Disposed->Visible = false;
			Disposed->Realize();
			Arm(
				[&](TFileFiltersDialog&)
				{
					Disposed.reset();
				});
			const auto OwnerDisposed = Dialog->Execute(*Disposed, Options, SW_HIDE);
			FILTER_CHECK(OwnerDisposed.Result == TModalResult::Aborted);
			FILTER_CHECK(ActorCalls == 1);
			FILTER_CHECK(Accepted == 2);
			Arm(
				[](TFileFiltersDialog&)
				{
					PostQuitMessage(73207);
					Continue = true;
				});
			const auto Quit = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(Quit.Result == TModalResult::Aborted);
			FILTER_CHECK(!Quit.Value);
			FILTER_CHECK(ActorCalls == 1);
			const auto OwnerWindow = Owner->GetHandle();
			const bool OwnerAlive = IsWindow(OwnerWindow) != FALSE, OwnerEnabled = IsWindowEnabled(OwnerWindow) != FALSE;
			std::printf("7P_FILTERS_QUIT phase=modal result=%u value=%d actors=%u owner=%p alive=%d enabled=%d\n", static_cast<unsigned>(Quit.Result),
				Quit.Value.has_value(), ActorCalls, OwnerWindow, OwnerAlive, OwnerEnabled);
			FILTER_CHECK(Owner->HandleAllocated());
			FILTER_CHECK(OwnerAlive);
			FILTER_CHECK(OwnerEnabled);
			const auto Code = App.Run(*Owner);
			const bool Retired = !IsWindow(OwnerWindow), Allocated = Owner->HandleAllocated();
			const auto Error = App.GetLastException();
			std::printf("7P_FILTERS_QUIT phase=outer code=%d owner=%p retired=%d allocated=%d error=%d\n", Code, OwnerWindow, Retired, Allocated,
				static_cast<bool>(Error));
			FILTER_CHECK(Code == 73207);
			FILTER_CHECK(Retired);
			FILTER_CHECK(!Allocated);
			FILTER_CHECK(!Error);
			Actor = {};
			FilterAccess::Opened(nullptr);
		}

		void Boundaries()
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
			Owner->Visible = false;
			Owner->Realize();
			auto Dialog = MakeComponent<TFileFiltersDialog>(TConstructionContext(Ui));
			std::vector<TFileDialogFilter> Values(256, TFileDialogFilter{ L"Files", L"*" });
			TFileFiltersDialogOptions Options;
			Options.Value = { TFileDialogFilterCollection(Values), 255 };
			Arm(
				[](TFileFiltersDialog& D)
				{
					FILTER_CHECK(AddEnabled(D));
					FilterText(FilterAccess::Caption(D), std::wstring(32767, L'a'));
					FILTER_CHECK(FilterAccess::Draft(D).Filters.Get(255).Caption.size() == 32767);
					FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 255);
					const auto Exact = FilterAccess::Draft(D);
					FilterText(FilterAccess::Caption(D), std::wstring(32768, L'a'));
					FILTER_CHECK(FilterAccess::Draft(D) == Exact && !FilterAccess::Ok(D).GetEnabled());
					FilterText(FilterAccess::Caption(D), std::wstring(32767, L'a'));
					const auto Status = FilterAccess::Caption(D).GetEditStatus();
					const auto NativeLength = GetWindowTextLengthW(FilterAccess::Caption(D).GetHandle());
					const auto CandidateLength = FilterAccess::Draft(D).Filters.Get(255).Caption.size();
					const bool Enabled = FilterAccess::Ok(D).GetEnabled();
					std::printf("7P_FILTERS_LIMIT phase=noop native_length=%d status=%u candidate_length=%zu ok=%d\n", NativeLength,
						static_cast<unsigned>(Status), CandidateLength, Enabled);
					FILTER_CHECK(Status == TTextEditStatus::InputLimited);
					FILTER_CHECK(!Enabled);
					FILTER_CHECK(FilterAccess::Draft(D) == Exact);
					FILTER_CHECK(NativeLength == 32767);
					auto Changed = std::wstring(32767, L'a');
					Changed.back() = L'b';
					FilterText(FilterAccess::Caption(D), Changed);
					FILTER_CHECK(FilterAccess::Caption(D).GetEditStatus() == TTextEditStatus::Ready);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.Get(255).Caption == Changed);
					FILTER_CHECK(FilterAccess::Ok(D).GetEnabled());
					FilterText(FilterAccess::Caption(D), std::wstring(32767, L'a'));
					FILTER_CHECK(FilterAccess::Caption(D).GetEditStatus() == TTextEditStatus::Ready);
					FILTER_CHECK(FilterAccess::Draft(D) == Exact);
					FILTER_CHECK(FilterAccess::Ok(D).GetEnabled());
					FilterTool(D, 0);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 257 && FilterAccess::Draft(D).FilterIndex == 255);
					NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto CountBound = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(CountBound.Result == TModalResult::Cancelled);
			FILTER_CHECK(ActorCalls == 1);
			Values.assign(32, TFileDialogFilter{ std::wstring(32766, L'a'), L"**" });
			Options.Value = { TFileDialogFilterCollection(Values), 0 };
			Arm(
				[&](TFileFiltersDialog& D)
				{
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 32 && !FilterAccess::Pending(D));
					FILTER_CHECK(AddEnabled(D));
					FilterText(FilterAccess::Pattern(D), L"***");
					FILTER_CHECK(FilterAccess::Draft(D).Filters.Get(0).Pattern == L"***" && FilterAccess::Ok(D).GetEnabled());
					FilterTool(D, 0);
					FILTER_CHECK(AddEnabled(D) && FilterAccess::Draft(D).Filters.GetCount() == 33);
					FilterTool(D, 1);
					FILTER_CHECK(FilterAccess::Draft(D).Filters.GetCount() == 32);
					FILTER_CHECK(FilterAccess::Draft(D).FilterIndex == 0 && !App.GetLastException() && !App.GetLastDeferredFailure());
					NativeSendMessage(FilterAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto AggregateBound = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(AggregateBound.Result == TModalResult::Cancelled);
			FILTER_CHECK(ActorCalls == 1);
			Actor = {};
			FilterAccess::Opened(nullptr);
		}

		struct TFilterOpeningReports
		{
			inline static TFilterOpeningReports* Current = nullptr;
			std::exception_ptr First;
			unsigned Count = 0;

			TFilterOpeningReports()
			{
				Current = this;
				Detail::TFormTestAccess::Reports(+[](std::exception_ptr Error, std::source_location) noexcept
					{
						auto& S = *Current;
						if (!S.Count++)
							S.First = Error;
					});
			}

			~TFilterOpeningReports()
			{
				Detail::TFormTestAccess::Reports(nullptr);
				Current = nullptr;
			}
		};

		struct TProjectionFault
		{
			HWND Window = nullptr;
			unsigned Consumed = 0;

			static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
			{
				auto& F = *reinterpret_cast<TProjectionFault*>(P);
				if (M == LVM_SETITEMW && !F.Consumed)
				{
					++F.Consumed;
					return FALSE;
				}
				if (M == WM_NCDESTROY)
				{
					RemoveWindowSubclass(W, Message, Id);
					F.Window = nullptr;
				}
				return DefSubclassProc(W, M, A, B);
			}

			~TProjectionFault()
			{
				if (Window)
					CHECK(RemoveWindowSubclass(Window, Message, 0x7F17));
			}
		};

		void ProjectionRecovery()
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
			Owner->Visible = false;
			Owner->Realize();
			auto Dialog = MakeComponent<TFileFiltersDialog>(TConstructionContext(Ui));
			unsigned Receipts = 0;
			bool FailedState = false;
			TDeferredFailureSource Source = TDeferredFailureSource::Continuations;
			App.GetOnDeferredFailure().BindRuntime(*Owner,
				[&](std::exception_ptr Error, TDeferredFailureSource S)
				{
					++Receipts;
					Source = S;
					FILTER_CHECK(Error && !App.GetLastException());
					FailedState = FilterAccess::Pending(*Dialog) && !FilterAccess::Grid(*Dialog).HandleAllocated() &&
						FilterAccess::Draft(*Dialog).Filters.Get(1).Caption == L"Stored draft";
				});
			TFileFiltersDialogOptions Options;
			Options.Value = Initial();
			unsigned Accepts = 0;
			Options.Accept = [&](const auto&)
			{
				++Accepts;
				return TFileFiltersAcceptResult{};
			};
			Arm(
				[&](TFileFiltersDialog& D)
				{
					TProjectionFault Fault;
					Fault.Window = FilterAccess::Grid(D).GetHandle();
					FILTER_CHECK(SetWindowSubclass(Fault.Window, TProjectionFault::Message, 0x7F17, reinterpret_cast<DWORD_PTR>(&Fault)));
					FilterText(FilterAccess::Caption(D), L"Stored draft");
					FILTER_CHECK(Fault.Consumed == 1 && Receipts == 1 && FailedState && Accepts == 0);
					bool Recovered = false;
					Detail::TFormTestAccess::WithPump(
						D,
						+[](TForm& Form, Detail::TPumpFrame& Pump, void* Data)
						{
							auto& Done = *static_cast<bool*>(Data);
							auto& Editor = static_cast<TFileFiltersDialog&>(Form);
							const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
							int Quit = 0;
							FILTER_CHECK(PostMessageW(Form.GetHandle(), WM_NULL, 0, 0));
							while (std::chrono::steady_clock::now() < Deadline)
							{
								FILTER_CHECK(Detail::TFormTestAccess::PumpStep(Form, Pump, Quit));
								if (!FilterAccess::Pending(Editor) && FilterAccess::Grid(Editor).HandleAllocated())
								{
									Done = true;
									break;
								}
								MSG Queued{};
								if (!PeekMessageW(&Queued, nullptr, 0, 0, PM_NOREMOVE))
									FILTER_CHECK(PostMessageW(Form.GetHandle(), WM_NULL, 0, 0));
							}
						},
						&Recovered);
					FILTER_CHECK(Recovered && Receipts == 1 && !App.GetLastException());
					FILTER_CHECK(FilterAccess::Caption(D).GetEditText() == L"Stored draft" && FilterAccess::Draft(D).FilterIndex == 1);
					NativeSendMessage(FilterAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
				});
			const auto Result = Dialog->Execute(*Owner, Options, SW_HIDE);
			FILTER_CHECK(ActorCalls == 1 && Result.Result == TModalResult::Accepted && Result.Value && Accepts == 1);
			FILTER_CHECK(Result.Value->Filters.Get(1).Caption == L"Stored draft" && Options.Value == Initial());
			Actor = {};
			FilterAccess::Opened(nullptr);
			std::printf("7P_FILTERS_RECOVERY receipts=%u source=%u retired_observed=%d natural_retry=1\n", Receipts, static_cast<unsigned>(Source),
				FailedState);
		}
	}

	int Entry()
	{
		Run("File filters native toolbar, fields, identity and modal lifetime", Behavior);
		if (!Failures)
			Run("File filters document boundaries without truncation", Boundaries);
		if (!Failures)
			Run("File filters captured-view retirement and natural retry", ProjectionRecovery);
		return Failures ? 1 : 0;
	}
}
