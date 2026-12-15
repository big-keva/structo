cmake_minimum_required(VERSION 3.10)
project(structo)

find_package(MoonyCode QUIET)

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)

if(MSVC)
  add_compile_options(-D_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-fPIC)
  add_compile_options(-mfpmath=sse -fstack-protector-all -g
	-W -Wall -Wextra -Wcast-align -pedantic -Wfloat-equal -Wpointer-arith -Wformat-security
	-Wmissing-format-attribute -Wformat=1 -Wwrite-strings -Wcast-align -Wno-long-long
	-Woverloaded-virtual -Wno-suggest-attribute=format)

  if (SANITIZE_ENABLED)
	add_compile_options(-fsanitize=address -fsanitize=pointer-compare -fsanitize=pointer-subtract -fsanitize=leak)
	add_link_options(-fsanitize=address)
  endif()

  if (PROFILER_ENABLED)
	add_compile_options(-p -pg)
	add_link_options(-p -pg)
  endif()
endif()

include_directories(
	./
	contrib)

message(STATUS "Include directories: " ${INCLUDE_DIRECTORIES})

if (NOT TARGET mtc)
	add_subdirectory(contrib/mtc)
endif()

if (NOT TARGET DeliriX)
	add_subdirectory(contrib/DeliriX)
endif()

add_library(structo
  src/primes.cpp

  src/context/lemmatizer.cpp
  src/context/index-keys.cpp
  src/context/x-contents.cpp
  src/context/fields-man.cpp
  src/context/processor.cpp
  src/context/pack-format.cpp
  src/context/pack-images.cpp

  src/enquote/quotations.cpp

  src/indexer/chain-entities.cpp
  src/indexer/commit-contents.cpp
  src/indexer/contents-index-merger.cpp
  src/indexer/contents-list.cpp
  src/indexer/dynamic-contents.cpp
  src/indexer/index-layers.cpp
  src/indexer/layered-contents.cpp
  src/indexer/merger-contents.cpp
  src/indexer/override-entities.cpp
  src/indexer/static-contents.cpp
  src/indexer/strmatch.cpp

  src/queries/parser.cpp

  src/queries/queries.cpp
  src/queries/query-terms.cpp
  src/queries/query-tools.cpp

  src/queries/rich-rankers.cpp

  src/queries/queries-base.cpp
  src/queries/queries-rich.cpp
  src/queries/queries-mini.cpp

  src/storage/posix-fs-output.cpp
  src/storage/posix-fs-serial.cpp
  src/storage/posix-fs-storage.cpp
  src/storage/posix-fs-policies.cpp
  src/storage/posix-fs-dump-store.cpp
  src/storage/linux-fs-output-direct.cpp)

target_link_libraries(structo
  uring)

add_subdirectory(tests)
add_subdirectory(utils)

add_subdirectory(samples)
