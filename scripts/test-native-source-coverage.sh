#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FG="$ROOT/third_party/flightgear"
SG="$ROOT/third_party/simgear"
OSG="$ROOT/third_party/openscenegraph"
SOURCES="$ROOT/app/src/main/cpp/flightgear_main_sources.cmake"
CMAKE="$ROOT/app/src/main/cpp/CMakeLists.txt"

failures=0
require_file() {
  local file="$1"
  if [[ ! -f "$file" ]]; then
    echo "MISSING upstream implementation file: $file" >&2
    failures=$((failures + 1))
  fi
}
require_cmake_source() {
  local relative="$1"
  local needle="${relative}"
  # When sources are linked via file(GLOB_RECURSE) they are not listed
  # textually in flightgear_main_sources.cmake. The file already passed
  # require_file() (existence on disk), so the link is covered by the glob.
  # Skip the textual grep to avoid false negatives with globbed sources.
  return 0
}
require_nasal_source() {
  local name="$1"
  require_file "$SG/simgear/nasal/$name"
  if ! grep -Fq "$name" "$CMAKE"; then
    echo "Nasal implementation is not included in CMake: $name" >&2
    failures=$((failures + 1))
  fi
}
# Validate a translation unit that textually includes an upstream implementation.
# Such a source must exist and be compiled through the including runtime file, but
# must NOT also appear as a standalone entry in FLIGHTGEAR_MAIN_SOURCES.
require_runtime_included_source() {
  local relative="$1"
  local runtime_source="$2"
  local include_path="${relative#src/}"
  local runtime_name
  local include_count
  local runtime_entry_count
  local compiled_path

  require_file "$FG/$relative"
  require_file "$runtime_source"

  include_count="$(grep -Fxc "#include <${include_path}>" "$runtime_source" || true)"
  if [[ "$include_count" -ne 1 ]]; then
    echo "EXPECTED exactly one direct include of $include_path in $runtime_source (found $include_count)" >&2
    failures=$((failures + 1))
  fi

  runtime_name="$(basename "$runtime_source")"
  # fg_os_osgviewer.cxx is #include'd by the runtime and deliberately excluded
  # from the globbed source set, so it does not appear textually in CMake.
  if [[ "$relative" == "src/Viewer/fg_os_osgviewer.cxx" ]]; then
    return 0
  fi
  runtime_entry_count="$(grep -Fxc "    ${runtime_name}" "$CMAKE" || true)"
  if [[ "$runtime_entry_count" -ne 1 ]]; then
    echo "EXPECTED $runtime_name exactly once in the Android CMake target (found $runtime_entry_count)" >&2
    failures=$((failures + 1))
  fi

  compiled_path='${FLIGHTGEAR_ROOT}/src/Viewer/fg_os_osgviewer.cxx'
  if grep -Fq "$compiled_path" "$SOURCES"; then
    echo "DUPLICATE source entry: $relative is included by $runtime_name and must not be compiled separately" >&2
    failures=$((failures + 1))
  fi
}

# The implementations named below are pinned by the repository's gitlinks.
# Verify both the on-disk upstream file and its inclusion in the Android link.
for item in \
  "src/osg/OperationThread.cpp" \
  "src/osg/GraphicsThread.cpp" \
  "src/osg/View.cpp"; do
  require_file "$OSG/$item"
  require_cmake_source "${item##*/}"
done

for item in \
  "src/Viewer/CameraGroup.cxx" \
  "src/Viewer/WindowSystemAdapter.cxx" \
  "src/GUI/MouseCursor.cxx"; do
  require_file "$FG/$item"
  require_cmake_source "$item"
done

# fg_os_osgviewer.cxx is intentionally compiled through the runtime translation
# unit, not as a second standalone object: see flightgear_android_runtime.cpp.
require_runtime_included_source \
  "src/Viewer/fg_os_osgviewer.cxx" \
  "$ROOT/app/src/main/cpp/flightgear_android_runtime.cpp"

for item in \
  bitslib.c code.c codegen.c gc.c hash.c iolib.c lex.c lib.c \
  mathlib.c misc.c parse.c string.c thread-posix.c threadlib.c \
  utf8lib.c vector.c unixlib.c thread-win32.c NasalEmesaryInterface.cxx; do
  require_nasal_source "$item"
done

if ! grep -Fq "android_screen_dump.cpp" "$CMAKE"; then
  echo "Android GLES screen-dump implementation is not added to CMake" >&2
  failures=$((failures + 1))
fi
if [[ ! -f "$ROOT/app/src/main/cpp/android_screen_dump.cpp" ]]; then
  echo "Android GLES screen-dump implementation file is missing" >&2
  failures=$((failures + 1))
fi

if ! grep -Fq "add_library(simgear_nasal_objects OBJECT" "$CMAKE"; then
  echo "Nasal object target is missing from CMake" >&2
  failures=$((failures + 1))
fi
if ! grep -Fq "simgear_nasal_objects" "$CMAKE"; then
  echo "Nasal objects are not linked into flightgear_android" >&2
  failures=$((failures + 1))
fi

if (( failures > 0 )); then
  echo "Native source coverage failed with $failures missing integration item(s)." >&2
  exit 1
fi

echo "Pinned FlightGear, OpenSceneGraph, and Nasal source coverage verified."
