class TSelectionEnumerator final : public IEnumVARIANT
{
public:
	explicit TSelectionEnumerator(std::vector<ComPtr<IDispatch>> Items, ULONG Index = 0)
		: Items_(std::move(Items))
		, Index_(Index)
	{
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Id, void** Out) override
	{
		if (!Out)
			return E_POINTER;
		*Out = nullptr;
		if (Id != IID_IUnknown && Id != IID_IEnumVARIANT)
			return E_NOINTERFACE;
		*Out = static_cast<IEnumVARIANT*>(this);
		AddRef();
		return S_OK;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++References_;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		const auto Value = --References_;
		if (!Value)
			delete this;
		return Value;
	}

	HRESULT STDMETHODCALLTYPE Next(ULONG Count, VARIANT* Out, ULONG* Fetched) override
	{
		if (GetCurrentThreadId() != Thread_)
			return RPC_E_WRONG_THREAD;
		if ((Count && !Out) || (Count > 1 && !Fetched))
			return E_POINTER;
		if (Fetched)
			*Fetched = 0;
		ULONG Done = 0;
		while (Done < Count && Index_ < Items_.size())
		{
			VariantInit(&Out[Done]);
			Out[Done].vt = VT_DISPATCH;
			Out[Done].pdispVal = Items_[Index_++].Get();
			Out[Done].pdispVal->AddRef();
			++Done;
		}
		if (Fetched)
			*Fetched = Done;
		return Done == Count ? S_OK : S_FALSE;
	}

	HRESULT STDMETHODCALLTYPE Skip(ULONG Count) override
	{
		if (GetCurrentThreadId() != Thread_)
			return RPC_E_WRONG_THREAD;
		const auto Skipped = (std::min)(static_cast<std::size_t>(Count), Items_.size() - Index_);
		Index_ += static_cast<ULONG>(Skipped);
		return Skipped == Count ? S_OK : S_FALSE;
	}

	HRESULT STDMETHODCALLTYPE Reset() override
	{
		if (GetCurrentThreadId() != Thread_)
			return RPC_E_WRONG_THREAD;
		Index_ = 0;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE Clone(IEnumVARIANT** Out) override
	{
		if (!Out)
			return E_POINTER;
		*Out = nullptr;
		if (GetCurrentThreadId() != Thread_)
			return RPC_E_WRONG_THREAD;
		try
		{
			*Out = new TSelectionEnumerator(Items_, Index_);
			return S_OK;
		}
		catch (const std::bad_alloc&)
		{
			return E_OUTOFMEMORY;
		}
	}

private:
	std::atomic<ULONG> References_{ 1 };
	std::vector<ComPtr<IDispatch>> Items_;
	ULONG Index_ = 0;
	const DWORD Thread_ = GetCurrentThreadId();
};
