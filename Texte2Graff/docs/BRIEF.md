# Brief : source FFGL « tag en direct » pour Resolume Arena

Brief initial, tel que fourni au démarrage du projet (2026-12-02).

## Contexte

- Vidéo pour le Collecti'FROG, collectif d'arts vivants de Rennes.
- Presta à l'Ubu (Rennes), nuit du vendredi 8 janvier 2027, de 0 h à 6 h, soirée Techno Cambrousse. Scénographie de style industriel.
- Fond de scène : mur en styrodur peint façon béton banché, mappé par un vidéoprojecteur à ultra-courte focale (Vivitek DH765Z-UST, 1920×1080) accroché au plafond. Image d'environ 3,70 × 2,08 m (16:9).
- Idées de mapping de l'équipe : « tag en direct », storytelling, mur qui s'effondre, ombre Kinect façon graff. Ce projet couvre le **tag en direct** et le **storytelling**.
- Logiciel : Resolume Arena **7.23**. OS de la machine de régie : à compléter.

## Le besoin

- À partir d'un texte, produire une animation de graff / tag : le texte se peint **progressivement** sur le mur, comme tracé à la bombe.
- Deux sources de texte : une liste de textes préparés, et des messages tapés en direct.
- Lecture finale dans Arena, idéalement comme source native : d'où le FFGL.
- Priorité : qualité du résultat à l'image, avant la facilité de mise en place.
- Échéance : prêt et testé dans Arena avant le 8 janvier 2027.

## Contraintes

- Un vidéoprojecteur n'ajoute que de la lumière : un tag « sombre » n'est possible qu'en éclairant tout le mur sauf le tag.
- Show de 6 h en live : la stabilité compte autant que le rendu.
- Le plugin doit se charger et tourner dans Arena 7.23 sur la machine de régie.

## Non décidé

- Messages live : qui tape (équipe ou public, avec modération), et par quel chemin le texte arrive dans Arena.
- Style des lettres : cursive, capitales, alphabet dessiné par un graffeur…
- Affichage : un tag à la fois ou accumulation, et l'effacement.
- Réalisme de la bombe : halo, grain, coulures, vitesse du geste…
- Technique : du texte aux tracés, et leur rendu.

## Maquette

Artefact claude.ai « Maquette tag en direct » (slug `17d82375-ce48-43c6-b76c-1ae86c0d9a29`) : référence visuelle et point de départ de l'interface, pas une spécification technique. Ses réglages sont des candidats paramètres ; ses choix internes (Hershey, canvas 2D, tampons, aperçu béton) sont à remettre en question.

## Démarche

1. Comprendre : résumer la maquette, poser les questions ouvertes, attendre les réponses.
2. Définir l'interface : `INTERFACE.md` (paramètres, types FFGL, plages, défauts, groupes, pilotage OSC/MIDI/BPM) et une version de l'artefact dont le panneau reflète exactement ces paramètres.
3. Proposer 2 ou 3 architectures, recommander, attendre le feu vert.
4. Développer par jalons testables dans Arena 7.23.

## Repères techniques à vérifier

- SDK `github.com/resolume/ffgl` (BSD-3), FFGL 2.2 ; plugin `Gradients` comme modèle de source.
- Plugins 64 bits pour Resolume ≥ 7.0.3 ; projets VS, Xcode et `CMakeLists.txt`.
- Arena natif Apple Silicon depuis 7.11 : sur Mac, binaire universel.
- Paramètre texte `FF_TYPE_TEXT` (exemple `Events`).
- Paramètres texte pilotables en OSC et via l'API REST d'Arena (`PUT /api/v1/composition/layers/<n>/clips/<m>`) : à vérifier pour un plugin FFGL.

## Livrables

- `INTERFACE.md` et l'artefact de la maquette à jour.
- `ARCHITECTURE.md`.
- Le code du plugin (CMake), avec les instructions d'installation dans Arena.
- Un mode de test hors soirée et une checklist de validation avant le 8 janvier.
