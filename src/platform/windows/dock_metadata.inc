namespace Detail
{
	namespace
	{
		template<class C, auto Member, auto Set>
		TPropertyDescriptor DockProperty(std::string_view Name, std::wstring_view Description, std::span<const TPropertyChoice> Choices = {})
		{
			using V = std::remove_reference_t<decltype(std::declval<TDockingState&>().*Member)>;
			constexpr bool Boolean = std::same_as<V, bool>;

			struct TAccess
			{
				static V Read(const TPropertyValue& Value)
				{
					if constexpr (Boolean)
						return std::get<bool>(Value);
					else
						return static_cast<V>(CheckedIntegerCast<int>(std::get<std::int64_t>(Value)));
				}

				static void Validate(const TPropertyValue& Value)
				{
					if constexpr (!Boolean)
					{
						const auto N = CheckedIntegerCast<int>(std::get<std::int64_t>(Value));
						if (N < 0 || (std::is_enum_v<V> && N > 1))
							throw std::invalid_argument("Invalid docking property value.");
					}
				}
			};

			return TPropertyDescriptor(
				Name, Boolean ? TValueKind::Boolean : TValueKind::Integer,
				+[](const TComponent& O) -> TPropertyValue
				{
					auto Value = TDockingState::PropertiesOf(DescriptorReceiver<C>(O)).*Member;
					if constexpr (Boolean)
						return Value;
					else
						return static_cast<std::int64_t>(Value);
				},
				+[](TComponent& O, const TPropertyValue& Value)
				{
					(DescriptorReceiver<C>(O).*Set)(TAccess::Read(Value));
				},
				nullptr, TPropertyRole::PersistentValue, TAccess::Validate, nullptr,
				+[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				Description, Choices, TReferenceLoadPhase::References, nullptr,
				+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Target = DescriptorReceiver<C>(O);
					return std::make_unique<TPreparedStoredField<V>>(
						Target, TDockingState::PropertiesOf(Target).*Member, TAccess::Read(Values.front()));
				})
				.WithCategory(TPropertyCategory::DragDrop);
		}
	} // namespace

	template<class C>
	std::vector<TPropertyDescriptor> TDockingState::Properties(std::vector<TPropertyDescriptor> Values)
	{
		using S = TDockingState;
		if constexpr (std::same_as<C, TControl>)
		{
			Values.push_back(DockProperty<C, &S::DragMode, &C::StoreDragMode>("DragMode", L"Start a drag manually or on a mouse gesture.",
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Manual" }, TPropertyChoice{ std::int64_t{ 1 }, L"Automatic" } }));
			Values.push_back(DockProperty<C, &S::DragKind, &C::StoreDragKind>("DragKind", L"Choose data dragging or docking.",
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Drag" }, TPropertyChoice{ std::int64_t{ 1 }, L"Dock" } }));
			Values.push_back(DockProperty<C, &S::UndockWidth, &C::SetUndockWidth>(
				"UndockWidth", L"Floating width in logical units. Zero floats the tool at its current width."));
			Values.push_back(DockProperty<C, &S::UndockHeight, &C::SetUndockHeight>(
				"UndockHeight", L"Floating height in logical units. Zero floats the tool at its current height."));
			Values.push_back(
				DockProperty<C, &S::LRDockWidth, &C::SetLRDockWidth>("LRDockWidth", L"Preferred left or right dock width in logical units."));
			Values.push_back(
				DockProperty<C, &S::TBDockHeight, &C::SetTBDockHeight>("TBDockHeight", L"Preferred top or bottom dock height in logical units."));
		}
		else
		{
			Values.push_back(DockProperty<C, &S::DockSite, &C::StoreDockSite>("DockSite", L"Allow runtime clients to dock here."));
			Values.push_back(
				DockProperty<C, &S::UseDockManager, &C::StoreUseDockManager>("UseDockManager", L"Tile docked clients with grip and close controls."));
		}
		return Values;
	}
} // namespace Detail

TDragMode TControl::GetDragMode() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).DragMode;
}

void TControl::SetDragMode(TDragMode Value)
{
	StoreDragMode(Value);
	if (Value == TDragMode::Automatic)
		Detail::TDockingAccess::Projection().Install(GetContext());
}

void TControl::StoreDragMode(TDragMode Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 1)
		throw std::invalid_argument("Invalid DragMode.");
	Detail::TDockingState::PropertiesOf(*this).DragMode = Value;
}

TDragKind TControl::GetDragKind() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).DragKind;
}

