#pragma once
#include "typed_event_component.hpp"

namespace DclTestEvents
{
	inline constexpr std::string_view RootId = "00000000000000000000000000000001", EventId = "00000000000000000000000000000002";

	inline Dcl::TFormDocument Document()
	{
		Dcl::TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = RootId;
		auto& Root = Data.Nodes.emplace_back();
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "TypedEvents";
		Root.HasParent = true;
		Root.Components.emplace_back(EventId);
		Data.ZOrder.emplace_back(std::string(RootId));
		auto& N = Data.Nodes.emplace_back();
		N.Id = EventId;
		N.Class = "TTypedEventFixture";
		N.Name = "Events";
		for (const auto& Event : TEventComponent::StaticClass().GetDeclaredEvents())
			N.Events.emplace_back(Event.GetName(), Event.GetName());
		return Dcl::NormalizeForm(D, Components()->GetCatalog());
	}

	class TFormReceiver : public Dcl::TForm
	{
	public:
		explicit TFormReceiver(Dcl::TConstructionKey K)
			: TForm(K)
		{
		}

		unsigned Calls = 0;
		Dcl::TComponentRef<TEventComponent> Field;

		void Notify(Dcl::TComponent&)
		{
			++Calls;
		}

		void Changing(Dcl::TComponent&, TChangingArgs& A)
		{
			++Calls;
			A.Allow = false;
		}

		void Click(Dcl::TComponent&, TDirection)
		{
			++Calls;
		}

		void Key(Dcl::TComponent&, TKeyArgs& A)
		{
			++Calls;
			A.Key = 0;
		}

		void Press(Dcl::TComponent&, TKeyPressArgs& A)
		{
			++Calls;
			A.Character = 0;
		}

		void Mouse(Dcl::TComponent&, const TMouseArgs&)
		{
			++Calls;
		}

		void Close(Dcl::TComponent&, TCloseQueryArgs& A)
		{
			++Calls;
			A.CanClose = false;
		}

		void Pair(Dcl::TComponent&, TDirection, TCloseQueryArgs& A)
		{
			++Calls;
			A.CanClose = false;
		}
	};

	inline void Register(TFormReceiver&, Dcl::THandlerTable<TFormReceiver>& T)
	{
		T.Register<&TFormReceiver::Notify>("OnNotify");
		T.Register<&TFormReceiver::Changing>("OnChanging");
		T.Register<&TFormReceiver::Click>("OnClick");
		T.Register<&TFormReceiver::Key>("OnKey");
		T.Register<&TFormReceiver::Press>("OnPress");
		T.Register<&TFormReceiver::Mouse>("OnMouse");
		T.Register<&TFormReceiver::Close>("OnClose");
		T.Register<&TFormReceiver::Pair>("OnPair");
	}

	inline void RegisterMismatched(TFormReceiver& R, Dcl::THandlerTable<TFormReceiver>& T)
	{
		Register(R, T);
		T.Register<&TFormReceiver::Notify>("WrongSignature");
	}

	inline void BindFields(TFormReceiver& R, const Dcl::TFormLookup& L)
	{
		R.Field = L.GetReference<TEventComponent>(EventId);
	}

	inline void Fire(TEventComponent& C)
	{
		TChangingArgs Change;
		TKeyArgs Key{ 10, 1 };
		TKeyPressArgs Press{ u'A' };
		TCloseQueryArgs Close;
		C.Notify.Invoke();
		C.Changing.Invoke(Change);
		C.Click.Invoke(TDirection::Up);
		C.Key.Invoke(Key);
		C.Press.Invoke(Press);
		C.Mouse.Invoke(TMouseArgs{ 1, 2, 3, 4 });
		C.Close.Invoke(Close);
		C.Pair.Invoke(TDirection::Down, Close);
	}
}
