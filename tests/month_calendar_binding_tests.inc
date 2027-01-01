class TCalendarBindingReceiver : public Dcl::TForm
{
public:
	void Mask(Dcl::TComponent&, unsigned, unsigned, std::uint32_t&)
	{
	}

	void ByValue(Dcl::TComponent&, unsigned, unsigned, std::uint32_t)
	{
	}
};

static_assert(Dcl::TEventMember<TCalendarBindingReceiver, &TCalendarBindingReceiver::Mask, unsigned, unsigned, std::uint32_t&>);
static_assert(!Dcl::TEventMember<TCalendarBindingReceiver, &TCalendarBindingReceiver::ByValue, unsigned, unsigned, std::uint32_t&>);

void CalendarBindingPlanning()
{
	const auto Set = Dcl::GetBuiltinFormComponents();
	auto Doc = DclRangeTests::Document();
	auto& Data = Doc.GetData();
	Dcl::TFormNode Node;
	Node.Id = "000000000000000000000000000000fe";
	Node.Class = "TMonthCalendar";
	Node.Name = "Calendar";
	Node.HasParent = true;
	Node.Parent = Dcl::TDocumentReference(Data.Root);
	Node.Events = { { "OnGetMonthBoldInfo", "CalendarMask" } };
	Data.Nodes.front().Components.push_back(Node.Id);
	Data.ZOrder.front().Children.push_back(Node.Id);
	Data.Nodes.push_back(Node);

	const auto Header = Render(Doc, "CalendarBindings", *Set), Methods = Render(Doc, "CalendarBindings", *Set, OutputKind::HandlerDeclarations);
	CHECK(Header.find("#include <dcl/windows_month_calendar.hpp>") != Header.npos);
	CHECK(Header.find("Dcl::TEventMember<T, &T::Handle_CalendarMask, unsigned int, unsigned int, unsigned int&>") != Header.npos);
	CHECK(Methods.find("void Handle_CalendarMask(Dcl::TComponent&, unsigned int, unsigned int, unsigned int&);") != Methods.npos);
	Data.Nodes.back().Events[0].Symbol = "TrackChanged";
	CHECK(Throws<Error>(
		[&]
		{
			Render(Doc, "CalendarBindings", *Set);
		}));
}
