/**
 * @file pacman_v4.c
 * @brief SAE S1.01 - Pacman, version 4
 *
 * Contenu de la version 4 :
 * - Refonte graphique de l'interface (couleurs, curseur masqué, sans scintillement)
 * - Vérification de la taille du terminal
 * - Vies et réinitialisation après une collision
 * - Super gomme et état effrayé des fantômes
 * - Fantôme mort et retour à la boîte
 * - Vitesses des personnages (selon l'état des fantômes)
 * - Cible par fantôme
 * - Alternance dispersion / poursuite
 * - Sortie échelonnée
 *
 * En cours de développement :
 * - Niveaux successifs
 *
 * @author Thomas Mousseau
 * @date 22 nov. 2026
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
#define NB_SORTANTS 3

/*Identifiants des fantômes*/
#define BLINKY 0
#define PINKY  1
#define INKY   2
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

/*État d'un fantôme (voir stc_fantome)*/
#define ETAT_NORMAL   0
#define ETAT_EFFRAYE  1
#define ETAT_MORT     2

/*Mode de déplacement d'un fantôme*/
#define MODE_DISPERSION 0
#define MODE_POURSUITE  1

/*Sprite alternatif des fantômes*/
#define SPRITE_EFFRAYE 'F'
#define SPRITE_MORT    'o'

/*Tableaux*/
const char FANT_SPRITE[NB_FANTOMES] = {'B','P','I','C'}; /* Liste des sprites des fantômes */
const int FANT_LIG[NB_FANTOMES] = {BLINKY_LIG, PINKY_LIG, INKY_LIG, CLYDE_LIG}; /* lignes de départ des fantômes */
const int FANT_COL[NB_FANTOMES] = {BLINKY_COl, PINKY_COl, INKY_COl, CLYDE_COl}; /* colonnes de départ des fantômes */
const char DIR_LIST[NB_DIR] = { HAUT, GAUCHE, BAS, DROITE }; /* liste des directions possibles */

/*Coins de dispersion (hors plateau), cibles en mode dispersion*/
const int DISP_LIG[NB_FANTOMES] = { -3, -3, 31, 31 }; /* Blinky, Pinky, Inky, Clyde */
const int DISP_COL[NB_FANTOMES] = { 25, 2,  27,  0 };

/*Objet*/
#define GOMME       '.'
#define SUPER_GOMME 'O'
#define CERISE      'c'

/*Super gomme*/
#define DUREE_EFFRAYE     45  /* durée de l'effet, en itérations (6 s) */
#define EFFRAYE_CLIGNOTE  18  /* les fantômes clignotent pendant les dernières itérations de l'effet */

/*Position de la cerise*/
#define CERISE_LIG 17
#define CERISE_COL 13
/*Seuils de gommes mangées déclenchant l'apparition de la cerise*/
#define CERISE_SEUIL_1 70
#define CERISE_SEUIL_2 170
/*Durée d'apparition de la cerise (en itérations)*/
#define CERISE_DUREE 30

/*Score*/
#define GOMME_SC  10
#define SGOMME_SC 50
#define CERISE_SC 100

/*Vies de Pacman (nombre de tentatives en plus de la première)*/
#define NB_VIES         2
#define SCORE_VIE_BONUS 10000 /* score nécessaire pour gagner une nouvelle vie */

/*Durée*/
#define PAUSE_MS  150                 /* durée d'une itération en millisecondes */
#define SEC(s)    ((s) * 758 / 100)   /* conversion d'une durée du jeu d'origine (en secondes) en itérations */

/*Vitesses (en % de la vitesse de Pacman : 100 = 1 case par itération, 50 = 1 case toutes les 2 itérations,
  150 = 3 cases toutes les 2 itérations)*/
#define PROGRESSION_CASE 100  /* progression nécessaire pour avancer d'une case */
#define VITESSE_PACMAN   100
#define VITESSE_FANTOME  87   /* original (niv. 1) : fantôme 75 % / Pacman 80 % de la vitesse max = 93,75 % */
#define VITESSE_EFFRAYE  63   /* original (niv. 1) : 50 / 80 = 62,5 % */
#define VITESSE_MORT     200  /* original : yeux très rapides (valeur approximative) */

/*Durées des phases par niveau, en itérations.
  Phases paires = dispersion, impaires = poursuite ; -1 = phase infinie*/
const int PHASES_N1[8]   = {SEC(10), SEC(16), SEC(10), SEC(16), SEC(7), SEC(20),   SEC(5), -1};
const int PHASES_N2_4[8] = {SEC(10), SEC(16), SEC(10), SEC(16), SEC(7), SEC(1033), 1,      -1};
const int PHASES_N5[8]   = {SEC(7),  SEC(20), SEC(7),  SEC(20), SEC(5), SEC(1037), 1,      -1};

const int ORDRE_SORTIE[NB_SORTANTS] = { PINKY, INKY, CLYDE };

/*Seuil des compteurs individuels et global*/
/* Limite du compteur personnel : [niveau 1, niveau 2, niveau 3+][fantôme] */
const int LIMITE_INDIV[3][NB_FANTOMES] = {
    /* BLINKY PINKY INKY CLYDE */
    {  0,     30,   60,  120 },
    {  0,      0,   25,   50 },
    {  0,      0,    0,    0 }
};

/* Limite du compteur global, utilisé après une mort */
const int LIMITE_GLOBAL[NB_FANTOMES] = { 0, 7, 17, 32 };

/*Couleurs (codes ANSI)*/
#define C_RESET      "\033[0m"
#define C_MUR        "\033[94m"        /* bleu brillant */
#define C_PORTE      "\033[38;5;217m"  /* rose pale (palette 256 couleurs) */
#define C_GOMME      "\033[37m"        /* blanc */
#define C_SGOMME     "\033[1;97m"      /* blanc brillant, gras */
#define C_CERISE     "\033[1;31m"      /* rouge gras */
#define C_PACMAN     "\033[1;33m"      /* jaune gras */
#define C_EFFRAYE_1  "\033[37m"        /* blanc */
#define C_EFFRAYE_2  "\033[94m"        /* bleu brillant */
#define C_MORT       "\033[97m"        /* blanc brillant */

