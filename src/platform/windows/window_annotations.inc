namespace Detail
{
	std::shared_ptr<IAccPropServices> AcquireAnnotationServices()
	{
		thread_local std::weak_ptr<IAccPropServices> Shared;
		if (auto Services = Shared.lock())
			return Services;
		IAccPropServices* Raw = nullptr;
		const auto Result = CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Raw));
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), "Create accessibility annotation services");
		std::shared_ptr<IAccPropServices> Services(Raw,
			[](IAccPropServices* Value)
			{
				Value->Release();
			});
		Shared = Services;
		return Services;
	}

	namespace
	{
		constexpr DWORD ClientObjectId = static_cast<DWORD>(OBJID_CLIENT);
		// UI Automation publishes the GUID counterparts of its numeric property IDs for dynamic annotation.
		const std::array<MSAAPROPID, 8> WindowAnnotationProperties{ Name_Property_GUID, PROPID_ACC_NAME, FullDescription_Property_GUID,
			PROPID_ACC_DESCRIPTION, HelpText_Property_GUID, PROPID_ACC_HELP, IsControlElement_Property_GUID, IsContentElement_Property_GUID };
	}

	bool TNativeAccessibilityAccess::DelegatesToSystemProxy(const TWinControl& Control)
	{
		if (Control.Kind_ != TWinControl::TNativeKind::ListView)
			return false;
		const auto& List = static_cast<const TListView&>(Control);
		return List.GetOwnerData() && List.GetStyle() != TListViewStyle::Report;
	}

	void TNativeAccessibilityAccess::UseSystemProxy(TWinControl& Control)
	{
		if (Control.NativeState_->AnnotateSystemProxy)
			return;
		Control.NativeState_->AnnotateSystemProxy = true;
		UpdateAnnotations(Control);
	}

	void TNativeAccessibilityAccess::UpdateAnnotations(TControl& Control)
	{
		auto* Native = TControlAccess::Window(Control);
		if (!Native || !Native->Handle_)
			return;
		auto& State = *Native->NativeState_;
		if (!State.AnnotateSystemProxy)
			return;
		const auto& Authored = TAuthoredAccessibilityAccess::Read(Control);
		const auto* Name = std::get_if<TExplicitAccessibleText>(&Authored.Name);
		const auto* Description = std::get_if<TExplicitAccessibleText>(&Authored.Description);
		const auto Hint = Control.GetHint();
		const std::wstring Help(SplitHint(Hint).Short);
		const std::array<const std::wstring*, 3> Values{ Name ? &Name->Text : nullptr, Description ? &Description->Text : nullptr,
			Help.empty() ? nullptr : &Help };
		for (unsigned I = 0; I < WindowAnnotationProperties.size(); ++I)
		{
			const auto Bit = 1u << I;
			const auto& Property = WindowAnnotationProperties[I];
			const bool ViewProperty = I >= 2 * Values.size();
			const auto* Text = ViewProperty ? nullptr : Values[I / 2];
			if (Text || (ViewProperty && Authored.View != TAccessibleViewMembership::Content))
			{
				if (!State.Annotations)
					State.Annotations = AcquireAnnotationServices();
				VARIANT Value{};
				Value.vt = VT_BOOL;
				Value.boolVal = (I == 2 * Values.size() && Authored.View == TAccessibleViewMembership::Control) ? VARIANT_TRUE : VARIANT_FALSE;
				const auto Result = Text ? State.Annotations->SetHwndPropStr(Native->Handle_, ClientObjectId, CHILDID_SELF, Property, Text->c_str())
										 : State.Annotations->SetHwndProp(Native->Handle_, ClientObjectId, CHILDID_SELF, Property, Value);
				if (FAILED(Result))
					throw std::system_error(Result, std::system_category(), "Set control accessibility annotation");
				State.AnnotatedProperties |= Bit;
			}
			else if (State.AnnotatedProperties & Bit)
			{
				const auto Result = State.Annotations->ClearHwndProps(Native->Handle_, ClientObjectId, CHILDID_SELF, &Property, 1);
				if (FAILED(Result))
					throw std::system_error(Result, std::system_category(), "Clear control accessibility annotation");
				State.AnnotatedProperties &= ~Bit;
			}
		}
		if (!State.AnnotatedProperties)
			State.Annotations.reset();
	}

	void TNativeAccessibilityAccess::ClearAnnotations(TWinControl& Control, HWND Window)
	{
		auto& State = *Control.NativeState_;
		State.AnnotateSystemProxy = false;
		if (!State.AnnotatedProperties)
			return;
		std::array<MSAAPROPID, WindowAnnotationProperties.size()> Properties;
		int Count = 0;
		for (unsigned I = 0; I < WindowAnnotationProperties.size(); ++I)
			if (State.AnnotatedProperties & (1u << I))
				Properties[Count++] = WindowAnnotationProperties[I];
		const auto Result = State.Annotations->ClearHwndProps(Window, ClientObjectId, CHILDID_SELF, Properties.data(), Count);
		if (FAILED(Result))
			FatalNativeCleanup();
		State.AnnotatedProperties = 0;
		State.Annotations.reset();
	}
}
