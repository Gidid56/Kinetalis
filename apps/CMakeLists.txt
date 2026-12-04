if(KINETALIS_BUILD_BATCH)
    add_subdirectory(batch)
endif()

if(KINETALIS_BUILD_VIEWER)
    add_subdirectory(viewer)
endif()

if(KINETALIS_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