#define C_BANDEAU    "\033[94m"        /* bleu brillant */
#define C_TITRE      "\033[1;33m"      /* jaune gras */
#define C_ENTETE     "\033[97m"        /* blanc brillant */
#define C_ROUGE      "\033[1;31m"      /* rouge gras */

/*Message (colorés)*/
#define M_READY  C_TITRE "READY" C_RESET
#define M_OVER   C_ROUGE "GAME OVER" C_RESET
#define ENTETE_TAILLE 160
#define TITRE    "P A C M A N"
#define BANDEAU_LARGEUR (NB_COLONNES * 2)   /* largeur du plateau affiché (2 caractères par case) */
#define BANDEAU_CAR     '='

const char *FANT_COULEUR[NB_FANTOMES] = {
    "\033[31m",          /* Blinky : rouge */
    "\033[95m",          /* Pinky : rose */
    "\033[36m",          /* Inky : cyan */
    "\033[38;5;208m"     /* Clyde : orange (palette 256 couleurs)*/
};

/*Taille minimale du terminal*/
#define TERM_LIGNES_MIN  (NB_LIGNES + 9)  /* plateau + bandeau, entête et vies */
#define TERM_COLONNES_MIN BANDEAU_LARGEUR

/* ---------- Types ---------- */
typedef char tab_plateau[NB_LIGNES][NB_COLONNES];
typedef char tab_entete[ENTETE_TAILLE];
typedef int tab_distances[NB_LIGNES][NB_COLONNES];

/** @brief Pacman : position, ancienne position, directions et progression */
typedef struct {
    int lig, col;           /* position actuelle */
    int ancLig, ancCol;     /* position avant le dernier déplacement */
    char dirActuelle;       /* direction actuelle */
    char dirDemandee;       /* direction demandée par le joueur */
    int progression;        /* part de case déjà parcourue (en %), report d'une itération à l'autre */
} stc_pacman;

/** @brief Un fantôme : position, ancienne position, direction et état */
typedef struct {
    int lig, col;           /* position actuelle */
    int ancLig, ancCol;     /* position avant le dernier déplacement */
    char dir;               /* direction actuelle */
    int dehors;             /* 0 = encore dans la boîte, 1 = sorti */
    int libere;             /* 1 = autorisé à sortir */
    int etat;               /* ETAT_NORMAL, ETAT_EFFRAYE ou ETAT_MORT */
    int progression;        /* part de case déjà parcourue (en %), report d'une itération à l'autre */
} stc_fantome;

/** @brief État de la partie : score, compteurs, phases, cerise, super gomme, vies */
typedef struct {
    /* Stat Joueur */
    int score;
    int nbGommesMangees;
    int nbGommesRestantes;
    int vies;
    int nb1UP;                      /* nb de vie bonus obtenue */
    int dureeInactivite;            /* nb d'itérations pendant lesquelles Pacman n'a pas mangé de gomme*/

    /* Attribut Fantôme */
    int mode;                       /* mode de déplacement (MODE_DISPERSION / MODE_POURSUITE) */
    int indexPhase;                 /* 0..7 : pair = dispersion, impair = poursuite */
    int dureePhase;                 /* itérations restantes de la phase (-1 = infinie) */

    int compteurIndiv[NB_FANTOMES]; /* gommes mangées par fantôme (sortie échelonnée) */
    int compteurGlobal;             /* gommes mangées depuis la dernière mort */
    int globalActif;                /* 1 après une mort : le compteur global remplace les compteurs individuels */

    /* Cerise */
    int dureeCerise;         /* itérations restantes avant la disparition de la cerise */
    int nbApparitionsCerise; /* nombre de cerises déjà apparues (0, 1 ou 2) */

    /* Super Gomme */
    int dureeEffraye;        /* itérations restantes d'effet de la super gomme */
    int nbFantomesManges;    /* fantômes mangés depuis la dernière super gomme (0 à 4) */

    /* Meta Données */
    int niveau;              /* niveau de la partie */
    int iteration;           /* numéro de l'itération en cours */
    int partieFinie;         /* 1 si la partie est terminée, 0 sinon */

} stc_partie;

/* ---------- Variables globales ---------- */
static struct termios g_ancienTerm;  /* configuration d'origine du terminal */
static int g_ancienFlags;            /* drapeaux d'origine de stdin */
static volatile sig_atomic_t g_interrompu = 0; /* passe à 1 quand un signal d'interruption est reçu */



/* ---------- Prototypes ---------- */


/* ---------- Fonctions système ---------- */

/* Vérifie que le terminal est assez grand */
int terminalAssezGrand(void);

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

/* Replace le curseur en haut à gauche */
void replacerCurseur(void);



/* ---------- Plateau ---------- */

/* Charge le plateau depuis le fichier */
void chargerPlateau(tab_plateau plateau, char fichier[]);

/* Teste si la case est la porte de la boîte */
int estPorte(int lig, int col);

/* Compte les gommes et super gommes */
int compterGommes(tab_plateau plateau);

/* Initialise les attributs de la partie */
void initPartie(stc_partie *partie, tab_plateau plateau, int niveau);

/* Place Pacman et les fantômes au départ (à chaque début de niveau) */
void initPersonnages(stc_pacman *pac, stc_fantome fantomes[]);

/* Remet les compteurs de sortie de boîte à 0 */
void initSortieBoite(stc_partie *partie);

/* Initialise le compteur globale (après Mort de pacman) */
void initSortieApresMort(stc_partie *partie);

/* Donne le sprite et la couleur d'un fantôme */
void apparenceFantome(int fantome, const stc_fantome *f, const stc_partie *partie, char *car, const char **couleur);

/* Donne la couleur d'un élément du décor */
const char *couleurDecor(char car);

/* Affiche le bandeau du titre */
void afficherBandeau(void);

/* Crée l'entête (score, gommes, message) */
void creerEntete(tab_entete entete, int score, int nbGommesRestantes, char message[]);

