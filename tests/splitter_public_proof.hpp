#pragma once
#include "native_geometry_units.hpp"
#include "desktop_boundary.hpp"
#include "SplitterOracle.hpp"
#include <dcl/forms.hpp>
#include <dcl/windows_layout.hpp>
#include <windowsx.h>
#include <cstdio>
#include <stdexcept>
#include <typeinfo>

namespace SplitterProof
{
	inline unsigned Checks = 0;

	inline void Require(bool Value, const char* Text)
	{
		++Checks;
		if (!Value)
			throw std::logic_error(Text);
	}

	class TEmittedRoot final : public Dcl::TForm
	{
	public:
		explicit TEmittedRoot(Dcl::TConstructionKey Key)
			: TForm(Key)
		{
		}

		DclForm_SplitterOracle::Fields FormFields;
		unsigned Moved = 0;
		int Configured = 0, Assigned = 0;

		void Handle_Moved(Dcl::TComponent& Sender)
		{
			auto& S = dynamic_cast<Dcl::TSplitter&>(Sender);
			++Moved;
			Configured = std::get<Dcl::TChildGeometry>(S.GetEdgePane().Get()->GetGeometry()).Width.value();
			Assigned = S.GetEdgePane().Get()->GetNativeBounds().value().Width;
		}
	};

	class TInputExtension final : public Dcl::TSplitter
	{
	public:
		explicit TInputExtension(Dcl::TConstructionKey Key)
			: TSplitter(Key)
		{
		}

		bool Permit = false;
		unsigned Begins = 0, Applies = 0, Refusals = 0;

	protected:
		bool Input(const Dcl::TCustomInput& Value) override
		{
			if (!Permit && (Value.Kind == Dcl::TCustomInputKind::KeyDown || Value.Kind == Dcl::TCustomInputKind::PointerDown))
			{
				++Refusals;
				return true;
			}
			return TSplitter::Input(Value);
		}

		void BeginResize() override
		{
			++Begins;
		}

		void ApplyExtent(int Value) override
		{
			++Applies;
			TSplitter::ApplyExtent(Value);
		}
	};

	inline void Run()
	{
		using namespace Dcl;
		Checks = 0;
		TUiContext Ui;
		TApplication App(Ui);
		const auto Adapter = DclForm_SplitterOracle::MakeAdapter<TEmittedRoot>();
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		Options.RuntimeAdapter = &Adapter;
		auto Loaded = DclForm_SplitterOracle::Load(Ui, { .RuntimeAdapter = &Adapter });
		auto& Root = dynamic_cast<TEmittedRoot&>(Loaded.GetRoot());
		auto& S = *Dcl::GetFormComponent<Dcl::TSplitter>(*Root.FormFields.Field_Host.Get(), "Divider").Get();
		auto& E = *Dcl::GetFormComponent<Dcl::TPanel>(*Root.FormFields.Field_Host.Get(), "Edge").Get();
		Require(typeid(S) == typeid(TSplitter), "Emitted built-in child keeps its factory");
		Require(S.GetEdgePane().Get() == &E &&
				S.GetClientPane().Get() == Dcl::GetFormComponent<Dcl::TPanel>(*Root.FormFields.Field_Host.Get(), "Client").Get(),
			"Emitted typed references");
		Require(S.GetOnMoved().GetReceiver().Get() == &Root && S.GetOnMoved().GetSymbol() == "Moved", "Emitted Notify binding");
		Root.Realize();
		Require(!IsWindowVisible(Root.GetHandle()), "Hidden emitted root");
		SendMessageW(S.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		Require(Root.Moved == 1 && Root.Configured == 241 && Root.Assigned == DclTests::NativeLength(E, 241),
			"Generated handler observes committed latest extent");
		const auto Latest = CaptureForm(Loaded).GetDocument();
		Root.RecreateHandle();
		Require(std::get<Dcl::TChildGeometry>(E.GetGeometry()).Width.value() == 241 &&
				E.GetNativeBounds().value().Width == DclTests::NativeLength(E, 241) && Root.Moved == 1,
			"Recreate retains latest preference without notification");
		Require(CaptureForm(Loaded).GetDocument() == Latest, "Latest capture after recreate");
		auto& Host = Root.Create<TPanel>();
		Host.Parent = &Root;
		Host.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 420, 220 });
		auto& Edge = Host.Create<TPanel>();
		Edge.Parent = &Host;
		Edge.Align = TAlign::Left;
		{
			auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
			Geometry.Width = 150;
			Edge.SetGeometry(Geometry);
		}
		Edge.MinWidth = 60;
		auto& Extension = Host.Create<TInputExtension>();
		Extension.Parent = &Host;
		auto& Client = Host.Create<TPanel>();
		Client.Parent = &Host;
		Client.Align = TAlign::Client;
		Client.MinWidth = 70;
		Extension.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
		Extension.GetOnMoved().BindRuntime(Root,
			[&](TComponent& Sender)
			{
				Root.Handle_Moved(Sender);
			});
		Host.Realize();
		SendMessageW(Extension.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		Require(Extension.Refusals == 1 && !Extension.Begins && !Extension.Applies &&
				Edge.GetNativeBounds().value().Width == DclTests::NativeLength(Edge, 150) && Root.Moved == 1,
			"Public Input extension refuses without hooks");
		Extension.Permit = true;
		SendMessageW(Extension.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		Require(Extension.Begins == 1 && Extension.Applies == 1 && Root.Moved == 2 && Root.Configured == 151 &&
				Root.Assigned == DclTests::NativeLength(Edge, 151),
			"Public hooks hosted on emitted root");
		SendMessageW(Extension.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, DclTests::NativePointMessage(Extension, { 2, 20 }));
		Require(Extension.GetIsResizing(), "Extension begins pointer resize");
		SendMessageW(Extension.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, DclTests::NativePointMessage(Extension, { 14, 20 }));
		Require(std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value() == 151, "Feedback does not publish");
		SendMessageW(Extension.GetHandle(), WM_LBUTTONUP, 0, DclTests::NativePointMessage(Extension, { 14, 20 }));
		Require(std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value() == 163 && Root.Moved == 3 && Extension.Applies == 2,
			"Pointer release commits once");
		SendMessageW(Extension.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, DclTests::NativePointMessage(Extension, { 2, 20 }));
		SendMessageW(Extension.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, DclTests::NativePointMessage(Extension, { 22, 20 }));
		SendMessageW(Extension.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
		Require(!Extension.GetIsResizing() && std::get<Dcl::TChildGeometry>(Edge.GetGeometry()).Width.value() == 163 && Root.Moved == 3,
			"Cancel preserves configuration and notifications");
		Root.Erase(Host);
		Require(CaptureForm(Loaded).GetDocument() == Latest, "Extension is C++ hosting, not a substituted document child");
		auto Reload = LoadForm(Ui, Latest, Options);
		Require(std::get<Dcl::TChildGeometry>(Dcl::GetFormComponent<TPanel>(Reload.GetRoot(), "Host.Edge").Get()->GetGeometry()).Width.value() == 241,
			"Latest capture reloads");
		Root.ReleaseHandle();
		Require(!App.GetLastException(), "Hidden proof takes no foreground");
		std::printf(
			"7M_PUBLIC_EMITTED checks=%u typed_fields=1 generated_moved=1 latest_capture_reload=1 actual_factory=1 public_input_hooks=1 pointer_commit_cancel=1 hidden=1\n",
			Checks);
	}
}
