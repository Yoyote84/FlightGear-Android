#include "flightgear_android_runtime.h"

#include <android/log.h>
#include <android/native_window.h>

#include <config.h>

#include <simgear/misc/sg_path.hxx>
#include <simgear/props/props.hxx>
#include <simgear/structure/subsystem_mgr.hxx>
#include <simgear/timing/sg_time.hxx>

#include <Main/fg_init.hxx>
#include <Main/fg_os.hxx>
#include <Main/fg_props.hxx>
#include <Main/globals.hxx>
#include <Main/options.hxx>
#include <Main/fg_commands.hxx>
#include <Viewer/CameraGroup.hxx>
#include <Viewer/renderer.hxx>
#include <Viewer/WindowSystemAdapter.hxx>
#include <Viewer/fg_os_osgviewer.cxx>
#include <osgViewer/ViewerBase>
#include <osgViewer/Viewer>

#include <chrono>

#define LOG_TAG "FlightGearAndroidRuntime"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

FlightGearAndroidRuntime::FlightGearAndroidRuntime() = default;

FlightGearAndroidRuntime::~FlightGearAndroidRuntime() {
    shutdown();
}

bool FlightGearAndroidRuntime::init(const std::string& fg_root,
                                     const std::string& aircraft,
                                     int argc, char** argv) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_initialized) {
        LOGW("FlightGear runtime already initialized");
        return true;
    }

    LOGI("Initialisation du moteur FlightGear Android...");
    LOGI("FG_ROOT: %s", fg_root.c_str());
    LOGI("Aircraft: %s", aircraft.c_str());

    // Configure FG_ROOT via l'environnement (lu par SimGear/FG au demarrage)
    setenv("FG_ROOT", fg_root.c_str(), 1);

    // --- Etape 1 : fgInitConfig ---
    // Lit la configuration (fichiers + ligne de commande)
    int cfg_result = fgInitConfig(argc, argv, false);
    LOGI("fgInitConfig retourne %d", cfg_result);

    // --- Etape 2 : configuration minimale de l'avion et des donnees ---
    if (!loadStartupConfig(aircraft)) {
        LOGE("Echec du chargement de la configuration de demarrage");
        return false;
    }

    // --- Etape 3 : fgInitGeneral ---
    if (!fgInitGeneral()) {
        LOGE("fgInitGeneral a echoue");
        return false;
    }
    LOGI("fgInitGeneral OK");

    // --- Etape 4 : fgCreateSubsystems ---
    fgCreateSubsystems(false);
    LOGI("fgCreateSubsystems OK");

    // --- Etape 5 : fgPostInitSubsystems ---
    fgPostInitSubsystems();
    LOGI("fgPostInitSubsystems OK");

    // Recuperer les globaux pour l'acces a la Property Tree
    m_globals = globals;
    if (m_globals) {
        m_subsystem_mgr = m_globals->get_subsystem_mgr();
        m_renderer = m_globals->get_renderer();
    }

    m_initialized = true;
    m_running = true;

    LOGI("Moteur FlightGear initialise avec succes");
    return true;
}

bool FlightGearAndroidRuntime::loadStartupConfig(const std::string& aircraft) {
    // Configure les propriétés de démarrage minimales via la Property Tree.
    // Ces valeurs sont lues par fgInitGeneral et les subsystems.

    // General
    fgSetBool("/sim/rendering/initialized", false);
    fgSetInt("/sim/startup/xsize", m_surface_width > 0 ? m_surface_width : 1280);
    fgSetInt("/sim/startup/ysize", m_surface_height > 0 ? m_surface_height : 720);
    fgSetInt("/sim/startup/window-xsize", m_surface_width > 0 ? m_surface_width : 1280);
    fgSetInt("/sim/startup/window-ysize", m_surface_height > 0 ? m_surface_height : 720);

    // Flight model
    fgSetString("/sim/flight-model", "jsb");
    fgSetString("/sim/aircraft", aircraft.c_str());

    // Rendering — mode léger pour le premier démarrage (pas de nuages, pas d'IA)
    fgSetBool("/sim/rendering/rembrandt", false);
    fgSetBool("/sim/rendering/shadows", false);
    fgSetBool("/sim/rendering/clouds", false);

    // Pas de trafic IA au demarrage
    fgSetBool("/sim/traffic/manager/enabled", false);

    // Headless: pas de fenetre desktop
    fgSetBool("/sim/startup/headless", false);

    return true;
}

bool FlightGearAndroidRuntime::bindSurface(ANativeWindow* window, int width, int height) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_initialized) {
        LOGE("bindSurface appele avant init()");
        return false;
    }

    m_window = window;
    m_surface_width = width;
    m_surface_height = height;

    if (window) {
        ANativeWindow_acquire(window);
    }

    // Notifie le moteur graphique via OSG si le renderer est disponible
    if (m_renderer) {
        // OSG utilisera le contexte EGL cree par android_egl_surface.cpp
        // La surface est associee via le contexte EGL courant du thread
        LOGI("Surface liee au renderer: %dx%d", width, height);
    }

    return true;
}