/* Affiche tout le jeu */
void afficher(tab_plateau plateau, char entete[], stc_partie partie, const stc_pacman *pac, const stc_fantome fantomes[]);



/* ---------- Déplacements ---------- */

/* Donne la table des phases du niveau */
const int *tablePhases(int niveau);

/* Passe à la phase suivante si besoin */
void avancerPhase(stc_partie *partie, stc_fantome fantomes[]);

/* Calcule la case voisine (tunnel compris) */
void caseVoisine(int lig, int col, char dir, int *nouvLig, int *nouvCol);

/* Teste si la case est franchissable */
int estLibre(tab_plateau plateau, int lig, int col);

/* Teste si un fantôme est sur la case */
int estOccupee(int lig, int col, const stc_fantome fantomes[]);

/* Donne la direction opposée */
char directionOpposee(char dir);

/* Donne la direction vers la sortie de la boîte */
char directionSortie(int col);

/* Calcule le nombre de cases à avancer selon la vitesse */
int nbCasesAParcourir(int vitesse, int *progression);

/* Donne la vitesse d'un fantôme selon son état */
int vitesseFantome(const stc_fantome *f);

/* Déplace Pacman d'une case */
void deplacerPacman(tab_plateau plateau, stc_pacman *pac);

/* Donne la cases à n cases de devant Pacman */
void devantPacman(const stc_pacman *pac, int n, int *lig, int *col);

/* Choisit la cible que le fantôme doit suivre */
void cibleFantome(int fantome, int mode, const stc_pacman *pac, const stc_fantome fantomes[], int *cLig, int *cCol);

/* Calcule la distance de chaque case à une cible */
void calculerDistances(tab_plateau plateau, int ligCible, int colCible, tab_distances dist);

/* Ramène un fantôme mort à la boîte */
void deplacerMorts(tab_plateau plateau, stc_fantome *f, tab_distances distEntree);

/* Déplace un fantôme d'une case */
void deplacerFantome(tab_plateau plateau, int fantome, stc_partie *partie, const stc_pacman *pac, stc_fantome fantomes[], tab_distances distEntree);



/* ---------- Intéractions ---------- */

/* Pacman mange la case actuelle */
void manger(tab_plateau plateau, const stc_pacman *pac, stc_partie *partie);

/* Lance l'effet de la super gomme */
void effrayerFantomes(stc_partie *partie, stc_fantome fantomes[]);

/* Donne l'index du niveau */
int indexNiveaux(int niveau);

/* Indique la limite d'inactivite du niveau */
int limiteInactivite(int niveau);

/* Indique le prochain fantôme à sortir */
int prochainEnAttente(const stc_fantome fantomes[]);

/* Incrémente les compteurs des fantômes */
void compteurFantome(stc_partie *partie, stc_fantome fantomes[]);

/* Libére les fantômes selon leur compteur indiv */
void libererSelonCompteIndiv(stc_partie *partie, stc_fantome fantomes[]);

/* Active ou désactive l'inactivité */
void gererInactivite(stc_partie *partie, stc_fantome fantomes[]);

/* Point d'entrer de la mécanique de sortie des fantômes */
void gererSortieBoite(stc_partie *partie, stc_fantome fantomes[], int gommeMangee);

/* Fin de l'effet de la super gomme */
void calmerFantomes(stc_fantome fantomes[]);

/* Gère l'apparition de la cerise */
void gererCerise(tab_plateau plateau, stc_partie *partie);

/* Teste si un fantôme touche Pacman */
int fantomeTouchePacman(const stc_pacman *pac, const stc_fantome *f);

/* Teste la collision avec un fantôme normal */
int collision(const stc_pacman *pac, const stc_fantome fantomes[]);

/* Pacman mange les fantômes effrayés */
void mangerFantomes(const stc_pacman *pac, stc_fantome fantomes[], stc_partie *partie);

