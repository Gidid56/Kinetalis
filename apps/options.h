#pragma once
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

namespace cli
{
    enum class App { batch, viewer };
    enum class Action { run, list, info, version, help, postprocess };

    struct Options
    {
        Action action{Action::run};
        std::string_view id;
        std::string_view seed;
        std::size_t setup{};
        std::size_t replicate{};
        std::size_t concurrency{16};
        std::filesystem::path results{"results"};
        std::filesystem::path postprocess_path;
    };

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

    // Arguments exclude the executable name. Keep IDs as views into argv.
    inline Options parse(App app, std::span<char const* const> args)
    {
        Options options;
        if (args.empty())
        {
            if (app == App::viewer)
                options.id = "dealloying.cavity";
            else
                options.action = Action::help;
            return options;
        }

        bool setup{}, replicate{}, seed{}, concurrency{}, results{};
        std::string_view pending_postprocess_argument;
        for (std::size_t i{}; i < args.size(); ++i)
        {
            std::string_view arg{args[i]};
            auto value = [&]() -> std::string_view {
                if (++i == args.size() || !*args[i] || args[i][0] == '-')
                    throw std::invalid_argument{std::format("{} requires a value", arg)};
                return args[i];
            };
            auto number = [&] {
                auto text = value();
                std::size_t n{};
                auto end = text.data() + text.size();
                auto [ptr, error] = std::from_chars(text.data(), end, n);
                if (error != std::errc{} || ptr != end)
                    throw std::invalid_argument{std::format("Invalid integer for {}: {}", arg, text)};
                return n;
            };
            auto action = [&](Action requested) {
                if (options.action != Action::run)
                    throw std::invalid_argument{"Choose only one of --help, --version, --list, --info or --postprocess"};
                options.action = requested;
            };
            auto once = [&](bool& seen) {
                if (seen) throw std::invalid_argument{std::format("Repeated option: {}", arg)};
                seen = true;
            };

            if (arg == "--help" || arg == "-h") action(Action::help);
            else if (arg == "--version") action(Action::version);
            else if (arg == "--list") action(Action::list);
            else if (arg == "--info") action(Action::info);
            else if (app == App::batch && arg == "--postprocess")
            {
                action(Action::postprocess);
                if (i + 1 < args.size() && *args[i + 1] && args[i + 1][0] != '-')
                {
                    auto argument = value();
                    if (options.id.empty())
                        pending_postprocess_argument = argument;
                    else
                        options.postprocess_path = std::filesystem::path{argument};
                }
            }
            else if (arg == "--seed")
            {
                once(seed);
                options.seed = value();
            }
            else if (app == App::viewer && arg == "--replicate")
            {
                once(replicate);
                options.replicate = number();
            }
            else if (app == App::viewer && arg == "--setup")
            {
                once(setup);
                options.setup = number();
            }
            else if (app == App::batch && arg == "--concurrency")
            {
                once(concurrency);
                options.concurrency = number();
                if (!options.concurrency)
                    throw std::invalid_argument{"--concurrency requires a positive integer"};
            }
            else if (app == App::batch && arg == "--results-dir")
            {
                once(results);
                std::filesystem::path path{value()};
                if (path.is_relative()) path = home_directory() / path;
                options.results = path.lexically_normal();
            }
            else if (arg.empty() || arg.starts_with('-'))
                throw std::invalid_argument{std::format("Unknown option: '{}'", arg)};
            else if (!options.id.empty())
                throw std::invalid_argument{"Specify only one campaign ID"};
            else
                options.id = arg;
        }
        // A leading --postprocess can be followed by the campaign ID alone or by
        // an explicit directory and the campaign ID (the original syntax).
        if (!pending_postprocess_argument.empty())
        {
            if (options.id.empty())
                options.id = pending_postprocess_argument;
            else
                options.postprocess_path = std::filesystem::path{pending_postprocess_argument};
        }
        if (options.action != Action::run && (setup || replicate || seed || concurrency ||
            (results && options.action != Action::postprocess)))
            throw std::invalid_argument{"Run options cannot be combined with information or postprocessing commands"};
        if (options.action == Action::postprocess && results && !options.postprocess_path.empty())
            throw std::invalid_argument{"--results-dir cannot be combined with an explicit postprocessing directory"};
        if (options.action == Action::run || options.action == Action::info || options.action == Action::postprocess)
        {
            if (options.id.empty())
                throw std::invalid_argument{"Specify a campaign ID. Use --list to see available campaigns."};
        }
        else if (!options.id.empty())
            throw std::invalid_argument{"This command takes no campaign ID"};
        return options;
    }
}
