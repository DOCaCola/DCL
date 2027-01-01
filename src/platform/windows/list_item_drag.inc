#ifdef DCL_RUNTIME_INSTRUMENTED
TDragImageCounts& DragImageCounts()
{
	static thread_local TDragImageCounts Counts{};
	return Counts;
}
#endif

struct TListItemTracking
{
	struct TFeedback final : TDropFeedback
	{
		TComponentRef<TListView> Target;
		std::shared_ptr<const TListContent> GroupModel, Model;
		std::vector<int> Order, DisplayIndex;

		explicit TFeedback(TListView& C)
			: Target(C)
		{
		}

		void Mark(std::optional<RECT> Line, TDragImage& Image) override
		{
			if (!Target)
				return;
			auto& List = *Target.Get();
			auto& Old = List.List_->InsertLine;
			if ((!Old && !Line) || (Old && Line && EqualRect(&*Old, &*Line)))
				return;
			const HWND W = List.GetHandle();
			if (Old && W)
				InvalidateRect(W, &*Old, FALSE);
			Old = Line;
			if (Line && W)
				InvalidateRect(W, &*Line, FALSE);
			if (W)
			{
				TDragImage::TPaint Paint(Image);
				UpdateWindow(W);
			}
		}

		// Stored rows can be interleaved by group. Build the display permutation
		// once per grouped target-model, without changing its storage order.
		void PrepareOrder(const std::shared_ptr<const TListContent>& Data)
		{
			if (!Data->ProjectedGroups || GroupModel == Data)
				return;
			GroupModel = Data;
			Order.resize(Data->Items.GetCount());
			DisplayIndex.resize(Order.size());
			std::vector<size_t> Offsets(Data->ProjectedGroups + 1);
			for (int Group : Data->Index.ItemGroups)
				++Offsets[Group + 1];
			for (size_t I = 1; I < Offsets.size(); ++I)
				Offsets[I] += Offsets[I - 1];
			for (int I = 0; I < static_cast<int>(Order.size()); ++I)
			{
				const auto Slot = Offsets[Data->Index.ItemGroups[I]]++;
				Order[Slot] = I;
				DisplayIndex[I] = static_cast<int>(Slot);
			}
		}

		struct TPosition
		{
			int Index = -1, Group = -1;
			RECT Body{};
			int Height = 0;
			int Top = 0, Bottom = 0;
		};

		TPosition Position(HWND W, POINT P, const TListContent& Data)
		{
			TPosition Pos;
			GetClientRect(W, &Pos.Body);
			const auto Header = ListView_GetHeader(W);
			if (Header && IsWindowVisible(Header))
			{
				RECT R{};
				GetWindowRect(Header, &R);
				MapWindowPoints(nullptr, W, reinterpret_cast<POINT*>(&R), 2);
				Pos.Body.top = R.bottom;
			}
			Pos.Top = Pos.Body.top;
			Pos.Bottom = Pos.Body.bottom;
			const int Count = static_cast<int>(Data.Items.GetCount());
			if (!Count)
			{
				if (!Data.ProjectedGroups)
					Pos.Index = 0;
				return Pos;
			}
			LVHITTESTINFO Test{};
			Test.pt = P;
			int Row = ListView_HitTest(W, &Test);
			RECT R{};
			if (Row < 0)
			{
				if (ListView_GetItemRect(W, 0, &R, LVIR_BOUNDS))
					Pos.Height = R.bottom - R.top;
				if (!Data.ProjectedGroups && ListView_GetItemRect(W, Count - 1, &R, LVIR_BOUNDS) && P.y >= R.bottom)
					Pos.Index = Count;
				return Pos;
			}
			if (!ListView_GetItemRect(W, Row, &R, LVIR_BOUNDS))
				return Pos;
			Pos.Height = R.bottom - R.top;
			if (Data.ProjectedGroups)
			{
				Pos.Group = ListGroupIndex(Data, Row);
				RECT Bounds{};
				if (!ListView_GetGroupRect(W, Pos.Group + 1, LVGGR_GROUP, &Bounds) || !IntersectRect(&Pos.Body, &Pos.Body, &Bounds))
					return Pos;
				Row = DisplayIndex[Row];
			}
			Pos.Index = Row + (P.y >= (R.top + R.bottom) / 2);
			return Pos;
		}

		bool Boundary(HWND W, const TListContent& Data, const TPosition& Pos, int Index, RECT& Line) const
		{
			const int Count = static_cast<int>(Data.Items.GetCount());
			if (Index < 0 || Index > Count || (Data.ProjectedGroups && Pos.Group < 0))
				return false;
			const auto Row = [&](int At)
			{
				return Data.ProjectedGroups ? Order[At] : At;
			};
			const auto Inside = [&](int At)
			{
				return At >= 0 && At < Count && (!Data.ProjectedGroups || ListGroupIndex(Data, Row(At)) == Pos.Group);
			};
			int Y = Pos.Body.top;
			if (Count)
			{
				const bool Before = Inside(Index);
				if (!Before && !Inside(Index - 1))
					return false;
				RECT R{};
				if (!ListView_GetItemRect(W, Row(Before ? Index : Index - 1), &R, LVIR_BOUNDS))
					return false;
				Y = Before ? R.top : R.bottom;
			}
			const auto Thickness = MulDiv(2, GetDpiForWindow(W), 96);
			Line = Pos.Body;
			Line.top = std::max<LONG>(Pos.Body.top, Y - Thickness / 2);
			Line.bottom = std::min<LONG>(Pos.Body.bottom, Line.top + Thickness);
			return Line.top < Line.bottom && Y >= Pos.Body.top;
		}

		TPosition Proposed;

