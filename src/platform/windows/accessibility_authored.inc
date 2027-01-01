namespace Detail
{
	void MenuAuthoredAccessibilityChanged(TMenuItem&);
	static_assert(std::is_nothrow_swappable_v<TAccessibleText>);

	struct TAuthoredAccessibilityAccess
	{
		template<class T>
		static const TAuthoredAccessibility& Read(const T& C)
		{
			C.GetContext().CheckThread();
			return C.Accessibility_;
		}

		static void Validate(const TAuthoredAccessibility& V)
		{
			if (static_cast<unsigned>(V.View) > static_cast<unsigned>(TAccessibleViewMembership::Raw))
				throw std::invalid_argument("Invalid accessibility view membership.");
			ValidateAccessibleText(V.Name);
			ValidateAccessibleText(V.Description);
			(void)AccessibleRoleName(V.Role);
		}

		static bool Equal(const TAuthoredAccessibility& A, const TAuthoredAccessibility& B) noexcept
		{
			return A.Name == B.Name && A.Description == B.Description && A.Role == B.Role && A.View == B.View;
		}

		template<class T>
		struct TWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<T> Target;
			TAuthoredAccessibility Next;
			std::uint64_t Revision;
			bool Changed;

			TWrite(T& C, const TAuthoredAccessibility& V)
				: Target(C)
				, Next(V)
				, Revision(C.Accessibility_.Revision)
				, Changed(!Equal(C.Accessibility_, V))
			{
				C.CheckMutable();
				Validate(V);
				if (Changed && Revision == UINT64_MAX)
					throw std::overflow_error("Accessibility revision exhausted.");
			}

			bool IsCurrent() const override
			{
				const auto* C = Target.Model();
				return C && C->Accessibility_.Revision == Revision;
			}

			void Publish() noexcept override
			{
				if (!Changed)
					return;
				auto& V = Target.Model()->Accessibility_;
				V.Name.swap(Next.Name);
				V.Description.swap(Next.Description);
				std::swap(V.Role, Next.Role);
				std::swap(V.View, Next.View);
				++V.Revision;
			}

			void Complete() override
			{
				if (Changed)
					if (auto* C = Target.Get(); C && C->Accessibility_.Revision == Revision + 1)
					{
						if constexpr (std::is_same_v<T, TMenuItem>)
							MenuAuthoredAccessibilityChanged(*C);
						else
						{
							if constexpr (std::is_same_v<T, TControl>)
								TNativeAccessibilityAccess::UpdateAnnotations(*C);
							TAccessibilityAccess::Changed(*C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
						}
					}
			}
		};

		template<class T>
		static void Set(T& C, const TAuthoredAccessibility& V)
		{
			TDispatchScope Dispatch(C.GetContext());
			TWrite<T> Write(C, V);
			if (!Write.IsCurrent())
				throw std::logic_error("The accessibility source changed during preparation.");
			Write.Publish();
			Write.Complete();
		}

		template<class T, unsigned Index>
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(
			TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			auto& C = DescriptorReceiver<T>(Component);
			auto Next = Read(C);
			if constexpr (Index == 0)
				Next.Name = std::get<TAccessibleText>(V[0]);
			if constexpr (Index == 1)
				Next.Description = std::get<TAccessibleText>(V[0]);
			if constexpr (Index == 3)
				Next.View = static_cast<TAccessibleViewMembership>(std::get<std::int64_t>(V[0]));
			if constexpr (Index == 2)
				Next.Role = std::get<TAccessibleRole>(V[0]);
			return std::make_unique<TWrite<T>>(C, Next);
		}

		static TAuthoredAccessibility Values(std::span<const TPropertyValue> V)
		{
			TAuthoredAccessibility Result{ std::get<TAccessibleText>(V[0]), std::get<TAccessibleText>(V[1]), std::get<TAccessibleRole>(V[2]) };
			if (V.size() == 4)
				Result.View = static_cast<TAccessibleViewMembership>(std::get<std::int64_t>(V[3]));
			return Result;
		}

		template<class T>
		static TPropertyGroupDescriptor Group()
		{
			std::vector<std::string_view> Members{ "AccessibleName", "AccessibleDescription", "AccessibleRole" };
			if constexpr (std::is_same_v<T, TControl>)
				Members.push_back("AccessibleView");
			return { "Accessibility", Members,
				+[](std::span<const TPropertyValue> V)
				{
					Validate(Values(V));
				},
				+[](TComponent& C, std::span<const TPropertyValue> V)
				{
					Set(DescriptorReceiver<T>(C), Values(V));
				},
				+[](TComponent& C)
				{
					(void)DescriptorReceiver<T>(C);
				},
				nullptr, TPropertyGroupLoadPhase::Ordinary,
				+[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite<T>>(DescriptorReceiver<T>(C), Values(V));
				} };
		}
	};

	template<class T>
	std::vector<TPropertyDescriptor> AccessibilityProperties(std::span<const TPropertyDescriptor> Own)
	{
		std::vector<TPropertyDescriptor> Result(Own.begin(), Own.end());
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const auto TextValidator = +[](const TPropertyValue& V)
		{
			ValidateAccessibleText(std::get<TAccessibleText>(V));
		};
		Result.push_back(MakeProperty<T, TAccessibleText, &T::GetAccessibleName, &T::SetAccessibleName>("AccessibleName", nullptr, Persistent,
			TextValidator, L"Auto follows the component's semantic name. Explicit text, including empty text, overrides it.", {},
			TAuthoredAccessibilityAccess::Prepare<T, 0>)
				.WithCategory(TPropertyCategory::Accessibility)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::AccessibleText)));
		Result.push_back(MakeProperty<T, TAccessibleText, &T::GetAccessibleDescription, &T::SetAccessibleDescription>("AccessibleDescription",
			nullptr, Persistent, TextValidator, L"Auto uses the component description. Explicit text is reported as Description and FullDescription.",
			{}, TAuthoredAccessibilityAccess::Prepare<T, 1>)
				.WithCategory(TPropertyCategory::Accessibility)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::AccessibleText)));
		std::vector<TPropertyChoice> Choices;
		for (int I = 0; I <= static_cast<int>(TAccessibleRole::ScrollBar); ++I)
		{
			const auto Role = static_cast<TAccessibleRole>(I);
			const auto Name = AccessibleRoleName(Role);
			Choices.push_back({ Role, std::wstring(Name.begin(), Name.end()) });
		}
		Result.push_back(MakeProperty<T, TAccessibleRole, &T::GetAccessibleRole, &T::SetAccessibleRole>(
			"AccessibleRole", nullptr, Persistent,
			+[](const TPropertyValue& V)
			{
				(void)AccessibleRoleName(std::get<TAccessibleRole>(V));
			},
			L"Reported semantic role. Auto follows the actual component or part; an explicit role does not change its operations.", Choices,
			TAuthoredAccessibilityAccess::Prepare<T, 2>)
				.WithCategory(TPropertyCategory::Accessibility));
		if constexpr (std::is_same_v<T, TControl>)
		{
			const std::array Views{ TPropertyChoice{ std::int64_t{ 0 }, L"Content" }, TPropertyChoice{ std::int64_t{ 1 }, L"Control" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Raw" } };
			Result.push_back(TPropertyDescriptor(
				"AccessibleView", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<T>(C).GetAccessibleView());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					DescriptorReceiver<T>(C).SetAccessibleView(static_cast<TAccessibleViewMembership>(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					const auto Index = std::get<std::int64_t>(V);
					if (Index < 0 || Index > 2)
						throw std::invalid_argument("Invalid accessibility view membership.");
				},
				nullptr,
				+[](TComponent& C)
				{
					(void)DescriptorReceiver<T>(C);
				},
				L"Choose which UI Automation views include this control.", Views, TReferenceLoadPhase::References, nullptr,
				TAuthoredAccessibilityAccess::Prepare<T, 3>)
					.WithCategory(TPropertyCategory::Accessibility));
		}
		return Result;
	}

	std::vector<TPropertyAssignment> AccessibilityDefaults(std::span<const TPropertyAssignment> Own, bool IncludeView = false)
	{
		std::vector<TPropertyAssignment> Result(Own.begin(), Own.end());
		if (IncludeView)
			Result.emplace_back("AccessibleView", std::int64_t{ 0 });
		Result.emplace_back("AccessibleName", TAccessibleText{ TAutomaticAccessibleText{} });
		Result.emplace_back("AccessibleDescription", TAccessibleText{ TAutomaticAccessibleText{} });
		Result.emplace_back("AccessibleRole", TAccessibleRole::Auto);
		return Result;
	}

	template<class T>
	std::vector<TPropertyGroupDescriptor> AccessibilityGroups(std::span<const TPropertyGroupDescriptor> Own = {})
	{
		std::vector<TPropertyGroupDescriptor> Result(Own.begin(), Own.end());
		Result.push_back(TAuthoredAccessibilityAccess::Group<T>());
		return Result;
	}
}

