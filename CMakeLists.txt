# Documentation: Some useful options: cmake [options] [path to CMakeLists.txt]
# helpful cmake options:
# -DCMAKE_CXX_COMPILER=clang++ (setting the used C++ compiler)
# -DCMAKE_BUILD_TYPE=Debug (default Release)
# -DCMAKE_VERBOSE_MAKEFILE=ON (default OFF)
# -DCMAKE_PREFIX_PATH=[paths where additionally to search for libraries etc]
#
# petrack options:
# -DUSE_3RD_PARTY=ON (default ON on Windows, OFF else) use the libraries provided in 3rdparty
# -DBUILD_UNIT_TESTS=ON (default ON) for unit tests
# -DBUILD_BUNDLE=ON (default OFF) builds a MacOS Bundle for deployment
# -DFAIL_ON_WARNINGS=ON (default OFF) use Werror when building (for CI builds!)
#
################################################################################
# Project setup
################################################################################
cmake_minimum_required(VERSION 3.18 FATAL_ERROR)
project(petrack LANGUAGES CXX VERSION 1.2.3)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake_modules")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(helper_functions)
include(FindOrBuildHDF5)
include(BuildHiGHS)

# Set default build type to release
set(default_build_type "Release")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to '${default_build_type}' as none was specified.")
  set(CMAKE_BUILD_TYPE "${default_build_type}" CACHE
      STRING "Choose the type of build." FORCE)
endif()

check_prefix_path()

include(CMakeDependentOption)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# use, i.e. don't skip the full RPATH for the build tree
set(CMAKE_SKIP_BUILD_RPATH FALSE)

# when building, don't use the install RPATH already
# (but later on when installing)
set(CMAKE_BUILD_WITH_INSTALL_RPATH FALSE)
set(CMAKE_INSTALL_RPATH @executable_path/../Frameworks)

# add the automatically determined parts of the RPATH
# which point to directories outside the build tree to the install RPATH
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)
################################################################################
# Optional features
################################################################################
option(TRICLOPS "Use Point Grey's Triclops SDK and enable stereo support" OFF)
print_var(TRICLOPS)

option(BUILD_UNIT_TESTS "Build catch2 unit tests" OFF)
print_var(BUILD_UNIT_TESTS)

CMAKE_DEPENDENT_OPTION(USE_3RD_PARTY "Use the default libraries provided in 3rd party" ON WIN32 OFF)
print_var(USE_3RD_PARTY)

option(BUILD_BUNDLE "Builds a MacOS Bundle for deployment" OFF)
print_var(BUILD_BUNDLE)

option(FAIL_ON_WARNINGS "Handle compiler warnings as error (for CI use)" OFF)
print_var(FAIL_ON_WARNINGS)

option(USE_PCH "Use precompiled headers to speed up compilation" ON)
print_var(USE_PCH)

option(USE_LLD "Use the lld linker if it is installed (faster linking)" ON)
print_var(USE_LLD)

################################################################################
# Compilation flags
################################################################################
# Note: Setting global compile flags via CMAKE_CXX_FLAGS has the drawback that
#       generator expressions cannot be used. This leads to all kind of
#       conditional adding of flags. It is generally preferable to use generator
#       expresssions.
#
# WARNING: Do not break the lines, each option has to be on its own line or
#          CMake will enclose multiple flags in '' which the compiler then
#          treats as a single flag and does not understand.
list(APPEND COMMON_COMPILE_OPTIONS
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>:-Wall>
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>:-Wextra>
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>:-fdiagnostics-color=always>
    $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>:-pedantic>
    $<$<AND:$<BOOL:${FAIL_ON_WARNINGS}>,$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>>:-Werror>
    $<$<CXX_COMPILER_ID:MSVC>:/W3>
    $<$<CXX_COMPILER_ID:MSVC>:/EHsc>
    $<$<CXX_COMPILER_ID:MSVC>:/permissive->
    $<$<AND:$<BOOL:${FAIL_ON_WARNINGS}>,$<CXX_COMPILER_ID:MSVC>>:/WX>
)

