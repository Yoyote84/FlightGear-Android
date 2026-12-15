# REA — Rétro-ingénierie et projection de FlightGear-Android

**Dépôt** : `Yoyote84/FlightGear-Android` (public)
**Branche analysée** : `native-android-runtime`
**Commit analysé** : `3a010a0` — *fix(osg): include array typedefs from osg/Array*
**Date d'analyse** : 2026-12-15
**Objet** : établir l'écart entre le dépôt réel et un simulateur FlightGear natif Android utilisable sur Galaxy Z Flip6, puis définir la prochaine tâche de développement.

> **Portée et honnêteté de ce rapport**
> Ce document ne modifie aucun fichier source et n'a fait l'objet d'aucun commit.
> Aucun appareil physique n'a été utilisé. Aucune analyse binaire de FlightGear n'a pu être
> réalisée (voir §2.3 : aucun APK n'a jamais été produit et les fournisseurs REA requis sont
> absents). Toutes les affirmations techniques ci-dessous sont étiquetées :
>
> - **[OBS]** observé directement (fichier + ligne, sortie d'API, sortie d'outil) ;
> - **[INF]** inféré à partir de preuves observées ;
> - **[NV]** non vérifié / hypothèse à confirmer.
>
> Les appels REA réellement exécutés et leurs réponses sont listés au §2 et en annexe A.
> Aucune découverte REA n'a été inventée.

---

## 1. Périmètre, méthode et provenance des preuves

### 1.1 Périmètre

| Élément | Valeur |
|---|---|
| Dépôt | `https://github.com/Yoyote84/FlightGear-Android` (public : `private: false`) |
| Branche | `native-android-runtime` |
| HEAD | `3a010a0b93448db0035fb2ded1418e54082e3d65` |
| Sous-modules épinglés | FlightGear `807e406d`, SimGear `abe3e7c9`, OpenSceneGraph `838cc974` |
| Cible appareil déclarée | Samsung Galaxy Z Flip6, `arm64-v8a`, API 36, GLES 3.0 |

### 1.2 Méthode

1. Clonage du dépôt et des sources FlightGear/SimGear aux commits épinglés (lecture seule).
2. Vérification de l'identité et des capacités du serveur MCP REA (`binary_session`).
3. Analyse du code Android/JNI/EGL/CMake du dépôt.
4. Analyse comparée de la chaîne de démarrage FlightGear réelle (`main.cxx`, `fg_os_osgviewer.cxx`,
   `renderer.cxx`, `WindowBuilder.cxx`, `fg_init.cxx`).
5. Analyse quantitative de la couverture des sources compilées (scripts de comptage, §6.2).
6. Récupération de l'état réel de la CI via l'API publique GitHub (métadonnées uniquement).

### 1.3 Ce que cette analyse **n'est pas**

- Ce n'est pas une analyse de binaire : aucun `libflightgear_android.so` ni `app-debug.apk` n'existe.
- Ce n'est pas un test sur appareil : aucun `adb`, aucun Z Flip6 connecté.
- Ce n'est pas une validation de rendu : les tests A/B/C n'ont jamais été exécutés.

---

## 2. REA : serveur réel, capacités réelles, limites réelles

### 2.1 Identité du serveur (preuve)

Appel réel : `tools["rea-local"].binary_session({})` — réponse `server_identity` **[OBS]** :

| Champ | Valeur |
|---|---|
| Package | `rea-agents` **7.1.0** |
| Chemin serveur | `/home/user/.npm/_npx/…/node_modules/.bin/rea` |
| SDK serveur / client / core | `2.4.0` / `2.4.0` / `2.4.0` |
| Version de protocole négociée | `2025-11-25` |
| Client | `opencode` 2.5.1 |
| Catalogue | **285 outils MCP**, 228 commandes CLI, 6 prompts |
| Digest outils | `939809dc20135726567fcc9b327abd8fcd2df5e1bd9d9c6b8a9b4b331cbf2db4` |
| État de session | `open: false`, `evidence_records: 0`, persistance `memory` |

Le serveur MCP REA **fonctionne**. Il n'était simplement pas invoqué correctement lors des
échanges précédents (le namespace est `tools["rea-local"]`, pas `tools.rea`).

### 2.2 Fournisseurs d'analyse disponibles **[OBS]**

| Fournisseur | État | Conséquence |
|---|---|---|
| `ghidra` | **disponible** | décompilation native possible dès qu'un ELF est ouvert |
| `gdb` / `rizin` | disponible (session) | debug local |
| `frida` | disponible (session) | instrumentation |
| `rea-artifact-graph` | disponible | inventaire APK/AAB/archives, JNI, ELF |
| `rea-dotnet-static` | disponible | sans objet ici |
| `hopper` | indisponible — `executable_missing: /opt/hopper/bin/Hopper` | — |
| `ida` | indisponible — `REA_IDA_MCP_CONFIG` non défini | — |
| `kuna` | indisponible — `REA_KUNA_COMMAND` non défini | — |
| `native-macos`, `native-windows` | indisponible — `unsupported_host` (Linux) | pas d'UI native |

Groupes d'outils **indisponibles** avec remédiation exacte renvoyée par REA **[OBS]** :

| Groupe | Cause | Remédiation fournie par REA |
|---|---|---|
| `adb` (25 outils : `read_adb_logcat`, `inspect_adb_device`, `install_adb_package`, `capture_adb_screen`…) | `provider_unavailable` | installer Platform-Tools, puis `REA_ADB_PATH=/chemin/absolu/adb` |
| `jadx` (`inspect_android_package`, `search_android_classes`, `inspect_android_jni_bindings`…) | `provider_missing` | `jadx-headless-mcp 0.8.0`, SHA-256 `4b9a01c2…37f2`, `REA_JADX_MCP_JAR=…` |
| `apktool` (`decode_android_resources`) | `provider_missing` | `REA_APKTOOL_COMMAND=/chemin/absolu/apktool` |

### 2.3 Pourquoi REA n'a produit aucune analyse binaire ici

Trois verrous, tous observés :

1. **Aucun artefact n'existe.** Les 7 exécutions CI de la branche se terminent en échec et
   `artifacts` vaut `total_count: 0` pour chacune (API publique, HTTP 200) **[OBS]**. Il n'y a donc
   ni APK, ni `.so` à ouvrir.
2. **REA exige une cible.** `binary_session` renvoie `target_required` :
   *« No app is open. Ask the user which app to investigate, then call open_binary with its local
   path. »* **[OBS]**
3. **Les opérations Android exigent un artefact, pas un répertoire.** Deux tentatives réelles **[OBS]** :
   - `inspect_android_jni_bindings({path: "/tmp/opencode/fga"})` →
     `target_unavailable` : *« This operation opens a file or an Apple bundle directory… this target
     is another directory. »*
   - `project_android_application_graph` → argument manquant `inventory_evidence`, c'est-à-dire
     un identifiant d'inventaire d'artefact préalable : la projection part d'un **graphe
     d'artefact retenu**, jamais d'un arbre source.

**Conclusion** : REA n'a **pas** décompilé FlightGear, n'a **pas** inspecté de JNI dans un binaire,
n'a **pas** lu de logcat. Toute analyse de code ci-dessous est une analyse de sources, réalisée
avec les outils de lecture du dépôt et les sources amont épinglées. C'est une distinction que le
rapport maintient partout.

### 2.4 Ce que REA produira dès qu'un APK existera

Séquence prévue (à exécuter telle quelle, sans réinvention) :

