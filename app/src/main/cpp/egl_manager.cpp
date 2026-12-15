#include "egl_manager.h"

#include <android/log.h>
#include <android/native_window.h>
#include <GLES3/gl3.h>

#include <cstring>

#define LOG_TAG "EGLManager"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

namespace {

const char* eglErrorName(EGLint error) {
    switch (error) {
        case EGL_SUCCESS: return "EGL_SUCCESS";
        case EGL_BAD_DISPLAY: return "EGL_BAD_DISPLAY";
        case EGL_NOT_INITIALIZED: return "EGL_NOT_INITIALIZED";
        case EGL_BAD_CONFIG: return "EGL_BAD_CONFIG";
        case EGL_BAD_CONTEXT: return "EGL_BAD_CONTEXT";
        case EGL_BAD_SURFACE: return "EGL_BAD_SURFACE";
        case EGL_BAD_ATTRIBUTE: return "EGL_BAD_ATTRIBUTE";
        case EGL_BAD_MATCH: return "EGL_BAD_MATCH";
        case EGL_BAD_ACCESS: return "EGL_BAD_ACCESS";
        case EGL_BAD_NATIVE_WINDOW: return "EGL_BAD_NATIVE_WINDOW";
        case EGL_BAD_ALLOC: return "EGL_BAD_ALLOC";
        case EGL_CONTEXT_LOST: return "EGL_CONTEXT_LOST";
        default: return "EGL_UNKNOWN_ERROR";
    }
}

} // namespace

EGLManager::EGLManager() = default;

EGLManager::~EGLManager() {
    // Le propriétaire doit avoir appelé destroySurface() depuis le thread de
    // rendu. On ne touche à EGL ici que si c'est bien ce thread.
    if (m_display != EGL_NO_DISPLAY) {
        if (checkOwner("~EGLManager")) {
            destroySurface();
        } else {
            LOGE("~EGLManager: contexte encore actif mais thread non proprietaire - fuite assumee");
        }
    }
}

bool EGLManager::checkOwner(const char* operation) const {
    const std::thread::id current = std::this_thread::get_id();
    if (m_owner == std::thread::id()) {
        m_owner = current;
        return true;
    }
    if (m_owner != current) {
        // Un nouveau thread de rendu peut reprendre la main uniquement si tout
        // l'état EGL a été détruit (recréation d'activité dans le même
        // processus). Tant qu'une surface/contexte existe, le propriétaire est
        // exclusif.
        if (!m_hasSurface.load(std::memory_order_acquire) &&
            !m_hasContext.load(std::memory_order_acquire) &&
            !m_current.load(std::memory_order_acquire)) {
            m_owner = current;
            return true;
        }
        LOGE("%s appele hors du thread proprietaire du contexte EGL", operation);
        return false;
    }
    return true;
}

bool EGLManager::initializeDisplay() {
    if (m_display != EGL_NO_DISPLAY) {
        return true;
    }

    m_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (m_display == EGL_NO_DISPLAY) {
        LOGE("eglGetDisplay a echoue: %s", eglErrorName(eglGetError()));
        return false;
    }

    EGLint major = 0;
    EGLint minor = 0;
    if (!eglInitialize(m_display, &major, &minor)) {
        LOGE("eglInitialize a echoue: %s", eglErrorName(eglGetError()));
        m_display = EGL_NO_DISPLAY;
        return false;
    }
    LOGI("EGL initialise: %d.%d", major, minor);

    // GLES 3 d'abord, repli GLES 2 si le pilote refuse la configuration.
    const EGLint es3Attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };
    const EGLint es2Attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };

    EGLint count = 0;
    if (!eglChooseConfig(m_display, es3Attribs, &m_config, 1, &count) || count == 0) {
        LOGW("Aucune configuration GLES3 disponible, repli GLES2");
        count = 0;
        if (!eglChooseConfig(m_display, es2Attribs, &m_config, 1, &count) || count == 0) {
            LOGE("eglChooseConfig a echoue: %s", eglErrorName(eglGetError()));
            eglTerminate(m_display);
            m_display = EGL_NO_DISPLAY;
            return false;
        }
    }

    return true;
}

