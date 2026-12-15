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

    // Récupérer les globaux
    m_globals = globals;
    if (m_globals) {
        m_subsystem_mgr = m_globals->get_subsystem_mgr();
        m_renderer = m_globals->get_renderer();
    }

    // Créer le manager EGL (mais pas encore le thread - attend createSurface)
    m_eglManager = std::make_unique<EGLManager>();

    m_initialized = true;
    m_running = true;

    LOGI("Moteur FlightGear initialise avec succes (attente surface EGL)");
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

bool FlightGearAndroidRuntime::setupOSGGraphicsContext() {
    // The pinned OSG fork has no Android GraphicsWindow adapter in this target yet.
    // Do not create a detached GraphicsContext and report it as a working renderer.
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

void FlightGearAndroidRuntime::setPropertyFloat(const char* path, double value) {
    if (!path || !m_globals) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setDoubleValue(value);
}

void FlightGearAndroidRuntime::setPropertyBool(const char* path, bool value) {
    if (!path || !m_globals) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setBoolValue(value);
}

void FlightGearAndroidRuntime::setPropertyInt(const char* path, int value) {
    if (!path || !m_globals) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, true);
    if (node) node->setIntValue(value);
}

double FlightGearAndroidRuntime::getPropertyFloat(const char* path, double defaultValue) {
    if (!path || !m_globals) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getDoubleValue() : defaultValue;
}

bool FlightGearAndroidRuntime::getPropertyBool(const char* path, bool defaultValue) {
    if (!path || !m_globals) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getBoolValue() : defaultValue;
}

int FlightGearAndroidRuntime::getPropertyInt(const char* path, int defaultValue) {
    if (!path || !m_globals) return defaultValue;
    std::lock_guard<std::mutex> lock(m_mutex);
    SGPropertyNode* node = fgGetNode(path, false);
    return node ? node->getIntValue() : defaultValue;
}

// ==================== MODE PROTOTYPE ====================

void FlightGearAndroidRuntime::setPrototypeMode(PrototypeMode mode) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_prototypeMode == mode) {
        return;
    }

    LOGI("Changement mode prototype: %d -> %d", 
         static_cast<int>(m_prototypeMode), static_cast<int>(mode));

    // Si on quitte un mode prototype, nettoyer
    if (m_prototypeMode != PrototypeMode::NONE && m_prototypeRenderer) {
        m_prototypeRenderer.reset();
    }

    m_prototypeMode = mode;

    // Si on entre dans un mode prototype, initialiser le renderer
    if (mode != PrototypeMode::NONE) {
        if (!m_eglManager || !m_eglManager->hasSurface()) {
            LOGW("Mode prototype demande mais pas de surface EGL - sera initialise a la creation surface");
            return;
        }

        // Le contexte EGL doit être courant pour l'init OSG
        if (m_eglManager) {
            m_eglManager->makeCurrent();
        }

        m_prototypeRenderer = std::make_unique<PrototypeRenderer>();

        PrototypeRenderer::TestMode testMode;
        switch (mode) {
            case PrototypeMode::TEST_A_COLOR:
                testMode = PrototypeRenderer::TestMode::TEST_A_COLOR;
                break;
            case PrototypeMode::TEST_B_OSG_TRIANGLE:
                testMode = PrototypeRenderer::TestMode::TEST_B_OSG_TRIANGLE;
                break;
            case PrototypeMode::TEST_C_OSG_CUBE:
                testMode = PrototypeRenderer::TestMode::TEST_C_OSG_CUBE;
                break;
            default:
                testMode = PrototypeRenderer::TestMode::NONE;
                break;
        }

        if (!m_prototypeRenderer->init(testMode, m_eglManager.get())) {
            LOGE("Echec initialisation PrototypeRenderer mode %d", static_cast<int>(mode));
            m_prototypeRenderer.reset();
            m_prototypeMode = PrototypeMode::NONE;
        } else {
            LOGI("PrototypeRenderer initialise en mode %d", static_cast<int>(mode));
        }
    }
}

FlightGearAndroidRuntime::PrototypeMode FlightGearAndroidRuntime::getPrototypeMode() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_prototypeMode;
}

