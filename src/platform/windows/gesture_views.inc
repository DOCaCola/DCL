namespace Detail
{
	struct TGestureControlAccess
	{
		template<class T>
		static void Subscribe(std::vector<TComponentRef<T>>& Items, T& Target)
		{
			std::erase_if(Items,
				[](const auto& R)
				{
					return !R;
				});
			if (std::ranges::none_of(Items,
					[&](const auto& R)
					{
						return R.Get() == &Target;
					}))
				Items.emplace_back(Target);
		}

		static void ManagerChanged(TGestureManager& Manager, bool Retiring = false)
		{
			const auto Clients = Manager.Lists_;
			for (const auto& Ref : Clients)
			{
				auto* List = Ref.Get();
				if (List && List->Manager_.GetIdentity() == Manager.GetIdentity())
				{
					if (Retiring)
						List->Manager_ = {};
					List->Refresh();
				}
			}
		}

		static void Observe(TGestureListView& L, TComponentRef<TGestureManager> M)
		{
			if (M)
				Subscribe(M.Get()->Lists_, L);
		}

		static void Observe(TGesturePreview& P, TComponentRef<TGestureListView> L)
		{
			if (L)
				Subscribe(L.Get()->Previews_, P);
		}
	};
} // namespace Detail

void TGestureListView::SelectionChanged()
{
	const auto Clients = Previews_;
	for (const auto& Ref : Clients)
		if (auto* P = Ref.Get(); P && P->GetGestureProvider().Get() == this)
			P->Refresh();
}

void TGesturePreview::NativeHandleCreated()
{
	TCustomControl::NativeHandleCreated();
	Refresh();
}

void Detail::GestureManagerChanged(TComponent& C)
{
	TGestureControlAccess::ManagerChanged(static_cast<TGestureManager&>(C));
}

void TGestureManager::PrepareDisposal() noexcept
{
	try
	{
		Detail::TGestureControlAccess::ManagerChanged(*this, true);
	}
	catch (...)
	{
		if (auto Session = ExistingSession(GetContext()))
			Session->ReportDeferred(std::current_exception(), TDeferredFailureSource::ControlViews);
	}
	TComponent::PrepareDisposal();
}

namespace
{
	const TGestureDefinition* FindGesture(const TGestureDefinitions& D, int Id)
	{
		const auto Values = D.GetValues();
		const auto I = std::ranges::find(Values, Id, &TGestureDefinition::GestureID);
		return I == Values.end() ? nullptr : &*I;
	}

	void DrawGestureLine(HDC Dc, std::span<const TGesturePoint> Points, const RECT& Box, COLORREF Color, bool Fit, std::size_t Position)
	{
		if (Points.empty())
			return;
		int Left = Points.front().X, Right = Left, Top = Points.front().Y, Bottom = Top;
		for (auto P : Points)
		{
			Left = std::min(Left, P.X);
			Right = std::max(Right, P.X);
			Top = std::min(Top, P.Y);
			Bottom = std::max(Bottom, P.Y);
		}
		const auto Width = std::max(0L, Box.right - Box.left - 4), Height = std::max(0L, Box.bottom - Box.top - 4);
		const double Zoom = std::min(Width / std::max(1., double(Right) - Left), Height / std::max(1., double(Bottom) - Top));
		auto Pixel = [&](auto P) -> POINT
		{
			if (!Fit)
				return { P.X, P.Y };
			return { static_cast<LONG>(Box.left + (Box.right - Box.left) / 2. + (P.X - (double(Left) + Right) / 2) * Zoom),
				static_cast<LONG>(Box.top + (Box.bottom - Box.top) / 2. + (P.Y - (double(Top) + Bottom) / 2) * Zoom) };
		};
		const auto Pen = CreatePen(PS_SOLID, 2, Color);
		const auto Previous = SelectObject(Dc, Pen);
		const auto Start = Pixel(Points.front());
		MoveToEx(Dc, Start.x, Start.y, nullptr);
		for (auto P : Points.subspan(1))
		{
			const auto Q = Pixel(P);
			LineTo(Dc, Q.x, Q.y);
		}
		SelectObject(Dc, Previous);
		DeleteObject(Pen);
		if (Position <= 64)
		{
			double Total = 0;
			const auto Distance = [](TGesturePoint A, TGesturePoint B)
			{
				return std::hypot(double(A.X) - B.X, double(A.Y) - B.Y);
			};
			for (std::size_t I = 1; I < Points.size(); ++I)
				Total += Distance(Points[I - 1], Points[I]);
			double At = Total * Position / 64.;
			auto Q = Pixel(Points.back());
			for (std::size_t I = 1; I < Points.size(); ++I)
			{
				const auto A = Points[I - 1], B = Points[I];
				const double Length = Distance(A, B);
				if (Length > 0 && At <= Length)
				{
					Q = Pixel(TGesturePoint{ static_cast<int>(std::lround(std::lerp(double(A.X), double(B.X), At / Length))),
						static_cast<int>(std::lround(std::lerp(double(A.Y), double(B.Y), At / Length))) });
					break;
				}
				At -= Length;
			}
			RECT Mark{ Q.x - 3, Q.y - 3, Q.x + 4, Q.y + 4 };
			FillRect(Dc, &Mark, ::Dcl::SystemColorBrush(COLOR_HIGHLIGHT));
		}
	}
} // namespace

