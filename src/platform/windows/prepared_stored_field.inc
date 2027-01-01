namespace Detail
{
	template<class T, auto AfterPublish = nullptr>
	struct TPreparedStoredField final : TPreparedPropertyWrite
	{
		TComponentRef<TComponent> Owner;
		T& Field;
		T Before, After;

		TPreparedStoredField(TComponent& C, T& Slot, T Value)
			: Owner(C)
			, Field(Slot)
			, Before(Slot)
			, After(std::move(Value))
		{
		}

		bool IsCurrent() const override
		{
			if constexpr (!requires { Field.GetIdentity(); })
				return Owner && Field == Before;
			else
				return Owner && Field.GetIdentity() == Before.GetIdentity() && (!After.GetIdentity() || After);
		}

		void Publish() noexcept override
		{
			std::swap(Field, After);
		}

		void Complete() override
		{
			if constexpr (!std::same_as<decltype(AfterPublish), std::nullptr_t>)
				if (Owner)
					AfterPublish(*Owner.Get());
		}
	};
} // namespace Detail
