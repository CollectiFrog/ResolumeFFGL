# Texte2Graff : interface de la source FFGL

Version 1 de l'interface, 2026-12-02. À valider sur la maquette :
https://claude.ai/artifact/3wmwk2cPTqHXLic85gRwCc

## Décisions qui fixent l'interface

| Sujet | Décision | Conséquence pour l'interface |
|---|---|---|
| Qui tape | La régie seulement | Pas de modération, pas de file d'attente |
| Entrée du texte | Le champ texte de la source, dans Arena | Un paramètre `Texte` ; le reste du pilotage passe par Arena (MIDI, OSC) |
| Contenu | Un texte court : le nom de l'artiste du collectif | Une ou deux lignes au plus |
| Affichage | Un tag par instance ; 2 ou 3 instances en parallèle au maximum, sur des calques distincts | Chaque instance a sa propre position, sa taille et son angle |
| Effacement | Le tag reste ; on l'enlève depuis Arena (clip, calque, opacité) | Pas de tenue ni d'effacement animé ; un événement `Effacer` suffit |
| Sortie | Tag en couleur sur le mur sombre | Fond transparent (alpha prémultiplié) : les calques s'empilent, le noir n'est pas projeté |
| Lettrage | Moins manuscrit : écriture industrielle ou police de la soirée | Polices mono-trait industrielles et Union Gothic (police de Techno Cambrousse) |
| Rendu | Deux styles : lisible et artistique | Un paramètre `Style` |
| Vitesse | Un seul curseur ; 1× = vitesse d'un graffeur réel, pauses comprises | Un paramètre `Vitesse` ; pas de BPM en V1 |
| Types de graff évolués | Après une V1 simple | Un sélecteur `Type` prévu en V2 (voir plus bas) |

## Paramètres V1

Ordre d'affichage dans Arena. Les noms sont en ASCII, sans accents : il faut d'abord vérifier au jalon 1 qu'Arena 7.23 affiche correctement l'UTF-8 dans un nom de paramètre FFGL. Si c'est le cas, on passe aux noms accentués (`Épaisseur`, `Désordre`…).

Les plages sont celles qu'Arena affiche. En interne, FFGL transmet des flottants 0…1, et la plage affichée se règle côté SDK. Ce mécanisme est à vérifier au jalon 1.

### Texte

| Nom Arena | Type FFGL | Plage | Défaut | Unité | Rôle |
|---|---|---|---|---|---|
| Texte | `FF_TYPE_TEXT` | 40 caractères au plus | `Collecti'FROG` | | Texte à taguer. Une modification validée efface le tag en cours et peint le nouveau texte. Retour à la ligne automatique au-delà d'environ 16 caractères, 2 lignes au plus. |
| Taguer | `FF_TYPE_EVENT` | | | | Efface puis repeint le texte courant depuis le début. Pour une même `Variante`, la forme est la même. |
| Effacer | `FF_TYPE_EVENT` | | | | Vide le mur de cette instance, sans animation. |

### Lettrage

| Nom Arena | Type FFGL | Plage | Défaut | Unité | Rôle |
|---|---|---|---|---|---|
| Police | `FF_TYPE_OPTION` | Industrielle · Union Gothic | Industrielle | | **Industrielle** : Relief SingleLine, sans-serif mono-trait. **Union Gothic** : la police de Techno Cambrousse, tracée sur son squelette. Si son fichier est absent, le plugin se rabat sur Industrielle et le signale dans son log. |
| Style | `FF_TYPE_OPTION` | Lisible · Artistique | Lisible | | **Lisible** : lettres posées sur une ligne, espacement régulier. **Artistique** : tag stylisé. L'attaque est allongée, les lettres sont liées, chevauchées et de tailles variées, et la ligne monte. Le souligné devient une virgule terminée par une flèche. |
| Largeur | `FF_TYPE_STANDARD` | 50 … 200 | 85 | % | Chasse des lettres. Pour Union Gothic, c'est l'axe de largeur de la police variable ; pour les autres polices, une échelle horizontale. |
| Inclinaison | `FF_TYPE_STANDARD` | −10 … +30 | 10 | ° | Penche les lettres vers la droite. |
| Serrage | `FF_TYPE_STANDARD` | −30 … +30 | 0 | % de la hauteur de capitale | Espace entre les lettres ; négatif = lettres qui se touchent. |
| Desordre | `FF_TYPE_STANDARD` | 0 … 100 | 30 | % | Décalage, rotation et taille aléatoires de chaque lettre. |
| Tremble | `FF_TYPE_STANDARD` | 0 … 100 | 25 | % | Ondulation du geste le long du trait. |
| Souligne | `FF_TYPE_BOOLEAN` | off · on | off | | Ajoute un trait final : un souligné en style Lisible, une virgule terminée par une flèche en style Artistique. |
| Variante | `FF_TYPE_INTEGER` | 0 … 99 | 0 | | Graine du hasard de la mise en forme. Une même variante redonne le même tag ; seuls l'overspray et les coulures changent. |

### Placement

| Nom Arena | Type FFGL | Plage | Défaut | Unité | Rôle |
|---|---|---|---|---|---|
| Position X | `FF_TYPE_XPOS` | 0 … 100 | 50 | % de la largeur | Centre du tag. |
| Position Y | `FF_TYPE_YPOS` | 0 … 100 | 45 | % de la hauteur | Centre du tag ; 0 = haut. |
| Taille | `FF_TYPE_STANDARD` | 10 … 100 | 70 | % de la largeur | Largeur maximum du tag. Sa hauteur est limitée à 45 % de l'image. |
| Angle | `FF_TYPE_STANDARD` | −30 … +30 | 0 | ° | Rotation du tag. Les coulures restent verticales, d'où ce paramètre interne plutôt que la rotation d'Arena. |