TGestureListView::TGestureListView(TConstructionKey K)
	: TListView(K)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 240, 180 });
	Refresh();
}

TComponentRef<TGestureManager> TGestureListView::GetGestureManager() const
{
	GetContext().CheckThread();
	return Manager_;
}

void TGestureListView::SetGestureManager(TComponentRef<TGestureManager> M)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, M);
	Manager_ = M;
	Refresh();
}

void TGestureListView::Refresh()
{
	Detail::TGestureControlAccess::Observe(*this, Manager_);
	std::vector<TListViewItem> Items;
	std::vector<TListViewGroup> Groups;
	auto Append = [&](const TGestureDefinitions& G, const char* Group, const wchar_t* Label)
	{
		if (Groups_ && G.GetCount())
			Groups.push_back({ Group, Label, true });
		for (const auto& Item : G.GetValues())
			Items.push_back({ std::to_string(Item.GestureID), Item.Name, Groups_ ? Group : "" });
	};
	Append(TGestureManager::StandardGestures(), "Standard", L"Standard gestures");
	if (Manager_)
		Append(Manager_.Get()->GetCustomGestures(), "Custom", L"Custom gestures");
	SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Gesture", 155 }, TListViewColumn{ L"Path", 65 } }), TListItemCollection(Items),
		TListGroupCollection(Groups));
	SelectionChanged();
}

int TGestureListView::GetSelectedGestureID() const
{
	const auto Key = GetSelectedKey();
	if (Key.empty())
		return 0;
	int Id;
	auto Result = std::from_chars(Key.data(), Key.data() + Key.size(), Id);
	return Result.ec == std::errc{} && Result.ptr == Key.data() + Key.size() ? Id : 0;
}

void TGestureListView::SelectGesture(int Id)
{
	SetSelectedKey(Id ? std::to_string(Id) : "");
	SelectionChanged();
}

TGestureRecorder::TGestureRecorder(TConstructionKey K)
	: TCustomControl(K)
	, Recorded_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 200 });
	Touch.SetInteractiveGestures(TInteractiveGestures::None);
	Touch.SetInteractiveGestureOptions(TInteractiveGestureOptions::None);
	Touch.SetTabletOptions(TTabletOptions::None);
}

TComponentRef<TGestureManager> TGestureRecorder::GetGestureManager() const
{
	GetContext().CheckThread();
	return Manager_;
}

void TGestureRecorder::SetGestureManager(TComponentRef<TGestureManager> M)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, M);
	Manager_ = M;
}

const TGestureDefinition& TGestureRecorder::GetGesture() const
{
	GetContext().CheckThread();
	return Gesture_;
}

void TGestureRecorder::ReleaseInteraction()
{
	Recording_ = false;
}

void TGestureRecorder::CancelInteraction()
{
	ReleaseInteraction();
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
}

