#pragma once
#include <dcl/events.hpp>
#include <dcl/string_list.hpp>
#include <optional>
#include <cstddef>
#include <span>

namespace Dcl
{
	namespace Detail
	{
		struct TAsyncProcessState;
	}

	enum class TProcessOutputCapture
	{
		None = 0,
		StandardOutput = 1,
		StandardError = 2,
		Separate = 3,
		Merged = 4
	};
	enum class TProcessOutputStream
	{
		StandardOutput,
		StandardError
	};

	class TAsyncProcess final : public TComponent
	{
	public:
		DCL_API explicit TAsyncProcess(TConstructionKey Key);
		using TIdentityClass = TAsyncProcess;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::wstring_view GetExecutable() const;
		DCL_API void SetExecutable(std::wstring_view Value);
		DCL_API TStringList GetArguments() const;
		DCL_API void SetArguments(const TStringList& Value);
		DCL_API std::wstring_view GetWorkingDirectory() const;
		DCL_API void SetWorkingDirectory(std::wstring_view Value);
		DCL_API TProcessOutputCapture GetOutputCapture() const;
		DCL_API void SetOutputCapture(TProcessOutputCapture Value);
		DCL_API std::size_t GetNumBytesAvailable(TProcessOutputStream Stream) const;
		DCL_API std::size_t ReadAvailable(TProcessOutputStream Stream, std::span<std::byte> Destination);
		DCL_API TEvent<>& GetOnReadData() noexcept;
		__declspec(property(get = GetOutputCapture, put = SetOutputCapture)) TProcessOutputCapture OutputCapture;
		DCL_API bool GetRunning() const;
		DCL_API std::optional<std::uint32_t> GetExitCode() const;
		DCL_API TEvent<>& GetOnTerminate() noexcept;
		DCL_API void Execute();
		DCL_API void Cancel();
		DCL_API bool GetPipeInput() const;
		DCL_API void SetPipeInput(bool);
		DCL_API void WriteInput(std::span<const std::byte> Bytes);
		DCL_API void CloseInput();
		__declspec(property(get = GetPipeInput, put = SetPipeInput)) bool PipeInput;
		__declspec(property(get = GetExecutable, put = SetExecutable)) std::wstring_view Executable;
		__declspec(property(get = GetArguments, put = SetArguments)) TStringList Arguments;
		__declspec(property(get = GetWorkingDirectory, put = SetWorkingDirectory)) std::wstring_view WorkingDirectory;
		__declspec(property(get = GetRunning)) bool Running;
		__declspec(property(get = GetExitCode)) std::optional<std::uint32_t> ExitCode;

	protected:
		DCL_API ~TAsyncProcess() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TAsyncProcessState;
		std::unique_ptr<Detail::TAsyncProcessState> State_;
	};
} // namespace Dcl
