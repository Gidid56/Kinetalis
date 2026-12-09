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
    // Specialized by studies for descriptor presentation.
    template <class Descriptor>
    struct DescriptorFormat;
}