/* ---------- Programme principal ---------- */
int main(void){
    /* Tampon de sortie : chaque image est envoyée d'un bloc (évite le scintillement) */
    static char tampon[32768];
    setvbuf(stdout, tampon, _IOFBF, sizeof(tampon));

    /* Demande au terminal de se redimensionner à la taille minimale */
    if (isatty(STDOUT_FILENO)){
        printf("\033[8;%d;%dt", TERM_LIGNES_MIN, TERM_COLONNES_MIN);
        fflush(stdout);
    }

    /* Attend (2 s au maximum) que le terminal ait pris la bonne taille */
    int essais = 0;
    while (!terminalAssezGrand() && essais < 10){
        pause_ms(200);
        essais++;
    }

    /* Si le terminal est toujours trop petit, le jeu s'arrête */
    if (!terminalAssezGrand()){
        printf("Terminal trop petit : il faut au moins %d lignes x %d colonnes.\n", TERM_LIGNES_MIN, TERM_COLONNES_MIN);
        return EXIT_FAILURE;
    }

    tab_plateau plateau;
    stc_pacman pacman;
    stc_fantome fantomes[NB_FANTOMES];
    stc_partie partie;

    tab_entete entete = "";

    /* distance de chaque case à la porte de la boîte */
    tab_distances distEntree;

    /* Initialisation du plateau */
    chargerPlateau(plateau, FICHIER_PLATEAU);

    /* Initialise la partie au niveau 1 */
    initPartie(&partie, plateau, 1);

    /* Initialiser une seule fois au début de la partie */
    partie.vies = NB_VIES;
    partie.score = 0;
    partie.nb1UP = 0;

    /* Initialise la position, la direction et les autres attributs des personnages */
    initPersonnages(&pacman, fantomes);

    initSortieBoite(&partie);

    calculerDistances(plateau, PORTE_LIG - 1, PORTE_COL_1, distEntree);

    /* Écran de départ */
    creerEntete(entete, partie.score, partie.nbGommesRestantes, M_READY);
    effacerEcran();
    afficher(plateau, entete, partie, &pacman, fantomes);

    /* Désactivation de l'écho et gestion des interruptions */
    desactiverEcho();
    signal(SIGINT, gererInterruption); /* Ctrl+C */
    signal(SIGTERM, gererInterruption); /* kill, fermeture normale */

    /* Pause de 3sec */
    pause_ms(3000);

    /* Boucle de jeu : une itération dure PAUSE_MS millisecondes */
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

        /* 3. déplacement de Pacman (selon sa vitesse) */
        int nbCasesPacman = nbCasesAParcourir(VITESSE_PACMAN, &pacman.progression);
        for (int i = 0; i < nbCasesPacman; i++){
            deplacerPacman(plateau, &pacman);
        }

        /* Fin progressive de l'effet de la super gomme */
        if (partie.dureeEffraye > 0){
            partie.dureeEffraye--;
            if (partie.dureeEffraye == 0){
                calmerFantomes(fantomes);
            }
        }

        /* Gestion des changements de phases des fantômes */
        avancerPhase(&partie, fantomes);

        /* 4. déplacement des fantômes */
        for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
            int nbCasesFantome = nbCasesAParcourir(vitesseFantome(&fantomes[fantome]), &fantomes[fantome].progression);
            for (int i = 0; i < nbCasesFantome; i++){
                deplacerFantome(plateau, fantome, &partie, &pacman, fantomes, distEntree);
            }
        }
        partie.iteration++;

        /* 5. collision avec un fantôme normal : perte d'une vie ou défaite */
        if (collision(&pacman, fantomes)){
            if (partie.vies==0) {
                partie.partieFinie = 1;
            } else {
                /* nouvelle tentative (-1 vie) */
                partie.vies--;
                initPersonnages(&pacman, fantomes); /* Réinitialisation des personnages */
                partie.dureeEffraye = 0;
                partie.indexPhase = 0;
                partie.mode = MODE_DISPERSION;
                partie.dureePhase = tablePhases(partie.niveau)[0];
                initSortieApresMort(&partie); /* On initialise le système du compteur globale */
                creerEntete(entete, partie.score, partie.nbGommesRestantes, M_READY);
                afficher(plateau, entete, partie, &pacman, fantomes);
                pause_ms(3000); /* Pause de 3sec */
            }
        } else {
            /* 6. Manger l'élément sur pacman
                  Si pas de collision : Pacman peut manger fantômes, gommes et cerise.
                  (rien de tout cela en cas de collision, le score ne doit plus changer) */

            /* manger les fantômes effrayés que Pacman touche */
            mangerFantomes(&pacman, fantomes, &partie);

            /* 1 si pacman est sur une gomme ou une super gomme*/
            int gommeMangee = (plateau[pacman.lig][pacman.col] == GOMME ||
                               plateau[pacman.lig][pacman.col] == SUPER_GOMME);

            /* 1 si Pacman est sur une super gomme */
            int superGomme = (plateau[pacman.lig][pacman.col] == SUPER_GOMME);

            /* manger la case actuelle (+ score) */
            manger(plateau, &pacman, &partie);

            /* 7. Gestion de la sortie de la boîte des fantômes */
            gererSortieBoite(&partie, fantomes, gommeMangee);

            /* 8. Si Pacman a mangé une super gomme, les fantômes sont effrayés */
            if (superGomme){
                effrayerFantomes(&partie, fantomes);
            }

            /* 9. gestion de l'apparition de la cerise */
            gererCerise(plateau, &partie);
        }

        /* 10. Augment la vie de 1 tous les SCORE_VIE_BONUS (ici tous les 10000) */
        if (partie.score / SCORE_VIE_BONUS > partie.nb1UP) {
            partie.nb1UP++;
            if (partie.vies < 5) partie.vies++;
        }

        /* 11. s'il n'y a plus de gomme : on passe au niveau suivant */
        if (partie.nbGommesRestantes==0){
            chargerPlateau(plateau, FICHIER_PLATEAU);
            initPartie(&partie, plateau, partie.niveau+1);
            initPersonnages(&pacman, fantomes);
            initSortieBoite(&partie);

            creerEntete(entete, partie.score, partie.nbGommesRestantes, M_READY);
            afficher(plateau, entete, partie, &pacman, fantomes);
            pause_ms(3000);
        }

        /* 12. affichage (en fin de partie : message GAME OVER) */
        if (partie.partieFinie){
            creerEntete(entete, partie.score, partie.nbGommesRestantes, M_OVER);
            /* en fin de partie, plus de personnages à l'écran */
            pacman.lig = POS_ABSENTE;
            pacman.col = POS_ABSENTE;
            for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
                fantomes[fantome].lig = POS_ABSENTE;
                fantomes[fantome].col = POS_ABSENTE;
            }
            afficher(plateau, entete, partie, &pacman, fantomes);
        } else {
            creerEntete(entete, partie.score, partie.nbGommesRestantes, "");

            afficher(plateau, entete, partie, &pacman, fantomes);
            pause_ms(PAUSE_MS);
        }
    }

    restaurerEcho();

    return EXIT_SUCCESS;
}



/* ---------- Définition des fonctions et procédures ---------- */


/* ---------- Fonctions système ---------- */

/** @brief Retourne 1 si le terminal est assez grand pour afficher le jeu. */
int terminalAssezGrand(void){
    struct winsize taille;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &taille) == -1){
        return 1; /* taille inconnue (sortie redirigée) : on ne bloque pas */
    }
    return taille.ws_row >= TERM_LIGNES_MIN && taille.ws_col >= TERM_COLONNES_MIN;
}

/** @brief Appelée à la réception d'un signal d'interruption (Ctrl+C, kill) : demande l'arrêt de la boucle de jeu. */
void gererInterruption(int sig){
    (void)sig;
    g_interrompu = 1;
}

/** @brief Fait une pause de nbMs millisecondes. */
void pause_ms(int nbMs){
    usleep(nbMs * 1000);
}

/** @brief Désactive l'écho et le mode canonique, rend la lecture non bloquante et masque le curseur. */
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

/** @brief Restaure l'écho, le mode canonique, la lecture bloquante, les couleurs et le curseur d'origine. */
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

/** @brief Efface l'écran et replace le curseur en haut à gauche (appelée une seule fois, avant la première image). */
void effacerEcran(void){
    system("clear");
}

