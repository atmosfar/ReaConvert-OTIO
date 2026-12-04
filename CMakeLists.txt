cmake_minimum_required(VERSION 3.10)
project(otio_convert VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Force macOS architecture when generating on Apple hosts.
if(APPLE)
    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES OR CMAKE_OSX_ARCHITECTURES STREQUAL "")
        # Prefer host processor (Rosetta terminal will report x86_64)
        set(CMAKE_OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}" CACHE STRING "" FORCE)
        message(STATUS "Apple architecture set from HOST_SYSTEM_PROCESSOR: ${CMAKE_HOST_SYSTEM_PROCESSOR}")
    endif()
endif()

# SWELL configuration for plugins
add_definitions(-DSWELL_PROVIDED_BY_APP)

if(WIN32)
    add_definitions(-DNOMINMAX)
endif()

if(MSVC)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
    add_definitions(-D_CRT_NONSTDC_NO_WARNINGS)
    add_compile_options(/wd4267 /wd4838 /wd4244)
elseif(UNIX AND NOT APPLE)
    # Linux
    add_definitions(-D_GNU_SOURCE)
    add_definitions(-DNOMINMAX -DWDL_NO_DEFINE_MINMAX)
endif()

# Third-party checkout locations (submodules by default; overridable for
# out-of-tree builds, mirroring sesx-convert's layout).
set(REACONVERT_DIR "${CMAKE_SOURCE_DIR}/extern/ReaConvert" CACHE PATH "Path to atmosfar/ReaConvert checkout")
set(OTIO_DIR "${CMAKE_SOURCE_DIR}/extern/OpenTimelineIO" CACHE PATH "Path to AcademySoftwareFoundation/OpenTimelineIO checkout")

# --- OpenTimelineIO (git submodule, built static) ---
set(OTIO_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OTIO_PYTHON_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${OTIO_DIR})

# --- ReaConvert (git submodule: RPP <-> ProjectInfo, REAPER API loading) ---
set(REACONVERT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(${REACONVERT_DIR})

# --- Core library: OTIO <-> ProjectInfo conversion ---
add_library(otio_convert_lib STATIC
    src/OtioParser.cpp
    src/OtioWriter.cpp
)

# OTIO's targets keep their include dirs PRIVATE, so list them explicitly.
# PUBLIC because our public headers (OtioParser.h / OtioWriter.h) include
# OTIO headers.
target_include_directories(otio_convert_lib
    PUBLIC include
    PUBLIC
        ${OTIO_DIR}/src
        ${OTIO_DIR}/src/deps
        ${OTIO_DIR}/src/deps/Imath/src
        ${CMAKE_BINARY_DIR}/extern/OpenTimelineIO/src
)

target_link_libraries(otio_convert_lib PUBLIC ReaConvert OTIO::opentimelineio)

# --- REAPER plugin ---
add_library(reaper_otio_convert MODULE src/main.cpp)
target_link_libraries(reaper_otio_convert PRIVATE otio_convert_lib)

if(APPLE)
    set_target_properties(reaper_otio_convert PROPERTIES
        PREFIX ""
    )
    # Choose suffix based on chosen arch
    if(CMAKE_OSX_ARCHITECTURES MATCHES "x86_64")
        set_target_properties(reaper_otio_convert PROPERTIES SUFFIX "-x86_64.dylib")
    else()
        set_target_properties(reaper_otio_convert PROPERTIES SUFFIX "-arm64.dylib")
    endif()
    # Save dialog (WDL_ChooseFileForSave) -- WDL ships in ReaConvert/extern
    target_sources(reaper_otio_convert PRIVATE ${REACONVERT_DIR}/extern/WDL/WDL/filebrowse.cpp)
    set_source_files_properties(${REACONVERT_DIR}/extern/WDL/WDL/filebrowse.cpp PROPERTIES LANGUAGE CXX)
    find_library(APPKIT_LIBRARY AppKit)
    find_library(FOUNDATION_LIBRARY Foundation)
    find_library(COCOA_LIBRARY Cocoa)
    target_link_libraries(reaper_otio_convert PRIVATE
        ${APPKIT_LIBRARY}
        ${FOUNDATION_LIBRARY}
        ${COCOA_LIBRARY}
    )
elseif(WIN32)
    set_target_properties(reaper_otio_convert PROPERTIES
        PREFIX ""
        SUFFIX "-x64.dll"
    )
    target_link_libraries(reaper_otio_convert PRIVATE comdlg32)
else()
    # Linux
    set_target_properties(reaper_otio_convert PROPERTIES
        PREFIX ""
        SUFFIX "-x86_64.so"
    )
    # Save dialog (WDL_ChooseFileForSave) -- WDL ships in ReaConvert/extern.
    # SWELL/X11 symbols are provided by the REAPER host at runtime; only the
    # headers are needed to compile (libx11-dev).
    target_sources(reaper_otio_convert PRIVATE ${REACONVERT_DIR}/extern/WDL/WDL/filebrowse.cpp)
    find_library(DL_LIBRARY dl)
    target_link_libraries(reaper_otio_convert PRIVATE ${DL_LIBRARY})
endif()

# Automated deployment
if(APPLE)
    set(REAPER_USER_PLUGINS "$ENV{HOME}/Library/Application Support/REAPER/UserPlugins")
elseif(WIN32)
    set(REAPER_USER_PLUGINS "$ENV{APPDATA}/REAPER/UserPlugins")
elseif(UNIX)
    set(REAPER_USER_PLUGINS "$ENV{HOME}/.config/REAPER/UserPlugins")
endif()

if(REAPER_USER_PLUGINS)
    add_custom_command(TARGET reaper_otio_convert POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${REAPER_USER_PLUGINS}"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:reaper_otio_convert> "${REAPER_USER_PLUGINS}/$<TARGET_FILE_NAME:reaper_otio_convert>"
        COMMENT "Copying reaper_otio_convert to ${REAPER_USER_PLUGINS}"
        VERBATIM
    )
endif()

# --- Standalone CLI / Diagnostic tool ---
# reaper_sdk_mock.cpp provides the REAPER API globals (with dummy behavior)
# so the tool can run outside REAPER.
add_executable(otio_convert src/standalone.cpp src/reaper_sdk_mock.cpp)
target_link_libraries(otio_convert PRIVATE otio_convert_lib)