```
open_binary(<app-debug.apk>)
  → inspect_artifact / inspect_apk_signature / identify_native_toolchain
  → inventory_artifact  (produit l'inventory_evidence)
  → project_android_application_graph(inventory_evidence=…)
  → inspect_android_jni_bindings        # vérifie les 13 symboles JNI attendus
  → inspect_elf_dependencies            # libEGL/libGLESv3/libc++/liblog
  → inspect_native_exports              # fgInitConfig, fgOSInit, Java_org_flightgear_…
  → inspect_elf_notes / inspect_binary_hardening   # alignement 16 KB
  → decode_android_resources            # (nécessite apktool)
  → read_adb_logcat                     # (nécessite adb + appareil)
```

Tant que ces fournisseurs ne sont pas installés et qu'aucun APK n'est produit, **aucune preuve
d'exécution réelle ne peut être obtenue**, ni par REA ni autrement.

---

## 3. Synthèse exécutive

**[OBS]** Le dépôt est une **coquille Android crédible mais non fonctionnelle** :

- La CI échoue **avant** toute production d'APK, à l'étape `Build debug APK` ;
- Le moteur FlightGear n'est **jamais** initialisé correctement : `fgOSInit()` — seul créateur du
  `FGRenderer` — n'est jamais appelé, donc `m_renderer` reste `null` et `runFrame()` retourne
  `false` dès la première frame ;
- La liste de sources CMake est une **énumération manuelle partielle** : 66 SimGear sur 389,
  0 JSBSim sur 87, 0 YASim sur 30, et **aucune** bibliothèque `osgDB`/`osgUtil`/`osgGA`/`osgText`/
  `osgParticle` alors que 23 unités de compilation compilées les utilisent ;
- Les tests « A/B/C » ne peuvent pas s'exécuter : ils sont conditionnés à la réussite de
  `nativeInit()` (donc aux données FlightGear, absentes), et le test B repose sur une API OSG
  qui **n'existe pas** (`setExternalContext`) ;
- L'architecture EGL revendique « un seul propriétaire du contexte » mais en a **deux** (thread
  `EGLManager` + thread de rendu Java), avec destruction concurrente possible.

**Verdict** : le prototype graphique n'est **pas** une preuve que FlightGear fonctionne, et il
n'est même pas encore une preuve que la chaîne EGL fonctionne. Le projet est à l'étape
« intégration native », pas à l'étape « simulateur ».

---

## 4. Architecture actuelle

### 4.1 Composants

```
┌─────────────────────────────── Android (Java) ───────────────────────────────┐
│ MainActivity : Activity, sensorLandscape, immersive, SurfaceView + overlay    │
│   ├── SurfaceHolder.Callback → nativeCreateSurface / nativeResize / nativeDestroy
│   ├── HandlerThread "FlightGearRender" (16 ms) → nativeRunFrame()            │
│   └── SharedPreferences, dialogues (qualité, "mode prototype")               │
│ FlightControlsView : View custom, dessin Canvas (manche, palonnier, gaz)      │
│ DataPreparator : copie assets/flightgear-data → filesDir/flightgear-data      │
└───────────────────────────────────┬───────────────────────────────────────────┘
                                    │ JNI (13 + 2 fonctions)
┌───────────────────────────────────▼───────────────────────────────────────────┐
│ libflightgear_android.so                                                       │
│  native_bridge.cpp   : g_runtime, surface JNI, propriétés, prototype           │
│  FlightGearAndroidRuntime : init FG, createSurface, runFrame, propriétés       │
│  EGLManager          : thread interne + file de commandes + état EGL           │
│  PrototypeRenderer   : tests A (GLES), B/C (osgViewer)                         │
│  ── sources amont compilées dans la même .so ──                                │
│  FlightGear (213 TU déclarées) · SimGear (66 TU) · OSG (56+8+5 TU)             │
└────────────────────────────────────────────────────────────────────────────────┘
```

### 4.2 Flux réel d'initialisation **[OBS]**

```
surfaceCreated (UI thread)
  └─ nativeInit(fgRoot, "c172p")                        MainActivity.java:255
       └─ fgInitConfig → loadStartupConfig → fgInitGeneral
          → fgCreateSubsystems → fgPostInitSubsystems   runtime.cpp:63-85
          (pas de fgOSInit → aucun FGRenderer)          [voir §5.2]
  └─ nativeCreateSurface(surface)                       MainActivity.java:265
       └─ EGLManager::start()  → thread EGL             egl_manager.cpp:23-30
       └─ executeCommand(CREATE_SURFACE)                runtime.cpp:278
            └─ createEglContext(window) sur thread EGL  egl_manager.cpp:215
       └─ setupOSGGraphicsContext() → return false      runtime.cpp:135-146
  └─ startRenderLoop()                                  MainActivity.java:273
       └─ tous les 16 ms : nativeRunFrame()             MainActivity.java:313-330
```

### 4.3 Propriété du contexte EGL : le contrat est violé **[OBS]**

```
thread EGL (EGLManager::runLoop)        thread HandlerThread (renderTask)
  eglInitialize / eglCreateContext        makeCurrent()      runtime.cpp:340, 398
  eglCreateWindowSurface                  viewport/glClear   prototype_renderer.cpp
  eglQuerySurface (RESIZE)                OSG viewer->frame()
  eglDestroySurface/eglDestroyContext     eglSwapBuffers()   runtime.cpp:422
  ↑                                      ↑
  └────────── MÊME contexte, DEUX threads ──────────┘
              + UI thread : makeCurrent() dans setPrototypeMode (runtime.cpp:221)
```

Le commentaire de `egl_manager.h:21-22` (« le thread de rendu est le SEUL propriétaire ») est
contredit par le code : le contexte est **créé** sur le thread `EGLManager` et **utilisé** sur le
thread Java. EGL autorise un contexte à être courant sur un autre thread, mais **pas sur deux
threads simultanément** ; ici rien n'empêche la simultanéité (aucun verrou sur
`makeCurrent`/`swapBuffers`, `egl_manager.cpp:125-144`).

---

## 5. Chaîne de démarrage FlightGear réelle vs runtime

### 5.1 Séquence canonique de FlightGear 2024.2 **[OBS]** (`src/Main/main.cxx`)

| Ordre | Appel | Ligne |
|---|---|---|
| 1 | `fgInitConfig(argc, argv, false)` | 652 |
| 2 | `fgInitAircraftPaths(false)` | 686 |
| 3 | `fgInitAircraft(false, …)` | 691 |
| 4 | `fgInitAllowedPaths()` | 712 |
| 5 | **`fgOSInit(&argc, argv)`** | **750** |
| 6 | `fgOSOpenWindow()` | 758 |
| 7 | `fgOSResetProperties()` | 759 |
| 8 | `fgOSMainLoop()` | 769 |
| 9 | `fgOSCloseWindow()` | 772 |

### 5.2 Le runtime saute l'étape qui crée le renderer **[OBS]**

`fgOSInit` (`src/Viewer/fg_os_osgviewer.cxx:378-385`) est le **seul** endroit qui fait :

```cpp
globals->set_renderer(new FGRenderer);
globals->get_renderer()->init();
WindowSystemAdapter::setWSA(new WindowSystemAdapter);
```

`FGRenderer::init()` (`src/Viewer/renderer.cxx:244`) crée le `osgViewer::CompositeViewer`
(`renderer.cxx:262`, `SingleThreaded`).

Or `flightgear_android_runtime.cpp` appelle `fgInitConfig`, `fgInitGeneral`, `fgCreateSubsystems`,
`fgPostInitSubsystems` (lignes 63-85) et **jamais `fgOSInit`, ni `fgOSOpenWindow`,
ni `fgOSResetProperties`**. Conséquences en cascade :

