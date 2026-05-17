# MOUFFOUK Yanis - MAJOULI Mohamed

# Documentation Utilisateur - CoDec DIF

## Codec d'Images au Format Differentiel

**Projet L3 Informatique - Programmation Avancee**
**Universite Gustave Eiffel - 2025-2026**

Ce document décrit comment utiliser le programme difcodec via sa ligne de commande. Il explique les différentes options disponibles, leur utilisation et les erreurs possibles.

---

## 1. Usage Général


Dans un premier temps il faudra faire un make pour déclencher le Makefile.
Le Makefile générera un dossier "build", auquel on accède en faisant la commande "cd build", puis on se déplace encore dans le dossier "demo" en faisant "cd demo", et dans lequel on exécutera les commandes que l'on présentera par la suite.

---

## 2. Options disponibles


|Option |Description |Exemple |
|-------|------------|--------|
| `-h` ou `--help` | Affiche un guide utilisateur | './difcodec -h' |
| `-V` ou `--version` | Affiche la version | './difcodec --version' |
| `-v level` ou `--verbose level` | Niveau de verbosité (0=errors, 1=info, 2=debug, 3=trace) | './difcodec -v 1 image.ppm' |
| `-t` ou `--timing` | Décomposition détaillée du temps d'éxecution | './difcodec -t image.pgm' |
| `-s` ou `--stats` | Statistiques de compression détaillées | './difcodec -s image.pgm' |
| `-f` ou `--force` | Ecraser un fichier existant | './difcodec -f image.pgm' |
| `-o file` ou `--output file` | Donner un nom choisi au fichier généré | './difcodec image.pgm -o sortie.dif' |
| `-w cmd` ou `--viewer cmd` | Affichage des images décodées | './difcodec -w feh image.dif' |

## 3. Exemples d'utilisations


### 3.1 Compression d'un fichier


Pour compresser simplement un fichier PGM ou PPM vers un fichier DIF :


```bash
./difcodec boat.pgm 
```

### 3.2 Décompression d'un fichier


Pour décompresser simplement un fichier DIF vers un fichier PGM ou PPM :


```bash
./difcodec boat.dif
```

### 3.3 Afficher stats et temps d'éxecution


Une ligne de commande permettant de profiter de la majorité des options à disposition :


```bash
./difcodec -s -t boat.pgm
```

### 3.4 Choix du nom de fichier en sortie


Pour choisir le nom du fichier en sortie :


```bash
./difcodec boat.pgm -o new_boat.dif
```

### 3.5 Utilisation du mode verbosité


Les différents niveau de verbosité s'utilisent de la manière suivante :


```bash
./difcodec -v 2 boat.pgm
```

### 3.6 Affichage des images décodées


Pour afficher une image décodée depuis le terminal :


```bash
./difcodec -w feh boat.dif
```

---

##  4. Notes importantes

. Les fichiers d'entrée doivent respecter le format attendu (PPM ou PGM pour la compression, DIF pour la décompression).

. Pour toute question ou problème, utilisez l'option -h pour afficher l'aide.




