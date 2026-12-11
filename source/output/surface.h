#pragma once
#include <algorithm>
#include <stdexcept>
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
            crystal_ = &simulation::microstate_of<C>(simulation);
            sites_ = crystal_->surface_atoms();
            bonds_ = crystal_->broken_bonds();
        }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            update(record, false);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            update(record, true);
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

        // Account for removal from the initial state and insertion into the
        // final state separately. Both use an empty event location as reference.
        void update(kmc::event::Record const& record, bool add)
        {
            if (record.outcome != kmc::event::Outcome::accepted)
                return;
            auto const locations{ record.sites() };
            if (locations.size() == 2 and crystal_->site(locations[0]).is_occupied()
                and crystal_->site(locations[1]).is_occupied())
                throw std::logic_error{ "Surface requires at most one occupied event site." };

            for (auto index : locations)
            {
                auto const site{ crystal_->site(index) };
                if (not site.is_occupied())
                    continue;

                const auto bulk_neighbors{ static_cast<std::size_t>(
                    std::ranges::count_if(crystal_->neighbors(site), [](auto neighbor) {
                        return neighbor.is_occupied() and neighbor.is_bulk();
                    })) };

                if (add)
                {
                    sites_ += site.is_surface();
                    sites_ -= bulk_neighbors;
                    bonds_ += site.vacant_neighbors();
                    bonds_ -= site.coordination();
                }
                else
                {
                    sites_ += bulk_neighbors;
                    sites_ -= site.is_surface();
                    bonds_ += site.coordination();
                    bonds_ -= site.vacant_neighbors();
                }
            }
        }

        C const* crystal_{};
        std::size_t sites_{}, bonds_{};
    };
}
