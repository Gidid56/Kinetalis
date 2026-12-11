#pragma once
#include "observer.h"
#include "event.h"
#include "simulation/control.h"

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

// Stop after a consecutive sequence of rejected event selections.
template <class SimulationT>
class control::RejectionLimit : public kmc::Observer<SimulationT>
{
public:
    explicit RejectionLimit(std::size_t limit) : limit_{ limit } { }

    void observe_selected(kmc::event::Record const& record) override
    {
        if (record.outcome == kmc::event::Outcome::accepted)
            consecutive_ = 0;
        else if (record.outcome == kmc::event::Outcome::rejected)
            ++consecutive_;
    }
    bool stop_requested(SimulationT const&) const override
    {
        return consecutive_ >= limit_;
    }

    kmc::Subscription subscriptions() const override
    {
        return kmc::Subscription::selected | kmc::Subscription::stopping;
    }

private:
    std::string_view name() const override { return "rejection_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    std::size_t limit_{}, consecutive_{};
};
