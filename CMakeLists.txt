cmake_minimum_required(VERSION 3.22)
project(FxSoundLinux LANGUAGES CXX)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3>=1.0)

add_executable(fxsound-linux-route src/pipewire/dry_route.cpp)
target_compile_features(fxsound-linux-route PRIVATE cxx_std_17)
target_link_libraries(fxsound-linux-route PRIVATE PkgConfig::PIPEWIRE)
target_compile_options(fxsound-linux-route PRIVATE -Wall -Wextra -Wpedantic)
