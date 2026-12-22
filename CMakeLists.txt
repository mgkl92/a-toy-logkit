cmake_minimum_required(VERSION 3.20)
project(mgkl_logkit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(mgkl_logkit STATIC
  src/log.cc
  src/registry.cc
  src/default_logger.cc
)
add_library(mgkl::logkit ALIAS mgkl_logkit)
target_include_directories(mgkl_logkit PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)
target_include_directories(mgkl_logkit PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(mgkl_logkit PUBLIC Threads::Threads)
target_compile_features(mgkl_logkit PUBLIC cxx_std_20)

if(MSVC)
  target_compile_options(mgkl_logkit PRIVATE /W4)
else()
  target_compile_options(mgkl_logkit PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(MGKL_LOGKIT_BUILD_TESTS "Build mgkl-logkit tests" ON)
option(MGKL_LOGKIT_BUILD_EXAMPLES "Build mgkl-logkit examples" ON)
option(MGKL_LOGKIT_WITH_SPDLOG "Build the optional spdlog adapter" OFF)
option(MGKL_LOGKIT_WITH_GLOG "Build the optional glog adapter" OFF)

if(MGKL_LOGKIT_WITH_SPDLOG)
  find_package(spdlog CONFIG REQUIRED)
  add_library(mgkl_logkit_spdlog STATIC src/adapter/spdlog.cc)
  add_library(mgkl::logkit_spdlog ALIAS mgkl_logkit_spdlog)
  target_link_libraries(mgkl_logkit_spdlog PUBLIC mgkl_logkit)
  target_link_libraries(mgkl_logkit_spdlog PRIVATE spdlog::spdlog)
  target_include_directories(mgkl_logkit_spdlog PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  )
  target_include_directories(mgkl_logkit_spdlog PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
  )
endif()

if(MGKL_LOGKIT_WITH_GLOG)
  find_package(glog CONFIG REQUIRED)
  add_library(mgkl_logkit_glog STATIC src/adapter/glog.cc)
  add_library(mgkl::logkit_glog ALIAS mgkl_logkit_glog)
  target_link_libraries(mgkl_logkit_glog PUBLIC mgkl_logkit)
  target_link_libraries(mgkl_logkit_glog PRIVATE glog::glog)
  target_include_directories(mgkl_logkit_glog PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  )
  target_include_directories(mgkl_logkit_glog PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
  )
endif()

if(MGKL_LOGKIT_BUILD_TESTS)
  enable_testing()
  add_executable(mgkl_logkit_tests tests/log_test.cc)
  target_link_libraries(mgkl_logkit_tests PRIVATE mgkl_logkit)
  target_include_directories(mgkl_logkit_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
  )
  if(MSVC)
    target_compile_options(mgkl_logkit_tests PRIVATE /W4)
  else()
    target_compile_options(mgkl_logkit_tests PRIVATE
      -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME mgkl_logkit_tests COMMAND mgkl_logkit_tests)
endif()

if(MGKL_LOGKIT_BUILD_EXAMPLES)
  add_executable(mgkl_logkit_example examples/basic.cc)
  target_link_libraries(mgkl_logkit_example PRIVATE mgkl_logkit)
endif()
