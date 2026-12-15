#include <jni.h>
#include <android/native_window_jni.h>
#include <android/log.h>

#include "flightgear_android_runtime.h"

#define LOG_TAG "FlightGearJNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {

// Instance unique du runtime FlightGear Android (cycle de vie de l'application)
flightgear_android::FlightGearAndroidRuntime* g_runtime = nullptr;

// Le runtime peut exister sans moteur FlightGear : c'est ce qui permet au
// Test A (EGL + GLES3) de tourner sans FG_ROOT ni données avion.
flightgear_android::FlightGearAndroidRuntime* ensureRuntime() {
    if (!g_runtime) {
        g_runtime = new flightgear_android::FlightGearAndroidRuntime();
    }
    return g_runtime;
}

} // namespace

// ---------------------------------------------------------------------------
// Initialisation du moteur FlightGear (thread d'initialisation dédié)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeInit(JNIEnv* env, jclass,
                                                    jstring fgRoot,
                                                    jstring aircraft) {
    flightgear_android::FlightGearAndroidRuntime* runtime = ensureRuntime();
    if (runtime->isEngineInitialized()) {
        LOGI("Moteur FlightGear deja initialise");
        return JNI_TRUE;
    }

    const char* root_cstr = env->GetStringUTFChars(fgRoot, nullptr);
    const char* aircraft_cstr = env->GetStringUTFChars(aircraft, nullptr);

    const char* argv[] = {
        "flightgear-android",
        "--fg-root", root_cstr,
        "--aircraft", aircraft_cstr,
        "--disable-sound",
        "--disable-traffic",
        nullptr
    };
    int argc = 0;
    while (argv[argc]) ++argc;

    bool ok = runtime->init(root_cstr, aircraft_cstr, argc, const_cast<char**>(argv));

    env->ReleaseStringUTFChars(fgRoot, root_cstr);
    env->ReleaseStringUTFChars(aircraft, aircraft_cstr);

    if (!ok) {
        LOGE("Echec de l'initialisation du moteur FlightGear");
        return JNI_FALSE;
    }

    LOGI("Moteur FlightGear initialise via JNI");
    return JNI_TRUE;
}

