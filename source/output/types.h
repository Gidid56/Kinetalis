#pragma once
#include <cstddef>
#include <map>
#include "microstate/concepts.h"
#include "microstate/atomic/atomic.h"
namespace output
{
	class Writer;
	template <microstate::IsMicrostate C = microstate::Atomic<>> class Settings;
	class Time;
	template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Microstate;
	class Performance;
	template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Composition;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class CompositionProfile;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Surface;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class SitePopulation;
    // Specialized by studies for descriptor presentation.
    template <class Descriptor>
    struct DescriptorFormat;
}
