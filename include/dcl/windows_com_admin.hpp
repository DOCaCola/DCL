#pragma once
#include <dcl/windows.hpp>
#include <comadmin.h>
#include <wrl/client.h>

namespace Dcl
{
	class TCatalogValue
	{
	public:
		DCL_API TCatalogValue() noexcept;
		DCL_API explicit TCatalogValue(const VARIANT&);
		DCL_API explicit TCatalogValue(std::wstring_view);
		DCL_API TCatalogValue(const TCatalogValue&);
		DCL_API TCatalogValue(TCatalogValue&&) noexcept;
		DCL_API TCatalogValue& operator=(TCatalogValue);
		DCL_API ~TCatalogValue();

		const VARIANT& GetVariant() const noexcept
		{
			return Value_;
		}

		DCL_API std::wstring AsString() const;

	private:
		friend class TCatalogObject;
		friend class TCatalogCollection;
		VARIANT Value_{};
	};

	class TCatalogObject
	{
	public:
		DCL_API TCatalogValue GetName() const;
		DCL_API TCatalogValue GetKey() const;
		DCL_API TCatalogValue GetValue(std::wstring_view Property) const;
		DCL_API void SetValue(std::wstring_view Property, const TCatalogValue&);
		DCL_API bool IsPropertyReadOnly(std::wstring_view Property) const;
		DCL_API bool IsPropertyWriteOnly(std::wstring_view Property) const;
		__declspec(property(get = GetName)) TCatalogValue Name;
		__declspec(property(get = GetKey)) TCatalogValue Key;
		__declspec(property(get = GetValue, put = SetValue)) TCatalogValue Value[];

	private:
		friend class TCatalogCollection;

		explicit TCatalogObject(Microsoft::WRL::ComPtr<ICatalogObject> Native)
			: Native_(std::move(Native))
		{
		}

		Microsoft::WRL::ComPtr<ICatalogObject> Native_;
	};

	class TCatalogCollection
	{
	public:
		DCL_API std::wstring GetName() const;
		DCL_API long GetCount() const;
		DCL_API TCatalogObject GetItem(long Index) const;
		DCL_API TCatalogCollection GetCollection(std::wstring_view Name, const TCatalogValue& ObjectKey) const;
		DCL_API void Populate();
		DCL_API TCatalogObject Add();
		DCL_API void Remove(long Index);
		DCL_API long SaveChanges();
		__declspec(property(get = GetName)) std::wstring Name;
		__declspec(property(get = GetCount)) long Count;
		__declspec(property(get = GetItem)) TCatalogObject Items[];

	private:
		friend class TCOMAdminCatalog;

		explicit TCatalogCollection(Microsoft::WRL::ComPtr<ICatalogCollection> Native)
			: Native_(std::move(Native))
		{
		}

		Microsoft::WRL::ComPtr<ICatalogCollection> Native_;
	};

	class TCOMAdminCatalog final : public TComponent
	{
	public:
		DCL_API explicit TCOMAdminCatalog(TConstructionKey);
		using TIdentityClass = TCOMAdminCatalog;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TCatalogCollection Connect(std::wstring_view ServerName);
		DCL_API TCatalogCollection GetCollection(std::wstring_view Name);

	protected:
		DCL_API ~TCOMAdminCatalog() noexcept override;

	private:
		Microsoft::WRL::ComPtr<ICOMAdminCatalog> Catalog_;
	};
} // namespace Dcl
