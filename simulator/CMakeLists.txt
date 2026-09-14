cmake_minimum_required(VERSION 3.20)
project(paperplane_sim VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
# Reuse immutable revisions without fetching on every local configure.
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
set(ESPRITE_SOURCE_DIR "" CACHE PATH "Optional local Esprite checkout")
if(ESPRITE_SOURCE_DIR)
  FetchContent_Declare(esprite SOURCE_DIR "${ESPRITE_SOURCE_DIR}")
else()
  FetchContent_Declare(esprite
    GIT_REPOSITORY https://github.com/rvben/esprite.git
    GIT_TAG f033c904fdde5479995b26d4e72a9984fc59fbbd)
endif()
FetchContent_MakeAvailable(esprite)
set(FW ${CMAKE_CURRENT_LIST_DIR}/../firmware/main)
set(CJSON ${CMAKE_CURRENT_LIST_DIR}/../vendor/cjson)
set(GENERATED ${CMAKE_CURRENT_BINARY_DIR}/generated)
esprite_add_sim_target(note4
  ${FW}/main.cc ${FW}/memo_store.cc ${FW}/weather.cc ${FW}/canvas.cc ${FW}/panel_note4.cc
  memo_storage.cc network.cc platform.cc ${GENERATED}/assets.cc ${CJSON}/cJSON.c)
target_compile_definitions(target_note4 PRIVATE PAPERPLANE_NOTE4 PAPERPLANE_SIM)
target_include_directories(target_note4 BEFORE PRIVATE include ${FW} ${CJSON} ${GENERATED})
esprite_add_runner(paperplane-sim TARGET note4)
add_executable(paperplane-feature-checks ../tests/feature_checks.cc)
target_include_directories(paperplane-feature-checks PRIVATE ${FW})
target_compile_options(paperplane-feature-checks PRIVATE -UNDEBUG)
target_link_libraries(paperplane-feature-checks PRIVATE target_note4)