```
m_renderer = m_globals->get_renderer();   // runtime.cpp:91  → nullptr
        ↓
runFrame(): if (!m_globals || !m_renderer || !m_subsystem_mgr) return false;  // :363
        ↓
Java: keepRunning = false → renderRunning = false             // MainActivity:318-328
        ↓
aucune frame n'est jamais rendue, même si EGL et le link réussissaient
```

Des sous-systèmes FG touchent aussi le renderer pendant l'init
(`fg_init.cxx:1090` `canvasGui->setGUIViewAndCamera(globals->get_renderer()->getView(), …)`,
`fg_init.cxx:1257` `FGRenderer* render = globals->get_renderer();`) : l'ordre actuel expose donc
aussi un **déréférencement de pointeur nul** pendant `fgPostInitSubsystems` **[INF, élevé]**.

### 5.3 La boucle est une réécriture, pas `fgOSMainLoop`

`runFrame()` (runtime.cpp:326-426) rejoue à la main le corps de `fgOSMainLoop`
(`fg_os_osgviewer.cxx:305-365`) : idle handler, `renderer->update()`, `viewer->frame()`. C'est
défendable, mais :

- `viewerBase->realize()` est appelé sans qu'aucun `GraphicsWindow` n'existe (runtime.cpp:376) ;
- le swap est fait **deux fois** en perspective : OSG le fait via le `GraphicsWindow`, puis
  `eglManager->swapBuffers()` (runtime.cpp:422) ;
- `fg_os_osgviewer.cxx` est **inclus textuellement** (`runtime.cpp:24`,
  `#include <Viewer/fg_os_osgviewer.cxx>`), ce qui fait entrer `fgOSInit`, `fgOSMainLoop`,
  `fgOSOpenWindow` dans la même unité de compilation que le runtime.

---

## 6. Analyse A — FlightGear (démarrage, avion, boucle, propriétés, vues, scène)

### 6.1 Ce qui est réellement présent

| Sujet | État | Preuve |
|---|---|---|
| `fgInitConfig` / `fgInitGeneral` | appelés | runtime.cpp:63, 73 |
| `fgCreateSubsystems` / `fgPostInitSubsystems` | appelés | runtime.cpp:80, 84 |
| `fgOSInit` / `fgOSOpenWindow` | **jamais appelés** | §5.2 |
| Boucle | réécrite, non fonctionnelle | runtime.cpp:326 |
| Property Tree | accès direct `fgGetNode` sous mutex global | runtime.cpp:152-192 |
| Vues / caméras | non initialisées (pas de `CameraGroup`) | `fgOSInit` absent |
| Commandes | `fgSetDoubleValue` direct, sans file de commandes | native_bridge.cpp:141-196 |
| Scène / terrain | `scenery.cxx` compilé, pager jamais initialisé | voir §6.2 |

### 6.2 Le vrai blocage : la couverture des sources est très partielle **[OBS]**

Mesures effectuées sur les listes réellement compilées (analyse des `.cmake` + comptage sur les
sources amont épinglées) :

| Bibliothèque | Unités disponibles | Unités compilées | Taux |
|---|---|---|---|
| SimGear (`simgear/**/*.cxx`) | 389 | **66** | 17 % |
| JSBSim (`src/FDM/JSBSim/**/*.cpp`) | 87 | **0** | 0 % |
| YASim (`src/FDM/YASim/**/*.cpp`) | 30 | **0** | 0 % |
| OSG `osg/` | — | 56 | partiel |
| OSG `OpenThreads/` | — | 8 | ok |
| OSG `osgViewer/` | — | 5 | partiel |
| OSG `osgDB/`, `osgUtil/`, `osgGA/`, `osgText/`, `osgParticle/` | — | **0** | 0 % |

Or, parmi les **unités compilées**, celles qui référencent des namespaces OSG non compilés :

| Namespace | Unités compilées qui l'utilisent | Exemples |
|---|---|---|
| `osgDB::` | 10 | `Effect.cxx`, `matlib.cxx`, `modellib.cxx`, `fg_init.cxx`, `globals.cxx` |
| `osgUtil::` | 4 | `CameraGroup.cxx`, `renderer.cxx`, `sview.cxx`, `particles.cxx` |
| `osgGA::` | 5 | `CameraGroup.cxx`, `FGEventHandler.cxx`, `sview.cxx`, `scenery.cxx` |
| `osgText::` | 3 | `modelmgr.cxx`, `splash.cxx`, `CanvasText.cxx` |
| `osgParticle::` | 1 | `particles.cxx` |

**[INF, certitude élevée]** Le link ne peut pas aboutir : chaque référence ci-dessus est une
référence indéfinie. Exemples de références **certaines** :

- `osgUtil::SceneView` est utilisé 16 fois par `osgViewer/Renderer.cpp` (upright OSG 3.6.5),
  or `osgUtil` n'est pas compilé ;
- `flightgear::addSentryBreadcrumb` est appelé par `fg_os_osgviewer.cxx:359` et `:413`,
  défini uniquement dans `sentryIntegration.cxx:376/536`, **non compilé** ;
- `JSBSim.cxx` (compilé) instancie `FGFDMExec`/`FGJSBBase` : 87 `.cpp` du modèle JSBSim absents ;
- `YASim.cxx` (compilé) : 30 `.cpp` absents ;
- `Sound/soundmanager.cxx` (compilé) inclut `simgear/sound/soundmgr.hxx` alors que **zéro**
  source `simgear/sound/**` n'est compilée, et `--disable-sound` est une option **d'exécution**,
  pas de linkage.

### 6.3 Preuve CI : l'échec est bien là **[OBS]**

| Run | Commit | Conclusion | Étape en échec |
|---|---|---|---|
| 49442411334 | `3a010a0` | failure | 12 `Build debug APK` (13-15 `skipped`) |
| 49442406037 | `8b4d976` | cancelled | — |
| 49442401492 | `4e9a703` | cancelled | — |
| 49442396889 | `b51f6fa` | cancelled | — |
| 49440853171 | `58bad28` | failure | — |
| 49438333200 | `52c9263` | failure | — |
| 49433997789 | `5eb8ed6` | failure | — |

Les étapes 1-11 passent (toolchain, sources, couverture, libcurl). **Aucun** de ces 7 runs ne
produit d'artefact (`total_count: 0`).

**Limite exacte** : les journaux d'étape ne sont pas accessibles sans authentification
(`GET /actions/runs/49442411334/logs` → **HTTP 403**). Il est donc impossible de dire si l'échec
est une erreur de compilation ou de link ; le §6.2 démontre qu'un link ne peut pas réussir, ce qui
suffit à qualifier le blocage, mais le **message exact** reste non vérifié.

### 6.4 Propriétés et commandes : correct mais fragile

- Écriture : `fgGetNode(path, true)->setDoubleValue()` depuis JNI (native_bridge.cpp:141-196).
- Verrou : `std::lock_guard<std::mutex> lock(m_mutex)` (runtime.cpp:154) — **le même mutex** que
  celui tenu pendant **toute** la frame (runtime.cpp:361).
- SimGear n'a **aucun verrou interne** sur `SGPropertyNode` (aucun `std::mutex` dans
  `simgear/props/props.hxx` / `props.cxx`) **[OBS]**. Le mutex applicatif ne protège donc que
  contre le thread Java ; les threads internes de FG (Nasal GC, HTTP, replay…) y échappent.

**[INF]** Conséquence double : soit l'UI attend une frame entière à chaque mouvement de doigt, soit
on retire le verrou et on expose des courses de données. Les deux sont inacceptables ; il faut une
**file de commandes** drainée par le thread de simulation (voir §14).

