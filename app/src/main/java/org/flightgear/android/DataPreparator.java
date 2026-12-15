package org.flightgear.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Préparation des données FlightGear (FG_ROOT) dans l'espace privé de l'application.
 *
 * Copie depuis assets/flightgear-data vers getFilesDir()/flightgear-data au premier lancement.
 * Structure attendue dans assets/flightgear-data/ :
 *   Aircraft/c172p/          - Modèle Cessna 172P (XML, FDM JSBSim, modèles 3D, textures)
 *   Airports/                - Données aéroports minimales
 *   Models/                  - Modèles 3D partagés
 *   Textures/                - Textures partagées
 *   Shaders/                 - Shaders GLSL ES
 *   Fonts/                   - Polices
 *   Preferences/             - Préférences par défaut
 *   Nasal/                   - Scripts Nasal core
 *   gui/                     - Interface PUI
 *   Astro/                   - Ciel, étoiles
 *   Environment/             - Environnement
 *   Time/                    - Temps
 *   Translations/            - Traductions
 *
 * NOTE : Pour un premier test, seul Aircraft/c172p/ et les dossiers core sont indispensables.
 */
public class DataPreparator {
    private static final String TAG = "FGDataPreparator";
    private static final String FG_DATA_DIR = "flightgear-data";
    private static final String ASSETS_SOURCE = "flightgear-data";

    // Fichiers/dossiers minimaux requis pour le C172P
    private static final String[] REQUIRED_PATHS = {
            "Aircraft/c172p",
            "Nasal",
            "gui",
            "Fonts",
            "Shaders",
            "Preferences",
            "Models",
            "Textures",
            "Airports",
            "Astro",
            "Environment",
            "Time",
            "Translations"
    };

    public interface ProgressListener {
        void onProgress(String message, int current, int total);
        void onComplete(boolean success, String message);
    }

    /**
     * Prépare FG_ROOT de manière asynchrone.
     * Doit être appelé depuis un thread de fond (pas le thread UI).
     */
    public static void prepareAsync(Context context, ProgressListener listener) {
        new Thread(() -> {
            try {
                boolean success = prepare(context, listener);
                if (listener != null) {
                    listener.onComplete(success, success ? "Données FlightGear prêtes" : "Échec de la préparation");
                }
            } catch (Exception e) {
                Log.e(TAG, "Erreur préparation données", e);
                if (listener != null) {
                    listener.onComplete(false, "Erreur: " + e.getMessage());
                }
            }
        }).start();
    }

    /**
     * Prépare FG_ROOT de manière synchrone (bloquant).
     * Retourne le chemin vers FG_ROOT si succès, null sinon.
     */
    public static String prepareSync(Context context) {
        try {
            return prepare(context, null) ? getFgRootPath(context) : null;
        } catch (Exception e) {
            Log.e(TAG, "Erreur préparation synchrone", e);
            return null;
        }
    }

