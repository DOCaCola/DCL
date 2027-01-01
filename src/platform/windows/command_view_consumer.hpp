#pragma once
#include <dcl/windows_actions.hpp>
#include <memory>
#include <vector>

namespace Dcl::Detail
{
	inline bool ActionWillUncheck(std::span<const TComponentRef<TAction>> Peers, const TComponentRef<TAction>& Action)
	{
		for (const auto& Peer : Peers)
			if (Peer.GetIdentity() == Action.GetIdentity())
				return true;
		return false;
	}

	struct TActionViewValue
	{
		TComponentRef<TAction> Action;
		TComponentRef<TActionList> List;
		int Index;
		bool Checked, Available;

		explicit TActionViewValue(TComponentRef<TAction> A)
			: Action(A)
			, Index(A ? A.Get()->GetImageIndex() : -1)
			, Checked(A && A.Get()->GetChecked())
			, Available(static_cast<bool>(A))
		{
			if (A)
				List = A.Get()->GetActionList();
		}

		bool Current() const
		{
			return static_cast<bool>(Action) == Available &&
				(!Action ||
					(Action.Get()->GetActionList().Get() == List.Get() && Action.Get()->GetImageIndex() == Index &&
						Action.Get()->GetChecked() == Checked));
		}
	};
	struct TFormCommands;
	struct TPreparedCommandInvalidation;
	enum class TCommandViewStage
	{
		Compound,
		Single
	};
	enum class TCommandViewProjection
	{
		Runtime,
		Design,
		Prepared
	};

	struct TCommandViewValues
	{
		std::uint64_t Generation = 0, Meaning = 0;
		HWND Window = nullptr;
		std::uint64_t Native = 0;
		bool operator==(const TCommandViewValues&) const = default;
	};
	struct TActionConsumerLink;

	struct TCommandViewConsumer
	{
		TCommandViewStage Stage = TCommandViewStage::Single;
		std::uint64_t RegistrationOrder = 0;
		TActionConsumerLink* ActionLinks = nullptr;
		virtual ~TCommandViewConsumer() = default;
		virtual TControl* CommandControl() const noexcept = 0;
		virtual bool UsesAction(TComponentId) const = 0;
		virtual bool RelatedCommands(const std::shared_ptr<TFormCommands>&) const = 0;

		virtual TActionList* ManagedActionList() const
		{
			return nullptr;
		}

		virtual void SourceChanged(TComponent&) noexcept
		{
		}

		virtual void ValidateActionList(const std::shared_ptr<TFormCommands>&, TActionList*) const = 0;
		virtual void ValidateActionValue(TAction&, int, bool, std::span<const TComponentRef<TAction>>) const = 0;
		virtual TCommandViewValues CommandValues() const = 0;

		virtual TCommandViewValues ActionClaim() const
		{
			return { CommandValues().Generation };
		}

		virtual const char* PreparationFailure() const noexcept = 0;
		virtual void ReserveCommand(const TPreparedCommandInvalidation&) = 0;
		virtual void PrepareCommandRetirement(const TPreparedCommandInvalidation&) = 0;
		virtual void InvalidateCommand(const TPreparedCommandInvalidation&, bool) = 0;
		virtual bool HasCommandProjection(const std::shared_ptr<TFormCommands>&) const = 0;
		virtual void ProjectCommand(const std::shared_ptr<TFormCommands>&, TCommandViewProjection) = 0;
		virtual void RetireCommandProjection(const TPreparedCommandInvalidation* Plan = nullptr) noexcept = 0;
	};

	using TCommandViewSnapshot = std::vector<std::weak_ptr<TCommandViewConsumer>>;

	struct TCommandViewClaim
	{
		std::weak_ptr<TCommandViewConsumer> Owner;
		TCommandViewValues Values;
		const char* Failure;

		bool Current() const
		{
			const auto Live = Owner.lock();
			return Live && Live->CommandControl() && Live->CommandValues() == Values;
		}
	};
}
