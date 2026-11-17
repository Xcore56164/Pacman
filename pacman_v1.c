/**
 * @file pacman_v1.c
 * @brief SAE S1.01 - Pacman, version 1
 *
 * Contenu de la version 1 :
 *  - chargement et affichage du plateau (+ entête avec le message READY)
 *  - Pacman se déplace seul vers la gauche, le joueur change sa direction (z q s d)
 *  - passage par le tunnel
 *  - les fantômes sont immobiles ; si Pacman en touche un, la partie est perdue
 *  (pas encore de score, de gommes mangées ni de cerises)
 */
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#endif

/* ---------- Constantes ---------- */
#define NB_LIGNES    31
#define NB_COLONNES  28
#define FICHIER_PLATEAU "grillePacman.txt"

#define MUR      '#'
#define VIDE     ' '
#define PACMAN   'G'
#define BLINKY   'B'
#define INKY     'I'
#define PINKY    'P'
#define CLYDE    'C'

#define PAUSE_MS 200   /* durée d'une itération en millisecondes */

/* ---------- Types ---------- */
typedef char t_plateau[NB_LIGNES][NB_COLONNES];

/* ---------- Fonctions système (portables Linux / Windows) ---------- */

/** @brief Fait une pause de nbMs millisecondes. */
void pause_ms(int nbMs){
#ifdef _WIN32
    Sleep(nbMs);
#else
    usleep(nbMs * 1000);
#endif
}

/** @brief Retourne 1 si une touche a été frappée, 0 sinon. */
int toucheFrappee(void){
#ifdef _WIN32
    return _kbhit();
#else
    struct termios ancien, nouveau;
    int ch, ancienFlags;

    tcgetattr(STDIN_FILENO, &ancien);
    nouveau = ancien;
    nouveau.c_lflag &= ~(ICANON | ECHO);          /* pas d'attente d'Entrée, pas d'écho */
    tcsetattr(STDIN_FILENO, TCSANOW, &nouveau);
    ancienFlags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, ancienFlags | O_NONBLOCK);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &ancien);
    fcntl(STDIN_FILENO, F_SETFL, ancienFlags);
    if (ch != EOF){
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
#endif
}

/** @brief Lit la touche frappée (à appeler seulement si toucheFrappee() vaut 1). */
char lireTouche(void){
#ifdef _WIN32
    return (char)_getch();
#else
    return (char)getchar();
#endif
}

/** @brief Efface l'écran et replace le curseur en haut à gauche. */
void effacerEcran(void){
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

/* ---------- Plateau ---------- */

/**
 * @brief Charge le plateau depuis un fichier texte (31 lignes de 28 caractères).
 * @param plateau [out] tableau à remplir
 * @param fichier nom du fichier
 */
void chargerPlateau(t_plateau plateau, char fichier[]){
    FILE *f = fopen(fichier, "r");
    char c;

    if (f == NULL){
        printf("Erreur : impossible d'ouvrir %s\n", fichier);
        exit(EXIT_FAILURE);
    }
    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            plateau[lig][col] = (char)fgetc(f);
        }
        /* on saute la fin de ligne (\n ou \r\n) */
        c = (char)fgetc(f);
        if (c == '\r'){
            fgetc(f);
        }
    }
    fclose(f);
}

/**
 * @brief Affiche l'entête puis le plateau avec les 5 personnages.
 * @param plateau le plateau (murs, gommes)
 * @param message message de l'entête (READY, GAME OVER ou "")
 * @param ligPac, colPac position de Pacman
 * @param ligB, colB position de Blinky (idem pour Inky, Pinky, Clyde)
 */
void afficher(t_plateau plateau, char message[],
              int ligPac, int colPac,
              int ligB, int colB, int ligI, int colI,
              int ligP, int colP, int ligC, int colC){
    effacerEcran();
    printf("%s\n\n", message);

    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            if (lig == ligPac && col == colPac){
                printf("%c", PACMAN);
            } else if (lig == ligB && col == colB){
                printf("%c", BLINKY);
            } else if (lig == ligI && col == colI){
                printf("%c", INKY);
            } else if (lig == ligP && col == colP){
                printf("%c", PINKY);
            } else if (lig == ligC && col == colC){
                printf("%c", CLYDE);
            } else {
                printf("%c", plateau[lig][col]);
            }
        }
        printf("\n");
    }
    fflush(stdout);
}

