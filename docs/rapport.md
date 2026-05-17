# Rapport de Projet - CoDec DIF
## Codec d'Images au Format Differentiel
**Année :** 2025–2026

**Mouffouk Yanis**
**Majouli Mohamed**

---

## Partie traitée

Nous avons implémenté l’intégralité du sujet demandé dans le cadre du projet CoDec DIF.  
Le projet comprend à la fois :

- une **bibliothèque partagée `libdif.so`** implémentant :
  - l’encodeur `pnmtodif`
  - le décodeur `diftopnm`
- une **application de démonstration** permettant :
  - la compression d’images PNM (PGM et PPM) vers le format DIF
  - la décompression de fichiers DIF vers le format PNM
  - l’affichage du taux de compression
  - l’utilisation d’options en ligne de commande (`-h`, `-v`, `-t`, choix du visualiseur…)

Toutes les étapes décrites dans le sujet ont été respectées :
- transformation différentielle des pixels
- normalisation des différences (suppression du bit faible + repliement pair/impair)
- quantification selon le quantificateur imposé
- encodage VLC de type pseudo-Huffman
- écriture et lecture du format DIF au bit près (en-tête, premier pixel, buffer compressé)
- décodage symétrique et reconstruction fidèle de l’image.

Les fichiers DIF générés sont entièrement conformes au format spécifié (magic number, tailles, quantificateur, données compressées) et peuvent être décodés sans perte fonctionnelle par notre décodeur.

Le projet est structuré de manière modulaire, avec une séparation claire entre :
- la bibliothèque CoDec,
- la gestion des fichiers,
- le buffer de bits,
- et l’application principale.

---

## Améliorations possibles

Même si le projet est fonctionnel, robuste et conforme aux spécifications, plusieurs axes d’amélioration restent possibles.

En particulier, même si l’application est déjà conviviale, on pourrait améliorer :
- l’interface utilisateur (messages, affichage des statistiques, logs),
- l’intégration de visualiseurs supplémentaires,

---

## Difficultés rencontrées

La principale difficulté a été la **compréhension et l’implémentation du format DIF au bit près**.
La gestion du buffer de bits, des préfixes VLC et des valeurs partielles dans des octets nécessite une grande rigueur pour éviter toute désynchronisation entre l’encodeur et le décodeur.

La **transformation différentielle** et les conversions pair/impair ont également demandé une attention particulière afin de garantir une parfaite réversibilité lors du décodage.

Enfin, le respect strict des spécifications (magic number, structure de l’en-tête, quantificateur, premier pixel séparé, etc.) a demandé de nombreux tests et vérifications, car la moindre erreur rend le fichier DIF illisible.

---

## Conclusion

Ce projet nous a permis de mettre en œuvre un véritable **codec d’images**, combinant traitement du signal, compression, manipulation binaire et architecture logicielle.
De ce fait, nous avons pu développer de nouvelles connaissances et approfondir certaines notions de du langage C telles que :
- la gestion mémoire,
- la manipulation de buffers binaires,
- et la conception de bibliothèques réutilisables.

Le projet était exigeant, mais ayant déjà fais celui de l'année dernière, il s'est avéré plutôt très formateur.
Nous sommes satisfaits du résultat obtenu : un codec fonctionnel, conforme aux spécifications, robuste et accompagné d’une application simple d’utilisation.


