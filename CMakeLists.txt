cmake_minimum_required(VERSION 3.20)
project(mgkl_logkit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

set(MGKL_LOGKIT_BACKEND "default" CACHE STRING
  "Backend to build: default, spdlog, or glog")
set_property(CACHE MGKL_LOGKIT_BACKEND PROPERTY STRINGS default spdlog glog)
string(TOLOWER "${MGKL_LOGKIT_BACKEND}" MGKL_LOGKIT_BACKEND_LOWER)

set(MGKL_LOGKIT_BACKEND_SOURCE "")
set(MGKL_LOGKIT_BACKEND_LIBRARIES "")
if(MGKL_LOGKIT_BACKEND_LOWER STREQUAL "default")
  set(MGKL_LOGKIT_BACKEND_SOURCE src/backend/default_backend.cc)
elseif(MGKL_LOGKIT_BACKEND_LOWER STREQUAL "spdlog")
  find_package(spdlog CONFIG REQUIRED)
  set(MGKL_LOGKIT_BACKEND_SOURCE src/backend/spdlog_backend.cc)
  set(MGKL_LOGKIT_BACKEND_LIBRARIES spdlog::spdlog)
elseif(MGKL_LOGKIT_BACKEND_LOWER STREQUAL "glog")
  find_package(glog CONFIG REQUIRED)
  set(MGKL_LOGKIT_BACKEND_SOURCE src/backend/glog_backend.cc)
  set(MGKL_LOGKIT_BACKEND_LIBRARIES glog::glog)
else()
  message(FATAL_ERROR
    "MGKL_LOGKIT_BACKEND must be one of: default, spdlog, glog")
endif()

add_library(mgkl_logkit STATIC
  src/logger.cc
  ${MGKL_LOGKIT_BACKEND_SOURCE}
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
if(MGKL_LOGKIT_BACKEND_LIBRARIES)
  target_link_libraries(mgkl_logkit PRIVATE ${MGKL_LOGKIT_BACKEND_LIBRARIES})
endif()
target_compile_features(mgkl_logkit PUBLIC cxx_std_20)

if(MSVC)
  target_compile_options(mgkl_logkit PRIVATE /W4)
else()
  target_compile_options(mgkl_logkit PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(MGKL_LOGKIT_BUILD_TESTS "Build mgkl-logkit tests" ON)
option(MGKL_LOGKIT_BUILD_EXAMPLES "Build mgkl-logkit examples" ON)

if(MGKL_LOGKIT_BUILD_TESTS)
  enable_testing()
  add_executable(mgkl_logkit_tests tests/logger_test.cc)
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

  if(MGKL_LOGKIT_BACKEND_LOWER STREQUAL "default")
    add_executable(mgkl_logkit_default_backend_tests
      tests/default_backend_test.cc)
    target_link_libraries(mgkl_logkit_default_backend_tests
      PRIVATE mgkl_logkit)
    if(MSVC)
      target_compile_options(mgkl_logkit_default_backend_tests PRIVATE /W4)
    else()
      target_compile_options(mgkl_logkit_default_backend_tests PRIVATE
        -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME mgkl_logkit_default_backend_tests
      COMMAND mgkl_logkit_default_backend_tests)
  endif()
endif()

if(MGKL_LOGKIT_BUILD_EXAMPLES AND
    MGKL_LOGKIT_BACKEND_LOWER STREQUAL "default")
  add_executable(mgkl_logkit_example examples/basic.cc)
  target_link_libraries(mgkl_logkit_example PRIVATE mgkl_logkit)
endif()
