#pragma once

#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <memory>

namespace batch
{
    struct Options
    {
        std::filesystem::path results_directory{ "results" };
        std::size_t concurrency_count{ 16 };
        bool show_help{};
        bool show_version{};
    };

    int run(Options const&);
}

namespace batch::options
{
    [[nodiscard]] inline std::string_view next_value(
        std::span<char* const> const arguments,
        std::size_t& index,
        std::string_view const option)
    {
        if (++index == arguments.size())
            throw std::invalid_argument{ std::format("{} requires a value", option) };

        return arguments[index];
    }

    [[nodiscard]] inline std::size_t
    parse_positive_integer(std::string_view const value, std::string_view const option)
    {
        std::size_t result{};
        auto const end = value.data() + value.size();
        auto const [position, error] = std::from_chars(value.data(), end, result);

        if (error != std::errc{} or position != end or result == 0)
            throw std::invalid_argument{
                std::format("{} requires a positive integer, got '{}'", option, value)
            };

        return result;
    }

    [[nodiscard]] inline std::filesystem::path home_directory()
    {
#ifdef _MSC_VER
        char* buffer{};
        const auto error{ _dupenv_s(&buffer, nullptr, "HOME") };
        const std::unique_ptr<char, decltype(&std::free)> home{ buffer, &std::free };

        if (error != 0)
            throw std::runtime_error{ "Could not read HOME environment variable." };

        if (not home)
            throw std::runtime_error{ "HOME environment variable is not set." };

        return std::filesystem::path{ home.get() };
#else
        const auto home{ std::getenv("HOME") };

        if (not home)
            throw std::runtime_error{ "HOME environment variable is not set." };

        return std::filesystem::path{ home };
#endif
    }

    [[nodiscard]] inline batch::Options parse(std::span<char* const> const arguments)
    {
        batch::Options options;

        for (std::size_t i{ 1 }; i < arguments.size(); ++i)
        {
            std::string_view const argument{ arguments[i] };

            if (argument == "--results-dir")
            {
                const auto home{ home_directory() };

                auto path{ std::filesystem::path{ next_value(arguments, i, argument) } };

                if (path.is_relative())
                    path = home / path;

                options.results_directory = path.lexically_normal();

            }

            else if (argument == "--concurrency")
                options.concurrency_count =
                    parse_positive_integer(next_value(arguments, i, argument), argument);

            else if (argument == "--version")
                options.show_version = true;

            else if (argument == "--help" or argument == "-h")
                options.show_help = true;

            else
                throw std::invalid_argument{ std::format("Unknown argument: '{}'", argument) };
        }

        return options;
    }

    inline constexpr auto help_text{
        "Usage: kinetalis_batch [options]\n"
        "\n"
        "Options:\n"
        "  --results-dir <path>   Results directory; default: {}\n"
        "  --concurrency <count>  Concurrent simulations; default: {}\n"
        "  --version              Show embedded build provenance\n"
        "  -h, --help             Show this help"
    };
}
