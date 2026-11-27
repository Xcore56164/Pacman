# Projet de SAÉ 1.01 - PACMAN

## Présentation

Ceci est le code source du projet PACMAN de Thomas Mousseau, dans le cadre de la SAÉ 1.01 Implémentation d'un besoin client.

Vous y trouverez les différentes version du code, les commits suivant son développement et la v4 allant au delà du cadre de la SAÉ.

### Le livrable

Le projet est un Pacman en C, jouable dans un terminal Linux (touches `z` `q` `s` `d`). Il est rendu en trois versions successives, chacune dans son fichier :

| Fichier | Contenu |
|---|---|
| `pacman_v1.c` | Chargement et affichage du plateau, entête avec le message `READY`, Pacman qui avance seul et change de direction au clavier, passage par le tunnel, fantômes immobiles (un contact fait perdre la partie). |
| `pacman_v2.c` | Score, gommes, super gommes, entête (score et gommes restantes) et cerise. |
| `pacman_v3.c` | Déplacement des fantômes, détection des collisions par croisement, condition de victoire. C'est la version rendue pour la SAÉ. |
| `pacman_v4.c` | Version hors du cadre de la SAÉ : rapproche le jeu de l'original (voir la [description de la v4](#description-de-la-v4)). |

Le plateau est lu dans `grillePacman.txt` (31 lignes de 28 caractères), qui doit se trouver dans le dossier d'où le jeu est lancé.

### Prises de liberté

Le cahier des charges laissait certains points ouverts. Voici les choix faits pour le rendu final :

- **Fantômes plus lents que Pacman** : ils vont à 7/8 de sa vitesse (ils sautent une itération sur huit).
- **Blinky** poursuit Pacman grâce à la distance réelle dans le labyrinthe (parcours en largeur), pas à la distance à vol d'oiseau. Les autres fantômes se déplacent au hasard.
- **Aucun demi-tour** pour un fantôme, sauf dans un cul-de-sac.
- **Sortie de la boîte** : les fantômes sortent un par un, sans se superposer, et ne peuvent plus y rentrer.
- **Collisions par croisement** : si Pacman et un fantôme échangent leurs cases, c'est une collision.
- **Cerise** : elle apparaît au centre quand 70 puis 170 gommes ont été mangées, et reste 30 itérations.
- **Après une défaite**, le score ne change plus et plus aucune gomme n'est mangée.
- **Bandeau décoratif** au-dessus de l'entête, et couleurs de l'interface.
- **Linux uniquement** : la portabilité Windows a été retirée (le jeu utilise `termios`).

## Sommaire

