#include "prototype_renderer.h"
#include "egl_manager.h"

#include <android/log.h>
#include <GLES3/gl3.h>

#include <osg/Geode>
#include <osg/Geometry>
#include <osg/Vec3Array>
#include <osg/Vec4Array>
#include <osg/DrawArrays>
#include <osg/MatrixTransform>
#include <osg/PositionAttitudeTransform>
#include <osgViewer/Viewer>
#include <osgViewer/ViewerBase>
#include <osg/GraphicsContext>
#include <osg/DisplaySettings>
#include <osg/Camera>
#include <osg/RenderInfo>
#include <osg/StateSet>
#include <osg/Program>
#include <osg/Shader>

#include <chrono>

#define LOG_TAG "PrototypeRenderer"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace flightgear_android {

// État OSG pour les tests B et C
class PrototypeRenderer::OSGTestState {
public:
    osg::ref_ptr<osgViewer::Viewer> viewer;
    osg::ref_ptr<osg::Camera> camera;
    osg::ref_ptr<osg::GraphicsContext> graphicsContext;
    osg::ref_ptr<osg::MatrixTransform> transform; // Pour animation cube
    bool initialized = false;
};

PrototypeRenderer::PrototypeRenderer() = default;

PrototypeRenderer::~PrototypeRenderer() {
    cleanupOSG();
}

bool PrototypeRenderer::init(TestMode mode, EGLManager* eglManager) {
    m_mode = mode;
    m_eglManager = eglManager;
    m_osgState = std::make_unique<OSGTestState>();

    LOGI("PrototypeRenderer init: mode=%d", static_cast<int>(mode));

    switch (mode) {
        case TestMode::TEST_A_COLOR:
            LOGI("Test A: Ecran couleur unie (GLES3 direct)");
            return true;

        case TestMode::TEST_B_OSG_TRIANGLE:
            return initTestB();

        case TestMode::TEST_C_OSG_CUBE:
            return initTestC();

        default:
            LOGE("Mode de test inconnu");
            return false;
    }
}

void PrototypeRenderer::renderFrame(double simTimeSec) {
    if (!m_eglManager || !m_eglManager->hasSurface()) {
        return;
    }

    // S'assurer que le contexte est courant
    m_eglManager->makeCurrent();

    switch (m_mode) {
        case TestMode::TEST_A_COLOR:
            renderTestA();
            break;
        case TestMode::TEST_B_OSG_TRIANGLE:
            renderTestB(simTimeSec);
            break;
        case TestMode::TEST_C_OSG_CUBE:
            renderTestC(simTimeSec);
            break;
        default:
            break;
    }

    // Swap buffers
    m_eglManager->swapBuffers();
}

void PrototypeRenderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;

    // Viewport GLES direct
    glViewport(0, 0, width, height);

    // OSG camera
    if (m_osgState && m_osgState->camera) {
        m_osgState->camera->setViewport(0, 0, width, height);
        m_osgState->camera->setProjectionMatrixAsPerspective(
            45.0, static_cast<double>(width) / height, 0.1, 1000.0);
    }

    if (m_osgState && m_osgState->viewer) {
        m_osgState->viewer->getEventQueue()->windowResize(0, 0, width, height);
    }
}

void PrototypeRenderer::setTestMode(TestMode mode) {
    if (mode == m_mode) return;

    LOGI("Changement mode test: %d -> %d", static_cast<int>(m_mode), static_cast<int>(mode));
    cleanupOSG();
    m_mode = mode;
    m_osgState = std::make_unique<OSGTestState>();

    // Le contexte EGL est déjà courant (appelé depuis runFrame)
    switch (mode) {
        case TestMode::TEST_B_OSG_TRIANGLE:
            initTestB();
            break;
        case TestMode::TEST_C_OSG_CUBE:
            initTestC();
            break;
        default:
            break;
    }
}

// ==================== TEST A : Couleur unie (GLES3 direct) ====================

