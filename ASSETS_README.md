# Structure des assets FlightGear (assets/flightgear-data/)

Ce dossier doit être placé dans `app/src/main/assets/flightgear-data/` avant la compilation.

Au premier lancement, l'application copiera ces données vers l'espace privé :
`/data/data/org.flightgear.android/files/flightgear-data/`

## Arborescence minimale requise pour Cessna 172P

```
flightgear-data/
├── Aircraft/
│   └── c172p/
│       ├── c172p-set.xml           # Configuration principale avion
│       ├── c172p-jsbsim.xml        # Modèle FDM JSBSim
│       ├── c172p.ac                # Modèle 3D (AC3D)
│       ├── c172p.xml               # Définition systèmes/instruments
│       ├── Cockpit/
│       │   ├── panel.xml           # Panneau 2D
│       │   └── instruments/        # Instruments 3D
│       ├── Models/
│       │   └── c172p.xml           # Modèle 3D externe
│       ├── Sounds/                 # Sons moteur, vent, etc.
│       ├── Textures/               # Textures avion
│       └── Systems/                # Systèmes avion
├── Airports/
│   └── apt.dat.gz                  # Données aéroports (minimal: KSFO)
├── Models/
│   └── ...                         # Modèles 3D partagés
├── Textures/
│   └── ...                         # Textures partagées (terrain, ciel, etc.)
├── Shaders/
│   ├── default.vert / .frag        # Shaders de base
│   ├── model.vert / .frag          # Shaders modèles
│   ├── terrain.vert / .frag        # Shaders terrain
│   └── ...                         # Tous les shaders GLSL ES 3.0
├── Fonts/
│   ├── helvetica_medium.txf        # Police OSG Stats
│   ├── DejaVuSans.ttf              # Police UI
│   └── ...
├── Nasal/
│   ├── io.nas                      # I/O Nasal
│   ├── props.nas                   # Property Tree Nasal
│   ├── math.nas                    # Mathématiques
│   ├── gui/                        # Scripts GUI Nasal
│   ├── aircraft/                   # Scripts avion
│   └── ...                         # Core Nasal
├── gui/
│   ├── dialogs/                    # Dialogues PUI
│   ├── widgets/                    # Widgets PUI
│   └── ...
├── Preferences/
│   ├── fgfsrc                      # Préférences par défaut
│   └── ...
├── Astro/
│   ├── stars                       # Catalogue étoiles
│   └── ...
├── Environment/
│   ├── sky_colors.xml              # Couleurs ciel
│   └── ...
├── Time/
│   └── timezone/                   # Fuseaux horaires
├── Translations/
│   ├── default/sys.xml             # Traductions
│   └── ...
└── .prepared                       # Marqueur (créé automatiquement)
```

## Comment obtenir ces données

### Option 1 : Depuis une installation FlightGear desktop
```bash
# Copier depuis une installation FG existante
cp -r /usr/share/flightgear/data/* app/src/main/assets/flightgear-data/
# Ou depuis FG_HOME
cp -r ~/.fgfs/data/* app/src/main/assets/flightgear-data/
```

### Option 2 : Télécharger le tarball de données FlightGear
```bash
wget https://sourceforge.net/projects/flightgear/files/release-2024.2/FlightGear-2024.2.0-data.tar.bz2
tar xjf FlightGear-2024.2.0-data.tar.bz2
mv fgdata/* app/src/main/assets/flightgear-data/
```

### Option 3 : Utiliser git (dépôt fgdata)
```bash
git clone --depth 1 https://github.com/FlightGear/fgdata.git
cp -r fgdata/* app/src/main/assets/flightgear-data/
```

## Taille estimée

- Dataset minimal (C172P seulement) : ~50-100 MB
- Dataset complet : ~1-2 GB

Pour le développement/test, commencez avec le dataset minimal.

## Vérification

Après copie, vérifiez que ces fichiers existent :
- `app/src/main/assets/flightgear-data/Aircraft/c172p/c172p-set.xml`
- `app/src/main/assets/flightgear-data/Nasal/props.nas`
- `app/src/main/assets/flightgear-data/Shaders/default.vert`

L'application affichera un toast "Préparation des données FlightGear" au premier lancement
et copiera automatiquement les assets vers le stockage privé.
