/**
 * @file pacman_v4.c
 * @brief SAE S1.01 - Pacman, version 4
 *
 * Contenu de la version 4 :
 * - Refonte graphique de l'interface
 * - Vie et reset
 * - Super gomme et état effrayés
 * - Fantôme mort et retour à la boite
 * - Cible par fantôme
 * - Alternance dispersion / poursuite
 * - Sortie échelonné
 * - Niveau successifs
 * 
 * @author Thomas Mousseau
 * @date 18 nov. 2026
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/ioctl.h>

#include <signal.h>

/* ---------- Constantes ---------- */
/*Plateau*/
#define NB_LIGNES   31
#define NB_COLONNES 28
#define FICHIER_PLATEAU "grillePacman.txt"
#define MUR   '#'
#define PORTE '='
#define VIDE  ' '
#define PORTE_LIG   12
#define PORTE_COL_1 13
#define PORTE_COL_2 14

/*Direction*/
#define NB_DIR  4
#define HAUT   'z'
#define BAS    's'
#define DROITE 'd'
#define GAUCHE 'q'

/*Personnage*/
#define PACMAN     'G'
#define NB_FANTOMES 4

/*Identifiants des fantômes*/
#define BLINKY 0
#define INKY   1
#define PINKY  2
#define CLYDE  3

/*Position signifiant "entité absente" (non affichée) : un seul pour Pacman, un par fantôme*/
#define POS_ABSENTE -1

/*Position initiale entité*/
#define PACMAN_LIG 23
#define PACMAN_COL 13

#define BLINKY_LIG 11
#define BLINKY_COl 13

#define INKY_LIG   14
#define INKY_COl   11

#define PINKY_LIG  14
#define PINKY_COl  13

#define CLYDE_LIG  14
#define CLYDE_COl  15

/*Tableaux*/
const char FANT_SPRITE[NB_FANTOMES] = {'B','I','P','C'}; /* Liste des sprites des fantômes */
const int FANT_LIG[NB_FANTOMES] = {BLINKY_LIG, INKY_LIG, PINKY_LIG, CLYDE_LIG};
const int FANT_COL[NB_FANTOMES] = {BLINKY_COl, INKY_COl, PINKY_COl, CLYDE_COl};
const char DIR_LIST[NB_DIR] = { HAUT, BAS, GAUCHE, DROITE };

/*Objet*/
#define GOMME       '.'
#define SUPER_GOMME 'O'
#define CERISE      'c'

/*Position de la cerise*/
#define CERISE_LIG 17
#define CERISE_COL 13
/*Seuils de score d'apparition de la cerise*/
#define CERISE_SEUIL_1 70
#define CERISE_SEUIL_2 170
/*Durée d'apparition de la cerise (en itération)*/
#define CERISE_DUREE 30

/*Score*/
#define GOMME_SC  10
#define SGOMME_SC 50
#define CERISE_SC 100

/*Vie de pacman*/
#define NB_VIES 2

/*Durée*/
#define PAUSE_MS 150   /* durée d'une itération en millisecondes */
#define FANT_PERIODE 8 /* les fantômes sautent 1 itération sur FANT_PERIODE (vitesse = 7/8 de celle de Pacman) */

/*Couleurs (codes ANSI)*/
#define C_RESET    "\033[0m"
#define C_MUR      "\033[94m"        /* bleu brillant */
#define C_PORTE    "\033[38;5;217m"  /* rose pale (palette 256 couleurs) */
#define C_GOMME    "\033[37m"        /* blanc */
#define C_SGOMME   "\033[1;97m"      /* blanc brillant, gras */
#define C_CERISE   "\033[1;31m"      /* rouge gras*/
#define C_PACMAN   "\033[1;33m"      /* jaune gras */

#define C_BANDEAU  "\033[94m"        /* bleu brillant */
#define C_TITRE    "\033[1;33m"      /* jaune gras */
#define C_ENTETE   "\033[97m"        /* blanc brillant */
#define C_ROUGE    "\033[1;31m"      /* rouge gras */

/*Message*/
#define M_READY  C_TITRE "READY" C_RESET
#define M_OVER   C_ROUGE "GAME OVER" C_RESET
#define ENTETE_TAILLE 160
#define TITRE    "P A C M A N"
#define BANDEAU_LARGEUR (NB_COLONNES * 2)   /* largeur du plateau affiché (2 caractères par case) */
#define BANDEAU_CAR     '='

/*Taille minimale du terminal*/
#define TERM_LIGNES_MIN  (NB_LIGNES + 9)
#define TERM_COLONNES_MIN BANDEAU_LARGEUR

