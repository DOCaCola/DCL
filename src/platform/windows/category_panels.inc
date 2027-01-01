namespace Detail
{
	struct TCategoryAccess
	{
		static void ShowContents(TCategoryPanel& Panel)
		{
			if (Panel.GetMode() != TCreationMode::Runtime || !Panel.GetHandle())
				return;
			if (Panel.GetCollapsed() && IsChild(Panel.GetHandle(), GetFocus()))
				SetFocus(Panel.GetHandle());
			for (std::size_t I = 0; I < Panel.GetControlCount(); ++I)
			{
				const auto& Control = Panel.GetControl(I);
				if (!TControlAccess::IsWindowed(Control))
					continue;
				const auto* Child = static_cast<const TWinControl*>(&Control);
				if (Child->GetHandle())
					ShowWindow(Child->GetHandle(), !Panel.GetCollapsed() && Child->GetVisible() ? SW_SHOWNA : SW_HIDE);
			}
		}

		static void Refresh(TCategoryPanel& Panel, bool Resize)
		{
			const auto Window = Panel.GetHandle();
			if (!Window)
				return;
			if (Resize && !SetWindowPos(Window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
				NativeError("Category header bounds");
			RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
		}

		static void Refresh(TCategoryPanelGroup& Group, bool Resize)
		{
			for (std::size_t I = 0; I < Group.GetControlCount(); ++I)
				Refresh(static_cast<TCategoryPanel&>(Group.GetControl(I)), Resize);
		}

		template<class C, auto Member>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<C>().*Member)>;
			TPropertyReceiver<C> Target;
			V Before, After;
			TLayoutAccess::TPreparedChange Layout;

			TWrite(C& Owner, V Value)
				: Target(Owner)
				, Before(Owner.*Member)
				, After(Value)
				, Layout(TLayoutAccess::PrepareChange(Owner))
			{
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->*Member == Before && Layout.IsCurrent();
			}

			void Publish() noexcept override
			{
				Layout.Install();
				Target.Model()->*Member = After;
			}

			void Complete() override
			{
				if (!Target)
					return;
				if constexpr (std::same_as<C, TCategoryPanel> && std::same_as<V, bool>)
					ShowContents(*Target.Get());
				if (!Target)
					return;
				Refresh(*Target.Get(), std::same_as<C, TCategoryPanelGroup>);
				if (Target)
					TLayoutAccess::ChangePublished(*Target.Get());
				if constexpr (std::same_as<C, TCategoryPanel> && std::same_as<V, bool>)
				{
					if (auto* Panel = Target.Get(); Panel && Before != After && Panel->Collapsed_ == After &&
						Panel->GetMode() == TCreationMode::Runtime && Panel->IsApplicationReady())
						ApplicationCallback(
							[&]
							{
								(After ? Panel->Collapse_ : Panel->Expand_).Invoke();
							});
				}
			}

			static std::unique_ptr<TPreparedPropertyWrite> Prepare(
				TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
			{
				if constexpr (std::same_as<V, bool>)
					return std::make_unique<TWrite>(DescriptorReceiver<C>(Owner), std::get<bool>(Values.front()));
				else
					return std::make_unique<TWrite>(DescriptorReceiver<C>(Owner), CheckedIntegerCast<int>(std::get<std::int64_t>(Values.front())));
			}
		};

		template<class C, auto Member, class V>
		static void Set(C& Owner, V Value)
		{
			Owner.CheckMutable();
			if (Owner.*Member == Value)
				return;
			TWrite<C, Member> Write(Owner, Value);
			Write.Publish();
			Write.Complete();
		}

		struct TImagesWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TCategoryPanelGroup> Target;
			TComponentRef<TImageList> Before, After;
			TImageMembershipWrite Membership;

			TImagesWrite(TCategoryPanelGroup& Group, TComponentRef<TImageList> Source)
				: Target(Group)
				, Before(Group.Images_)
				, After(Source)
			{
				if (Source.GetIdentity() && !Source)
					throw std::invalid_argument("Image source expired.");
				if (Source)
				{
					Group.CheckRelationship(*Source.Get());
					if (Group.GetMode() != Source.Get()->GetMode())
						throw std::invalid_argument("Image source requires the same creation mode.");
				}
				Membership.Bind(Target.PublishedRef(), std::array{ Before }, std::array{ After });
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->Images_.GetIdentity() == Before.GetIdentity() && Membership.Current();
			}

			void Publish() noexcept override
			{
				Membership.Publish();
				Target.Model()->Images_ = After;
			}

			void Complete() override
			{
				if (Target)
					Refresh(*Target.Get(), false);
			}
		};

		static int HeaderPixels(const TCategoryPanelGroup& Group, HWND Window)
		{
			return MulDiv(Group.GetHeaderHeight(), GetDpiForWindow(Window), 96);
		}

		static void Draw(TCategoryPanel& Panel, const TCategoryPanelGroup& Group, HWND Window, HDC Dc)
		{
			TCanvasDcScope Save(Dc);
			RECT R{};
			GetWindowRect(Window, &R);
			OffsetRect(&R, -R.left, -R.top);
			R.bottom = std::min<LONG>(R.bottom, HeaderPixels(Group, Window));
			const auto Dpi = *Panel.GetWindowDpi();
			const auto Pad = LogicalToPixels(TLogicalSize{ 4, 4 }, Dpi).Width;
			const auto Inset = LogicalToPixels(TLogicalSize{ 2, 3 }, Dpi);
			const RECT Focus{ R.left + Inset.Width, R.top + Inset.Width, R.right - Pad, R.bottom - Inset.Height };
			auto Theme = DarkModeEnabled() ? nullptr : ExistingSession(Panel.GetContext())->Themes.Prepare(Dpi, L"EXPLORERBAR");
			if (Theme)
				DrawThemeBackground(Theme->GetHandle(), Dc, EBP_NORMALGROUPHEAD, 0, &R, nullptr);
			else
				FillRect(Dc, &R, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
			RECT Chevron = R;
			Chevron.left = std::max(R.left, R.right - R.bottom);
			InflateRect(&Chevron, -Pad, -Pad);
			OffsetRect(&Chevron, -LogicalToPixels(TLogicalSize{ 1, 0 }, Dpi).Width, 0);
			const bool Closed = Panel.GetCollapsed();
			const auto Index = Closed ? Panel.GetCollapsedImageIndex() : Panel.GetExpandedImageIndex();
			const auto Images = Group.GetImages();
			if (Images && Index >= 0 && static_cast<std::size_t>(Index) < Images.Get()->GetCount())
			{
				const auto View = Images.Get()->AcquireNativeView(Dpi);
				const auto Size = View.GetPixelSize();
				Chevron.left = Chevron.right - Size.Width;
				ImageList_Draw(View.GetHandle(), Index, Dc, Chevron.left, (R.bottom - Size.Height) / 2, ILD_TRANSPARENT);
			}
			else if (Theme)
			{
				DrawThemeBackground(Theme->GetHandle(), Dc, Closed ? EBP_NORMALGROUPEXPAND : EBP_NORMALGROUPCOLLAPSE, 1, &Chevron, nullptr);
			}
			else if (DarkModeEnabled())
			{
				DrawSymbolGlyph(Dc, Chevron, Closed ? L'\xE70D' : L'\xE70E', 2 * Pad + 1, ::Dcl::SystemColor(COLOR_BTNTEXT));
			}
			else
			{
				DrawFrameControl(Dc, &Chevron, DFC_SCROLL, Closed ? DFCS_SCROLLDOWN : DFCS_SCROLLUP);
			}
			RECT Text{ Focus.left + Pad, Focus.top + 1, Chevron.left - Pad, Focus.bottom - 1 };
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
			if (Font)
				SelectObject(Dc, Font);
			SetBkMode(Dc, TRANSPARENT);
			SetTextColor(Dc, ::Dcl::SystemColor(Panel.GetEnabled() ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
			const auto Caption = Panel.GetCaption();
			if (!IsRectEmpty(&Text))
				DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
			if (GetFocus() == Window && !IsRectEmpty(&Focus))
				DrawFocusRect(Dc, &Focus);
		}

		static std::optional<LRESULT> Message(TCategoryPanel& Panel, HWND Window, UINT Msg, WPARAM W, LPARAM L)
		{
			const auto* Group = static_cast<const TCategoryPanelGroup*>(Panel.GetParent());
			if (!Group)
				return {};
			switch (Msg)
			{
				case WM_NCCALCSIZE:
				{
					auto& R = W ? reinterpret_cast<NCCALCSIZE_PARAMS*>(L)->rgrc[0] : *reinterpret_cast<RECT*>(L);
					R.top = std::min<LONG>(R.bottom, R.top + HeaderPixels(*Group, Window));
					return 0;
				}
				case WM_NCPAINT:
				{
					const auto Dc = GetWindowDC(Window);
					if (!Dc)
						NativeError("Category header DC");

					struct TRelease
					{
						HWND Window;
						HDC Dc;

						~TRelease()
						{
							ReleaseDC(Window, Dc);
						}
					} Release{ Window, Dc };

					Draw(Panel, *Group, Window, Dc);
					return 0;
				}
				case WM_PRINT:
					if ((L & PRF_NONCLIENT) != 0)
					{
						const auto Result = DefWindowProcW(Window, Msg, W, L & ~PRF_NONCLIENT);
						Draw(Panel, *Group, Window, reinterpret_cast<HDC>(W));
						return Result;
					}
					break;
				case WM_NCHITTEST:
				{
					RECT R{};
					GetWindowRect(Window, &R);
					R.bottom = R.top + HeaderPixels(*Group, Window);
					if (PtInRect(&R, POINT{ GET_X_LPARAM(L), GET_Y_LPARAM(L) }))
						return HTBORDER;
					break;
				}
				case WM_NCLBUTTONDOWN:
					if (W == HTBORDER && Panel.GetMode() == TCreationMode::Runtime && Panel.GetEnabled())
					{
						SetFocus(Window);
						Panel.SetCollapsed(!Panel.GetCollapsed());
						return 0;
					}
					break;
				case WM_KEYDOWN:
					if (Panel.GetMode() == TCreationMode::Runtime && Panel.GetEnabled())
					{
						if (W == VK_LEFT || W == VK_RIGHT || W == VK_SPACE || W == VK_RETURN)
						{
							Panel.SetCollapsed(W == VK_LEFT || (W != VK_RIGHT && !Panel.GetCollapsed()));
							return 0;
						}
					}
					break;
				case WM_SETFOCUS:
				case WM_KILLFOCUS:
					Refresh(Panel, false);
					break;
			}
			return {};
		}
	};
}

void TCategoryPanelGroup::ValidateChildParent(const TControl& Child, TWinControl* Parent) const
{
	if (Parent == this && !Child.GetClassIdentity().IsA(TCategoryPanel::StaticIdentity()))
		throw std::invalid_argument("A category group accepts category panels.");
}

TCategoryPanelGroup::TCategoryPanelGroup(TConstructionKey Key)
	: TScrollBox(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 350 });
	SetAlign(TAlign::Left);
	Detail::TScrollingAccess::State(*this)->FrameLine = true;
}

int TCategoryPanelGroup::GetHeaderHeight() const
{
	GetContext().CheckThread();
	return HeaderHeight_;
}

void TCategoryPanelGroup::SetHeaderHeight(int Value)
{
	if (Value < 1)
		throw std::out_of_range("A category header requires a positive height.");
	Detail::TCategoryAccess::Set<TCategoryPanelGroup, &TCategoryPanelGroup::HeaderHeight_>(*this, Value);
}

TComponentRef<TImageList> TCategoryPanelGroup::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

void TCategoryPanelGroup::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TCategoryAccess::TImagesWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

std::shared_ptr<Detail::TPreparedImageClient> TCategoryPanelGroup::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};

	struct TRefresh final : Detail::TPreparedImageClient
	{
		TComponentRef<TCategoryPanelGroup> Target;
		TComponentRef<TImageList> Source;

		explicit TRefresh(TCategoryPanelGroup& Group)
			: Target(Group)
			, Source(Group.GetImages())
		{
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Target && Source.Get() == Target.Get()->GetImages().Get();
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
		}

		void Complete() override
		{
			if (Target)
				Detail::TCategoryAccess::Refresh(*Target.Get(), false);
		}
	};

	return std::make_shared<TRefresh>(*this);
}

