#pragma once
#include "observer.h"
#include "simulation/control.h"

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

// Stop after a consecutive sequence of rejected event selections.
class control::RejectionLimit : public kmc::Observer
{
public:
    explicit RejectionLimit(std::size_t limit) : limit_{ limit } { }

    void observe_selected(kmc::event::Record const&) override;
    bool stop_requested(kmc::Simulation const&) const override
    {
        return consecutive_ >= limit_;
    }

    Subscription subscriptions() const override
    {
        return Subscription::selected | Subscription::stopping;
    }

private:
    std::string_view name() const override { return "rejection_limit"; }
    std::string settings() const override { return std::format("limit = {}", limit_); }

    std::size_t limit_{}, consecutive_{};
};
