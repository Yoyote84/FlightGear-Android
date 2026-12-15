# Contrat de propriété EGL / GL / OSG

Ce document est normatif. Toute évolution du rendu natif doit le respecter, et
`scripts/test-egl-ownership.sh` vérifie la partie mécanisable en CI.

## 1. Le principe : un seul propriétaire

Un contexte EGL ne peut être courant que sur **un seul thread à la fois**. Le
projet applique la règle plus stricte : **un seul thread touche EGL, GL et OSG**,
du début à la fin de la vie de la surface.

Ce thread est le `HandlerThread` Java `FlightGearRender` (voir
`MainActivity.renderThread`). Il exécute, dans l'ordre de sa file :

1. `nativeCreateSurface(surface)`
2. `nativeResizeSurface(width, height)`
3. `nativeRunFrame()` — boucle à ~60 Hz
4. `nativeDestroySurface()`
5. `nativeShutdown()`

Aucune autre fonction ne doit appeler `eglMakeCurrent`, `eglCreateContext`,
`eglCreateWindowSurface`, `eglSwapBuffers`, `eglDestroySurface` ou
`eglDestroyContext`. Ces appels sont concentrés dans
`app/src/main/cpp/egl_manager.cpp`.

### Historique

La version précédente possédait un `EGLManager` avec son propre `std::thread` et
une file de commandes : le contexte était **créé** sur ce thread interne mais
**utilisé** (`makeCurrent`, `swapBuffers`) sur le thread Java, et
`setPrototypeMode()` faisait un `makeCurrent()` depuis le thread UI. Trois
threads pouvaient donc toucher le même contexte. Voir les défauts D6 à D11 du
rapport `docs/REA_FLIGHTGEAR_ANDROID_PROJECTION.md`.

## 2. Responsabilités par thread

| Thread | Responsabilités | Interdits |
|---|---|---|
| UI (main) | `SurfaceView`, `FlightControlsView`, dialogues, cycle de vie Android | tout appel GL/EGL/OSG, `nativeInit` |
| `FlightGearRender` | EGL, GL, OSG, `nativeRunFrame`, création/redimensionnement/destruction de surface, `nativeShutdown` | toucher aux Views Android |
| `FlightGearInit` | `nativeInit` (chargement FG_ROOT, avion, sous-systèmes) | EGL, GL, OSG, UI |

Les commandes de l'UI vers le natif sont **asynchrones** (état atomique) ou
**postées avec barrière** sur le thread de rendu. Il n'existe plus de
`executeCommand`/`postCommand` dans `EGLManager`.

## 3. Barrière de destruction de surface

`surfaceDestroyed()` s'exécute sur le thread UI. Il doit :

1. `stopRenderLoop()` — annule les `postDelayed` et interdit toute nouvelle frame ;
2. attendre la frame éventuellement en cours ;
3. exécuter `nativeDestroySurface()` **sur le thread de rendu** ;
4. seulement ensuite considérer la surface comme invalide.

L'implémentation utilise `postBlocking()` (`CountDownLatch`, timeout 5 s) :
la commande est postée sur la file du thread de rendu, donc elle s'exécute
**après** la frame en cours. C'est la barrière qui manquait dans la version
précédente (D11).

`shutdown()` suit le même principe : `nativeShutdown()` est posté avec barrière,
puis le `HandlerThread` est arrêté.

## 4. Règles pour `EGLManager`

- `createSurface`, `destroySurface`, `resizeSurface`, `ensureCurrent`,
  `releaseCurrent`, `swapBuffers` : **thread de rendu uniquement**. Chacune
  vérifie le thread appelant (`checkOwner`) et refuse l'opération sinon.
- `hasSurface`, `hasContext`, `width`, `height` : atomiques, lisibles partout.
- `EGLManager` ne possède **aucun thread** et **aucune file de commandes**.
- Un échec de swap après destruction de surface est attendu et journalisé sans
  spam ; il ne doit jamais faire planter l'application.

## 5. Règles pour le mode prototype

- `setPrototypeMode()` est appelable depuis n'importe quel thread : il ne fait
  que publier une intention atomique (`m_pendingPrototypeMode`).
- Le renderer prototype est créé, utilisé et détruit **exclusivement** par le
  thread de rendu (`applyPendingPrototypeMode()` appelé au début de chaque
  frame et après `createSurface`).
- Le Test A ne dépend ni de `nativeInit()`, ni de FG_ROOT, ni de l'avion. C'est
  le test de référence de l'étape 1.
- Les Tests B/C restent indisponibles tant que l'adaptateur
  `GraphicsWindow`/`GraphicsContext` Android n'existe pas (étape 2). En cas
  d'échec, le mode revient honnêtement à `NONE` et le log l'indique.

## 6. Vérification sur appareil (étape 1)

```bash
adb logcat -s EGLManager FlightGearAndroidRuntime PrototypeRenderer MainActivity
```

Attendu au lancement sans `assets/flightgear-data/` :

```
EGLManager : EGL initialise: 1.4
EGLManager : Surface EGL creee: 1080x2160 | GL_VERSION=OpenGL ES 3.x ...
FlightGearAndroidRuntime : Surface EGL prete, moteur FlightGear non initialise
FlightGearAndroidRuntime : PrototypeRenderer actif en mode 1
```

Critères :

- la couleur alterne bleu → vert → rouge (~1 s par phase) ;
- aucune erreur `EGL_BAD_*` répétée ;
- 20 pliages/dépliages sans crash (barrière de destruction) ;
- rotation / redimensionnement sans artefact.

## 7. Vérification automatique

```bash
scripts/test-egl-ownership.sh
```

Le script échoue si un fichier autre que `egl_manager.cpp` appelle une fonction
EGL de cycle de vie, ou si `EGLManager` réintroduit un thread / une file de
commandes.

## 8. Hors périmètre de l'étape 1

- Adaptateur `GraphicsWindow`/`GraphicsContext` Android (étape 2).
- Séquence `fgOSInit`/`fgOSOpenWindow` et rendu FlightGear (étapes 3-4).
- File de commandes Property Tree (étape 5) : le mutex actuel reste en place.
