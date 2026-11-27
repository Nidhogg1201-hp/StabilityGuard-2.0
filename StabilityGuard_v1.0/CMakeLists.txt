cmake_minimum_required(VERSION 3.21)
project(StabilityGuard VERSION 1.0.0 LANGUAGES CXX)
if(NOT WIN32)
  message(FATAL_ERROR "Build StabilityGuard on Windows with MSVC x64.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "StabilityGuard requires a 64-bit toolchain.")
endif()
add_library(StabilityGuard SHARED src/StabilityGuard.cpp src/exports.def)
target_compile_features(StabilityGuard PRIVATE cxx_std_17)
target_compile_definitions(StabilityGuard PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(StabilityGuard PRIVATE /W4 /permissive- /EHsc)
target_link_libraries(StabilityGuard PRIVATE Psapi)
set_target_properties(StabilityGuard PROPERTIES
  OUTPUT_NAME "StabilityGuard"
  PREFIX ""
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/package/Data/F4SE/Plugins"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/package/Data/F4SE/Plugins"
)
add_custom_command(TARGET StabilityGuard POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/Data" "${CMAKE_BINARY_DIR}/package/Data"
  COMMENT "Staging Stability Guard Data files")