---

## 7. Analyse B — Cessna 172P

| Élément | État | Preuve |
|---|---|---|
| Fichiers avion (`c172p-set.xml`, FDM JSBSim, `.ac`, textures, sons) | **absents** | `app/src/main/assets/` inexistant |
| Chargement (`/sim/aircraft`, `fgSetString`) | défini | runtime.cpp:112 |
| FDM | `jsb` demandé, **JSBSim non compilé** | runtime.cpp:111 + §6.2 |
| Instruments | 19 fichiers d'instruments compilés | `flightgear_main_sources.cmake:241-258` |
| Panneau / cockpit 3D | non atteint (aucune scène) | §5.2 |
| `DataPreparator` | **succès silencieux sans données** | DataPreparator.java:111-129 |
| Détection de disponibilité | exige `Aircraft/c172p/c172p-set.xml` | DataPreparator.java:196 |

Le défaut le plus grave est côté données **[OBS]** : `copyAssetDir` retourne sans erreur quand
l'asset n'existe pas (`assets.list()` vide → `return`, lignes 141-151), puis `prepare()` écrit le
marqueur `.prepared` et retourne `true` (lignes 123-129). L'application annonce donc
« Données FlightGear prêtes » alors que `FG_ROOT` est vide, puis `nativeInit` échoue.
Corollaire : `isDataReady()` reste faux à chaque lancement (le `c172p-set.xml` n'existe jamais),
donc la copie est rejouée indéfiniment.

---

## 8. Analyse C — Moteur graphique (OSG / GLES / EGL)

### 8.1 EGL

| Point | État | Preuve |
|---|---|---|
| Contexte GLES 3 | créé correctement | egl_manager.cpp:267-289 |
| Configuration | RGB888 + depth 24 + stencil 8 | egl_manager.cpp:248-256 |
| Attribut de debug | `EGL_CONTEXT_OPENGL_DEBUG, EGL_TRUE` systématique | egl_manager.cpp:269 |
| Propriétaire unique | **faux** (2 threads + UI) | §4.3 |
| Destruction synchrone | oui côté EGL, **non** côté frames en cours | §10 D6/D11 |
| `executeCommand` | `std::promise` capturé par **référence** + timeout 5 s | egl_manager.cpp:70-88 |

Le couple `promise`/`callback` par référence est un **use-after-free** en cas de timeout : la
fonction retourne, la `promise` est détruite, la commande reste dans la file avec un lambda qui
référence un objet mort ; le thread EGL l'exécutera plus tard **[OBS, bug certain]**.

`EGL_CONTEXT_OPENGL_DEBUG` n'est pas garanti sur tous les pilotes Android ; en cas de rejet,
`eglCreateContext` échoue avec `EGL_BAD_ATTRIBUTE` et **tout** le rendu échoue **[INF]**.

### 8.2 OSG

- Le fork OSG est configuré `OSG_WINDOWING_SYSTEM "None"` (CMakeLists.txt:81-82),
  `OSG_GL_FIXED_FUNCTION_AVAILABLE 0`, `OSG_GLES3_AVAILABLE 1` (CMakeLists.txt:62-95).
- Conséquence : **aucune** implémentation de fenêtre système n'est compilée. `osgViewer` compte
  5 fichiers seulement, dont `GraphicsWindow.cpp` (classe de base abstraite).
- `WindowBuilder::createWindow` (amont, `WindowBuilder.cxx:71-80`) repose sur
  `osg::GraphicsContext::getWindowingSystemInterface()`, ou sur la WSI `"FlightGearQt5"`.
  Aucune de ces deux voies n'existe sur Android **[OBS]** : FlightGear n'a **aucun** code
  EGL/GLES/Android (recherche `EGL|GLES|ANDROID` sur `src/**` : 3 fichiers, tous GUI/desktop).

### 8.3 Tests A/B/C : pourquoi B et C ne peuvent pas fonctionner

`prototype_renderer.cpp:176-201` :

```cpp
traits->doubleBuffer = true;
graphicsContext = osg::GraphicsContext::createGraphicsContext(traits);   // :186
#ifdef OSG_HAS_SET_EXTERNAL_CONTEXT                                        // :195
  graphicsContext->setExternalContext(display, context, surface);         // :196
#endif
```

Trois faits **[OBS]** :

1. `OSG_HAS_SET_EXTERNAL_CONTEXT` n'est défini **nulle part** dans le projet (aucun
   `-DOSG_HAS_SET_EXTERNAL_CONTEXT` dans les deux fichiers CMake) : le bloc est **du code mort**.
2. `osg::GraphicsContext` de la référence OSG 3.6.5 **n'a pas** de méthode `setExternalContext`
   (0 occurrence dans `include/osg/GraphicsContext`). L'API n'existe pas.
3. Avec `OSG_WINDOWING_SYSTEM=None`, `createGraphicsContext(traits)` ne peut pas produire de
   contexte valide → `initTestB()` retourne `false` → `PrototypeRenderer::init()` échoue →
   `setPrototypeMode` remet le mode à `NONE`.

De plus, la caméra est configurée en `PRE_RENDER` (`prototype_renderer.cpp:212`) **sans cible de
rendu**, puis passée à la fois à `viewer->setCamera()` et `viewer->setSceneData()`
(lignes 248-249) : montage incohérent même si un contexte existait **[INF]**.

### 8.4 Test A : le seul test réellement viable — mais inatteignable

`renderTestA()` ne fait que `glClearColor` + `glClear` (prototype_renderer.cpp:138-152), sans
`glViewport` (défini seulement dans `resize()`, ligne 101). C'est suffisant pour valider
« EGL + swap ». Mais il est **inaccessible** :

```
surfaceCreated → if (!nativeInitialized) nativeInit(...)   MainActivity.java:254-255
                 if (!ok) return;                          MainActivity.java:264
                 → aucun nativeCreateSurface, donc aucune surface EGL
```

Sans `assets/flightgear-data/`, `nativeInit` échoue (ou pire, réussit avec un FG_ROOT vide et
`m_renderer` nul), et `setPrototypeMode` refuse ensuite faute de surface
(`runtime.cpp:215-218`). **Le mode prototype est derrière la dépendance qu'il était censé
contourner.**

---

## 9. Analyse D — Application Android

| Sujet | État | Preuve |
|---|---|---|
| `SurfaceView` + overlays | correct | MainActivity.java:110-123 |
| Paysage forcé | `sensorLandscape` | AndroidManifest.xml |
| Immersif | `WindowInsetsController` + fallback | MainActivity.java:222-240 |
| `configChanges` | orientation, screenSize, smallestScreenSize, screenLayout | Manifest |
| Pliage/dépliage | non testé, `resizeableActivity=true` | Manifest |
| Tactile | manche/palonnier/gaz multitouch | FlightControlsView.java:320-388 |
| Cycle de vie | `onPause` arrête la boucle, `onDestroy` shutdown | MainActivity.java:193-212 |
| Thread de rendu | `HandlerThread` + `postDelayed(16)` | MainActivity.java:132-134, 313-330 |
| JNI | 13 fonctions + 2 prototype | native_bridge.cpp |
| Données | absentes, préparation mensongère | §7 |
| Mémoire/perf | aucune mesure, aucun budget | — |

Points notables :

- `nativeInit` s'exécute sur le **thread UI** (`MainActivity.java:255`) : chargement FG complet
  (aire de données, avion, Nasal, sous-systèmes) → **ANR** quasi certain **[INF]**.
