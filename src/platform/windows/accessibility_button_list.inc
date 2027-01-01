struct TButtonListParts
{
	TComponentRef<TCustomButtonList> List;

	explicit TButtonListParts(TCustomButtonList& C)
		: List(C)
	{
	}

	std::unordered_map<TAccessiblePartId, TComponentRef<TComponent>> Index;

	template<class F>
	void Visit(const F& Visitor) const
	{
		if (!List)
			return;
		for (std::size_t I = 0; I < List.Get()->GetComponentCount(); ++I)
		{
			auto& E = List.Get()->GetComponent(I);
			Visitor(E);
			if (auto* C = List.Get()->IsHeader(E) ? static_cast<TButtonCategory*>(&E) : nullptr; C && !C->Collapsed)
			{
				for (std::size_t J = 0; J < C->GetComponentCount(); ++J)
					Visitor(C->GetComponent(J));
			}
		}
	}

	TComponent* Hit(POINT P) const
	{
		return List.Get()->EntryAt(P);
	}

	TComponent* Find(TAccessiblePartId Id)
	{
		if (!List)
			return nullptr;
		if (const auto It = Index.find(Id); It != Index.end())
		{
			auto* Entry = It->second.Get();
			if (!Entry)
				return nullptr;
			auto* Owner = Entry->GetOwner();
			if (Owner == List.Get())
				return Entry;
			return Owner && List.Get()->IsHeader(*Owner) && !static_cast<TButtonCategory*>(Owner)->Collapsed ? Entry : nullptr;
		}
		Index.clear();
		Visit(
			[&](TComponent& E)
			{
				Index.emplace(E.GetIdentity(), TComponentRef<TComponent>(E));
			});
		const auto It = Index.find(Id);
		return It != Index.end() ? It->second.Get() : nullptr;
	}

	TComponent& Require(TAccessiblePartId Id)
	{
		if (auto* E = Find(Id))
			return *E;
		throw std::out_of_range("Button list entry unavailable.");
	}

	TAccessibleReference Ref(TComponent& E) const
	{
		return { List, E.GetIdentity() };
	}
};

#include "accessibility_owned_parts.inc"

class TButtonListPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TButtonListPeer(TCustomButtonList& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::List, true, false)
		, Parts(std::make_shared<TButtonListParts>(C))
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Parts->List;
		Config.Adapter = std::make_shared<TOwnedPartAdapter<TButtonListParts>>(Parts);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (!Id)
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
			Patterns.Add(TAccessiblePattern::Selection);
			return Patterns;
		}
		const auto& E = Parts->Require(Id);
		return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke,
			Parts->List.Get()->IsHeader(E) ? TAccessiblePattern::ExpandCollapse : TAccessiblePattern::SelectionItem };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(0);
		auto& L = *Parts->List.Get();
		if (!Id)
		{
			return S;
		}
		auto& E = Parts->Require(Id);
		auto* B = L.IsHeader(E) ? nullptr : static_cast<TButtonItem*>(&E);
		S.Role = TAccessibleRole::ListItem;
		S.Focused = S.Focused && L.Focused_.Get() == &E;
		S.Selected = B && L.Selected_.Get() == B;
		if (B)
		{
			S.Name = B->EffectiveCaption();
			S.Enabled = S.Enabled && B->CanExecute();
		}
		else
		{
			auto& C = static_cast<TButtonCategory&>(E);
			S.Name = C.Caption;
			S.Expand = C.Collapsed ? TAccessibleExpandState::Collapsed : TAccessibleExpandState::Expanded;
		}
		auto R = L.GetEntryRect(E);
		RECT Client{}, Visible{};
		GetClientRect(L.GetHandle(), &Client);
		S.Offscreen = S.Offscreen || !IntersectRect(&Visible, &R, &Client);
		S.Bounds = {};
		if (!S.Offscreen)
		{
			MapWindowPoints(L.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Visible), 2);
			S.Bounds = { double(Visible.left), double(Visible.top), double(Visible.right - Visible.left), double(Visible.bottom - Visible.top) };
		}
		return S;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::Parent(0);
		Parts->Require(Id);
		return TAccessibleReference{ Parts->List, 0 };
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Parts->Require(Id);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		Parts->Visit(
			[&](TComponent& E)
			{
				Result.push_back(Parts->Ref(E));
			});
		return Result;
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
	{
		if (!Id)
			if (auto B = Parts->List.Get()->GetSelectedItem(); B && Parts->Find(B.GetIdentity()))
				return { Parts->Ref(*B.Get()) };
		return {};
	}

	void Execute(const TAccessibleRequest& R) override
	{
		if (!R.Part)
		{
			TWinControlAccessiblePeer::Execute(R);
			return;
		}
		auto& L = *Parts->List.Get();
		auto& E = Parts->Require(R.Part);
		if (!L.IsApplicationReady() || L.GetMode() != TCreationMode::Runtime || !L.GetEnabled())
			throw std::logic_error("Button list is unavailable.");
		if (R.Operation == TAccessibleOperation::Invoke)
		{
			L.Activate(E);
			return;
		}
		if (R.Operation == TAccessibleOperation::FocusInternal)
		{
			L.FocusEntry(E);
			return;
		}
		if (auto* B = L.IsHeader(E) ? nullptr : static_cast<TButtonItem*>(&E); B && B->CanExecute())
		{
			if (R.Operation == TAccessibleOperation::Select || R.Operation == TAccessibleOperation::AddToSelection)
			{
				L.Selected_ = TComponentRef<TButtonItem>(*B);
				L.FocusEntry(E);
				return;
			}
			if (R.Operation == TAccessibleOperation::RemoveFromSelection)
			{
				if (L.Selected_.Get() == B)
					L.Selected_ = {};
				L.Invalidate();
				return;
			}
		}
		if (L.IsHeader(E) && (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse))
		{
			static_cast<TButtonCategory&>(E).Collapsed = R.Operation == TAccessibleOperation::Collapse;
			return;
		}
		TWinControlAccessiblePeer::Execute(R);
	}

private:
	std::shared_ptr<TButtonListParts> Parts;
};
