/**
 * @file pacman_v2.c
 * @brief SAE S1.01 - Pacman, version 3
 *
 * Contenu de la version 3 :
 * - Déplacement des fantômes
 * - Condition de victoire
 * 
 * @author Thomas Mousseau
 * @date 18 nov. 2026
 */
#include <stdio.h>
#include <stdlib.h>

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>

/* ---------- Constantes ---------- */
/*Plateau*/
#define NB_LIGNES    31
#define NB_COLONNES  28
#define FICHIER_PLATEAU "grillePacman.txt"
#define MUR      '#'
#define VIDE     ' '
#define PORTE_LIG    12
#define PORTE_COL_1  13
#define PORTE_COL_2  14

/*Personnage*/
#define PACMAN   'G'
#define NB_FANTOMES 4

/*Identifiants des fantômes*/
#define BLINKY   0
#define INKY     1
#define PINKY    2
#define CLYDE    3

/*Position signifiant "entité absente" (non affichée) : un seul pour Pacman, un par fantôme*/
#define POS_ABSENTE -1

/*Tableaux*/
const char FANT_SPRITE[NB_FANTOMES] = {'B','I','P','C'}; /* Liste des sprites des fantômes */
const int POS_ABSENTE_FANT[NB_FANTOMES] = {POS_ABSENTE, POS_ABSENTE, POS_ABSENTE, POS_ABSENTE};

/*Position initiale entité*/
#define PACMAN_LIG  23
#define PACMAN_COL  13

#define BLINKY_LIG  11
#define BLINKY_COl  13

#define INKY_LIG    14
#define INKY_COl    11

#define PINKY_LIG   14
#define PINKY_COl   13

#define CLYDE_LIG   14
#define CLYDE_COl   15

/*Objet*/
#define GOMME         '.'
#define SUPER_GOMME   'O'
#define CERISE        'c'

/*Position de la cerise*/
#define CERISE_LIG 17
#define CERISE_COL 13
/*Seuils de score d'apparition de la cerise*/
#define CERISE_SEUIL_1 70
#define CERISE_SEUIL_2 170
/*Durée d'apparition de la cerise (en itération)*/
#define CERISE_DUREE 30

/*Direction*/
#define HAUT    'z'
#define BAS     's'
#define DROITE  'd'
#define GAUCHE  'q'

/*Message*/
#define M_READY  "READY"
#define M_LOSE   "GAMEOVER"
#define ENTETE_TAILLE 80

/*Score*/
#define GOMME_SC    10
#define SGOMME_SC   50
#define CERISE_SC   100

/*Durée*/
#define PAUSE_MS 200   /* durée d'une itération en millisecondes */

/* ---------- Types ---------- */
typedef char t_plateau[NB_LIGNES][NB_COLONNES];
typedef char t_entete[ENTETE_TAILLE];
typedef char t_fantome_dir[NB_FANTOMES];
typedef int t_fantome[NB_FANTOMES];

/* ---------- Fonctions système (portables Linux / Windows) ---------- */

/** @brief Fait une pause de nbMs millisecondes. */
void pause_ms(int nbMs){
    usleep(nbMs * 1000);
}

/** @brief Retourne 1 si une touche a été frappée, 0 sinon. */
int toucheFrappee(void){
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
}

/** @brief Lit la touche frappée (à appeler seulement si toucheFrappee() vaut 1). */
char lireTouche(void){
    return (char)getchar();
}

/** @brief Efface l'écran et replace le curseur en haut à gauche. */
void effacerEcran(void){
    system("clear");
}

/* ---------- Plateau ---------- */

/**
 * @brief Charge le plateau depuis un fichier texte (31 lignes de 28 caractères).
 * @param plateau [out] tableau à remplir
 * @param fichier nom du fichier
 */
void chargerPlateau(t_plateau plateau, char fichier[]){
    FILE *f = fopen(fichier, "r");

    if (f == NULL){
        printf("Erreur : impossible d'ouvrir %s\n", fichier);
        exit(EXIT_FAILURE);
    }
    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            plateau[lig][col] = (char)fgetc(f);
        }
        /* on saute la fin de ligne (\n ou \r\n) */
        fgetc(f);
    }
    fclose(f);
}

/**
 * @brief Compte le nombre de gommes et de super gommes.
 */
