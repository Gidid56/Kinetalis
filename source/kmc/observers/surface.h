#pragma once
#include "lattice/types.h"
#include <cassert>
#include <span>
#include <stdexcept>
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/element/elements.h"
#include "utility/file.h"

namespace kmc::observer
{
    template <class Simulation_>
    class Surface : public kmc::Observer<Simulation_>
    {
    public:
        using Microstate = typename Simulation_::Microstate;
        using Site = typename Microstate::Site;
        static_assert(microstate::IsElementMicrostate<Microstate>);

        explicit Surface(std::filesystem::path const& root = {}) : root_{ root } {}

        auto& set_count_sites(bool enabled)
        {
            count_sites_ = enabled;
            return *this;
        }

        auto& set_root_path(std::filesystem::path const& root)
        {
            root_ = root;
            return *this;
        }

        bool counts_sites() const noexcept { return count_sites_; }

        void describe(simulation::Observables& out) const override
        {
            if (count_sites_)
                out.series("Surface sites", "", static_cast<double>(sites_));
            out.series("Broken bonds", "", static_cast<double>(bonds_));
        }

        void reset(Simulation_ const& simulation)
        {
            crystal_ = &simulation.microstate();
            sites_ = bonds_ = 0;
        }

        // Accumulate an occupied site during initialization.
        void accumulate(std::size_t vacancies)
        {
            if (count_sites_)
                sites_ += vacancies != 0;
            bonds_ += vacancies;
        }

        void finish_initialization()
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>(root_ / name(),
                std::string{ "key:step,time/s" } +
                (count_sites_ ? ",surface_sites,broken_bonds\n" : ",broken_bonds\n"));
        }

        void initialize(Simulation_ const& simulation) override
        {
            reset(simulation);
            for (auto site : crystal_->sites())
                if (site.is_occupied())
                    accumulate(site.vacant_neighbors());
            finish_initialization();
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

        void remove(Site const& site, std::size_t coordination, std::size_t vacancies)
        {
            assert(site.is_occupied());
            bonds_ += coordination;
            bonds_ -= vacancies;
            if (count_sites_)
                update_sites<false>(site, coordination, vacancies);
        }

        void insert(Site const& site, std::size_t coordination, std::size_t vacancies)
        {
            assert(site.is_occupied());
            bonds_ += vacancies;
            bonds_ -= coordination;
            if (count_sites_)
                update_sites<true>(site, coordination, vacancies);
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            auto text{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            if (count_sites_)
                std::format_to(std::back_inserter(text), ",{}", sites_);
            std::format_to(std::back_inserter(text), ",{}\n", bonds_);
            utility::file::append<utility::file::Type::csv>(root_ / name(), text);
        }

        // Surface-site counts are available only when counts_sites() is true.
        auto sites() const { return sites_; }
        auto bonds() const { return bonds_; }

    private:
        std::string_view name() const override { return "surface"; }
        std::string settings() const override { return std::format("count_sites = {}\n", count_sites_); }

        // Standalone observers additionally validate the event endpoints.
        template <bool add>
        void update(std::span<lattice::Index const> locations)
        {
            auto occupied{ locations.end() };
            for (auto it{ locations.begin() }; it != locations.end(); ++it)
                if (crystal_->site(*it).is_occupied())
                {
                    if (occupied != locations.end())
                        throw std::logic_error{ "Surface requires at most one occupied event site." };
                    occupied = it;
                }
            if (occupied == locations.end()) return;

            const auto site{ crystal_->site(*occupied) };
            const auto coordination{ site.coordination() };
            const auto vacancies{ site.max_neighbors() - coordination };
            if constexpr (add)
                insert(site, coordination, vacancies);
            else
                remove(site, coordination, vacancies);
        }

        // Only surface-site counts require a neighborhood traversal.
        template <bool add>
        void update_sites(Site const& site, std::size_t coordination, std::size_t vacancies)
        {
            std::size_t bulk_neighbors{};
            if (coordination != 0)
                for (auto neighbor : crystal_->neighbors(site))
                    bulk_neighbors += neighbor.is_occupied() and neighbor.is_bulk();

            if constexpr (add)
            {
                sites_ += vacancies != 0;
                sites_ -= bulk_neighbors;
            }
            else
            {
                sites_ += bulk_neighbors;
                sites_ -= vacancies != 0;
            }
        }

        Microstate const* crystal_{};
        std::size_t sites_{}, bonds_{};
        bool count_sites_{ true };
        std::filesystem::path root_;
    };
}
