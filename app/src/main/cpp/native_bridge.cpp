#include <jni.h>
#include <android/native_window_jni.h>
#include <android/log.h>

#include "flightgear_android_runtime.h"
#include "android_egl_surface.h"

#define LOG_TAG "FlightGearJNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {

// Instance unique du runtime FlightGear Android (cycle de vie de l'application)
flightgear_android::FlightGearAndroidRuntime* g_runtime = nullptr;

// Arguments de ligne de commande passes a fgInitConfig (construits depuis Java)
jobject g_java_args_ref = nullptr;

} // namespace

// ---------------------------------------------------------------------------
// Initialisation du moteur FlightGear
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT jboolean JNICALL
Java_org_flightgear_android_MainActivity_nativeInit(JNIEnv* env, jclass,
                                                    jstring fgRoot,
                                                    jstring aircraft) {
    if (g_runtime) {
        LOGI("Runtime deja initialise");
        return JNI_TRUE;
    }

    const char* root_cstr = env->GetStringUTFChars(fgRoot, nullptr);
    const char* aircraft_cstr = env->GetStringUTFChars(aircraft, nullptr);

    // Arguments minimaux passes a fgInitConfig
    // headless = pas de fenetre desktop, configuration chargee depuis FG_ROOT
    const char* argv[] = {
        "flightgear-android",
        "--fg-root", root_cstr,
        "--aircraft", aircraft_cstr,
        "--disable-sound",        // son active en phase ultérieure
        "--disable-traffic",      // pas de trafic IA au demarrage
        nullptr
    };
    int argc = 0;
    while (argv[argc]) ++argc;

    g_runtime = new flightgear_android::FlightGearAndroidRuntime();
    bool ok = g_runtime->init(root_cstr, aircraft_cstr, argc, const_cast<char**>(argv));

    env->ReleaseStringUTFChars(fgRoot, root_cstr);
    env->ReleaseStringUTFChars(aircraft, aircraft_cstr);

    if (!ok) {
        LOGE("Echec de l'initialisation du moteur FlightGear");
        delete g_runtime;
        g_runtime = nullptr;
        return JNI_FALSE;
    }

    LOGI("Moteur FlightGear initialise via JNI");
    return JNI_TRUE;
}

// ---------------------------------------------------------------------------
// Gestion de la surface graphique (EGL)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSurfaceCreated(JNIEnv* env, jclass, jobject surface) {
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);

    if (g_runtime) {
        // La taille sera mise a jour par nativeSurfaceChanged
        g_runtime->bindSurface(window, 0, 0);
    } else {
        // Fallback: creer le contexte EGL meme si le moteur n'est pas encore initialise
        fg_android_surface_created(window);
    }

    if (window) {
        ANativeWindow_release(window);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSurfaceChanged(JNIEnv*, jclass, jobject, jint width, jint height) {
    fg_android_surface_changed(width, height);

    if (g_runtime) {
        g_runtime->resizeSurface(width, height);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeSurfaceDestroyed(JNIEnv*, jclass) {
    if (g_runtime) {
        g_runtime->releaseSurface();
    } else {
        fg_android_surface_destroyed();
    }
}

// ---------------------------------------------------------------------------
// Cycle de vie de la simulation
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeStartSimulation(JNIEnv*, jclass) {
    if (!g_runtime) {
        LOGE("nativeStartSimulation appele avant nativeInit");
        return;
    }
    g_runtime->resume();
    LOGI("Simulation demarree");
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativePauseSimulation(JNIEnv*, jclass) {
    if (!g_runtime) return;
    g_runtime->pause();
    LOGI("Simulation en pause");
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeResumeSimulation(JNIEnv*, jclass) {
    if (!g_runtime) return;
    g_runtime->resume();
    LOGI("Simulation reprise");
}

extern "C" JNIEXPORT void JNICALL
Java_org_flightgear_android_MainActivity_nativeShutdown(JNIEnv*, jclass) {
    if (g_runtime) {
        g_runtime->shutdown();
        delete g_runtime;
        g_runtime = nullptr;
        LOGI("Moteur FlightGear arrete");
    }
}

// Pause / Resume (appelés depuis onPause/onResume Java)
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
