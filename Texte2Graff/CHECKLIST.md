# Texte2Graff : validation dans Arena

À dérouler sur le PC de régie (Arena 7.23, Windows), d'abord pour la V1, puis à nouveau avant le 8 janvier 2027.

## Installation

1. Fermer Arena.
2. `Texte2Graff\tools\build.cmd`, puis `Texte2Graff\tools\install.cmd`. La DLL et `union_gothic-variable.ttf` sont copiées dans `Documents\Resolume Arena\Extra Effects`.
3. Relancer Arena. Dans l'onglet **Sources**, la source **Texte2Graff** doit apparaître.
4. Glisser la source dans un clip et le lancer.

## Mode démo (hors soirée)

Taper `#demo` dans le champ **Texte** : la source enchaîne des noms d'exemple (accents, deux lignes, ponctuation), avec une variante différente à chaque fois. Retaper un vrai nom pour sortir du mode démo.

## Vérifications V1

| # | Vérification | Attendu | OK ? |
|---|---|---|---|
| 1 | Chargement | La source apparaît, le clip se lance sans erreur dans le log d'Arena | |
| 2 | Premier tag | « Collecti'FROG » se peint, blanc chaud, sur fond transparent | |
| 3 | Rythme | À Vitesse 1, un nom de 8 lettres prend environ 15 s, avec des pauses entre lettres et entre mots | |
| 4 | Noms des paramètres | Groupes Lettrage, Placement, Bombe, Geste ; plages affichées comme dans INTERFACE.md (Largeur 50…200, Vitesse 0,25…4…) | |
| 5 | Couleur | Arena montre un sélecteur de couleur ; changer la couleur recolore tout le tag immédiatement | |
| 6 | Texte | Modifier le champ Texte relance un tag avec le nouveau nom ; accents (é, è, à, ç) corrects | |
| 7 | Réglages en direct | Bouger Taille, Position, Angle, Style, Largeur : le tag se redessine à la même progression, environ 5 fois par seconde pendant qu'on tourne le bouton | |
| 8 | Taguer / Effacer | Taguer repart de zéro ; Effacer vide le mur | |
| 9 | Relance du clip | Arrêter puis relancer le clip repart de zéro | |
| 10 | Union Gothic | Police = Union Gothic donne la police de la soirée ; sans le fichier, rendu en Industrielle et message dans le log | |
| 11 | Bords du tag | Sur un calque au-dessus d'une image claire : pas de liseré sombre ni de halo trop clair autour du trait. Si les bords sont sales, signaler « alpha » : c'est un réglage à inverser dans le plugin | |
| 12 | Plusieurs instances | 3 clips Texte2Graff sur 3 calques, textes et positions différents, en même temps : fluide | |
| 13 | MIDI | Taguer sur un pad, Vitesse sur un potard : répond | |
| 14 | OSC | Envoyer une chaîne au paramètre Texte par OSC : le tag change (à vérifier : Arena accepte-t-il le texte en OSC ?) | |
| 15 | Résolution | Composition en 1920×1080 : trait net ; changer la résolution de la composition ne plante pas | |

## Avant le 8 janvier

| # | Vérification | Attendu | OK ? |
|---|---|---|---|
| 16 | Endurance | Une composition avec 3 instances tourne 6 h (mode démo) sans fuite mémoire visible dans le gestionnaire des tâches ni baisse d'images/s | |
| 17 | Projecteur | Sur le Vivitek, sur le mur de l'Ubu : couleur, épaisseur et coulures lisibles à distance | |
| 18 | Noms de la soirée | Taper chaque nom d'artiste de la line-up, vérifier le rendu et la durée | |
| 19 | Sauvegarde | Enregistrer la composition, la rouvrir : réglages et texte conservés | |