- `centerStick()` est appelé **à chaque frame** (`MainActivity.java:321`) ; il multiplie
  aileron/elevator par 0.95 et appelle `notifyControls()` donc **5 écritures Property Tree par
  frame** (`FlightControlsView.java:466-474`, `454-463`) : le manche revient au centre tout seul
  et noie le thread de simulation **[OBS, bug fonctionnel]**.
- `onTouchEvent` retourne `true` **toujours** (`FlightControlsView.java:387`) : toute la surface
  consomme les gestes, y compris la zone cockpit — bloquant pour de futures interactions 3D.
- Un voile `0x80000000` couvre **tout** l'écran (`FlightControlsView.java:110`, `199`) : le
  cockpit est assombri à 50 %, contraire à l'objectif « cockpit immersif ».
- Aucune gestion des `WindowInsets`/encoche : les boutons de la barre supérieure sont placés en
  dur (`FlightControlsView.java:288-317`) sans safe-area.

---

## 10. Inventaire des défauts vérifiés

**Gravité** : 🔴 bloquant · 🟠 majeur · 🟡 moyen

| # | G | Défaut | Preuve | Correctif attendu |
|---|---|---|---|---|
| D1 | 🔴 | `fgOSInit()` jamais appelé → `m_renderer` nul → `runFrame()` retourne `false` | runtime.cpp:88-92, 363 ; fg_os_osgviewer.cxx:378 ; main.cxx:750 | appeler `fgOSInit` + `fgOSOpenWindow` + `fgOSResetProperties` dans l'ordre canonique |
| D2 | 🔴 | Sources incomplètes : 0 osgDB/osgUtil/osgGA/osgText/osgParticle, 0/87 JSBSim, 0/30 YASim, 66/389 SimGear | §6.2 | intégrer OSG/SimGear/FG via leur CMake, pas par listes manuelles |
| D3 | 🔴 | `setupOSGGraphicsContext()` retourne toujours `false` | runtime.cpp:135-146 | implémenter une WSI Android (voir §14) |
| D4 | 🔴 | Tests A/B/C inaccessibles sans données FG | MainActivity.java:254-265 ; runtime.cpp:215 | découpler le mode prototype de `nativeInit` |
| D5 | 🔴 | `setExternalContext` inexistant + macro jamais définie | prototype_renderer.cpp:195-201 ; CMakeLists | remplacer par un `GraphicsContext` délégué |
| D6 | 🔴 | Deux propriétaires du contexte EGL + destruction concurrente | egl_manager.cpp:28, 125-144, 311 ; runtime.cpp:340, 398 | un seul thread propriétaire (thread de rendu) |
| D7 | 🔴 | `promise` capturée par référence + timeout → use-after-free | egl_manager.cpp:70-88 | `shared_ptr<promise>` ou `std::future` avec état partagé |
| D8 | 🟠 | `makeCurrent`/`swapBuffers`/membres EGL hors verrou vs getters verrouillés | egl_manager.h:100-114 ; .cpp:90-144 | séparer état atomique et état « thread EGL uniquement » |
| D9 | 🟠 | `setPrototypeMode` fait `makeCurrent()` sur le thread UI, sous mutex | runtime.cpp:196-197, 221-223 | poster la commande sur le thread de rendu |
| D10 | 🟠 | `runFrame` prototype lit `m_prototypeRenderer` sans verrou (reset concurrent) | runtime.cpp:337 vs 208, 455 | posséder le renderer uniquement sur le thread de rendu |
| D11 | 🟠 | `surfaceDestroyed` ne joint pas la frame en cours | MainActivity.java:287-296, 306-311 ; native_bridge.cpp:94 | barrière : arrêter, attendre le thread, puis détruire |
| D12 | 🟠 | `nativeInit` (init FG complète) sur le thread UI | MainActivity.java:255 | init sur thread dédié + état `INITIALIZING` |
| D13 | 🟠 | `centerStick()` à chaque frame + 5 écritures/frame | MainActivity.java:321 ; FlightControlsView.java:466-474 | supprimer ; amortir côté natif |
| D14 | 🟠 | Mutex global tenu pendant toute la frame ; Property Tree sans verrou interne | runtime.cpp:361 ; props.hxx | file de commandes drainée par le thread simulation |
| D15 | 🟠 | `DataPreparator` réussit sans assets ; `assets/` absent | DataPreparator.java:111-129, 193-197 | validation stricte + échec explicite |
| D16 | 🟠 | `viewerBase->realize()` sans `GraphicsWindow` | runtime.cpp:370-379 | après WSI Android uniquement |
| D17 | 🟡 | `fg_os_osgviewer.cxx` inclus textuellement | runtime.cpp:24 | garder, mais documenter la contrainte de non-duplication |
| D18 | 🟡 | `EGL_CONTEXT_OPENGL_DEBUG` imposé | egl_manager.cpp:269 | debug uniquement / `eglGetPlatformDisplay` |
| D19 | 🟡 | `fgExit(0)` sous mutex, possiblement pendant une frame | runtime.cpp:466-491 | arrêt ordonné : stop loop → join → fgExit |
| D20 | 🟡 | `renderTestA` sans `glViewport` | prototype_renderer.cpp:138-152 | viewport initialisé à la création |
| D21 | 🟡 | Caméra `PRE_RENDER` sans FBO, caméra à la fois slave et scène | prototype_renderer.cpp:204-252 | caméra normale + `setSceneData(geode)` |
| D22 | 🟡 | `onTouchEvent` consomme tout ; voile 50 % ; pas de safe-area | FlightControlsView.java:387, 199, 288 | zones explicites, scrim local, insets |

---

## 11. Écart existant / cible

| Domaine | Implémenté | Prototypé | Incorrect | Manquant |
|---|---|---|---|---|
| Démarrage FG | `fgInitConfig`, `fgInitGeneral`, `fgCreateSubsystems`, `fgPostInitSubsystems` | — | ordre incomplet (D1) | `fgOSInit`, `fgOSOpenWindow`, `fgOSResetProperties` |
| Boucle simulation | idle handler + `subsystem_mgr->update` + `renderer->update` | `runFrame` maison | oui (D16) | cadence fixe, horloge FG réelle |
| Property Tree | get/set JNI | — | verrou global (D14) | file de commandes, verrous par sous-arbre |
| Vues / caméras | — | — | — | tout (`CameraGroup`, `viewmgr`) |
| Avion C172P | chemin configuré | — | — | données + FDM JSBSim compilé |
| Scène / terrain | `scenery.cxx` compilé | — | — | pager, tuiles, `Airports` |
| EGL | création contexte/surface correcte | thread + file de commandes | 2 propriétaires (D6) | propriétaire unique, arrêt barrière |
| OSG | 56+8+5 TU | viewer minimal dans les tests | `setExternalContext` (D5) | `osgDB/osgUtil/osgGA/osgText/osgParticle`, WSI Android |
| Rendu | `glClear` (test A) | triangle/cube | non exécutable | pipeline complet |
| UI tactile | manche/palonnier/gaz/boutons | — | recentrage (D13), scrim, insets | retour haptique, sensibilité, verrouillage |
| Données | copie assets | — | succès mensonger (D15) | packaging réel (asset pack / téléchargement) |
| Build | Gradle/NDK/CMake/CI corrects | — | listes de sources (D2) | link vert, APK, 16 KB |

---

## 12. Projection Galaxy Z Flip6

> Les caractéristiques matérielles ci-dessous sont des **hypothèses de fiche produit [NV]** à
> confirmer sur l'appareil ; elles ne sont pas des mesures.

### 12.1 Géométrie et ergonomie

- Écran interne ~6,7" au ratio ≈ 22:9 : en paysage, la largeur utile est très grande et la
  hauteur faible. Conséquence : les commandes doivent tenir dans les **coins bas** et la barre
  latérale, jamais au centre (le cockpit doit rester dégagé).
