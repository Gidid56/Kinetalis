#pragma once
#include "output/writer.h"
#include "microstate/concepts.h"
#include "utility/file.h"

namespace microstate::atomic::observers
{
    template <class SimulationT>
    requires microstate::IsAtomicMicrostate<typename SimulationT::MicrostateType>
    class Configuration : public output::Writer<SimulationT>
    {
    public:
        using Writer = output::Writer<SimulationT>;
        using Writer::Writer;
        using Writer::writer_path;
        using Writer::snapshot_name;

        auto& set_save_bulk(bool enabled)
        {
            save_bulk_ = enabled;
            return *this;
        }

    private:
        std::string_view name() const override { return "microstate"; }
        std::string settings() const override { return std::format("save_bulk = {}", save_bulk_); }

        void write_init(SimulationT const&) override
        {
            std::filesystem::create_directories(writer_path());
        }

        void write_snapshot(SimulationT const& simulation) override
        {
            utility::file::write<utility::file::Type::xyz>(writer_path() / snapshot_name(simulation.step()),
                simulation.microstate().to_xyz_file(save_bulk_));
        }

        void write_final(SimulationT const& simulation) override
        {
            if (not save_bulk_)
                utility::file::write<utility::file::Type::xyz>(writer_path() / "final",
                    simulation.microstate().to_xyz_file(true));
        }

        bool save_bulk_{};
    };
}