void PrototypeRenderer::renderTestA() {
    // Alternance de couleur toutes les 60 frames (~1 sec à 60 FPS)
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

// ==================== TEST B : Triangle OSG statique ====================

bool PrototypeRenderer::initTestB() {
    LOGI("Initialisation Test B: Triangle OSG");

    if (!m_eglManager || !m_eglManager->hasSurface()) {
        LOGE("Pas de surface EGL pour Test B");
        return false;
    }

    // S'assurer que le contexte est courant
    if (!m_eglManager->makeCurrent()) {
        LOGE("Failed to make EGL current for Test B init");
        return false;
    }

    // Créer un viewer OSG minimal
    m_osgState->viewer = new osgViewer::Viewer();
    m_osgState->viewer->setThreadingModel(osgViewer::Viewer::SingleThreaded);
    m_osgState->viewer->setReleaseContextAtEndOfFrameHint(false);

    // Créer GraphicsContext qui utilise notre EGL existant
    osg::GraphicsContext::Traits* traits = new osg::GraphicsContext::Traits();
    traits->x = 0;
    traits->y = 0;
    traits->width = m_eglManager->getSurfaceWidth();
    traits->height = m_eglManager->getSurfaceHeight();
    traits->doubleBuffer = true;
    traits->sharedContext = 0;

    // IMPORTANT: Utiliser le contexte EGL externe
    // OSG permet de créer un GraphicsContext "externe" via setExternalContext
    m_osgState->graphicsContext = osg::GraphicsContext::createGraphicsContext(traits);
    if (!m_osgState->graphicsContext) {
        LOGE("Failed to create OSG GraphicsContext");
        return false;
    }

    // Configurer le contexte externe avec nos handles EGL
    // Note: L'API exacte dépend de la version OSG
    // Pour OSG 3.6+, on peut utiliser setExternalContext
    #ifdef OSG_HAS_SET_EXTERNAL_CONTEXT
    m_osgState->graphicsContext->setExternalContext(
        m_eglManager->getDisplay(),
        m_eglManager->getContext(),
        m_eglManager->getSurface()
    );
    #endif

    // Créer la caméra
    m_osgState->camera = new osg::Camera();
    m_osgState->camera->setGraphicsContext(m_osgState->graphicsContext);
    m_osgState->camera->setViewport(0, 0, traits->width, traits->height);
    m_osgState->camera->setClearColor(osg::Vec4(0.2f, 0.4f, 0.8f, 1.0f));
    m_osgState->camera->setClearMask(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    m_osgState->camera->setProjectionMatrixAsPerspective(45.0, 
        static_cast<double>(traits->width) / traits->height, 0.1, 1000.0);
    m_osgState->camera->setReferenceFrame(osg::Transform::ABSOLUTE_RF);
    m_osgState->camera->setRenderOrder(osg::Camera::PRE_RENDER);

    // Scène simple : triangle coloré
    osg::ref_ptr<osg::Geode> geode = new osg::Geode();
    osg::ref_ptr<osg::Geometry> geom = new osg::Geometry();

    // Sommets du triangle
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    vertices->push_back(osg::Vec3(-0.5f, -0.5f, 0.0f));
    vertices->push_back(osg::Vec3(0.5f, -0.5f, 0.0f));
    vertices->push_back(osg::Vec3(0.0f, 0.5f, 0.0f));
    geom->setVertexArray(vertices.get());

    // Couleurs par sommet
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    colors->push_back(osg::Vec4(1.0f, 0.0f, 0.0f, 1.0f)); // Rouge
    colors->push_back(osg::Vec4(0.0f, 1.0f, 0.0f, 1.0f)); // Vert
    colors->push_back(osg::Vec4(0.0f, 0.0f, 1.0f, 1.0f)); // Bleu
    geom->setColorArray(colors.get());
    geom->setColorBinding(osg::Geometry::BIND_PER_VERTEX);

    // Primitive
    geom->addPrimitiveSet(new osg::DrawArrays(GL_TRIANGLES, 0, 3));

    geode->addDrawable(geom.get());

    // Positionner la caméra pour voir le triangle
    m_osgState->camera->setViewMatrixAsLookAt(
        osg::Vec3(0.0f, 0.0f, 2.0f),  // eye
        osg::Vec3(0.0f, 0.0f, 0.0f),  // center
        osg::Vec3(0.0f, 1.0f, 0.0f)   // up
    );

    m_osgState->camera->addChild(geode.get());

    // Configurer le viewer
    m_osgState->viewer->setCamera(m_osgState->camera.get());
    m_osgState->viewer->setSceneData(m_osgState->camera.get());

    // Realize
    m_osgState->viewer->realize();

    m_osgState->initialized = true;
    LOGI("Test B initialisé avec succès");
    return true;
}

void PrototypeRenderer::renderTestB(double simTimeSec) {
    if (!m_osgState || !m_osgState->initialized) {
        // Fallback: couleur unie
        renderTestA();
        return;
    }

    // Frame OSG
    m_osgState->viewer->frame(simTimeSec);
}

// ==================== TEST C : Cube OSG animé ====================

bool PrototypeRenderer::initTestC() {
    LOGI("Initialisation Test C: Cube OSG animé");

    if (!initTestB()) {
        return false; // Test B initialise le viewer/camera
    }

    // Remplacer la géométrie par un cube
    m_osgState->camera->removeChildren(0, m_osgState->camera->getNumChildren());

    // Créer un cube
    osg::ref_ptr<osg::Geode> geode = new osg::Geode();
    osg::ref_ptr<osg::Geometry> geom = new osg::Geometry();

    // 8 sommets du cube
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    float s = 0.5f;
    vertices->push_back(osg::Vec3(-s, -s, -s)); // 0
    vertices->push_back(osg::Vec3( s, -s, -s)); // 1
    vertices->push_back(osg::Vec3( s,  s, -s)); // 2
    vertices->push_back(osg::Vec3(-s,  s, -s)); // 3
    vertices->push_back(osg::Vec3(-s, -s,  s)); // 4
    vertices->push_back(osg::Vec3( s, -s,  s)); // 5
    vertices->push_back(osg::Vec3( s,  s,  s)); // 6
    vertices->push_back(osg::Vec3(-s,  s,  s)); // 7
    geom->setVertexArray(vertices.get());

    // Couleurs par face (6 faces x 4 sommets = 24 couleurs)
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    // Face avant (z = -s) - Rouge
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(1, 0, 0, 1));
    // Face arrière (z = s) - Vert
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(0, 1, 0, 1));
    // Face droite (x = s) - Bleu
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(0, 0, 1, 1));
    // Face gauche (x = -s) - Jaune
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(1, 1, 0, 1));
    // Face haut (y = s) - Cyan
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(0, 1, 1, 1));
    // Face bas (y = -s) - Magenta
    for (int i = 0; i < 4; i++) colors->push_back(osg::Vec4(1, 0, 1, 1));
    geom->setColorArray(colors.get());
    geom->setColorBinding(osg::Geometry::BIND_PER_VERTEX);

    // Indices pour 12 triangles (2 par face x 6 faces)
    osg::ref_ptr<osg::DrawElementsUInt> indices = new osg::DrawElementsUInt(GL_TRIANGLES);
    // Face avant (0,1,2,3)
    indices->push_back(0); indices->push_back(1); indices->push_back(2);
    indices->push_back(2); indices->push_back(3); indices->push_back(0);
    // Face arrière (4,5,6,7) - attention ordre pour normal vers l'extérieur
    indices->push_back(4); indices->push_back(6); indices->push_back(5);
    indices->push_back(6); indices->push_back(4); indices->push_back(7);
    // Face droite (1,5,6,2)
    indices->push_back(1); indices->push_back(5); indices->push_back(6);
    indices->push_back(6); indices->push_back(2); indices->push_back(1);
    // Face gauche (0,3,7,4)
    indices->push_back(0); indices->push_back(3); indices->push_back(7);
    indices->push_back(7); indices->push_back(4); indices->push_back(0);
    // Face haut (3,2,6,7)
    indices->push_back(3); indices->push_back(2); indices->push_back(6);
    indices->push_back(6); indices->push_back(7); indices->push_back(3);
    // Face bas (0,4,5,1)
    indices->push_back(0); indices->push_back(4); indices->push_back(5);
    indices->push_back(5); indices->push_back(1); indices->push_back(0);

    geom->addPrimitiveSet(indices.get());

    geode->addDrawable(geom.get());

    // Transform pour animation
    m_osgState->transform = new osg::MatrixTransform();
    m_osgState->transform->addChild(geode.get());

    m_osgState->camera->addChild(m_osgState->transform.get());

    // Re-realize si nécessaire
    if (m_osgState->viewer) {
        m_osgState->viewer->setSceneData(m_osgState->camera.get());
    }

    LOGI("Test C initialisé avec succès");
    return true;
}

void PrototypeRenderer::renderTestC(double simTimeSec) {
    if (!m_osgState || !m_osgState->initialized || !m_osgState->transform) {
        renderTestA();
        return;
    }

    // Animer le cube
    float angle = static_cast<float>(simTimeSec * 45.0); // 45 deg/sec
    osg::Matrixf rotX = osg::Matrixf::rotate(angle * osg::PI / 180.0f, 1.0f, 0.0f, 0.0f);
    osg::Matrixf rotY = osg::Matrixf::rotate(angle * 0.7f * osg::PI / 180.0f, 0.0f, 1.0f, 0.0f);
    m_osgState->transform->setMatrix(rotX * rotY);

    // Frame OSG
    m_osgState->viewer->frame(simTimeSec);
}

void PrototypeRenderer::cleanupOSG() {
    if (m_osgState) {
        if (m_osgState->viewer) {
            m_osgState->viewer->setSceneData(nullptr);
        }
        m_osgState->camera = nullptr;
        m_osgState->transform = nullptr;
        m_osgState->graphicsContext = nullptr;
        m_osgState->viewer = nullptr;
        m_osgState->initialized = false;
    }
}

} // namespace flightgear_android