- Écran de couverture : l'application doit **geler le rendu** quand elle est repliée
  (`onPause` → pause simulation, arrêt du thread de rendu, libération de la surface) et reprendre
  proprement au dépliage — c'est précisément le cycle `surfaceDestroyed`/`surfaceCreated` à
  rendre sûr (D6, D11).
- Encoche/poinçon : appliquer `WindowInsets.getInsets(displayCutout())` et décaler la barre
  supérieure ; ne pas se fier à des `dp` fixes.
- Deux zones de pouce : manche à gauche, gaz à droite, palonnier centré bas ; boutons de vue en
  haut mais **hors** de la zone de cockpit regardée. Prévoir un mode « commandes masquées »
  (appui long / double tap) pour l'immersion totale.
- Instruments lisibles : le HUD/instruments doivent être rendus **dans la scène 3D** (panneau du
  C172P) et non en surimpression 2D, sinon la lisibilité sur 1080 px de haut est insuffisante.

### 12.2 Performance, ARM64, GPU, énergie

| Axe | Recommandation | Justification |
|---|---|---|
| Cadence | objectif **30 FPS** stables, pas 60 | budget thermique d'un téléphone pliable ; `Surface.setFrameRate(30)` |
| Horloge | pas de temps fixe (1/60 s) découplé du rendu | évite les sauts de FDM quand une frame est lente |
| Threads | 1 thread rendu + 1 thread simulation (ou 1 seul au début) | OSG est configuré `SingleThreaded` (renderer.cxx:262) |
| GPU | GLES 3.0 strict, pas d'extension propriétaire | `uses-feature glEsVersion=0x00030000` déjà déclaré |
| Textures | ASTC + `-Os`, pas de PNG non compressé dans l'APK | mémoire et bande passante |
| Scène | réduire la portée visuelle, désactiver nuages/ombres/rembrandt (déjà fait) | runtime.cpp:114-118 |
| Linkage | `-Wl,--gc-sections`, `-fvisibility=hidden` sauf JNI | la .so embarque FG+SimGear+OSG : plusieurs centaines de Mo possibles |
| Mémoire | budget < 1,5 Go ; surveiller `onTrimMemory` | copie des assets dans `filesDir` **double** l'occupation (D15) → préférer lecture directe depuis les assets ou Play Asset Delivery |
| 16 KB | conserver `max-page-size=16384` et vérifier **toutes** les dépendances prébuilt (libcurl) | `scripts/test-16kb-page-size.sh` existe déjà |
| Énergie | `KEEP_SCREEN_ON` déjà posé ; couper la boucle en pause/repli | MainActivity.java:102-103 |

---

## 13. Alternatives techniques

### A. Implémenter une **WSI Android dans le fork OSG** (recommandé)
Créer `GraphicsWindowAndroid` + `GraphicsContextAndroid` et les enregistrer auprès de
`osg::GraphicsContext` (WSI). FlightGear garde **son** `WindowBuilder` et **sa** boucle.

- ✅ respecte l'architecture FG/OSG, `realize()`/`frame()`/`CameraGroup` fonctionnent tels quels ;
- ✅ un seul propriétaire EGL : la WSI, appelée depuis le thread de rendu ;
- ✅ compatible multi-fenêtres FG (cockpit, HUD, GUI) ;
- ⚠️ travail non trivial : résolution des fonctions GL, `EventQueue`, HiDPI, cycle de vie surface ;
- ⚠️ impose de construire OSG par son propre CMake (ce qui résout aussi D2).

### B. Contexte EGL externe + `GraphicsContext` **délégué** (ce que le test B tentait)
Sous-classer `osg::GraphicsContext` pour déléguer `makeCurrent`/`swapBuffers`/`isCurrent` à
`EGLManager`, et fournir un `GraphicsWindowEmbedded` factice.

- ✅ plus léger que A, réutilise l'EGL existant ;
- ⚠️ `setExternalContext` **n'existe pas** (D5) : il faut écrire la sous-classe ;
- ⚠️ OSG appellera `gc->makeCurrent()` depuis son `Renderer` : il faut garantir que c'est le même
  thread, sinon retour du problème D6 ;
- ⚠️ risque de double swap (OSG + manuel), à supprimer.

### C. Rendu hors écran (FBO) puis blit GLES
FG rend dans un FBO, l'application copie vers la surface.

- ✅ très robuste au pliage/redimensionnement, découplage fort ;
- ❌ une copie plein écran par frame (~8 Mo à 1080p) → bande passante et latence ;
- ❌ complexité supplémentaire sans bénéfice immédiat.

### D. Garder EGL comme seul propriétaire et **ne pas** utiliser `osgViewer`
Utiliser `osgUtil::SceneView` directement, sans `Viewer`/`CameraGroup`.

- ✅ contrôle total, pas de WSI ;
- ❌ abandonne `CameraGroup`, les vues FG, le GUI Canvas → **régression fonctionnelle**
  (interdit par le cahier des charges).

### E. Remplacer OSG par un moteur maison / un moteur tiers
- ❌ explicitement hors sujet : « ne remplace pas FlightGear par un moteur fictif ».

### F. Streaming depuis un PC
- ❌ explicitement hors sujet : « je ne veux pas une télécommande ».

### Comparaison synthétique

| Critère | A (WSI Android) | B (GC délégué) | C (FBO) | D (sans Viewer) |
|---|---|---|---|---|
| Fidélité FG | ★★★★★ | ★★★★ | ★★★★ | ★★ |
| Effort | élevé | moyen | moyen+ | élevé |
| Risque de régression | faible | moyen | faible | **élevé** |
| Compatible pliage | bon | bon | excellent | bon |
| Réutilise le code actuel | partiellement | oui | oui | non |

---

## 14. Architecture recommandée

**Recommandation : A + B combinés, avec un propriétaire EGL unique.**

```
┌──────────────────────── Android ────────────────────────┐
│ MainActivity (UI)                                        │
│   SurfaceHolder → RenderThreadController                 │
│   FlightControlsView → CommandQueue (thread-safe)        │
├──────────────────────────────────────────────────────────┤
│ RenderThread  (SEUL propriétaire EGL + GL + OSG)         │
│   ├── EGLSurfaceOwner  : create/makeCurrent/swap/destroy  │
│   ├── ICommandSink     : drainPropertyCommands()          │
│   └── FGRenderer       : viewer->frame(simTime)           │
├──────────────────────────────────────────────────────────┤
│ SimThread (optionnel, plus tard)                         │
│   └── subsystem_mgr->update(dt) — sans toucher à GL       │
└──────────────────────────────────────────────────────────┘
        │
        ▼
 libflightgear_android.so
   ├── FG (complet, moins le desktop-only)
   ├── SimGear (complet)
   └── OSG + WSI Android (GraphicsWindowAndroid)
```

Règles structurantes :

1. **Un seul thread touche EGL/GL.** Toute commande (resize, destroy, mode prototype) est postée
   sur ce thread et exécutée par lui ; `surfaceDestroyed` **bloque** jusqu'à acquittement.
2. **Property Tree par file de commandes** : l'UI n'écrit jamais directement ; elle pousse
   `{path, value}` dans une file lock-free, drainée au début de chaque frame par le thread de
   simulation. Aucun mutex tenu pendant la frame.
3. **Construction réelle des dépendances** : `add_subdirectory` (ou `ExternalProject`) pour OSG
   (libs `osg`, `osgDB`, `osgUtil`, `osgGA`, `osgText`, `osgParticle`, `osgViewer`), SimGear
   complet, FlightGear complet en excluant les binaires desktop (`fgfs`, `fgviewer`, GUI Qt/CEF,
   `LauncherMainWindow`). Fin des listes manuelles.
