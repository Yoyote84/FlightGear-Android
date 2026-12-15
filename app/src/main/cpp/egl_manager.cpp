#include "egl_manager.h"

#include <android/log.h>
#include <android/native_window.h>
#include <GLES3/gl3.h>

#include <chrono>
#include <future>

#define LOG_TAG "EGLManager"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

EGLManager::EGLManager() = default;

EGLManager::~EGLManager() {
    stop();
}

void EGLManager::start() {
    if (m_running.exchange(true)) {
        LOGW("EGLManager already started");
        return;
    }
    m_thread = std::thread(&EGLManager::runLoop, this);
    LOGI("EGLManager thread started");
}

void EGLManager::stop() {
    if (!m_running.exchange(false)) {
        return;
    }

    // Envoyer commande d'arrêt synchrone
    Command shutdownCmd;
    shutdownCmd.type = CommandType::SHUTDOWN;
    std::unique_lock<std::mutex> lock(m_mutex);
    m_commandQueue.push(std::move(shutdownCmd));
    m_cv.notify_one();
    lock.unlock();

    if (m_thread.joinable()) {
        m_thread.join();
    }
    LOGI("EGLManager thread stopped");
}

void EGLManager::postCommand(Command&& cmd) {
    if (!m_running.load()) {
        LOGE("postCommand: EGLManager not running");
        if (cmd.callback) cmd.callback(false);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_commandQueue.push(std::move(cmd));
    }
    m_cv.notify_one();
}

bool EGLManager::executeCommand(Command&& cmd) {
    if (!m_running.load()) {
        LOGE("executeCommand: EGLManager not running");
        return false;
    }

    std::promise<bool> promise;
    auto future = promise.get_future();

    cmd.callback = [&promise](bool result) { promise.set_value(result); };

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_commandQueue.push(std::move(cmd));
    }
    m_cv.notify_one();

    // Attendre le résultat (avec timeout de sécurité)
    auto status = future.wait_for(std::chrono::seconds(5));
    if (status == std::future_status::timeout) {
        LOGE("executeCommand: timeout waiting for command completion");
        return false;
    }
    return future.get();
}

bool EGLManager::hasSurface() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_surface != EGL_NO_SURFACE && m_window != nullptr;
}

bool EGLManager::hasContext() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_context != EGL_NO_CONTEXT && m_display != EGL_NO_DISPLAY;
}

EGLDisplay EGLManager::getDisplay() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_display;
}

EGLContext EGLManager::getContext() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_context;
}

EGLSurface EGLManager::getSurface() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_surface;
}

int EGLManager::getSurfaceWidth() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_surfaceWidth;
}

int EGLManager::getSurfaceHeight() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_surfaceHeight;
}

bool EGLManager::makeCurrent() {
    // Doit être appelé depuis le thread EGL
    if (m_display == EGL_NO_DISPLAY || m_context == EGL_NO_CONTEXT || m_surface == EGL_NO_SURFACE) {
        return false;
    }
    return eglMakeCurrent(m_display, m_surface, m_surface, m_context) == EGL_TRUE;
}

void EGLManager::releaseCurrent() {
    if (m_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
}

bool EGLManager::swapBuffers() {
    if (m_display == EGL_NO_DISPLAY || m_surface == EGL_NO_SURFACE) {
        return false;
    }
    return eglSwapBuffers(m_display, m_surface) == EGL_TRUE;
}

void EGLManager::runLoop() {
    LOGI("EGL thread loop started");

    while (m_running.load()) {
        Command cmd;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return !m_commandQueue.empty() || !m_running.load(); });

            if (!m_running.load() && m_commandQueue.empty()) {
                break;
            }

            if (m_commandQueue.empty()) {
                continue;
            }

            cmd = std::move(m_commandQueue.front());
            m_commandQueue.pop();
        }

        bool result = processCommand(cmd);

        if (cmd.callback) {
            cmd.callback(result);
        }

        // Si commande SHUTDOWN, sortir de la boucle
        if (cmd.type == CommandType::SHUTDOWN) {
            break;
        }
    }

    // Nettoyage final si nécessaire
    if (m_display != EGL_NO_DISPLAY) {
        destroyEglContext();
    }

    LOGI("EGL thread loop exited");
}

