int ScopeFailures()
{
	Run("host scopes across runtime and package control failures",
		[]
		{
			using namespace CallbackScopeFixture;
			auto Profile = Load({ dcl_package_derived, dcl_meter_package_test });
			const auto Address = GetProcAddress(Profile.GetPackages()[1].Module, "DclPackageScopePaint");
			CHECK(Address);
			using TConfigure = void(__cdecl*)(TCustomControl&, TPaint, std::uint64_t);
			const auto Configure = std::bit_cast<TConfigure>(Address);
			std::uint64_t Sequence = 0;
			for (const bool Package : { false, true })
				for (const auto Mode : { TPaint::Callback, TPaint::Projection, TPaint::Handoff })
				{
					++Sequence;
					TUiContext Ui;
					TApplication App(Ui);
					TNativeCallbackScope Callbacks;
					Callbacks.Enter(App);
					auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
					Root->Visible = false;
					TComponentPtr<TComponent> Object = Package
						? Profile.GetComponents()->GetRegistry().Create("TDerivedPackageMeter", TConstructionContext(Ui))
						: RuntimeControl(TConstructionContext(Ui), Mode, Sequence);
					auto& Control = dynamic_cast<TCustomControl&>(*Object);
					if (Package)
						Configure(Control, Mode, Sequence);
					Control.Parent = Root.get();
					Control.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 24 });
					Root->Realize();
					TImageBitmap Image(80, 24);
					unsigned Handoffs = 0;
					Detail::TDialogHandoffScope Handoff(
						*Root,
						[](void* Value) noexcept
						{
							++*static_cast<unsigned*>(Value);
						},
						&Handoffs);
					if (Mode == TPaint::Handoff)
						Detail::TFormTestAccess::BeforeModalLoop(
							[](TForm& Dialog)
							{
								Dialog.FinishModal(TModalResult::Accepted);
							});
					const auto CheckFailure = [&](std::exception_ptr Error, const char* Stage)
					{
						if (!Error)
							std::fprintf(stderr, "SCOPE_CAPTURE stage=%s nonnull=0 sequence=%llu\n", Stage, Sequence);
						CHECK(Error);
						if (!Error)
							return;
						try
						{
							std::rethrow_exception(Error);
						}
						catch (const TFailure& E)
						{
							const auto Origin = Package ? TOrigin::Package : TOrigin::Runtime;
							const auto Message = Mode == TPaint::Projection ? "scope projection failure" : "scope paint failure";
							const bool Exact = typeid(E) == typeid(TFailure), Token = E.Sequence == Sequence,
									   Source = E.Control == &Control && E.Origin == Origin, Kind = E.Mode == Mode,
									   Text = std::string_view(E.what()) == Message;
							if (!Exact || !Token || !Source || !Kind || !Text)
								std::fprintf(stderr,
									"SCOPE_CAPTURE stage=%s type=%s sequence=%llu expected=%llu origin=%u expected_origin=%u control=%p expected_control=%p mode=%u expected_mode=%u what=%s\n",
									Stage, typeid(E).name(), E.Sequence, Sequence, static_cast<unsigned>(E.Origin), static_cast<unsigned>(Origin),
									static_cast<const void*>(E.Control), static_cast<const void*>(&Control), static_cast<unsigned>(E.Mode),
									static_cast<unsigned>(Mode), E.what());
							CHECK(Exact);
							CHECK(Token);
							CHECK(Source);
							CHECK(Kind);
							CHECK(Text);
						}
						catch (const std::exception& E)
						{
							std::fprintf(stderr, "SCOPE_CAPTURE stage=%s wrong_type=%s what=%s\n", Stage, typeid(E).name(), E.what());
							CHECK(false);
						}
						catch (...)
						{
							std::fprintf(stderr, "SCOPE_CAPTURE stage=%s nonstandard_exception=1\n", Stage);
							CHECK(false);
						}
					};
					std::exception_ptr Error;
					{
						Detail::TApplicationFailureScope Application;
						Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Adornments);
						Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
						try
						{
							Detail::CallbackSendMessage(Control.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
						}
						catch (...)
						{
							Error = std::current_exception();
							CheckFailure(Error, "synchronous");
						}
						CHECK(Error);
						CheckFailure(Detail::TApplicationFailureScope::CurrentError(), "application");
						CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
						CHECK(Control.HandleAllocated());
						CHECK(Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::CommandViews) ==
							(Mode == TPaint::Projection ? TDeferredFailureSource::Layout : TDeferredFailureSource::Adornments));
						// Consumption is once; a second native check must not rethrow.
						Detail::TCallbackFailureScope::Check();
						{
							Detail::TCallbackLoopBarrier Barrier;
							CHECK(!Detail::TApplicationFailureScope::CurrentError());
							CHECK(!Detail::TCallbackFailureScope::HasCaller());
							CHECK(Detail::TProjectionFailureScope::CurrentSource(TDeferredFailureSource::CommandViews) ==
								TDeferredFailureSource::CommandViews);
						}
						CheckFailure(Detail::TApplicationFailureScope::CurrentError(), "after-barrier");
					}
					CHECK(!Detail::TApplicationFailureScope::CurrentError());
					CHECK(Handoffs == (Mode == TPaint::Handoff ? 1u : 0u));
					if (Mode == TPaint::Handoff)
					{
						CHECK(Handoff.Entered());
						Detail::TDialogHandoffScope::Enter(*Root);
						CHECK(Handoffs == 1);
						CHECK(IsWindowEnabled(Root->GetHandle()));
						CHECK(Detail::TFormTestAccess::Counts(*Root).ModalFrames == 0);
					}
					std::printf("SCOPE_FAILURE_MODULE package=%u mode=%u handoffs=%u\n", Package ? 1u : 0u, static_cast<unsigned>(Mode), Handoffs);
				}
		});
	return Failures ? 1 : 0;
}
