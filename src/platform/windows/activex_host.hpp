#pragma once
#include "inplace_site.hpp"
#include <mshtmhst.h>
#include <mshtmdid.h>
#include <olectl.h>

namespace Dcl::Detail
{
	struct TActiveXSite final : TInPlaceSite<TCustomControl, IDispatch, IDocHostUIHandler, IOleControlSite>
	{
		IOleObject* Hosted = nullptr;

		IOleObject* Object() const override
		{
			return Hosted;
		}

		HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* Count) override
		{
			if (!Count)
				return E_POINTER;
			*Count = 0;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override
		{
			return DISP_E_UNKNOWNNAME;
		}

		HRESULT STDMETHODCALLTYPE Invoke(DISPID Id, REFIID, LCID, WORD Flags, DISPPARAMS*, VARIANT* Out, EXCEPINFO*, UINT*) override
		{
			if (!(Flags & DISPATCH_PROPERTYGET) || !Out)
				return DISP_E_MEMBERNOTFOUND;
			VariantInit(Out);
			switch (Id)
			{
				case DISPID_AMBIENT_USERMODE:
				case DISPID_AMBIENT_SUPPORTSMNEMONICS:
					Out->vt = VT_BOOL;
					Out->boolVal = VARIANT_TRUE;
					return S_OK;
				case DISPID_AMBIENT_UIDEAD:
				case DISPID_AMBIENT_SHOWGRABHANDLES:
				case DISPID_AMBIENT_SHOWHATCHING:
					Out->vt = VT_BOOL;
					Out->boolVal = VARIANT_FALSE;
					return S_OK;
				case DISPID_AMBIENT_LOCALEID:
					Out->vt = VT_I4;
					Out->lVal = GetThreadLocale();
					return S_OK;
				default:
					return DISP_E_MEMBERNOTFOUND;
			}
		}

		HRESULT STDMETHODCALLTYPE GetHostInfo(DOCHOSTUIINFO* Info) override
		{
			if (!Info || Info->cbSize < sizeof(DOCHOSTUIINFO))
				return E_INVALIDARG;
			Info->dwFlags = DOCHOSTUIFLAG_NO3DOUTERBORDER | DOCHOSTUIFLAG_DISABLE_SCRIPT_INACTIVE | DOCHOSTUIFLAG_THEME;
			Info->dwDoubleClick = DOCHOSTUIDBLCLK_DEFAULT;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE ShowContextMenu(DWORD, POINT*, IUnknown*, IDispatch*) override
		{
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE ShowUI(DWORD, IOleInPlaceActiveObject*, IOleCommandTarget*, IOleInPlaceFrame*, IOleInPlaceUIWindow*) override
		{
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE HideUI() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE UpdateUI() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE EnableModeless(BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE OnDocWindowActivate(BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE OnFrameWindowActivate(BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE ResizeBorder(LPCRECT, IOleInPlaceUIWindow*, BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE TranslateAccelerator(LPMSG, const GUID*, DWORD) override
		{
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE GetOptionKeyPath(LPOLESTR* Out, DWORD) override
		{
			*Out = nullptr;
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE GetDropTarget(IDropTarget*, IDropTarget** Out) override
		{
			*Out = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetExternal(IDispatch** Out) override
		{
			*Out = nullptr;
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE TranslateUrl(DWORD, OLECHAR*, OLECHAR** Out) override
		{
			*Out = nullptr;
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE FilterDataObject(IDataObject*, IDataObject** Out) override
		{
			*Out = nullptr;
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE OnControlInfoChanged() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE LockInPlaceActive(BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetExtendedControl(IDispatch** Out) override
		{
			*Out = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE TransformCoords(POINTL*, POINTF*, DWORD) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE TranslateAccelerator(MSG*, DWORD) override
		{
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE OnFocus(BOOL) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE ShowPropertyFrame() override
		{
			return E_NOTIMPL;
		}
	};

	struct TActiveXHost
	{
		ComPtr<TActiveXSite> Site = Make<TActiveXSite>();
		ComPtr<IOleObject> Object;
		ComPtr<IConnectionPoint> Connection;
		DWORD Cookie = 0;

		void Create(TCustomControl& Control, REFCLSID Class)
		{
			OleCheck(CoCreateInstance(Class, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Object)), "Create ActiveX control");
			Site->Owner = &Control;
			Site->Hosted = Object.Get();
			OleCheck(Object->SetClientSite(Site.Get()), "Assign ActiveX site");
			OleCheck(OleSetContainedObject(Object.Get(), TRUE), "Set contained ActiveX control");
			ComPtr<IPersistStreamInit> Persist;
			if (SUCCEEDED(Object.As(&Persist)))
				OleCheck(Persist->InitNew(), "Initialize ActiveX control");
		}

		void Advise(REFIID Events, IUnknown* Sink)
		{
			ComPtr<IConnectionPointContainer> Container;
			OleCheck(Object.As(&Container), "Query ActiveX connection points");
			OleCheck(Container->FindConnectionPoint(Events, &Connection), "Find ActiveX events");
			OleCheck(Connection->Advise(Sink, &Cookie), "Connect ActiveX events");
		}

		void Activate(LONG Verb)
		{
			const auto R = Site->Bounds();
			OleCheck(Object->DoVerb(Verb, nullptr, Site.Get(), 0, Site->Owner->GetHandle(), &R), "Activate ActiveX control");
		}

		void Resize()
		{
			if (Site->Frame->InPlaceObject)
			{
				const auto R = Site->Bounds();
				OleCheck(Site->Frame->InPlaceObject->SetObjectRects(&R, &R), "Resize ActiveX control");
			}
		}

		~TActiveXHost()
		{
			if (Cookie)
				Connection->Unadvise(Cookie);
			if (Object)
			{
				Object->Close(OLECLOSE_NOSAVE);
				Object->SetClientSite(nullptr);
			}
			Site->Frame->Detach();
			Site->Hosted = nullptr;
			Site->Owner = nullptr;
		}
	};
} // namespace Dcl::Detail
