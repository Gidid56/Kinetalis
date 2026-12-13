#pragma once
#include "simulation/observer.h"
#include "microstate/concepts.h"
#include "lattice/geometry.h"
#include "utility/file.h"
#include <concepts>
#include <cstddef>
#include <format>
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace microstate::format
{
    struct XYZ
    {
        static constexpr auto file_type{utility::file::Type::xyz};
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};

        bool save_bulk{};
        std::size_t precision{6};

        std::string settings() const
        {
            return std::format("save_bulk = {}\nprecision = {}", save_bulk, precision);
        }

        std::string serialize(IsElementMicrostate auto const& state) const
        {
            return state.to_xyz_file(save_bulk, precision);
        }

        template <class State_>
        requires (IsSpinMicrostate<State_> or IsMoleculeMicrostate<State_>)
        std::string serialize(State_ const& state) const
        {
            return state.to_xyz_file(precision);
        }

        // Always retain a full terminal state if regular snapshots omit bulk.
        std::optional<std::string> serialize_final(IsElementMicrostate auto const& state) const
        {
            if (save_bulk) return std::nullopt;
            return state.to_xyz_file(true, precision);
        }
    };
}

namespace microstate
{
    template <class Format_, class Microstate_>
    concept IsFormatFor = std::copy_constructible<Format_> and requires(Format_ const& format, Microstate_ const& state)
    {
        { Format_::file_type } -> std::convertible_to<utility::file::Type>;
        { format.serialize(state) } -> std::same_as<std::string>;
    };

    template <class Simulation_>
    requires requires { typename Simulation_::Microstate; }
    class Recorder final : public simulation::Observer<Simulation_>
    {
    public:
        using Microstate = typename Simulation_::Microstate;

        explicit Recorder(std::filesystem::path const& root = {}) : root_{root} {}

        template <class Format_>
        requires IsFormatFor<Format_, Microstate>
        Recorder& set_format(Format_ format)
        {
            std::string settings{std::format("format = {}", magic_enum::enum_name(Format_::file_type))};
            if constexpr (requires { format.settings(); })
                settings += "\n" + format.settings();

            write_ = [format = std::move(format)](std::filesystem::path const& path,
                Microstate const& state, bool final) {
                if (not final)
                    utility::file::write<Format_::file_type>(path, format.serialize(state));
                else if constexpr (requires {
                    { format.serialize_final(state) } -> std::same_as<std::optional<std::string>>;
                })
                    if (auto output{format.serialize_final(state)})
                        utility::file::write<Format_::file_type>(path, *output);
            };
            settings_ = std::move(settings);
            this->geometry_storage_ = lattice::geometry::storage_of<Format_>;
            return *this;
        }

    private:
        std::string_view name() const override { return "microstate"; }
        std::string settings() const override { return settings_; }

        void initialize(Simulation_ const&) override
        {
            if (not write_)
                throw std::logic_error{"Configure the microstate recorder with set_format() before running."};
            if (not root_.empty())
                std::filesystem::create_directories(root_ / name());
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            write_((root_ / name()) / utility::file::snapshot_name(this->snapshot_index(), ::simulation::sampling_step(simulation),
                ::simulation::sampling_step_name<Simulation_>()),
                simulation.microstate(), false);
        }

        void finalize(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            write_((root_ / name()) / "final", simulation.microstate(), true);
        }

        std::filesystem::path root_;
        std::function<void(std::filesystem::path const&, Microstate const&, bool)> write_;
        std::string settings_;
    };
}