- [Présentation](#présentation)
  - [Le livrable](#le-livrable)
  - [Prises de liberté](#prises-de-liberté)
- [Description de la v4](#description-de-la-v4)
  - [Compiler et jouer](#compiler-et-jouer)
  - [Interface et couleurs](#interface-et-couleurs)
  - [Taille du terminal et interruption](#taille-du-terminal-et-interruption)
  - [Vitesses](#vitesses)
  - [Vies et score](#vies-et-score)
  - [Super gommes et fantômes mangés](#super-gommes-et-fantômes-mangés)
  - [Phases dispersion / poursuite (en cours)](#phases-dispersion--poursuite-en-cours)
  - [Checklist des implémentations](#checklist-des-implémentations)

## Description de la v4

La v4 est une extension libre du projet, en dehors du cadre de la SAÉ. Elle reprend la v3 et ajoute des éléments du jeu original : interface en couleurs, vies, super gommes, fantômes mangés et moteur de vitesse.

### Compiler et jouer

```sh
gcc -Wall -Wextra -o pacman_v4 pacman_v4.c
./pacman_v4
```

| Touche | Action |
|---|---|
| `z` | haut |
| `q` | gauche |
| `s` | bas |
| `d` | droite |
| `Ctrl+C` | quitter (le terminal est restauré) |

| Symbole | Élément |
|---|---|
| `G` | Pacman |
| `B` `I` `P` `C` | Blinky, Inky, Pinky, Clyde |
| `F` | fantôme effrayé |
| `o` | fantôme mangé (les yeux) |
| `#` | mur |
| `=` | porte de la boîte des fantômes |
| `.` `O` `c` | gomme, super gomme, cerise |

### Interface et couleurs

L'affichage utilise des codes ANSI. Chaque case du plateau occupe deux caractères. L'écran n'est effacé qu'une fois : ensuite le curseur revient en haut à gauche et chaque image est écrite d'un seul bloc dans un tampon, pour supprimer le scintillement.

| Élément | Code ANSI | Rendu |
|---|---|---|
| Murs, bandeau | `\033[94m` | bleu brillant |
| Porte de la boîte | `\033[38;5;217m` | rose pâle |
| Gommes | `\033[37m` | blanc |
| Super gommes | `\033[1;97m` | blanc brillant, gras |
| Cerise, `GAME OVER` | `\033[1;31m` | rouge gras |
| Pacman, titre, `READY`, vies | `\033[1;33m` | jaune gras |
| Entête | `\033[97m` | blanc brillant |
| Blinky | `\033[31m` | rouge |
| Inky | `\033[36m` | cyan |
| Pinky | `\033[95m` | rose |
| Clyde | `\033[38;5;208m` | orange |
| Fantôme effrayé | `\033[94m` | bleu brillant (blanc pendant le clignotement) |
| Fantôme mangé | `\033[97m` | blanc brillant |

L'interface comprend un bandeau avec le titre `P A C M A N`, l'entête (score, gommes restantes, message `READY` ou `GAME OVER`), le plateau, puis les vies restantes.

### Taille du terminal et interruption

- Le jeu demande au terminal de se redimensionner (**40 lignes x 56 colonnes minimum**). Si la taille reste insuffisante après quelques essais, il s'arrête avec un message.
- `Ctrl+C` ou la fermeture du terminal arrête proprement la boucle : l'écho, la lecture du clavier et le curseur sont restaurés.

### Vitesses

Une itération dure 150 ms et correspond à une case pour Pacman. Les vitesses sont exprimées en pourcentage de celle de Pacman, et un personnage accumule sa progression d'une itération à l'autre (une vitesse de 50 donne une case toutes les deux itérations).

| Personnage | Vitesse | Remarque |
|---|---|---|
| Pacman | 100 % | une case par itération |
| Fantôme | 94 % | 75 / 80 de l'original (niveau 1) |
| Fantôme effrayé | 63 % | 50 / 80 de l'original |
| Fantôme mangé (yeux) | 200 % | deux cases par itération |

Les durées sont converties des secondes de l'original en itérations (une seconde de l'original vaut environ 7,6 itérations).

### Vies et score

- Pacman a **2 vies de réserve** (donc 3 essais). Les vies de réserve sont affichées sous le plateau sous la forme de `G`.
- Quand Pacman est touché, tous les personnages reviennent à leur position de départ, le message `READY` s'affiche 3 secondes, puis la partie reprend. Score et gommes mangées sont conservés.
- La partie s'arrête sur `GAME OVER` quand il n'y a plus de vie ou plus de gomme.

| Élément | Points |
|---|---|
| Gomme | 10 |
| Super gomme | 50 |
| Cerise | 100 |
| 1er, 2e, 3e, 4e fantôme mangé (même super gomme) | 200, 400, 800, 1600 |

### Super gommes et fantômes mangés

Quand Pacman mange une super gomme :

1. Tous les fantômes deviennent **effrayés** pendant 45 itérations (environ 6 s). Ceux qui sont sortis de la boîte font demi-tour.
2. Un fantôme effrayé se déplace au hasard, plus lentement, et ne tue plus Pacman. Il apparaît sous la forme d'un `F`, qui **clignote** pendant les 18 dernières itérations.
3. Si Pacman touche un fantôme effrayé, il le mange : le fantôme devient des **yeux** (`o`) qui retournent à la boîte par le plus court chemin à deux cases par itération, y entrent par la porte, puis ressortent normalement.
4. Chaque super gomme remet à zéro la série de 200, 400, 800 et 1600 points.
5. Manger une deuxième super gomme pendant l'effet remet la durée à son maximum. À la fin de l'effet, seuls les fantômes effrayés redeviennent normaux (les yeux ne sont pas concernés).

### Phases dispersion / poursuite (en cours)

Les tables de durée des phases de l'original (niveaux 1, 2 à 4, 5 et plus) et la fonction qui passe d'une phase à l'autre sont écrites, mais elles ne sont pas encore reliées à la boucle de jeu : la v4 actuelle n'alterne pas encore dispersion et poursuite.

### Checklist des implémentations

Ajoutées :

- [x] Refonte graphique : couleurs ANSI, bandeau, entête colorée, porte de la boîte
- [x] Affichage sans scintillement
- [x] Taille minimale du terminal (redimensionnement demandé, refus si trop petit)
- [x] Arrêt propre sur `Ctrl+C`
- [x] Système de vies et remise à zéro après une défaite
- [x] Super gommes : fantômes effrayés, demi-tour, clignotement de fin
- [x] Fantômes mangés : score 200 / 400 / 800 / 1600
- [x] Fantôme mort : retour à la boîte sous forme d'yeux, puis résurrection
- [x] Moteur de vitesse (progression en pourcentage, vitesse selon l'état)

À ajouter :

- [ ] Cible propre à chaque fantôme (Blinky, Pinky, Inky, Clyde)
- [ ] Alternance dispersion / poursuite (tables écrites, à relier à la boucle de jeu)
- [ ] Sortie échelonnée des fantômes de la boîte
- [ ] Niveaux successifs
- [ ] Vie supplémentaire à 10 000 points
