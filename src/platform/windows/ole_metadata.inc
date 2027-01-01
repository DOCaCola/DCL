namespace Detail
{
	using COle = TOleContainer;
	constexpr std::array<std::string_view, 7> OleFields{ "AutoActivate", "AllowInPlace", "Iconic", "SizeMode", "BorderStyle", "ObjectData",
		"LinkPath" };

	struct TOleWrite final : TPreparedPropertyWrite
	{
		TComponentRef<COle> Control;
		TOleContent* Before;
		TOleAutoActivate Activation;
		bool InPlace, Iconic;
		TOleSizeMode Size;
		TBorderStyle Border;
		bool ChangeContent;
		std::unique_ptr<TOleContent> Next;

		static void Validate(std::span<const TPropertyValue> V)
		{
			for (const auto [Index, Max] : { std::pair{ 0, 2 }, { 3, 4 }, { 4, 1 } })
			{
				const auto Choice = std::get<std::int64_t>(V[Index]);
				if (Choice < 0 || Choice > Max)
					throw std::invalid_argument("Invalid OLE container option.");
			}
			if (!std::get<std::wstring>(V[5]).empty() && !std::get<std::wstring>(V[6]).empty())
				throw std::invalid_argument("Choose either an embedded or a linked OLE object.");
		}

		TOleWrite(COle& C, std::span<const TPropertyValue> V)
			: Control(C)
			, Before(C.Content_.get())
			, Activation(static_cast<TOleAutoActivate>(std::get<std::int64_t>(V[0])))
			, InPlace(std::get<bool>(V[1]))
			, Iconic(std::get<bool>(V[2]))
			, Size(static_cast<TOleSizeMode>(std::get<std::int64_t>(V[3])))
			, Border(static_cast<TBorderStyle>(std::get<std::int64_t>(V[4])))
		{
			Validate(V);
			const auto& Data = std::get<std::wstring>(V[5]);
			const auto& Link = std::get<std::wstring>(V[6]);
			ChangeContent = C.GetLinkPath() != Link || C.GetObjectData() != Data;
			if (ChangeContent && !Data.empty())
				Next = FromData(C, Data);
			if (ChangeContent && !Link.empty())
				Next = FileObject(C, Link, true);
			if (Next && Iconic)
				Next->SetAspect(true);
		}

		bool IsCurrent() const override
		{
			return Control && Control.Get()->Content_.get() == Before;
		}

		void Publish() noexcept override
		{
			auto& C = *Control.Get();
			if (ChangeContent)
				C.Content_.swap(Next);
			C.Activation_ = Activation;
			C.InPlace_ = InPlace;
			C.Iconic_ = Iconic;
			C.Size_ = Size;
			C.Border_ = Border;
		}

		void Complete() override
		{
			Next.reset();
			if (!Control)
				return;
			auto& C = *Control.Get();
			if ((!InPlace || Iconic) && C.GetState() >= TOleState::InPlaceActive)
				C.Close();
			if (C.Content_ && !ChangeContent)
				C.Content_->SetAspect(Iconic);
			C.RefreshExtent();
			C.Invalidate();
		}
	};

	template<auto Get, auto Set>
	TPropertyDescriptor OleChoice(std::string_view Key, std::initializer_list<TPropertyChoice> Choices)
	{
		return TPropertyDescriptor(
			Key, TValueKind::Integer,
			[](const TComponent& O) -> TPropertyValue
			{
				return static_cast<std::int64_t>((DescriptorReceiver<COle>(O).*Get)());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				using E = std::invoke_result_t<decltype(Get), const COle&>;
				(DescriptorReceiver<COle>(O).*Set)(static_cast<E>(std::get<std::int64_t>(V)));
			},
			nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)DescriptorReceiver<COle>(O);
			},
			{}, std::span(Choices.begin(), Choices.size()))
			.WithCategory(TPropertyCategory::Behavior);
	}
} // namespace Detail

const TClassIdentity& TOleContainer::StaticIdentity()
{
	static const TClassIdentity Id("TOleContainer", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 121, 121 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TOleContainer::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TOleContainer::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TOleContainer;
		using W = Detail::TOleWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		Defaults.emplace_back("TabStop", true);
		Props.push_back(Detail::OleChoice<&C::GetAutoActivate, &C::SetAutoActivate>(
			"AutoActivate", { { 0LL, L"Manual" }, { 1LL, L"GetFocus", L"Get focus" }, { 2LL, L"DoubleClick", L"Double-click" } }));
		Props.push_back(
			MakeProperty<C, bool, &C::GetAllowInPlace, &C::SetAllowInPlace>("AllowInPlace", nullptr, P).WithCategory(TPropertyCategory::Behavior));
		Props.push_back(MakeProperty<C, bool, &C::GetIconic, &C::SetIconic>("Iconic", nullptr, P).WithCategory(TPropertyCategory::Behavior));
		Props.push_back(Detail::OleChoice<&C::GetSizeMode, &C::SetSizeMode>(
			"SizeMode", { { 0LL, L"Clip" }, { 1LL, L"Center" }, { 2LL, L"Scale" }, { 3LL, L"Stretch" }, { 4LL, L"AutoSize", L"Auto size" } }));
		Props.push_back(Detail::OleChoice<&C::GetBorderStyle, &C::SetBorderStyle>("BorderStyle", { { 0LL, L"None" }, { 1LL, L"Single" } }));
		Props.push_back(
			MakeProperty<C, std::wstring, &C::GetObjectData, &C::SetObjectData>("ObjectData", nullptr, P).WithCategory(TPropertyCategory::Data));
		Props.push_back(
			MakeProperty<C, std::wstring, &C::GetLinkPath, &C::SetLinkPath>("LinkPath", nullptr, P).WithCategory(TPropertyCategory::Behavior));
		const std::array<TPropertyValue, 7> Values{ 2LL, true, false, 0LL, 1LL, std::wstring{}, std::wstring{} };
		for (size_t I = 0; I < Values.size(); ++I)
			Defaults.emplace_back(Detail::OleFields[I], Values[I]);
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 121, 121 } });
		const TPropertyGroupDescriptor Group(
			"OleContent", Detail::OleFields, W::Validate,
			[](TComponent& O, std::span<const TPropertyValue> V)
			{
				W Write(Detail::DescriptorReceiver<C>(O), V);
				Write.Publish();
				Write.Complete();
			},
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			nullptr, TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<W>(Detail::DescriptorReceiver<C>(O), V);
			});
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnActivate>("OnActivate", L"The object entered in-place activation.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnDeactivate>("OnDeactivate", L"In-place activation ended.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnObjectMove>("OnObjectMove", L"The server requested new object bounds.")
					.WithCategory(TPropertyCategory::Layout) },
			TClassConstruction::Concrete, std::move(Defaults), { Group }, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

void TCompiledFormWrites::OleContent(TOleContainer& Control, std::int64_t AutoActivate, bool AllowInPlace, bool Iconic, std::int64_t SizeMode,
	std::int64_t BorderStyle, const std::wstring& ObjectData, const std::wstring& LinkPath)
{
	using namespace Detail;
	const std::array<TPropertyValue, 7> Values{ AutoActivate, AllowInPlace, Iconic, SizeMode, BorderStyle, ObjectData, LinkPath };
	TOleWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
