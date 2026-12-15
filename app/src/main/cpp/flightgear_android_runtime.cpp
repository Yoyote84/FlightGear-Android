#include <sys/socket.h>
#include "android_socket_stub.h"

#include "flightgear_android_runtime.h"
#include "egl_manager.h"
#include "prototype_renderer.h"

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
#include <osg/GraphicsContext>
#include <osg/DisplaySettings>

#define LOG_TAG "FlightGearAndroidRuntime"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

FlightGearAndroidRuntime::FlightGearAndroidRuntime()
    : m_eglManager(std::make_unique<EGLManager>()),
      m_lastFrameTime(std::chrono::steady_clock::now()) {}

FlightGearAndroidRuntime::~FlightGearAndroidRuntime() {
    // En pratique shutdown() a déjà été appelé depuis le thread de rendu.
    if (m_engineInitialized.load() || hasSurface()) {
        shutdown();
    }
}

bool FlightGearAndroidRuntime::init(const std::string& fg_root,
                                   const std::string& aircraft,
                                   int argc, char** argv) {
    // Initialisation lourde : jamais sur le thread UI, jamais sur le thread de
    // rendu (qui doit continuer à présenter des frames).
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_engineInitialized.load()) {
        LOGW("FlightGear runtime already initialized");
        return true;
    }

    LOGI("Initialisation du moteur FlightGear Android...");
    LOGI("FG_ROOT: %s", fg_root.c_str());
    LOGI("Aircraft: %s", aircraft.c_str());

    setenv("FG_ROOT", fg_root.c_str(), 1);

    // --- Etape 1 : fgInitConfig ---
    int cfg_result = fgInitConfig(argc, argv, false);
    LOGI("fgInitConfig retourne %d", cfg_result);

    // --- Etape 2 : configuration minimale ---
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

    // Récupérer les globaux. m_renderer reste null tant que fgOSInit() n'est
    // pas appelé (étape 3 de la feuille de route) : ce n'est pas un succès de
    // rendu, seulement un moteur instancié.
    m_globals = globals;
    if (m_globals) {
        m_subsystem_mgr = m_globals->get_subsystem_mgr();
        m_renderer = m_globals->get_renderer();
    }

    m_engineInitialized = true;
    LOGI("Moteur FlightGear initialise (sans renderer OSG: fgOSInit absent)");
    return true;
}

bool FlightGearAndroidRuntime::loadStartupConfig(const std::string& aircraft) {
    fgSetBool("/sim/rendering/initialized", false);
    fgSetInt("/sim/startup/xsize", 1280);
    fgSetInt("/sim/startup/ysize", 720);
    fgSetInt("/sim/startup/window-xsize", 1280);
    fgSetInt("/sim/startup/window-ysize", 720);

    fgSetString("/sim/flight-model", "jsb");
    fgSetString("/sim/aircraft", aircraft.c_str());

    fgSetBool("/sim/rendering/rembrandt", false);
    fgSetBool("/sim/rendering/shadows", false);
    fgSetBool("/sim/rendering/clouds", false);
    fgSetBool("/sim/traffic/manager/enabled", false);
    fgSetBool("/sim/startup/headless", false);

    return true;
}

bool FlightGearAndroidRuntime::setupOSGGraphicsContext() {
    // L'adaptateur GraphicsWindow/EGL Android n'existe pas encore (étape 2).
    // On refuse explicitement plutôt que de prétendre avoir un renderer.
    if (!m_eglManager || !m_renderer || !m_eglManager->hasSurface() ||
        !m_eglManager->hasContext()) {
        LOGE("OSG setup refused: FlightGear renderer or EGL surface/context is missing");
        return false;
    }

    LOGE("OSG Android GraphicsWindow/EGL adapter is not implemented yet");
    return false;
}

bool FlightGearAndroidRuntime::hasSurface() const {
    return m_eglManager && m_eglManager->hasSurface();
}

// ==================== PROPRIÉTÉS ====================

