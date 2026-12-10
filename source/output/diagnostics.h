#pragma once
#include <format>
#include <string>
#include <string_view>
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/file.h"
#include "utility/build_info.h"

template <class ModelT>
class output::Config : public output::Writer
{
public:
    using ModelType = ModelT;
    using Writer::Writer;

private:
    std::string_view name() const override { return "config"; }
    bool uses_snapshot_resolution() const override { return false; }

    void write_init(kmc::Simulation const& kmc) override
    {
        utility::file::write<utility::file::Type::txt>(root_path() / "kinetics", kmc.kinetics_settings());
        auto const& microstate{ kmc::microstate_of<typename ModelT::MicrostateType>(kmc) };
        utility::file::write<utility::file::Type::txt>(root_path() / "geometry", std::format("{}", microstate.geometry()));
        utility::file::write<utility::file::Type::txt>(root_path() / "microstate", std::format("{}", microstate));
        utility::file::write<utility::file::Type::txt>(root_path() / "seed", std::format("{}", kmc.rng()));
        utility::file::write<utility::file::Type::txt>(root_path() / "processes", kmc.process_settings());
        utility::file::write<utility::file::Type::txt>(root_path() / "provenance", kinetalis::build_info());
    }
};

class output::Performance : public output::Writer
{
public:
    using Writer::Writer;

private:
    std::string_view name() const override { return "performance"; }

    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;
};

class output::Time : public output::Writer
{
public:
    using Writer::Writer;

private:
    std::string_view name() const override { return "time"; }

    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;
};

template <microstate::IsAtomicMicrostate C>
class output::Lattice : public output::Writer
{
public:
    using MicrostateType = C;
    using Writer::Writer;

    auto& set_save_bulk(bool enabled)
    {
        save_bulk_ = enabled;
        return *this;
    }

private:
    std::string_view name() const override { return "lattice"; }
    std::string settings() const override { return std::format("save_bulk = {}", save_bulk_); }

    void write_init(kmc::Simulation const&) override
    {
        std::filesystem::create_directories(writer_path());
    }

    void write_snapshot(kmc::Simulation const& simulation) override
    {
        utility::file::write<utility::file::Type::xyz>(writer_path() / snapshot_name(simulation.step()),
            kmc::microstate_of<C>(simulation).to_xyz_file(save_bulk_));
    }

    void write_final(kmc::Simulation const& simulation) override
    {
        if (not save_bulk_)
            utility::file::write<utility::file::Type::xyz>(writer_path() / "final",
                kmc::microstate_of<C>(simulation).to_xyz_file(true));
    }

    bool save_bulk_{};
};