4. **Séquence de démarrage FG respectée** : `fgInitConfig → fgInitAircraftPaths → fgInitAircraft
   → fgInitAllowedPaths → fgOSInit → fgOSOpenWindow → fgOSResetProperties → boucle`.
5. **Mode prototype découplé** : A/B/C doivent pouvoir tourner **sans** `nativeInit` ni données
   FG (surface seulement), et être le premier critère de sortie.

---

## 15. Feuille de route priorisée

| Étape | Objectif | Critères de sortie (mesurables) |
|---|---|---|
| **0. Débloquer le link** | Remplacer les listes manuelles par le CMake réel d'OSG/SimGear/FG ; ajouter les libs OSG manquantes | CI : étape 12 verte ; artefact `FlightGear-Android-debug` publié ; `nm -D` contient `fgInitConfig` ; `test-16kb-page-size.sh` OK |
| **1. EGL pur (Test A)** | Rendre A indépendant de FG/data ; un seul propriétaire EGL | 60 s sans erreur EGL dans logcat ; 20 pliages/dépliages sans crash ; couleur alternée visible sur Z Flip6 |
| **2. OSG hors FG (Tests B/C)** | `GraphicsWindowAndroid` ou `GraphicsContext` délégué ; triangle puis cube | 60 FPS sur le cube, 0 erreur GL ; resize et rotation sans artefact |
| **3. FG sans écran** | `fgOSInit` + boucle sans swap ; charger le C172P | `/sim/position-finalized` = true ; 5 min sans crash ; valeurs FDM plausibles |
| **4. FG à l'écran** | Attacher `CameraGroup` à la WSI Android | cockpit C172P visible, instruments lisibles, terrain KSFO chargé, 30 FPS |
| **5. Commandes + données** | File de commandes Property Tree ; packaging fgdata/C172P | décollage pilotable au doigt ; 30 FPS stables 10 min ; données installées sans copie double |
| **6. Finalisation** | Release signé, tests pliage/reprise, profils qualité | APK release installable ; reprise après repli < 1 s ; consommation < seuil défini |

**Ordre impératif** : 0 → 1 → 2 → 3 → 4. Sauter l'étape 1 rendrait toute régression graphique
impossible à localiser.

---

## 16. Fichiers à modifier / créer

### À modifier

| Fichier | Action |
|---|---|
| `app/src/main/cpp/CMakeLists.txt` | remplacer les listes par `add_subdirectory` OSG/SimGear/FG ; retirer les `#ifdef` morts ; garder l'alignement 16 KB |
| `app/src/main/cpp/flightgear_main_sources.cmake` | supprimer (remplacé par le CMake amont) ou réduire à un delta documenté |
| `app/src/main/cpp/flightgear_android_runtime.cpp` | séquence FG canonique ; supprimer `makeCurrent` hors thread de rendu ; prototype découplé |
| `app/src/main/cpp/flightgear_android_runtime.h` | état explicite (`UNINITIALIZED/INITIALIZING/READY/PAUSED/STOPPED`), suppression `isPrototypeMode` inline non protégé |
| `app/src/main/cpp/egl_manager.{h,cpp}` | propriétaire unique, `shared_ptr<promise>`, verrous cohérents, suppression attribut debug |
| `app/src/main/cpp/prototype_renderer.cpp` | remplacer `setExternalContext` ; caméra correcte ; `glViewport` à l'init |
| `app/src/main/cpp/native_bridge.cpp` | init asynchrone, API surface non bloquante côté UI |
| `app/src/main/java/.../MainActivity.java` | init hors thread UI ; barrière d'arrêt du thread rendu ; suppression `centerStick()` par frame ; insets |
| `app/src/main/java/.../FlightControlsView.java` | zones explicites, scrim local, safe-area, sensibilité |
| `app/src/main/java/.../DataPreparator.java` | échec explicite si assets absents ; validation réelle |
| `app/src/main/AndroidManifest.xml` | `configChanges` complet, `android:screenOrientation` conservé |
| `.github/workflows/android.yml` | publier les logs d'échec en artefact (`if: failure()` + `upload-artifact`) |

### À créer

| Fichier | Rôle |
|---|---|
| `app/src/main/cpp/render_thread.{h,cpp}` | propriétaire EGL/GL unique, boucle cadencée |
| `app/src/main/cpp/property_command_queue.{h,cpp}` | file thread-safe UI → simulation |
| `app/src/main/cpp/android_graphics_window.{h,cpp}` | WSI Android (ou sous-classe `GraphicsContext` déléguée) |
| `app/src/main/cpp/fg_startup.{h,cpp}` | séquence `fgInit*` + `fgOS*` isolée et testable |
| `docs/EGL_OWNERSHIP.md` | contrat de propriété des threads (à faire respecter en revue) |
| `scripts/test-egl-ownership.sh` | garde-fou CI : aucun `eglMakeCurrent` hors du fichier propriétaire |

---

## 17. Dépendances

| Dépendance | État | Action |
|---|---|---|
| OSG (fork FG `838cc974`) | partiel (69 TU) | construire `osg`, `osgDB`, `osgUtil`, `osgGA`, `osgText`, `osgParticle`, `osgViewer` |
| SimGear (`abe3e7c9`) | 66/389 | construire la bibliothèque complète |
| FlightGear (`807e406d`) | 213 TU | construire la bibliothèque `FlightGear` (hors binaires desktop) |
| JSBSim (87 `.cpp` dans FG) | absent | compiler avec le FDM |
| YASim (30 `.cpp`) | absent | compiler ou exclure explicitement |
| Boost 1.89 headers | présent (fetch script) | ok |
| libcurl 8.17.0 ARM64 | prébuilt par script | vérifier alignement 16 KB |
| OpenAL / sound | non compilé | exclure le sous-système son du build (et non au runtime) |
| fgdata + `Aircraft/c172p` | **absent** | packaging (asset pack) ou téléchargement premier lancement |
| adb / jadx / apktool (REA) | absents | installer pour l'analyse d'artefact (§2.2) |
| JDK 17, AGP 9.5.0, Gradle 9.6.0, NDK r30, CMake 3.22.1 | conformes | ok |

---

## 18. Risques

| Risque | Probabilité | Impact | Mitigation |
|---|---|---|---|
| Le link reste cassé par vagues successives de sources manquantes | **très élevée** | bloque tout | étape 0 : CMake réel, pas d'ajout au coup par coup |
| Absence de WSI Android → aucun rendu OSG | **certaine** aujourd'hui | bloque tout | étape 2 : `GraphicsWindowAndroid` |
| Course EGL → crash aléatoire au pliage | élevée | crash utilisateur | propriétaire unique + barrière |
| Init FG sur thread UI → ANR | élevée | rejet Play/app | init asynchrone |
| Données FG absentes → app « vide » | **certaine** | produit inutilisable | packaging dès l'étape 5, mais **ne pas** conditionner les tests A/B/C |
| `--gc-sections` insuffisant → .so énorme | moyenne | taille APK, mémoire | mesure + `-fvisibility=hidden` |
| Le fork OSG diffère d'OSG 3.6.5 upstream | moyenne | API inattendue | vérifier `src/osg/GraphicsContext` du fork avant de coder la WSI |
| Décompilation indisponible tant qu'aucun APK n'existe | certaine | pas de preuve binaire | produire l'APK d'abord |

---

## 19. Limites de preuve (à lire avant d'agir)

