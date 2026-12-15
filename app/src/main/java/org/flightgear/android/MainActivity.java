package org.flightgear.android;

import android.app.Activity;
import android.content.Context;
import android.content.res.AssetManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.Toast;

import java.io.File;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Activite principale de FlightGear Android.
 *
 * Cycle de vie :
 *   onCreate    -> SurfaceView + mode immersif plein ecran
 *   surfaceCreated -> nativeInit (FG_ROOT, avion) + creation contexte EGL
 *   surfaceChanged  -> redimensionnement
 *   surfaceDestroyed -> release surface
 *   onResume    -> demarrage du thread de rendu (simulation + OSG)
 *   onPause     -> arret du thread de rendu
 *   onDestroy   -> arret propre du moteur
 *
 * Les commandes tactiles sont injectes dans la Property Tree via JNI.
 */
public class MainActivity extends Activity implements SurfaceHolder.Callback {
    static {
        System.loadLibrary("flightgear_android");
    }

    // --- Methodes natives (JNI) ---
    private static native boolean nativeInit(String fgRoot, String aircraft);
    private static native void nativeSurfaceCreated(Surface surface);
    private static native void nativeSurfaceChanged(Surface surface, int width, int height);
    private static native void nativeSurfaceDestroyed();
    private static native void nativeStartSimulation();
    private static native void nativePauseSimulation();
    private static native void nativeResumeSimulation();
    private static native void nativeShutdown();
    private static native boolean nativeRunFrame();
    private static native void nativeSetPropertyFloat(String path, double value);
    private static native void nativeSetPropertyBool(String path, boolean value);
    private static native void nativeSetPropertyInt(String path, int value);
    private static native double nativeGetPropertyFloat(String path, double defaultValue);
    private static native boolean nativeGetPropertyBool(String path, boolean defaultValue);
    private static native int nativeGetPropertyInt(String path, int defaultValue);

    private SurfaceView surfaceView;
    private boolean nativeSurfaceReady = false;

    // Thread de rendu dedie (ne bloque jamais le thread UI Android)
    private HandlerThread renderThread;
    private Handler renderHandler;
    private volatile boolean renderRunning = false;

    // Chemins de donnees FlightGear
    private String fgRootPath;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN
                | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        setContentView(surfaceView);
        enterImmersiveMode();

        // Preparer FG_ROOT dans l'espace prive de l'application
        fgRootPath = prepareFgRoot();

        // Demarrer le thread de rendu (attend que la surface soit prete)
        renderThread = new HandlerThread("FlightGearRender");
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());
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
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        stopRenderLoop();
        nativeShutdown();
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
    // Preparation de FG_ROOT : copier les donnees minimales depuis les assets
    // ------------------------------------------------------------------
    private String prepareFgRoot() {
        File dataDir = new File(getFilesDir(), "flightgear-data");
        if (!dataDir.exists()) {
            dataDir.mkdirs();
        }

        // TODO: Copier depuis assets/flightgear-data un ensemble minimal
        // (config, Nasal, modeles C172P, textures, etc.)
        // Pour l'instant, on signale si le repertoire est vide.
        if (dataDir.listFiles() == null || dataDir.listFiles().length == 0) {
            runOnUiThread(() ->
                    Toast.makeText(this, "Donnees FlightGear manquantes - copier assets/flightgear-data",
                            Toast.LENGTH_LONG).show());
        }
        return dataDir.getAbsolutePath();
    }

    // ------------------------------------------------------------------
    // Cycle de vie de la surface
    // ------------------------------------------------------------------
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
            // Initialise FlightGear des la creation de la surface
            nativeInit(fgRootPath, "c172p");
            nativeSurfaceCreated(surface);
            nativeSurfaceReady = true;
        }
    }

    private void pauseNativeSurface() {
        if (nativeSurfaceReady) {
            nativePauseSimulation();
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

    // ------------------------------------------------------------------
    // Boucle de rendu (thread dedie, ne bloque pas le thread UI)
    // ------------------------------------------------------------------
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

            // Une itération simulation + rendu
            boolean keepRunning = nativeRunFrame();

            if (keepRunning && renderRunning) {
                // ~60 FPS cible (16 ms)
                renderHandler.postDelayed(this, 16);
            } else {
                renderRunning = false;
            }
        }
    };

    // ------------------------------------------------------------------
    // Commandes tactiles exposees a la couche UI (appelées par la vue de pilotage)
    // ------------------------------------------------------------------
    public void setControlFloat(String path, double value) {
        nativeSetPropertyFloat(path, value);
    }

    public void setControlBool(String path, boolean value) {
        nativeSetPropertyBool(path, value);
    }

    public void setControlInt(String path, int value) {
        nativeSetPropertyInt(path, value);
    }

    public double getControlFloat(String path, double defaultValue) {
        return nativeGetPropertyFloat(path, defaultValue);
    }

    public boolean getControlBool(String path, boolean defaultValue) {
        return nativeGetPropertyBool(path, defaultValue);
    }

    public int getControlInt(String path, int defaultValue) {
        return nativeGetPropertyInt(path, defaultValue);
    }
}
