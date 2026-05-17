# MOUFFOUK Yanis - MAJOULI Mohamed

# Documentation Developpeur - CoDec DIF

## Codec d'Images au Format Differentiel

**Projet L3 Informatique - Programmation Avancee**  
**Universite Gustave Eiffel - 2025-2026**

---

## Table des Matieres

1. [Introduction](#1-introduction)
2. [Processus](#2-processus)
3. [Bibliotheque libdif](#3-bibliotheque-libdif)
4. [Application Demo](#4-application-demo)
5. [Algorithme de Compression VLC](#5-algorithme-de-compression-vlc)
6. [Format de Fichier DIF](#6-format-de-fichier-dif)
7. [Systeme de Build](#7-systeme-de-build)
8. [API Publique](#8-api-publique)
9. [Gestion des Erreurs](#9-gestion-des-erreurs)
10. [Systeme de Logging](#10-systeme-de-logging)
11. [Tests et Validation](#11-tests-et-validation)
12. [Bonnes Pratiques](#12-bonnes-pratiques)

---

## 1. Introduction

### 1.1 Presentation du Projet

**CoDec** (Coder/Decoder) est une bibliotheque C et application de demonstration pour l'encodage et le decodage d'images au format **DIF** (Differential Image Format). Le codec implemente un algorithme de compression sans perte perceptible base sur :

- **Encodage differentiel** des valeurs de pixels
- **Codage a longueur variable (VLC)** avec prefixes unaires
- **Quantification adaptative** sur 4 niveaux

### 1.2 Caracteristiques Principales

| Caracteristique | Description |
|-----------------|-------------|
| Langage | C11 (ISO/IEC 9899:2011) |
| Standard POSIX | POSIX.1-2001 |
| Formats supportes | PGM (P5), PPM (P6), DIF + formats ImageMagick |
| Type de compression | Quasi sans perte (~0.2% LSB) |
| Ratio de compression | 40-70% typique |

### 1.3 Objectifs Pedagogiques

- Manipulation avancee de fichiers binaires
- Implementation d'algorithmes de compression
- Conception d'API en C
- Architecture modulaire (bibliotheque + application)
- Documentation et bonnes pratiques

---


## 2. Processus

**Processus d'encodage** :

1. Lecture de l'image PNM (PGM ou PPM)
2. Reduction de precision : division par 2 des valeurs de pixels
3. Calcul des differences entre pixels consecutifs
4. Transformation folding : conversion signe vers non-signe
5. Quantification selon 4 niveaux
6. Encodage VLC avec prefixes
7. Ecriture du fichier DIF

**Processus de decodage** :

1. Lecture du fichier DIF (en-tete + payload)
2. Decodage VLC des valeurs
3. Transformation unfolding : conversion non-signe vers signe
4. Reconstruction des valeurs par addition cumulative
5. Restauration de precision : multiplication par 2
6. Ecriture de l'image PNM

---

## 3. Bibliotheque libdif

### 3.1 Vue d'Ensemble

La bibliotheque `libdif` constitue le coeur du projet. Elle est compilee en deux versions :

| Version | Fichier | Usage |
|---------|---------|-------|
| Dynamique | libdif.so | Liaison a l'execution |
| Statique | libdif.a | Inclusion dans l'executable |

### 3.2 Structures de Donnees

#### 3.2.1 Image

```c
typedef struct {
    uint16_t width;   // Largeur en pixels (1-65535)
    uint16_t height;  // Hauteur en pixels (1-65535)
    uint8_t layers;   // Nombre de canaux (1=gris, 3=RGB)
    uint8_t* data;    // Donnees pixels (row-major, entrelace)
} Image;
```

**Organisation memoire des donnees** :

| Mode | Organisation |
|------|--------------|
| Grayscale (layers=1) | [P0, P1, P2, ..., Pn] |
| RGB (layers=3) | [R0, G0, B0, R1, G1, B1, ..., Rn, Gn, Bn] |

#### 3.2.2 Buffer Dynamique

```c
typedef struct {
    uint8_t* data;    // Donnees du buffer
    size_t size;      // Taille actuelle
    size_t capacity;  // Capacite allouee
} Buffer;
```

#### 3.2.3 Quantificateur VLC

```c
typedef struct {
    uint8_t num_levels;               // Nombre de niveaux (4)
    uint8_t bits[DIF_MAX_LEVELS];     // Bits par niveau
    uint8_t offsets[DIF_MAX_LEVELS];  // Decalages
    uint16_t bounds[DIF_MAX_LEVELS+1];// Bornes d'intervalles
} Quantizer;
```

**Configuration par defaut** :

| Niveau | Intervalle | Bits | Offset | Prefixe | Cout Total |
|--------|------------|------|--------|---------|------------|
| 0 | [0, 2) | 1 | 0 | 0 | 2 bits |
| 1 | [2, 6) | 2 | 2 | 10 | 4 bits |
| 2 | [6, 22) | 4 | 6 | 110 | 7 bits |
| 3 | [22, 256) | 8 | 22 | 111 | 11 bits |

#### 3.2.4 BitWriter / BitReader

```c
typedef struct {
    Buffer* buffer;        // Buffer de sortie
    uint8_t current_byte;  // Octet en construction
    uint8_t bit_pos;       // Position (7=MSB, 0=LSB)
} BitWriter;

typedef struct {
    const uint8_t* data;   // Donnees d'entree
    size_t size;           // Taille totale
    size_t byte_pos;       // Position courante (octet)
    uint8_t bit_pos;       // Position courante (bit)
} BitReader;
```

#### 3.2.5 Statistiques Detaillees

```c
typedef struct {
    // Informations image
    uint32_t width, height;
    uint8_t layers;
    size_t total_pixels, total_values;
    
    // Statistiques de taille
    size_t original_size;
    size_t compressed_size;
    size_t header_size, payload_size;
    float compression_ratio;
    float bits_per_pixel, bits_per_value;
    long space_saved;
    
    // Distribution VLC
    size_t level_counts[DIF_MAX_LEVELS];
    float level_percents[DIF_MAX_LEVELS];
    size_t level_bits[DIF_MAX_LEVELS];
    uint8_t num_levels;
    
    // Histogramme des differences
    size_t diff_histogram[DIF_HISTOGRAM_BINS];
    int16_t min_diff, max_diff;
    float avg_diff, entropy;
    
    // Timing
    double time_total_ms;
    double time_read_ms, time_encode_ms, time_write_ms;
    double throughput_mpps, throughput_mbps;
    
    // Qualite
    int is_lossless;
} DIFStats;
```

### 3.3 Fonctions Internes

#### 3.3.1 Manipulation de Bits

```c
// Creation d'un writer/reader
static BitWriter* bitwriter_create(Buffer* buf);
static BitReader* bitreader_create(const uint8_t* data, size_t size);

// Ecriture/Lecture de bits (MSB first)
static void bitwriter_push(BitWriter* bw, uint32_t value, int num_bits);
static uint32_t bitreader_pull(BitReader* br, int num_bits);
static uint8_t bitreader_pull_bit(BitReader* br);

// Finalisation
static void bitwriter_flush(BitWriter* bw);
static void bitwriter_free(BitWriter* bw);
static void bitreader_free(BitReader* br);
```

#### 3.3.2 Transformation des Valeurs

```c
/**
 * @brief Fold signed to unsigned (x >= 0 : 2x, x < 0 : -2x-1)
 */
static uint8_t fold_value(int16_t x) {
    return (x < 0) ? (uint8_t)(-2 * x - 1) : (uint8_t)(2 * x);
}

/**
 * @brief Unfold unsigned to signed
 */
static int16_t unfold_value(uint8_t y) {
    return (y & 1) ? -((int16_t)(y + 1) / 2) : (int16_t)(y / 2);
}
```

**Table de correspondance (extrait)** :

| Valeur signee | Valeur folded |
|---------------|---------------|
| 0 | 0 |
| +1 | 2 |
| -1 | 1 |
| +2 | 4 |
| -2 | 3 |
| +127 | 254 |
| -127 | 253 |

#### 3.3.3 Encodage/Decodage VLC

```c
/**
 * @brief Trouve le niveau de quantification
 */
static int find_level(uint8_t value, const Quantizer* q);

/**
 * @brief Encode une valeur avec prefixe VLC
 */
static void vlc_encode_value(BitWriter* bw, uint8_t value, const Quantizer* q);

/**
 * @brief Decode une valeur VLC
 */
static uint8_t vlc_decode_value(BitReader* br, const Quantizer* q);
```

---

## 4. Application Demo

### 4.1 Structure du Code

L'application `difcodec` est organisee en deux modules :

| Module | Fichiers | Responsabilite |
|--------|----------|----------------|
| CLI | cli.c, cli.h | Parsing des arguments, aide |
| Main | main.c | Logique metier, conversions |

### 4.2 Options de Ligne de Commande

```c
typedef struct {
    bool help;       // -h, --help
    bool version;    // -V, --version
    int verbose;     // -v N (0-3)
    bool timing;     // -t, --timing
    bool stats;      // -s, --stats
    bool force;      // -f, --force
    char* output;    // -o FILE
    char* viewer;    // -w CMD
    char** files;    // Fichiers d'entree
    int file_count;  // Nombre de fichiers
} Options;
```

**Liste des options disponibles** :

| Option courte | Option longue | Description |
|---------------|---------------|-------------|
| -h | --help | Affiche l'aide et quitte |
| -V | --version | Affiche la version et quitte |
| -v N | --verbose N | Niveau de verbosite (0-3) |
| -t | --timing | Affiche le temps d'execution |
| -s | --stats | Affiche les statistiques detaillees |
| -f | --force | Ecrase les fichiers existants |
| -o FILE | --output FILE | Specifie le fichier de sortie |
| -w CMD | --viewer CMD | Ouvre l'image decodee avec le viewer |

### 4.3 Niveaux de Verbosite

| Niveau | Macro | Description |
|--------|-------|-------------|
| 0 | LOG_ERROR | Erreurs uniquement (defaut) |
| 1 | LOG_INFO | Informations generales |
| 2 | LOG_DEBUG | Details de debogage |
| 3 | LOG_DEBUG | Traces completes |

### 4.4 Comportement Automatique

L'application detecte automatiquement l'operation a effectuer selon l'extension du fichier d'entree :

| Extension d'entree | Operation | Extension de sortie |
|--------------------|-----------|---------------------|
| .dif | Decodage | .pgm (gris) ou .ppm (couleur) |
| .pgm, .ppm, .pnm | Encodage | .dif |
| .png, .jpg, .bmp, etc. | Conversion + Encodage | .dif |

### 4.5 Support des Formats Externes

Pour les formats non-PNM (PNG, JPEG, etc.), l'application utilise des outils externes par ordre de priorite :

1. **ImageMagick** : commande `convert`
2. **NetPBM tools** : commandes `pngtopnm`, `jpegtopnm`, etc.

---

## 5. Algorithme de Compression VLC

### 5.1 Principe General

L'algorithme DIF exploite deux proprietes statistiques des images naturelles :

1. **Correlation spatiale** : Les pixels voisins ont des valeurs similaires
2. **Distribution des differences** : Centree autour de zero

Ces proprietes permettent de representer la plupart des differences avec peu de bits.

### 5.2 Etapes d'Encodage

**Etape 1 : Reduction de precision**

```c
// Diviser par 2 pour reduire la plage [0-255] vers [0-127]
reduced_value = original_value / 2;
```

Note : Cette etape introduit environ 0.2% de perte (LSB), imperceptible visuellement.

**Etape 2 : Calcul des differences**

```c
// Pour chaque pixel (sauf le premier)
diff = current_reduced - previous_reduced;
// diff appartient a [-127, +127]
```

**Etape 3 : Folding (signe vers non-signe)**

```c
// Transformation preservant l'ordre de frequence
folded = fold_value(diff);
// folded appartient a [0, 254]
```

**Etape 4 : Encodage VLC**

```c
// Selection du niveau et encodage
level = find_level(folded, &quantizer);
vlc_encode_value(writer, folded, &quantizer);
```

**Exemple d'encodage** :

| Valeur folded | Niveau | Prefixe | Donnees | Total |
|---------------|--------|---------|---------|-------|
| 0 | 0 | 0 | 0 | 2 bits |
| 1 | 0 | 0 | 1 | 2 bits |
| 3 | 1 | 10 | 01 | 4 bits |
| 10 | 2 | 110 | 0100 | 7 bits |
| 100 | 3 | 111 | 01001110 | 11 bits |

### 5.3 Etapes de Decodage

Le decodage est l'inverse exact de l'encodage :

1. Lire le prefixe VLC pour determiner le niveau
2. Lire les bits de donnees selon le niveau
3. Reconstruire la valeur folded
4. Appliquer unfold_value() pour obtenir la difference signee
5. Ajouter a la valeur precedente
6. Multiplier par 2 pour retrouver la valeur originale

### 5.4 Performance de Compression

| Type d'image | Ratio typique | Cas |
|--------------|---------------|-----|
| Images lisses | 40-50% | Meilleur |
| Photos naturelles | 50-60% | Bon |
| Images detaillees | 60-70% | Moyen |
| Bruit/haute frequence | 100-137% | Pire (expansion) |

---

## 6. Format de Fichier DIF

### 6.1 Structure Generale

Un fichier DIF est compose de trois parties :

1. **En-tete** (11 octets) : Metadonnees de l'image
2. **Premier(s) pixel(s)** (1 ou 3 octets) : Valeur de reference
3. **Payload VLC** (taille variable) : Differences encodees

### 6.2 En-tete (11 octets)

| Offset | Taille | Champ | Description |
|--------|--------|-------|-------------|
| 0 | 2 octets | Magic | 0xD1FF (gris) ou 0xD3FF (RGB) |
| 2 | 2 octets | Width | Largeur (little-endian) |
| 4 | 2 octets | Height | Hauteur (little-endian) |
| 6 | 1 octet | NumLevels | Nombre de niveaux VLC (4) |
| 7 | 4 octets | Bits[4] | Bits par niveau (1, 2, 4, 8) |

### 6.3 Premier(s) Pixel(s)

Stocke directement apres reduction (division par 2) :

| Mode | Taille | Format |
|------|--------|--------|
| Grayscale | 1 octet | [Y/2] |
| RGB | 3 octets | [R/2, G/2, B/2] |

### 6.4 Payload VLC

Flux de bits continu (MSB first) contenant les differences encodees pour tous les pixels restants. Le padding final complete le dernier octet si necessaire.

### 6.5 Nombres Magiques

```c
typedef enum {
    DIF_MAGIC_GRAY = 0xD1FF,  // 'D' + 1 canal + 'FF'
    DIF_MAGIC_RGB  = 0xD3FF   // 'D' + 3 canaux + 'FF'
} DIFMagic;
```

---

## 7. Systeme de Build

### 7.1 Prerequis

| Outil | Version minimale | Usage |
|-------|------------------|-------|
| GCC/Clang | C11 | Compilation |
| GNU Make | 3.81+ | Build system |
| Doxygen | 1.8+ | Documentation (optionnel) |
| ImageMagick | 6+ | Conversion formats (optionnel) |

### 7.2 Commandes Make

**Depuis la racine du projet** :

```bash
make              # Compile tout (lib + demo)
make -j$(nproc)   # Compilation parallele
make clean        # Supprime build/
```

**Depuis libdif/** :

```bash
make              # Compile libdif.so et libdif.a
```

**Depuis demo/** :

```bash
make              # Compile difcodec (necessite libdif)
```


### 7.3 Flags de Compilation

**libdif/Makefile** :

```makefile
CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -fPIC -O2 -DLOG -Iinclude
LDFLAGS := -lm
```

**demo/Makefile** :

```makefile
CC := gcc
CFLAGS := -std=c11 -D_POSIX_C_SOURCE=199309L -D_DEFAULT_SOURCE \
          -Wall -Wextra -O2 -DLOG -Iinclude -I../libdif/include
```

### 7.4 Desactiver le Logging

Pour compiler sans logging (gain de performance) :

```makefile
# Retirer -DLOG des CFLAGS
CFLAGS := -std=c11 -Wall -Wextra -fPIC -O2 -Iinclude
```

---

## 8. API Publique

### 8.1 Fonctions de Conversion

```c
/**
 * @brief Convertit PNM vers DIF
 * @param pnm_path Chemin du fichier PNM source
 * @param dif_path Chemin du fichier DIF destination
 * @return DIF_OK (0) en cas de succes
 */
int pnmtodif(const char* pnm_path, const char* dif_path);

/**
 * @brief Convertit DIF vers PNM
 * @param dif_path Chemin du fichier DIF source
 * @param pnm_path Chemin du fichier PNM destination
 * @return DIF_OK (0) en cas de succes
 */
int diftopnm(const char* dif_path, const char* pnm_path);
```

### 8.2 Gestion des Images

```c
// Creation et liberation
Image* dif_create_image(uint16_t width, uint16_t height, uint8_t layers);
void dif_free_image(Image* img);

// Chargement et sauvegarde PNM
Image* dif_load_pnm(const char* filepath);
int dif_save_pnm(const Image* img, const char* filepath);

// Chargement et sauvegarde DIF
Image* dif_load(const char* filepath);
int dif_save(const Image* img, const char* filepath);
```

### 8.3 Gestion des Buffers

```c
Buffer* dif_create_buffer(size_t capacity);
void dif_free_buffer(Buffer* buf);
```

### 8.4 Configuration

```c
// Quantificateur par defaut (4 niveaux)
Quantizer dif_default_quantizer(void);
```

### 8.5 Statistiques

```c
// Ratio de compression de la derniere operation
float dif_get_compression_ratio(void);

// Statistiques detaillees
const DIFStats* dif_get_stats(void);
void dif_set_stats_enabled(int enable);
void dif_print_stats(const DIFStats* stats, int detailed);
void dif_print_timing(const DIFStats* stats);
```

### 8.6 Exemple d'Utilisation

**Exemple simple (conversion)** :

```c
#include "dif.h"
#include <stdio.h>

int main(void) {
    // Encodage
    if (pnmtodif("input.pgm", "output.dif") != DIF_OK) {
        fprintf(stderr, "Erreur d'encodage\n");
        return 1;
    }
    printf("Ratio: %.1f%%\n", dif_get_compression_ratio());
    
    // Decodage
    if (diftopnm("output.dif", "decoded.pgm") != DIF_OK) {
        fprintf(stderr, "Erreur de decodage\n");
        return 1;
    }
    
    return 0;
}
```

**Exemple avance (gestion manuelle des images)** :

```c
#include "dif.h"

int main(void) {
    // Charger une image
    Image* img = dif_load_pnm("photo.ppm");
    if (!img) return 1;
    
    printf("Image: %dx%d, %d canaux\n", 
           img->width, img->height, img->layers);
    
    // Acces aux pixels
    for (size_t i = 0; i < img->width * img->height * img->layers; i++) {
        // Traitement...
    }
    
    // Sauvegarder en DIF
    dif_save(img, "photo.dif");
    
    // Liberer
    dif_free_image(img);
    return 0;
}
```

---

## 9. Gestion des Erreurs

### 9.1 Codes de Retour libdif

```c
#define DIF_OK       0  // Succes
#define DIF_ERR_FILE 1  // Erreur E/S fichier
#define DIF_ERR_MEM  2  // Erreur allocation memoire
#define DIF_ERR_FMT  3  // Format invalide
#define DIF_ERR_ARG  4  // Argument invalide
```

### 9.2 Codes de Retour CLI

```c
#define CLI_OK          0  // Succes
#define CLI_ERR_ARGS    1  // Arguments invalides
#define CLI_ERR_FILE    2  // Erreur fichier
#define CLI_ERR_CONVERT 3  // Erreur de conversion
#define CLI_ERR_MEMORY  4  // Erreur memoire
```

### 9.3 Bonnes Pratiques

```c
// Toujours verifier les retours
Image* img = dif_load_pnm("test.pgm");
if (!img) {
    // Gerer l'erreur (message deja logue par la lib)
    return 1;
}

int ret = dif_save(img, "output.dif");
if (ret != DIF_OK) {
    fprintf(stderr, "Erreur: code %d\n", ret);
    dif_free_image(img);
    return ret;
}

// Toujours liberer les ressources
dif_free_image(img);
```

---

## 10. Systeme de Logging

### 10.1 Niveaux de Log

```c
typedef enum {
    LOG_DEBUG = 0,  // Messages de debogage
    LOG_INFO  = 1,  // Informations generales
    LOG_WARN  = 2,  // Avertissements
    LOG_ERROR = 3   // Erreurs
} LogLevel;
```

### 10.2 Macros de Logging

```c
// Conditionnellement compilees si -DLOG
log_debug("Valeur: %d", x);
log_info("Fichier charge: %s", path);
log_warn("Valeur inattendue: %d", val);
log_error("Impossible d'ouvrir: %s", path);
```

### 10.3 Configuration Runtime

```c
// Definir le niveau minimum affiche
log_set_level(LOG_DEBUG);  // Affiche tout
log_set_level(LOG_WARN);   // Seulement WARN et ERROR
```

### 10.4 Sortie

Les logs sont envoyes vers `stderr` avec coloration ANSI :

| Niveau | Couleur | Format |
|--------|---------|--------|
| DEBUG | Cyan | [DEBUG] message |
| INFO | Vert | [INFO] message |
| WARN | Jaune | [WARN] message |
| ERROR | Rouge | [ERROR] message |

---

## 11. Tests et Validation

### 11.1 Images de Test

Le repertoire `images/` contient des images de test variees :

| Fichier | Type | Description |
|---------|------|-------------|
| test.ppm | RGB | Image de test basique |
| test.dif | DIF | Version compressee |
| 8K-Shangai.* | Large | Test haute resolution |
| arbre.dif | Nature | Scene naturelle |
| architest.*.dif | Architecture | Tests gradues |

### 11.2 Validation Manuelle

```bash
# Encoder une image
./run.sh -v 2 -s images/test.ppm

# Verifier le resultat
./run.sh -v 2 -s images/test.dif

# Comparer les fichiers (visuellement)
./run.sh -w feh images/test.dif
```

### 11.3 Test de Non-Regression

```bash
# Cycle encode-decode
./run.sh image.pgm              # produit image.dif
./run.sh image.dif              # produit image.pgm (ecrase)
diff image.pgm image_original.pgm  # Verifier la difference LSB
```

### 11.4 Test de Performance

```bash
# Avec timing detaille
./run.sh -t -s images/8K-Shangai.pgm
```

Exemple de sortie :
```
Timing: 123.45 ms total (read: 10.2, encode: 100.3, write: 12.9)
Throughput: 265.4 Mpx/s, 530.8 MB/s
```

---

## 12. Bonnes Pratiques

### 12.1 Style de Code

Le projet suit un style coherent :

| Element | Convention |
|---------|------------|
| Indentation | 4 espaces |
| Accolades | Style Allman |
| Nommage fonctions/variables | snake_case |
| Constantes | UPPER_SNAKE_CASE |
| Prefixe API publique | dif_ |
| Prefixe variables globales | g_ |
| Fonctions internes | static, sans prefixe |

### 12.2 Documentation

- Commentaires Doxygen pour toutes les fonctions publiques
- Commentaires explicatifs pour les algorithmes complexes
- README.md a jour

### 12.3 Gestion Memoire

```c
// Pattern d'allocation/liberation
Image* img = dif_create_image(w, h, layers);
if (!img) {
    // Erreur deja loguee
    return NULL;
}
// ... utilisation ...
dif_free_image(img);  // NULL-safe
```

### 12.4 Securite

- Validation de tous les arguments d'entree
- Verification des limites de fichiers
- Pas de buffer overflow (calculs de taille verifies)

### 12.5 Portabilite

- Code C11 standard
- Dependances POSIX minimales (clock_gettime)
- Pas d'extensions specifiques au compilateur

---

## Annexes

### A. References

- Portable Anymap Format : https://en.wikipedia.org/wiki/Netpbm
- Variable-length code : https://en.wikipedia.org/wiki/Variable-length_code
- Differential coding : https://en.wikipedia.org/wiki/Differential_coding

### B. Historique des Versions

| Version | Date | Description |
|---------|------|-------------|
| 1.0.0 | Janvier 2026 | Version initiale |