void TCategoryPanel::ValidateVisualParent(TWinControl* Parent) const
{
	TPanel::ValidateVisualParent(Parent);
	if (Parent && !Parent->GetClassIdentity().IsA(TCategoryPanelGroup::StaticIdentity()))
		throw std::invalid_argument("A category panel requires a category group.");
}

TCategoryPanel::TCategoryPanel(TConstructionKey Key)
	: TPanel(Key)
	, Expand_(*this)
	, Collapse_(*this)
{
	InitializeShowCaption(false);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 200 });
	SetAlign(TAlign::Top);
}

bool TCategoryPanel::GetCollapsed() const
{
	GetContext().CheckThread();
	return Collapsed_;
}

void TCategoryPanel::SetCollapsed(bool Value)
{
	Detail::TCategoryAccess::Set<TCategoryPanel, &TCategoryPanel::Collapsed_>(*this, Value);
}

int TCategoryPanel::GetCollapsedImageIndex() const
{
	GetContext().CheckThread();
	return CollapsedImage_;
}

void TCategoryPanel::SetCollapsedImageIndex(int Value)
{
	if (Value < -1)
		throw std::out_of_range("Invalid category header image index.");
	Detail::TCategoryAccess::Set<TCategoryPanel, &TCategoryPanel::CollapsedImage_>(*this, Value);
}

