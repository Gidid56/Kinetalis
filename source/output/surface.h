#pragma once
#include <algorithm>
#include <vector>
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/file.h"

namespace output
{
    template <microstate::IsAtomicMicrostate C>
    class Surface : public Writer
    {
    public:
        using MicrostateType = C;
        using Writer::Writer;

        void capture_init(kmc::Simulation const& simulation) override
        {
            crystal_ = &kmc::microstate_of<C>(simulation);
            sites_ = crystal_->surface_atoms();
            bonds_ = crystal_->broken_bonds();
        }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            affected_.clear();
            if (record.outcome != kmc::event::Outcome::accepted)
                return;

            auto remove = [&](lattice::Index index) {
                if (std::ranges::contains(affected_, index))
                    return;
                affected_.push_back(index);
                update(crystal_->site(index), false);
            };

            for (auto index : record.sites())
            {
                remove(index);
                for (auto neighbor : crystal_->geometry().neighbors(index))
                    remove(neighbor);
            }
        }

        void observe_processed(kmc::event::Record const&) override
        {
            for (auto index : affected_)
                update(crystal_->site(index), true);
            affected_.clear();
        }

        void write_init(kmc::Simulation const&) override
        {
            utility::file::write<utility::file::Type::csv>(writer_path(),
                std::string{ default_header } + ",surface_sites,broken_bonds\n");
        }

        void write_snapshot(kmc::Simulation const& simulation) override
        {
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:},{},{}\n", simulation.step(), simulation.time(), sites_, bonds_));
        }

        auto sites() const { return sites_; }
        auto bonds() const { return bonds_; }

    private:
        std::string_view name() const override { return "surface"; }

        void update(auto site, bool add)
        {
            if (not site.is_occupied())
                return;
            const auto vacancies{ site.vacant_neighbors() };
            if (add)
            {
                sites_ += vacancies != 0;
                bonds_ += vacancies;
            }
            else
            {
                sites_ -= vacancies != 0;
                bonds_ -= vacancies;
            }
        }

        C const* crystal_{};
        std::vector<lattice::Index> affected_;
        std::size_t sites_{}, bonds_{};
    };
}
