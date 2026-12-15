#ifndef FLIGHTGEAR_ANDROID_RUNTIME_H
#define FLIGHTGEAR_ANDROID_RUNTIME_H

#include <jni.h>
#include <android/native_window.h>

#include <string>
#include <mutex>
#include <atomic>
#include <memory>

// Forward declarations
class FGGlobals;
class SGSubsystemMgr;
class FGRenderer;

namespace flightgear_android {

/**
 * FlightGearAndroidRuntime — initialisation et pilotage du moteur FlightGear
 * sur Android.
 *
 * Responsabilités :
 *  - Configuration de FG_ROOT et des chemins de données
 *  - Appel séquence d'initialisation : fgInitConfig -> fgInitGeneral ->
 *    fgCreateSubsystems -> fgPostInitSubsystems
 *  - Boucle de simulation et de rendu (appelée depuis le thread de rendu)
 *  - Pause / reprise / arrêt propre
 *  - Accès à la Property Tree pour les commandes tactiles (via JNI)
 */
class FlightGearAndroidRuntime {
public:
    FlightGearAndroidRuntime();
    ~FlightGearAndroidRuntime();

    // Non-copyable
    FlightGearAndroidRuntime(const FlightGearAndroidRuntime&) = delete;
    FlightGearAndroidRuntime& operator=(const FlightGearAndroidRuntime&) = delete;

    /**
     * Initialise le moteur FlightGear.
     * fg_root : chemin vers les données FlightGear sur l'appareil (FG_ROOT)
     * aircraft : nom de l'avion à charger (ex: "c172p")
     * argc/argv : arguments de ligne de commande passés à fgInitConfig
     * Retourne true si l'initialisation a reussi.
     */
    bool init(const std::string& fg_root,
              const std::string& aircraft,
              int argc, char** argv);

    /**
     * Lie une surface Android (EGL) au moteur graphique.
     * Appel depuis le thread UI via JNI quand SurfaceHolder.surfaceCreated.
     */
    bool bindSurface(ANativeWindow* window, int width, int height);

    /**
     * Notifie un changement de taille de surface (rotation, pliage/depliage Z Flip6).
     */
    void resizeSurface(int width, int height);

    /**
     * Relache la surface. Appel quand SurfaceHolder.surfaceDestroyed.
     */
    void releaseSurface();

    /**
     * Pause la simulation (appel onPause). Le rendu s'arrete.
     */
    void pause();

    /**
     * Reprend la simulation (appel onResume).
     */
    void resume();

    /**
     * Arret propre du moteur FlightGear.
     */
    void shutdown();

    /**
     * Une itération de la boucle simulation + rendu.
     * Doit etre appelee depuis le thread qui possede le contexte EGL.
     * Retourne false si le moteur demande l'arret.
     */
    bool runFrame();

    /**
     * Injecte un evenement tactile sur une propriete FlightGear.
     * Les chemins de propriete suivent la convention Property Tree (ex:
     * /controls/flight/elevator, /controls/engines/engine[0]/throttle).
     */
    void setPropertyFloat(const char* path, double value);
    void setPropertyBool(const char* path, bool value);
    void setPropertyInt(const char* path, int value);

    /**
     * Lit une valeur de la Property Tree.
     */
    double getPropertyFloat(const char* path, double defaultValue = 0.0);
    bool getPropertyBool(const char* path, bool defaultValue = false);
    int getPropertyInt(const char* path, int defaultValue = 0);

    bool isInitialized() const { return m_initialized; }
    bool isRunning() const { return m_running.load(); }

private:
    bool m_initialized = false;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_paused{false};
    std::mutex m_mutex;

    FGGlobals* m_globals = nullptr;
    SGSubsystemMgr* m_subsystem_mgr = nullptr;
    FGRenderer* m_renderer = nullptr;

    ANativeWindow* m_window = nullptr;
    int m_surface_width = 0;
    int m_surface_height = 0;

    // Charge la configuration minimale de lancement (aviation, scenery, etc.)
    bool loadStartupConfig(const std::string& aircraft);
};

} // namespace flightgear_android

#endif // FLIGHTGEAR_ANDROID_RUNTIME_H
