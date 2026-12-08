#pragma once
#include <cstddef>
#include <map>
#include "configuration/concepts.h"
#include "configuration/atomic/atomic.h"
namespace output
{
	class Writer;
	template <class ModelT> class Config;
	class Time;
	template <configuration::AtomicConfiguration C = configuration::Atomic<>> class Lattice;
	class Performance;
	template <configuration::AtomicConfiguration C = configuration::Atomic<>> class Composition;
    template <configuration::AtomicConfiguration C = configuration::Atomic<>> class CompositionProfile;
    template <configuration::AtomicConfiguration C = configuration::Atomic<>> class Surface;
    template <configuration::AtomicConfiguration C = configuration::Atomic<>> class SitePopulation;
    // Study-owned specializations describe kinetic descriptors for CSV and labels.
    // The KMC model and simulation do not depend on this presentation contract.
    template <class Descriptor>
    struct DescriptorFormat;
}
