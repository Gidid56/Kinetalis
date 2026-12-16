#pragma once
#include <array>
#include <cassert>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#include "kmc/event.h"
#include "kmc/observer.h"
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "lattice/types.h"
#include "utility/enums.h"

class study::dealloying::analysis::Phases : public kmc::Observer<Simulation>
{
public:
    using Microstate = dealloying::Model::Microstate;
    using Site = Microstate::Site;
    using Count = std::size_t;

    enum class Phase { pore, solid, pristine, silver };
    enum class History { none, pore, full };

    static constexpr std::array active_phases{
        Phase::pore, Phase::solid, Phase::pristine, Phase::silver
    };

    struct Data : public kmc::Snapshot
    {
        enums::array<Phase, Fraction> fractions{};
        enums::array<Phase, Length> correlation_lengths{};
    };

    static constexpr Coordination max_coordination{ 12 };

    explicit Phases(std::filesystem::path const& root = {}) : root_{ root } {}

    using kmc::Observer<Simulation>::set;
    auto& set(History history) { history_ = history; return *this; }

    // Pore and solid correlations are always inexpensive incremental
    // measurements. Pristine and silver correlations may be deferred.
    Phases& set_incremental_correlations(std::initializer_list<Phase>);

    bool is_phase(Site const&, Phase) const;

    void initialize(Simulation const&) override;
    void snapshot(Simulation const&) override;

    bool observes_selected() const override { return true; }
    bool observes_rejected_selection() const override { return false; }
    bool observes_processed() const override { return true; }

    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

    // The same initialization and occupied-site updates are available to
    // composite observers supplying already evaluated coordination data.
    void reset(Simulation const&);
    void accumulate(Site const& site, Count coordination, Count vacancies)
    {
        using enum Phase;
        if (site.is_vacant())
        {
            ++counts_[pore];
            correlation_[pore] += vacancies;
            return;
        }

        pristine_[site.index()] = true;
        ++counts_[pristine];
        correlation_[solid] += coordination;
        if (incremental_silver_ and site.element() == chemistry::Element::Ag)
            add_silver(site, 1);
    }

    void finish_initialization();

    template <bool track_pristine, bool track_silver>
    void remove(Site const& site, Count coordination, Count vacancies)
    {
        assert(track_pristine == incremental_pristine_ and track_silver == incremental_silver_);
        assert(site.is_occupied());
        using enum Phase;
        // Every same-phase bond contributes two directed pairs.
        ++counts_[pore];
        correlation_[pore] += 2 * vacancies;
        correlation_[solid] -= 2 * coordination;

        const bool was_pristine{ pristine_[site.index()] };
        const bool count_pristine{ track_pristine and was_pristine };
        const bool count_silver{ track_silver and site.element() == chemistry::Element::Ag };
        if (count_pristine or count_silver)
            remove_correlations(site, count_pristine, count_silver);
        if (was_pristine)
        {
            pristine_[site.index()] = false;
            --counts_[pristine];
        }
    }

    void remove(Site const& site, Count coordination, Count vacancies)
    {
        if (incremental_pristine_)
        {
            if (incremental_silver_) remove<true, true>(site, coordination, vacancies);
            else remove<true, false>(site, coordination, vacancies);
        }
        else if (incremental_silver_) remove<false, true>(site, coordination, vacancies);
        else remove<false, false>(site, coordination, vacancies);
    }

    template <bool track_silver>
    void insert(Site const& site, Count coordination, Count vacancies)
    {
        assert(track_silver == incremental_silver_);
        assert(site.is_occupied());
        using enum Phase;
        --counts_[pore];
        correlation_[pore] -= 2 * vacancies;
        correlation_[solid] += 2 * coordination;

        // An inserted atom never restores pristine membership.
        if (track_silver and site.element() == chemistry::Element::Ag)
            add_silver(site, 2);
    }

    void insert(Site const& site, Count coordination, Count vacancies)
    {
        if (incremental_silver_) insert<true>(site, coordination, vacancies);
        else insert<false>(site, coordination, vacancies);
    }

    Count count(Phase) const;
    Count correlation_count(Phase) const;
    Fraction fraction(Phase) const;
    Length correlation_length(Phase) const;
    auto& microstate() const { return *crystal_; }

    // Complete data, reconstructing deferred correlations in one traversal.
    Data capture(Simulation const&) const;
    // Last scheduled capture; compact histories cache the pore and solid lengths only.
    auto const& last_data() const { return last_data_; }

    void describe(simulation::Observables&) const override;

private:
    std::string_view name() const override { return "phases"; }
    std::string settings() const override;

    using Counts = enums::array<Phase, Count>;
    void remove_correlations(Site const&, bool pristine, bool silver);
    void add_silver(Site const&, Count pair_factor);
    void reconstruct(Counts&, Counts&) const;
    Fraction fraction(Count) const;
    Length correlation_length(Count population, Count correlation) const;

    Microstate const* crystal_{};
    std::vector<bool> pristine_;
    Counts counts_{}, correlation_{};
    bool incremental_pristine_{ true }, incremental_silver_{ true };

    lattice::Distance neighbor_cutoff_{};
    Count site_count_{};
    History history_{ History::full };
    Data last_data_{};
    std::filesystem::path root_;
};