1. **Aucun journal CI lisible** : `HTTP 403` sans authentification. Le message exact de l'échec
   `Build debug APK` n'est pas connu ; le §6.2 prouve seulement qu'un link ne peut pas réussir.
2. **Aucun binaire** : pas d'APK, pas de `.so`, donc **aucune** analyse ELF/JNI/décompilation.
3. **Aucune exécution** : les affirmations sur EGL/OSG au runtime sont **[INF]**, pas mesurées.
4. **Fork OSG non cloné** : les constats sur `osg::GraphicsContext` portent sur OSG 3.6.5 upstream
   (référence du fork, SOVERSION 162). Le fork pourrait ajouter des API ; à vérifier avant de
   coder la WSI.
5. **Matériel Z Flip6** : caractéristiques **[NV]**, non mesurées.

---

## 20. Prochaine tâche de développement (une seule, précisément définie)

> **Étape 0.1 — Obtenir un link natif vert en remplaçant l'énumération manuelle des sources par
> l'intégration CMake réelle d'OpenSceneGraph, SimGear et FlightGear.**

Périmètre exact :

1. Dans `app/src/main/cpp/CMakeLists.txt`, supprimer `add_library(... OBJECT ${FLIGHTGEAR_MAIN_SOURCES})`,
   `simgear_structure_objects`, `simgear_nasal_objects`, `simgear_android_extra_objects`,
   `osg_android_viewer_objects` et les listes d'OSG `osg/*.cpp` (lignes 130-288).
2. Configurer OSG **par son propre CMake** (`OSG_WINDOWING_SYSTEM=None`, `OSG_GLES3_AVAILABLE=1`,
   `BUILD_OSG_EXAMPLES=OFF`) et lier `osg`, `osgDB`, `osgUtil`, `osgGA`, `osgText`, `osgParticle`,
   `osgViewer`, `OpenThreads`.
3. Configurer SimGear **complet** (hors Qt/CEF), puis FlightGear **complet** en excluant
   `fgfs`, `fgviewer`, `LauncherMainWindow`, le GUI Qt, et le son.
4. Conserver : `native_bridge.cpp`, `egl_manager.cpp`, `prototype_renderer.cpp`,
   `flightgear_android_runtime.cpp`, `android_screen_dump.cpp`, l'alignement 16 KB, libcurl statique.
5. Ne **rien** changer d'autre : ni EGL, ni Java, ni prototype. Cette tâche ne cherche **pas** à
   faire fonctionner FlightGear, seulement à obtenir un binaire lié et vérifiable.
6. Ajouter dans le workflow, en cas d'échec, l'upload des logs (`actions/upload-artifact` avec
   `if: failure()`), pour rendre la prochaine itération analysable.

**Critères d'acceptation** :

- `gradle :app:assembleDebug` produit `app-debug.apk` ;
- `scripts/test-native-engine-symbol.sh` passe (`fgInitConfig` exporté) ;
- `scripts/test-16kb-page-size.sh` passe ;
- l'artefact `FlightGear-Android-debug` est publié par la CI ;
- `readelf -d libflightgear_android.so` ne montre **aucune** dépendance inattendue.

**Après cette tâche seulement** : étape 1 (Test A réel sur Z Flip6), puis étape 2 (WSI Android).
C'est à ce moment-là que REA devient utile : l'APK permettra `inspect_android_jni_bindings`,
`inspect_native_exports`, `inspect_elf_dependencies`, puis `read_adb_logcat` sur appareil.

---

## Annexe A — Appels REA réellement exécutés

| # | Appel | Résultat retenu |
|---|---|---|
| 1 | `binary_session({})` | identité serveur (rea-agents 7.1.0, SDK 2.4.0, protocole 2025-11-25, 285 outils), matrice de capacités, remédiations adb/jadx/apktool, `target_required` pour toute analyse |
| 2 | `guided_workflows({action:"list"})` | 6 workflows disponibles : `investigate_feature`, `compare_application_versions`, `verify_reconstruction`, `trace_crash`, `audit_residual_unknowns`, `prepare_bounded_process_capture` |
| 3 | `search_guidance("android application projection source to binary")` | 1 section : `references/evidence-workflows.md` (bundle SHA-256 `9a338e50…`) |
| 4 | `inspect_analysis_settings({})` | budgets : `delivery.agent_result_budget_bytes=32768`, `ghidra.startup_timeout_ms=330000`, `jadx.operation_timeout_ms=120000` |
| 5 | `inspect_android_jni_bindings({path: repo})` | refus `target_unavailable` : un répertoire source n'est pas un artefact |
| 6 | `project_android_application_graph({path: repo})` | refus : `inventory_evidence` requis (projection depuis un graphe d'artefact) |

Aucun de ces appels n'a produit d'analyse du code FlightGear : REA n'a pas de cible binaire.
Les constats techniques de ce rapport proviennent de la lecture des sources et des métadonnées
publiques de la CI, et sont étiquetés comme tels.

## Annexe B — Commandes de vérification reproductibles

```bash
# État CI (public, sans authentification)
curl -s "https://api.github.com/repos/Yoyote84/FlightGear-Android/actions/runs?branch=native-android-runtime&per_page=10"
curl -s "https://api.github.com/repos/Yoyote84/FlightGear-Android/actions/runs/<run_id>/jobs"
curl -s "https://api.github.com/repos/Yoyote84/FlightGear-Android/actions/runs/<run_id>/artifacts"

# Couverture des sources (sur un checkout avec sous-modules)
python3 - <<'PY'
import re,pathlib
p=pathlib.Path('app/src/main/cpp')
t=p.joinpath('CMakeLists.txt').read_text()+p.joinpath('flightgear_main_sources.cmake').read_text()
print('OSG dirs:', sorted(set(re.findall(r'\$\{FGOSG_ROOT\}/src/(\w+)/',t))))
print('SimGear TUs:', len(re.findall(r'\$\{SIMGEAR_ROOT\}/[^"]+\.cxx"',t)))
PY

# Preuve « pas de setExternalContext » dans OSG 3.6.5
curl -s https://raw.githubusercontent.com/openscenegraph/OpenSceneGraph/OpenSceneGraph-3.6.5/include/osg/GraphicsContext | grep -c setExternalContext   # → 0

# Preuve « fgOSInit seul créateur du renderer »
grep -n "set_renderer(new FGRenderer)" third_party/flightgear/src/Viewer/fg_os_osgviewer.cxx
grep -n "fgOSInit" third_party/flightgear/src/Main/main.cxx
grep -n "fgOSInit" app/src/main/cpp/flightgear_android_runtime.cpp   # → aucun résultat
```

## Annexe C — Checklist de tests à exécuter quand un APK existera

| Test | Procédure | Critère |
|---|---|---|
| T0 | `adb install -r app-debug.apk` puis lancement | pas de crash au démarrage |
| T1 (A) | mode `TEST_A_COLOR` | couleur qui alterne, 60 s, `logcat` sans `EGL_BAD_*` |
| T2 (B) | mode `TEST_B_OSG_TRIANGLE` | triangle RGB stable |
| T3 (C) | mode `TEST_C_OSG_CUBE` | cube animé fluide |
| T4 | 20 pliages/dépliages pendant T1 | aucun crash, reprise correcte |
| T5 | rotation / redimensionnement multi-fenêtre | pas d'artefact, pas de fuite |
| T6 (FG) | mode normal | cockpit C172P visible, instruments animés |
| T7 (commandes) | manche/palonnier/gaz | surfaces réagissent, pas de recentrage parasite |
| T8 (mémoire) | 10 min de vol | RSS stable, pas de `onTrimMemory` critique |
