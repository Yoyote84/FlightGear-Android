#ifndef EGL_MANAGER_H
#define EGL_MANAGER_H

#include <android/native_window.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <mutex>
#include <condition_variable>
#include <atomic>
#include <functional>
#include <queue>
#include <thread>

namespace flightgear_android {

/**
 * EGLManager — Gestion du contexte EGL/OpenGL ES sur le thread de rendu.
 *
 * Architecture :
 * - Le thread de rendu (renderThread) est le SEUL propriétaire du contexte EGL.
 * - Le thread UI communique via une file de commandes thread-safe.
 * - Opérations supportées : CREATE_SURFACE, RESIZE, DESTROY_SURFACE, MAKE_CURRENT, SWAP_BUFFERS.
 * - Synchronisation via condition_variable pour attendre la completion.
 */
class EGLManager {
public:
    enum class CommandType {
        NONE,
        CREATE_SURFACE,   // Créer contexte EGL + surface depuis ANativeWindow
        RESIZE_SURFACE,   // Redimensionner (eglQuerySurface)
        DESTROY_SURFACE,  // Détruire surface + contexte EGL
        MAKE_CURRENT,     // eglMakeCurrent (pour OSG/FG)
        SWAP_BUFFERS,     // eglSwapBuffers
        SHUTDOWN          // Arrêt propre
    };

    struct Command {
        CommandType type = CommandType::NONE;
        ANativeWindow* window = nullptr;
        int width = 0;
        int height = 0;
        std::function<void(bool)> callback; // Appelé quand la commande est terminée
    };

    EGLManager();
    ~EGLManager();

    // Non-copyable, non-movable
    EGLManager(const EGLManager&) = delete;
    EGLManager& operator=(const EGLManager&) = delete;

    /**
     * Démarre le thread interne de gestion EGL.
     * Doit être appelé avant toute commande.
     */
    void start();

    /**
     * Arrête le thread EGL et détruit le contexte.
     * Bloque jusqu'à completion.
     */
    void stop();

    /**
     * Envoie une commande à exécuter sur le thread EGL.
     * Retourne immédiatement (asynchrone) sauf si callback fourni.
     */
    void postCommand(Command&& cmd);

    /**
     * Version synchrone : attend que la commande soit exécutée.
     * Retourne true si succès.
     */
    bool executeCommand(Command&& cmd);

    // Getters pour l'état actuel (thread-safe)
    bool hasSurface() const;
    bool hasContext() const;
    EGLDisplay getDisplay() const;
    EGLContext getContext() const;
    EGLSurface getSurface() const;
    int getSurfaceWidth() const;
    int getSurfaceHeight() const;

    // Pour OSG/FG : rendre le contexte courant sur le thread appelant
    // (doit être appelé depuis le thread EGL)
    bool makeCurrent();
    void releaseCurrent();
    bool swapBuffers();

private:
    void runLoop();
    bool processCommand(Command& cmd);

    bool createEglContext(ANativeWindow* window);
    void destroyEglContext();
    bool resizeEglSurface(int width, int height);

    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::queue<Command> m_commandQueue;
    std::atomic<bool> m_running{false};
    std::thread m_thread;

    // État EGL (accédé seulement depuis m_thread)
    EGLDisplay m_display = EGL_NO_DISPLAY;
    EGLContext m_context = EGL_NO_CONTEXT;
    EGLSurface m_surface = EGL_NO_SURFACE;
    EGLConfig m_config = nullptr;
    ANativeWindow* m_window = nullptr;
    int m_surfaceWidth = 0;
    int m_surfaceHeight = 0;
    bool m_initialized = false;
};

} // namespace flightgear_android

#endif // EGL_MANAGER_H