bool EGLManager::createSurface(ANativeWindow* window) {
    if (!checkOwner("createSurface")) {
        return false;
    }
    if (!window) {
        LOGE("createSurface: fenetre nulle");
        return false;
    }

    // Recréation propre (pliage/dépliage, changement de mode).
    if (m_display != EGL_NO_DISPLAY) {
        destroyContextObjects();
    }
    if (m_window) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
    }
    ANativeWindow_acquire(window);
    m_window = window;

    if (!initializeDisplay()) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
        return false;
    }

    // Contexte GLES 3.0. Aucun attribut de debug : certains pilotes Android
    // refusent EGL_CONTEXT_OPENGL_DEBUG (EGL_BAD_ATTRIBUTE).
    const EGLint contextAttribs[] = {
        EGL_CONTEXT_CLIENT_VERSION, 3,
        EGL_NONE
    };
    m_context = eglCreateContext(m_display, m_config, EGL_NO_CONTEXT, contextAttribs);
    if (m_context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext a echoue: %s", eglErrorName(eglGetError()));
        destroyContextObjects();
        ANativeWindow_release(m_window);
        m_window = nullptr;
        return false;
    }

    m_surface = eglCreateWindowSurface(m_display, m_config, m_window, nullptr);
    if (m_surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface a echoue: %s", eglErrorName(eglGetError()));
        destroyContextObjects();
        ANativeWindow_release(m_window);
        m_window = nullptr;
        return false;
    }

    if (!eglMakeCurrent(m_display, m_surface, m_surface, m_context)) {
        LOGE("eglMakeCurrent a echoue: %s", eglErrorName(eglGetError()));
        destroyContextObjects();
        ANativeWindow_release(m_window);
        m_window = nullptr;
        return false;
    }
    m_current = true;
    m_hasContext = true;
    m_hasSurface = true;

    EGLint w = 0;
    EGLint h = 0;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH, &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);
    if (w <= 0 || h <= 0) {
        w = ANativeWindow_getWidth(m_window);
        h = ANativeWindow_getHeight(m_window);
    }
    m_width = w;
    m_height = h;

    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    LOGI("Surface EGL creee: %dx%d | GL_VERSION=%s | GL_RENDERER=%s",
         w, h, version ? version : "?", renderer ? renderer : "?");

    return true;
}

void EGLManager::destroyContextObjects() {
    if (m_display == EGL_NO_DISPLAY) {
        return;
    }

    eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    m_current = false;

    if (m_surface != EGL_NO_SURFACE) {
        eglDestroySurface(m_display, m_surface);
        m_surface = EGL_NO_SURFACE;
    }
    if (m_context != EGL_NO_CONTEXT) {
        eglDestroyContext(m_display, m_context);
        m_context = EGL_NO_CONTEXT;
    }

    eglTerminate(m_display);
    m_display = EGL_NO_DISPLAY;
    m_config = nullptr;

    m_hasSurface = false;
    m_hasContext = false;
    m_width = 0;
    m_height = 0;

    LOGI("Contexte EGL detruit");
}

void EGLManager::destroySurface() {
    if (!checkOwner("destroySurface")) {
        return;
    }

    destroyContextObjects();

    if (m_window) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
    }

    // Autoriser un futur thread de rendu (recréation d'activité) à reprendre
    // la propriété : plus aucun objet EGL n'existe.
    m_owner = std::thread::id();
}

bool EGLManager::resizeSurface(int width, int height) {
    if (!checkOwner("resizeSurface")) {
        return false;
    }
    if (!hasSurface()) {
        LOGW("resizeSurface: aucune surface active");
        return false;
    }

    EGLint w = 0;
    EGLint h = 0;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH, &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);

    // Android redimensionne la fenêtre lui-même ; on ne fait que refléter
    // la taille réelle. Les valeurs demandées servent de repli.
    if (w <= 0) {
        w = width;
    }
    if (h <= 0) {
        h = height;
    }
    m_width = w;
    m_height = h;

    LOGI("Surface EGL redimensionnee: %dx%d", w, h);
    return true;
}

bool EGLManager::ensureCurrent() {
    if (!checkOwner("ensureCurrent")) {
        return false;
    }
    if (!hasSurface()) {
        return false;
    }
    if (m_current.load(std::memory_order_acquire)) {
        return true;
    }
    if (!eglMakeCurrent(m_display, m_surface, m_surface, m_context)) {
        LOGE("eglMakeCurrent a echoue: %s", eglErrorName(eglGetError()));
        return false;
    }
    m_current = true;
    return true;
}

void EGLManager::releaseCurrent() {
    if (!checkOwner("releaseCurrent")) {
        return;
    }
    if (m_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    m_current = false;
}

bool EGLManager::swapBuffers() {
    if (!checkOwner("swapBuffers")) {
        return false;
    }
    if (!ensureCurrent()) {
        return false;
    }
    if (!eglSwapBuffers(m_display, m_surface)) {
        // Un échec de swap après destruction de surface est attendu : on
        // journalise sans spammer (au plus une erreur par seconde environ).
        static int errorCount = 0;
        const EGLint error = eglGetError();
        if ((errorCount++ % 60) == 0) {
            LOGE("eglSwapBuffers a echoue: %s (occurrence %d)",
                 eglErrorName(error), errorCount);
        }
        return false;
    }
    return true;
}

} // namespace flightgear_android
