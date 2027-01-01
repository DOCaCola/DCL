TModalPublicationRetrieval*& TModalPublicationRetrieval::Current() noexcept
{
	static thread_local TModalPublicationRetrieval* Value = nullptr;
	return Value;
}

TModalPublicationRetrieval::TModalPublicationRetrieval(TUiContext* Context, TKind Kind) noexcept
	: Previous_(Current())
	, Context_(Context)
	, Token_(Context ? TAccessibilityAccess::PublicationToken(*Context) : nullptr)
	, Kind_(Kind)
{
	if (Context_)
		Current() = this;
}

TModalPublicationRetrieval::~TModalPublicationRetrieval() noexcept
{
	if (!Context_)
		return;
	if (Current() != this || !Active_)
		std::terminate();
	Current() = Previous_;
}
#ifdef DCL_RUNTIME_INSTRUMENTED
TModalPublicationRetrieval::TObservation TModalPublicationRetrieval::Observe() noexcept
{
	const auto* Frame = Current();
	return Frame ? TObservation{ Frame->Kind_, Frame->Active_, Frame->Context_, Frame->Token_ } : TObservation{};
}
#endif
TModalPublicationCallback::TModalPublicationCallback(UINT Message) noexcept
{
	auto* Frame = TModalPublicationRetrieval::Current();
	if (!Frame || !Frame->Active_)
		return;
	Uncaught_ = std::uncaught_exceptions();
	Frame_ = Frame;
	Frame->Active_ = false;
	Complete_ = Message != WM_GETOBJECT && !TNativeAccessibilityAccess::InComCall() &&
		TAccessibilityAccess::PublicationToken(*Frame->Context_) == Frame->Token_;
}

TModalPublicationCallback::~TModalPublicationCallback() noexcept
{
	if (!Frame_)
		return;
	if (TModalPublicationRetrieval::Current() != Frame_ || Frame_->Active_)
		std::terminate();
	if (Complete_ && std::uncaught_exceptions() == Uncaught_)
	{
		if (TAccessibilityAccess::PublicationToken(*Frame_->Context_) != Frame_->Token_)
			std::terminate();
		TAccessibilityAccess::Checkpoint(*Frame_->Context_);
	}
	Frame_->Active_ = true;
}
