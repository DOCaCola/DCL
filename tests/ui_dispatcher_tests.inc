void UiDispatcher()
{
	bool DroppedRan = false;
	std::weak_ptr<int> PendingCapture;
	auto Dispatcher = [&]
	{
		TUiContext Ui;
		auto Dispatch = Ui.GetDispatcher();
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Create<TApplicationProperties>().ShowMainForm = false;
		auto& Events = Root->Create<TApplicationEvents>();
		auto Dialog = RetirementDialog(Ui, *Root);
		const TComponentRef<TForm> Owner(*Root);
		auto Temporary = MakeComponent<TComponent>(TConstructionContext(Ui));
		CHECK(Dispatch.Queue(TComponentRef<TComponent>(*Temporary),
			[&]
			{
				DroppedRan = true;
			}));
		Temporary.reset();

		std::array<int, 2> Delivered{};
		std::array<bool, 2> Accepted{ true, true };
		const auto Produce = [&](size_t Producer)
		{
			for (int I = 0; I < 32; ++I)
			{
				if (!Dispatch.Queue(Owner,
						[&, Producer, I]
						{
							CHECK(Ui.IsCurrentThread() && Delivered[Producer] == I);
							++Delivered[Producer];
						}))
					Accepted[Producer] = false;
			}
		};
		{
			std::jthread First(Produce, 0);
			std::jthread Second(Produce, 1);
		}
		CHECK(Accepted[0] && Accepted[1] && Delivered[0] == 0 && Delivered[1] == 0);
		// Ordinary native message dispatch also delivers the context wake.
		MSG Message{};
		while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			DispatchMessageW(&Message);
		CHECK(Delivered[0] == 32 && Delivered[1] == 32 && !DroppedRan);

		std::string Order;
		std::exception_ptr Observed;
		Events.GetOnException().BindRuntime(Events,
			[&](TComponent&, const std::exception_ptr& E)
			{
				Observed = E;
			});
		Events.GetOnModalBegin().BindRuntime(Events,
			[&](TComponent&)
			{
				// Ends the hidden loop even if a regression loses its continuation wake.
				CHECK(PostMessageW(Dialog->GetHandle(), WM_CLOSE, 0, 0));
			});
		CHECK(Dispatch.Queue(
			[&]
			{
				Order += 'A';
				CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Accepted);
				Order += 'C';
				throw std::runtime_error("queued callback");
			}));
		CHECK(Dispatch.Queue(
			[&]
			{
				Order += 'B';
				Dialog->FinishModal(TModalResult::Accepted);
			}));
		CHECK(App.Run(*Root) == 1 && Order == "ABC");
		CHECK(Observed && Observed == App.GetLastException());
		try
		{
			std::rethrow_exception(Observed);
		}
		catch (const std::runtime_error& E)
		{
			CHECK(std::string_view(E.what()) == "queued callback");
		}

		auto Capture = std::make_shared<int>(0);
		PendingCapture = Capture;
		CHECK(Dispatch.Queue(
			[&, Capture]
			{
				DroppedRan = true;
			}));
		return Dispatch;
	}();
	bool Accepted = true;
	std::thread Worker(
		[Dispatcher, &Accepted]
		{
			Accepted = Dispatcher.Queue([] {});
		});
	Worker.join();
	CHECK(!Accepted && !DroppedRan && PendingCapture.expired());
}