void TGestureRecorder::Paint(HDC Dc, const RECT&)
{
	const auto Box = ModernBounds(*this);
	FillRect(Dc, &Box, ::Dcl::SystemColorBrush(COLOR_WINDOW));
	FrameRect(Dc, &Box, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
	DrawGestureLine(Dc, Points_, Box, ::Dcl::SystemColor(COLOR_HIGHLIGHT), false, SIZE_MAX);
}

bool TGestureRecorder::Input(const TCustomInput& V)
{
	if (!IsApplicationReady())
		return false;
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		Points_.clear();
		Recording_ = true;
		Detail::CaptureGesture(GetHandle());
	}
	else if (!Recording_ || (V.Kind != TCustomInputKind::PointerMove && (V.Kind != TCustomInputKind::PointerUp || V.Button != TPointerButton::Left)))
		return false;
	TGesturePoint P{ V.ClientPosition.X, V.ClientPosition.Y };
	if (Points_.empty() || Points_.back() != P)
		Points_.push_back(P);
	Invalidate();
	if (V.Kind != TCustomInputKind::PointerUp)
		return true;
	CancelInteraction();
	if (Points_.size() < 2)
		return true;
	int Id = -1;
	std::wstring GestureName;
	auto Definitions = Manager_ ? Manager_.Get()->GetCustomGestures() : TGestureDefinitions{};
	for (; Id >= -512; --Id)
		if (!FindGesture(Definitions, Id))
			break;
	if (Id < -512)
		throw std::length_error("All recorded gesture IDs are in use.");
	for (unsigned N = 1;; ++N)
	{
		GestureName = L"Gesture" + std::to_wstring(N);
		if (std::ranges::find(Definitions.GetValues(), GestureName, &TGestureDefinition::Name) == Definitions.GetValues().end())
			break;
	}
	TGestureDefinition Recorded{ Id, GestureName, 20, 20, Points_ };
	TComponentRef<TGestureRecorder> Self(*this);
	if (Manager_)
	{
		auto Items = Definitions.GetValues();
		std::vector<TGestureDefinition> New(Items.begin(), Items.end());
		New.push_back(Recorded);
		Manager_.Get()->SetCustomGestures(TGestureDefinitions(New));
	}
	if (Self)
	{
		Gesture_ = Recorded;
		Recorded_.Invoke(Recorded);
	}
	return true;
}

TGesturePreview::TGesturePreview(TConstructionKey K)
	: TCustomControl(K)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 200 });
}

TComponentRef<TGestureListView> TGesturePreview::GetGestureProvider() const
{
	GetContext().CheckThread();
	return Provider_;
}

void TGesturePreview::SetGestureProvider(TComponentRef<TGestureListView> P)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, P);
	Provider_ = P;
	Refresh();
}

const TGestureDefinition* TGesturePreview::CurrentGesture() const
{
	const int Id = Provider_ ? Provider_.Get()->GetSelectedGestureID() : Id_;
	if (!Provider_ && !UserGesture_.Points.empty() && UserGesture_.GestureID == Id)
		return &UserGesture_;
	if (Id > 0)
		return FindGesture(TGestureManager::StandardGestures(), Id);
	if (Provider_)
	{
		auto M = Provider_.Get()->GetGestureManager();
		if (M)
			return FindGesture(M.Get()->GetCustomGestures(), Id);
	}
	return nullptr;
}

void TGesturePreview::SetGesture(const TGestureDefinition& G)
{
	CheckMutable();
	Provider_ = {};
	UserGesture_ = G;
	Id_ = G.GestureID;
	Refresh();
}

void TGesturePreview::ReleaseHiddenPaintResources() noexcept
{
	StopModernTimer(*this, Timer_);
	Position_ = 0;
}

void TGesturePreview::ReleaseInteraction()
{
	ReleaseHiddenPaintResources();
}

void TGesturePreview::Refresh()
{
	Detail::TGestureControlAccess::Observe(*this, Provider_);
	ReleaseHiddenPaintResources();
	if (!HandleAllocated())
		return;
	if (CurrentGesture())
		EnsureAnimation();
	Invalidate();
}

