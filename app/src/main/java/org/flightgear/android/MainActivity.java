package org.flightgear.android;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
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

import java.io.File;

/**
 * Activité principale de FlightGear Android.
 *
 * Architecture :
 * - Thread UI : Gestion de la vue, SurfaceView, FlightControlsView, cycle de vie Android
 * - Thread Render (HandlerThread) : Boucle simulation + rendu (nativeRunFrame)
 * - Thread Data (background) : Préparation FG_ROOT depuis assets
 *
 * Cycle de vie :
 *   onCreate    -> Layout, SurfaceView, FlightControlsView, mode immersif
 *                 Démarre préparation données (thread background)
 *   surfaceCreated -> nativeInit (FG_ROOT, avion) + creation contexte EGL
 *   surfaceChanged  -> redimensionnement
 *   surfaceDestroyed -> release surface
 *   onResume    -> Démarre thread de rendu si surface prête
 *   onPause     -> Arrête thread de rendu, pause simulation
 *   onDestroy   -> Arrêt propre moteur, nettoyage threads
 *
 * Communication native (JNI) :
 * - nativeInit(fgRoot, aircraft)     : initialise moteur FlightGear
 * - nativeRunFrame()                 : une itération simu+rendu (appelé 60Hz)
 * - nativeSetProperty*()             : commandes tactiles -> Property Tree
 * - nativeShutdown()                 : arrêt propre
 */