/** @brief Replace le curseur en haut à gauche sans effacer l'écran (utilisée à chaque image, évite le scintillement). */
void replacerCurseur(void){
    printf("\033[H");
}



/* ---------- Plateau ---------- */

/**
 * @brief Charge le plateau depuis un fichier texte (31 lignes de 28 caractères).
 * @param plateau [out] tableau à remplir
 * @param fichier nom du fichier
 */
void chargerPlateau(tab_plateau plateau, char fichier[]){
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

/** @brief Retourne 1 si la case fait partie de la porte de la boîte. */
int estPorte(int lig, int col){
    return lig == PORTE_LIG && (col == PORTE_COL_1 || col == PORTE_COL_2);
}

/**
 * @brief Compte le nombre de gommes et de super gommes.
 * @param plateau le plateau
 * @return nombre de gommes et de super gommes présentes
 */
int compterGommes(tab_plateau plateau){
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

void initPartie(stc_partie *partie, tab_plateau plateau, int niveau){
    partie->iteration = 0;
    partie->partieFinie = 0;
    partie->niveau = niveau;
    partie->indexPhase = 0;
    partie->mode = MODE_DISPERSION;
    partie->dureePhase = PHASES_N1[0];
    partie->nbGommesMangees = 0;
    partie->dureeCerise = 0;
    partie->dureeEffraye = 0;
    partie->nbApparitionsCerise = 0;
    partie->nbFantomesManges = 0;
    partie->nbGommesRestantes = compterGommes(plateau); /* Comptage des gommes à manger */
}

/**
 * @brief Initialise Pacman et les fantômes à leur position de départ.
 * @param pac [out] Pacman
 * @param fantomes [out] tableau des fantômes
 */
void initPersonnages(stc_pacman *pac, stc_fantome fantomes[]){
    pac->lig = PACMAN_LIG;
    pac->col = PACMAN_COL;

    /* Direction de Pacman */
    pac->dirActuelle = GAUCHE;   /* Pacman part vers la gauche */
    pac->dirDemandee = GAUCHE;
    pac->progression = 0;

    /* Position, direction, état et présence des fantômes */
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        fantomes[fantome].lig = FANT_LIG[fantome];
        fantomes[fantome].col = FANT_COL[fantome];
        fantomes[fantome].dir = HAUT;
        fantomes[fantome].dehors = 0; /* Les fantômes commencent dans la boîte */
        fantomes[fantome].libere = 0; /* Les fantômes ne se libére pas de la boîte */
        fantomes[fantome].etat = ETAT_NORMAL;
        fantomes[fantome].progression = 0;
    }
    fantomes[BLINKY].dehors = 1; /* Blinky commence hors de la boîte */
    fantomes[BLINKY].libere = 1; /* Puisque déjà dehors */
}

/** 
 * @brief Initialise les compteurs pour la sortie échelonnée
 *         À faire à chaque début de niveau.
 */
void initSortieBoite(stc_partie *partie){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        partie->compteurIndiv[fantome] = 0;
    }
    partie->compteurGlobal = 0;
    partie->globalActif = 0;
    partie->dureeInactivite = 0;
}

/**
 * @brief Initialise le compteur globale et l'active après une mort de pacaman.
 *        Conserve les compteurs indiv des fantômes.
 */
void initSortieApresMort(stc_partie *partie){
    partie->compteurGlobal = 0;
    partie->globalActif = 1;
    partie->dureeInactivite = 0;
}

/**
 * @brief Détermine le caractère et la couleur d'un fantôme selon son état.
 *        Un fantôme effrayé est bleu (sprite 'F') ; pendant les dernières itérations
 *        de l'effet il clignote en alternant avec son sprite normal en blanc.
 * @param fantome identifiant du fantôme
 * @param f le fantôme
 * @param partie état de la partie (durée de l'effet, itération)
 * @param car [out] caractère à afficher
 * @param couleur [out] code couleur ANSI
 */
void apparenceFantome(int fantome, const stc_fantome *f, const stc_partie *partie, char *car, const char **couleur){
    *car = FANT_SPRITE[fantome];
    *couleur = FANT_COULEUR[fantome];

    if (f->etat == ETAT_MORT){
        *car = SPRITE_MORT;
        *couleur = C_MORT;
    } else if (f->etat == ETAT_EFFRAYE){
        int clignote = partie->dureeEffraye <= EFFRAYE_CLIGNOTE && (partie->iteration / 2) % 2 == 0;

        *couleur = C_EFFRAYE_1;

        if (!clignote){
            *car = SPRITE_EFFRAYE;
            *couleur = C_EFFRAYE_2;
        }
    }
}

/** @brief Retourne le code couleur ANSI d'un élément du décor (mur, gomme, super gomme, cerise). */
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

/**
 * @brief Crée le texte de l'entête (coloré) : score, gommes restantes et message éventuel.
 * @param entete [out] texte créé
 * @param score score actuel
 * @param nbGommesRestantes nombre de gommes restantes
 * @param message message à ajouter ("" pour aucun)
 */
void creerEntete(tab_entete entete, int score, int nbGommesRestantes, char message[]){
    if (strcmp("", message)!=0){
        snprintf(entete, ENTETE_TAILLE, C_ENTETE "   SCORE : %d  |  GOMMES RESTANTES : %d |" C_RESET " %s", score, nbGommesRestantes, message);
    } else {
        snprintf(entete, ENTETE_TAILLE, C_ENTETE "   SCORE : %d  |  GOMMES RESTANTES : %d" C_RESET, score, nbGommesRestantes);
    }
}

/**
 * @brief Affiche le bandeau, l'entête, le plateau avec les 5 personnages, puis les vies restantes.
 *        L'écran n'est pas effacé : le curseur est replacé en haut pour redessiner par-dessus.
 * @param plateau le plateau (murs, gommes)
 * @param entete texte de l'entête (déjà créé par creerEntete)
 * @param partie état de la partie (vies restantes, durée de l'effet, itération)
 * @param pac Pacman
 * @param fantomes tableau des fantômes
 */