const char *FANT_COULEUR[NB_FANTOMES] = {
    "\033[31m",          /* Blinky : rouge */
    "\033[36m",          /* Inky : cyan */
    "\033[95m",          /* Pinky : rose */
    "\033[38;5;208m"     /* Clyde : orange (palette 256 couleurs)*/
};

/* ---------- Types ---------- */
typedef char t_plateau[NB_LIGNES][NB_COLONNES];
typedef char t_entete[ENTETE_TAILLE];
typedef int t_distances[NB_LIGNES][NB_COLONNES];

/** @brief Pacman : position, ancienne position et directions */
typedef struct {
    int lig, col;           /* position actuelle */
    int ancLig, ancCol;     /* position avant le dernier déplacement */
    char dirActuelle;       /* direction actuelle */
    char dirDemandee;       /* direction demandée par le joueur */
} t_pacman;

/** @brief Un fantôme : position, ancienne position, direction et état */
typedef struct {
    int lig, col;           /* position actuelle */
    int ancLig, ancCol;     /* position avant le dernier déplacement */
    char dir;               /* direction actuelle */
    int dehors;             /* 0 = encore dans la boîte, 1 = sorti */
} t_fantome;

/** @brief État de la partie : score, compteurs, cerise, vies */
typedef struct {
    int score;
    int nbGommesMangees;
    int nbGommesRestantes;
    int dureeCerise;
    int nbApparitionsCerise; /* nombre de cerises déjà apparues (0, 1 ou 2) */
    int iteration;           /* numéro de l'itération en cours */
    int partieFinie;         /* 1 si la partie est terminée, 0 sinon */
    int vies;
} t_partie;

/* ---------- Fonctions système ---------- */

static struct termios g_ancienTerm;
static int g_ancienFlags;

static volatile sig_atomic_t g_interrompu = 0;

/** @brief Retourne 1 si le terminal est assez grand pour afficher le jeu. */
int terminalAssezGrand(void){
    struct winsize taille;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &taille) == -1){
        return 1; /* taille inconnue (sortie redirigée) : on ne bloque pas */
    }
    return taille.ws_row >= TERM_LIGNES_MIN && taille.ws_col >= TERM_COLONNES_MIN;
}

/** @brief Appelé quand l'utilisateur fait Ctrl+C : demande l'arrêt de la boucle. */
void gererInterruption(int sig){
    (void)sig;
    g_interrompu = 1;
}

/** @brief Fait une pause de nbMs millisecondes. */
void pause_ms(int nbMs){
    usleep(nbMs * 1000);
}

/** @brief Désactive l'écho et le mode canonique, lecture non bloquante. */
void desactiverEcho(void){
    struct termios nouveau;

    tcgetattr(STDIN_FILENO, &g_ancienTerm);
    nouveau = g_ancienTerm;
    nouveau.c_lflag &= ~(ICANON | ECHO);          /* pas d'attente d'Entrée, pas d'écho */
    tcsetattr(STDIN_FILENO, TCSANOW, &nouveau);

    g_ancienFlags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, g_ancienFlags | O_NONBLOCK);

    printf("\033[?25l"); /* curseur invisible */
    fflush(stdout);
}

