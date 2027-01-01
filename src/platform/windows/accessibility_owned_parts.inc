template<class TParts>
class TOwnedPartAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TOwnedPartAdapter(std::shared_ptr<TParts> P)
		: Parts(std::move(P))
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& S) const override
	{
		return Parts->List && TNativeAccessibleSourceAdapter::Current(S) && (!S.RootPart || Parts->Find(S.RootPart));
	}

	bool LocalMember(const TNativeAccessiblePresentationSource& S, const TAccessibleReference& R) const override
	{
		return R.Owner.GetIdentity() == Parts->List.GetIdentity() && R.Part == S.RootPart;
	}

	TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource& S, const TAccessibleReference& R) const override
	{
		if (R.Owner.GetIdentity() != Parts->List.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(S, R);
		auto Root = S.FragmentRootSource();
		if (!Root || !Root->Current())
			throw std::out_of_range("Accessible control unavailable.");
		if (!R.Part)
			return { Root, 0 };
		Parts->Require(R.Part);
		return { TNativeAccessibilityAccess::ChildSource(*Root, R, R.Part, Root->Adapter), R.Part };
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& S, TAccessiblePartId Id, double X, double Y) const override
	{
		if (!Id && Parts->List)
		{
			auto& C = *Parts->List.Get();
			POINT P{ static_cast<LONG>(X), static_cast<LONG>(Y) };
			ScreenToClient(C.GetHandle(), &P);
			RECT Client{};
			GetClientRect(C.GetHandle(), &Client);
			if (PtInRect(&Client, P))
			{
				if (auto* Entry = Parts->Hit(P))
					return Resolve(S, Parts->Ref(*Entry));
			}
		}
		return TNativeAccessibleSourceAdapter::HitTarget(S, Id, X, Y);
	}

private:
	std::shared_ptr<TParts> Parts;
};