void TControl::SetDragKind(TDragKind Value)
{
	StoreDragKind(Value);
	if (Value == TDragKind::Dock)
		Detail::TDockingAccess::Projection().Install(GetContext());
}

void TControl::StoreDragKind(TDragKind Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 1)
		throw std::invalid_argument("Invalid DragKind.");
	Detail::TDockingState::PropertiesOf(*this).DragKind = Value;
}

int TControl::GetUndockWidth() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).UndockWidth;
}

void TControl::SetUndockWidth(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid UndockWidth.");
	Detail::TDockingState::PropertiesOf(*this).UndockWidth = Value;
}

int TControl::GetUndockHeight() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).UndockHeight;
}

void TControl::SetUndockHeight(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid UndockHeight.");
	Detail::TDockingState::PropertiesOf(*this).UndockHeight = Value;
}

int TControl::GetLRDockWidth() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).LRDockWidth;
}

void TControl::SetLRDockWidth(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid LRDockWidth.");
	Detail::TDockingState::PropertiesOf(*this).LRDockWidth = Value;
}

int TControl::GetTBDockHeight() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).TBDockHeight;
}

void TControl::SetTBDockHeight(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::invalid_argument("Invalid TBDockHeight.");
	Detail::TDockingState::PropertiesOf(*this).TBDockHeight = Value;
}

TEvent<TDragObject&>& TControl::GetOnStartDrag() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).StartDrag;
}

TEvent<TDragArgs&>& TControl::GetOnDragEnter() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DragEnter;
}

TEvent<TDragArgs&>& TControl::GetOnDragOver() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DragOver;
}

TEvent<TDragArgs&>& TControl::GetOnDragLeave() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DragLeave;
}

TEvent<TDragArgs&>& TControl::GetOnDragDrop() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DragDrop;
}

TEvent<TDragObject&>& TControl::GetOnEndDrag() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).EndDrag;
}

TEvent<TDragObject&>& TControl::GetOnStartDock() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).StartDock;
}

TEvent<TDragObject&>& TControl::GetOnEndDock() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).EndDock;
}

bool TWinControl::GetDockSite() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).DockSite;
}

void TWinControl::SetDockSite(bool Value)
{
	StoreDockSite(Value);
	if (Value)
		Detail::TDockingAccess::Projection().Install(GetContext());
}

void TWinControl::StoreDockSite(bool Value)
{
	CheckMutable();
	Detail::TDockingState::PropertiesOf(*this).DockSite = Value;
}

bool TWinControl::GetUseDockManager() const
{
	GetContext().CheckThread();
	return Detail::TDockingState::PropertiesOf(*this).UseDockManager;
}

void TWinControl::SetUseDockManager(bool Value)
{
	CheckMutable();
	if (Value)
		Detail::TDockingAccess::Projection().Install(GetContext());
	StoreUseDockManager(Value);
}

void TWinControl::StoreUseDockManager(bool Value)
{
	CheckMutable();
	Detail::TDockingState::PropertiesOf(*this).UseDockManager = Value;
	Realign();
}

TEvent<TDockSiteInfo&>& TWinControl::GetOnGetSiteInfo() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).GetSiteInfo;
}

TEvent<TDragOverArgs&>& TWinControl::GetOnDockOver() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DockOver;
}

TEvent<TDragObject&>& TWinControl::GetOnDockDrop() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).DockDrop;
}

TEvent<TUnDockArgs&>& TWinControl::GetOnUnDock() noexcept
{
	return Detail::TDockingState::PropertiesOf(*this).UnDock;
}
