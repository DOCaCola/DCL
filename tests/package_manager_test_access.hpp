#pragma once
#include "../designer/app/package_manager.hpp"
#include "../designer/app/shell.hpp"

namespace DclDesigner
{
	struct TPackageManagerTestAccess
	{
		static void Opened(TDesignerShell& S, void (*Actor)(TPackageManager&))
		{
			S.PackageManagerOpened_ = Actor;
		}

		static void Opened(TPackageManager& M, void (*Actor)(TPackageManager&))
		{
			M.Opened_ = Actor;
		}

		static const auto& Draft(TPackageManager& M)
		{
			return M.Draft_;
		}

		static void Add(TPackageManager& M, const std::filesystem::path& P)
		{
			M.Add(P);
		}

		static Dcl::TListView& Rows(TPackageManager& M)
		{
			return *M.Rows_;
		}

		static Dcl::TToolBar& Tools(TPackageManager& M)
		{
			return *M.Tools_;
		}

		static std::wstring_view Status(TPackageManager& M)
		{
			return M.Summary_->GetCaption();
		}

		static std::exception_ptr Error(TPackageManager& M)
		{
			return M.OperationError_;
		}
	};
}
