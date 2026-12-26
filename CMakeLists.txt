cmake_minimum_required(VERSION 3.24)
project(Soundboy VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(SOUNDBOY_VERSION "${PROJECT_VERSION}-poc.1")
set(SOUNDBOY_COMMIT "local" CACHE STRING "Source revision")

# Only miniaudio's core and rate converter are used. No runtime downloads.
set(ma_dir "${CMAKE_BINARY_DIR}/third_party")
file(MAKE_DIRECTORY "${ma_dir}")
file(DOWNLOAD
  "https://raw.githubusercontent.com/mackron/miniaudio/877ea4a7c2601c7b0f2a44e83dfac42e6470fea6/miniaudio.h"
  "${ma_dir}/miniaudio.h"
  EXPECTED_HASH SHA256=6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e
  TLS_VERIFY ON TIMEOUT 90)
add_library(rate_converter STATIC src/miniaudio.cpp)
target_include_directories(rate_converter SYSTEM PUBLIC "${ma_dir}")
target_compile_definitions(rate_converter PUBLIC MA_NO_DEVICE_IO MA_NO_THREADING
  MA_NO_ENGINE MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH MA_NO_DECODING MA_NO_ENCODING
  MA_NO_GENERATION MA_NO_WAV MA_NO_MP3 MA_NO_FLAC)
add_library(mixer STATIC src/mixer.cpp)
target_include_directories(mixer PUBLIC src)
target_link_libraries(mixer PUBLIC rate_converter)
if(WIN32)
  if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a 64-bit Windows toolchain")
  endif()
  enable_language(RC)
  configure_file(src/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
  add_executable(Soundboy WIN32 src/app.cpp src/audio.cpp "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
  target_compile_definitions(Soundboy PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
    _WIN32_WINNT=0x0A00 SOUNDBOY_VERSION=L"${SOUNDBOY_VERSION}" SOUNDBOY_COMMIT=L"${SOUNDBOY_COMMIT}")
  target_link_libraries(Soundboy PRIVATE mixer ole32 uuid ksuser avrt comctl32 user32)
  if(MSVC)
    target_compile_options(Soundboy PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/permissive->")
    target_link_options(Soundboy PRIVATE /MANIFEST:NO)
  elseif(MINGW)
    target_link_options(Soundboy PRIVATE -municode -static)
  endif()
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(mixer_tests tests/mixer_tests.cpp)
  target_link_libraries(mixer_tests PRIVATE mixer)
  add_test(NAME mixer COMMAND mixer_tests)
endif()