/* ---------- Déplacements ---------- */

/**
 * @brief Calcule la case voisine de (lig, col) dans la direction dir.
 *        Gère le tunnel : sortir à droite ramène à gauche et inversement.
 * @param dir 'z' haut, 'q' gauche, 's' bas, 'd' droite
 */
void caseVoisine(int lig, int col, char dir, int *nouvLig, int *nouvCol){
    *nouvLig = lig;
    *nouvCol = col;
    if (dir == 'z'){
        *nouvLig = lig - 1;
    } else if (dir == 's'){
        *nouvLig = lig + 1;
    } else if (dir == 'q'){
        *nouvCol = (col - 1 + NB_COLONNES) % NB_COLONNES;
    } else if (dir == 'd'){
        *nouvCol = (col + 1) % NB_COLONNES;
    }
}

/** @brief Retourne 1 si Pacman peut aller sur cette case (pas un mur). */
int estLibre(t_plateau plateau, int lig, int col){
    return plateau[lig][col] != MUR;
}

/**
 * @brief Déplace Pacman d'une case.
 *        On essaie d'abord la direction demandée par le joueur ; si elle est
 *        bloquée, Pacman continue dans sa direction actuelle (s'il peut).
 */
void deplacerPacman(t_plateau plateau, int *lig, int *col,
                    char *dirActuelle, char dirDemandee){
    int l, c;

    caseVoisine(*lig, *col, dirDemandee, &l, &c);
    if (estLibre(plateau, l, c)){
        *dirActuelle = dirDemandee;
    }
    caseVoisine(*lig, *col, *dirActuelle, &l, &c);
    if (estLibre(plateau, l, c)){
        *lig = l;
        *col = c;
    }
}

/* ---------- Programme principal ---------- */
int main(void){
    t_plateau plateau;
    /* positions initiales (lignes/colonnes comptées à partir de 0) */
    int ligPac = 23, colPac = 13;
    int ligB = 11, colB = 13;
    int ligI = 14, colI = 11;
    int ligP = 14, colP = 13;
    int ligC = 14, colC = 15;
    char dirActuelle = 'q';   /* Pacman part vers la gauche */
    char dirDemandee = 'q';
    int partieFinie = 0;

    chargerPlateau(plateau, FICHIER_PLATEAU);

    /* Écran de départ */
    afficher(plateau, "READY", ligPac, colPac, ligB, colB, ligI, colI, ligP, colP, ligC, colC);
    pause_ms(3000);

    /* Boucle de jeu : une itération = une case de déplacement */
    while (!partieFinie){
        /* 1. lecture des touches (sans bloquer) */
        while (toucheFrappee()){
            char t = lireTouche();
            if (t == 'z' || t == 'q' || t == 's' || t == 'd'){
                dirDemandee = t;
            }
        }

        /* 2. déplacement de Pacman */
        deplacerPacman(plateau, &ligPac, &colPac, &dirActuelle, dirDemandee);

        /* 3. collision avec un fantôme (immobile dans cette version) */
        if ((ligPac == ligB && colPac == colB) || (ligPac == ligI && colPac == colI) ||
            (ligPac == ligP && colPac == colP) || (ligPac == ligC && colPac == colC)){
            partieFinie = 1;
        }

        /* 4. affichage */
        if (partieFinie){
            /* en fin de partie, plus de personnages à l'écran */
            afficher(plateau, "GAME OVER", -1, -1, -1, -1, -1, -1, -1, -1, -1, -1);
        } else {
            afficher(plateau, "", ligPac, colPac, ligB, colB, ligI, colI, ligP, colP, ligC, colC);
            pause_ms(PAUSE_MS);
        }
    }
    return EXIT_SUCCESS;
}
