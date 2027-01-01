void ControlInputPlanning()
{
	const auto D = DclInputTests::Document();
	const auto Components = Dcl::GetBuiltinFormComponents();
	const auto Header = Render(D, "ControlInput", *Components), Methods = Render(D, "ControlInput", *Components, OutputKind::HandlerDeclarations);
	CHECK(Header == Render(D, "ControlInput", *Components) && Methods == Render(D, "ControlInput", *Components, OutputKind::HandlerDeclarations));
	CHECK(Methods == Raw(std::filesystem::path(DCL_FIXTURES) / "bindings-goldens/ControlInput.handlers.inc"));
	CHECK(Header.find("EnableDocking()") == Header.npos);
	auto DragDocument = D;
	for (auto& Property : DragDocument.GetData().Nodes.front().Properties)
	{
		if (Property.Name == "DragKind")
			Property.Value = static_cast<std::int64_t>(Dcl::TDragKind::Dock);
	}
	CHECK(Render(DragDocument, "ControlInput", *Components).find("Set->EnableDocking();") != std::string::npos);
	CHECK(Header.find("#include <dcl/windows_input.hpp>") != Header.npos);
	CHECK(Header.find("DCL_PACKAGE_ABI_REVISION == 188u") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_MouseDown, const Dcl::TMouseEventArgs&>") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_MouseMove, const Dcl::TMouseMoveArgs&>") != Header.npos);
	CHECK(Methods.find("void Handle_MouseDown(Dcl::TComponent&, const Dcl::TMouseEventArgs&);") != Methods.npos);
	CHECK(Methods.find("void Handle_MouseMove(Dcl::TComponent&, const Dcl::TMouseMoveArgs&);") != Methods.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_KeyDown, Dcl::TKeyEventArgs&>") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_KeyPress, Dcl::TKeyPressArgs&>") != Header.npos);
	CHECK(Methods.find("void Handle_KeyDown(Dcl::TComponent&, Dcl::TKeyEventArgs&);") != Methods.npos);
	CHECK(Methods.find("void Handle_KeyPress(Dcl::TComponent&, Dcl::TKeyPressArgs&);") != Methods.npos);
	auto Common = D;
	auto& Shared = Common.GetData().Nodes[1].Events;
	Shared.push_back({ "OnMouseWheel", "Wheel" });
	Shared.push_back({ "OnContextPopup", "Popup" });
	Shared.push_back({ "OnResize", "Size" });
	Shared.push_back({ "OnDpiChanged", "NewScale" });
	Common.GetData().Nodes.front().Events.push_back({ "OnBeforeDpiChange", "OldScale" });
	const auto SharedMethods = Render(Dcl::NormalizeForm(Common, Components->GetCatalog()), "Shared", *Components, OutputKind::HandlerDeclarations);
	CHECK(SharedMethods.find("void Handle_Wheel(Dcl::TComponent&, const Dcl::TMouseWheelArgs&, bool&);") != SharedMethods.npos);
	CHECK(SharedMethods.find("void Handle_Popup(Dcl::TComponent&, const Dcl::TContextPopupArgs&, bool&);") != SharedMethods.npos);
	CHECK(SharedMethods.find("void Handle_Size(Dcl::TComponent&);") != SharedMethods.npos);
	CHECK(SharedMethods.find("void Handle_OldScale(Dcl::TComponent&, Dcl::TDpi, Dcl::TDpi);") != SharedMethods.npos);
	CHECK(SharedMethods.find("void Handle_NewScale(Dcl::TComponent&, Dcl::TDpi, Dcl::TDpi);") != SharedMethods.npos);
	auto Lifecycle = D;
	auto& Events = Lifecycle.GetData().Nodes.front().Events;
	for (const std::string Name : { "Show", "Shown", "Hide", "Activate", "Deactivate", "Close" })
		Events.push_back({ "On" + Name, "Form" + Name });
	const auto Normalized = Dcl::NormalizeForm(Lifecycle, Components->GetCatalog());
	const auto FormHeader = Render(Normalized, "Lifecycle", *Components);
	const auto FormMethods = Render(Normalized, "Lifecycle", *Components, OutputKind::HandlerDeclarations);
	for (const auto& Event : Events)
	{
		CHECK(FormHeader.find("Item.Get" + Event.Name + "()") != FormHeader.npos);
		if (Event.Symbol.starts_with("Form"))
			CHECK(FormMethods.find("void Handle_" + Event.Symbol + "(Dcl::TComponent&);") != FormMethods.npos);
	}
	auto Bad = D;
	Bad.GetData().Nodes[1].Events[0].Symbol = "MouseDown";
	CHECK(Throws<Error>(
		[&]
		{
			Render(Bad, "ControlInput", *Components);
		}));
}
