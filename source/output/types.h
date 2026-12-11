#pragma once
#include <cstddef>
#include <map>
#include "microstate/concepts.h"
#include "microstate/atomic/atomic.h"
namespace output
{
	class Writer;
	template <microstate::IsMicrostate C = microstate::Atomic<>> class Settings;
	template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Microstate;
	class Performance;
	template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Composition;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class CompositionProfile;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class Surface;
    template <microstate::IsAtomicMicrostate C = microstate::Atomic<>> class SitePopulation;
}