int TCategoryPanel::GetExpandedImageIndex() const
{
	GetContext().CheckThread();
	return ExpandedImage_;
}

void TCategoryPanel::SetExpandedImageIndex(int Value)
{
	if (Value < -1)
		throw std::out_of_range("Invalid category header image index.");
	Detail::TCategoryAccess::Set<TCategoryPanel, &TCategoryPanel::ExpandedImage_>(*this, Value);
}

UINT TCategoryPanel::GetDialogCode() const
{
	return DLGC_WANTARROWS | DLGC_WANTCHARS;
}

void TCategoryPanel::ApplyCaption(const std::wstring& Value)
{
	TWinControl::ApplyCaption(Value);
	Detail::TCategoryAccess::Refresh(*this, false);
}

std::optional<std::size_t> TCategoryPanelGroup::ChildInsertionIndex(TPixelPoint At, const TControl* Moving) const
{
	std::size_t Index = 0;
	for (std::size_t I = 0; I < GetControlCount(); ++I)
	{
		const auto& Child = GetControl(I);
		if (&Child == Moving)
			continue;
		const auto Bounds = Child.GetNativeBounds();
		if (Bounds && At.Y < Bounds->Top + Bounds->Height / 2)
			break;
		++Index;
	}
	return Index;
}

const TClassIdentity& TCategoryPanelGroup::StaticIdentity()
{
	static const TClassIdentity Id("TCategoryPanelGroup", &TScrollBox::StaticIdentity(),
		[]
		{
			auto Traits = TScrollBox::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 350 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCategoryPanelGroup::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCategoryPanelGroup::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCategoryPanelGroup;
		using A = Detail::TCategoryAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Height = +[](const TPropertyValue& V)
		{
			if (std::get<std::int64_t>(V) < 1)
				throw std::out_of_range("A category header requires a positive height.");
		};
		std::vector<TPropertyDescriptor> Props;
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetHeaderHeight, &C::SetHeaderHeight>(
			"HeaderHeight", nullptr, P, Height, L"Height of each category header in logical units.", {}, A::TWrite<C, &C::HeaderHeight_>::Prepare)
				.WithCategory(TPropertyCategory::Layout));
		Props.emplace_back(
			"Images", TValueKind::ComponentReference,
			+[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetImages());
			},
			+[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetImages(Detail::ButtonImageSource(V));
			},
			&TImageList::StaticIdentity(), P, nullptr, nullptr,
			+[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Image list for expanded and collapsed category headers.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
			+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<A::TImagesWrite>(Detail::DescriptorReceiver<C>(O), Detail::ButtonImageSource(V.front()));
			},
			std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
		auto Layout = TScrollBox::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(
			StaticIdentity(), &TScrollBox::StaticClass(), Props, {}, TClassConstruction::Concrete,
			{ { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 350 } } }, { "Align", static_cast<std::int64_t>(TAlign::Left) },
				{ "HeaderHeight", std::int64_t{ 24 } }, { "Images", TComponentRef<TComponent>{} } },
			{}, {}, nullptr, nullptr,
			+[](const TComponentGraphNode& N, const TComponentGraphView& View)
			{
				for (const auto& Id : N.VisualChildren)
					View.CheckRule(
						[&]
						{
							if (!View.Find(Id).RequireClass("Category panels").IsA(TCategoryPanel::StaticIdentity()))
								throw std::invalid_argument("Category groups accept category panels.");
						});
			},
			{}, Layout);
	}();
	return Type;
}