################################################################################
# Linker
################################################################################
# lld links faster than GNU ld. Use only if installed. Otherwise the default 
# linker is used.
# Note: Result is cached, delete LLD_AVAILABLE from the cache after
#       installing lld.
set(PETRACK_LINK_OPTIONS "")
if(USE_LLD AND NOT MSVC AND NOT APPLE)
  include(CheckLinkerFlag)
  check_linker_flag(CXX "-fuse-ld=lld" LLD_AVAILABLE)
  if(LLD_AVAILABLE)
    list(APPEND PETRACK_LINK_OPTIONS "-fuse-ld=lld")
    message(STATUS "Linking with lld")
  else()
    message(STATUS "lld not found, linking with the default linker")
  endif()
endif()

################################################################################
# Precompiled headers
################################################################################
# Only (rarely changing) third-party headers belong here, otherwise every change
# to a listed header triggers a full rebuild. logger.h is the exception: it only
# includes third-party headers and has to define SPDLOG_ACTIVE_LEVEL before
# spdlog is included.
list(APPEND PETRACK_PCH_HEADERS
    <QApplication>
    <QColor>
    <QDomDocument>
    <QDomElement>
    <QFileInfo>
    <QGraphicsItem>
    <QGraphicsObject>
    <QImage>
    <QList>
    <QMainWindow>
    <QObject>
    <QPainter>
    <QPen>
    <QPixmap>
    <QRegularExpression>
    <QString>
    <QTextStream>
    <QWidget>
    <opencv2/opencv.hpp>
    <ezc3d_all.h>
    <qwt_plot.h>
    "${CMAKE_SOURCE_DIR}/src/util/logger.h"
    <cmath>
    <memory>
    <optional>
    <string>
    <utility>
    <vector>
)

