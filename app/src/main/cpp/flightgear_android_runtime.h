#ifndef FLIGHTGEAR_ANDROID_RUNTIME_H
#define FLIGHTGEAR_ANDROID_RUNTIME_H

#include <jni.h>
#include <android/native_window.h>

#include <string>
#include <mutex>
#include <atomic>
#include <memory>
#include <condition_variable>

// Forward declarations
class FGGlobals;
class SGSubsystemMgr;
class FGRenderer;

namespace flightgear_android {

class EGLManager;
class PrototypeRenderer;

/**
 * FlightGearAndroidRuntime — initialisation et pilotage du moteur FlightGear
 * sur Android.
 *
 * Architecture :
 * - Thread de rendu unique (owner du contexte EGL via EGLManager)
 * - Initialisation séquentielle : fgInitConfig -> fgInitGeneral ->
 *   fgCreateSubsystems -> fgPostInitSubsystems
 * - Boucle de simulation et de rendu (runFrame) appelée depuis le thread de rendu
 * - Pause / reprise / arrêt propre
 * - Accès à la Property Tree pour les commandes tactiles (via JNI, thread-safe)
 */
class FlightGearAndroidRuntime {
public:
    FlightGearAndroidRuntime();
    ~FlightGearAndroidRuntime();

    // Non-copyable
    FlightGearAndroidRuntime(const FlightGearAndroidRuntime&) = delete;
    FlightGearAndroidRuntime& operator=(const FlightGearAndroidRuntime&) = delete;

    /**
     * Initialise le moteur FlightGear (sans surface).
     * fg_root : chemin vers les données FlightGear sur l'appareil (FG_ROOT)
     * aircraft : nom de l'avion à charger (ex: "c172p")
     * argc/argv : arguments de ligne de commande passés à fgInitConfig
     * Retourne true si l'initialisation a réussi.
     */
    bool init(const std::string& fg_root,
              const std::string& aircraft,
              int argc, char** argv);

    /**
     * Crée la surface EGL sur le thread de rendu.
     * Appelé depuis le thread UI via JNI quand SurfaceHolder.surfaceCreated.
     * Bloque jusqu'à création effective du contexte EGL.
     */
    bool createSurface(ANativeWindow* window);

    /**
     * Notifie un changement de taille de surface.
     * Appelé depuis le thread UI via JNI.
     */
    void resizeSurface(int width, int height);

    /**
     * Détruit la surface EGL sur le thread de rendu.
     * Appelé depuis le thread UI via JNI quand SurfaceHolder.surfaceDestroyed.
     * Bloque jusqu'à destruction effective.
     */
    void destroySurface();

    /**
     * Pause la simulation (appel onPause).
     */
    void pause();

    /**
     * Reprend la simulation (appel onResume).
     */
    void resume();

    /**
     * Arrêt propre du moteur FlightGear et du contexte EGL.
     */
    void shutdown();

    /**
     * Une itération de la boucle simulation + rendu.
     * DOIT être appelée depuis le thread de rendu (qui possède le contexte EGL).
     * Retourne false si le moteur demande l'arrêt.
     */
    bool runFrame();

    /**
     * Injecte un événement tactile sur une propriété FlightGear.
     * Thread-safe (utilise mutex).
     */
    void setPropertyFloat(const char* path, double value);
    void setPropertyBool(const char* path, bool value);
    void setPropertyInt(const char* path, int value);

    /**
     * Lit une valeur de la Property Tree.
     * Thread-safe.
     */
    double getPropertyFloat(const char* path, double defaultValue = 0.0);
    bool getPropertyBool(const char* path, bool defaultValue = false);
    int getPropertyInt(const char* path, int defaultValue = 0);

    // --- Mode Prototype (tests graphiques) ---
    enum class PrototypeMode {
        NONE,           // Mode normal FlightGear
        TEST_A_COLOR,   // Test A: Ecran couleur unie (GLES3)
        TEST_B_OSG_TRIANGLE, // Test B: Triangle OSG statique
        TEST_C_OSG_CUBE      // Test C: Cube OSG animé
    };

    /**
     * Active le mode prototype (tests graphiques sans FlightGear complet).
     * Peut être appelé à tout moment (thread-safe).
     */
    void setPrototypeMode(PrototypeMode mode);

    PrototypeMode getPrototypeMode() const;

    bool isPrototypeMode() const { return m_prototypeMode != PrototypeMode::NONE; }

    bool isInitialized() const { return m_initialized; }
    bool isRunning() const { return m_running.load(); }
    bool hasSurface() const;

    // Accès au manager EGL pour OSG/FG
    EGLManager* getEGLManager() { return m_eglManager.get(); }

private:
    bool m_initialized = false;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_paused{false};
    mutable std::mutex m_mutex;

    FGGlobals* m_globals = nullptr;
    SGSubsystemMgr* m_subsystem_mgr = nullptr;
    FGRenderer* m_renderer = nullptr;

    std::unique_ptr<EGLManager> m_eglManager;
    std::unique_ptr<PrototypeRenderer> m_prototypeRenderer;

    PrototypeMode m_prototypeMode = PrototypeMode::NONE;

    // Charge la configuration minimale de lancement
    bool loadStartupConfig(const std::string& aircraft);

    // Intégration OSG : configurer le GraphicsContext pour utiliser notre EGL
    bool setupOSGGraphicsContext();
};

} // namespace flightgear_android

#endif // FLIGHTGEAR_ANDROID_RUNTIME_H
