#pragma once
#include "kmc/observer.h"
#include "kmc/event.h"
#include <cstddef>
#include <stdexcept>

namespace test
{
    // A finite guard for deterministic regression tests that target accepted
    // steps. A rejection-only trajectory must fail, not loop indefinitely.
    class RejectionGuard final : public kmc::Observer
    {
    public:
        explicit RejectionGuard(bool track_counts = false) : track_counts_{ track_counts } {}

        std::string_view name() const override { return "test-rejection-guard"; }
        Subscription subscriptions() const override { return Subscription::selected; }
        bool requires_class_counts() const override { return track_counts_; }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                consecutive_ = 0;
            else if (++consecutive_ >= 4096)
                throw std::runtime_error{ "Regression test stalled: 4096 consecutive rejected selections." };
        }

    private:
        std::size_t consecutive_{};
        bool track_counts_{};
    };
}
