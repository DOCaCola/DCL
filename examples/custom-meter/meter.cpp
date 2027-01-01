#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_colors.hpp>
#include <dcl_example/meter.hpp>
#include <algorithm>
#include <array>
#include <limits>
#include <dcl/windows_accessibility.hpp>

namespace DclExample
{
	using namespace Dcl;

	namespace
	{
		void LevelValue(const TPropertyValue& Value)
		{
			const auto Level = std::get<std::int64_t>(Value);
			if (Level < 0 || Level > 100)
				throw std::out_of_range("Meter Level must be between 0 and 100.");
		}
	}

	TMeter::TMeter(TConstructionKey Key)
		: TCustomControl(Key)
		, OnLevelChange_(*this)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 180, 64 });
		SetCaption(L"Application meter");
	}

	TMeter::~TMeter() noexcept = default;

	std::int64_t TMeter::GetLevel() const
	{
		GetContext().CheckThread();
		return Level_;
	}

	bool TMeter::GetEmphasized() const
	{
		GetContext().CheckThread();
		return Emphasized_;
	}

	class TMeter::TPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TPeer(TMeter& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::ProgressBar, true)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
			if (GetControl(Id).GetMode() == TCreationMode::Runtime)
			{
				Patterns.Add(TAccessiblePattern::Value);
				Patterns.Add(TAccessiblePattern::RangeValue);
				Patterns.Add(TAccessiblePattern::Invoke);
			}
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
		{
			auto S = TWinControlAccessiblePeer::ReadState(Part);
			const auto& C = static_cast<TMeter&>(GetControl(Part));
			S.Value = std::to_wstring(C.GetLevel());
			S.ReadOnly = true;
			if (C.GetMode() == TCreationMode::Runtime)
			{
				const auto Unavailable = std::numeric_limits<double>::quiet_NaN();
				S.Range = TAccessibleRange{ static_cast<double>(C.GetLevel()), 0, 100, Unavailable, Unavailable, true };
			}
			return S;
		}

		void Execute(const TAccessibleRequest& Request) override
		{
			auto& C = static_cast<TMeter&>(GetControl(Request.Part));
			if (C.GetMode() != TCreationMode::Runtime || !C.HandleAllocated())
				throw std::logic_error("The accessible Meter cannot accept input.");
			if (Request.Operation != TAccessibleOperation::Invoke)
				TWinControlAccessiblePeer::Execute(Request);
			C.Increment();
		}
	};

	std::unique_ptr<TAccessiblePeer> TMeter::CreateAccessibilityPeer()
	{
		return std::make_unique<TPeer>(*this);
	}

	struct TMeter::TPreparedWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TMeter> Target;
		bool Level, Changed;
		std::int64_t Before, Value;

		TPreparedWrite(TMeter& C, bool IsLevel, std::int64_t V)
			: Target(C)
			, Level(IsLevel)
			, Changed(V != (IsLevel ? C.Level_ : (C.Emphasized_ ? 1 : 0)))
			, Before(IsLevel ? C.Level_ : (C.Emphasized_ ? 1 : 0))
			, Value(V)
		{
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Get();
			return C && Before == (Level ? C->Level_ : (C->Emphasized_ ? 1 : 0));
		}

		void Publish() noexcept override
		{
			if (!Changed)
				return;
			if (Level)
				Target.Get()->Level_ = Value;
			else
				Target.Get()->Emphasized_ = Value != 0;
		}

		void Complete() override
		{
			if (!Changed || !Target)
				return;
			auto& C = *Target.Get();
			if (Level)
				C.CompleteLevel(Value);
			else if (C.Emphasized_ == (Value != 0))
				C.Invalidate();
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TMeter::PrepareLevel(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		LevelValue(V[0]);
		return std::make_unique<TPreparedWrite>(dynamic_cast<TMeter&>(C), true, std::get<std::int64_t>(V[0]));
	}

	std::unique_ptr<TPreparedPropertyWrite> TMeter::PrepareEmphasized(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TPreparedWrite>(dynamic_cast<TMeter&>(C), false, std::get<bool>(V[0]) ? 1 : 0);
	}

	void TMeter::CompleteLevel(std::int64_t Published)
	{
		if (Level_ != Published)
			return;
		const TComponentRef<TMeter> Self(*this);
		const auto Notify = [&]
		{
			if (Self && Self.Get()->Level_ == Published)
				Self.Get()->PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		};
		try
		{
			Invalidate();
			OnLevelChange_.Invoke();
		}
		catch (...)
		{
			Notify();
			throw;
		}
		Notify();
	}

	void TMeter::SetLevel(std::int64_t Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		LevelValue(TPropertyValue(Value));
		if (Level_ == Value)
			return;
		Level_ = Value;
		CompleteLevel(Value);
	}

	void TMeter::Increment()
	{
		SetLevel(std::min<std::int64_t>(100, Level_ + 1));
	}

	void TMeter::SetEmphasized(bool Value)
	{
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		if (Emphasized_ == Value)
			return;
		Emphasized_ = Value;
		Invalidate();
	}

	TEvent<>& TMeter::GetOnLevelChange() noexcept
	{
		return OnLevelChange_;
	}

	void TMeter::PresentationChanged(const TPresentationChange&)
	{
		Invalidate();
	}

	std::optional<TContentColorDefaults> TMeter::GetContentColorDefaults() const
	{
		return ColorDefaults_;
	}

	bool TMeter::Input(const TCustomInput& Value)
	{
		if (Value.Kind != TCustomInputKind::PointerDown || Value.Button != TPointerButton::Left)
			return false;
		Increment();
		return true;
	}

	void TMeter::Paint(HDC Dc, const RECT&)
	{
		RECT Client{};
		if (!GetClientRect(GetHandle(), &Client))
			throw std::runtime_error("Cannot read meter client bounds.");
		const auto Dpi = GetWindowDpi().value();
		const auto TextInset = LogicalToPixels(TLogicalSize{ 4, 2 }, Dpi);
		const auto TextBottom = LogicalToPixels(TLogicalPoint{ 0, 22 }, Dpi).Y;
		const auto BarTop = LogicalToPixels(TLogicalPoint{ 0, 24 }, Dpi).Y;
		RECT Text{ TextInset.Width, TextInset.Height, std::max<LONG>(TextInset.Width, Client.right - TextInset.Width),
			std::min<LONG>(TextBottom, Client.bottom) };
		SetBkMode(Dc, TRANSPARENT);
		const auto CaptionText = GetCaption();
		DrawTextW(Dc, CaptionText.data(), static_cast<int>(CaptionText.size()), &Text, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
		RECT Bar{ TextInset.Width, std::min<LONG>(BarTop, Client.bottom), std::max<LONG>(TextInset.Width, Client.right - TextInset.Width),
			std::max<LONG>(0, Client.bottom - TextInset.Width) };
		if (Bar.right > Bar.left && Bar.bottom > Bar.top)
		{
			if (!FillRect(Dc, &Bar, ::Dcl::SystemColorBrush(COLOR_3DSHADOW)))
				throw std::runtime_error("Cannot paint meter track.");
			Bar.right = Bar.left + static_cast<LONG>((static_cast<std::int64_t>(Bar.right - Bar.left) * Level_) / 100);
			if (Bar.right > Bar.left && !FillRect(Dc, &Bar, ::Dcl::SystemColorBrush(Emphasized_ ? COLOR_HIGHLIGHT : COLOR_WINDOWTEXT)))
				throw std::runtime_error("Cannot paint meter value.");
		}
	}

	const Dcl::TClassIdentity& TMeter::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TExampleMeter", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Construction = TClassConstruction::Concrete;
				Traits.TabStop = true;
				Traits.Layout = { 63, true, true, true, false };
				Traits.Geometry = TChildGeometry{ { 0, 0 }, 180, 64 };
				Traits.InputEvents |= Detail::InputClick | Detail::InputDoubleClick;
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TMeter::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Own{ MakeProperty<TMeter, std::int64_t, &TMeter::GetLevel, &TMeter::SetLevel>(
									  "Level", nullptr, TPropertyRole::PersistentValue, LevelValue, L"Value from 0 to 100.", {}, PrepareLevel)
									  .WithCompiledWrite(TCompiledFormWrite::Setter),
				MakeProperty<TMeter, bool, &TMeter::GetEmphasized, &TMeter::SetEmphasized>(
					"Emphasized", nullptr, TPropertyRole::PersistentValue, nullptr, L"Use the system highlight color.", {}, PrepareEmphasized)
					.WithCompiledWrite(TCompiledFormWrite::Setter) };
			const auto Properties = [&Own]
			{
				const auto Layout = GetCustomControlLayoutMetadata().Properties;
				std::vector<TPropertyDescriptor> Result(Layout.begin(), Layout.end());
				for (const auto& Property : Own)
					Result.push_back(Property);
				return Result;
			}();
			const auto Defaults = []
			{
				const auto Layout = GetCustomControlLayoutMetadata().Defaults;
				std::vector<TPropertyAssignment> Result(Layout.begin(), Layout.end());
				Result.emplace_back("TabStop", true);
				for (const auto& Value : std::array{ TPropertyAssignment{ "Level", std::int64_t{ 40 } }, TPropertyAssignment{ "Emphasized", false },
						 TPropertyAssignment{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 180, 64 } } },
						 TPropertyAssignment{ "Caption", std::wstring(L"Application meter") } })
					Result.push_back(Value);
				return Result;
			}();
			const std::array Events{ MakeEvent<TMeter, &TMeter::GetOnLevelChange>(
				"OnLevelChange", L"After Level changes on a ready Runtime Meter. Sender is the Meter; read GetLevel for the new value.") };

			auto Colors = MakeContentColorMetadata(ColorDefaults_);
			for (const auto& Property : Properties)
				Colors.Properties.push_back(Property);
			Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Colors.Properties),
				Detail::ControlInputEvents<TMeter, Detail::InputClick | Detail::InputDoubleClick>(Events), Dcl::TClassConstruction::Concrete,
				std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {},
				GetCustomControlLayoutMetadata().Capabilities);
		}();
		return Type;
	}

	const TClassIdentity& TMeter::GetClassIdentity() const
	{
		return StaticIdentity();
	}
}

Dcl::TComponentPtr<Dcl::TComponent> DclExample::CreateMeter(const Dcl::TConstructionContext& Context)
{
	return Dcl::MakeComponent<TMeter>(Context);
}