TAccessibleText TControl::GetAccessibleName() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Name;
}

void TControl::SetAccessibleName(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Name = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TControl::GetAccessibleDescription() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Description;
}

void TControl::SetAccessibleDescription(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Description = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleViewMembership TControl::GetAccessibleView() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).View;
}

void TControl::SetAccessibleView(TAccessibleViewMembership Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.View = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleRole TControl::GetAccessibleRole() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Role;
}

void TControl::SetAccessibleRole(TAccessibleRole Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Role = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TTreeNode::GetAccessibleName() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Name;
}

void TTreeNode::SetAccessibleName(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Name = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TTreeNode::GetAccessibleDescription() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Description;
}

void TTreeNode::SetAccessibleDescription(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Description = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleRole TTreeNode::GetAccessibleRole() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Role;
}

void TTreeNode::SetAccessibleRole(TAccessibleRole Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Role = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TMenuItem::GetAccessibleName() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Name;
}

void TMenuItem::SetAccessibleName(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Name = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TMenuItem::GetAccessibleDescription() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Description;
}

void TMenuItem::SetAccessibleDescription(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Description = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleRole TMenuItem::GetAccessibleRole() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Role;
}

void TMenuItem::SetAccessibleRole(TAccessibleRole Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Role = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TToolBarButton::GetAccessibleName() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Name;
}

