#ifndef EGL_MANAGER_H
#define EGL_MANAGER_H

#include <android/native_window.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <atomic>
#include <thread>

namespace flightgear_android {

/**
 * EGLManager — état EGL/GLES d'une surface Android.
 *
 * CONTRAT DE THREAD (voir docs/EGL_OWNERSHIP.md) :
 *
 *   Ces méthodes DOIVENT être appelées depuis le thread de rendu, seul
 *   propriétaire du contexte EGL :
 *     createSurface(), destroySurface(), resizeSurface(),
 *     ensureCurrent(), releaseCurrent(), swapBuffers()
 *
 *   Ces méthodes sont sûres depuis n'importe quel thread (état atomique) :
 *     hasSurface(), hasContext(), width(), height()
 *
 * Aucun thread interne, aucune file de commandes : la sérialisation est
 * assurée par l'unique thread appelant (RenderThread côté Java). Toute
 * commande de surface est postée sur ce thread par MainActivity, qui attend
 * l'acquittement avant de rendre la main (barrière de destruction).
 *
 * Historique : la version précédente possédait son propre thread et une file
 * de commandes, ce qui faisait deux propriétaires du contexte (le thread
 * interne créait, le thread de rendu utilisait). Voir
 * docs/REA_FLIGHTGEAR_ANDROID_PROJECTION.md, défauts D6/D7/D8/D9/D10/D11.
 */
class EGLManager {
public:
    EGLManager();
    ~EGLManager();

    // Non-copyable, non-movable
    EGLManager(const EGLManager&) = delete;
    EGLManager& operator=(const EGLManager&) = delete;

    /**
     * Crée (ou recrée) la surface EGL pour `window`.
     * Thread de rendu uniquement. Bloque le temps de la création.
     * En cas de succès, le contexte est courant sur ce thread.
     */
    bool createSurface(ANativeWindow* window);

    /**
     * Détruit surface + contexte + display et libère la fenêtre.
     * Thread de rendu uniquement.
     */
    void destroySurface();

    /**
     * Met à jour les dimensions connues après un changement de surface.
     * Thread de rendu uniquement.
     */
    bool resizeSurface(int width, int height);

    /**
     * Rend le contexte courant s'il ne l'est pas déjà. No-op sinon.
     * Thread de rendu uniquement.
     */
    bool ensureCurrent();

    /**
     * Détache le contexte du thread appelant.
     * Thread de rendu uniquement.
     */
    void releaseCurrent();

    /**
     * Présente l'image. Appelle ensureCurrent() au préalable.
     * Thread de rendu uniquement.
     */
    bool swapBuffers();

    // --- Lecture d'état, sûre depuis tout thread ---
    bool hasSurface() const { return m_hasSurface.load(std::memory_order_acquire); }
    bool hasContext() const { return m_hasContext.load(std::memory_order_acquire); }
    int width() const { return m_width.load(std::memory_order_acquire); }
    int height() const { return m_height.load(std::memory_order_acquire); }

    // --- Handles EGL, à réserver au thread de rendu ---
    EGLDisplay display() const { return m_display; }
    EGLContext context() const { return m_context; }
    EGLSurface surface() const { return m_surface; }

private:
    /**
     * Vérifie que l'appel provient bien du thread propriétaire.
     * Journalise une erreur et retourne false sinon (le contexte EGL n'est
     * jamais touché depuis un autre thread).
     */
    bool checkOwner(const char* operation) const;

    bool initializeDisplay();
    void destroyContextObjects();

    // État EGL — accédé uniquement depuis le thread propriétaire.
    EGLDisplay m_display = EGL_NO_DISPLAY;
    EGLContext m_context = EGL_NO_CONTEXT;
    EGLSurface m_surface = EGL_NO_SURFACE;
    EGLConfig m_config = nullptr;
    ANativeWindow* m_window = nullptr;

    // État observable depuis d'autres threads.
    std::atomic<bool> m_hasSurface{false};
    std::atomic<bool> m_hasContext{false};
    std::atomic<bool> m_current{false};
    std::atomic<int> m_width{0};
    std::atomic<int> m_height{0};

    // Thread propriétaire, fixé à la première création de surface.
    mutable std::thread::id m_owner;
};

} // namespace flightgear_android

#endif // EGL_MANAGER_H
