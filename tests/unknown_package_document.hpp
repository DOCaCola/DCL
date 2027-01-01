#pragma once
#include <string>
#include <string_view>

namespace UnknownPackageFixture
{
	inline constexpr char Root[] = "00000000000000000000000000000001";
	inline constexpr char Meter[] = "00000000000000000000000000000002";
	inline constexpr char Button[] = "00000000000000000000000000000003";
	inline constexpr char List[] = "00000000000000000000000000000004";
	inline constexpr char Second[] = "00000000000000000000000000000005";
	inline constexpr std::string_view MeterClass = R"("TExample\u004deter")";
	inline constexpr std::string_view MeterProperties =
		R"({ "Caption" : "\u0050ackage meter", "Level":67, "Emphasized" : true, "Geometry" : {"x":24,"y":24,"width":210,"height":72} })";
	inline constexpr std::string_view MeterEvents = R"({ "OnLevelChange" : "\u004deterChanged" })";
	inline constexpr std::string_view SecondProperties =
		R"({ "Geometry":{"x":260,"y":24,"width":210,"height":72}, "Emphasized":false, "Level" : 31, "Caption":"Second meter" })";
	inline constexpr std::string_view SecondEvents = R"({ "OnLevelChange":"SecondMeterChanged" })";

	inline std::string Text()
	{
		return std::string(R"({
 "version":10,
 "root":{"class":"TForm","name":"PackageForm","parent":null,
 "properties":{"Visible":false,"Geometry":{"x":100,"y":100,"clientWidth":560,"clientHeight":360}},"events":{},"components":[
 {"class":)") +
			std::string(MeterClass) + R"(,"name":"Meter","parent":"PackageForm",
 "properties":)" +
			std::string(MeterProperties) + R"(,"events":)" + std::string(MeterEvents) + R"(,"components":[]},
 {"class":"TButton","name":"KnownButton","parent":"PackageForm",
 "properties":{"Geometry":{"x":24,"y":120,"width":140,"height":32},"Caption":"Known before"},"events":{},"components":[]},
 {"class":"TListView","name":"KnownList","parent":"PackageForm",
 "properties":{"Geometry":{"x":24,"y":180,"width":350,"height":112},
 "Columns":[{"text":"Name","width":120}],
 "Items":[{"key":"a","text":"First","groupKey":"","imageIndex":-1,"subItems":[]}],
 "SelectedKey":"a"},"events":{},"components":[]},
 {"class":"TExampleMeter","name":"SecondMeter","parent":"PackageForm",
 "properties":)" +
			std::string(SecondProperties) + R"(,"events":)" + std::string(SecondEvents) + R"(,"components":[]}
 ]},"zOrder":{"PackageForm":[
 "Meter","KnownButton",
 "KnownList","SecondMeter"]}})";
	}
}