int TGesturePreview::FrameDelay() const noexcept
{
	return Position_ == 0 || Position_ == 64 ? Long_ : Short_;
}

void TGesturePreview::EnsureAnimation()
{
	if (!Timer_ && Animate_ && GetMode() == TCreationMode::Runtime && IsWindowVisible(GetHandle()))
	{
		Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
												  [](TComponent& C, Detail::TNativeSession&)
												  {
													  static_cast<TGesturePreview&>(C).Tick();
												  } },
			FrameDelay());
	}
}

void TGesturePreview::Tick()
{
	const auto* G = CurrentGesture();
	if (!G || G->Points.empty())
	{
		ReleaseHiddenPaintResources();
		return;
	}
	const int PreviousDelay = FrameDelay();
	Position_ = (Position_ + 1) % 65;
	if (PreviousDelay != FrameDelay())
	{
		StopModernTimer(*this, Timer_);
		EnsureAnimation();
	}
	Invalidate();
}

void TGesturePreview::Paint(HDC Dc, const RECT&)
{
	auto Box = ModernBounds(*this);
	FillRect(Dc, &Box, ::Dcl::SystemColorBrush(COLOR_WINDOW));
	FrameRect(Dc, &Box, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
	if (const auto* G = CurrentGesture())
	{
		EnsureAnimation();
		RECT Label = Box;
		Label.top = std::max(Label.top, Label.bottom - MulDiv(24, GetDpiForWindow(GetHandle()), 96));
		SetBkMode(Dc, TRANSPARENT);
		DrawTextW(Dc, G->Name.c_str(), static_cast<int>(G->Name.size()), &Label, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		Box.bottom = Label.top;
		DrawGestureLine(Dc, G->Points, Box, ::Dcl::SystemColor(COLOR_WINDOWTEXT), true, Animate_ ? Position_ : SIZE_MAX);
	}
}

namespace Detail
{
	LRESULT DrawGestureList(TGestureListView& List, const NMLVCUSTOMDRAW& D)
	{
		const auto Stage = D.nmcd.dwDrawStage;
		if (Stage == CDDS_PREPAINT)
			return CDRF_NOTIFYITEMDRAW;
		if (Stage == CDDS_ITEMPREPAINT)
			return CDRF_NOTIFYPOSTPAINT;
		if (Stage != CDDS_ITEMPOSTPAINT)
			return CDRF_DODEFAULT;
		const auto Index = D.nmcd.dwItemSpec;
		const auto Items = List.GetItems();
		if (Index >= Items.GetCount())
			return CDRF_DODEFAULT;
		const auto& Key = Items.Get(Index).Key;
		int Id = 0;
		if (std::from_chars(Key.data(), Key.data() + Key.size(), Id).ec != std::errc{})
			return CDRF_DODEFAULT;
		auto Manager = List.GetGestureManager();
		const auto Definitions = Id > 0 ? TGestureManager::StandardGestures() : Manager ? Manager.Get()->GetCustomGestures() : TGestureDefinitions{};
		RECT Box{};
		if (auto* G = FindGesture(Definitions, Id); G && ListView_GetSubItemRect(List.GetHandle(), static_cast<int>(Index), 1, LVIR_BOUNDS, &Box))
			DrawGestureLine(D.nmcd.hdc, G->Points, Box,
				::Dcl::SystemColor((D.nmcd.uItemState & CDIS_SELECTED) ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT), true, SIZE_MAX);
		return CDRF_DODEFAULT;
	}
} // namespace Detail

bool TGestureListView::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY)
	{
		const auto& Header = *reinterpret_cast<const NMHDR*>(LParam);
		if (Header.code == NM_CUSTOMDRAW && Header.idFrom == GetControlId())
		{
			const auto& Draw = reinterpret_cast<const NMLVCUSTOMDRAW&>(Header);
			if (Draw.dwItemType == LVCDI_ITEM)
			{
				Result = Detail::DrawGestureList(*this, Draw);
				return true;
			}
		}
	}
	return TListView::ReflectedQuery(Message, WParam, LParam, Result);
}
