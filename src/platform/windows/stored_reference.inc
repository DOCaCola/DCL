namespace Detail
{
	template<class T>
	void ValidateStoredReference(const TComponent& Owner, TComponentRef<T> Ref)
	{
		if (!Ref.GetIdentity())
			return;
		auto* Target = Ref.Get();
		if (!Target)
			throw std::invalid_argument("Component reference expired.");
		Owner.CheckRelationship(*Target);
		if (Owner.GetMode() != Target->GetMode())
			throw std::invalid_argument("Component references require matching creation modes.");
	}

	template<class Target>
	TComponentRef<Target> StoredReferenceValue(const TPropertyValue& V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V);
		if (!Ref.GetIdentity())
			return TComponentRef<Target>{};
		auto* Component = Ref.Get();
		if (!Component || !Component->GetClassIdentity().IsA(Target::StaticIdentity()))
			throw std::invalid_argument("Component reference has the wrong type.");
		return TComponentRef<Target>(static_cast<Target&>(*Component));
	}

	template<class Owner, class Target, auto Getter, auto Setter, auto Slot, auto AfterPublish = nullptr>
	TPropertyDescriptor StoredReferenceProperty(const char* Name, std::wstring_view Description)
	{
		return { Name, TValueKind::ComponentReference,
			[](const TComponent& C) -> TPropertyValue
			{
				return TComponentRef<TComponent>((DescriptorReceiver<Owner>(C).*Getter)());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				(DescriptorReceiver<Owner>(C).*Setter)(StoredReferenceValue<Target>(V));
			},
			&Target::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<Owner>(C);
			},
			Description, {}, TReferenceLoadPhase::References, nullptr,
			[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> After) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto Ref = StoredReferenceValue<Target>(After.front());
				ValidateStoredReference(C, Ref);
				return std::make_unique<TPreparedStoredField<TComponentRef<Target>, AfterPublish>>(C, Slot(DescriptorReceiver<Owner>(C)), Ref);
			},
			{}, TReferenceDeletion::Clear };
	}
} // namespace Detail
