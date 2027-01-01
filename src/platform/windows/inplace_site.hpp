#pragma once
#include "ole_host.hpp"
#include <dcl/windows_menus.hpp>
#include <ole2.h>
#include <wrl.h>
#include <system_error>

namespace Dcl::Detail
{
	using Microsoft::WRL::ChainInterfaces;
	using Microsoft::WRL::ClassicCom;
	using Microsoft::WRL::ComPtr;
	using Microsoft::WRL::Make;
	using Microsoft::WRL::RuntimeClass;
	using Microsoft::WRL::RuntimeClassFlags;

	inline void OleCheck(HRESULT Result, const char* Operation)
	{
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), Operation);
	}

	template<class F>
	HRESULT OleCallback(F&& Call) noexcept
	{
		try
		{
			return Call();
		}
		catch (const std::system_error& Error)
		{
			return HRESULT_FROM_WIN32(Error.code().value());
		}
		catch (const std::bad_alloc&)
		{
			return E_OUTOFMEMORY;
		}
		catch (...)
		{
			return E_FAIL;
		}
	}

	struct TOleFrame final
		: RuntimeClass<RuntimeClassFlags<ClassicCom>, ChainInterfaces<IOleInPlaceFrame, IOleInPlaceUIWindow, IOleWindow>>
		, TEmbeddedFrame
	{
		void ReleaseMenu() override;
		bool UsesMenu(HWND, HMENU) const override;
		void UpdateMenuItem(HMENU, UINT, const MENUITEMINFOW&) override;
		void AdjustClient(RECT&) const override;
		void Resized() override;
		bool TranslateKey(MSG&) override;

		TComponentRef<TForm> Form;
		HWND ControlWindow = nullptr;
		BORDERWIDTHS Border{};
		HMENU Shared = nullptr;
		HMENU SourceMenu = nullptr;
		std::vector<UINT> SourceSlots;
		bool Installed = false;
		bool Restoring = false;
		bool Invalidating = false;
		std::shared_ptr<void> Borrowed;

		void Restore()
		{
			if (!Installed || Restoring)
				return;
			Restoring = true;

			struct TExit
			{
				bool& Flag;

				~TExit()
				{
					Flag = false;
				}
			} Exit{ Restoring };

			const auto W = Window();
			if (W)
			{
				OleCheck(OleSetMenuDescriptor(nullptr, W, nullptr, nullptr, nullptr), "Remove OLE menu descriptor");
				const auto Main = Form.Get()->GetMainMenu();
				if (GetMenu(W) == Shared && !::SetMenu(W, Main ? Main.Get()->GetHandle() : nullptr))
					throw std::system_error(GetLastError(), std::system_category(), "Restore form menu");
				DrawMenuBar(W);
			}
			Installed = false;
		}

		void RemoveContainerItems()
		{
			if (Shared && IsMenu(Shared))
			{
				for (int P = GetMenuItemCount(Shared) - 1; P >= 0; --P)
				{
					MENUITEMINFOW Info{ sizeof(Info) };
					Info.fMask = MIIM_DATA;
					if (GetMenuItemInfoW(Shared, P, TRUE, &Info) && Info.dwItemData == reinterpret_cast<ULONG_PTR>(this))
						::RemoveMenu(Shared, P, MF_BYPOSITION);
				}
			}
			Shared = nullptr;
			SourceMenu = nullptr;
			SourceSlots.clear();
			Borrowed.reset();
		}

		ComPtr<IOleInPlaceActiveObject> Active;
		ComPtr<IOleInPlaceObject> InPlaceObject;

		HWND Window() const
		{
			return Form ? Form.Get()->GetHandle() : nullptr;
		}

		void Detach()
		{
			Restore();
			RemoveContainerItems();
			const HWND W = Window();
			if (W && TEmbeddedFrame::Get(W) == this)
			{
				RemovePropW(W, TEmbeddedFrame::Property);
				Border = {};
				Form.Get()->Realign();
			}
			if (ControlWindow)
			{
				RemovePropW(ControlWindow, TEmbeddedFrame::Property);
				ControlWindow = nullptr;
			}
			Active.Reset();
			InPlaceObject.Reset();
			Form = {};
		}

		HRESULT STDMETHODCALLTYPE GetWindow(HWND* Out) override
		{
			if (!Out)
				return E_POINTER;
			*Out = Window();
			return *Out ? S_OK : OLE_E_NOT_INPLACEACTIVE;
		}

		HRESULT STDMETHODCALLTYPE ContextSensitiveHelp(BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetBorder(LPRECT R) override
		{
			if (!R)
				return E_POINTER;
			return Window() && GetClientRect(Window(), R) ? S_OK : INPLACE_E_NOTOOLSPACE;
		}

		HRESULT STDMETHODCALLTYPE RequestBorderSpace(LPCBORDERWIDTHS B) override
		{
			RECT R{};
			if (!B || FAILED(GetBorder(&R)))
				return INPLACE_E_NOTOOLSPACE;
			return B->left >= 0 && B->right >= 0 && B->top >= 0 && B->bottom >= 0 && B->left <= R.right - B->right && B->top <= R.bottom - B->bottom
				? S_OK
				: INPLACE_E_NOTOOLSPACE;
		}

		HRESULT STDMETHODCALLTYPE SetBorderSpace(LPCBORDERWIDTHS B) override
		{
			if (!Window())
				return OLE_E_NOT_INPLACEACTIVE;
			if (B && FAILED(RequestBorderSpace(B)))
				return INPLACE_E_NOTOOLSPACE;
			Border = B ? *B : BORDERWIDTHS{};
			return OleCallback(
				[&]
				{
					Form.Get()->Realign();
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE SetActiveObject(IOleInPlaceActiveObject* Value, LPCOLESTR) override
		{
			Active = Value;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE InsertMenus(HMENU Menu, LPOLEMENUGROUPWIDTHS Widths) override
		{
			if (!Menu || !Widths)
				return E_INVALIDARG;
			if (ControlWindow || !Form || !Form.Get()->GetMainMenu())
				return INPLACE_E_NOTOOLSPACE;
			if (Shared)
				return E_UNEXPECTED;
			return OleCallback(
				[&]
				{
					const auto Main = Form.Get()->GetMainMenu();
					const auto Source = Main.Get()->GetHandle();
					Borrowed = RetainMainMenuProjection(*Form.Get());
					if (!Borrowed || !Source)
						return INPLACE_E_NOTOOLSPACE;
					SourceSlots.reserve(Main.Get()->GetItemCount());
					Shared = Menu;
					SourceMenu = Source;
					struct TRollback
					{
						TOleFrame& Frame;
						bool Complete = false;
						~TRollback()
						{
							if (!Complete)
								Frame.RemoveContainerItems();
						}
					} Rollback{ *this };
					OLEMENUGROUPWIDTHS Result{};
					for (int Group : { 0, 2, 4 })
					{
						UINT Position = 0;
						for (std::size_t I = 0; I < Main.Get()->GetItemCount(); ++I)
						{
							const auto& Item = Main.Get()->GetItem(I);
							if (!Item.Visible)
								continue;
							const auto Slot = Position++;
							if (Item.GroupIndex != Group)
								continue;
							MENUITEMINFOW Info{ sizeof(Info) };
							Info.fMask = MIIM_FTYPE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING | MIIM_STATE | MIIM_BITMAP | MIIM_CHECKMARKS;
							if (!GetMenuItemInfoW(Source, Slot, TRUE, &Info))
								return HRESULT_FROM_WIN32(GetLastError());
							std::wstring Text(Info.cch + 1, L'\0');
							Info.dwTypeData = Text.data();
							Info.cch = static_cast<UINT>(Text.size());
							if (!GetMenuItemInfoW(Source, Slot, TRUE, &Info))
								return HRESULT_FROM_WIN32(GetLastError());
							Info.fMask |= MIIM_DATA;
							Info.dwItemData = reinterpret_cast<ULONG_PTR>(this);
							if (!InsertMenuItemW(Menu, static_cast<UINT>(-1), TRUE, &Info))
								return HRESULT_FROM_WIN32(GetLastError());
							SourceSlots.push_back(Slot);
							++Result.width[Group];
						}
					}
					*Widths = Result;
					Rollback.Complete = true;
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE SetMenu(HMENU Menu, HOLEMENU Descriptor, HWND ObjectWindow) override
		{
			if (!Window())
				return OLE_E_NOT_INPLACEACTIVE;
			return OleCallback(
				[&]
				{
					if (!Menu)
					{
						Restore();
						return S_OK;
					}
					if (Menu != Shared || !Form.Get()->GetMainMenu() || RetainMainMenuProjection(*Form.Get()) != Borrowed)
						return INPLACE_E_NOTOOLSPACE;
					if (!Descriptor || !ObjectWindow)
						return E_INVALIDARG;
					const auto W = Window();
					OleCheck(OleSetMenuDescriptor(Descriptor, W, ObjectWindow, Active ? this : nullptr, Active.Get()), "Install OLE menu descriptor");
					Installed = true;
					if (!::SetMenu(W, Menu))
					{
						const auto Error = HRESULT_FROM_WIN32(GetLastError());
						Restore();
						return Error;
					}
					DrawMenuBar(W);
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE RemoveMenus(HMENU Menu) override
		{
			if (!Shared)
				return S_OK;
			if (Menu != Shared)
				return E_INVALIDARG;
			return OleCallback(
				[&]
				{
					Restore();
					RemoveContainerItems();
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE SetStatusText(LPCOLESTR) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE EnableModeless(BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE TranslateAccelerator(LPMSG, WORD) override
		{
			return S_FALSE;
		}
	};

	template<class Control, class... Interfaces>
	struct TInPlaceSite
		: RuntimeClass<RuntimeClassFlags<ClassicCom>, IOleClientSite, ChainInterfaces<IOleInPlaceSite, IOleWindow>, IAdviseSink, Interfaces...>
	{
		virtual IOleObject* Object() const = 0;

		virtual RECT Bounds() const
		{
			RECT R{};
			GetClientRect(Owner->GetHandle(), &R);
			return R;
		}

		virtual bool OwnsFormFrame() const
		{
			return false;
		}

		virtual void ActivationChanged(bool)
		{
		}

		virtual void ObjectMoved(const RECT&)
		{
		}

		Control* Owner = nullptr;
		ComPtr<TOleFrame> Frame = Make<TOleFrame>();
		TOleState State = TOleState::Loaded;
		bool Changed = false;
		bool StorageDirty = false;

		void MarkChanged()
		{
			Changed = true;
			StorageDirty = true;
		}

		HRESULT STDMETHODCALLTYPE SaveObject() override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetMoniker(DWORD, DWORD, IMoniker** Out) override
		{
			if (Out)
				*Out = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetContainer(IOleContainer** Out) override
		{
			if (Out)
				*Out = nullptr;
			return E_NOINTERFACE;
		}

		HRESULT STDMETHODCALLTYPE ShowObject() override
		{
			return OleCallback(
				[&]
				{
					if (Owner)
						Owner->Invalidate();
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE OnShowWindow(BOOL Show) override
		{
			State = Show ? TOleState::Open : TOleState::Loaded;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE RequestNewObjectLayout() override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetWindow(HWND* Out) override
		{
			if (!Out)
				return E_POINTER;
			*Out = Owner ? Owner->GetHandle() : nullptr;
			return *Out ? S_OK : OLE_E_NOT_INPLACEACTIVE;
		}

		HRESULT STDMETHODCALLTYPE ContextSensitiveHelp(BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE CanInPlaceActivate() override
		{
			return Owner && Owner->GetMode() == TCreationMode::Runtime ? S_OK : S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE OnInPlaceActivate() override;

		HRESULT STDMETHODCALLTYPE OnUIActivate() override
		{
			State = TOleState::UIActive;
			return OleCallback(
				[&]
				{
					if (Owner)
						ActivationChanged(true);
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE GetWindowContext(
			IOleInPlaceFrame** F, IOleInPlaceUIWindow** Doc, RECT* Pos, RECT* Clip, OLEINPLACEFRAMEINFO* Info) override;

		HRESULT STDMETHODCALLTYPE Scroll(SIZE) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE OnUIDeactivate(BOOL) override
		{
			const bool WasActive = State == TOleState::UIActive;
			State = TOleState::InPlaceActive;
			Frame->Active.Reset();
			return OleCallback(
				[&]
				{
					Frame->Restore();
					if (Owner && WasActive)
						ActivationChanged(false);
					return S_OK;
				});
		}

		HRESULT STDMETHODCALLTYPE OnInPlaceDeactivate() override;

		HRESULT STDMETHODCALLTYPE DiscardUndoState() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE DeactivateAndUndo() override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE OnPosRectChange(LPCRECT R) override;

		void STDMETHODCALLTYPE OnDataChange(FORMATETC*, STGMEDIUM*) override
		{
			MarkChanged();
		}

		void STDMETHODCALLTYPE OnViewChange(DWORD, LONG) override
		{
			MarkChanged();
			ShowObject();
		}

		void STDMETHODCALLTYPE OnRename(IMoniker*) override
		{
			MarkChanged();
		}

		void STDMETHODCALLTYPE OnSave() override
		{
		}

		void STDMETHODCALLTYPE OnClose() override
		{
			State = TOleState::Loaded;
		}
	};

	template<class Control, class... Interfaces>
	HRESULT TInPlaceSite<Control, Interfaces...>::OnInPlaceActivate()
	{
		if (CanInPlaceActivate() != S_OK)
			return E_FAIL;
		return OleCallback(
			[&]
			{
				auto* Parent = Owner->GetParent();
				while (Parent && !Parent->GetClassIdentity().IsA(TForm::StaticIdentity()))
					Parent = Parent->GetParent();
				if (!Parent || !Parent->GetHandle())
					return OLE_E_NOT_INPLACEACTIVE;
				const auto W = OwnsFormFrame() ? Parent->GetHandle() : Owner->GetHandle();
				auto* Prior = static_cast<TOleFrame*>(TEmbeddedFrame::Get(W));
				if (Prior && Prior != Frame.Get())
				{
					auto Previous = Prior->InPlaceObject;
					if (!Previous)
						return E_FAIL;
					OleCheck(Previous->InPlaceDeactivate(), "Deactivate previous object");
				}
				Frame->Form = TComponentRef<TForm>(*static_cast<TForm*>(Parent));
				if (!SetPropW(W, TEmbeddedFrame::Property, static_cast<TEmbeddedFrame*>(Frame.Get())))
					return HRESULT_FROM_WIN32(GetLastError());
				if (!OwnsFormFrame())
					Frame->ControlWindow = W;
				State = TOleState::InPlaceActive;
				OleCheck(Object()->QueryInterface(IID_PPV_ARGS(Frame->InPlaceObject.ReleaseAndGetAddressOf())), "Query in-place object");
				return S_OK;
			});
	}

	template<class Control, class... Interfaces>
	HRESULT TInPlaceSite<Control, Interfaces...>::GetWindowContext(
		IOleInPlaceFrame** F, IOleInPlaceUIWindow** Doc, RECT* Pos, RECT* Clip, OLEINPLACEFRAMEINFO* Info)
	{
		if (!F || !Doc || !Pos || !Clip || !Info)
			return E_POINTER;
		*F = nullptr;
		*Doc = nullptr;
		if (!Owner || !Frame->Window())
			return OLE_E_NOT_INPLACEACTIVE;
		*Pos = Bounds();
		GetClientRect(Owner->GetHandle(), Clip);
		*Info = { sizeof(*Info), FALSE, Frame->Window(), nullptr, 0 };
		return Frame.CopyTo(F);
	}

	template<class Control, class... Interfaces>
	HRESULT TInPlaceSite<Control, Interfaces...>::OnInPlaceDeactivate()
	{
		return OleCallback(
			[&]
			{
				const bool WasActive = State == TOleState::UIActive;
				State = TOleState::Running;
				Frame->Detach();
				if (Owner && WasActive)
					ActivationChanged(false);
				return S_OK;
			});
	}

	template<class Control, class... Interfaces>
	HRESULT TInPlaceSite<Control, Interfaces...>::OnPosRectChange(LPCRECT R)
	{
		if (!R)
			return E_POINTER;
		if (!Owner)
			return OLE_E_NOT_INPLACEACTIVE;
		return OleCallback(
			[&]
			{
				ComPtr<IOleInPlaceObject> InPlace;
				OleCheck(Object()->QueryInterface(IID_PPV_ARGS(&InPlace)), "Query in-place object");
				RECT Clip{};
				GetClientRect(Owner->GetHandle(), &Clip);
				OleCheck(InPlace->SetObjectRects(R, &Clip), "Move in-place object");
				ObjectMoved(*R);
				return S_OK;
			});
	}
} // namespace Dcl::Detail
