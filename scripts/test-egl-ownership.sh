#!/bin/sh
# Vérifie le contrat de propriété EGL/GL (docs/EGL_OWNERSHIP.md).
#
# Règle : seul app/src/main/cpp/egl_manager.cpp peut appeler les fonctions EGL
# de cycle de vie. Aucun autre fichier ne doit toucher au contexte.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
CPP_DIR="$REPO_ROOT/app/src/main/cpp"
EGL_OWNER="$CPP_DIR/egl_manager.cpp"

if [ ! -d "$CPP_DIR" ]; then
    echo "FAIL: répertoire natif introuvable: $CPP_DIR" >&2
    exit 1
fi
if [ ! -f "$EGL_OWNER" ]; then
    echo "FAIL: propriétaire EGL introuvable: $EGL_OWNER" >&2
    exit 1
fi

status=0

# 1. Aucune fonction EGL de cycle de vie hors du propriétaire.
for symbol in \
    eglMakeCurrent \
    eglSwapBuffers \
    eglCreateContext \
    eglDestroyContext \
    eglCreateWindowSurface \
    eglDestroySurface \
    eglTerminate
do
    offenders=$(grep -rn --include='*.c' --include='*.cc' --include='*.cpp' \
        --include='*.cxx' --include='*.h' --include='*.hpp' \
        -- "$symbol" "$CPP_DIR" 2>/dev/null \
        | grep -v "^${EGL_OWNER}:" || true)
    if [ -n "$offenders" ]; then
        echo "FAIL: '$symbol' doit être appelé uniquement dans egl_manager.cpp" >&2
        echo "$offenders" >&2
        status=1
    fi
done

# 2. EGLManager ne doit pas réintroduire de thread ni de file de commandes.
for forbidden in executeCommand postCommand CommandType std::thread
do
    offenders=$(grep -rn --include='egl_manager.h' --include='egl_manager.cpp' \
        -- "$forbidden" "$CPP_DIR" 2>/dev/null || true)
    # std::thread::id (identification du thread) est autorisé, std::thread
    # (création) ne l'est pas. On filtre les usages de std::thread::id.
    if [ "$forbidden" = "std::thread" ]; then
        offenders=$(printf '%s\n' "$offenders" | grep -v "std::thread::id" || true)
    fi
    if [ -n "$offenders" ]; then
        echo "FAIL: EGLManager ne doit plus contenir '$forbidden'" >&2
        echo "$offenders" >&2
        status=1
    fi
done

# 3. Le runtime ne doit pas faire de makeCurrent direct.
if grep -rn "makeCurrent" "$CPP_DIR" --include='*.cpp' --include='*.h' 2>/dev/null \
    | grep -v "^${EGL_OWNER}:" | grep -v "ensureCurrent" | grep -q .; then
    echo "FAIL: 'makeCurrent' direct détecté hors de egl_manager.cpp" >&2
    grep -rn "makeCurrent" "$CPP_DIR" --include='*.cpp' --include='*.h' \
        | grep -v "^${EGL_OWNER}:" | grep -v "ensureCurrent" >&2
    status=1
fi

if [ "$status" -ne 0 ]; then
    echo "EGL ownership: FAIL" >&2
    exit 1
fi

echo "EGL ownership: PASS (propriétaire unique = thread de rendu)"
exit 0
