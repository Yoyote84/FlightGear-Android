#ifndef FLIGHTGEAR_ANDROID_RUNTIME_H
#define FLIGHTGEAR_ANDROID_RUNTIME_H

#include <jni.h>
#include <android/native_window.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>

// Forward declarations
class FGGlobals;
class SGSubsystemMgr;
class FGRenderer;

namespace flightgear_android {

class EGLManager;
class PrototypeRenderer;

/**
 * FlightGearAndroidRuntime — propriétaire de l'état natif de l'application.
 *
 * CONTRAT DE THREAD (docs/EGL_OWNERSHIP.md) :
 *
 *   Thread de rendu (unique propriétaire EGL/GL/OSG) :
 *     createSurface(), resizeSurface(), destroySurface(), runFrame(),
 *     shutdown()
 *
 *   N'importe quel thread (état atomique uniquement) :
 *     setPrototypeMode(), getPrototypeMode(), isPrototypeMode(),
 *     isEngineInitialized(), hasSurface(), pause(), resume()
 *
 *   Thread d'initialisation dédié (jamais le thread UI) :
 *     init()
 *
 * Le mode prototype (tests A/B/C) est indépendant de l'initialisation
 * FlightGear : le Test A (GLES3 + swap) fonctionne sans FG_ROOT, sans avion
 * et sans sous-système. C'était le défaut D4 du rapport : le test graphique
 * était derrière la dépendance qu'il devait isoler.
 */
class FlightGearAndroidRuntime {
public:
    enum class PrototypeMode {
        NONE,                // Mode normal FlightGear
        TEST_A_COLOR,        // Test A: écran couleur unie (GLES3 direct)
        TEST_B_OSG_TRIANGLE, // Test B: triangle OSG statique
        TEST_C_OSG_CUBE      // Test C: cube OSG animé
    };

    FlightGearAndroidRuntime();
    ~FlightGearAndroidRuntime();

    // Non-copyable
    FlightGearAndroidRuntime(const FlightGearAndroidRuntime&) = delete;
    FlightGearAndroidRuntime& operator=(const FlightGearAndroidRuntime&) = delete;

    /**
     * Initialise le moteur FlightGear (sans surface, sans EGL).
     * Doit être appelé depuis un thread d'initialisation dédié.
     * N'active pas la boucle de rendu : voir createSurface()/runFrame().
     */
    bool init(const std::string& fg_root,
              const std::string& aircraft,
              int argc, char** argv);

    /**
     * Crée la surface EGL + le contexte GLES3.
     * Thread de rendu uniquement. Ne dépend PAS de init().
     * Retourne true si la surface est utilisable (mode prototype ou moteur).
     */
    bool createSurface(ANativeWindow* window);

    /**
     * Met à jour les dimensions après un changement de surface.
     * Thread de rendu uniquement.
     */
    void resizeSurface(int width, int height);

    /**
     * Détruit le renderer prototype puis la surface + le contexte EGL.
     * Thread de rendu uniquement. Le thread Java doit avoir arrêté la boucle
     * et attendu la frame en cours avant d'appeler cette méthode (barrière).
     */
    void destroySurface();

    /**
     * Une itération de la boucle.
     * Thread de rendu uniquement.
     * Retourne false uniquement si le moteur demande explicitement l'arrêt.
     */
    bool runFrame();

    /**
     * Active/désactive un mode prototype. Sûr depuis l'UI : le changement est
     * appliqué par le thread de rendu au début de la frame suivante.
     */
    void setPrototypeMode(PrototypeMode mode);
    PrototypeMode getPrototypeMode() const;

    bool isPrototypeMode() const {
        return m_activePrototypeMode.load() != PrototypeMode::NONE;
    }

    bool isEngineInitialized() const { return m_engineInitialized.load(); }
    bool hasSurface() const;

    void pause() { m_paused.store(true); }
    void resume() { m_paused.store(false); }

    /**
     * Arrêt propre : détruit la surface EGL (si présente) puis fgExit().
     * Thread de rendu uniquement.
     */
    void shutdown();

    // --- Propriétés FlightGear (thread-safe, no-op sans moteur) ---
    void setPropertyFloat(const char* path, double value);
    void setPropertyBool(const char* path, bool value);
    void setPropertyInt(const char* path, int value);

    double getPropertyFloat(const char* path, double defaultValue = 0.0);
    bool getPropertyBool(const char* path, bool defaultValue = false);
    int getPropertyInt(const char* path, int defaultValue = 0);

    // Accès au manager EGL (réservé au thread de rendu)
    EGLManager* getEGLManager() { return m_eglManager.get(); }

private:
    // Applique m_pendingPrototypeMode sur le thread de rendu.
    void applyPendingPrototypeMode();

    bool loadStartupConfig(const std::string& aircraft);
    bool setupOSGGraphicsContext();

    // --- État moteur (protégé par m_mutex) ---
    std::atomic<bool> m_engineInitialized{false};
    mutable std::mutex m_mutex;

    FGGlobals* m_globals = nullptr;
    SGSubsystemMgr* m_subsystem_mgr = nullptr;
    FGRenderer* m_renderer = nullptr;

    // --- État graphique ---
    std::unique_ptr<EGLManager> m_eglManager;          // créé au constructeur
    std::unique_ptr<PrototypeRenderer> m_prototypeRenderer; // thread de rendu

    std::atomic<PrototypeMode> m_pendingPrototypeMode{PrototypeMode::NONE};
    std::atomic<PrototypeMode> m_activePrototypeMode{PrototypeMode::NONE};
    std::atomic<bool> m_paused{false};

    double m_prototypeTimeSec = 0.0;
    std::chrono::steady_clock::time_point m_lastFrameTime;
    bool m_viewerRealized = false; // thread de rendu uniquement
};

} // namespace flightgear_android

#endif // FLIGHTGEAR_ANDROID_RUNTIME_H
