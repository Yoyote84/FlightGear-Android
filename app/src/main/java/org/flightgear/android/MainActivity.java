package org.flightgear.android;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.Toast;

import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/**
 * Activité principale de FlightGear Android.
 *
 * Propriété des threads (docs/EGL_OWNERSHIP.md) :
 * - Thread UI          : SurfaceView, FlightControlsView, cycle de vie Android.
 * - Thread de rendu    : SEUL propriétaire du contexte EGL, de GL et d'OSG.
 *                        Crée / redimensionne / détruit la surface et exécute
 *                        chaque frame (nativeRunFrame).
 * - Thread d'init      : initialisation FlightGear (nativeInit), jamais sur le
 *                        thread UI ni sur le thread de rendu.
 *
 * Cycle de vie surface :
 *   surfaceCreated   -> nativeCreateSurface  (posté + attendu sur thread de rendu)
 *   surfaceChanged   -> nativeResizeSurface  (posté sur thread de rendu)
 *   surfaceDestroyed -> stop boucle, puis nativeDestroySurface (barrière)
 *
 * Le mode prototype (Test A EGL/GLES3) est indépendant de FlightGear : il est
 * activé automatiquement quand les données avion sont absentes, afin que la
 * chaîne graphique soit testable sur l'appareil sans FG_ROOT.
 */