    private static boolean prepare(Context context, ProgressListener listener) throws IOException {
        File targetDir = new File(context.getFilesDir(), FG_DATA_DIR);
        AssetManager assets = context.getAssets();

        // Vérifier si déjà préparé (fichier marqueur + données réellement présentes)
        File marker = new File(targetDir, ".prepared");
        File aircraftSet = new File(targetDir, "Aircraft/c172p/c172p-set.xml");
        if (marker.exists() && targetDir.exists() && targetDir.isDirectory()
                && aircraftSet.isFile()) {
            Log.i(TAG, "FG_ROOT déjà préparé: " + targetDir.getAbsolutePath());
            return true;
        }
        if (marker.exists() && !aircraftSet.isFile()) {
            // Marqueur obsolète (ancienne version qui annonçait un faux succès).
            Log.w(TAG, "Marqueur .prepared obsolète, nouvelle préparation");
            //noinspection ResultOfMethodCallIgnored
            marker.delete();
        }

        Log.i(TAG, "Préparation FG_ROOT dans: " + targetDir.getAbsolutePath());
        targetDir.mkdirs();

        // Refuser explicitement un APK sans données embarquées : auparavant le
        // marqueur .prepared était écrit même si assets/flightgear-data était
        // absent, ce qui annonçait un faux succès (défaut D15 du rapport).
        String[] rootEntries = assets.list(ASSETS_SOURCE);
        if (rootEntries == null || rootEntries.length == 0) {
            Log.e(TAG, "assets/" + ASSETS_SOURCE + " est absent ou vide");
            return false;
        }

        int total = REQUIRED_PATHS.length;
        int current = 0;

        for (String relPath : REQUIRED_PATHS) {
            current++;
            final int cur = current;
            final String path = relPath;
            if (listener != null) {
                // On ne peut pas appeler le listener depuis un thread non-UI sans Handler
                // Ici on log juste
                Log.i(TAG, "Copie [" + cur + "/" + total + "]: " + path);
            }
            copyAssetDir(assets, ASSETS_SOURCE + "/" + path, new File(targetDir, path).getAbsolutePath());
        }

        // Validation réelle avant d'écrire le marqueur.
        if (!aircraftSet.isFile()) {
            Log.e(TAG, "Données incomplètes: " + aircraftSet.getAbsolutePath() + " absent");
            return false;
        }

        // Créer fichier marqueur
        try (FileOutputStream fos = new FileOutputStream(marker)) {
            fos.write("1".getBytes());
        }

        Log.i(TAG, "FG_ROOT préparé avec succès");
        return true;
    }

    /**
     * Copie récursive d'un dossier depuis les assets vers le système de fichiers.
     * Les assets Android sont en lecture seule, donc on copie fichier par fichier.
     */
    private static void copyAssetDir(AssetManager assets, String srcPath, String dstPath) throws IOException {
        File dstDir = new File(dstPath);
        dstDir.mkdirs();

        String[] entries = assets.list(srcPath);
        if (entries == null || entries.length == 0) {
            // Peut-être un fichier unique ? Essayer d'ouvrir comme fichier
            try (InputStream is = assets.open(srcPath)) {
                File dstFile = new File(dstPath);
                copyStream(is, dstFile);
                return;
            } catch (IOException ignored) {
                // Pas un fichier non plus, dossier vide
                return;
            }
        }

        for (String entry : entries) {
            String srcEntry = srcPath + "/" + entry;
            String dstEntry = dstPath + "/" + entry;

            // Vérifier si c'est un dossier (list ne lance pas d'exception sur dossier)
            String[] subEntries = assets.list(srcEntry);
            if (subEntries != null && subEntries.length > 0) {
                // C'est un dossier
                copyAssetDir(assets, srcEntry, dstEntry);
            } else {
                // C'est un fichier
                try (InputStream is = assets.open(srcEntry)) {
                    File dstFile = new File(dstEntry);
                    copyStream(is, dstFile);
                } catch (IOException e) {
                    Log.w(TAG, "Impossible de copier: " + srcEntry + " - " + e.getMessage());
                }
            }
        }
    }

    private static void copyStream(InputStream is, File dst) throws IOException {
        dst.getParentFile().mkdirs();
        try (OutputStream os = new FileOutputStream(dst)) {
            byte[] buffer = new byte[8192];
            int len;
            while ((len = is.read(buffer)) > 0) {
                os.write(buffer, 0, len);
            }
            os.flush();
        }
    }

    public static String getFgRootPath(Context context) {
        return new File(context.getFilesDir(), FG_DATA_DIR).getAbsolutePath();
    }

    /**
     * Vérifie si les données minimales sont présentes.
     */
    public static boolean isDataReady(Context context) {
        File fgRoot = new File(context.getFilesDir(), FG_DATA_DIR);
        File marker = new File(fgRoot, ".prepared");
        File c172p = new File(fgRoot, "Aircraft/c172p/c172p-set.xml");
        return marker.exists() && c172p.exists();
    }
}
