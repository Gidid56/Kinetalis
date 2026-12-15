#pragma once
#include <array>
#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

#if defined(_WIN32)
#include <process.h>
#elif defined(__linux__)
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace benchmark_process
{
    // Launch the same executable and wait synchronously for its result.
    inline void run(std::filesystem::path const& executable, std::size_t index,
        std::string_view mode, std::filesystem::path const& result)
    {
#if defined(_WIN32)
        const auto program{ L"\"" + executable.native() + L"\"" };
        const auto sample{ std::to_wstring(index) };
        const std::wstring name{ mode.begin(), mode.end() };
        const auto output{ L"\"" + result.native() + L"\"" };
        const wchar_t* argv[]{ program.c_str(), L"--sample", sample.c_str(), name.c_str(), output.c_str(), nullptr };
        if (_wspawnvp(_P_WAIT, executable.c_str(), argv) != 0)
            throw std::runtime_error{ "Benchmark child process failed." };
#elif defined(__linux__)
        std::array arguments{ executable.string(), std::string{"--sample"},
            std::to_string(index), std::string{mode}, result.string() };
        char* argv[]{ arguments[0].data(), arguments[1].data(), arguments[2].data(),
            arguments[3].data(), arguments[4].data(), nullptr };
        pid_t child{};
        if (posix_spawnp(&child, executable.c_str(), nullptr, nullptr, argv, environ) != 0)
            throw std::runtime_error{ "Cannot start benchmark child process." };
        int status{};
        pid_t waited{};
        do
            waited = waitpid(child, &status, 0);
        while (waited == -1 and errno == EINTR);
        if (waited != child or not WIFEXITED(status) or WEXITSTATUS(status) != 0)
            throw std::runtime_error{ "Benchmark child process failed." };
#endif
    }
}