Position, taille et angle sont internes plutôt que confiés au Transform d'Arena, pour deux raisons. Les coulures restent verticales quel que soit l'angle, et le trait reste net, puisqu'on ne met pas à l'échelle une image déjà peinte.

### Bombe

| Nom Arena | Type FFGL | Plage | Défaut | Unité | Rôle |
|---|---|---|---|---|---|
| Couleur | Groupe couleur (teinte, saturation, luminosité) | | `#F3F0E8` (blanc chaud) | | Couleur de la peinture. Arena doit afficher ce groupe comme un sélecteur de couleur, à vérifier au jalon 1. |
| Epaisseur | `FF_TYPE_STANDARD` | 2 … 30 | 10 | % de la hauteur de capitale | Diamètre du jet. |
| Overspray | `FF_TYPE_STANDARD` | 0 … 100 | 50 | % | Brouillard de gouttelettes autour du trait. |
| Coulures | `FF_TYPE_STANDARD` | 0 … 100 | 40 | % | Fréquence et longueur des coulures. Elles naissent là où la bombe ralentit. |

### Geste

| Nom Arena | Type FFGL | Plage | Défaut | Unité | Rôle |
|---|---|---|---|---|---|
| Vitesse | `FF_TYPE_STANDARD` | 0,25 … 4 | 1 | × | Vitesse du geste, pauses comprises. Échelle logarithmique : 1× au milieu du curseur. À 1×, un nom de 8 lettres se tague en 3 à 4 s environ. |

À 1×, le geste reproduit celui d'un graffeur :
- une pause avant le premier trait, le temps de viser ;
- un trait accéléré au départ, ralenti en fin de trait et dans les virages ;
- un déplacement en l'air entre deux traits, plus long entre deux mots ;
- une légère irrégularité du rythme.

Ces durées sont des constantes internes, toutes mises à l'échelle par `Vitesse`.

## Comportement

- **Quand un réglage s'applique.**
  - Les réglages de **Lettrage** et de **Placement** s'appliquent au **prochain** tag, déclenché par `Taguer` ou par un nouveau `Texte`. Tourner un bouton MIDI pendant le show ne relance donc pas le tag.
  - `Couleur`, `Epaisseur`, `Overspray` et `Coulures` s'appliquent à la peinture déposée ensuite.
  - `Vitesse` agit tout de suite.
- **Fin du tracé.** Le tag reste à l'image et les coulures finissent de couler.
- **Résolution.** Le rendu se fait à la résolution de la composition Arena (1920×1080). La peinture s'accumule dans un tampon persistant.
- **Caractères.** Les accents français, `' & - ! ? .` et les chiffres sont pris en charge. Un caractère absent de la police est remplacé par une espace, et le plugin le signale dans son log.

## Pilotage

| Moyen | Ce qui est pilotable |
|---|---|
| **Arena (souris)** | Tout. `Texte` se tape dans le champ de la source. |
| **MIDI** | Tous les curseurs et les deux événements, par le mapping MIDI d'Arena. Suggestion : `Taguer` et `Effacer` sur des pads, `Vitesse` et `Taille` sur des potentiomètres. |
| **OSC** | Arena expose chaque paramètre à une adresse OSC. L'envoi d'une chaîne au paramètre `Texte` d'un plugin FFGL est à vérifier au jalon 1. |
| **BPM** | Rien en V1. |
| **Plusieurs tags** | 2 ou 3 instances sur des calques distincts, chacune avec son texte, sa position et sa couleur. |

## Polices

| Police | Rendu | Licence | Remarque |
|---|---|---|---|
| Relief SingleLine (isdaT, Toulouse) | Mono-trait natif | SIL OFL 1.1 | Peut être embarquée dans le plugin, avec le fichier `OFL.txt`. |
| Union Gothic (Matthew Hinders-Anderson, wehtt.am) | Squelette calculé depuis les contours, au chargement | CC BY-NC (pas d'usage commercial sans accord écrit) | **Non embarquée.** Le plugin lit le `.ttf` sur le disque de la régie (dossier à définir à l'architecture). Voir la question de licence ci-dessous. |

**À régler avant le 8 janvier.** Union Gothic interdit l'usage commercial sans autorisation écrite de son auteur. Si la presta est payée, il faut savoir si Techno Cambrousse a déjà cet accord, puisque c'est leur police. Sinon, l'auteur propose des exceptions au cas par cas via son formulaire de contact.

## Prévu en V2 (pas dans la V1)

| Nom Arena | Type FFGL | Rôle |
|---|---|---|
| Type | `FF_TYPE_OPTION` : Tag · Throw-up · Piece | **Tag** : le trait seul (V1). **Throw-up** : contour puis remplissage rapide en deux couleurs, avec une pause pour changer de bombe. **Piece** : remplissage, contour, ombre 3D et reflets. Throw-up et Piece utilisent les contours d'une police à contours (Union Gothic). |
| Couleur 2 | Groupe couleur | Contour du throw-up et de la pièce. |
| Couleur 3 | Groupe couleur | Ombre 3D de la pièce. |

Les nouveaux paramètres seront ajoutés à la fin de la liste, pour ne pas casser les compositions Arena déjà enregistrées.

## Propre à la maquette (pas des paramètres)

- **Aperçu projeté sur béton** : simule le rendu sur le mur.
- **Charger Union Gothic** : la maquette ne peut pas lire le disque, il faut lui donner le `.ttf`.
- **Retaguer à chaque réglage** : confort de réglage. Le plugin, lui, attend `Taguer`.
