#ifndef PROTOTYPE_RENDERER_H
#define PROTOTYPE_RENDERER_H

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <memory>

namespace flightgear_android {

class EGLManager;

/**
 * PrototypeRenderer — Rendu de test minimal pour valider la chaîne graphique.
 *
 * Tests supportés :
 * - TEST_A_COLOR : Écran couleur unie (valide EGL + GLES3)
 * - TEST_B_OSG_TRIANGLE : Triangle 3D via OSG (valide OSG integration)
 * - TEST_C_OSG_CUBE : Cube 3D animé via OSG (valide rendu continu)
 */
class PrototypeRenderer {
public:
    enum class TestMode {
        NONE,
        TEST_A_COLOR,       // Écran bleu/vert/rouge alterné
        TEST_B_OSG_TRIANGLE, // Triangle statique OSG
        TEST_C_OSG_CUBE     // Cube tournant OSG
    };

    PrototypeRenderer();
    ~PrototypeRenderer();

    // Non-copyable
    PrototypeRenderer(const PrototypeRenderer&) = delete;
    PrototypeRenderer& operator=(const PrototypeRenderer&) = delete;

    /**
     * Initialise le renderer de test.
     * Doit être appelé APRÈS que le contexte EGL soit créé et courant.
     */
    bool init(TestMode mode, EGLManager* eglManager);

    /**
     * Une frame de rendu.
     * Appelé depuis le thread de rendu (contexte EGL déjà courant).
     */
    void renderFrame(double simTimeSec);

    /**
     * Redimensionnement viewport.
     */
    void resize(int width, int height);

    /**
     * Change le mode de test à chaud.
     */
    void setTestMode(TestMode mode);

    TestMode getTestMode() const { return m_mode; }

private:
    // Test A : couleur unie
    void renderTestA();

    // Test B : triangle OSG
    bool initTestB();
    void renderTestB(double simTimeSec);

    // Test C : cube OSG
    bool initTestC();
    void renderTestC(double simTimeSec);

    void cleanupOSG();

    TestMode m_mode = TestMode::NONE;
    EGLManager* m_eglManager = nullptr;

    // État OSG pour tests B/C
    class OSGTestState;
    std::unique_ptr<OSGTestState> m_osgState;

    // Pour alternance couleur Test A
    int m_colorFrame = 0;
};

} // namespace flightgear_android

#endif // PROTOTYPE_RENDERER_H