// ---------------------------------------------------------------------------
// Gestion de la surface graphique (EGL) — thread de rendu uniquement
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeCreateSurface(JNIEnv* env, jclass, jobject surface) {
    flightgear_android::FlightGearAndroidRuntime* runtime = ensureRuntime();

    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) {
        LOGE("nativeCreateSurface: ANativeWindow_fromSurface returned null");
        return JNI_FALSE;
    }

    LOGI("Creation surface EGL via JNI (thread de rendu)...");
    // ANativeWindow_fromSurface() a acquis une référence qui nous appartient.
    // EGLManager::createSurface() acquiert la sienne ; on libère donc la nôtre
    // dans tous les cas (succès comme échec).
    const bool ok = runtime->createSurface(window);
    ANativeWindow_release(window);

    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeResizeSurface(JNIEnv*, jclass, jint width, jint height) {
    if (!g_runtime) return;
    g_runtime->resizeSurface(width, height);
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeDestroySurface(JNIEnv*, jclass) {
    if (!g_runtime) return;
    LOGI("Destruction surface EGL via JNI (thread de rendu)...");
    g_runtime->destroySurface();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeIsEngineInitialized(JNIEnv*, jclass) {
    return (g_runtime && g_runtime->isEngineInitialized()) ? JNI_TRUE : JNI_FALSE;
}

// ---------------------------------------------------------------------------
// Cycle de vie de la simulation
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativePause(JNIEnv*, jclass) {
    if (g_runtime) {
        g_runtime->pause();
        LOGI("Simulation en pause (JNI)");
    }
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeResume(JNIEnv*, jclass) {
    if (g_runtime) {
        g_runtime->resume();
        LOGI("Simulation reprise (JNI)");
    }
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeShutdown(JNIEnv*, jclass) {
    if (g_runtime) {
        // Ne pas détruire g_runtime : le thread d'initialisation FlightGear
        // peut encore détenir un pointeur dessus. Le singleton vit jusqu'à la
        // fin du processus ; shutdown() est idempotent.
        g_runtime->shutdown();
        LOGI("Moteur FlightGear arrete");
    }
}

// ---------------------------------------------------------------------------
// Une itération de la boucle simulation + rendu (appelee depuis le thread EGL)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeRunFrame(JNIEnv*, jclass) {
    if (!g_runtime) return JNI_FALSE;
    return g_runtime->runFrame() ? JNI_TRUE : JNI_FALSE;
}

// ---------------------------------------------------------------------------
// Commandes tactiles -> proprietes FlightGear
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSetPropertyFloat(JNIEnv* env, jclass,
                                                                 jstring path, jdouble value) {
    if (!g_runtime || !path) return;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    g_runtime->setPropertyFloat(cpath, value);
    env->ReleaseStringUTFChars(path, cpath);
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSetPropertyBool(JNIEnv* env, jclass,
                                                                jstring path, jboolean value) {
    if (!g_runtime || !path) return;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    g_runtime->setPropertyBool(cpath, value == JNI_TRUE);
    env->ReleaseStringUTFChars(path, cpath);
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSetPropertyInt(JNIEnv* env, jclass,
                                                               jstring path, jint value) {
    if (!g_runtime || !path) return;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    g_runtime->setPropertyInt(cpath, value);
    env->ReleaseStringUTFChars(path, cpath);
}

extern "C" JNIEXPORT jdouble JNICALL
Java_org_flightgear_android_MainActivity_nativeGetPropertyFloat(JNIEnv* env, jclass,
                                                                 jstring path, jdouble defaultValue) {
    if (!g_runtime || !path) return defaultValue;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    double result = g_runtime->getPropertyFloat(cpath, defaultValue);
    env->ReleaseStringUTFChars(path, cpath);
    return result;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeGetPropertyBool(JNIEnv* env, jclass,
                                                                jstring path, jboolean defaultValue) {
    if (!g_runtime || !path) return defaultValue;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    bool result = g_runtime->getPropertyBool(cpath, defaultValue == JNI_TRUE);
    env->ReleaseStringUTFChars(path, cpath);
    return result ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_flightgear_android_MainActivity_nativeGetPropertyInt(JNIEnv* env, jclass,
                                                               jstring path, jint defaultValue) {
    if (!g_runtime || !path) return defaultValue;
    const char* cpath = env->GetStringUTFChars(path, nullptr);
    int result = g_runtime->getPropertyInt(cpath, defaultValue);
    env->ReleaseStringUTFChars(path, cpath);
    return result;
}

// ---------------------------------------------------------------------------
// Mode Prototype (tests graphiques)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSetPrototypeMode(JNIEnv*, jclass, jint mode) {
    flightgear_android::FlightGearAndroidRuntime* runtime = ensureRuntime();

    using ProtoMode = flightgear_android::FlightGearAndroidRuntime::PrototypeMode;
    ProtoMode protoMode = ProtoMode::NONE;

    switch (mode) {
        case 0: protoMode = ProtoMode::NONE; break;
        case 1: protoMode = ProtoMode::TEST_A_COLOR; break;
        case 2: protoMode = ProtoMode::TEST_B_OSG_TRIANGLE; break;
        case 3: protoMode = ProtoMode::TEST_C_OSG_CUBE; break;
        default: protoMode = ProtoMode::NONE; break;
    }

    runtime->setPrototypeMode(protoMode);
}

extern "C" JNIEXPORT jint JNICALL
Java_org_flightgear_android_MainActivity_nativeGetPrototypeMode(JNIEnv*, jclass) {
    if (!g_runtime) return 0;

    using ProtoMode = flightgear_android::FlightGearAndroidRuntime::PrototypeMode;
    ProtoMode mode = g_runtime->getPrototypeMode();

    switch (mode) {
        case ProtoMode::NONE: return 0;
        case ProtoMode::TEST_A_COLOR: return 1;
        case ProtoMode::TEST_B_OSG_TRIANGLE: return 2;
        case ProtoMode::TEST_C_OSG_CUBE: return 3;
        default: return 0;
    }
}
