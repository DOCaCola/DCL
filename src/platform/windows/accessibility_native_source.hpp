#pragma once
#include <array>
#include <dcl/accessibility.hpp>
#include <dcl/windows.hpp>

namespace Dcl::Detail
{
	struct TNativeSession;
	struct TNativeAccessibleWindowLifetime;

	struct TNativeAccessibleOwnedWindow
	{
		DCL_API TNativeAccessibleOwnedWindow(HWND, bool Presented);
		const HWND Window;
		const std::shared_ptr<TNativeAccessibleWindowLifetime> Lifetime;
		std::uint64_t Revision = 0;
		bool Presented = false;
	};
	struct TNativeAccessiblePresentationSource;
	enum class TNativeAccessibleSourceKind
	{
		WindowRoot,
		Windowless,
		OwnedWindow,
		LogicalWindow
	};

	struct TNativeAccessibleProviderPolicy
	{
		bool NativeIdentity;
		bool FragmentRoot;
		bool NativeHandle;
		bool NativeFocusOwner;
		bool NativeTeardown;
		bool operator==(const TNativeAccessibleProviderPolicy&) const = default;
	};

	constexpr bool NativeAccessibleRootDomainKind(TNativeAccessibleSourceKind Kind)
	{
		return Kind == TNativeAccessibleSourceKind::WindowRoot || Kind == TNativeAccessibleSourceKind::LogicalWindow;
	}

	constexpr TNativeAccessibleProviderPolicy NativeAccessibleProviderPolicy(TNativeAccessibleSourceKind Kind)
	{
		return std::array{ TNativeAccessibleProviderPolicy{ true, true, true, true, true },
			TNativeAccessibleProviderPolicy{ false, false, false, false, false }, TNativeAccessibleProviderPolicy{ true, true, true, true, true },
			TNativeAccessibleProviderPolicy{ false, false, false, true, true } }[static_cast<std::size_t>(Kind)];
	}

	struct TNativeAccessiblePresentationReference
	{
		std::weak_ptr<const TNativeAccessiblePresentationSource> Source;
		TAccessiblePartId Part = 0;
	};

	struct TNativeChildAddress
	{
		TAccessiblePartId Container;
		long Id;
	};

	class TNativeAccessibleSourceAdapter
	{
	public:
		explicit TNativeAccessibleSourceAdapter(bool FocusOwned = false)
			: OwnsSetFocus(FocusOwned)
		{
		}

		const bool OwnsSetFocus;
		DCL_API virtual ~TNativeAccessibleSourceAdapter();
		DCL_API virtual bool Current(const TNativeAccessiblePresentationSource&) const;
		DCL_API virtual TAccessibleSnapshot Project(const TNativeAccessiblePresentationSource&, TAccessiblePartId, TAccessibleSnapshot) const;
		DCL_API virtual std::optional<TAccessibleReference> Parent(
			const TNativeAccessiblePresentationSource&, TAccessiblePartId, std::optional<TAccessibleReference>) const;
		DCL_API virtual bool FragmentMember(const TNativeAccessiblePresentationSource&, const TAccessibleReference&) const;

		// Native WinEvents address some children by an ID independent of the fragment tree.
		virtual std::optional<long> NativeChildCount(TAccessiblePartId) const
		{
			return {};
		}

		virtual TAccessibleLookup NativeChild(TAccessiblePartId, long) const
		{
			return {};
		}

		virtual std::optional<TNativeChildAddress> NativeChildAddress(TAccessiblePartId) const
		{
			return {};
		}

		TAccessibleLookup NavigateNativeChildren(TAccessiblePartId, long Direction) const;

		virtual TAccessibleLookup Sibling(TAccessiblePartId, bool /*Next*/) const
		{
			return {};
		}

