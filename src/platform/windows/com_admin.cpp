#include <dcl/windows_com_admin.hpp>
#include <system_error>

namespace Dcl
{
	namespace
	{
		using Microsoft::WRL::ComPtr;

		void CheckCatalog(HRESULT Status, const char* Operation)
		{
			if (FAILED(Status))
				throw std::system_error(Status, std::system_category(), Operation);
		}

		struct TBstr
		{
			BSTR Value;

			explicit TBstr(std::wstring_view Text)
			{
				if (Text.size() > UINT_MAX)
					throw std::length_error("Catalog string exceeds the BSTR limit.");
				Value = SysAllocStringLen(Text.data(), static_cast<UINT>(Text.size()));
				if (!Value)
					throw std::bad_alloc();
			}

			~TBstr()
			{
				SysFreeString(Value);
			}
		};

		template<class T>
		ComPtr<T> CatalogInterface(IDispatch* Result)
		{
			ComPtr<T> Value;
			CheckCatalog(Result->QueryInterface(IID_PPV_ARGS(&Value)), "Query catalog interface");
			return Value;
		}

		ComPtr<ICOMAdminCatalog> LocalCatalog(TUiContext& Ui)
		{
			Detail::EnsureOle(Ui);
			ComPtr<ICOMAdminCatalog> Catalog;
			CheckCatalog(CoCreateInstance(__uuidof(COMAdminCatalog), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Catalog)),
				"Open COM+ administration catalog");
			return Catalog;
		}
	} // namespace

	TCatalogValue::TCatalogValue() noexcept = default;

	TCatalogValue::TCatalogValue(const VARIANT& V)
	{
		CheckCatalog(VariantCopyInd(&Value_, &V), "Copy COM+ property value");
	}

	TCatalogValue::TCatalogValue(std::wstring_view Text)
	{
		TBstr String(Text);
		Value_.vt = VT_BSTR;
		Value_.bstrVal = std::exchange(String.Value, nullptr);
	}

	TCatalogValue::TCatalogValue(const TCatalogValue& Other)
		: TCatalogValue(Other.Value_)
	{
	}

	TCatalogValue::TCatalogValue(TCatalogValue&& Other) noexcept
		: Value_(std::exchange(Other.Value_, VARIANT{}))
	{
	}

	TCatalogValue& TCatalogValue::operator=(TCatalogValue Other)
	{
		std::swap(Value_, Other.Value_);
		return *this;
	}

	TCatalogValue::~TCatalogValue()
	{
		VariantClear(&Value_);
	}

	std::wstring TCatalogValue::AsString() const
	{
		TCatalogValue Text;
		CheckCatalog(VariantChangeType(&Text.Value_, &Value_, 0, VT_BSTR), "Read catalog value as text");
		return Text.Value_.bstrVal ? std::wstring(Text.Value_.bstrVal, SysStringLen(Text.Value_.bstrVal)) : std::wstring{};
	}

	TCatalogValue TCatalogObject::GetName() const
	{
		TCatalogValue V;
		CheckCatalog(Native_->get_Name(&V.Value_), "Get catalog object name");
		return V;
	}

	TCatalogValue TCatalogObject::GetKey() const
	{
		TCatalogValue V;
		CheckCatalog(Native_->get_Key(&V.Value_), "Get catalog object key");
		return V;
	}

	TCatalogValue TCatalogObject::GetValue(std::wstring_view Property) const
	{
		TCatalogValue V;
		CheckCatalog(Native_->get_Value(TBstr(Property).Value, &V.Value_), "Read catalog object property");
		return V;
	}

	void TCatalogObject::SetValue(std::wstring_view Property, const TCatalogValue& V)
	{
		CheckCatalog(Native_->put_Value(TBstr(Property).Value, V.Value_), "Assign catalog object property");
	}

	bool TCatalogObject::IsPropertyReadOnly(std::wstring_view Property) const
	{
		VARIANT_BOOL V{};
		CheckCatalog(Native_->IsPropertyReadOnly(TBstr(Property).Value, &V), "Check catalog read-only property");
		return V != VARIANT_FALSE;
	}

	bool TCatalogObject::IsPropertyWriteOnly(std::wstring_view Property) const
	{
		VARIANT_BOOL V{};
		CheckCatalog(Native_->IsPropertyWriteOnly(TBstr(Property).Value, &V), "Check catalog write-only property");
		return V != VARIANT_FALSE;
	}

	std::wstring TCatalogCollection::GetName() const
	{
		TCatalogValue V;
		CheckCatalog(Native_->get_Name(&V.Value_), "Get catalog collection name");
		return V.AsString();
	}

	long TCatalogCollection::GetCount() const
	{
		long V{};
		CheckCatalog(Native_->get_Count(&V), "Get catalog collection count");
		return V;
	}

	TCatalogObject TCatalogCollection::GetItem(long Index) const
	{
		ComPtr<IDispatch> V;
		CheckCatalog(Native_->get_Item(Index, &V), "Get catalog object");
		return TCatalogObject(CatalogInterface<ICatalogObject>(V.Get()));
	}

	TCatalogCollection TCatalogCollection::GetCollection(std::wstring_view Name, const TCatalogValue& Key) const
	{
		ComPtr<IDispatch> V;
		CheckCatalog(Native_->GetCollection(TBstr(Name).Value, Key.Value_, &V), "Get related catalog collection");
		return TCatalogCollection(CatalogInterface<ICatalogCollection>(V.Get()));
	}

	void TCatalogCollection::Populate()
	{
		CheckCatalog(Native_->Populate(), "Populate catalog collection");
	}

	TCatalogObject TCatalogCollection::Add()
	{
		ComPtr<IDispatch> V;
		CheckCatalog(Native_->Add(&V), "Add catalog object");
		return TCatalogObject(CatalogInterface<ICatalogObject>(V.Get()));
	}

	void TCatalogCollection::Remove(long Index)
	{
		CheckCatalog(Native_->Remove(Index), "Remove catalog object");
	}

	long TCatalogCollection::SaveChanges()
	{
		long Changes{};
		CheckCatalog(Native_->SaveChanges(&Changes), "Save catalog changes");
		return Changes;
	}

	TCOMAdminCatalog::TCOMAdminCatalog(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	TCOMAdminCatalog::~TCOMAdminCatalog() noexcept = default;

	const TClassIdentity& TCOMAdminCatalog::StaticIdentity()
	{
		static const TClassIdentity Id("TCOMAdminCatalog", &TComponent::StaticIdentity());
		return Id;
	}

	const TClassDescriptor& TCOMAdminCatalog::StaticClass()
	{
		static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {}, {}, TClassConstruction::Concrete);
		return Type;
	}

	const TClassIdentity& TCOMAdminCatalog::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	TCatalogCollection TCOMAdminCatalog::Connect(std::wstring_view ServerName)
	{
		CheckMutable();
		auto Next = LocalCatalog(GetContext());
		ComPtr<IDispatch> Root;
		CheckCatalog(Next->Connect(TBstr(ServerName).Value, &Root), "Connect to COM+ catalog server");
		auto Result = TCatalogCollection(CatalogInterface<ICatalogCollection>(Root.Get()));
		Catalog_ = std::move(Next);
		return Result;
	}

	TCatalogCollection TCOMAdminCatalog::GetCollection(std::wstring_view CollectionName)
	{
		CheckMutable();
		if (!Catalog_)
			Catalog_ = LocalCatalog(GetContext());
		ComPtr<IDispatch> V;
		CheckCatalog(Catalog_->GetCollection(TBstr(CollectionName).Value, &V), "Get top-level catalog collection");
		return TCatalogCollection(CatalogInterface<ICatalogCollection>(V.Get()));
	}
} // namespace Dcl