void FlightGearAndroidRuntime::setPropertyFloat(const char* path, double value) {
    if (!path || !m_engineInitialized.load()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setDoubleValue(value);
}

void FlightGearAndroidRuntime::setPropertyBool(const char* path, bool value) {
    if (!path || !m_engineInitialized.load()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setBoolValue(value);
}

void FlightGearAndroidRuntime::setPropertyInt(const char* path, int value) {
    if (!path || !m_engineInitialized.load()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setIntValue(value);
}

double FlightGearAndroidRuntime::getPropertyFloat(const char* path, double defaultValue) {
    if (!path || !m_engineInitialized.load()) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getDoubleValue() : defaultValue;
}

bool FlightGearAndroidRuntime::getPropertyBool(const char* path, bool defaultValue) {
    if (!path || !m_engineInitialized.load()) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getBoolValue() : defaultValue;
}

int FlightGearAndroidRuntime::getPropertyInt(const char* path, int defaultValue) {
    if (!path || !m_engineInitialized.load()) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getIntValue() : defaultValue;
}

// ==================== MODE PROTOTYPE ====================

void FlightGearAndroidRuntime::setPrototypeMode(PrototypeMode mode) {
    // Aucun appel GL/EGL ici : on ne fait que publier l'intention. Le thread
    // de rendu l'applique (création/destruction du renderer OSG incluse).
    const PrototypeMode previous = m_pendingPrototypeMode.exchange(mode);
    if (previous != mode) {
        LOGI("Mode prototype demande: %d -> %d", static_cast<int>(previous),
             static_cast<int>(mode));
    }
}

FlightGearAndroidRuntime::PrototypeMode FlightGearAndroidRuntime::getPrototypeMode() const {
    return m_activePrototypeMode.load();
}

void FlightGearAndroidRuntime::applyPendingPrototypeMode() {
    // Thread de rendu uniquement.
    const PrototypeMode desired = m_pendingPrototypeMode.load();
    const PrototypeMode active = m_activePrototypeMode.load();

    if (desired == active && (desired == PrototypeMode::NONE || m_prototypeRenderer)) {
        return;
    }

    // Détruire l'ancien renderer avec le contexte courant.
    if (m_prototypeRenderer) {
        if (m_eglManager && m_eglManager->hasSurface()) {
            m_eglManager->ensureCurrent();
        }
        m_prototypeRenderer.reset();
    }
    m_activePrototypeMode = PrototypeMode::NONE;

    if (desired == PrototypeMode::NONE) {
        LOGI("Mode prototype desactive");
        return;
    }

    if (!m_eglManager || !m_eglManager->hasSurface()) {
        // Sera appliqué à la création de surface.
        return;
    }

    if (!m_eglManager->ensureCurrent()) {
        LOGE("Mode prototype %d impossible: contexte EGL non courant",
             static_cast<int>(desired));
        return;
    }

    auto renderer = std::make_unique<PrototypeRenderer>();

    PrototypeRenderer::TestMode testMode = PrototypeRenderer::TestMode::NONE;
    switch (desired) {
        case PrototypeMode::TEST_A_COLOR:
            testMode = PrototypeRenderer::TestMode::TEST_A_COLOR;
            break;
        case PrototypeMode::TEST_B_OSG_TRIANGLE:
            testMode = PrototypeRenderer::TestMode::TEST_B_OSG_TRIANGLE;
            break;
        case PrototypeMode::TEST_C_OSG_CUBE:
            testMode = PrototypeRenderer::TestMode::TEST_C_OSG_CUBE;
            break;
        case PrototypeMode::NONE:
            break;
    }

    if (!renderer->init(testMode, m_eglManager.get())) {
        LOGE("Echec initialisation PrototypeRenderer mode %d",
             static_cast<int>(desired));
        // Revenir honnêtement à NONE plutôt que de laisser croire au succès.
        m_pendingPrototypeMode = PrototypeMode::NONE;
        return;
    }

    m_prototypeRenderer = std::move(renderer);
    m_activePrototypeMode = desired;
    LOGI("PrototypeRenderer actif en mode %d", static_cast<int>(desired));
}

// ==================== SURFACE (thread de rendu) ====================

bool FlightGearAndroidRuntime::createSurface(ANativeWindow* window) {
    if (!m_eglManager) {
        LOGE("EGLManager absent");
        return false;
    }

    if (!m_eglManager->createSurface(window)) {
        LOGE("Echec creation surface EGL");
        return false;
    }

    // Test A (ou B/C) peut être actif avant même l'init du moteur.
    applyPendingPrototypeMode();

    if (m_activePrototypeMode.load() == PrototypeMode::NONE) {
        if (m_engineInitialized.load()) {
            if (!setupOSGGraphicsContext()) {
                // La surface EGL est valide : ne pas la déclarer en échec.
                // Le rendu FlightGear, lui, reste indisponible (étape 2).
                LOGE("Surface EGL valide mais rendu FlightGear indisponible "
                     "(adaptateur OSG/Android absent)");
            }
        } else {
            LOGW("Surface EGL prete, moteur FlightGear non initialise");
        }
    }

    LOGI("Surface EGL creee avec succes (%dx%d)",
         m_eglManager->width(), m_eglManager->height());
    return true;
}

void FlightGearAndroidRuntime::resizeSurface(int width, int height) {
    if (!m_eglManager) return;

    if (!m_eglManager->resizeSurface(width, height)) {
        return;
    }

    if (m_prototypeRenderer) {
        if (m_eglManager->ensureCurrent()) {
            m_prototypeRenderer->resize(m_eglManager->width(),
                                        m_eglManager->height());
        }
        return;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_renderer && m_eglManager->ensureCurrent()) {
        m_renderer->resize(width, height);
    }
}

void FlightGearAndroidRuntime::destroySurface() {
    if (!m_eglManager) return;

    LOGI("Destruction surface EGL...");

    // Le renderer prototype doit être détruit avec le contexte encore courant.
    if (m_prototypeRenderer) {
        if (m_eglManager->hasSurface()) {
            m_eglManager->ensureCurrent();
        }
        m_prototypeRenderer.reset();
    }
    m_activePrototypeMode = PrototypeMode::NONE;

    m_eglManager->destroySurface();
    LOGI("Surface EGL detruite");
}

// ==================== BOUCLE ====================

bool FlightGearAndroidRuntime::runFrame() {
    // Thread de rendu uniquement.
    if (!m_eglManager || !m_eglManager->hasSurface()) {
        return true; // Attendre une surface valide
    }

    // Appliquer un éventuel changement de mode demandé par l'UI.
    applyPendingPrototypeMode();

    // --- MODE PROTOTYPE (indépendant de FlightGear) ---
    if (m_activePrototypeMode.load() != PrototypeMode::NONE) {
        if (!m_prototypeRenderer) {
            return true;
        }
        if (!m_eglManager->ensureCurrent()) {
            return true;
        }

        const auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - m_lastFrameTime).count();
        m_lastFrameTime = now;
        if (dt < 0.0 || dt > 0.25) dt = 0.0;
        if (!m_paused.load()) {
            m_prototypeTimeSec += dt;
        }

        m_prototypeRenderer->renderFrame(m_prototypeTimeSec);
        return true;
    }

    // --- MODE NORMAL ---
    if (!m_engineInitialized.load()) {
        // Rien à rendre, mais on garde la boucle vivante pour permettre
        // l'activation ultérieure d'un mode prototype depuis l'UI.
        return true;
    }

    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_globals || !m_renderer || !m_subsystem_mgr) {
        // Le moteur est instancié mais fgOSInit() n'a pas encore créé le
        // FGRenderer (étape 3). On garde la boucle et la surface vivantes :
        // l'utilisateur peut basculer sur le Test A depuis les réglages.
        static int warningCount = 0;
        if ((warningCount++ % 120) == 0) {
            LOGW("Mode normal sans FGRenderer (fgOSInit/WSI absent): aucune frame FlightGear");
        }
        return true;
    }

    osgViewer::ViewerBase* viewerBase = m_renderer->getViewerBase();
    if (viewerBase && !m_viewerRealized) {
        viewerBase->setReleaseContextAtEndOfFrameHint(false);
        if (!viewerBase->isRealized()) {
            m_eglManager->ensureCurrent();
            viewerBase->realize();
            LOGI("OSG Viewer realized");
        }
        m_viewerRealized = true;
    }

    const auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - m_lastFrameTime).count();
    m_lastFrameTime = now;
    if (m_paused.load()) {
        dt = 0.0;
    } else if (dt > 0.1) {
        dt = 0.016;
    }

    m_globals->inc_sim_time_sec(dt);

    m_eglManager->ensureCurrent();

    fgIdleHandler idleFunc = m_renderer->getEventHandler()->getIdleHandler();
    if (idleFunc) {
        (*idleFunc)();
    }

    m_subsystem_mgr->update(dt);

    m_renderer->update();

    if (viewerBase) {
        viewerBase->frame(m_globals->get_sim_time_sec());
    }

    m_eglManager->swapBuffers();
    return true;
}

// ==================== ARRÊT ====================

void FlightGearAndroidRuntime::shutdown() {
    // Thread de rendu : on détruit d'abord la surface (et le renderer
    // prototype), puis on ferme le moteur.
    destroySurface();

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_globals) {
            fgExit(0);
        }
        m_globals = nullptr;
        m_subsystem_mgr = nullptr;
        m_renderer = nullptr;
        m_viewerRealized = false;
    }

    m_engineInitialized = false;
    LOGI("Moteur FlightGear arrete");
}

} // namespace flightgear_android