// Modifier createSurface pour initialiser le prototype si mode actif
bool FlightGearAndroidRuntime::createSurface(ANativeWindow* window) {
    if (!m_initialized) {
        LOGE("createSurface appele avant init()");
        return false;
    }

    if (!m_eglManager) {
        LOGE("EGLManager non initialise");
        return false;
    }

    LOGI("Creation surface EGL sur thread de rendu...");

    m_eglManager->start();

    EGLManager::Command cmd;
    cmd.type = EGLManager::CommandType::CREATE_SURFACE;
    cmd.window = window;

    bool result = m_eglManager->executeCommand(std::move(cmd));

    if (result) {
        // Si mode prototype actif, initialiser le prototype renderer
        if (m_prototypeMode != PrototypeMode::NONE) {
            if (m_eglManager) {
                m_eglManager->makeCurrent();
            }
            m_prototypeRenderer = std::make_unique<PrototypeRenderer>();

            PrototypeRenderer::TestMode testMode;
            switch (m_prototypeMode) {
                case PrototypeMode::TEST_A_COLOR:
                    testMode = PrototypeRenderer::TestMode::TEST_A_COLOR;
                    break;
                case PrototypeMode::TEST_B_OSG_TRIANGLE:
                    testMode = PrototypeRenderer::TestMode::TEST_B_OSG_TRIANGLE;
                    break;
                case PrototypeMode::TEST_C_OSG_CUBE:
                    testMode = PrototypeRenderer::TestMode::TEST_C_OSG_CUBE;
                    break;
                default:
                    testMode = PrototypeRenderer::TestMode::NONE;
            }

            if (!m_prototypeRenderer->init(testMode, m_eglManager.get())) {
                LOGE("Echec initialisation PrototypeRenderer apres creation surface");
                m_prototypeRenderer.reset();
            } else {
                LOGI("PrototypeRenderer initialise apres creation surface");
            }
        } else {
            // Mode normal : setup OSG pour FlightGear
            if (!setupOSGGraphicsContext()) {
                LOGE("Echec configuration OSG GraphicsContext");
                return false;
            }
        }

        LOGI("Surface EGL creee avec succes");
    } else {
        LOGE("Echec creation surface EGL");
    }

    return result;
}

// Modifier runFrame pour supporter le mode prototype
bool FlightGearAndroidRuntime::runFrame() {
    if (!m_initialized || !m_running) {
        return m_initialized;
    }

    // Vérifier qu'on a une surface valide
    if (!m_eglManager || !m_eglManager->hasSurface()) {
        return true; // Attendre surface
    }

    // --- MODE PROTOTYPE ---
    if (m_prototypeMode != PrototypeMode::NONE && m_prototypeRenderer) {
        // S'assurer que le contexte est courant
        if (m_eglManager) {
            m_eglManager->makeCurrent();
        }

        // Calculer simTimeSec pour animation
        static auto lastFrameTime = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - lastFrameTime).count();
        lastFrameTime = now;

        static double simTimeSec = 0.0;
        if (!m_paused) {
            simTimeSec += dt;
        }

        // Rendre la frame prototype
        m_prototypeRenderer->renderFrame(simTimeSec);

        return true;
    }

    // --- MODE NORMAL FLIGHTGEAR ---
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
            if (m_eglManager) {
                m_eglManager->makeCurrent();
            }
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

    if (m_paused) {
        dt = 0.0;
    } else {
        if (dt > 0.1) dt = 0.016;
    }

    m_globals->inc_sim_time_sec(dt);

    // --- 3. S'assurer que le contexte EGL est courant ---
    if (m_eglManager) {
        m_eglManager->makeCurrent();
    }

    // --- 4. Idle handler ---
    fgIdleHandler idleFunc = m_renderer->getEventHandler()->getIdleHandler();
    if (idleFunc) {
        (*idleFunc)();
    }

    // --- 5. Mise à jour des subsystems ---
    m_subsystem_mgr->update(dt);

    // --- 6. Mise à jour du renderer ---
    if (m_renderer) {
        m_renderer->update();
    }

    // --- 7. Frame OSG complet ---
    if (viewerBase) {
        viewerBase->frame(m_globals->get_sim_time_sec());
    }

    // --- 8. Swap buffers ---
    if (m_eglManager) {
        m_eglManager->swapBuffers();
    }

    return true;
}

// Modifier resizeSurface pour notifier le prototype renderer
void FlightGearAndroidRuntime::resizeSurface(int width, int height) {
    if (!m_eglManager) return;

    EGLManager::Command cmd;
    cmd.type = EGLManager::CommandType::RESIZE_SURFACE;
    cmd.width = width;
    cmd.height = height;
    m_eglManager->postCommand(std::move(cmd));

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_renderer) {
        m_renderer->resize(width, height);
    }
    if (m_prototypeRenderer) {
        m_prototypeRenderer->resize(width, height);
    }
}

// Modifier destroySurface pour nettoyer le prototype renderer
void FlightGearAndroidRuntime::destroySurface() {
    if (!m_eglManager) return;

    LOGI("Destruction surface EGL...");

    // Nettoyer le prototype renderer AVANT de détruire la surface
    if (m_prototypeRenderer) {
        m_prototypeRenderer.reset();
    }

    EGLManager::Command cmd;
    cmd.type = EGLManager::CommandType::DESTROY_SURFACE;
    m_eglManager->executeCommand(std::move(cmd));

    LOGI("Surface EGL detruite");
}

// Modifier shutdown pour nettoyer le prototype renderer
void FlightGearAndroidRuntime::shutdown() {
    if (!m_initialized) {
        return;
    }

    m_running = false;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_globals) {
            fgExit(0);
        }
        m_globals = nullptr;
        m_subsystem_mgr = nullptr;
        m_renderer = nullptr;
        m_prototypeRenderer.reset();
        m_prototypeMode = PrototypeMode::NONE;
    }

    if (m_eglManager) {
        m_eglManager->stop();
        m_eglManager.reset();
    }

    m_initialized = false;
    LOGI("Moteur FlightGear arrete");
}

} // namespace flightgear_android
