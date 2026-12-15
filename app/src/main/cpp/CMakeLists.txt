cmake_minimum_required(VERSION 3.22.1)
project(flightgear_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(FLIGHTGEAR_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/flightgear")
set(SIMGEAR_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/simgear")
set(FGOSG_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/openscenegraph")
set(FLIGHTGEAR_CJSON_ROOT "${FLIGHTGEAR_ROOT}/3rdparty/cjson")
set(CURL_ANDROID_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.android-deps/curl/prefix")
set(CURL_ANDROID_INCLUDE_DIR "${CURL_ANDROID_ROOT}/include")
set(CURL_ANDROID_LIBRARY "${CURL_ANDROID_ROOT}/lib/libcurl.a")
if(NOT EXISTS "${CURL_ANDROID_LIBRARY}")
    message(FATAL_ERROR "Android ARM64 libcurl not found at ${CURL_ANDROID_LIBRARY}; run scripts/build-curl-android.sh first.")
endif()

file(READ "${FLIGHTGEAR_ROOT}/flightgear-version" FLIGHTGEAR_VERSION)
string(STRIP "${FLIGHTGEAR_VERSION}" FLIGHTGEAR_VERSION)
string(REGEX MATCH "([0-9]+)\.([0-9]+)\.([0-9]+)" FLIGHTGEAR_VERSION_MATCH "${FLIGHTGEAR_VERSION}")
set(FLIGHTGEAR_MAJOR_VERSION "${CMAKE_MATCH_1}")
set(FLIGHTGEAR_MINOR_VERSION "${CMAKE_MATCH_2}")
set(FLIGHTGEAR_PATCH_VERSION "${CMAKE_MATCH_3}")
set(FG_DATA_DIR "${CMAKE_CURRENT_BINARY_DIR}/flightgear-data")
set(FG_BUILD_TYPE "Dev")
set(WEB_BROWSER "")
set(FG_HAVE_HLA 0)
set(FG_HAVE_DDS 0)
set(FG_HAVE_GPERFTOOLS 0)
set(FG_TEST_SUITE_DATA "")
set(sentry_api_key "")
set(ENABLE_YASIM 1)
set(ENABLE_JSBSIM 1)
set(ENABLE_IAX 0)
set(ENABLE_PLIB_JOYSTICK 0)
set(ENABLE_SWIFT 0)
set(HAVE_SENTRY 0)

set(FLIGHTGEAR_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/flightgear")
file(MAKE_DIRECTORY "${FLIGHTGEAR_GENERATED_DIR}")
configure_file("${FLIGHTGEAR_ROOT}/src/Include/config_cmake.h.in" "${FLIGHTGEAR_GENERATED_DIR}/config.h")

execute_process(
    COMMAND git -C "${FLIGHTGEAR_ROOT}" rev-parse HEAD
    OUTPUT_VARIABLE FLIGHTGEAR_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT FLIGHTGEAR_REVISION)
    set(FLIGHTGEAR_REVISION "unknown")
endif()
string(TIMESTAMP FLIGHTGEAR_BUILD_DATE "%Y-%m-%d %H:%M:%S UTC" UTC)
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/flightgearBuildId.h.in"
    "${FLIGHTGEAR_GENERATED_DIR}/flightgearBuildId.h"
    @ONLY
)

set(OSG_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/osg_generated")
set(OSG_GENERATED_STATIC_DIR "${CMAKE_CURRENT_LIST_DIR}/osg_generated")
# Force the static, Android-compatible OSG config headers to be found before
# any (possibly broken) headers in the OSG source tree, for every target.
include_directories(BEFORE "${OSG_GENERATED_STATIC_DIR}")
# file(MAKE_DIRECTORY "${OSG_GENERATED_DIR}/osg")
# file(MAKE_DIRECTORY "${OSG_GENERATED_DIR}/OpenThreads")
set(OSG_GL1_AVAILABLE 0)
set(OSG_GL2_AVAILABLE 0)
set(OSG_GL3_AVAILABLE 0)
set(OSG_GLES1_AVAILABLE 0)
set(OSG_GLES2_AVAILABLE 1)
set(OSG_GLES3_AVAILABLE 1)
set(OSG_GL1_FEATURES 0)
set(OSG_GL2_FEATURES 0)
set(OSG_GL3_FEATURES 0)
set(OSG_GLES1_FEATURES 0)
set(OSG_GLES2_FEATURES 0)
set(OSG_GLES3_FEATURES 1)
set(OSG_GL_DISPLAYLISTS_AVAILABLE 0)
set(OSG_GL_MATRICES_AVAILABLE 0)
set(OSG_GL_VERTEX_FUNCS_AVAILABLE 0)
set(OSG_GL_VERTEX_ARRAY_FUNCS_AVAILABLE 0)
set(OSG_GL_FIXED_FUNCTION_AVAILABLE 0)
set(OSG_CPP_EXCEPTIONS_AVAILABLE 0)
set(OSG_GL_CONTEXT_VERSION "3.0")
set(OSG_WINDOWING_SYSTEM "None")
set(OSG_WINDOWING_SYSTEM_NONE 1)
set(OSG_USE_REF_PTR_IMPLICIT_OUTPUT_CONVERSION 1)
set(OPENSCENEGRAPH_MAJOR_VERSION 3)
set(OPENSCENEGRAPH_MINOR_VERSION 6)
set(OPENSCENEGRAPH_PATCH_VERSION 5)
set(OPENSCENEGRAPH_SOVERSION 162)
set(OPENSCENEGRAPH_FG_MAJOR_VERSION 2024)
set(OPENSCENEGRAPH_FG_MINOR_VERSION 2)
set(OPENSCENEGRAPH_FG_PATCH_VERSION 0)
set(OPENGL_HEADER1 "#include <GLES3/gl3.h>")
set(OPENGL_HEADER2 "#include <GLES3/gl31.h>")
set(GL_HEADER_HAS_GLINT64 1)
set(GL_HEADER_HAS_GLUINT64 1)
# configure_file("${FGOSG_ROOT}/src/osg/Config.in" "${OSG_GENERATED_DIR}/osg/Config")
# configure_file("${FGOSG_ROOT}/src/osg/GL.in" "${OSG_GENERATED_DIR}/osg/GL")
# configure_file("${FGOSG_ROOT}/src/osg/Version.in" "${OSG_GENERATED_DIR}/osg/Version")
# configure_file("${FGOSG_ROOT}/src/OpenThreads/common/Config.in" "${OSG_GENERATED_DIR}/OpenThreads/Config")
set(OPENTHREADS_MAJOR_VERSION 3)
set(OPENTHREADS_MINOR_VERSION 3)
set(OPENTHREADS_PATCH_VERSION 1)
set(OPENTHREADS_SOVERSION 21)
# configure_file("${FGOSG_ROOT}/src/OpenThreads/common/Version.in" "${OSG_GENERATED_DIR}/OpenThreads/Version")

set(SIMGEAR_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/simgear")
set(SIMGEAR_GENERATED_PARENT "${CMAKE_CURRENT_BINARY_DIR}")
file(MAKE_DIRECTORY "${SIMGEAR_GENERATED_DIR}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/simgear_android_config.h.in" "${SIMGEAR_GENERATED_DIR}/simgear_config.h" @ONLY)
configure_file("${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/simgear/simgear/version.h.in" "${SIMGEAR_GENERATED_DIR}/version.h" @ONLY)

set(BOOST_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/boost/boost")
set(BOOST_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/boost_include")
if(NOT IS_DIRECTORY "${BOOST_SOURCE_DIR}")
    message(FATAL_ERROR "Boost headers not found at ${BOOST_SOURCE_DIR}; run scripts/fetch-flightgear.sh before configuring.")
endif()
file(MAKE_DIRECTORY "${BOOST_INCLUDE_DIR}")
if(NOT EXISTS "${BOOST_INCLUDE_DIR}/boost")
    file(CREATE_LINK "${BOOST_SOURCE_DIR}" "${BOOST_INCLUDE_DIR}/boost" SYMBOLIC)
endif()
if(NOT EXISTS "${BOOST_INCLUDE_DIR}/boost/call_traits.hpp")
    message(FATAL_ERROR "Boost header staging failed: ${BOOST_INCLUDE_DIR}/boost/call_traits.hpp is missing.")
endif()

# === Librairie partagée Android ===
add_library(flightgear_android SHARED
    native_bridge.cpp
    egl_manager.cpp
    prototype_renderer.cpp
    android_screen_dump.cpp
    flightgear_android_runtime.cpp
)

# === SQLite3 embarqué (FlightGear, 3rdparty) ===
add_library(fgsqlite3 STATIC "${FLIGHTGEAR_ROOT}/3rdparty/sqlite3/sqlite3.c")
target_compile_definitions(fgsqlite3 PRIVATE SQLITE_OMIT_LOAD_EXTENSION NDEBUG)
target_include_directories(fgsqlite3 PUBLIC "${FLIGHTGEAR_ROOT}/3rdparty/sqlite3")

# === Mongoose (HTTP daemon FlightGear, 3rdparty) ===
add_library(fgmongoose STATIC "${FLIGHTGEAR_ROOT}/3rdparty/mongoose/mongoose.c")
target_include_directories(fgmongoose PUBLIC "${FLIGHTGEAR_ROOT}/3rdparty/mongoose")

# cJSON (embarqué dans FlightGear)
add_library(flightgear_cjson OBJECT "${FLIGHTGEAR_CJSON_ROOT}/cJSON.c")
target_include_directories(flightgear_cjson PRIVATE "${FLIGHTGEAR_CJSON_ROOT}")

# === Sources principales FlightGear (réelles, depuis flightgear_main_sources.cmake) ===
include("${CMAKE_CURRENT_LIST_DIR}/flightgear_main_sources.cmake")
add_library(flightgear_main_objects OBJECT ${FLIGHTGEAR_MAIN_SOURCES})
target_include_directories(flightgear_main_objects PRIVATE
    "${FLIGHTGEAR_GENERATED_DIR}"
    "${OSG_GENERATED_STATIC_DIR}"
    "${OSG_GENERATED_DIR}"
    "${SIMGEAR_GENERATED_PARENT}"
    "${SIMGEAR_GENERATED_DIR}"
    "${BOOST_INCLUDE_DIR}"
    "${CURL_ANDROID_INCLUDE_DIR}"
    "${FLIGHTGEAR_ROOT}/src" "${FLIGHTGEAR_CJSON_ROOT}" "${SIMGEAR_ROOT}" "${SIMGEAR_ROOT}/simgear" "${FGOSG_ROOT}/include"
    "${FGOSG_ROOT}/src"
    "${FLIGHTGEAR_ROOT}/src/Network"
    "${FLIGHTGEAR_ROOT}/src/Viewer"
    "${FLIGHTGEAR_ROOT}/src/Aircraft"
    "${FLIGHTGEAR_ROOT}/src/GUI"
    "${FLIGHTGEAR_ROOT}/src/Scenery"
    "${FLIGHTGEAR_ROOT}/src/Sound"
    "${FLIGHTGEAR_ROOT}/src/Navaids"
    "${FLIGHTGEAR_ROOT}/src/Add-ons"
    "${FLIGHTGEAR_ROOT}/src/Time"
    "${FLIGHTGEAR_ROOT}/3rdparty/sqlite3"
    "${FLIGHTGEAR_ROOT}/3rdparty/mongoose"
    "${FLIGHTGEAR_ROOT}/src/FDM/JSBSim"
    "${OSG_GENERATED_STATIC_DIR}"
)
target_compile_definitions(flightgear_main_objects PRIVATE FG_ANDROID=1 ANDROID=1 SIMGEAR_USE_OPENGL=1 JSBSIM_VERSION="FlightGear Android port")
target_compile_options(flightgear_main_objects PRIVATE
    -include sys/socket.h
    -include "${CMAKE_CURRENT_LIST_DIR}/android_socket_stub.h"
)

# === SimGear structure ===
set(SIMGEAR_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/simgear")
file(MAKE_DIRECTORY "${SIMGEAR_GENERATED_DIR}")
set(SIMGEAR_STRUCTURE_SOURCES
    SGAtomic.cxx
    SGBinding.cxx
    SGExpression.cxx
    SGSmplhist.cxx
    SGSmplstat.cxx
    SGPerfMon.cxx
    SGSourceLocation.cxx
    StringTable.cxx
    commands.cxx
    event_mgr.cxx
    exception.cxx
    subsystem_mgr.cxx
    StateMachine.cxx
)
set(SIMGEAR_STRUCTURE_ABS_SOURCES)
foreach(source IN LISTS SIMGEAR_STRUCTURE_SOURCES)
    list(APPEND SIMGEAR_STRUCTURE_ABS_SOURCES "${SIMGEAR_ROOT}/simgear/structure/${source}")
endforeach()

add_library(simgear_structure_objects OBJECT ${SIMGEAR_STRUCTURE_ABS_SOURCES})
target_include_directories(simgear_structure_objects PRIVATE
    "${SIMGEAR_GENERATED_DIR}"
    "${SIMGEAR_ROOT}"
    "${SIMGEAR_ROOT}/simgear"
)
target_compile_definitions(simgear_structure_objects PRIVATE
    ANDROID=1
    HAVE_CONFIG_H=1
    SGATOMIC_USE_LIBRARY_FUNCTIONS=1
    GCC_ATOMIC_BUILTINS_FOUND=1
)

# === SimGear Nasal (interpreteur complet) ===
set(SIMGEAR_NASAL_SOURCES
    bitslib.c
    code.c
    codegen.c
    gc.c
    hash.c
    iolib.c
    lex.c
    lib.c
    mathlib.c
    misc.c
    parse.c
    string.c
    thread-posix.c
    thread-win32.c
    threadlib.c
    utf8lib.c
    vector.c
    unixlib.c
    NasalEmesaryInterface.cxx
)
set(SIMGEAR_NASAL_ABS_SOURCES)
foreach(source IN LISTS SIMGEAR_NASAL_SOURCES)
    list(APPEND SIMGEAR_NASAL_ABS_SOURCES "${SIMGEAR_ROOT}/simgear/nasal/${source}")
endforeach()

add_library(simgear_nasal_objects OBJECT ${SIMGEAR_NASAL_ABS_SOURCES})
target_include_directories(simgear_nasal_objects PRIVATE
    "${SIMGEAR_GENERATED_PARENT}"
    "${SIMGEAR_GENERATED_DIR}"
    "${BOOST_INCLUDE_DIR}"
    "${SIMGEAR_ROOT}"
    "${SIMGEAR_ROOT}/simgear"
    "${SIMGEAR_ROOT}/simgear/nasal"
)
target_compile_definitions(simgear_nasal_objects PRIVATE ANDROID=1)
set_target_properties(simgear_nasal_objects PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
)

# === SimGear sources manquantes pour le linkage (canvas desactive: pas d'OpenVG sur Android) ===
set(SIMGEAR_ANDROID_EXTRA_SOURCES
    "${SIMGEAR_ROOT}/simgear/emesary/Emesary.cxx"
    "${SIMGEAR_ROOT}/simgear/scene/material/Effect.cxx"
    "${SIMGEAR_ROOT}/simgear/scene/material/matlib.cxx"
    "${SIMGEAR_ROOT}/simgear/scene/model/modellib.cxx"
    "${SIMGEAR_ROOT}/simgear/scene/model/particles.cxx"
    "${SIMGEAR_ROOT}/simgear/package/Root.cxx"
    "${SIMGEAR_ROOT}/simgear/package/Package.cxx"
    "${SIMGEAR_ROOT}/simgear/package/Install.cxx"
    "${SIMGEAR_ROOT}/simgear/package/Catalog.cxx"
)

add_library(simgear_android_extra_objects OBJECT ${SIMGEAR_ANDROID_EXTRA_SOURCES})
target_include_directories(simgear_android_extra_objects PRIVATE
    "${SIMGEAR_GENERATED_DIR}"
    "${SIMGEAR_ROOT}"
    "${SIMGEAR_ROOT}/simgear"
    "${SIMGEAR_ROOT}/simgear/canvas"
    "${SIMGEAR_ROOT}/simgear/emesary"
    "${SIMGEAR_ROOT}/simgear/scene"
    "${SIMGEAR_ROOT}/simgear/package"
    "${FGOSG_ROOT}/include"
    "${OSG_GENERATED_STATIC_DIR}"
)
target_compile_definitions(simgear_android_extra_objects PRIVATE ANDROID=1)

# === OpenSceneGraph osgViewer (sources manquantes pour le linkage viewer) ===
set(OSG_VIEWER_SOURCES
    "${FGOSG_ROOT}/src/osgViewer/Viewer.cpp"
    "${FGOSG_ROOT}/src/osgViewer/GraphicsWindow.cpp"
    "${FGOSG_ROOT}/src/osgViewer/View.cpp"
    "${FGOSG_ROOT}/src/osgViewer/Renderer.cpp"
    "${FGOSG_ROOT}/src/osgViewer/CompositeViewer.cpp"
)

add_library(osg_android_viewer_objects OBJECT ${OSG_VIEWER_SOURCES})
target_include_directories(osg_android_viewer_objects PRIVATE
    "${OSG_GENERATED_STATIC_DIR}"
    "${OSG_GENERATED_DIR}"
    "${FGOSG_ROOT}/include"
    "${FGOSG_ROOT}/src"
    "${FGOSG_ROOT}/src/osgViewer"
)
target_compile_definitions(osg_android_viewer_objects PRIVATE ANDROID=1)

# === Configuration cible ===
target_compile_definitions(flightgear_android PRIVATE FG_ANDROID=1 ANDROID=1 SIMGEAR_USE_OPENGL=1)
target_include_directories(flightgear_android PRIVATE
    "${FLIGHTGEAR_GENERATED_DIR}"
    "${OSG_GENERATED_STATIC_DIR}"
    "${OSG_GENERATED_DIR}"
    "${SIMGEAR_GENERATED_PARENT}"
    "${BOOST_INCLUDE_DIR}"
    "${CURL_ANDROID_INCLUDE_DIR}"
    "${FLIGHTGEAR_ROOT}/src" "${FLIGHTGEAR_CJSON_ROOT}" "${SIMGEAR_ROOT}" "${SIMGEAR_ROOT}/simgear" "${FGOSG_ROOT}/include"
    "${FGOSG_ROOT}/src"
)

# 16 KB ELF alignment for Android 16 KB pages
target_link_options(flightgear_android PRIVATE
    "-Wl,-z,max-page-size=16384"
    "-Wl,-z,common-page-size=16384"
)

target_link_libraries(flightgear_android PRIVATE
    flightgear_main_objects
    flightgear_cjson
    simgear_structure_objects
    simgear_nasal_objects
    simgear_android_extra_objects
    osg_android_viewer_objects
    fgsqlite3
    fgmongoose
    "${CURL_ANDROID_LIBRARY}"
    android log EGL GLESv3 z
)
