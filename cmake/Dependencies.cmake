include(FetchContent)

find_package(ZLIB REQUIRED)
find_package(EXPAT REQUIRED)
find_package(Threads REQUIRED)

# libosmium and protozero are header-only. SOURCE_SUBDIR names a directory that
# does not exist, so CMake downloads them without running their own builds.
FetchContent_Declare(protozero
  URL https://github.com/mapbox/protozero/archive/refs/tags/v1.8.2.tar.gz
  URL_HASH SHA256=68d1df951b4d8397355c8fc9ffed40d9c06282a877fe847403feac6edcee3ef1
  SOURCE_SUBDIR headers-only)
FetchContent_Declare(libosmium
  URL https://github.com/osmcode/libosmium/archive/refs/tags/v2.23.1.tar.gz
  URL_HASH SHA256=eb47d8163396c73870dbf27819dcadda0c56f0191935c4f8659d1e61b261552f
  SOURCE_SUBDIR headers-only)
FetchContent_MakeAvailable(protozero libosmium)

add_library(osmium_headers INTERFACE)
target_include_directories(osmium_headers SYSTEM INTERFACE
  ${libosmium_SOURCE_DIR}/include ${protozero_SOURCE_DIR}/include)
target_link_libraries(osmium_headers INTERFACE
  ZLIB::ZLIB EXPAT::EXPAT Threads::Threads)

if(BUILD_TESTING OR NOT DEFINED BUILD_TESTING)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
    URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5)
  FetchContent_MakeAvailable(googletest)
endif()