public class MainActivity extends Activity implements
        FlightControlsView.ControlsListener,
        SurfaceHolder.Callback {

    static {
        System.loadLibrary("flightgear_android");
    }

    // --- JNI Natives ---
    private static native boolean nativeInit(String fgRoot, String aircraft);
    private static native void nativeSurfaceCreated(Surface surface);
    private static native void nativeSurfaceChanged(Surface surface, int width, int height);
    private static native void nativeSurfaceDestroyed();
    private static native boolean nativeRunFrame();
    private static native void nativeSetPropertyFloat(String path, double value);
    private static native void nativeSetPropertyBool(String path, boolean value);
    private static native void nativeSetPropertyInt(String path, int value);
    private static native void nativeShutdown();
    private static native void nativePause();
    private static native void nativeResume();

    // --- Vues ---
    private SurfaceView surfaceView;
    private FlightControlsView controlsView;
    private FrameLayout rootLayout;

    // --- État ---
    private boolean nativeSurfaceReady = false;
    private boolean nativeInitialized = false;
    private boolean dataReady = false;
    private String fgRootPath;
    private String currentAircraft = "c172p";

    // --- Threads ---
    private HandlerThread renderThread;
    private Handler renderHandler;
    private volatile boolean renderRunning = false;

    // --- Préférences ---
    private SharedPreferences prefs;
    private static final String PREFS_NAME = "flightgear_prefs";
    private static final String KEY_GRAPHICS_QUALITY = "graphics_quality";
    private static final String KEY_CONTROLS_SENSITIVITY = "controls_sensitivity";
    private static final String KEY_SOUND_ENABLED = "sound_enabled";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);

        // Fenêtre plein écran, sans barre de titre, écran allumé
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN
                | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        // Layout racine : SurfaceView (fond) + FlightControlsView (par-dessus)
        rootLayout = new FrameLayout(this);
        rootLayout.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));

        // SurfaceView pour le rendu OpenGL ES
        surfaceView = new SurfaceView(this);
        surfaceView.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        surfaceView.getHolder().addCallback(this);
        surfaceView.setZOrderMediaOverlay(false); // En arrière-plan
        rootLayout.addView(surfaceView);

        // FlightControlsView par-dessus (transparence, touche events)
        controlsView = new FlightControlsView(this);
        controlsView.setLayoutParams(new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        controlsView.setListener(this);
        controlsView.setZOrderMediaOverlay(true); // Au premier plan
        rootLayout.addView(controlsView);

        setContentView(rootLayout);
        enterImmersiveMode();

        // Chemin FG_ROOT
        fgRootPath = DataPreparator.getFgRootPath(this);

        // Préparation asynchrone des données FlightGear
        prepareFlightGearData();

        // Thread de rendu dédié (ne bloque JAMAIS le thread UI)
        renderThread = new HandlerThread("FlightGearRender", android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY);
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());
    }

    /** Prépare les données FlightGear depuis assets/flightgear-data */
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
                // Log seulement, pas d'UI depuis thread background
                android.util.Log.i("FGData", message);
            }

            @Override
            public void onComplete(boolean success, String message) {
                runOnUiThread(() -> {
                    if (success) {
                        onDataReady();
                    } else {
                        showDataError(message);
                    }
                });
            }
        });
    }

    private void onDataReady() {
        dataReady = true;
        android.util.Log.i("MainActivity", "Données FlightGear prêtes: " + fgRootPath);
        // Si la surface est déjà prête, initialiser le moteur
        if (nativeSurfaceReady && !nativeInitialized) {
            initializeNativeEngine();
        }
    }

    private void showDataError(String message) {
        new AlertDialog.Builder(this)
                .setTitle("Erreur données FlightGear")
                .setMessage(message + "\n\nVérifiez que assets/flightgear-data/ contient les fichiers requis.")
                .setPositiveButton("Quitter", (d, w) -> finish())
                .setCancelable(false)
                .show();
    }

    /** Initialise le moteur natif FlightGear (appelé quand surface + données prêtes) */
    private void initializeNativeEngine() {
        if (nativeInitialized || !dataReady || !nativeSurfaceReady) return;

        // Arguments pour fgInitConfig
        // Note: FG_ROOT est passé via variable d'environnement dans le code natif
        boolean ok = nativeInit(fgRootPath, currentAircraft);
        if (ok) {
            nativeInitialized = true;
            startRenderLoop();
            runOnUiThread(() -> Toast.makeText(this,
                    "FlightGear initialisé - Cessna 172P chargé",
                    Toast.LENGTH_SHORT).show());
        } else {
            runOnUiThread(() -> {
                Toast.makeText(this,
                        "Échec initialisation FlightGear (voir logcat)",
                        Toast.LENGTH_LONG).show();
            });
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        enterImmersiveMode();
        resumeNativeSurfaceIfAvailable();
    }

    @Override
    protected void onPause() {
        pauseNativeSurface();
        stopRenderLoop();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        stopRenderLoop();
        nativeShutdown();
        if (renderThread != null) {
            renderThread.quitSafely();
            renderThread = null;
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

    // --- SurfaceHolder.Callback ---

    private void resumeNativeSurfaceIfAvailable() {
        if (surfaceView == null || nativeSurfaceReady) return;

        SurfaceHolder holder = surfaceView.getHolder();
        Surface surface = holder.getSurface();
        if (surface != null && surface.isValid()) {
            startNativeSurface(surface);
            android.graphics.Rect frame = holder.getSurfaceFrame();
            nativeSurfaceChanged(surface, frame.width(), frame.height());
        }
    }

    private void startNativeSurface(Surface surface) {
        if (!nativeSurfaceReady && surface != null && surface.isValid()) {
            nativeSurfaceCreated(surface);
            nativeSurfaceReady = true;
            // Si données prêtes, initialiser le moteur
            if (dataReady && !nativeInitialized) {
                initializeNativeEngine();
            }
        }
    }

    private void pauseNativeSurface() {
        if (nativeSurfaceReady) {
            nativePause();
            nativeSurfaceDestroyed();
            nativeSurfaceReady = false;
        }
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        startNativeSurface(holder.getSurface());
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (nativeSurfaceReady) {
            nativeSurfaceChanged(holder.getSurface(), width, height);
        }
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        pauseNativeSurface();
    }

    // --- Boucle de rendu (thread dédié) ---

    private void startRenderLoop() {
        if (renderRunning) return;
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
            if (!renderRunning) return;

            // Une itération simulation + rendu (~60 FPS cible)
            boolean keepRunning = nativeRunFrame();

            // Centrage progressif du manche si pas touché
            if (controlsView != null) {
                controlsView.centerStick();
            }

            if (keepRunning && renderRunning) {
                // ~16.6 ms = 60 FPS
                renderHandler.postDelayed(this, 16);
            } else {
                renderRunning = false;
            }
        }
    };

    // --- FlightControlsView.ControlsListener ---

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
        // Toggle pause
        if (renderRunning) {
            pauseNativeSurface();
            stopRenderLoop();
            runOnUiThread(() -> Toast.makeText(this, "Simulation en pause", Toast.LENGTH_SHORT).show());
        } else {
            resumeNativeSurfaceIfAvailable();
            if (nativeSurfaceReady && nativeInitialized) {
                startRenderLoop();
                runOnUiThread(() -> Toast.makeText(this, "Simulation reprise", Toast.LENGTH_SHORT).show());
            }
        }
    }

    @Override
    public void onSettingsRequested() {
        showSettingsDialog();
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
        // Mapper qualité -> propriétés FlightGear
        switch (quality) {
            case 0: // Faible
                nativeSetPropertyBool("/sim/rendering/shadows", false);
                nativeSetPropertyBool("/sim/rendering/clouds", false);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 0);
                break;
            case 1: // Moyen
                nativeSetPropertyBool("/sim/rendering/shadows", false);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 1);
                break;
            case 2: // Élevé
                nativeSetPropertyBool("/sim/rendering/shadows", true);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 2);
                break;
            case 3: // Ultra
                nativeSetPropertyBool("/sim/rendering/shadows", true);
                nativeSetPropertyBool("/sim/rendering/clouds", true);
                nativeSetPropertyInt("/sim/rendering/shader-quality", 3);
                break;
        }
    }
}