		DCL_API virtual bool LocalMember(const TNativeAccessiblePresentationSource&, const TAccessibleReference&) const;
		DCL_API virtual TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource&, const TAccessibleReference&) const;
		DCL_API virtual std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource&, HWND) const;
		DCL_API virtual TAccessibleOperation SelectionOperation(TAccessibleOperation) const;
		DCL_API virtual TComponent& InputOwner(const TNativeAccessiblePresentationSource&) const;
		DCL_API virtual bool FocusAllowed(const TNativeAccessiblePresentationSource&, TAccessiblePartId) const;
		DCL_API virtual std::optional<TNativeAccessiblePresentationReference> FocusTarget(
			const TNativeAccessiblePresentationSource&, TAccessiblePartId) const;
		DCL_API virtual std::optional<TNativeAccessiblePresentationReference> HitTarget(
			const TNativeAccessiblePresentationSource&, TAccessiblePartId, double X, double Y) const;
		DCL_API virtual std::optional<TNativeAccessiblePresentationReference> GridTarget(
			const TNativeAccessiblePresentationSource&, TAccessiblePartId, int Row, int Column) const;
		DCL_API virtual void ValidateRequest(const TNativeAccessiblePresentationSource&, const TAccessibleRequest&) const;
		DCL_API virtual void Execute(const TNativeAccessiblePresentationSource&, const TAccessibleRequest&) const;
	};

	struct TNativeAccessibleSourceConfiguration
	{
		TComponentRef<TComponent> Owner;
		TAccessiblePartId RootPart = 0;
		std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter;

		struct TChild
		{
			TAccessibleReference Reference;
			TAccessiblePartId NativePart = 0;
			std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter;
		};

		std::vector<TChild> Children;
		TComponentRef<TWinControl> LogicalRoot;
		TNativeAccessibleSourceKind Kind = TNativeAccessibleSourceKind::WindowRoot;
	};

	struct TNativeAccessiblePresentationSource : std::enable_shared_from_this<TNativeAccessiblePresentationSource>
	{
		DCL_API TNativeAccessiblePresentationSource(TComponentRef<TComponent>, TWinControl&, HWND, std::uint64_t, TAccessiblePartId,
			TAccessiblePartId, TNativeAccessibleSourceKind, std::shared_ptr<const TNativeAccessibleSourceAdapter>,
			std::shared_ptr<TNativeAccessibleWindowLifetime>, std::weak_ptr<TNativeSession>, std::weak_ptr<const TNativeAccessiblePresentationSource>,
			std::optional<std::weak_ptr<const TNativeAccessiblePresentationSource>> LogicalRoot = {},
			std::shared_ptr<const TNativeAccessibleOwnedWindow> Owned = {});
		DCL_API ~TNativeAccessiblePresentationSource();
		DCL_API bool Current() const;
		DCL_API std::shared_ptr<const TNativeAccessiblePresentationSource> FragmentRootSource() const;
		DCL_API void Retire() const noexcept;
		TAccessibleSnapshot Project(TAccessiblePartId, TAccessibleSnapshot) const;
		TAccessiblePatternSet ProjectPatterns(TAccessiblePartId, TAccessiblePatternSet) const;
		TComponentRef<TComponent> Owner;
		TComponentRef<TWinControl> Input;
		const HWND Window;
		const std::uint64_t NativeGeneration;
		const TAccessiblePartId RootPart;
		const TAccessiblePartId NativePart;
		const TNativeAccessibleSourceKind Kind;
		const std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter;
		const std::shared_ptr<TNativeAccessibleWindowLifetime> WindowLifetime;
		const std::weak_ptr<TNativeSession> Session;
		const std::weak_ptr<const TNativeAccessiblePresentationSource> Anchor;
		const std::weak_ptr<const TNativeAccessiblePresentationSource> FragmentRoot;
		const std::shared_ptr<const TNativeAccessibleOwnedWindow> Owned;
		const std::uint64_t OwnedRevision;
		struct TState;
		std::unique_ptr<TState> State;
	};
}
