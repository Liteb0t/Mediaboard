# Copyright (c) 2026, Fuze.page
# Fuze Human-oriented License v1
cmake_minimum_required(VERSION 4.2 FATAL_ERROR)

project(Mediaboard
  VERSION 0.3
  DESCRIPTION "Chat server with file-sharing and advanced permissions"
  LANGUAGES C CXX
  HOMEPAGE_URL "https://fuze.page/software/mediaboard"
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread") # Required on FreeBSD
set(CMAKE_EXPORT_COMPILE_COMMANDS 1) # writes compile_commands.json for clangd to use
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(SODIUM_DISABLE_TESTS ON)
option(FUZEDBI_USE_POSTGRES "Use PostgreSQL interface instead of SQLite" OFF)
option(WITH_MAGICK "Compile with ImageMagick support" ON)
option(WITH_WEBRTC "Compile with libdatachannel" ON)
option(WITH_ASAN "Build with AddressSanitizer" OFF)
if(WITH_ASAN)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()
include(GNUInstallDirs)

# Find dependencies sneeded by the project
cmake_policy(SET CMP0167 NEW) # use BoostConfig.cmake instead of legacy FindBoost, for CMake < 3.30
find_package(Boost 1.88 COMPONENTS json process program_options REQUIRED)

set(data_destination "share")
add_subdirectory(dependencies)
add_subdirectory(Installer)
# add_subdirectory(Manager)
add_subdirectory(Server)
add_subdirectory(assets)
# add_subdirectory(frontend)

# Bundles dependencies in AppImage (into ../lib relative to bin location)
# https://cmake.org/cmake/help/v4.2/cpack_gen/appimage.html
#[=[
install(CODE [[
    file(GET_RUNTIME_DEPENDENCIES
        EXECUTABLES $<TARGET_FILE:MediaboardServer>
        RESOLVED_DEPENDENCIES_VAR resolved_deps
    )

    foreach(dep ${resolved_deps})
        # copy the symlink
        file(COPY ${dep} DESTINATION ${CMAKE_INSTALL_PREFIX}/lib)

        # Resolve the real path of the dependency (follows symlinks)
        file(REAL_PATH ${dep} resolved_dep_path)

        # Copy the resolved file to the destination
        file(COPY ${resolved_dep_path} DESTINATION ${CMAKE_INSTALL_PREFIX}/lib)
    endforeach()
]])
]=]
set_target_properties(MediaboardServer PROPERTIES
  INSTALL_RPATH "$ORIGIN/../lib")
## testing this out

set(CPACK_GENERATOR AppImage TGZ) # a list. can add more formats:
# https://cmake.org/cmake/help/v4.2/manual/cpack.1.html
#  'The command `cpack --help` prints a list of generators supported for the target platform'


set(CPACK_PACKAGE_ICON "page.fuze.Mediaboard.png")
include(CPack)
# What was this for again?
# unset(FUZEDBI_USE_POSTGRES CACHE)
