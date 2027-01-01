#pragma once
#include "../../core/accessibility_access.hpp"
#include <windows.h>
#include <commctrl.h>
#include <exception>

namespace Dcl::Detail
{
	class TModalPublicationCallback;

	class TModalPublicationRetrieval
	{
	public:
		enum class TKind
		{
			None,
			Peek,
			Get
		};
		DCL_API TModalPublicationRetrieval(TUiContext*, TKind) noexcept;
		DCL_API ~TModalPublicationRetrieval() noexcept;
		TModalPublicationRetrieval(const TModalPublicationRetrieval&) = delete;
#ifdef DCL_RUNTIME_INSTRUMENTED
		struct TObservation
		{
			TKind Kind = TKind::None;
			bool Active = false;
			const TUiContext* Context = nullptr;
			const TAccessiblePublicationBatch* Token = nullptr;
		};

		DCL_API static TObservation Observe() noexcept;
#endif
	private:
		friend class TModalPublicationCallback;
		static TModalPublicationRetrieval*& Current() noexcept;
		TModalPublicationRetrieval* Previous_;
		TUiContext* Context_;
		const TAccessiblePublicationBatch* Token_;
		TKind Kind_;
		bool Active_ = true;
	};

	class TModalPublicationCallback
	{
	public:
		DCL_API explicit TModalPublicationCallback(UINT Message) noexcept;
		DCL_API ~TModalPublicationCallback() noexcept;
		TModalPublicationCallback(const TModalPublicationCallback&) = delete;

		template<SUBCLASSPROC Procedure>
		static LRESULT CALLBACK Subclass(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			TModalPublicationCallback Completion(Message);
			return Procedure(Window, Message, W, L, Id, Data);
		}

	private:
		TModalPublicationRetrieval* Frame_ = nullptr;
		int Uncaught_ = 0;
		bool Complete_ = false;
	};

	template<SUBCLASSPROC Procedure>
	BOOL SetModalPublicationSubclass(HWND Window, UINT_PTR Id, DWORD_PTR Data)
	{
		return SetWindowSubclass(Window, &TModalPublicationCallback::Subclass<Procedure>, Id, Data);
	}

	template<SUBCLASSPROC Procedure>
	BOOL RemoveModalPublicationSubclass(HWND Window, UINT_PTR Id)
	{
		return RemoveWindowSubclass(Window, &TModalPublicationCallback::Subclass<Procedure>, Id);
	}

	class TModalPublicationCompletion
	{
	public:
		explicit TModalPublicationCompletion(TUiContext& Context) noexcept
			: Context_(Context)
		{
		}

		~TModalPublicationCompletion() noexcept
		{
			Complete();
		}

		TModalPublicationCompletion(const TModalPublicationCompletion&) = delete;

		void Complete() noexcept
		{
			if (Completed_)
				return;
			Completed_ = true;
			TAccessibilityAccess::Checkpoint(Context_);
		}

	private:
		TUiContext& Context_;
		bool Completed_ = false;
	};
}