void afficher(tab_plateau plateau, char entete[], stc_partie partie,
              const stc_pacman *pac, const stc_fantome fantomes[]){

    replacerCurseur();
    afficherBandeau();
    printf("%s\033[K\n\n", entete);

    for (int lig = 0; lig < NB_LIGNES; lig++){
        for (int col = 0; col < NB_COLONNES; col++){
            char car = plateau[lig][col];
            const char *couleur = couleurDecor(car);

            /* parcours à l'envers : en cas de superposition, le dernier écrit l'emporte,
               donc la priorité d'affichage est Blinky, Pinky, Inky, Clyde, puis Pacman */
            for (int fantome = NB_FANTOMES - 1; fantome >=0; fantome--){
                if (lig == fantomes[fantome].lig && col == fantomes[fantome].col){
                    apparenceFantome(fantome, &fantomes[fantome], &partie, &car, &couleur);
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
    for (int i = 0; i < partie.vies; i++){
        printf("%s%c%s ", C_PACMAN, PACMAN, C_RESET);
    }
    printf("\033[K\n");
    printf("\033[J");
    fflush(stdout);
}



/* ---------- Déplacements ---------- */

/** @brief Retourne la table des durées de phases du niveau donné. */
const int *tablePhases(int niveau){
    if (niveau < 2){
        return PHASES_N1;
    } else if (niveau < 5){
        return PHASES_N2_4;
    } else {
        return PHASES_N5;
    }
}

/**
 * @brief Fait avancer le compteur de phase et passe à la phase suivante quand il atteint 0.
 *        Ne fait rien si les fantômes sont effrayés ou si la phase est infinie.
 *        À chaque changement de phase, les fantômes normaux qui sont dehors font demi-tour.
 */
void avancerPhase(stc_partie *partie, stc_fantome fantomes[]){
    if (partie->dureeEffraye > 0 || partie->dureePhase < 0) return;
    partie->dureePhase--;
    if (partie->dureePhase == 0){
        partie->indexPhase++;
        partie->mode = partie->indexPhase % 2;
        partie->dureePhase = tablePhases(partie->niveau)[partie->indexPhase];
        for (int f = 0; f < NB_FANTOMES; f++){
            if (fantomes[f].dehors && fantomes[f].etat == ETAT_NORMAL){
                fantomes[f].dir = directionOpposee(fantomes[f].dir);
            }
        }
    }
}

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
int estLibre(tab_plateau plateau, int lig, int col){
    return (plateau[lig][col] != MUR) && !estPorte(lig, col);
}

/** @brief Retourne 1 si la case est occupée par un fantôme (uniquement utilisé dans la boîte). */
int estOccupee(int lig, int col, const stc_fantome fantomes[]){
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
 * @brief Calcule le nombre de cases qu'un personnage parcourt à cette itération.
 *        La vitesse s'ajoute à la progression ; chaque PROGRESSION_CASE atteinte
 *        donne une case, et le reste est conservé pour les itérations suivantes.
 *        Ex : vitesse 50 -> 0, 1, 0, 1... ; vitesse 150 -> 1, 2, 1, 2...
 * @param vitesse vitesse du personnage (en % de celle de Pacman)
 * @param progression [in/out] progression du personnage
 * @return nombre de cases à parcourir (0, 1, 2...)
 */
int nbCasesAParcourir(int vitesse, int *progression){
    *progression += vitesse;
    int nbCases = *progression / PROGRESSION_CASE;
    *progression %= PROGRESSION_CASE;
    return nbCases;
}

/** @brief Retourne la vitesse d'un fantôme (en % de celle de Pacman) selon son état. */
int vitesseFantome(const stc_fantome *f){
    int vitesse = VITESSE_FANTOME;
    if (f->etat == ETAT_EFFRAYE){
        vitesse = VITESSE_EFFRAYE;
    } else if (f->etat == ETAT_MORT){
        vitesse = VITESSE_MORT;
    }
    return vitesse;
}

/**
 * @brief Déplace Pacman d'une case.
 *        On essaie d'abord la direction demandée par le joueur ; si elle est
 *        bloquée, Pacman continue dans sa direction actuelle (s'il peut).
 */
void deplacerPacman(tab_plateau plateau, stc_pacman *pac){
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

/** @brief Donne la cases à n cases de devant Pacman (ne prend pas en compte le tunnel).
 *         Reproduit le bug du jeu d'origine : direction = haut alors on décale aussi vers la gauche.
 */
void devantPacman(const stc_pacman *pac, int n, int *lig, int *col){
    *lig = pac->lig; *col = pac->col;
    if (pac->dirActuelle == HAUT)        { *lig -= n; *col -= n;}
    else if (pac->dirActuelle == BAS)    { *lig += n; }
    else if (pac->dirActuelle == GAUCHE) { *col -= n; }
    else                                 { *col += n; }
}

/** @brief Choisit la cible que le fantôme doit suivre */
void cibleFantome(int fantome, int mode, const stc_pacman *pac, const stc_fantome fantomes[], int *cLig, int *cCol){
    if (mode == MODE_DISPERSION){
        *cLig = DISP_LIG[fantome]; *cCol = DISP_COL[fantome];
        return;
    }
    if (fantome == BLINKY){
        *cLig = pac->lig; *cCol = pac->col;
    } else if (fantome == PINKY){
        devantPacman(pac, 4, cLig, cCol);
    } else if (fantome == INKY){
        int pLig, pCol;
        devantPacman(pac, 2, &pLig, &pCol);
        *cLig = 2 * pLig - fantomes[BLINKY].lig; /* vecteur Blinky -> pivot, doublé */
        *cCol = 2 * pCol - fantomes[BLINKY].col;
    } else {
        /* Distance en ligne et colone entre Pacman et Clyde */
        int dl = fantomes[CLYDE].lig - pac->lig, dc = fantomes[CLYDE].col - pac->col;
        if (dl*dl + dc*dc >= 64) { *cLig = pac->lig; *cCol = pac->col; }
        else { *cLig = DISP_LIG[CLYDE]; *cCol = DISP_COL[CLYDE]; }
    }
}

/**
 * @brief Calcule, pour chaque case, le nombre de pas pour rejoindre la cible (ligCible, colCible)
 *        en contournant les murs (parcours en largeur). Tunnel inclus.
 *        Une case inaccessible vaut -1.
 */
void calculerDistances(tab_plateau plateau, int ligCible, int colCible, tab_distances dist){
    int fileLig[NB_LIGNES * NB_COLONNES];
    int fileCol[NB_LIGNES * NB_COLONNES];
    int debut = 0, fin = 0;
    int lig, col;

    for (int l = 0; l < NB_LIGNES; l++){
        for (int c = 0; c < NB_COLONNES; c++){
            dist[l][c] = -1;
        }
    }

    dist[ligCible][colCible] = 0;
    fileLig[fin] = ligCible;
    fileCol[fin] = colCible;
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
 * @brief Déplace un fantôme mort d'une case vers l'entrée de la boîte ;
 *        une fois dans la boîte il est ressuscité.
 * @param distEntree distance de chaque case à l'entrée de la boîte
 */
void deplacerMorts(tab_plateau plateau, stc_fantome *f, tab_distances distEntree){
    int lig, col;

    /* au-dessus de la porte : on descend dans la boîte */
    if (f->lig == PORTE_LIG - 1 && (f->col == PORTE_COL_1 || f->col == PORTE_COL_2)){
        f->dir = BAS;
        f->lig++;
        return;
    }

    /* dans la porte : on finit de descendre */
    if (f->lig == PORTE_LIG && (f->col == PORTE_COL_1 || f->col == PORTE_COL_2)){
        f->dir = BAS;
        f->lig++;
        f->etat = ETAT_NORMAL;  /* ressuscité */
        f->dehors = 0;          /* il ressortira comme au début de la partie */
        f->libere = 1;          /* peut se libérer immédiatement (simplification du jeu original) */
        return;
    }

    /* sinon : la case voisine libre qui rapproche le plus de l'entrée */
    int distMin = -1;
    char meilleur = f->dir;
    for (int i = 0; i < NB_DIR; i++){
        caseVoisine(f->lig, f->col, DIR_LIST[i], &lig, &col);
        if (estLibre(plateau, lig, col) && distEntree[lig][col] != -1
            && (distMin == -1 || distEntree[lig][col] < distMin)){
            distMin = distEntree[lig][col];
            meilleur = DIR_LIST[i];
        }
    }
    f->dir = meilleur;
    caseVoisine(f->lig, f->col, f->dir, &lig, &col);
    f->lig = lig;
    f->col = col;
}

/**
 * @brief Déplace un fantôme d'une case.
 *        Choisi la direction valide qui convient à la situation puis se déplace 
 *        Dans la boîte : il rejoint la sortie.
 *        Mort : il retourne à la boîte (voir deplacerMorts).
 *        Dehors : il ne fait jamais demi-tour, sauf en cul-de-sac.
 *        - il choisi la direction à la distance minimale à sa cible
 *          (voir cibleFantome pour le choix de la cible)
 *        Effrayé : il choisit une direction au hasard.
 * @param distEntree distance de chaque case à l'entrée de la boîte
 */
void deplacerFantome(tab_plateau plateau, int fantome, stc_partie *partie,
                     const stc_pacman *pac, stc_fantome fantomes[], tab_distances distEntree){

    stc_fantome *f = &fantomes[fantome];
    char dir = f->dir;
    char dirActuelle = f->dir;
    int lig, col;
    char valides[NB_DIR];
    int nbValides = 0;

    if (!f->dehors){
        if (!f->libere) return; /* On s'arrête si le fantôme ne peut pas se libérer */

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
        if (f->etat == ETAT_MORT){
            deplacerMorts(plateau, f, distEntree);
            return;
        }

        for (int i = 0; i < NB_DIR; i++){
            caseVoisine(f->lig, f->col, DIR_LIST[i], &lig, &col);
            if (estLibre(plateau, lig, col) && DIR_LIST[i] != directionOpposee(dirActuelle)){
                valides[nbValides] = DIR_LIST[i];
                nbValides ++;
            }
        }

        if (nbValides == 0){
            dir = directionOpposee(dirActuelle);
        } else if (f->etat == ETAT_EFFRAYE) {
            dir = valides[rand() % nbValides];
        } else {
            int cLig, cCol;
            int distMin = -1;
            cibleFantome(fantome, partie->mode, pac, fantomes, &cLig, &cCol);
            
            for (int i = 0; i < nbValides; i++){
                caseVoisine(f->lig, f->col, valides[i], &lig, &col);
                int d = (lig - cLig) * (lig - cLig) + (col - cCol) * (col - cCol);

                if (distMin == -1 || d < distMin){
                    distMin = d;
                    dir = valides[i];
                }
            }
        }

        caseVoisine(f->lig, f->col, dir, &lig, &col);
        f->lig = lig;
        f->col = col;
    }

    f->dir = dir;
}



/* ---------- Intéractions ---------- */

/**
 * @brief Mange la case en dessous de Pacman.
 *        Augmente le score (Gomme = 10, Super Gomme = 50, Cerise = 100)
 *        Retire l'objet de la case (la disparition de la cerise non mangée
 *        est gérée par gererCerise).
 *        Met à jour les compteurs de gommes restantes et mangées.
 *        L'effet de la super gomme est déclenché séparément (voir effrayerFantomes).
 */
void manger(tab_plateau plateau, const stc_pacman *pac, stc_partie *partie){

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

/** @brief Lance l'effet de la super gomme : les fantômes normaux deviennent effrayés et ceux qui sont dehors font demi-tour. */
void effrayerFantomes(stc_partie *partie, stc_fantome fantomes[]){
    partie->dureeEffraye = DUREE_EFFRAYE;
    partie->nbFantomesManges = 0;

    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (fantomes[fantome].etat == ETAT_NORMAL){
            fantomes[fantome].etat = ETAT_EFFRAYE;
            if (fantomes[fantome].dehors){
                fantomes[fantome].dir = directionOpposee(fantomes[fantome].dir);
            }
        }
    }
}

/** @brief Donne l'index de table des sorties selon le niveau actuel.
 *         Index = 0 si Niveau = 1
 *         Index = 1 si Niveau = 2
 *         Index = 2 si Niveau = 3 ou +
 */
int indexNiveaux(int niveau){
    return (niveau >= 3) ? 2 : niveau - 1;
}

/** @brief Indique la limite d'inactivite de pacman (aucune gomme mangée) selon le niveau
 *         Limite d'inactivite = 4 sec si Niveau = 1-4
 *                             = 3 sec si Niveau = 5 ou +
 */
int limiteInactivite(int niveau){
    return (niveau < 5) ? SEC(4) : SEC(3);
}

/* Indique le prochain fantôme à sortir */
int prochainEnAttente(const stc_fantome fantomes[]){
    for (int fantome = 0; fantome < NB_SORTANTS; fantome++){
        if (!fantomes[ORDRE_SORTIE[fantome]].libere) return ORDRE_SORTIE[fantome];
    }
    return -1;
}

/**
 * @brief Fait avancer le compteur actif.
 *        - Compteur global (après une mort) : il compte pour tous et libère
 *          dans cet un ordre Pinky à 7, Inky à 17 et Clyde à 32 gommes mangées.
 *          Se désactive à 32 si Clyde est encore dans la boîte.
 * 
 *        - Sinon : seul le compteur indiv du prochain fantôme à sortir avance.
 * 
 *        (Fonction appelée si une gomme est mangée.)
 */
void compteurFantome(stc_partie *partie, stc_fantome fantomes[]){
    /* puisqu'une gomme a été mangée on peut réinitialiser l'inactivité */
    partie->dureeInactivite = 0;

    if (partie->globalActif){
        partie->compteurGlobal++;

        for (int f_sortant = 0; f_sortant < NB_SORTANTS; f_sortant++){
            int prochainSortant = ORDRE_SORTIE[f_sortant];
            if (partie->compteurGlobal == LIMITE_GLOBAL[prochainSortant])
                fantomes[prochainSortant].libere = 1;
        }

        if (partie->compteurGlobal == LIMITE_GLOBAL[CLYDE] && !fantomes[CLYDE].dehors)
            partie->globalActif = 0;

    } else {
        int prochainSortant = prochainEnAttente(fantomes);
        if (prochainSortant != -1)
            partie->compteurIndiv[prochainSortant]++;
    }
}

/**
 * @brief Libère les fantômes dont le compteur personnel a atteint la limite du niveau.
 */
void libererSelonCompteIndiv(stc_partie *partie, stc_fantome fantomes[]){
    if (partie->globalActif){
        return;
    }
    int prochainSortant = prochainEnAttente(fantomes);
    while (prochainSortant != -1 &&
           partie->compteurIndiv[prochainSortant] >= LIMITE_INDIV[indexNiveaux(partie->niveau)][prochainSortant]){
        fantomes[prochainSortant].libere = 1;
        prochainSortant = prochainEnAttente(fantomes);
    }
}

/**
 * @brief Fait avancer le timer d'inactivité.
 *        Quand il atteint la limite, le prochain fantôme à sortir sort de force.
 */
void gererInactivite(stc_partie *partie, stc_fantome fantomes[]){
    partie->dureeInactivite ++;

    if (partie->dureeInactivite >= limiteInactivite(partie->niveau)){
        int prochainSortant = prochainEnAttente(fantomes);
        if (prochainSortant != -1) fantomes[prochainSortant].libere = 1;
        partie->dureeInactivite = 0;
    }
}

/**
 * @brief Point d'entrée de la sortie échelonné des fantomes.
 * @param gommeMangee 1 si Pacman a mangé une gomme ou une super gomme à cette itération.
 */
void gererSortieBoite(stc_partie *partie, stc_fantome fantomes[], int gommeMangee){
    if (gommeMangee){
        compteurFantome(partie, fantomes);
    } else {
        gererInactivite(partie, fantomes);
    }
    libererSelonCompteIndiv(partie, fantomes);
}


/** @brief Fin de l'effet de la super gomme : les fantômes effrayés redeviennent normaux. */
void calmerFantomes(stc_fantome fantomes[]){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (fantomes[fantome].etat == ETAT_EFFRAYE){
            fantomes[fantome].etat = ETAT_NORMAL;
        }
    }
}

/**
 * @brief Gère l'apparition et la disparition de la cerise.
 *        Si la cerise est affichée, son compteur de durée diminue et elle disparaît à 0.
 *        Sinon (mangée ou pas encore apparue), le compteur est remis à 0 et la cerise
 *        apparaît quand le nombre de gommes mangées atteint CERISE_SEUIL_1 puis CERISE_SEUIL_2.
 */
void gererCerise(tab_plateau plateau, stc_partie *partie){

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

/** @brief Retourne 1 si le fantôme touche Pacman (superposition ou croisement). */
int fantomeTouchePacman(const stc_pacman *pac, const stc_fantome *f){
    return (pac->lig==f->lig && pac->col==f->col) ||
            (pac->lig==f->ancLig && pac->col==f->ancCol
                && pac->ancLig==f->lig && pac->ancCol==f->col);
}

/** @brief Retourne 1 si Pacman est touché par un fantôme normal (ni effrayé, ni mort). */
int collision(const stc_pacman *pac, const stc_fantome fantomes[]){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (fantomes[fantome].etat == ETAT_NORMAL && fantomeTouchePacman(pac, &fantomes[fantome])){
            return 1;
        }
    }
    return 0;
}

/** @brief Pacman mange les fantômes effrayés qu'il touche : ils meurent et rapportent 200, 400, 800 puis 1600 points. */
void mangerFantomes(const stc_pacman *pac, stc_fantome fantomes[], stc_partie *partie){
    for (int fantome = 0; fantome < NB_FANTOMES; fantome++){
        if (fantomes[fantome].etat == ETAT_EFFRAYE && fantomeTouchePacman(pac, &fantomes[fantome])){
            fantomes[fantome].etat = ETAT_MORT;
            partie->score += 200 * (1 << partie->nbFantomesManges);

            partie->nbFantomesManges++;
        }
    }
}
