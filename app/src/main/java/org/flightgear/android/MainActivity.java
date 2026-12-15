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
 * Architecture (NOUVELLE - EGL thread-safe) :
 * - Thread UI : SurfaceView, FlightControlsView, cycle de vie Android
 * - Thread Render (HandlerThread) : Boucle simulation + rendu (nativeRunFrame)
 *   Ce thread EST le propriétaire unique du contexte EGL via EGLManager.
 * - Thread Data (background) : Préparation FG_ROOT depuis assets
 *
 * Cycle de vie surface (corrigé) :
 *   surfaceCreated  -> nativeCreateSurface (bloque jusqu'à création EGL sur thread rendu)
 *   surfaceChanged  -> nativeResizeSurface
 *   surfaceDestroyed -> nativeDestroySurface (bloque jusqu'à destruction EGL sur thread rendu)
 *
 * Cycle de vie activité :
 *   onResume    -> nativeResume (si surface existe)
 *   onPause     -> nativePause
 *   onDestroy   -> nativeShutdown + arrêt thread rendu
 */
public class MainActivity extends Activity implements
        FlightControlsView.ControlsListener,
        SurfaceHolder.Callback {

    static {
        System.loadLibrary("flightgear_android");
    }

    // --- JNI Natives (NOUVELLE API) ---
    private static native boolean nativeInit(String fgRoot, String aircraft);
    private static native boolean nativeCreateSurface(Surface surface);      // Bloquant
    private static native void nativeResizeSurface(int width, int height);
    private static native void nativeDestroySurface();                       // Bloquant
    private static native boolean nativeRunFrame();
    private static native void nativeSetPropertyFloat(String path, double value);
    private static native void nativeSetPropertyBool(String path, boolean value);
    private static native void nativeSetPropertyInt(String path, int value);
    private static native void nativePause();
    private static native void nativeResume();
    private static native void nativeShutdown();

    // --- Mode Prototype (tests graphiques) ---
    private static native void nativeSetPrototypeMode(int mode);
    private static native int nativeGetPrototypeMode();

    // Modes: 0=NONE, 1=TEST_A_COLOR, 2=TEST_B_OSG_TRIANGLE, 3=TEST_C_OSG_CUBE
    private static final int PROTO_NONE = 0;
    private static final int PROTO_TEST_A_COLOR = 1;
    private static final int PROTO_TEST_B_OSG_TRIANGLE = 2;
    private static final int PROTO_TEST_C_OSG_CUBE = 3;

    // --- Vues ---
    private SurfaceView surfaceView;
    private FlightControlsView controlsView;
    private FrameLayout rootLayout;

    // --- État ---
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
        controlsView.setZOrderMediaOverlay(true);
        rootLayout.addView(controlsView);

        setContentView(rootLayout);
        enterImmersiveMode();

        fgRootPath = DataPreparator.getFgRootPath(this);

        prepareFlightGearData();

        renderThread = new HandlerThread("FlightGearRender", android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY);
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());
    }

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
                        showDataError(message);
                    }
                });
            }
        });
    }

    private void onDataReady() {
        dataReady = true;
        android.util.Log.i("MainActivity", "Données FlightGear prêtes: " + fgRootPath);
        // nativeInit sera appelé quand la surface sera créée
    }

    private void showDataError(String message) {
        new AlertDialog.Builder(this)
                .setTitle("Erreur données FlightGear")
                .setMessage(message + "\n\nVérifiez que assets/flightgear-data/ contient les fichiers requis.")
                .setPositiveButton("Quitter", (d, w) -> finish())
                .setCancelable(false)
                .show();
    }

    @Override
    protected void onResume() {
        super.onResume();
        enterImmersiveMode();
        
        // Reprendre la simulation si surface existe
        if (nativeInitialized) {
            nativeResume();
            startRenderLoop();
        }
    }

    @Override
    protected void onPause() {
        // Pause simulation et arrêt boucle rendu
        if (nativeInitialized) {
            nativePause();
        }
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

    // --- SurfaceHolder.Callback (NOUVEAU FLUX) ---

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        Surface surface = holder.getSurface();
        if (surface == null || !surface.isValid()) {
            return;
        }

        android.util.Log.i("MainActivity", "surfaceCreated -> nativeCreateSurface (bloquant)");

        // nativeInit si pas encore fait
        if (!nativeInitialized) {
            boolean ok = nativeInit(fgRootPath, currentAircraft);
            if (!ok) {
                runOnUiThread(() -> Toast.makeText(this,
                        "Échec initialisation FlightGear", Toast.LENGTH_LONG).show());
                return;
            }
            nativeInitialized = true;
        }

        // Créer la surface EGL (bloque jusqu'à création sur thread rendu)
        boolean ok = nativeCreateSurface(surface);
        if (!ok) {
            runOnUiThread(() -> Toast.makeText(this,
                    "Échec création surface EGL", Toast.LENGTH_LONG).show());
            return;
        }

        // Démarrer la boucle de rendu
        startRenderLoop();

        runOnUiThread(() -> Toast.makeText(this,
                "FlightGear initialisé - Cessna 172P chargé", Toast.LENGTH_SHORT).show());
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (nativeInitialized) {
            nativeResizeSurface(width, height);
        }
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        android.util.Log.i("MainActivity", "surfaceDestroyed -> nativeDestroySurface (bloquant)");
        
        // Arrêter le rendu AVANT de détruire la surface
        stopRenderLoop();
        nativePause();
        
        // Détruire la surface EGL (bloque jusqu'à destruction sur thread rendu)
        nativeDestroySurface();
    }

    // --- Boucle de rendu (thread dédié, propriétaire du contexte EGL) ---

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

            boolean keepRunning = nativeRunFrame();

            if (controlsView != null) {
                controlsView.centerStick();
            }

            if (keepRunning && renderRunning) {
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
        if (renderRunning) {
            nativePause();
            stopRenderLoop();
            runOnUiThread(() -> Toast.makeText(this, "Simulation en pause", Toast.LENGTH_SHORT).show());
        } else {
            if (nativeInitialized) {
                nativeResume();
                startRenderLoop();
                runOnUiThread(() -> Toast.makeText(this, "Simulation reprise", Toast.LENGTH_SHORT).show());
            }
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

    // --- Sélecteur de mode prototype (pour tests graphiques) ---
    private void showPrototypeModeDialog() {
        String[] modes = {
            "NORMAL - FlightGear complet",
            "TEST A - Couleur unie (GLES3)",
            "TEST B - Triangle OSG statique",
            "TEST C - Cube OSG animé"
        };

        int currentMode = nativeGetPrototypeMode();

        new AlertDialog.Builder(this)
                .setTitle("Mode Prototype (Tests Graphiques)")
                .setSingleChoiceItems(modes, currentMode, (dialog, which) -> {
                    nativeSetPrototypeMode(which);
                    String msg = which == 0 ? "Mode FlightGear normal" : "Mode test: " + modes[which];
                    runOnUiThread(() -> Toast.makeText(this, msg, Toast.LENGTH_SHORT).show());
                    dialog.dismiss();
                })
                .setNegativeButton("Annuler", null)
                .show();
    }

    // Méthode appelée depuis FlightControlsView quand on clique sur "RÉGLAGES"
    // Étend le dialog existant pour inclure le mode prototype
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
