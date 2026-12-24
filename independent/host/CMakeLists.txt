cmake_minimum_required(VERSION 3.20)
project(independent_host LANGUAGES CXX)
find_package(wxWidgets REQUIRED COMPONENTS base core aui)
include(${wxWidgets_USE_FILE})
set(OPENCPN_API_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../include" CACHE PATH
    "Directory containing the matching OpenCPN ocpn_plugin.h")
add_library(independent_host_pi SHARED host.cpp module.cpp)
target_compile_features(independent_host_pi PRIVATE cxx_std_17)
target_include_directories(independent_host_pi PRIVATE ${OPENCPN_API_DIR} ../../include)
target_compile_definitions(independent_host_pi PRIVATE OCPN_STANDALONE_ADAPTER)
target_link_libraries(independent_host_pi PRIVATE ${wxWidgets_LIBRARIES})
set_target_properties(independent_host_pi PROPERTIES CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)
if(WIN32)
  find_library(OPENCPN_IMPORT_LIBRARY opencpn REQUIRED)
  target_link_libraries(independent_host_pi PRIVATE ${OPENCPN_IMPORT_LIBRARY})
elseif(APPLE)
  target_link_options(independent_host_pi PRIVATE -undefined dynamic_lookup)
endif()

include(CTest)
set(TIDE_TEST_DIR "" CACHE PATH "Directory with built zOfflineTides and synthetic fixture")
if(BUILD_TESTING AND TIDE_TEST_DIR)
  enable_language(C)
  foreach(bad IN ITEMS ShortTable BadInit)
    add_library(${bad} MODULE bad_module.c)
    target_include_directories(${bad} PRIVATE ../../include)
    set_target_properties(${bad} PROPERTIES PREFIX "" SUFFIX ".ocpnmod")
  endforeach()
  target_compile_definitions(ShortTable PRIVATE SHORT_TABLE)
  add_executable(lifecycle lifecycle.cpp module.cpp)
  target_compile_features(lifecycle PRIVATE cxx_std_17)
  target_include_directories(lifecycle PRIVATE ../../include)
  target_link_libraries(lifecycle PRIVATE ${wxWidgets_LIBRARIES})
  if(EXISTS "${TIDE_TEST_DIR}/zPosition.ocpnmod")
    add_test(NAME lifecycle COMMAND lifecycle $<TARGET_FILE:ShortTable>
      $<TARGET_FILE:BadInit> "${TIDE_TEST_DIR}/zPosition.ocpnmod"
      "${TIDE_TEST_DIR}/zOfflineTides.ocpnmod" "${TIDE_TEST_DIR}/synthetic.xtdt")
  endif()
  add_executable(series_check series_check.cpp module.cpp)
  target_compile_features(series_check PRIVATE cxx_std_17)
  target_include_directories(series_check PRIVATE ../../include)
  target_link_libraries(series_check PRIVATE ${wxWidgets_LIBRARIES})
  add_test(NAME series_check COMMAND ${CMAKE_COMMAND}
    "-DCHECK=$<TARGET_FILE:series_check>"
    "-DMODULE=${TIDE_TEST_DIR}/zOfflineTides.ocpnmod"
    "-DFIXTURE=${TIDE_TEST_DIR}/synthetic.xtdt"
    "-DREFERENCE=${TIDE_TEST_DIR}/tide_reference${CMAKE_EXECUTABLE_SUFFIX}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/compare.cmake)
endif()