void FlightGearAndroidRuntime::resizeSurface(int width, int height) {
    std::lock_guard<std::mutex> lock(m_mutex);

    m_surface_width = width;
    m_surface_height = height;

    if (m_renderer) {
        m_renderer->resize(width, height);
        LOGI("Renderer redimensionne: %dx%d", width, height);
    }
}

void FlightGearAndroidRuntime::releaseSurface() {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_window) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
    }

    LOGI("Surface relachee");
}

void FlightGearAndroidRuntime::pause() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_paused = true;
    LOGI("Simulation en pause");
}

void FlightGearAndroidRuntime::resume() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_paused = false;
    LOGI("Simulation reprise");
}

void FlightGearAndroidRuntime::shutdown() {
    if (!m_initialized) {
        return;
    }

    m_running = false;

    // Arret propre de FlightGear
    if (m_globals) {
        fgExit(0);
    }

    m_initialized = false;
    m_globals = nullptr;
    m_subsystem_mgr = nullptr;
    m_renderer = nullptr;

    if (m_window) {
        ANativeWindow_release(m_window);
        m_window = nullptr;
    }

    LOGI("Moteur FlightGear arrete");
}

bool FlightGearAndroidRuntime::runFrame() {
    if (!m_initialized || !m_running) {
        return m_initialized;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_globals || !m_renderer || !m_subsystem_mgr) {
        return false;
    }

    // --- 1. Realize viewer on first frame ---
    static bool viewerRealized = false;
    osgViewer::ViewerBase* viewerBase = m_renderer->getViewerBase();
    if (viewerBase && !viewerRealized) {
        viewerBase->setReleaseContextAtEndOfFrameHint(false);
        if (!viewerBase->isRealized()) {
            viewerBase->realize();
            LOGI("OSG Viewer realized");
        }
        viewerRealized = true;
    }

    // --- 2. Calcul du delta time ---
    static auto lastFrameTime = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - lastFrameTime).count();
    lastFrameTime = now;

    // Si en pause, dt = 0 (le subsystem manager gère ce cas)
    if (m_paused) {
        dt = 0.0;
    } else {
        // Limiter dt (éviter les sauts après pause)
        if (dt > 0.1) dt = 0.016; // max ~60 FPS
    }

    // Mettre à jour le temps de simulation global
    m_globals->inc_sim_time_sec(dt);

    // --- 3. Idle handler (Nasal GC, signaux frame, timing stats) ---
    // Doit être appelé AVANT renderer->update() et viewer->frame()
    fgIdleHandler idleFunc = m_renderer->getEventHandler()->getIdleHandler();
    if (idleFunc) {
        (*idleFunc)();
    }

    // --- 4. Mise à jour des subsystems (FDM, instruments, autopilot, etc.) ---
    // Le subsystem manager appelle update(dt) sur chaque subsystem enregistré
    // Si dt=0 (pause), il fait quand même une itération pour garder l'état
    m_subsystem_mgr->update(dt);

    // --- 5. Mise à jour du renderer (OSG scene graph) ---
    // Cela déclenche le cull traversal
    if (m_renderer) {
        m_renderer->update();
    }

    // --- 6. Frame OSG complet (draw + swap buffers) ---
    if (viewerBase) {
        viewerBase->frame(m_globals->get_sim_time_sec());
    }

    return true;
}

void FlightGearAndroidRuntime::setPropertyFloat(const char* path, double value) {
    if (!path || !m_globals) return;
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) {
        node->setDoubleValue(value);
    }
}

void FlightGearAndroidRuntime::setPropertyBool(const char* path, bool value) {
    if (!path || !m_globals) return;
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) {
        node->setBoolValue(value);
    }
}

void FlightGearAndroidRuntime::setPropertyInt(const char* path, int value) {
    if (!path || !m_globals) return;
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) {
        node->setIntValue(value);
    }
}

double FlightGearAndroidRuntime::getPropertyFloat(const char* path, double defaultValue) {
    if (!path || !m_globals) return defaultValue;
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getDoubleValue() : defaultValue;
}

bool FlightGearAndroidRuntime::getPropertyBool(const char* path, bool defaultValue) {
    if (!path || !m_globals) return defaultValue;
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getBoolValue() : defaultValue;
}

int FlightGearAndroidRuntime::getPropertyInt(const char* path, int defaultValue) {
    if (!path || !m_globals) return defaultValue;
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getIntValue() : defaultValue;
}

} // namespace flightgear_android
