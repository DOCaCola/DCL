#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_tree.hpp>
#include <commctrl.h>

namespace Dcl::Detail
{
	struct TNativeAccessibleSource;

	struct TTreeAccessibilityAccess
	{
		static void EditLabel(TTreeView&, TComponentRef<TTreeNode>, std::wstring_view);
		static TAccessiblePartId Part(const TTreeNode&);
		static HTREEITEM Item(const TTreeNode&);
		static TComponentRef<TTreeNode> Node(const TTreeView&, HTREEITEM);
		static std::uint64_t Revision(const TTreeView&);
		static void Activate(TTreeView&, TComponentRef<TTreeNode>, const TNativeAccessibleSource* = nullptr);
	};
}
