#pragma once
#include "base.h"

// Microstate-specific observers can inspect a microstate without knowing its model.
namespace simulation
{
    template <class C>
    class MicrostateAccess
    {
    public:
        virtual ~MicrostateAccess() = default;
        virtual C const& microstate() const noexcept = 0;
    };

    template <class C>
    C const& microstate_of(Base const& simulation)
    {
        return dynamic_cast<MicrostateAccess<C> const&>(simulation).microstate();
    }
}
