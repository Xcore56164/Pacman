/**
 * @file pacman_v3.c
 * @brief SAE S1.01 - Pacman, version 3
 *
 * Contenu de la version 3 :
 * - Déplacement des fantômes (sortie de la boîte, Blinky poursuit Pacman,
 *   les autres se déplacent au hasard)
 * - Ralentissement des fantômes (7/8 de la vitesse de Pacman)
 * - Détection des collisions (superposition et croisement)
 * - Condition de victoire (plus aucune gomme)
 *
 * @author Thomas Mousseau
 * @date 21 nov. 2026
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>

#include <signal.h>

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

/*Direction*/
#define NB_DIR   4
#define HAUT    'z'
#define BAS     's'
#define DROITE  'd'
#define GAUCHE  'q'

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

/*Tableaux*/
const char FANT_SPRITE[NB_FANTOMES] = {'B','I','P','C'}; /* Liste des sprites des fantômes */
const int POS_ABSENTE_FANT[NB_FANTOMES] = {POS_ABSENTE, POS_ABSENTE, POS_ABSENTE, POS_ABSENTE}; /* positions "absentes" de tous les fantômes */
const char DIR_LIST[NB_DIR] = { HAUT, BAS, GAUCHE, DROITE }; /* liste des directions possibles */

/*Objet*/
#define GOMME         '.'
#define SUPER_GOMME   'O'
#define CERISE        'c'

/*Position de la cerise*/
#define CERISE_LIG 17
#define CERISE_COL 13
/*Seuils de gommes mangées déclenchant l'apparition de la cerise*/
#define CERISE_SEUIL_1 70
#define CERISE_SEUIL_2 170
/*Durée d'apparition de la cerise (en itérations)*/
#define CERISE_DUREE 30

/*Message*/
#define M_READY  "READY"
#define M_LOSE   "GAME OVER"
#define ENTETE_TAILLE 80
#define TITRE    "P A C M A N"
#define BANDEAU_LARGEUR (NB_COLONNES * 2)   /* largeur du plateau affiché (2 caractères par case) */
#define BANDEAU_CAR     '='

/*Score*/
#define GOMME_SC    10
#define SGOMME_SC   50
#define CERISE_SC   100

/*Durée*/
#define PAUSE_MS 150   /* durée d'une itération en millisecondes */
#define FANT_PERIODE 8 /* les fantômes sautent 1 itération sur FANT_PERIODE (vitesse = 7/8 de celle de Pacman) */

/* ---------- Types ---------- */
typedef char t_plateau[NB_LIGNES][NB_COLONNES];
typedef char t_entete[ENTETE_TAILLE];
typedef char t_fantome_dir[NB_FANTOMES];  /* direction de chaque fantôme */
typedef int t_fantome[NB_FANTOMES];       /* une valeur entière par fantôme (ligne, colonne, état...) */
typedef int t_distances[NB_LIGNES][NB_COLONNES]; /* distance (en cases) de chaque case à une cible, -1 si inaccessible */

/* ---------- Variables globales ---------- */
static struct termios g_ancienTerm;  /* configuration d'origine du terminal */
static int g_ancienFlags;            /* drapeaux d'origine de stdin */
static volatile sig_atomic_t g_interrompu = 0; /* passe à 1 quand un signal d'interruption est reçu */

/* ---------- Prototypes ---------- */

/* ---------- Fonctions système ---------- */

/* Demande l'arrêt du jeu (Ctrl+C) */
void gererInterruption(int sig);

/* Fait une pause en millisecondes */
void pause_ms(int nbMs);

/* Désactive l'écho et la lecture bloquante */
void desactiverEcho(void);

/* Remet le terminal comme avant */
void restaurerEcho(void);

/* Teste si une touche a été frappée */
int toucheFrappee(void);

/* Lit la touche frappée */
char lireTouche(void);

/* Efface l'écran */
void effacerEcran(void);

/* ---------- Plateau ---------- */

/* Charge le plateau depuis le fichier */
void chargerPlateau(t_plateau plateau, char fichier[]);

/* Compte les gommes et super gommes */
int compterGommes(t_plateau plateau);

/* Affiche le bandeau du titre */
void afficherBandeau(void);

/* Crée l'entête (score, gommes, message) */
void creerEntete(t_entete entete, int score, int nbGommesRestantes, char message[]);

/* Affiche tout le jeu */
void afficher(t_plateau plateau, char message[], int ligPac, int colPac, const t_fantome ligFant, const t_fantome colFant);

/* ---------- Déplacements ---------- */

