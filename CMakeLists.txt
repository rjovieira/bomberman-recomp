# bomberman-recomp: Bomberman (PSP, ULES00469) statically recompiled.
# Run ./setup.sh <iso> first: it extracts the disc to data/ and the C to gen/.
cmake_minimum_required(VERSION 3.16)
project(bomberman_recomp C)

# Bomberman starts its game loop on a guest thread; inline mode stalls.
set(PSPRECOMP_REAL_THREADS ON CACHE BOOL "" FORCE)
add_subdirectory(psprecomp)

# SDL3: the system's if there is one, else built from the release source
# (always on Android, where the Java glue comes from that same source).
set(SDL3_VERSION 3.4.22)
if(NOT ANDROID)
    find_package(SDL3 ${SDL3_VERSION} CONFIG QUIET)
endif()
if(NOT SDL3_FOUND)
    include(FetchContent)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VERSION}/SDL3-${SDL3_VERSION}.tar.gz)
    FetchContent_MakeAvailable(SDL3)
endif()

file(GLOB GEN ${CMAKE_SOURCE_DIR}/gen/*.c)
if(NOT GEN)
    message(FATAL_ERROR "gen/ is empty -- run ./setup.sh <path-to-iso> first")
endif()

if(ANDROID)
    add_library(bomberman SHARED src/main.c ${GEN})   # SDLActivity loads libmain.so
    set_target_properties(bomberman PROPERTIES OUTPUT_NAME main)
else()
    add_executable(bomberman WIN32 MACOSX_BUNDLE src/main.c ${GEN})
    set_target_properties(bomberman PROPERTIES MACOSX_BUNDLE FALSE)   # a plain binary; see README
endif()
target_include_directories(bomberman PRIVATE ${CMAKE_SOURCE_DIR}/gen)
target_link_libraries(bomberman PRIVATE psprecomp SDL3::SDL3)
# Generated code: warnings are the recompiler's business, not ours. The
# registration unit defines 35,000 thunks, past COFF's default section limit.
if(MSVC)
    set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "/bigobj;/w")
elseif(WIN32)
    set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "-w;-Wa,-mbig-obj")
else()
    set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "-w")
endif()
if(MINGW)   # no libgcc/libwinpthread DLLs to ship: only SDL3.dll goes beside the exe
    target_link_options(bomberman PRIVATE -static)
endif()
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET bomberman POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:bomberman>)
endif()

# Bring-up: function-entry tracing, so a bad access names its function.
option(BOMBERMAN_TRACE "Build the game with PSPRECOMP_TRACE" OFF)
if(BOMBERMAN_TRACE)
    target_compile_definitions(bomberman PRIVATE PSPRECOMP_TRACE)
endif()
