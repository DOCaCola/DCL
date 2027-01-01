TComponentRef<TImageList> TActionList::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

void TActionList::SetImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TCommandAccess::SetListImages(*this, Value);
}