/* Calcule la case voisine (tunnel compris) */
void caseVoisine(int lig, int col, char dir, int *nouvLig, int *nouvCol);

/* Teste si la case est franchissable */
int estLibre(t_plateau plateau, int lig, int col);

/* Teste si un fantôme est sur la case */
int estOccupee(int lig, int col, t_fantome ligFant, t_fantome colFant);

/* Donne la direction opposée */
char directionOpposee(char dir);

/* Donne la direction vers la sortie de la boîte */
char directionSortie(int col);

/* Déplace Pacman d'une case */
void deplacerPacman(t_plateau plateau, int *lig, int *col, char *dirActuelle, char dirDemandee);

/* Calcule la distance de chaque case à une cible */
void calculerDistances(t_plateau plateau, int ligPac, int colPac, t_distances dist);

/* Déplace un fantôme d'une case */
void deplacerFantome(t_plateau plateau, int fantome, t_distances distPac, t_fantome ligFant, t_fantome colFant, t_fantome_dir dirFant, t_fantome dehors);

/* ---------- Actions & Interactions ---------- */

/* Pacman mange la case actuelle */
void manger(t_plateau plateau, int ligPac, int colPac, int *score, int *nbGommesRestantes, int *nbGommesMangees);

/* Gère l'apparition de la cerise */
void gererCerise(t_plateau plateau, int *dureeCerise, int *nbApparitions, int nbGommesMangees);

/* Teste la collision avec un fantôme normal */
int collision(int ligPac, int colPac, int ancLigPac, int ancColPac, t_fantome ligFant, t_fantome colFant, t_fantome ancLigFant, t_fantome ancColFant);