################################################################################
# Check some compile options if allowed
################################################################################
# Using the default 3rd party libraries only allowed on Windows with MinGW
if (USE_3RD_PARTY AND NOT (WIN32 AND MINGW))
  message(FATAL_ERROR "The provided 3rd party libraries can only be used on
  Windows with the MinGW compiler. Please install the required libraries
  yourself." )
endif()

## Stero currently only allowed on windows
if (TRICLOPS AND NOT WIN32)
  message(FATAL_ERROR "Currently the stereo feature is only supported on windows.")
endif()

if (NOT APPLE AND BUILD_BUNDLE)
  message(WARNING "The BUILD_BUNDLE is only available on MacOS. And will be ignored otherwise.")
endif()

################################################################################
# Dependencies
################################################################################
# spdlog
add_subdirectory(deps/spdlog)

# ezc3d
set(DUMMY ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS FALSE CACHE BOOL "Choose if build should be a dynamic or static library")
add_subdirectory(deps/ezc3d/ EXCLUDE_FROM_ALL)
# disbale warnings for ezc3d on MSVC
target_compile_options(ezc3d PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/w>)
set(BUILD_SHARED_LIBS ${DUMMY})

# HDF5
find_or_build_hdf5()
# HiGHS
build_highs()

# if win32 and mingw use in 3rd party
if (USE_3RD_PARTY)
  # Setting path to OpenCV
  set(OpenCV_DIR "${CMAKE_SOURCE_DIR}/3rdparty/windows/opencv-5.1.0")

  # Setting path to QWT
  set(QWT_ROOT_DIR "${CMAKE_SOURCE_DIR}/3rdparty/windows/Qwt-6.3.0")
  set(QWT_INCLUDE_DIR "${QWT_ROOT_DIR}/include")
  set(QWT_LIBRARY "${QWT_ROOT_DIR}/lib/libqwt.a")
endif ()

# Qt
find_package(
  Qt6 6.8.3
  COMPONENTS Widgets OpenGL OpenGLWidgets Xml Core PrintSupport Concurrent Test
  REQUIRED
)
message("Building with Qt${QT_DEFAULT_MAJOR_VERSION} (${Qt6Core_VERSION_STRING})")

# OpenCV
find_package(
        OpenCV 5
        COMPONENTS core calib geometry stereo video videoio highgui imgproc objdetect dnn
        REQUIRED
)
message("Building with OpenCV${OpenCV_VERSION_MAJOR} (${OpenCV_VERSION})")

# QWT
find_package(Qwt REQUIRED)

#**********************************************************
# Qt and Misc Stuff                                       *
#**********************************************************
set(CMAKE_AUTOUIC ON)
list(APPEND CMAKE_AUTOUIC_SEARCH_PATHS
    "${CMAKE_SOURCE_DIR}/src/ui/dialogs"
    "${CMAKE_SOURCE_DIR}/src/ui/helper"
    "${CMAKE_SOURCE_DIR}/src/ui/main-windows"
    "./src")
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(AUTOGEN_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/${NAME}_autogen")

#**********************************************************
# Create library and executable                           *
#**********************************************************
get_git_info()
add_library(petrack_core STATIC)

set(author_file "${CMAKE_SOURCE_DIR}/.zenodo.json")

if (BUILD_BUNDLE)
    set(app_icon_macos "${CMAKE_SOURCE_DIR}/petrack.icns" "${CMAKE_SOURCE_DIR}/qt.conf")

    set_source_files_properties(${app_icon_macos} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    set_source_files_properties("${author_file}" PROPERTIES MACOSX_PACKAGE_LOCATION "MacOS")

    add_executable(petrack
        MACOSX_BUNDLE
        src/main.cpp ${app_icon_macos} ${author_file}
    )
else()
    configure_file("${author_file}" "${CMAKE_CURRENT_BINARY_DIR}" COPYONLY)

    add_executable(petrack
        src/main.cpp
    )
endif()

target_link_libraries(petrack PRIVATE petrack_core git-info)
target_compile_definitions(petrack PUBLIC PETRACK_VERSION="${PROJECT_VERSION}")
target_compile_definitions(petrack PUBLIC COMPILE_OS="${CMAKE_SYSTEM_NAME}")
target_link_options(petrack PRIVATE ${PETRACK_LINK_OPTIONS})

target_compile_options(petrack_core PRIVATE ${COMMON_COMPILE_OPTIONS})
target_compile_definitions(petrack_core PUBLIC COMPILE_OS="${CMAKE_SYSTEM_NAME}")
if(USE_PCH)
  target_precompile_headers(petrack_core PRIVATE ${PETRACK_PCH_HEADERS})
endif()

#**********************************************************
# Linking Qt                                              *
#**********************************************************
target_link_libraries(petrack_core PUBLIC
  Qt6::Widgets
  Qt6::OpenGL
  Qt6::OpenGLWidgets
  Qt6::Xml
  Qt6::Core
  Qt6::PrintSupport
  Qt6::Concurrent
)

target_include_directories(petrack_core PRIVATE "${CMAKE_SOURCE_DIR}/ui")

#*****************************************************************
# Linking OpenCV                                                 *
#*****************************************************************
# Debug Version of slows our debug down to a unusable degree
# so link to release always (not possible on MSVC due to
# debug crt and release crt not being compatible)
if(NOT ${MSVC})
    set_target_properties(${OpenCV_LIBS} PROPERTIES
        MAP_IMPORTED_CONFIG_DEBUG RELEASE
        MAP_IMPORTED_CONFIG_RELWITHDEBINFO RELEASE)
endif()
target_link_libraries(petrack_core PUBLIC ${OpenCV_LIBS})
#*****************************************************************
# Linking QWT                                                    *
#*****************************************************************
target_compile_definitions(
  petrack_core PRIVATE
  $<$<AND:$<PLATFORM_ID:Windows>,$<BOOL:USE_3RD_PARTY>>:QWT QWT_DLL>)

target_include_directories(petrack_core PUBLIC "${QWT_INCLUDE_DIR}")
target_link_libraries(petrack_core PUBLIC Qwt::Qwt)

#*****************************************************************
# Linking spdlog                                                    *
#*****************************************************************
target_link_libraries(petrack_core PUBLIC spdlog::spdlog)
target_link_libraries(petrack PUBLIC spdlog::spdlog)

#*****************************************************************
# Linking ezc3d                                                  *
#*****************************************************************
target_link_libraries(petrack_core PUBLIC ezc3d)

#*****************************************************************
# Linking hdf5                                             *
#*****************************************************************
target_link_libraries(petrack_core PUBLIC hdf5-static hdf5_cpp-static)
target_include_directories(petrack_core PUBLIC "${CMAKE_SOURCE_DIR}/deps/hdf5/src" "${CMAKE_SOURCE_DIR}/deps/hdf5/c++/src")

#*************************************************************
# Linking HiGHS                                              *
#*************************************************************
target_link_libraries(petrack_core PUBLIC highs)

#*************************************************************
# Handling of Options                                        *
#*************************************************************

# WIN32 steht für Windows allgemein, nicht nur 32Bit
if(WIN32)
  target_link_libraries(petrack_core PUBLIC psapi)
endif(WIN32)

################################################################################
# petrack_core unit tests
################################################################################
if(BUILD_UNIT_TESTS)
    enable_testing()
    add_subdirectory("${CMAKE_SOURCE_DIR}/deps/Catch2")
    add_subdirectory("${CMAKE_SOURCE_DIR}/deps/trompeloeil")

    add_subdirectory(${CMAKE_SOURCE_DIR}/tests/unit_test)
    # Note: no git-info here, the tests do not use it and its definitions
    #       change with every commit, triggering a rebuild of all tests
    target_link_libraries(petrack_tests PRIVATE petrack_core)

    target_compile_definitions(petrack_tests PUBLIC PETRACK_VERSION="${PROJECT_VERSION}")

    target_link_libraries(petrack_tests PRIVATE Catch2::Catch2WithMain Qt6::Test trompeloeil::trompeloeil)
    target_include_directories(petrack_tests PRIVATE
      "${CMAKE_CURRENT_BINARY_DIR}/petrack_core_autogen/include")
    target_link_options(petrack_tests PRIVATE ${PETRACK_LINK_OPTIONS})

    # Separate PCH as the compile flags differ from petrack_core (no REUSE_FROM)
    if(USE_PCH)
      target_precompile_headers(petrack_tests PRIVATE
        ${PETRACK_PCH_HEADERS}
        <catch2/catch_test_macros.hpp>
        <catch2/catch_approx.hpp>
      )
    endif()
endif(BUILD_UNIT_TESTS)

#**************************************************************
# SOURCES                                                     *
#**************************************************************
add_subdirectory(src)

target_sources(petrack PRIVATE
  petrack.rc
  icons/icons.qrc
)

if(TRICLOPS)
  message("Stereo enabled! (PGR)")
  target_compile_definitions(petrack_core PRIVATE TRICLOPS)

  target_link_libraries(petrack_core PUBLIC avifil32 msvfw32 pnmutils_v100)
  target_link_libraries(petrack_core PUBLIC triclops_v100)
  target_link_directories(petrack_core PUBLIC  3rdparty/windows/triclops-3.4/bin64/)
  target_link_directories(petrack_core PUBLIC 3rdparty/windows/triclops-3.4/lib64/)
  target_include_directories(petrack_core PRIVATE 3rdparty/windows/triclops-3.4/include)
  target_include_directories(petrack_core PRIVATE 3rdparty/avifile)
  target_sources(petrack_core PRIVATE 3rdparty/avifile/pgrAviFile.cpp 3rdparty/avifile/pgrAviFile.h)
endif()


#####################################################
# Installer                                         #
#####################################################
include(install_helper)
