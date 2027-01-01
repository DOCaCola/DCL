namespace Detail
{
	struct TImageState;

	struct TImageSubscriber
	{
		explicit TImageSubscriber(TComponent& Owner)
			: Self(Owner)
		{
		}

		TComponentRef<TComponent> Self;
		virtual void DetachImages(TImageList&) = 0;
	};

	// The only writer of the image list membership registries. Preparation records
	// changes against the live registries and reserves capacity for additions; the
	// noexcept Publish removes, adds and prunes in place, so a removal never allocates.
	struct TImageMembershipWrite
	{
		using TClient = std::variant<std::weak_ptr<TNativeControlOwner>, std::weak_ptr<TWidgetState>, std::weak_ptr<TTreeState>,
			std::weak_ptr<TListViewState>, TComponentRef<TActionList>, std::weak_ptr<TImageSubscriber>, TComponentRef<TTrayIcon>,
			TComponentRef<TTabControl>, TComponentRef<TButtonedEdit>, TComponentRef<TPageControl>, TComponentRef<TContextMenu>,
			TComponentRef<TMainMenu>, TComponentRef<TCategoryPanelGroup>, TComponentRef<TCoolBar>, TComponentRef<THeaderControl>,
			TComponentRef<TCustomButtonList>, TComponentRef<TComboBoxEx>, std::weak_ptr<TButtonContent>>;
		void Bind(const TClient&, std::span<const TComponentRef<TImageList>> Before, std::span<const TComponentRef<TImageList>> After);
		void Register(const std::shared_ptr<TWidgetState>& State, TComponentRef<TImageList> Value);
		bool Current() const;
		void Publish() noexcept;

	private:
		struct TChange
		{
			TComponentRef<TImageList> Images;
			std::shared_ptr<TImageState> State;
			std::uint64_t Revision = 0;
			TClient Client;
			bool Add = false;
		};

		struct TRegistration
		{
			std::shared_ptr<TWidgetState> State;
			TComponentRef<TImageList> Before, After;
		};
		template<class T>
		static std::vector<T>& Registry(TImageState&);

		// Changes of one control fit inline; transactions over many controls continue
		// in the overflow vector.
		template<class T, std::size_t N>
		struct TStaged
		{
			std::array<std::optional<T>, N> Inline;
			std::vector<T> Overflow;
			std::size_t Count = 0;

			T& operator[](std::size_t I)
			{
				return I < N ? *Inline[I] : Overflow[I - N];
			}

			const T& operator[](std::size_t I) const
			{
				return I < N ? *Inline[I] : Overflow[I - N];
			}

			void Append(T Value)
			{
				if (Count < N)
					Inline[Count].emplace(std::move(Value));
				else
					Overflow.push_back(std::move(Value));
				++Count;
			}
		};

		void Stage(TImageList& Images, TClient Client, bool Add);
		TStaged<TChange, 4> Changes;
		TStaged<TRegistration, 2> Registrations;
	};
}
