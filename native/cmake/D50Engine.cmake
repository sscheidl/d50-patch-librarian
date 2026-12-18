# The engine package version 0.3.0 exists in several source states, therefore the
# exact Git revision is pinned as well. tools/AcquireEngine.ps1 builds that revision
# and leaves the stamp checked here inside the installation prefix.
set(engine_components Core WinMM)
if(D50_WITH_WMS)
    list(APPEND engine_components WMS)
endif()
find_package(TaureonMidiEngine 0.3.0 EXACT CONFIG REQUIRED COMPONENTS ${engine_components})

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/engine-revision.txt" D50_ENGINE_REVISION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/engine-revision.txt")

set(engine_stamp "${TaureonMidiEngine_DIR}/ENGINE_REVISION")
if(NOT EXISTS "${engine_stamp}")
    message(FATAL_ERROR
        "The TAUREON MIDI Engine at ${TaureonMidiEngine_DIR} carries no revision stamp. "
        "Build it with native/tools/AcquireEngine.ps1.")
endif()
file(STRINGS "${engine_stamp}" installed_engine_revision LIMIT_COUNT 1)
if(NOT installed_engine_revision STREQUAL D50_ENGINE_REVISION)
    message(FATAL_ERROR
        "TAUREON MIDI Engine revision mismatch: pinned ${D50_ENGINE_REVISION}, "
        "installed ${installed_engine_revision}.")
endif()
message(STATUS "TAUREON MIDI Engine ${TaureonMidiEngine_VERSION} @ ${D50_ENGINE_REVISION}")