const TClassIdentity& TCategoryPanel::StaticIdentity()
{
	static const TClassIdentity Id("TCategoryPanel", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 200 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCategoryPanel::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCategoryPanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCategoryPanel;
		using A = Detail::TCategoryAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Index = +[](const TPropertyValue& V)
		{
			if (std::get<std::int64_t>(V) < -1)
				throw std::out_of_range("Invalid category header image index.");
		};
		return TClassDescriptor(
			StaticIdentity(), &TPanel::StaticClass(),
			{ MakeProperty<C, bool, &C::GetCollapsed, &C::SetCollapsed>(
				  "Collapsed", nullptr, P, nullptr, L"Display only the category header.", {}, A::TWrite<C, &C::Collapsed_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetCollapsedImageIndex, &C::SetCollapsedImageIndex>(
					"CollapsedImageIndex", nullptr, P, Index, L"Image in the collapsed header.", {}, A::TWrite<C, &C::CollapsedImage_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, std::int64_t, &C::GetExpandedImageIndex, &C::SetExpandedImageIndex>(
					"ExpandedImageIndex", nullptr, P, Index, L"Image in the expanded header.", {}, A::TWrite<C, &C::ExpandedImage_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance) },
			{ MakeEvent<C, &C::GetOnExpand>("OnExpand", L"After the category panel expands.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnCollapse>("OnCollapse", L"After the category panel collapses.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "TabStop", true }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 200 } } },
				{ "Align", static_cast<std::int64_t>(TAlign::Top) }, { "Collapsed", false }, { "CollapsedImageIndex", std::int64_t{ -1 } },
				{ "ExpandedImageIndex", std::int64_t{ -1 } } },
			{}, {}, nullptr, nullptr,
			+[](const TComponentGraphNode& N, const TComponentGraphView& View)
			{
				if (N.Parent && !View.Find(*N.Parent).RequireClass("Category group").IsA(TCategoryPanelGroup::StaticIdentity()))
					throw std::invalid_argument("A category panel requires a category group.");
			},
			PanelFrameProperties);
	}();
	return Type;
}

bool TCategoryPanel::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_GETDLGCODE && WParam == VK_RETURN)
	{
		Result = GetDialogCode() | DLGC_WANTMESSAGE;
		return true;
	}
	if (const auto Handled = Detail::TCategoryAccess::Message(*this, GetHandle(), Message, WParam, LParam))
	{
		Result = *Handled;
		return true;
	}

	return TPanel::NativeMessage(Message, WParam, LParam, Result);
}
