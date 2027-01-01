void NativeRangePlanning()
{
	const auto D = DclRangeTests::Document();
	const auto Components = Dcl::GetBuiltinFormComponents();
	const auto Header = Render(D, "NativeRanges", *Components), Methods = Render(D, "NativeRanges", *Components, OutputKind::HandlerDeclarations);
	CHECK(Header == Render(D, "NativeRanges", *Components) && Methods == Render(D, "NativeRanges", *Components, OutputKind::HandlerDeclarations));
	CHECK(Header.find("#include <dcl/windows_ranges.hpp>") != Header.npos);
	CHECK(Header.find("#include <dcl/windows_scrolling.hpp>") != Header.npos);
	CHECK(Header.find("DCL_PACKAGE_ABI_REVISION == 188u") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_SpinChanging, Dcl::TUpDownChangingArgs&>") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_SpinClick, Dcl::TUpDownDirection>") != Header.npos);
	CHECK(Methods.find("void Handle_SpinChanging(Dcl::TComponent&, Dcl::TUpDownChangingArgs&);") != Methods.npos);
	CHECK(Methods.find("void Handle_SpinClick(Dcl::TComponent&, Dcl::TUpDownDirection);") != Methods.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_BarScroll, Dcl::TScrollBarScrollArgs&>") != Header.npos);
	CHECK(Methods.find("void Handle_BarScroll(Dcl::TComponent&, Dcl::TScrollBarScrollArgs&);") != Methods.npos);
	auto Slider = D;
	auto& Track = Slider.GetData().Nodes[1];
	Track.Properties = { { "ThumbLength", std::int64_t{ 28 } }, { "SliderVisible", false } };
	Track.Events.push_back({ "OnTracking", "TrackInput" });
	const auto SliderHeader = Render(Slider, "NativeRanges", *Components);
	CHECK(SliderHeader.find("SetThumbLength") != SliderHeader.npos && SliderHeader.find("SetSliderVisible") != SliderHeader.npos);
	CHECK(SliderHeader.find("Handle_TrackInput") != SliderHeader.npos);
	auto Bad = D;
	Bad.GetData().Nodes.back().Events[0].Symbol = "TrackChanged";
	CHECK(Throws<Error>(
		[&]
		{
			Render(Bad, "NativeRanges", *Components);
		}));
}