/** @brief Restaure l'écho et le mode canonique, lecture non bloquante. */
void restaurerEcho(void){
    tcsetattr(STDIN_FILENO, TCSANOW, &g_ancienTerm);
    fcntl(STDIN_FILENO, F_SETFL, g_ancienFlags);

    printf("\033[0m\033[?25h"); /* couleurs normales + curseur visible */
    fflush(stdout);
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

/** @brief Efface l'écran et replace le curseur en haut à gauche (une seule fois à la première image). */
void effacerEcran(void){
    system("clear");
}

/** @brief Replace le curseur en haut à gauche sans effacer (utilisé à chaque image). */
void replacerCurseur(void){
    printf("\033[H");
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

/* Retourne 1 si la case fait partie de la porte de la boîte */
int estPorte(int lig, int col){
    return lig == PORTE_LIG && (col == PORTE_COL_1 || col == PORTE_COL_2);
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
 * @brief Initialise Pacman et les fantômes à leur position de départ.
 * @param pac [out] Pacman
 * @param fantomes [out] tableau des fantômes
 */
void initPersonnages(t_pacman *pac, t_fantome fantomes[]){
    pac->lig = PACMAN_LIG;
    pac->col = PACMAN_COL;

    /* Direction de Pacman */
    pac->dirActuelle = GAUCHE;   /* Pacman part vers la gauche */
    pac->dirDemandee = GAUCHE;

    
    /* Position, directions et présence des fantômes */
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        fantomes[fantome].lig = FANT_LIG[fantome];
        fantomes[fantome].col = FANT_COL[fantome];
        fantomes[fantome].dir = HAUT;
        fantomes[fantome].dehors = 0; /* Les fantômes commencent dans la boîte */
    }
    fantomes[BLINKY].dehors = 1; /* Blinky commence hors de la boîte */
}

/** @brief Retourne la couleur d'un élément du décor (mur, gomme, super gomme, cerise) */
const char *couleurDecor(char car){
    if (car == MUR){
        return C_MUR;
    } else if (car == GOMME){
        return C_GOMME;
    } else if (car == SUPER_GOMME){
        return C_SGOMME;
    } else if (car == CERISE){
        return C_CERISE;
    }
    return C_RESET;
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

    printf("%s", C_BANDEAU);
    for (int i = 0; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("%s\n", C_RESET);

    printf("%s", C_BANDEAU);
    for (int i = 0; i < marge; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf(" %s%s%s%s ", C_TITRE, TITRE, C_RESET, C_BANDEAU);
    for (int i = marge + longTitre + 2; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("%s\n", C_RESET);

    printf("%s", C_BANDEAU);
    for (int i = 0; i < BANDEAU_LARGEUR; i++){
        printf("%c", BANDEAU_CAR);
    }
    printf("%s\n\n", C_RESET);
}

/** @brief créer le message d'entête avec le score et le nombre de gommes restantes (+ les décos) */
void creerEntete(t_entete entete, int score, int nbGommesRestantes, char message[]){
    if (strcmp("", message)!=0){
        snprintf(entete, ENTETE_TAILLE, C_ENTETE "   SCORE : %d  |  GOMMES RESTANTES : %d |" C_RESET " %s", score, nbGommesRestantes, message);
    } else {
        snprintf(entete, ENTETE_TAILLE, C_ENTETE "   SCORE : %d  |  GOMMES RESTANTES : %d" C_RESET, score, nbGommesRestantes);
    }
}

/**
 * @brief Affiche l'entête puis le plateau avec les 5 personnages.
 * @param plateau le plateau (murs, gommes)
 * @param message message de l'entête (READY, GAME OVER ou "")
 * @param vies nombre de vies restantes
 * @param pac Pacman
 * @param fantomes tableau des fantômes
 */
void afficher(t_plateau plateau, char entete[], int vies,
              const t_pacman *pac, const t_fantome fantomes[]){

    replacerCurseur();
    afficherBandeau();
    printf("%s\033[K\n\n", entete);

    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            char car = plateau[lig][col];
            const char *couleur = couleurDecor(car);

            /* parcourt à l'envers : en cas de superposition,
        on affiche en priorité Blinky, Inky, Pinky, Clyde dans cet ordre */
            for (int fantome = NB_FANTOMES - 1; fantome >=0; fantome--){
                if (lig == fantomes[fantome].lig && col == fantomes[fantome].col){
                    car = FANT_SPRITE[fantome];
                    couleur = FANT_COULEUR[fantome];
                }
            }

            if (lig == pac->lig && col == pac->col){
                car = PACMAN;
                couleur = C_PACMAN;
            }
            
            if (car == VIDE && estPorte(lig, col)){
                printf("%s%2c%s", C_PORTE, PORTE, C_RESET);
            } else if (car == VIDE){
                printf("  ");
            } else {
                printf("%s%2c%s", couleur, car, C_RESET);
            }
        }
        printf("\n");
    }
    printf("\n %sVIES :%s ", C_PACMAN, C_RESET);
    for (int i = 0; i < vies; i++){
        printf("%s%c%s ", C_PACMAN, PACMAN, C_RESET);
    }
    printf("\033[K\n");
    printf("\033[J");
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

/** @brief Retourne 1 si on peut aller sur cette case (pas un mur). */
int estLibre(t_plateau plateau, int lig, int col){
    return (plateau[lig][col] != MUR) && !estPorte(lig, col);
}

/** @brief Retourne 1 si la case est occupé par un autre fantome  (uniquement utilisé dans la boite) */
int estOccupee(int lig, int col, const t_fantome fantomes[]){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (fantomes[fantome].lig==lig && fantomes[fantome].col==col){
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

/** @brief Retourne la direction de la sortie de la boite au fantome. */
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
void deplacerPacman(t_plateau plateau, t_pacman *pac){
    int l, c;

    caseVoisine(pac->lig, pac->col, pac->dirDemandee, &l, &c);
    if (estLibre(plateau, l, c)){
        pac->dirActuelle = pac->dirDemandee;
    }
    caseVoisine(pac->lig, pac->col, pac->dirActuelle, &l, &c);
    if (estLibre(plateau, l, c)){
        pac->lig = l;
        pac->col = c;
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
                     t_fantome fantomes[]){

    t_fantome *f = &fantomes[fantome];
    char dir = f->dir;
    char dirActuelle = f->dir;
    int lig, col;
    char valides[NB_DIR];
    int nbValides = 0;

    if (!f->dehors){
        dir = directionSortie(f->col);

        caseVoisine(f->lig, f->col, dir, &lig, &col);
        if (!estOccupee(lig, col, fantomes)){
            f->lig = lig;
            f->col = col;
        }

        if (f->lig < PORTE_LIG){
            f->dehors = 1;
        }

    } else {
        for (int i = 0; i < NB_DIR; i++){
            caseVoisine(f->lig, f->col, DIR_LIST[i], &lig, &col);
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
                caseVoisine(f->lig, f->col, valides[i], &lig, &col);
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

        caseVoisine(f->lig, f->col, dir, &lig, &col);
        f->lig = lig;
        f->col = col;
    }

    f->dir = dir;
}

/**
 * @brief Mange la case en dessous de Pacman.
 *        Augmente le score (Gomme = 10, Super Gomme = 50, Cerise = 100)
 *        Supprime la gomme ou la super gomme (cerise gérer par gererCerise)
 *        Fait varier les compteurs de gommes restantes et mangées
 */
void manger(t_plateau plateau, const t_pacman *pac, t_partie *partie){

    if (plateau[pac->lig][pac->col]==GOMME){
        partie->nbGommesMangees++;
        partie->nbGommesRestantes--;
        partie->score += GOMME_SC;
    }
    
    if (plateau[pac->lig][pac->col]==SUPER_GOMME){
        partie->nbGommesMangees++;
        partie->nbGommesRestantes--;
        partie->score += SGOMME_SC;
    }
    
    if (plateau[pac->lig][pac->col]==CERISE){
        partie->score += CERISE_SC;
    }

    plateau[pac->lig][pac->col] = VIDE;
}

/**
 * @brief Gere l'apparition de la cerise.
 *        Remet le compteur à 0 si la cerise a été mangé
 *        Fait apparaître la cerise si le nombre de gommes mangées atteint 70 ou 170
 */
void gererCerise(t_plateau plateau, t_partie *partie){

    if (plateau[CERISE_LIG][CERISE_COL] == CERISE){
        /* cerise à l'écran : le compteur diminue, elle disparaît à 0 */
        partie->dureeCerise--;
        if (partie->dureeCerise <= 0){
            partie->dureeCerise = 0;
            plateau[CERISE_LIG][CERISE_COL] = VIDE;
        }
    } else {
        /* pas de cerise (mangée ou pas encore apparue) */
        partie->dureeCerise = 0;
        if ((partie->nbApparitionsCerise == 0 && partie->nbGommesMangees >= CERISE_SEUIL_1) ||
            (partie->nbApparitionsCerise == 1 && partie->nbGommesMangees >= CERISE_SEUIL_2)){
            plateau[CERISE_LIG][CERISE_COL] = CERISE;
            partie->dureeCerise = CERISE_DUREE;
            partie->nbApparitionsCerise++;
        }
    }
}

/** @brief Retourne 1 si il y a collision entre Pacman et un fantome (superposition ou croisement) */
int collision(const t_pacman *pac, const t_fantome fantomes[]){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if ((pac->lig==fantomes[fantome].lig && pac->col==fantomes[fantome].col) ||
            (pac->lig==fantomes[fantome].ancLig && pac->col==fantomes[fantome].ancCol
                && pac->ancLig==fantomes[fantome].lig && pac->ancCol==fantomes[fantome].col)){
            return 1;
        }
    }
    return 0;
}

/* ---------- Programme principal ---------- */
int main(void){
    static char tampon[32768]; /* image tampon (environ 10Ko) */
    setvbuf(stdout, tampon, _IOFBF, sizeof(tampon));
    
    if (isatty(STDOUT_FILENO)){
        printf("\033[8;%d;%dt", TERM_LIGNES_MIN, TERM_COLONNES_MIN);
        fflush(stdout);
    }
    
    int essais = 0;
    while (!terminalAssezGrand() && essais < 10){
        pause_ms(200);
        essais++;
    }

    /* Vérifie si le terminal est assez grand : si le terminal est trop petit le jeu s'arréte */
    if (!terminalAssezGrand()){
        printf("Terminal trop petit : il faut au moins %d lignes x %d colonnes.\n", TERM_LIGNES_MIN, TERM_COLONNES_MIN);
        return EXIT_FAILURE;
    }

    t_plateau plateau;
    t_pacman pacman;
    t_fantome fantomes[NB_FANTOMES];
    t_partie partie;

    /* Initialise la position, la direction et autres attributs des personnages */
    initPersonnages(&pacman, fantomes);

    t_distances distPac; /* distance de chaque case à Pacman */

    t_entete entete = "";

    partie.iteration = 0;
    partie.partieFinie = 0;
    partie.vies = NB_VIES;
    partie.score = 0;
    partie.nbGommesMangees = 0;
    partie.dureeCerise = 0;
    partie.nbApparitionsCerise = 0;

    /* Initialisation du plateau */
    chargerPlateau(plateau, FICHIER_PLATEAU);

    /* Vérification du nombre de gomme*/
    partie.nbGommesRestantes = compterGommes(plateau);

    /* Écran de départ */
    creerEntete(entete, partie.score, partie.nbGommesRestantes, M_READY);
    effacerEcran();
    afficher(plateau, entete, partie.vies, &pacman, fantomes);

    /* Désactivation de l'écho et gestion des interruption */
    desactiverEcho();
    signal(SIGINT, gererInterruption); /* Ctrl+C */
    signal(SIGTERM, gererInterruption); /* kill, fermeture normale */

    /* Pause de 3sec */
    pause_ms(3000);

    /* Boucle de jeu : une itération = une case de déplacement */
    while (!partie.partieFinie && !g_interrompu){
        /* 1. lecture des touches (sans bloquer) */
        while (toucheFrappee()){
            char t = lireTouche();
            if (t == HAUT || t == GAUCHE || t == BAS || t == DROITE){
                pacman.dirDemandee = t;
            }
        }

        /* 2. Enregistrement des anciennes positions */
        pacman.ancLig = pacman.lig;
        pacman.ancCol = pacman.col;
        for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
            fantomes[fantome].ancLig = fantomes[fantome].lig;
            fantomes[fantome].ancCol = fantomes[fantome].col;
        }

        /* 3. déplacement de Pacman */
        deplacerPacman(plateau, &pacman);

        /* 4. déplacement des fantômes (distances calculées depuis la nouvelle position de Pacman) */
        /* Les fantômes sont plus lents : ils ne bougent pas 1 itération sur FANT_PERIODE */
        if (partie.iteration % FANT_PERIODE != FANT_PERIODE - 1){
            calculerDistances(plateau, pacman.lig, pacman.col, distPac);

            for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
                deplacerFantome(plateau, fantome, distPac, fantomes);
            }
        }
        partie.iteration++;

        /* 5. collision avec un fantôme = défaite */
        if (collision(&pacman, fantomes)){
            /* gestion des vies */
            if (partie.vies==0) {
                partie.partieFinie = 1;
            } else {
                /* nouvelle tentative (-1 vie)*/
                partie.vies--;
                initPersonnages(&pacman, fantomes); /* Réinitialisation des personnages */
                creerEntete(entete, partie.score, partie.nbGommesRestantes, M_READY);
                afficher(plateau, entete, partie.vies, &pacman, fantomes);
                pause_ms(3000); /* Pause de 3sec */
            }
        } else {
            /* Il ne faut pas que le score change, que les gommes soient mangées
        ou que la cerise apparaisse si la partie est finie */

            /* 6. manger la case actuelle (+ score) */
            manger(plateau, &pacman, &partie);

            /* 7. gestion de l'apparition de la cerise */
            gererCerise(plateau, &partie);
        }

        /* 8. si il n'y a plus de gomme alors = victoire */
        if (partie.nbGommesRestantes==0){
            partie.partieFinie = 1;
        }

        /* 9. affichage */
        if (partie.partieFinie){
            creerEntete(entete, partie.score, partie.nbGommesRestantes, M_OVER);
            /* en fin de partie, plus de personnages à l'écran */
            pacman.lig = POS_ABSENTE;
            pacman.col = POS_ABSENTE;
            for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
                fantomes[fantome].lig = POS_ABSENTE;
                fantomes[fantome].col = POS_ABSENTE;
            }
            afficher(plateau, entete, partie.vies, &pacman, fantomes);
        } else {
            creerEntete(entete, partie.score, partie.nbGommesRestantes, "");

            afficher(plateau, entete, partie.vies, &pacman, fantomes);
            pause_ms(PAUSE_MS);
        }
    }

    restaurerEcho();

    return EXIT_SUCCESS;
}