/* ---------- Programme principal ---------- */
int main(void){

    t_plateau plateau;

    /* position initiale de Pacman (lignes/colonnes comptées à partir de 0) */
    int ligPac = PACMAN_LIG, colPac = PACMAN_COL;

    /* Direction de Pacman */
    char dirActuelle = GAUCHE;   /* Pacman part vers la gauche */
    char dirDemandee = GAUCHE;

    /* positions initiales des fantômes */
    t_fantome ligFant, colFant; /* positions des fantômes (ligne/colonne) */

    /* Blinky */
    ligFant[BLINKY] = BLINKY_LIG;
    colFant[BLINKY] = BLINKY_COl;

    /* Inky */
    ligFant[INKY] = INKY_LIG;
    colFant[INKY] = INKY_COl;

    /* Pinky */
    ligFant[PINKY] = PINKY_LIG;
    colFant[PINKY] = PINKY_COl;

    /* Clyde */
    ligFant[CLYDE] = CLYDE_LIG;
    colFant[CLYDE] = CLYDE_COl;

    /* directions et présence (dans/hors de la boîte) des fantômes */
    t_fantome_dir dirFant;
    t_fantome dehors; /* 0 = encore dans la boîte, 1 = sorti */

    dirFant[BLINKY] = HAUT;
    dirFant[INKY] = HAUT;
    dirFant[PINKY] = HAUT;
    dirFant[CLYDE] = HAUT;

    /* Les fantômes commencent dans la boîte */
    dehors[INKY] = 0;
    dehors[PINKY] = 0;
    dehors[CLYDE] = 0;
    dehors[BLINKY] = 1; /* Blinky commence hors de la boîte */

    /* Anciennes positions de Pacman et des fantômes (pour détecter les croisements) */
    int ancLigPac, ancColPac;
    t_fantome ancLigFant, ancColFant;

    t_distances distPac; /* distance de chaque case à Pacman */

    t_entete entete = "";

    int iteration = 0; /* numéro de l'itération en cours */

    int partieFinie = 0; /* 1 si la partie est terminée, 0 sinon */

    int score = 0;
    int nbGommesMangees = 0;
    int dureeCerise = 0;
    int nbApparitionsCerise = 0; /* nombre de cerises déjà apparues (0, 1 ou 2) */


    /* Initialisation du plateau */
    chargerPlateau(plateau, FICHIER_PLATEAU);

    /* Comptage des gommes à manger */
    int nbGommesRestantes = compterGommes(plateau);

    /* Écran de départ */
    creerEntete(entete, score, nbGommesRestantes, M_READY);
    afficher(plateau, entete, ligPac, colPac, ligFant, colFant);

    /* Désactivation de l'écho et gestion des interruptions */
    desactiverEcho();
    signal(SIGINT, gererInterruption); /* Ctrl+C */
    signal(SIGTERM, gererInterruption); /* kill, fermeture normale */

    /* Pause de 3sec */
    pause_ms(3000);


    /* Boucle de jeu : une itération = une case de déplacement (PAUSE_MS millisecondes) */
    while (!partieFinie && !g_interrompu){
        /* 1. lecture des touches (sans bloquer) */
        while (toucheFrappee()){
            char t = lireTouche();
            if (t == HAUT || t == GAUCHE || t == BAS || t == DROITE){
                dirDemandee = t;
            }
        }

        /* 2. Enregistrement des anciennes positions */
        ancLigPac = ligPac;
        ancColPac = colPac;
        for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
            ancLigFant[fantome]=ligFant[fantome];
            ancColFant[fantome]=colFant[fantome];
        }

        /* 3. déplacement de Pacman */
        deplacerPacman(plateau, &ligPac, &colPac, &dirActuelle, dirDemandee);

        /* 4. déplacement des fantômes (distances calculées depuis la nouvelle position de Pacman) */
        /* Les fantômes sont plus lents : ils sautent 1 itération sur FANT_PERIODE */
        if (iteration % FANT_PERIODE != FANT_PERIODE - 1){
            calculerDistances(plateau, ligPac, colPac, distPac);

            deplacerFantome(plateau, BLINKY, distPac, ligFant, colFant, dirFant, dehors);
            deplacerFantome(plateau, INKY, distPac, ligFant, colFant, dirFant, dehors);
            deplacerFantome(plateau, PINKY, distPac, ligFant, colFant, dirFant, dehors);
            deplacerFantome(plateau, CLYDE, distPac, ligFant, colFant, dirFant, dehors);
        }
        iteration++;

        /* 5. collision avec un fantôme : défaite */
        if (collision(ligPac, colPac, ancLigPac, ancColPac, ligFant, colFant, ancLigFant, ancColFant)){
            partieFinie = 1;
        }

        /* Si la partie est finie, le score ne doit plus changer :
           pas de gomme mangée ni d'apparition de cerise */
        if (!partieFinie){
            /* 6. manger la case actuelle (+ score) */
            manger(plateau, ligPac, colPac, &score, &nbGommesRestantes, &nbGommesMangees);

            /* 7. gestion de l'apparition de la cerise */
            gererCerise(plateau, &dureeCerise, &nbApparitionsCerise, nbGommesMangees);
        }

        /* 8. s'il n'y a plus de gomme : victoire */
        if (nbGommesRestantes==0){
            partieFinie = 1;
        }

        /* 9. affichage (message de fin de partie, victoire comme défaite) */
        if (partieFinie){
            creerEntete(entete, score, nbGommesRestantes, M_LOSE);
            /* en fin de partie, plus de personnages à l'écran */
            afficher(plateau, entete, POS_ABSENTE, POS_ABSENTE, POS_ABSENTE_FANT, POS_ABSENTE_FANT);
        } else {
            creerEntete(entete, score, nbGommesRestantes, "");

            afficher(plateau, entete, ligPac, colPac, ligFant, colFant);
            pause_ms(PAUSE_MS);
        }
    }
    restaurerEcho();
    return EXIT_SUCCESS;
}

/* ---------- Définition des fonctions et procédures ---------- */

/* ---------- Fonctions système ---------- */

/** @brief Appelée à la réception d'un signal d'interruption (Ctrl+C, kill) : lève le drapeau g_interrompu. */
void gererInterruption(int sig){
    (void)sig;
    g_interrompu = 1;
}

/** @brief Fait une pause de nbMs millisecondes. */
void pause_ms(int nbMs){
    usleep(nbMs * 1000);
}

/** @brief Désactive l'écho et le mode canonique, et rend la lecture du clavier non bloquante. */
void desactiverEcho(void){
    struct termios nouveau;

    tcgetattr(STDIN_FILENO, &g_ancienTerm);
    nouveau = g_ancienTerm;
    nouveau.c_lflag &= ~(ICANON | ECHO);          /* pas d'attente d'Entrée, pas d'écho */
    tcsetattr(STDIN_FILENO, TCSANOW, &nouveau);

    g_ancienFlags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, g_ancienFlags | O_NONBLOCK);
}

/** @brief Restaure l'écho, le mode canonique et la lecture bloquante d'origine. */
void restaurerEcho(void){
    tcsetattr(STDIN_FILENO, TCSANOW, &g_ancienTerm);
    fcntl(STDIN_FILENO, F_SETFL, g_ancienFlags);
}