void TToolBarButton::SetAccessibleName(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Name = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleText TToolBarButton::GetAccessibleDescription() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Description;
}

void TToolBarButton::SetAccessibleDescription(const TAccessibleText& Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Description = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

TAccessibleRole TToolBarButton::GetAccessibleRole() const
{
	return Detail::TAuthoredAccessibilityAccess::Read(*this).Role;
}

void TToolBarButton::SetAccessibleRole(TAccessibleRole Value)
{
	auto Next = Detail::TAuthoredAccessibilityAccess::Read(*this);
	Next.Role = Value;
	Detail::TAuthoredAccessibilityAccess::Set(*this, Next);
}

const Detail::TAuthoredAccessibility* TControl::GetAuthoredAccessibility() const
{
	return &Accessibility_;
}

const Detail::TAuthoredAccessibility* TTreeNode::GetAuthoredAccessibility() const
{
	return &Accessibility_;
}

const Detail::TAuthoredAccessibility* TMenuItem::GetAuthoredAccessibility() const
{
	return &Accessibility_;
}

const Detail::TAuthoredAccessibility* TToolBarButton::GetAuthoredAccessibility() const
{
	return &Accessibility_;
}

void TCompiledFormWrites::Accessibility(TControl& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription,
	TAccessibleRole AccessibleRole, std::int64_t AccessibleView)
{
	using namespace Detail;
	const std::array<TPropertyValue, 4> Values{ AccessibleName, AccessibleDescription, AccessibleRole, AccessibleView };
	TAuthoredAccessibilityAccess::Set(Control, TAuthoredAccessibilityAccess::Values(Values));
}

void TCompiledFormWrites::Accessibility(
	TMenuItem& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ AccessibleName, AccessibleDescription, AccessibleRole };
	TAuthoredAccessibilityAccess::Set(Control, TAuthoredAccessibilityAccess::Values(Values));
}

void TCompiledFormWrites::Accessibility(
	TToolBarButton& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ AccessibleName, AccessibleDescription, AccessibleRole };
	TAuthoredAccessibilityAccess::Set(Control, TAuthoredAccessibilityAccess::Values(Values));
}

void TCompiledFormWrites::Accessibility(
	TTreeNode& Control, const TAccessibleText& AccessibleName, const TAccessibleText& AccessibleDescription, TAccessibleRole AccessibleRole)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ AccessibleName, AccessibleDescription, AccessibleRole };
	TAuthoredAccessibilityAccess::Set(Control, TAuthoredAccessibilityAccess::Values(Values));
}
