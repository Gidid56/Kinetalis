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
            sites_ = bonds_ = 0;
            for (auto site : crystal_->sites())
                if (site.is_occupied())
                {
                    const auto vacancies{site.vacant_neighbors()};
                    sites_ += vacancies != 0;
                    bonds_ += vacancies;
                }

            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                std::string{ "key:step,time/s" } + ",surface_sites,broken_bonds\n");
        }

        bool observes_selected() const override { return true; }
        bool observes_rejected_selection() const override { return false; }
        bool observes_processed() const override { return true; }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                update<false>(record.sites());
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            update<true>(record.sites());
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
        template <bool add>
        void update(std::span<lattice::Index const> locations)
        {
            // Validate and identify the occupied endpoint in a single pass.
            auto occupied{locations.end()};
            for (auto it{locations.begin()}; it != locations.end(); ++it)
                if (crystal_->site(*it).is_occupied())
                {
                    if (occupied != locations.end())
                        throw std::logic_error{"Surface requires at most one occupied event site."};
                    occupied = it;
                }
            if (occupied == locations.end()) return;

            const auto site{crystal_->site(*occupied)};
            const auto coordination{site.coordination()};
            const auto vacancies{site.max_neighbors() - coordination};
            const bool surface{vacancies != 0};

            std::size_t bulk_neighbors{};
            if (coordination != 0)
                for (auto neighbor : crystal_->neighbors(site))
                    bulk_neighbors += neighbor.is_occupied() and neighbor.is_bulk();

            if constexpr (add)
            {
                sites_ += surface;
                sites_ -= bulk_neighbors;
                bonds_ += vacancies;
                bonds_ -= coordination;
            }
            else
            {
                sites_ += bulk_neighbors;
                sites_ -= surface;
                bonds_ += coordination;
                bonds_ -= vacancies;
            }
        }

        std::size_t sites_{}, bonds_{};
        std::filesystem::path root_;
    };
}
