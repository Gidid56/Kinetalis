find_package(Threads REQUIRED)

add_library(kinetalis_core STATIC)
add_library(Kinetalis::core ALIAS kinetalis_core)

target_sources(
    kinetalis_core
    PRIVATE
        chemistry/species.cpp
        lattice/geometry.cpp
        lattice/topology.cpp
        microstate/element/elements.cpp
        microstate/molecule/molecules.cpp
        microstate/spin/spins.cpp
        microstate/xyz.cpp
        simulation/rng.cpp
        utility/csv.cpp
        utility/process.cpp
)

target_include_directories(
    kinetalis_core
    PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/source>"
)

target_link_libraries(
    kinetalis_core
    PUBLIC
        Kinetalis::magic_enum
        Threads::Threads
)

if(WIN32)
    target_link_libraries(kinetalis_core PRIVATE Psapi PowrProf)
endif()

kinetalis_target_defaults(kinetalis_core)
include(KinetalisBuildInfo)
kinetalis_embed_build_info(kinetalis_core)

add_library(kinetalis_batch_runtime STATIC)
add_library(Kinetalis::batch ALIAS kinetalis_batch_runtime)

target_sources(
    kinetalis_batch_runtime
    PRIVATE
        batch/statistics/aggregate.cpp
        batch/statistics/merge.cpp
        batch/terminal.cpp
        batch/runner.cpp
)

target_link_libraries(
    kinetalis_batch_runtime
    PUBLIC
        Kinetalis::core
)

kinetalis_target_defaults(kinetalis_batch_runtime)

if(KINETALIS_BUILD_VIEWER)
    find_package(Corrade REQUIRED Main PluginManager)

    find_package(
        Magnum REQUIRED
        GL
        MeshTools
        Primitives
        SceneGraph
        Sdl2Application
        Shaders
        Text
        Trade
    )

    find_package(MagnumIntegration REQUIRED ImGui)

    add_library(
        kinetalis_implot STATIC
        "${PROJECT_SOURCE_DIR}/external/implot/implot.cpp"
        "${PROJECT_SOURCE_DIR}/external/implot/implot_items.cpp"
    )
    add_library(Kinetalis::implot ALIAS kinetalis_implot)

    target_include_directories(
        kinetalis_implot
        SYSTEM PUBLIC
            "${PROJECT_SOURCE_DIR}/external/implot"
    )

    target_link_libraries(
        kinetalis_implot
        PUBLIC
            MagnumIntegration::ImGui
    )

    add_library(kinetalis_viewer_runtime STATIC)
    add_library(Kinetalis::viewer ALIAS kinetalis_viewer_runtime)

    target_sources(
        kinetalis_viewer_runtime
        PRIVATE
            viewer/gui.cpp
            viewer/viewer.cpp
            viewer/microstate/atomic.cpp
            viewer/microstate/molecular.cpp
            viewer/microstate/spin.cpp
            viewer/scientific/plots.cpp
            viewer/rendering/spheres.cpp
            viewer/rendering/arrows.cpp
            viewer/rendering/cylinders.cpp
            viewer/rendering/lines.cpp
            viewer/rendering/sphere_shaders.cpp

            viewer/scene/axes.cpp
            viewer/scene/camera.cpp
            viewer/scene/frame.cpp

            "${PROJECT_SOURCE_DIR}/resources/shaders/shader.frag"
            "${PROJECT_SOURCE_DIR}/resources/shaders/shader.vert"
    )

    if(WIN32)
        # Windows headers must not define min/max macros in C++ viewer code.
        target_compile_definitions(kinetalis_viewer_runtime PUBLIC NOMINMAX)
        target_sources(
            kinetalis_viewer_runtime
            PRIVATE
                viewer/dialog/windows.cpp
        )
    endif()

    set_source_files_properties(
        "${PROJECT_SOURCE_DIR}/resources/shaders/shader.frag"
        "${PROJECT_SOURCE_DIR}/resources/shaders/shader.vert"
        PROPERTIES HEADER_FILE_ONLY TRUE
    )

    target_link_libraries(
        kinetalis_viewer_runtime
        PUBLIC
            Kinetalis::core
            Kinetalis::implot
            Corrade::Main
            Corrade::PluginManager
            Magnum::Magnum
            Magnum::GL
            Magnum::MeshTools
            Magnum::Primitives
            Magnum::SceneGraph
            Magnum::Sdl2Application
            Magnum::Shaders
            Magnum::Text
            Magnum::Trade
            MagnumIntegration::ImGui
    )

    kinetalis_target_defaults(kinetalis_viewer_runtime)
endif()