bool EGLManager::processCommand(Command& cmd) {
    switch (cmd.type) {
        case CommandType::CREATE_SURFACE:
            return createEglContext(cmd.window);

        case CommandType::RESIZE_SURFACE:
            return resizeEglSurface(cmd.width, cmd.height);

        case CommandType::DESTROY_SURFACE:
            destroyEglContext();
            return true;

        case CommandType::MAKE_CURRENT:
            return makeCurrent();

        case CommandType::SWAP_BUFFERS:
            return swapBuffers();

        case CommandType::SHUTDOWN:
            destroyEglContext();
            return true;

        default:
            LOGW("Unknown command type: %d", static_cast<int>(cmd.type));
            return false;
    }
}

bool EGLManager::createEglContext(ANativeWindow* window) {
    if (!window) {
        LOGE("createEglContext: null window");
        return false;
    }

    // Détruire l'ancien contexte s'il existe
    if (m_display != EGL_NO_DISPLAY) {
        destroyEglContext();
    }

    // Acquérir la fenêtre
    if (m_window) {
        ANativeWindow_release(m_window);
    }
    ANativeWindow_acquire(window);
    m_window = window;

    // Obtenir l'affichage EGL
    m_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (m_display == EGL_NO_DISPLAY) {
        LOGE("eglGetDisplay failed: 0x%x", eglGetError());
        return false;
    }

    EGLint major = 0, minor = 0;
    if (!eglInitialize(m_display, &major, &minor)) {
        LOGE("eglInitialize failed: 0x%x", eglGetError());
        return false;
    }
    LOGI("EGL initialized: %d.%d", major, minor);

    // Choisir la configuration
    const EGLint configAttribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };

    EGLConfig config = nullptr;
    EGLint count = 0;
    if (!eglChooseConfig(m_display, configAttribs, &config, 1, &count) || count == 0) {
        LOGE("eglChooseConfig failed: 0x%x", eglGetError());
        return false;
    }
    m_config = config;

    // Créer le contexte OpenGL ES 3.0
    const EGLint contextAttribs[] = {
        EGL_CONTEXT_CLIENT_VERSION, 3,
        EGL_CONTEXT_OPENGL_DEBUG, EGL_TRUE,
        EGL_NONE
    };
    m_context = eglCreateContext(m_display, m_config, EGL_NO_CONTEXT, contextAttribs);
    if (m_context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext failed: 0x%x", eglGetError());
        return false;
    }

    // Créer la surface de fenêtre
    m_surface = eglCreateWindowSurface(m_display, m_config, m_window, nullptr);
    if (m_surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
        return false;
    }

    // Rendre le contexte courant
    if (!eglMakeCurrent(m_display, m_surface, m_surface, m_context)) {
        LOGE("eglMakeCurrent failed: 0x%x", eglGetError());
        return false;
    }

    // Récupérer les dimensions
    EGLint w = 0, h = 0;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH, &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);
    m_surfaceWidth = w;
    m_surfaceHeight = h;

    m_initialized = true;

    LOGI("EGL context created successfully: %dx%d, GLES 3.0", m_surfaceWidth, m_surfaceHeight);

    // Log version OpenGL ES
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    LOGI("GL_VERSION: %s", version ? version : "unknown");
    LOGI("GL_RENDERER: %s", renderer ? renderer : "unknown");

    return true;
}

void EGLManager::destroyEglContext() {
    if (m_display != EGL_NO_DISPLAY) {
        // Rendre le contexte non-courant
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);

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
    }

    if (m_window) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
    }

    m_config = nullptr;
    m_surfaceWidth = 0;
    m_surfaceHeight = 0;
    m_initialized = false;

    LOGI("EGL context destroyed");
}

bool EGLManager::resizeEglSurface(int width, int height) {
    if (m_display == EGL_NO_DISPLAY || m_surface == EGL_NO_SURFACE) {
        LOGW("resizeEglSurface: no surface to resize");
        return false;
    }

    // Sur Android, la surface est redimensionnée automatiquement par le système
    // quand la fenêtre change. On vérifie juste la nouvelle taille.
    EGLint w = 0, h = 0;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH, &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);
    m_surfaceWidth = w;
    m_surfaceHeight = h;

    LOGI("EGL surface resized: %dx%d", m_surfaceWidth, m_surfaceHeight);
    return true;
}

} // namespace flightgear_android
