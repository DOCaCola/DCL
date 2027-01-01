#pragma once
#include <dcl/component_package_config.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_bars.hpp>
#include <array>

namespace Dcl::Detail
{
	enum class TProjectionContext;
}

namespace DclDesigner
{
	struct TPackageManagerTestAccess;

	class TPackageManager final : public Dcl::TForm
	{
	public:
		TPackageManager(Dcl::TConstructionKey, const std::filesystem::path&);
		Dcl::TModalResult Execute(Dcl::TForm&, int ShowCommand = SW_SHOWNORMAL);

	private:
		friend class TDesignerShell;
		friend struct TPackageManagerTestAccess;
		~TPackageManager() noexcept override = default;
		void Resize(Dcl::TPixelSize) override;
		void Publish(Dcl::TComponentPackageConfiguration, std::string, Dcl::Detail::TProjectionContext);
		void UpdateActions();
		void UpdateActions(Dcl::Detail::TProjectionContext);
		void Browse();
		void Add(const std::filesystem::path&);
		void Toggle();
		void Remove();
		void Save();
		void Refuse(std::exception_ptr);
		std::optional<std::size_t> Selected() const;
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		std::filesystem::path Path_;
		Dcl::TComponentPackageConfiguration Draft_;
		std::exception_ptr ReadError_, OperationError_;
		std::vector<std::exception_ptr> PreflightErrors_;
		Dcl::TListView* Rows_ = nullptr;
		Dcl::TToolBar* Tools_ = nullptr;
		Dcl::TImageList* CommandImages_ = nullptr;
		Dcl::TLabel* Summary_ = nullptr;
		Dcl::TButton *Save_ = nullptr, *Cancel_ = nullptr;
		Dcl::TFileOpenDialog* Browse_ = nullptr;
		Dcl::TTaskDialog* Message_ = nullptr;
		std::array<Dcl::TAction*, 3> Actions_{};
		bool Projecting_ = false, Executing_ = false;
		int ShowCommand_ = SW_SHOWNORMAL;
		void (*Opened_)(TPackageManager&) = nullptr;
		std::exception_ptr ActorError_;
	};
}