int compterGommes(t_plateau plateau){
    int nbGommes = 0;

    for (int lig = 0; lig < NB_LIGNES; lig ++){
        for (int col = 0; col < NB_COLONNES; col ++){
            if (plateau[lig][col]==GOMME || plateau[lig][col]==SUPER_GOMME){
                nbGommes ++;
            }
        }
    }
    return nbGommes;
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
              const t_fantome ligFant, const t_fantome colFant){

    effacerEcran();
    printf("%s\n\n", message);

    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            if (lig == ligPac && col == colPac){
                printf("%2c", PACMAN);
            } else if (lig == ligFant[BLINKY] && col == colFant[BLINKY]){
                printf("%2c", FANT_SPRITE[BLINKY]);
            } else if (lig == ligFant[INKY] && col == colFant[INKY]){
                printf("%2c", FANT_SPRITE[INKY]);
            } else if (lig == ligFant[PINKY] && col == colFant[PINKY]){
                printf("%2c", FANT_SPRITE[PINKY]);
            } else if (lig == ligFant[CLYDE] && col == colFant[CLYDE]){
                printf("%2c", FANT_SPRITE[CLYDE]);
            } else {
                printf("%2c", plateau[lig][col]);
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
 */
void caseVoisine(int lig, int col, char dir, int *nouvLig, int *nouvCol){
    *nouvLig = lig;
    *nouvCol = col;
    if (dir == HAUT){
        *nouvLig = lig - 1;
    } else if (dir == BAS){
        *nouvLig = lig + 1;
    } else if (dir == GAUCHE){
        *nouvCol = (col - 1 + NB_COLONNES) % NB_COLONNES;
    } else if (dir == DROITE){
        *nouvCol = (col + 1) % NB_COLONNES;
    }
}

/** @brief Retourne 1 si Pacman peut aller sur cette case (pas un mur). */
int estLibre(t_plateau plateau, int lig, int col){
    return (plateau[lig][col] != MUR) && !(lig==PORTE_LIG && (col==PORTE_COL_1 || col==PORTE_COL_2));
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
/**
 * @brief Mange la case en dessous de Pacman.
 *        Augmente le score (Gomme = 10, Super Gomme = 50, Cerise = 100)
 *        Supprime la gomme ou la super gomme (cerise gérer par gererCerise)
 *        Fait varier les compteurs de gommes restantes et mangées
 */
void manger(t_plateau plateau, int ligPac, int colPac,
            int *score, int *nbGommesRestantes, int *nbGommesMangees){

    if (plateau[ligPac][colPac]==GOMME){
        (*nbGommesMangees)++;
        (*nbGommesRestantes)--;
        *score += GOMME_SC;
    }
    
    if (plateau[ligPac][colPac]==SUPER_GOMME){
        (*nbGommesMangees)++;
        (*nbGommesRestantes)--;
        *score += SGOMME_SC;
    }
    
    if (plateau[ligPac][colPac]==CERISE){
        *score += CERISE_SC;
    }

    plateau[ligPac][colPac] = VIDE;
}

/**
 * @brief Gere l'apparition de la cerise.
 *        Remet le compteur à 0 si la cerise a été mangé
 *        Fait apparaître la cerise si le score atteint 70 ou 170
 */
void gererCerise(t_plateau plateau, int score, int *dureeCerise, int *nbApparitions){

    if (plateau[CERISE_LIG][CERISE_COL] == CERISE){
        /* cerise à l'écran : le compteur diminue, elle disparaît à 0 */
        (*dureeCerise)--;
        if (*dureeCerise <= 0){
            *dureeCerise = 0;
            plateau[CERISE_LIG][CERISE_COL] = VIDE;
        }
    } else {
        /* pas de cerise (mangée ou pas encore apparue) */
        *dureeCerise = 0;
        if ((*nbApparitions == 0 && (score-CERISE_SC*(*nbApparitions)) >= CERISE_SEUIL_1) ||
            (*nbApparitions == 1 && (score-CERISE_SC*(*nbApparitions)) >= CERISE_SEUIL_2)){
            plateau[CERISE_LIG][CERISE_COL] = CERISE;
            *dureeCerise = CERISE_DUREE;
            (*nbApparitions)++;
        }
    }
}

/* ---------- Programme principal ---------- */
int main(void){
    t_plateau plateau;

    /* position initiale de Pacman (lignes/colonnes comptées à partir de 0) */
    int ligPac = PACMAN_LIG, colPac = PACMAN_COL; /* Pacman */
    
    /* Direction de Pacman */
    char dirActuelle = GAUCHE;   /* Pacman part vers la gauche */
    char dirDemandee = GAUCHE;

    /* positions initiales des fantômes */
    t_fantome ligFant, colFant; /* tableau des positions des fantômes (ligne/colonne) */

    /* Blinky = 0 */
    ligFant[BLINKY] = BLINKY_LIG;
    colFant[BLINKY] = BLINKY_COl;

    /* Inky = 1 */
    ligFant[INKY] = INKY_LIG;
    colFant[INKY] = INKY_COl;

    /* Pinky = 2 */
    ligFant[PINKY] = PINKY_LIG;
    colFant[PINKY] = PINKY_COl;

    /* Clyde = 3 */
    ligFant[CLYDE] = CLYDE_LIG;
    colFant[CLYDE] = CLYDE_COl;

    /* tableau des directions et de la présence des fantômes */
    t_fantome_dir dirFant;
    t_fantome dehors; /* 0 = encore dans la boîte, 1 = sorti */

    /* Les fantômes commencent dans la boîte */
    dehors[INKY] = 0;
    dehors[PINKY] = 0;
    dehors[CLYDE] = 0;
    dehors[BLINKY] = 1; /* Blinky commencent hors de la boîte */

    t_entete entete = "";

    int partieFinie = 0; /* 1 si la partie est terminé 0 sinon */

    int score = 0;
    int nbGommesMangees = 0;
    int dureeCerise = 0;
    int nbApparitionsCerise = 0; /* nombre de cerises déjà apparues (0, 1 ou 2) */


    /* Initialisation du plateau */
    chargerPlateau(plateau, FICHIER_PLATEAU);

    /* Vérification du nombre de gomme*/
    int nbGommesRestantes = compterGommes(plateau);

    /* Écran de départ */
    sprintf(entete, "   SCORE : %d  |  GOMMES RESTANTES : %d  |  %s", score, nbGommesRestantes, M_READY);
    afficher(plateau, entete, ligPac, colPac, ligFant, colFant);
    pause_ms(3000);

    /* Boucle de jeu : une itération = une case de déplacement */
    while (!partieFinie){
        /* 1. lecture des touches (sans bloquer) */
        while (toucheFrappee()){
            char t = lireTouche();
            if (t == HAUT || t == GAUCHE || t == BAS || t == DROITE){
                dirDemandee = t;
            }
        }

        /* 2. déplacement de Pacman */
        deplacerPacman(plateau, &ligPac, &colPac, &dirActuelle, dirDemandee);

        /* 3. manger la case actuelle (+ score) */
        manger(plateau, ligPac, colPac, &score, &nbGommesRestantes, &nbGommesMangees);

        /* 4. gestion de l'apparition de la cerise*/
        gererCerise(plateau, score, &dureeCerise, &nbApparitionsCerise);

        /* 5. collision avec un fantôme (immobile dans cette version) */
        if ((ligPac == ligFant[BLINKY] && colPac == colFant[BLINKY]) || (ligPac == ligFant[INKY] && colPac == colFant[INKY]) ||
            (ligPac == ligFant[PINKY] && colPac == colFant[PINKY]) || (ligPac == ligFant[CLYDE] && colPac == colFant[CLYDE])){
            partieFinie = 1;
        }

        /* 6. affichage */
        if (partieFinie){
            sprintf(entete, "   SCORE : %d  |  GOMMES RESTANTES : %d  |  %s", score, nbGommesRestantes, M_LOSE);
            /* en fin de partie, plus de personnages à l'écran */
            afficher(plateau, entete, POS_ABSENTE, POS_ABSENTE, POS_ABSENTE_FANT, POS_ABSENTE_FANT);
        } else {
            /*Remplie le message d'entête avec les valeurs score et gommes restantes.*/
            sprintf(entete, "   SCORE : %d  |  GOMMES RESTANTES : %d", score, nbGommesRestantes);

            afficher(plateau, entete, ligPac, colPac, ligFant, colFant);
            pause_ms(PAUSE_MS);
        }
    }
    return EXIT_SUCCESS;
}
