#include "prototype_renderer.h"
#include "egl_manager.h"

#include <android/log.h>

#define LOG_TAG "PrototypeRenderer"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

PrototypeRenderer::PrototypeRenderer() = default;

PrototypeRenderer::~PrototypeRenderer() = default;

bool PrototypeRenderer::init(TestMode mode, EGLManager* eglManager) {
    m_mode = mode;
    m_eglManager = eglManager;

    if (m_eglManager) {
        m_width = m_eglManager->width();
        m_height = m_eglManager->height();
    }

    LOGI("PrototypeRenderer init: mode=%d (%dx%d)", static_cast<int>(mode),
         m_width, m_height);

    switch (mode) {
        case TestMode::TEST_A_COLOR:
            LOGI("Test A: ecran couleur unie (GLES3 direct)");
            // Le viewport doit etre pose des l'init : renderTestA() ne fait que
            // clear, et resize() n'est pas garanti avant la premiere frame.
            if (m_width > 0 && m_height > 0) {
                glViewport(0, 0, m_width, m_height);
            }
            return true;

        case TestMode::TEST_B_OSG_TRIANGLE:
        case TestMode::TEST_C_OSG_CUBE:
            // Un GraphicsContext OSG ne peut pas etre cree sur Android tant que
            // l'adaptateur de fenetre (WSI) n'existe pas : c'est l'etape 2.
            // On refuse explicitement au lieu de pretendre avoir rendu une scene.
            LOGE("Test B/C indisponible: adaptateur fenetre OSG/Android absent (etape 2)");
            return false;

        case TestMode::NONE:
        default:
            LOGE("Mode de test inconnu");
            return false;
    }
}

void PrototypeRenderer::renderFrame(double simTimeSec) {
    (void)simTimeSec;
    if (!m_eglManager || !m_eglManager->hasSurface()) {
        return;
    }

    // Le contexte est deja courant (thread de rendu), mais on le garantit.
    if (!m_eglManager->ensureCurrent()) {
        return;
    }

    if (m_mode == TestMode::TEST_A_COLOR) {
        renderTestA();
    }

    m_eglManager->swapBuffers();
}

void PrototypeRenderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    m_width = width;
    m_height = height;
    glViewport(0, 0, width, height);
}

void PrototypeRenderer::setTestMode(TestMode mode) {
    if (mode == m_mode) return;

    LOGI("Changement mode test: %d -> %d", static_cast<int>(m_mode),
         static_cast<int>(mode));
    m_mode = mode;

    switch (mode) {
        case TestMode::TEST_A_COLOR:
            if (m_width > 0 && m_height > 0) {
                glViewport(0, 0, m_width, m_height);
            }
            break;
        case TestMode::TEST_B_OSG_TRIANGLE:
        case TestMode::TEST_C_OSG_CUBE:
            LOGE("Test B/C indisponible: adaptateur fenetre OSG/Android absent (etape 2)");
            m_mode = TestMode::NONE;
            break;
        default:
            break;
    }
}

// ==================== TEST A : Couleur unie (GLES3 direct) ====================

void PrototypeRenderer::renderTestA() {
    // Alternance de couleur toutes les 60 frames (~1 sec a 60 FPS)
    m_colorFrame++;
    int colorPhase = (m_colorFrame / 60) % 3;

    GLfloat r = 0.0f, g = 0.0f, b = 0.0f;
    switch (colorPhase) {
        case 0: r = 0.2f; g = 0.4f; b = 0.8f; break; // Bleu
        case 1: r = 0.2f; g = 0.8f; b = 0.2f; break; // Vert
        case 2: r = 0.8f; g = 0.2f; b = 0.2f; break; // Rouge
    }

    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

// Tests B/C : aucune implementation tant que la WSI Android n'existe pas.

} // namespace flightgear_android
