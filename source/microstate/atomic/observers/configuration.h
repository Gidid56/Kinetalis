#pragma once
#include "simulation/observer.h"
#include "microstate/concepts.h"
#include "utility/file.h"

namespace microstate::atomic::observers
{
    template <class SimulationT>
    requires microstate::IsAtomicMicrostate<typename SimulationT::MicrostateType>
    class Configuration : public simulation::Observer<SimulationT>
    {
    public:
        explicit Configuration(std::filesystem::path const& root = {}) : root_{ root } {}

        auto& set_save_bulk(bool enabled)
        {
            save_bulk_ = enabled;
            return *this;
        }

    private:
        bool observes_stopping() const override { return false; }
        std::string_view name() const override { return "microstate"; }
        std::string settings() const override { return std::format("save_bulk = {}", save_bulk_); }

        void initialize(SimulationT const&) override
        {
            if (root_.empty()) return;
            std::filesystem::create_directories((root_ / name()));
        }

        void snapshot(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::xyz>((root_ / name()) / utility::file::snapshot_name(this->snapshot_index(), simulation.step()),
                simulation.microstate().to_xyz_file(save_bulk_));
        }

        void finalize(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            if (not save_bulk_)
                utility::file::write<utility::file::Type::xyz>((root_ / name()) / "final",
                    simulation.microstate().to_xyz_file(true));
        }

        bool save_bulk_{};
        std::filesystem::path root_;
    };
}