/** @brief Retourne 1 si une touche a été frappée, 0 sinon. */
int toucheFrappee(void){
    int ch = getchar();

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
 * @param plateau le plateau
 * @return nombre de gommes et de super gommes présentes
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
 * @brief Affiche le bandeau décoratif : une ligne de BANDEAU_CAR, le titre centré,
 *        puis une seconde ligne de BANDEAU_CAR, sur la largeur du plateau.
 */
void afficherBandeau(void){
    int longTitre = 0;

    while (TITRE[longTitre] != '\0'){
        longTitre++;
    }
    int marge = (BANDEAU_LARGEUR - longTitre - 2) / 2;

    for (int i = 0; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("\n");

    for (int i = 0; i < marge; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf(" %s ", TITRE);
    for (int i = marge + longTitre + 2; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("\n");

    for (int i = 0; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("\n\n");
}

/**
 * @brief Crée le texte de l'entête : score, gommes restantes et message éventuel.
 * @param entete [out] texte créé
 * @param score score actuel
 * @param nbGommesRestantes nombre de gommes restantes
 * @param message message à ajouter ("" pour aucun)
 */
void creerEntete(t_entete entete, int score, int nbGommesRestantes, char message[]){
    if (strcmp("", message)!=0){
        sprintf(entete, "   SCORE : %d  |  GOMMES RESTANTES : %d | %s", score, nbGommesRestantes, message);
    } else {
        sprintf(entete, "   SCORE : %d  |  GOMMES RESTANTES : %d", score, nbGommesRestantes);
    }
}

/**
 * @brief Affiche le bandeau, l'entête puis le plateau avec les 5 personnages.
 * @param plateau le plateau (murs, gommes)
 * @param message message de l'entête (texte déjà créé par creerEntete)
 * @param ligPac, colPac position de Pacman (POS_ABSENTE pour ne pas l'afficher)
 * @param ligFant, colFant positions des 4 fantômes (POS_ABSENTE pour ne pas les afficher)
 */
void afficher(t_plateau plateau, char message[],
              int ligPac, int colPac,
              const t_fantome ligFant, const t_fantome colFant){

    effacerEcran();
    afficherBandeau();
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

/** @brief Retourne 1 si on peut aller sur cette case (ni un mur, ni la porte de la boîte). */
int estLibre(t_plateau plateau, int lig, int col){
    return (plateau[lig][col] != MUR) && !(lig==PORTE_LIG && (col==PORTE_COL_1 || col==PORTE_COL_2));
}

/** @brief Retourne 1 si la case est occupée par un fantôme (uniquement utilisé dans la boîte). */
int estOccupee(int lig, int col, t_fantome ligFant, t_fantome colFant){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (ligFant[fantome]==lig && colFant[fantome]==col){
            return 1;
        }
    }

    return 0;
}

/** @brief Retourne la direction opposée. */
char directionOpposee(char dir){
    if (dir == HAUT){
        return BAS;
    } else if (dir == BAS){
        return HAUT;
    }

    if (dir == GAUCHE){
        return DROITE;
    }
    return GAUCHE;
}

/** @brief Retourne la direction qu'un fantôme situé dans la boîte (colonne col) doit prendre pour rejoindre la sortie. */
char directionSortie(int col){
    if (col < PORTE_COL_1){
        return DROITE;
    } else if (col > PORTE_COL_1){
        return GAUCHE;
    } else {
        return HAUT;
    }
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
 * @brief Calcule, pour chaque case, le nombre de pas pour rejoindre (ligPac, colPac)
 *        en contournant les murs (parcours en largeur). Tunnel inclus.
 *        Une case inaccessible vaut -1.
 */
void calculerDistances(t_plateau plateau, int ligPac, int colPac, t_distances dist){
    int fileLig[NB_LIGNES * NB_COLONNES];
    int fileCol[NB_LIGNES * NB_COLONNES];
    int debut = 0, fin = 0;
    int lig, col;

    for (int l = 0; l < NB_LIGNES; l++){
        for (int c = 0; c < NB_COLONNES; c++){
            dist[l][c] = -1;
        }
    }

    dist[ligPac][colPac] = 0;
    fileLig[fin] = ligPac;
    fileCol[fin] = colPac;
    fin++;

    while (debut < fin){
        int l = fileLig[debut];
        int c = fileCol[debut];
        debut++;

        for (int i = 0; i < NB_DIR; i++){
            caseVoisine(l, c, DIR_LIST[i], &lig, &col);
            if (lig >= 0 && lig < NB_LIGNES && estLibre(plateau, lig, col) && dist[lig][col] == -1){
                dist[lig][col] = dist[l][c] + 1;
                fileLig[fin] = lig;
                fileCol[fin] = col;
                fin++;
            }
        }
    }
}

/**
 * @brief Déplace un fantôme d'une case.
 *        Dans la boîte : il rejoint la sortie.
 *        Dehors : il ne fait jamais demi-tour, sauf en cul-de-sac.
 *        Blinky choisit la direction qui le rapproche le plus de Pacman
 *        (distance réelle dans le labyrinthe, voir calculerDistances),
 *        les autres fantômes choisissent au hasard.
 */
void deplacerFantome(t_plateau plateau, int fantome, t_distances distPac,
                    t_fantome ligFant, t_fantome colFant, t_fantome_dir dirFant, t_fantome dehors){

    char dir = dirFant[fantome];
    char dirActuelle = dirFant[fantome];
    int lig, col;
    char valides[NB_DIR];
    int nbValides = 0;

    if (!dehors[fantome]){
        dir = directionSortie(colFant[fantome]);

        caseVoisine(ligFant[fantome], colFant[fantome], dir, &lig, &col);
        if (!estOccupee(lig, col, ligFant, colFant)){
            ligFant[fantome] = lig;
            colFant[fantome] = col;
        }

        if (ligFant[fantome] < PORTE_LIG){
            dehors[fantome] = 1;
        }

    } else {
        for (int i = 0; i < NB_DIR; i++){
            caseVoisine(ligFant[fantome], colFant[fantome], DIR_LIST[i], &lig, &col);
            if (estLibre(plateau, lig, col) && DIR_LIST[i] != directionOpposee(dirActuelle)){
                valides[nbValides] = DIR_LIST[i];
                nbValides ++;
            }
        }

        if (nbValides == 0){
            dir = directionOpposee(dirActuelle);
        } else if (fantome == BLINKY){
            /* Blinky : la direction valide qui minimise la distance réelle à Pacman */
            int distMin = -1;
            for (int i = 0; i < nbValides; i++){
                caseVoisine(ligFant[fantome], colFant[fantome], valides[i], &lig, &col);
                int d = distPac[lig][col];
                if (d != -1 && (distMin == -1 || d < distMin)){
                    distMin = d;
                    dir = valides[i];
                }
            }
            if (distMin == -1){
                dir = valides[0]; /* Pacman inaccessible : on avance quand même */
            }
        } else {
            dir = valides[rand() % nbValides];
        }

        caseVoisine(ligFant[fantome], colFant[fantome], dir, &lig, &col);
        ligFant[fantome] = lig;
        colFant[fantome] = col;
    }

    dirFant[fantome] = dir;
}

/* ---------- Actions & Interactions ---------- */

/**
 * @brief Mange la case en dessous de Pacman.
 *        Augmente le score (Gomme = 10, Super Gomme = 50, Cerise = 100)
 *        Retire l'objet de la case (la disparition de la cerise non mangée
 *        est gérée par gererCerise).
 *        Met à jour les compteurs de gommes restantes et mangées.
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
 * @brief Gère l'apparition et la disparition de la cerise.
 *        Si la cerise est affichée, son compteur de durée diminue et elle disparaît à 0.
 *        Sinon (mangée ou pas encore apparue), le compteur est remis à 0 et la cerise
 *        apparaît quand le nombre de gommes mangées atteint CERISE_SEUIL_1 puis CERISE_SEUIL_2.
 */
void gererCerise(t_plateau plateau, int *dureeCerise, int *nbApparitions, int nbGommesMangees){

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
        if ((*nbApparitions == 0 && (nbGommesMangees) >= CERISE_SEUIL_1) ||
            (*nbApparitions == 1 && (nbGommesMangees) >= CERISE_SEUIL_2)){
            plateau[CERISE_LIG][CERISE_COL] = CERISE;
            *dureeCerise = CERISE_DUREE;
            (*nbApparitions)++;
        }
    }
}

/** @brief Retourne 1 s'il y a collision entre Pacman et un fantôme (superposition ou croisement). */
int collision(int ligPac, int colPac, int ancLigPac, int ancColPac, t_fantome ligFant, t_fantome colFant, t_fantome ancLigFant, t_fantome ancColFant){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if ((ligPac==ligFant[fantome] && colPac==colFant[fantome]) ||
            (ligPac==ancLigFant[fantome] && colPac==ancColFant[fantome]
                && ancLigPac==ligFant[fantome] && ancColPac==colFant[fantome])){
            return 1;
        }
    }
    return 0;
}
