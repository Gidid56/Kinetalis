#pragma once
#include <cstddef>
#include <map>
#include "microstate/concepts.h"
#include "microstate/atomic/atomic.h"
namespace output
{
	class Writer;
	template <class ModelT> class Config;
	class Time;
	template <microstate::AtomicMicrostate C = microstate::Atomic<>> class Lattice;
	class Performance;
	template <microstate::AtomicMicrostate C = microstate::Atomic<>> class Composition;
    template <microstate::AtomicMicrostate C = microstate::Atomic<>> class CompositionProfile;
    template <microstate::AtomicMicrostate C = microstate::Atomic<>> class Surface;
    template <microstate::AtomicMicrostate C = microstate::Atomic<>> class SitePopulation;
    // Specialized by studies for descriptor presentation.
    template <class Descriptor>
    struct DescriptorFormat;
}
