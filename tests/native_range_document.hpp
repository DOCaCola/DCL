#pragma once
#include <dcl/forms.hpp>
#include <dcl/windows_ranges.hpp>
#include <dcl/windows_scrolling.hpp>

namespace DclRangeTests
{
	inline constexpr char RootId[] = "00000000000000000000000000000001";
	inline constexpr char TrackId[] = "00000000000000000000000000000002";
	inline constexpr char ProgressId[] = "00000000000000000000000000000003";
	inline constexpr char BuddyId[] = "00000000000000000000000000000004";
	inline constexpr char SpinId[] = "00000000000000000000000000000006";
	inline constexpr char BarId[] = "00000000000000000000000000000005";

	inline Dcl::TFormDocument Document()
	{
		using namespace Dcl;
		TFormDocument D;
		auto& Data = D.GetData();
		Data.Root = RootId;
		TFormNode Root;
		Root.Id = RootId;
		Root.Class = "TForm";
		Root.Name = "NativeRanges";
		Root.HasParent = true;
		Root.Components = { TrackId, ProgressId, BuddyId, BarId, SpinId };
		Data.Nodes.push_back(Root);
		TFormNode Track;
		Track.Id = TrackId;
		Track.Class = "TTrackBar";
		Track.Name = "Track";
		Track.HasParent = true;
		Track.Parent = TDocumentReference(RootId);
		Track.Properties = { { "Position", std::int64_t{ 2 } }, { "Frequency", std::int64_t{ 2 } }, { "PositionToolTip", std::int64_t{ 2 } } };
		Track.Events = { { "OnChange", "TrackChanged" } };
		Data.Nodes.push_back(Track);
		TFormNode Progress;
		Progress.Id = ProgressId;
		Progress.Class = "TProgressBar";
		Progress.Name = "Progress";
		Progress.HasParent = true;
		Progress.Parent = TDocumentReference(RootId);
		Progress.Properties = { { "Position", std::int64_t{ 10 } }, { "Step", std::int64_t{ 3 } } };
		Data.Nodes.push_back(Progress);
		TFormNode Buddy;
		Buddy.Id = BuddyId;
		Buddy.Class = "TTextEdit";
		Buddy.Name = "Buddy";
		Buddy.HasParent = true;
		Buddy.Parent = TDocumentReference(RootId);
		Buddy.Properties = { { "Caption", std::string("retained draft") }, { "PasswordChar", std::string("*") } };
		Buddy.Events = { { "OnEditChange", "BuddyChanged" }, { "OnAccept", "BuddyAccepted" }, { "OnCancel", "BuddyCanceled" } };
		Data.Nodes.push_back(Buddy);
		TFormNode Bar;
		Bar.Id = BarId;
		Bar.Class = "TScrollBar";
		Bar.Name = "Bar";
		Bar.HasParent = true;
		Bar.Parent = TDocumentReference(RootId);
		Bar.Properties = { { "Kind", std::int64_t{ 1 } }, { "Max", std::int64_t{ 200 } }, { "PageSize", std::int64_t{ 10 } },
			{ "Position", std::int64_t{ 50 } }, { "SmallChange", std::int64_t{ 5 } }, { "LargeChange", std::int64_t{ 20 } } };
		Bar.Events = { { "OnChange", "BarChanged" }, { "OnScroll", "BarScroll" } };
		Data.Nodes.push_back(Bar);
		TFormNode Spin;
		Spin.Id = SpinId;
		Spin.Class = "TUpDown";
		Spin.Name = "Spin";
		Spin.HasParent = true;
		Spin.Parent = TDocumentReference(RootId);
		Spin.Properties = { { "Min", std::int64_t{ -10 } }, { "Max", std::int64_t{ 10 } }, { "Position", std::int64_t{ 0 } },
			{ "Associate", TDocumentReference(BuddyId) }, { "Increment", std::int64_t{ 2 } }, { "Thousands", false } };
		Spin.Events = { { "OnChanging", "SpinChanging" }, { "OnClick", "SpinClick" } };
		Data.Nodes.push_back(Spin);
		Data.ZOrder.emplace_back(RootId);
		Data.ZOrder.back().Children = { TrackId, ProgressId, BuddyId, BarId, SpinId };
		return NormalizeForm(D, GetBuiltinFormComponents()->GetCatalog());
	}
}

namespace DclRangeTests
{
	class TReceiver : public Dcl::TForm
	{
	public:
		explicit TReceiver(Dcl::TConstructionKey K)
			: TForm(K)
		{
		}

		unsigned Calls = 0;

		void Notify(Dcl::TComponent&)
		{
			++Calls;
		}

		void Changing(Dcl::TComponent&, Dcl::TUpDownChangingArgs& A)
		{
			++Calls;
			A.Allow = false;
		}

		void Click(Dcl::TComponent&, Dcl::TUpDownDirection)
		{
			++Calls;
		}

		void Scroll(Dcl::TComponent&, Dcl::TScrollBarScrollArgs& A)
		{
			++Calls;
			A.Position = A.Previous;
		}
	};

	inline void Register(TReceiver&, Dcl::THandlerTable<TReceiver>& T)
	{
		for (const auto* Symbol : { "TrackChanged", "BuddyChanged", "BuddyAccepted", "BuddyCanceled", "BarChanged" })
			T.Register<&TReceiver::Notify>(Symbol);
		T.Register<&TReceiver::Changing>("SpinChanging");
		T.Register<&TReceiver::Click>("SpinClick");
		T.Register<&TReceiver::Scroll>("BarScroll");
		T.Register<&TReceiver::Notify>("WrongSignature");
	}
}