public class MainActivity extends Activity implements
        FlightControlsView.ControlsListener,
        SurfaceHolder.Callback {

    static {
        System.loadLibrary("flightgear_android");
    }

    // --- JNI Natives ---
    private static native boolean nativeInit(String fgRoot, String aircraft);
    private static native boolean nativeIsEngineInitialized();
    private static native boolean nativeCreateSurface(Surface surface);      // Thread de rendu
    private static native void nativeResizeSurface(int width, int height);   // Thread de rendu
    private static native void nativeDestroySurface();                       // Thread de rendu
    private static native boolean nativeRunFrame();                          // Thread de rendu
    private static native void nativeSetPropertyFloat(String path, double value);
    private static native void nativeSetPropertyBool(String path, boolean value);
    private static native void nativeSetPropertyInt(String path, int value);
    private static native void nativePause();
    private static native void nativeResume();
    private static native void nativeShutdown();                             // Thread de rendu

    // --- Mode Prototype (tests graphiques) ---
    private static native void nativeSetPrototypeMode(int mode);
    private static native int nativeGetPrototypeMode();

    // Modes: 0=NONE, 1=TEST_A_COLOR, 2=TEST_B_OSG_TRIANGLE, 3=TEST_C_OSG_CUBE
    private static final int PROTO_NONE = 0;
    private static final int PROTO_TEST_A_COLOR = 1;
    private static final int PROTO_TEST_B_OSG_TRIANGLE = 2;
    private static final int PROTO_TEST_C_OSG_CUBE = 3;

    private static final long RENDER_THREAD_TIMEOUT_MS = 5000;

    // --- Vues ---
    private SurfaceView surfaceView;
    private FlightControlsView controlsView;
    private FrameLayout rootLayout;

    // --- État ---
    private volatile boolean surfaceReady = false;
    private volatile boolean dataReady = false;
    private volatile boolean engineInitializing = false;
    private String fgRootPath;
    private String currentAircraft = "c172p";

    // --- Threads ---
    private HandlerThread renderThread;
    private Handler renderHandler;
    private volatile boolean renderRunning = false;
    private Thread engineInitThread;

    // --- Préférences ---
    private SharedPreferences prefs;
    private static final String PREFS_NAME = "flightgear_prefs";
    private static final String KEY_GRAPHICS_QUALITY = "graphics_quality";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN
                | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        rootLayout = new FrameLayout(this);
        rootLayout.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));

        surfaceView = new SurfaceView(this);
        surfaceView.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        surfaceView.getHolder().addCallback(this);
        surfaceView.setZOrderMediaOverlay(false);
        rootLayout.addView(surfaceView);

        controlsView = new FlightControlsView(this);
        controlsView.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        controlsView.setListener(this);
        rootLayout.addView(controlsView);

        setContentView(rootLayout);
        enterImmersiveMode();

        fgRootPath = DataPreparator.getFgRootPath(this);

        // Le thread de rendu existe avant toute surface : il est le seul à
        // toucher EGL.
        renderThread = new HandlerThread("FlightGearRender",
                android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY);
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());

        prepareFlightGearData();
    }

    // ------------------------------------------------------------------
    // Données FlightGear (asynchrone, jamais bloquant pour le rendu)
    // ------------------------------------------------------------------

    private void prepareFlightGearData() {
        if (DataPreparator.isDataReady(this)) {
            onDataReady();
            return;
        }

        runOnUiThread(() -> Toast.makeText(this,
                "Préparation des données FlightGear (premier lancement)...",
                Toast.LENGTH_LONG).show());

        DataPreparator.prepareAsync(this, new DataPreparator.ProgressListener() {
            @Override
            public void onProgress(String message, int current, int total) {
                android.util.Log.i("FGData", message);
            }

            @Override
            public void onComplete(boolean success, String message) {
                runOnUiThread(() -> {
                    if (success) {
                        onDataReady();
                    } else {
                        // Ne pas bloquer l'application : le Test A reste utilisable.
                        android.util.Log.w("MainActivity",
                                "Données FlightGear indisponibles: " + message);
                        Toast.makeText(MainActivity.this,
                                "Données FlightGear absentes - test EGL A actif",
                                Toast.LENGTH_LONG).show();
                    }
                });
            }
        });
    }

    private void onDataReady() {
        dataReady = true;
        android.util.Log.i("MainActivity", "Données FlightGear prêtes: " + fgRootPath);
        startEngineInitIfNeeded();
    }

    /**
     * Initialise FlightGear hors du thread UI et hors du thread de rendu.
     */
    private void startEngineInitIfNeeded() {
        if (!dataReady || engineInitializing || nativeIsEngineInitialized()) {
            return;
        }

        engineInitializing = true;
        engineInitThread = new Thread(() -> {
            final boolean ok = nativeInit(fgRootPath, currentAircraft);
            runOnUiThread(() -> {
                engineInitializing = false;
                if (!ok) {
                    android.util.Log.e("MainActivity", "Échec initialisation FlightGear");
                    Toast.makeText(MainActivity.this,
                            "Échec initialisation FlightGear (voir logcat)",
                            Toast.LENGTH_LONG).show();
                    return;
                }
                // Le moteur est instancié mais le rendu FlightGear reste
                // indisponible (fgOSInit/WSI = étapes 2-3). On conserve donc le
                // Test A actif plutôt que d'afficher un écran noir silencieux.
                android.util.Log.i("MainActivity",
                        "Moteur initialisé; rendu FlightGear indisponible (étape 2)");
                Toast.makeText(MainActivity.this,
                        "Moteur FlightGear initialisé (rendu FG: étape 2)",
                        Toast.LENGTH_SHORT).show();
            });
        }, "FlightGearInit");
        engineInitThread.start();
    }

    // ------------------------------------------------------------------
    // Cycle de vie activité
    // ------------------------------------------------------------------

    @Override
    protected void onResume() {
        super.onResume();
        enterImmersiveMode();

        if (surfaceReady) {
            nativeResume();
            startRenderLoop();
        }
    }

    @Override
    protected void onPause() {
        if (surfaceReady) {
            nativePause();
        }
        stopRenderLoop();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        stopRenderLoop();

        // nativeShutdown détruit la surface et appelle fgExit : il doit être
        // exécuté par le thread propriétaire.
        postBlocking("shutdown", MainActivity::nativeShutdown, RENDER_THREAD_TIMEOUT_MS);

        if (renderThread != null) {
            renderThread.quitSafely();
            renderThread = null;
            renderHandler = null;
        }
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            enterImmersiveMode();
        }
    }

    private void enterImmersiveMode() {
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.R) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.statusBars()
                        | WindowInsets.Type.navigationBars());
                controller.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            int flags = View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY;
            getWindow().getDecorView().setSystemUiVisibility(flags);
        }
    }

    // ------------------------------------------------------------------
    // SurfaceHolder.Callback — tout passe par le thread de rendu
    // ------------------------------------------------------------------

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        Surface surface = holder.getSurface();
        if (surface == null || !surface.isValid()) {
            return;
        }

        // Aucune initialisation FlightGear ici : uniquement EGL/GLES3.
        final boolean ok = postBlocking("createSurface",
                () -> nativeCreateSurface(surface),
                RENDER_THREAD_TIMEOUT_MS);

        if (!ok) {
            android.util.Log.e("MainActivity", "Échec création surface EGL");
            runOnUiThread(() -> Toast.makeText(this,
                    "Échec création surface EGL", Toast.LENGTH_LONG).show());
            return;
        }

        surfaceReady = true;

        // Sans moteur initialisé, on rend le Test A observable immédiatement.
        // (Le mode est appliqué par le thread de rendu avant la 1re frame.)
        if (!nativeIsEngineInitialized()
                && nativeGetPrototypeMode() == PROTO_NONE) {
            nativeSetPrototypeMode(PROTO_TEST_A_COLOR);
            runOnUiThread(() -> Toast.makeText(this,
                    "Test EGL A (couleur) - moteur FlightGear non initialisé",
                    Toast.LENGTH_LONG).show());
        }

        startRenderLoop();
        startEngineInitIfNeeded();
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (!surfaceReady || renderHandler == null) {
            return;
        }
        // Posté (non bloquant) : s'exécute après la frame en cours.
        renderHandler.post(() -> nativeResizeSurface(width, height));
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        // Barrière : arrêter la boucle, attendre la frame en cours, puis
        // détruire la surface sur le thread qui la possède.
        stopRenderLoop();
        if (surfaceReady) {
            nativePause();
            postBlocking("destroySurface", MainActivity::nativeDestroySurface,
                    RENDER_THREAD_TIMEOUT_MS);
        }
        surfaceReady = false;
    }

    // ------------------------------------------------------------------
    // Boucle de rendu (thread de rendu)
    // ------------------------------------------------------------------

    private void startRenderLoop() {
        if (!surfaceReady || renderRunning || renderHandler == null) return;
        renderRunning = true;
        renderHandler.post(renderTask);
    }

    private void stopRenderLoop() {
        renderRunning = false;
        if (renderHandler != null) {
            renderHandler.removeCallbacks(renderTask);
        }
    }

    private final Runnable renderTask = new Runnable() {
        @Override
        public void run() {
            if (!renderRunning || !surfaceReady) return;

            boolean keepRunning = nativeRunFrame();

            if (controlsView != null) {
                controlsView.centerStick();
            }

            if (keepRunning && renderRunning && surfaceReady) {
                renderHandler.postDelayed(this, 16);
            } else {
                renderRunning = false;
            }
        }
    };

    /**
     * Exécute une commande sur le thread de rendu et attend son achèvement.
     * Retourne false en cas de timeout (ne jamais bloquer indéfiniment l'UI).
     */
    private boolean postBlocking(String name, Runnable action, long timeoutMs) {
        Handler handler = renderHandler;
        if (handler == null) {
            return false;
        }
        if (Looper.myLooper() == handler.getLooper()) {
            // Appel déjà sur le thread propriétaire : exécution directe.
            action.run();
            return true;
        }

        final CountDownLatch latch = new CountDownLatch(1);
        final boolean posted = handler.post(() -> {
            try {
                action.run();
            } finally {
                latch.countDown();
            }
        });
        if (!posted) {
            return false;
        }

        try {
            if (!latch.await(timeoutMs, TimeUnit.MILLISECONDS)) {
                android.util.Log.e("MainActivity",
                        "Timeout thread de rendu: " + name);
                return false;
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return false;
        }
        return true;
    }

    // ------------------------------------------------------------------
    // FlightControlsView.ControlsListener
    // ------------------------------------------------------------------

    @Override
    public void onAileronChanged(float value) {
        nativeSetPropertyFloat("/controls/flight/aileron", value);
    }

    @Override
    public void onElevatorChanged(float value) {
        nativeSetPropertyFloat("/controls/flight/elevator", value);
    }

    @Override
    public void onRudderChanged(float value) {
        nativeSetPropertyFloat("/controls/flight/rudder", value);
    }

    @Override
    public void onThrottleChanged(float value) {
        nativeSetPropertyFloat("/controls/engines/engine[0]/throttle", value);
    }

    @Override
    public void onBrakeChanged(float value) {
        nativeSetPropertyFloat("/controls/gear/brake-parking", value);
    }

    @Override
    public void onViewChanged(int viewIndex) {
        nativeSetPropertyInt("/sim/current-view/view-number", viewIndex);
    }

    @Override
    public void onPauseRequested() {
        if (renderRunning) {
            nativePause();
            stopRenderLoop();
            runOnUiThread(() -> Toast.makeText(this, "Simulation en pause", Toast.LENGTH_SHORT).show());
        } else {
            nativeResume();
            startRenderLoop();
            runOnUiThread(() -> Toast.makeText(this, "Simulation reprise", Toast.LENGTH_SHORT).show());
        }
    }

    @Override
    public void onSettingsRequested() {
        showExtendedSettingsDialog();
    }

    private void showSettingsDialog() {
        String[] qualities = {"Faible", "Moyen", "Élevé", "Ultra"};
        int currentQuality = prefs.getInt(KEY_GRAPHICS_QUALITY, 1);

        new AlertDialog.Builder(this)
                .setTitle("Réglages FlightGear")
                .setSingleChoiceItems(qualities, currentQuality, (dialog, which) -> {
                    prefs.edit().putInt(KEY_GRAPHICS_QUALITY, which).apply();
                    applyGraphicsQuality(which);
                    dialog.dismiss();
                })
                .setNegativeButton("Fermer", null)
                .show();
    }

    private void applyGraphicsQuality(int quality) {
        switch (quality) {
            case 0:
                nativeSetPropertyBool("/sim/rendering/shadows", false);
                nativeSetPropertyBool("/sim/rendering/clouds", false);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 0);
                break;
            case 1:
                nativeSetPropertyBool("/sim/rendering/shadows", false);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 1);
                break;
            case 2:
                nativeSetPropertyBool("/sim/rendering/shadows", true);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 2);
                break;
            case 3:
                nativeSetPropertyBool("/sim/rendering/shadows", true);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 3);
                break;
        }
    }

    // ------------------------------------------------------------------
    // Sélecteur de mode prototype
    // ------------------------------------------------------------------

    private void showPrototypeModeDialog() {
        String[] modes = {
            "NORMAL - FlightGear complet",
            "TEST A - Couleur unie (GLES3)",
            "TEST B - Triangle OSG statique (étape 2)",
            "TEST C - Cube OSG animé (étape 2)"
        };

        int currentMode = nativeGetPrototypeMode();

        new AlertDialog.Builder(this)
                .setTitle("Mode Prototype (Tests Graphiques)")
                .setSingleChoiceItems(modes, currentMode, (dialog, which) -> {
                    nativeSetPrototypeMode(which);
                    String msg = which == 0
                            ? "Mode FlightGear normal"
                            : "Mode test: " + modes[which];
                    runOnUiThread(() -> Toast.makeText(this, msg, Toast.LENGTH_SHORT).show());
                    dialog.dismiss();
                })
                .setNegativeButton("Annuler", null)
                .show();
    }

    private void showExtendedSettingsDialog() {
        String[] options = {"Qualité graphique", "Mode prototype (tests)", "Annuler"};

        new AlertDialog.Builder(this)
                .setTitle("Réglages FlightGear")
                .setItems(options, (dialog, which) -> {
                    switch (which) {
                        case 0:
                            showSettingsDialog();
                            break;
                        case 1:
                            showPrototypeModeDialog();
                            break;
                        case 2:
                        default:
                            break;
                    }
                })
                .show();
    }
}