		TDropPosition Propose(POINT P) override
		{
			auto& C = *Target.Get();
			Model = C.List_->Content;
			PrepareOrder(Model);
			Proposed = Position(C.GetHandle(), P, *Model);
			Direction = P.y < Proposed.Top + Proposed.Height ? -1 : P.y >= Proposed.Bottom - Proposed.Height ? 1 : 0;
			const auto Mode = C.GetDropMode();
			const std::string_view Group = Proposed.Group < 0 ? std::string_view{} : Model->Groups.Get(Proposed.Group).Key;
			return { Mode == TDropMode::Insert && Proposed.Index < 0 ? TDropMode::None : Mode, Proposed.Index, Group };
		}

		bool Accept(const TDropPosition& Where, std::optional<RECT>& Line) const override
		{
			if (!Target || Target.Get()->List_->Content != Model)
				return false;
			if (Where.Mode == TDropMode::Whole)
				return true;
			RECT R{};
			if (Where.Mode != TDropMode::Insert || !Boundary(Target.Get()->GetHandle(), *Model, Proposed, Where.Index, R))
				return false;
			Line = R;
			return true;
		}
	};

	static std::shared_ptr<TDropFeedback> Feedback(TControl& C)
	{
		auto& List = static_cast<TListView&>(C);
		if (List.List_->OwnerData || List.GetStyle() != TListViewStyle::Report)
			return {};
		return std::make_shared<TFeedback>(List);
	}

	TComponentRef<TListView> Source;
	HWND Window;
	std::shared_ptr<TDropTracking> Drag;
	TDragObject Object;

	TListItemTracking(TListView& List, std::vector<std::string> Selection)
		: Source(List)
		, Window(List.GetHandle())
		, Drag(TDropTracking::Start(List.GetContext(), &List, std::move(Selection)))
		, Object{ List }
	{
	}

	bool Current() const
	{
		return Source && Source.Get()->List_->ItemTracking.get() == this && Source.Get()->GetHandle() == Window;
	}

	void End(bool Drop = false)
	{
		const bool Started = Current();
		if (Started)
			Source.Get()->List_->ItemTracking.reset();
		Drag->Image.End();
		if (Drag->Target)
			Object.Position = PixelsToLogical(Drag->Client, TDpi(GetDpiForWindow(TDropTracking::HostOf(*Drag->Target.Get())->GetHandle())));
		if (GetCapture() == Window)
		{
			SetCursor(LoadCursorW(nullptr, IDC_ARROW));
			ReleaseCapture();
		}
		const auto To = Drag->Target;
		if (Drop && Started)
			Object.Effect = Drag->Drop();
		else
			Drag->Cancel();
		if (Started && Source)
		{
			Object.Target = Object.Effect != TDragEffect::None ? To.Get() : nullptr;
			ApplicationCallback(
				[&]
				{
					Source.Get()->GetOnEndDrag().Invoke(Object);
				});
		}
	}

	std::optional<LRESULT> Message(const TWindowMessage& E)
	{
		try
		{
			switch (E.Id)
			{
				case WM_CAPTURECHANGED:
				case WM_DESTROY:
				case WM_CANCELMODE:
					End();
					break;
				case WM_RBUTTONDOWN:
					End();
					return 0;
				case WM_SETCURSOR:
					Drag->Cursor();
					return TRUE;
				case WM_MOUSEMOVE:
				case WM_LBUTTONUP:
				{
					POINT P{ GET_X_LPARAM(E.LParam), GET_Y_LPARAM(E.LParam) };
					ClientToScreen(Window, &P);
					Object.ScreenPosition = { P.x, P.y };
					Drag->Track(TDropTracking::At(P), P, MouseShift(E.WParam, false));
					if (Current())
					{
						if (E.Id == WM_LBUTTONUP)
							End(true);
						else
						{
							Drag->Cursor();
							Drag->Image.Move(P);
						}
					}
					return 0;
				}
			}
		}
		catch (...)
		{
			if (Current())
				End();
			throw;
		}
		return {};
	}

	static void Start(TListView& List, const NMLISTVIEW& N)
	{
		const TListStamp Stamp(List);
		auto Keys = NativeListSelectedKeys(Stamp);
		if (!Keys || Stamp.State->ItemTracking)
			return;
		if (Keys->empty())
			Keys->push_back(Stamp.Data->Items.Get(N.iItem).Key);
		auto Drag = std::make_shared<TListItemTracking>(List, std::move(*Keys));
		POINT Origin{};
		const auto Image =
			reinterpret_cast<HIMAGELIST>(CallbackSendMessage(Stamp.Window, LVM_CREATEDRAGIMAGE, N.iItem, reinterpret_cast<LPARAM>(&Origin)));
		if (Image)
		{
			Drag->Drag->Image.Begin(Image, nullptr, N.ptAction.x - Origin.x, N.ptAction.y - Origin.y);
			ImageList_Destroy(Image);
		}
		if (Stamp.NativeModelCurrent())
		{
			Drag->Object.ScreenPosition = { N.ptAction.x, N.ptAction.y };
			MapWindowPoints(Stamp.Window, nullptr, reinterpret_cast<POINT*>(&Drag->Object.ScreenPosition), 1);
			ApplicationCallback(
				[&]
				{
					List.GetOnStartDrag().Invoke(Drag->Object);
				});
			if (!Stamp.NativeModelCurrent())
				return;
			Drag->Drag->AcceptCursor = Drag->Object.DragCursor;
			Drag->Drag->RefuseCursor = Drag->Object.RejectCursor;
			Stamp.State->ItemTracking = Drag;
			Detail::CaptureGesture(Stamp.Window);
			if (GetCapture() == Stamp.Window && Drag->Current())
				return;
		}
		Drag->End();
	}
};
