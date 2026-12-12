#pragma once
#include "simulation/observer.h"
#include "utility/file.h"
#include <concepts>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace microstate
{
    template <class Format_, class Microstate_>
    concept IsFormatFor = requires(Format_ const& format, Microstate_ const& state)
    {
        { Format_::file_type } -> std::convertible_to<utility::file::Type>;
        { format.serialize(state) } -> std::same_as<std::string>;
    };

    // Select the format here; AnalysisPlan binds the concrete simulation.
    template <class Format_>
    struct Recorder
    {
        template <class Simulation_>
        requires IsFormatFor<Format_, typename Simulation_::Microstate>
        class ObserverFor final : public simulation::Observer<Simulation_>
        {
        public:
            explicit ObserverFor(std::filesystem::path const& root = {}, Format_ format = {})
                : root_{root}, format_{std::move(format)} {}

        private:
            std::string_view name() const override { return "microstate"; }

            std::string settings() const override
            {
                if constexpr (requires { format_.settings(); })
                    return format_.settings();
                else
                    return {};
            }

            void initialize(Simulation_ const&) override
            {
                if (not root_.empty())
                    std::filesystem::create_directories(root_ / name());
            }

            void snapshot(Simulation_ const& simulation) override
            {
                if (root_.empty()) return;
                utility::file::write<Format_::file_type>(
                    (root_ / name()) / utility::file::snapshot_name(this->snapshot_index(), simulation.step()),
                    format_.serialize(simulation.microstate()));
            }

            void finalize(Simulation_ const& simulation) override
            {
                if (root_.empty()) return;
                if constexpr (requires {
                    { format_.serialize_final(simulation.microstate()) } -> std::same_as<std::optional<std::string>>;
                })
                    if (auto output{format_.serialize_final(simulation.microstate())})
                        utility::file::write<Format_::file_type>((root_ / name()) / "final", *output);
            }

            std::filesystem::path root_;
            Format_ format_;
        };
    };
}
