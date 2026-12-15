#pragma once
#include <array>
#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace benchmark_process
{
    inline std::filesystem::path executable_path()
    {
#if defined(_WIN32)
        std::wstring path(32768, L'\0');
        const auto size{ GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())) };
        if (size == 0 or size >= path.size())
            throw std::runtime_error{ "Cannot resolve benchmark executable path." };
        path.resize(size);
        return path;
#elif defined(__linux__)
        return std::filesystem::read_symlink("/proc/self/exe");
#endif
    }

    inline void run(std::filesystem::path const& executable, std::size_t index,
        std::string_view mode, std::filesystem::path const& result)
    {
#if defined(_WIN32)
        auto command{ L"\"" + executable.native() + L"\" --sample " + std::to_wstring(index) +
            L" " + std::wstring(mode.begin(), mode.end()) + L" \"" + result.native() + L"\"" };
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (not CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                0, nullptr, nullptr, &startup, &process))
            throw std::system_error{ static_cast<int>(GetLastError()), std::system_category(), "CreateProcessW" };
        CloseHandle(process.hThread);
        const auto waited{ WaitForSingleObject(process.hProcess, INFINITE) };
        DWORD status{};
        const bool succeeded{ waited == WAIT_OBJECT_0 and GetExitCodeProcess(process.hProcess, &status) };
        CloseHandle(process.hProcess);
        if (not succeeded or status != 0)
            throw std::runtime_error{ "Benchmark child process failed." };
#elif defined(__linux__)
        std::array arguments{ executable.string(), std::string{"--sample"},
            std::to_string(index), std::string{mode}, result.string() };
        std::array<char*, 6> argv{};
        for (std::size_t i{}; i < arguments.size(); ++i)
            argv[i] = arguments[i].data();
        pid_t child{};
        if (const auto error{ posix_spawn(&child, executable.c_str(), nullptr, nullptr, argv.data(), environ) }; error != 0)
            throw std::system_error{ error, std::generic_category(), "posix_spawn" };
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
