# Native FlightGear Main source set for Android.
# All FlightGear sources under src/ are compiled recursively; entry-point
# files defining main() or #include'd directly are excluded, as are the
# 3rdparty subprojects (sqlite, mongoose, ...) which are built separately.
file(GLOB_RECURSE _FG_ALL_SOURCES "${FLIGHTGEAR_ROOT}/src/*.cxx" "${FLIGHTGEAR_ROOT}/src/*.cpp")
list(FILTER _FG_ALL_SOURCES INCLUDE REGEX "\\.c(xx|pp)$")
list(FILTER _FG_ALL_SOURCES EXCLUDE REGEX "/3rdparty/")
list(FILTER _FG_ALL_SOURCES EXCLUDE REGEX "/(main|bootstrap|nasal-bin|fg_os_osgviewer|FGfdmSocket|sentryIntegration|NasalUnitTesting|JSBSim)\\.(cxx|cpp)$|/src/FDM/|/src/GUI/|/src/Input/")
set(FLIGHTGEAR_MAIN_SOURCES ${_FG_ALL_SOURCES})
list(REMOVE_DUPLICATES FLIGHTGEAR_MAIN_SOURCES)

message(STATUS "FlightGear Android main sources: ${FLIGHTGEAR_MAIN_SOURCES}")
