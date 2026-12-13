#pragma once
#include "lattice/types.h"
#include <algorithm>
#include <span>
#include <stdexcept>
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/element/elements.h"
#include "utility/file.h"

namespace kmc::observers
{
    template <class Simulation_>
    class Surface : public kmc::Observer<Simulation_>
    {
    public:
        static constexpr auto geometry_data{lattice::geometry::Data::none};
        void describe(simulation::Observables& out) const override
        {
            out.series("Surface sites", "", static_cast<double>(sites_));
            out.series("Broken bonds", "", static_cast<double>(bonds_));
        }
        explicit Surface(std::filesystem::path const& root = {}) : root_{ root } {}
        using Microstate = typename Simulation_::Microstate;
        static_assert(microstate::IsElementMicrostate<Microstate>);

        void initialize(Simulation_ const& simulation) override
        {
            crystal_ = &simulation.microstate();
            sites_ = crystal_->surface_atoms();
            bonds_ = crystal_->broken_bonds();

            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                std::string{ "key:step,time/s" } + ",surface_sites,broken_bonds\n");
        }

        bool observes_selected() const override { return true; }
        bool observes_processed() const override { return true; }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                update(record.sites(), false);
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            update(record.sites(), true);
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:},{},{}\n", simulation.step(), simulation.time(), sites(), bonds()));
        }

        auto sites() const { return sites_; }
        auto bonds() const { return bonds_; }

    private:
        std::string_view name() const override { return "surface"; }

        Microstate const* crystal_{};
        // Account for removal from the initial state and insertion into the
        // final state separately. Both use an empty event location as reference.
        void update(std::span<lattice::Index const> locations, bool add)
        {
            if (std::ranges::count_if(locations, [&](auto index) {
                    return crystal_->site(index).is_occupied();
                }) > 1)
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

        std::size_t sites_{}, bonds_{};
        std::filesystem::path root_;
    };
}
