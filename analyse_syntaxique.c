/*
 Langage RoboCode - Analyse syntaxique descendante LL(1)

 Ce programme :
   1. definit la grammaire d'un sous-langage de RoboCode ;
   2. elimine la recursivite a gauche ;
   3. factorise la grammaire ;
   4. calcule les ensembles Debut et Suivant ;
   5. construit la table d'analyse LL(1) ;
   6. analyse un programme avec une pile.
 Les entites a analyser viennent de l'analyseur lexical (robocode.l),
 qui remplit aussi la table des symboles.

 Compilation :
   flex robocode.l
   gcc -DSYNTAXE lex.yy.c analyse_syntaxique.c -o analyseur
   ./analyseur test.rc
*/

#include <stdio.h>
#include <string.h>
#include <stdbool.h>

#define MAX_SYM    80     /* nombre max de symboles (terminaux + non-terminaux) */
#define MAX_REGLES 80     /* nombre max de regles                               */
#define MAX_DROITE 12     /* longueur max d'une partie droite                   */

/* ---------- ce qui vient de l'analyseur lexical (robocode.l) ---------- */
extern int yylex(void);
extern char *yytext;
extern int yyleng;
extern FILE *yyin;
extern int line_num, col_num, nb_erreurs;
extern const char *nom_fichier;
extern const char *token_name(int tok);
extern void afficher_ts(void);

/* ---------- les symboles de la grammaire ---------- */
char nom_sym[MAX_SYM][24];     /* nom de chaque symbole    */
bool terminal[MAX_SYM];        /* vrai si terminal         */
int  nb_sym = 0;

/* ---------- les regles :  gauche -> droite[0] droite[1] ... ---------- */
typedef struct {
    int gauche;
    int droite[MAX_DROITE];
    int nb;                    /* nb = 0  :  regle  X -> epsilon */
} Regle;

Regle regles[MAX_REGLES];
int nb_regles = 0;

int axiome, fin;               /* fin = le symbole '#' */

/* ---------- les resultats ---------- */
bool debut[MAX_SYM][MAX_SYM];    /* debut[X][a]   : a appartient a Debut(X)   */
bool debut_eps[MAX_SYM];         /* epsilon appartient a Debut(X)             */
bool suivant[MAX_SYM][MAX_SYM];  /* suivant[X][a] : a appartient a Suivant(X) */
int  table[MAX_SYM][MAX_SYM];    /* numero de la regle, ou -1 si erreur       */


/* =====================================================================
   1. CONSTRUCTION DE LA GRAMMAIRE
   ===================================================================== */

/* renvoie le numero du symbole, ou -1 s'il n'existe pas */
int chercher_symbole(const char *nom) {
    for (int i = 0; i < nb_sym; i++)
        if (strcmp(nom_sym[i], nom) == 0) return i;
    return -1;
}

/* renvoie le numero du symbole et le cree s'il n'existe pas
   (un symbole ecrit sans lettre minuscule est un terminal : PLUS, IDENTIFIER, #) */
int symbole(const char *nom) {
    int i = chercher_symbole(nom);
    if (i != -1) return i;

    strcpy(nom_sym[nb_sym], nom);
    terminal[nb_sym] = true;
    for (int k = 0; nom[k]; k++)
        if (nom[k] >= 'a' && nom[k] <= 'z') terminal[nb_sym] = false;
    return nb_sym++;
}

/* ajoute la regle  gauche -> droite   (droite = "" pour epsilon) */
void ajouter_regle(const char *gauche, const char *droite) {
    char copie[200], *mot;
    Regle *r = &regles[nb_regles++];

    r->gauche = symbole(gauche);
    r->nb = 0;
    strcpy(copie, droite);
    for (mot = strtok(copie, " "); mot != NULL; mot = strtok(NULL, " "))
        r->droite[r->nb++] = symbole(mot);
}

/* cree un nouveau non-terminal X' a partir de X */
int nouveau_non_terminal(int x) {
    char nom[24];
    strcpy(nom, nom_sym[x]);
    do { strcat(nom, "'"); } while (chercher_symbole(nom) != -1);
    return symbole(nom);
}

/* enleve les k premiers symboles de la partie droite d'une regle */
void enlever_debut(Regle *r, int k) {
    for (int i = 0; i < r->nb - k; i++) r->droite[i] = r->droite[i + k];
    r->nb -= k;
}

/* les transformations construisent la nouvelle grammaire dans "nouv",
   puis la recopient dans "regles" */
Regle nouv[MAX_REGLES];
int nb_nouv;

void garder(Regle r) { nouv[nb_nouv++] = r; }

void remplacer_grammaire(void) {
    for (int r = 0; r < nb_nouv; r++) regles[r] = nouv[r];
    nb_regles = nb_nouv;
}

void afficher_regle(int r) {
    printf("%s ->", nom_sym[regles[r].gauche]);
    if (regles[r].nb == 0) printf(" epsilon");
    for (int i = 0; i < regles[r].nb; i++) printf(" %s", nom_sym[regles[r].droite[i]]);
    printf("\n");
}

void afficher_grammaire(const char *titre) {
    printf("\n========== %s ==========\n", titre);
    for (int r = 0; r < nb_regles; r++) {
        printf("R%-2d : ", r);
        afficher_regle(r);
    }
}


/* =====================================================================
   2. ELIMINATION DE LA RECURSIVITE A GAUCHE (directe)
      A -> A alpha | beta    devient    A  -> beta A'
                                        A' -> alpha A' | epsilon
   ===================================================================== */

/* vrai si la regle r est de la forme  A -> A ... */
bool est_recursive(int r) {
    return regles[r].nb > 0 && regles[r].droite[0] == regles[r].gauche;
}

void eliminer_recursivite_gauche(void) {
    bool traite[MAX_SYM] = { false };
    nb_nouv = 0;

    for (int r = 0; r < nb_regles; r++) {
        int a = regles[r].gauche;
        if (traite[a]) continue;              /* les regles de A sont deja faites */
        traite[a] = true;

        /* A est-il recursif a gauche ? */
        bool recursif = false;
        for (int s = 0; s < nb_regles; s++)
            if (regles[s].gauche == a && est_recursive(s)) recursif = true;

        if (!recursif) {                      /* on recopie les regles de A */
            for (int s = 0; s < nb_regles; s++)
                if (regles[s].gauche == a) garder(regles[s]);
            continue;
        }

        int a2 = nouveau_non_terminal(a);     /* A' */

        for (int s = 0; s < nb_regles; s++)   /* A -> beta   devient  A -> beta A' */
            if (regles[s].gauche == a && !est_recursive(s)) {
                Regle R = regles[s];
                R.droite[R.nb++] = a2;
                garder(R);
            }
        for (int s = 0; s < nb_regles; s++)   /* A -> A alpha  devient  A' -> alpha A' */
            if (regles[s].gauche == a && est_recursive(s)) {
                Regle R = regles[s];
                enlever_debut(&R, 1);
                R.droite[R.nb++] = a2;
                R.gauche = a2;
                garder(R);
            }
        Regle vide = { a2, { 0 }, 0 };        /* A' -> epsilon */
        garder(vide);
    }
    remplacer_grammaire();
}


/* =====================================================================
   3. FACTORISATION A GAUCHE
      A -> x y z | x y w     devient    A  -> x y A'
                                        A' -> z | w
   ===================================================================== */

/* nombre de symboles communs au debut des regles r1 et r2 */
int prefixe_commun(int r1, int r2) {
    int k = 0;
    while (k < regles[r1].nb && k < regles[r2].nb &&
           regles[r1].droite[k] == regles[r2].droite[k])
        k++;
    return k;
}

/* factorise les regles i et j (meme non-terminal A, debut commun de k symboles) :
   A -> debut suite_i | debut suite_j   devient   A -> debut A'  et  A' -> suite_i | suite_j */
void factoriser_paire(int i, int j) {
    int k  = prefixe_commun(i, j);
    int a2 = nouveau_non_terminal(regles[i].gauche);     /* A' */
    nb_nouv = 0;

    for (int r = 0; r < nb_regles; r++) {
        if (r == j) continue;                 /* la regle j est traitee avec la regle i */
        if (r != i) { garder(regles[r]); continue; }

        Regle A = regles[i];                  /* A  -> debut A' */
        A.nb = k;
        A.droite[A.nb++] = a2;
        garder(A);

        Regle S1 = regles[i];                 /* A' -> suite_i */
        enlever_debut(&S1, k);
        S1.gauche = a2;
        garder(S1);

        Regle S2 = regles[j];                 /* A' -> suite_j */
        enlever_debut(&S2, k);
        S2.gauche = a2;
        garder(S2);
    }
    remplacer_grammaire();
}

void factoriser(void) {
    bool trouve = true;
    while (trouve) {                          /* on recommence tant qu'il en reste */
        trouve = false;
        /* chercher deux regles du meme non-terminal qui commencent pareil */
        for (int i = 0; i < nb_regles && !trouve; i++)
            for (int j = i + 1; j < nb_regles && !trouve; j++)
                if (regles[i].gauche == regles[j].gauche && prefixe_commun(i, j) > 0) {
                    factoriser_paire(i, j);
                    trouve = true;
                }
    }
}


/* =====================================================================
   4. ENSEMBLES DEBUT ET SUIVANT
   ===================================================================== */

/* Debut d'une suite de symboles X1 X2 ... Xn
   res[a] = vrai si a est dans Debut ; renvoie vrai si la suite peut donner epsilon */
bool debut_suite(int *suite, int n, bool res[]) {
    for (int i = 0; i < n; i++) {
        int x = suite[i];
        for (int a = 0; a < nb_sym; a++)
            if (debut[x][a]) res[a] = true;
        if (!debut_eps[x]) return false;   /* Xi ne disparait pas : on s'arrete */
    }
    return true;                           /* tous les Xi peuvent disparaitre */
}

/* nombre total d'elements dans les ensembles (pour savoir si un passage a ajoute quelque chose) */
int nombre_elements(void) {
    int n = 0;
    for (int x = 0; x < nb_sym; x++) {
        if (debut_eps[x]) n++;
        for (int a = 0; a < nb_sym; a++)
            if (debut[x][a] || suivant[x][a]) n++;
    }
    return n;
}

void calculer_debut(void) {
    for (int x = 0; x < nb_sym; x++)              /* Debut(a) = { a } pour un terminal */
        if (terminal[x]) debut[x][x] = true;

    int avant;
    do {                                          /* on repete tant que les ensembles grandissent */
        avant = nombre_elements();
        for (int r = 0; r < nb_regles; r++) {
            int x = regles[r].gauche;
            /* X -> alpha : Debut(alpha) est ajoute directement dans Debut(X) */
            if (debut_suite(regles[r].droite, regles[r].nb, debut[x]))
                debut_eps[x] = true;              /* alpha peut donner epsilon */
        }
    } while (nombre_elements() != avant);
}

void calculer_suivant(void) {
    suivant[axiome][fin] = true;                  /* # suit l'axiome */

    int avant;
    do {
        avant = nombre_elements();
        for (int r = 0; r < nb_regles; r++) {
            Regle *R = &regles[r];
            for (int i = 0; i < R->nb; i++) {
                int b = R->droite[i];
                if (terminal[b]) continue;

                /* A -> alpha B beta : Debut(beta) va dans Suivant(B) */
                bool eps = debut_suite(&R->droite[i + 1], R->nb - i - 1, suivant[b]);

                /* si beta peut disparaitre : Suivant(A) va dans Suivant(B) */
                if (eps)
                    for (int a = 0; a < nb_sym; a++)
                        if (suivant[R->gauche][a]) suivant[b][a] = true;
            }
        }
    } while (nombre_elements() != avant);
}

void afficher_ensembles(void) {
    printf("\n========== ENSEMBLES DEBUT ==========\n");
    for (int x = 0; x < nb_sym; x++) {
        if (terminal[x]) continue;
        printf("Debut(%s) = {", nom_sym[x]);
        for (int a = 0; a < nb_sym; a++) if (debut[x][a]) printf(" %s", nom_sym[a]);
        if (debut_eps[x]) printf(" epsilon");
        printf(" }\n");
    }
    printf("\n========== ENSEMBLES SUIVANT ==========\n");
    for (int x = 0; x < nb_sym; x++) {
        if (terminal[x]) continue;
        printf("Suivant(%s) = {", nom_sym[x]);
        for (int a = 0; a < nb_sym; a++) if (suivant[x][a]) printf(" %s", nom_sym[a]);
        printf(" }\n");
    }
}


/* =====================================================================
   5. TABLE D'ANALYSE LL(1)
      pour A -> alpha :  M[A, a] = regle  pour tout a de Debut(alpha)
                         si alpha =>* epsilon : M[A, b] = regle  pour tout b de Suivant(A)
   ===================================================================== */

bool mettre_dans_table(int a, int t, int r) {
    if (table[a][t] != -1 && table[a][t] != r) {
        printf("CONFLIT : M[%s, %s] contient R%d et R%d\n", nom_sym[a], nom_sym[t], table[a][t], r);
        return false;
    }
    table[a][t] = r;
    return true;
}

bool construire_table(void) {
    bool ll1 = true;
    for (int x = 0; x < nb_sym; x++)
        for (int t = 0; t < nb_sym; t++) table[x][t] = -1;

    for (int r = 0; r < nb_regles; r++) {
        int a = regles[r].gauche;
        bool res[MAX_SYM] = { false };
        bool eps = debut_suite(regles[r].droite, regles[r].nb, res);

        for (int t = 0; t < nb_sym; t++)
            if (res[t] && !mettre_dans_table(a, t, r)) ll1 = false;
        if (eps)
            for (int t = 0; t < nb_sym; t++)
                if (suivant[a][t] && !mettre_dans_table(a, t, r)) ll1 = false;
    }
    return ll1;
}

void afficher_table(void) {
    printf("\n========== TABLE D'ANALYSE LL(1) ==========\n");
    printf("(seules les cases remplies sont affichees, les autres sont des erreurs)\n");
    for (int x = 0; x < nb_sym; x++) {
        if (terminal[x]) continue;
        printf("%-12s:", nom_sym[x]);
        for (int t = 0; t < nb_sym; t++)
            if (table[x][t] != -1) printf("  %s->R%d", nom_sym[t], table[x][t]);
        printf("\n");
    }
}


/* =====================================================================
   6. ANALYSE D'UN PROGRAMME AVEC UNE PILE
   ===================================================================== */

int pile[300];
int sommet = -1;

void empiler(int x) { pile[++sommet] = x; }
int  depiler(void)  { return pile[sommet--]; }

/* lit l'entite suivante donnee par l'analyseur lexical
   et renvoie son numero de terminal dans la grammaire */
char lexeme[260];
int  ligne_tc, colonne_tc;

int entite_suivante(void) {
    while (1) {
        int tok = yylex();
        if (tok == 0) { strcpy(lexeme, "fin du fichier"); return fin; }

        const char *nom = token_name(tok);
        if (strcmp(nom, "UNKNOWN") == 0) continue;   /* erreur lexicale deja affichee */

        strcpy(lexeme, yytext);
        ligne_tc = line_num;
        colonne_tc = col_num - yyleng;
        return chercher_symbole(nom);                /* -1 : pas dans le sous-langage */
    }
}

void erreur_syntaxique(const char *msg) {
    printf("File \"%s\", line %d, character %d: syntax error: %s ('%s')\n",
           nom_fichier, ligne_tc, colonne_tc, msg, lexeme);
}

void afficher_pile(void) {
    char texte[600] = "";
    for (int i = 0; i <= sommet; i++) {      /* du fond vers le sommet */
        strcat(texte, nom_sym[pile[i]]);
        strcat(texte, " ");
    }
    printf("%-70s", texte);
}

bool analyser(void) {
    int tc = entite_suivante();          /* terminal courant */
    empiler(fin);
    empiler(axiome);

    printf("\n========== ANALYSE DU PROGRAMME ==========\n");
    printf("%-70s %-12s %s\n", "Pile (sommet a droite)", "Entree", "Action");

    while (1) {
        if (tc == -1) { erreur_syntaxique("entite non prevue dans le sous-langage"); return false; }

        int x = pile[sommet];
        afficher_pile();
        printf(" %-12s ", nom_sym[tc]);

        if (x == fin && tc == fin) {
            printf("Accepter\n");
            return true;
        }
        if (terminal[x]) {
            if (x == tc) {
                printf("Depiler %s et avancer\n", nom_sym[x]);
                depiler();
                tc = entite_suivante();
            } else {
                printf("Erreur\n");
                char msg[100];
                sprintf(msg, "%s inattendu, attendu : %s", nom_sym[tc], nom_sym[x]);
                erreur_syntaxique(msg);
                return false;
            }
        } else {
            int r = table[x][tc];
            if (r == -1) {
                printf("Erreur\n");
                /* message : on donne les entites attendues (cases remplies de la ligne x) */
                char msg[300];
                sprintf(msg, "%s inattendu, attendu :", nom_sym[tc]);
                for (int t = 0; t < nb_sym; t++)
                    if (table[x][t] != -1) { strcat(msg, " "); strcat(msg, nom_sym[t]); }
                erreur_syntaxique(msg);
                return false;
            }
            printf("R%d : ", r);
            afficher_regle(r);
            depiler();
            for (int i = regles[r].nb - 1; i >= 0; i--)    /* partie droite a l'envers */
                empiler(regles[r].droite[i]);
        }
    }
}


/* =====================================================================
   PROGRAMME PRINCIPAL
   ===================================================================== */

void definir_grammaire(void) {
    ajouter_regle("Programme", "ROBOT IDENTIFIER DEFINE Declarations START Instructions END");

    ajouter_regle("Declarations", "Declaration Declarations");
    ajouter_regle("Declarations", "");
    ajouter_regle("Declaration", "Type IDENTIFIER SEMICOLON");
    ajouter_regle("Declaration", "Type IDENTIFIER ASSIGN Expr SEMICOLON");
    ajouter_regle("Type", "TYPE_INT");
    ajouter_regle("Type", "TYPE_FLOAT");

    ajouter_regle("Instructions", "Instruction Instructions");
    ajouter_regle("Instructions", "");
    ajouter_regle("Instruction", "IDENTIFIER ASSIGN Expr SEMICOLON");
    ajouter_regle("Instruction", "PRINT LPAREN Expr RPAREN SEMICOLON");
    ajouter_regle("Instruction", "IF Condition THEN Instructions ENDIF SEMICOLON");
    ajouter_regle("Instruction", "IF Condition THEN Instructions ELSE Instructions ENDIF SEMICOLON");

    ajouter_regle("Condition", "Expr OpRel Expr");
    ajouter_regle("OpRel", "LT");
    ajouter_regle("OpRel", "GT");
    ajouter_regle("OpRel", "LEQ");
    ajouter_regle("OpRel", "GEQ");
    ajouter_regle("OpRel", "EQ");
    ajouter_regle("OpRel", "NEQ");

    ajouter_regle("Expr", "Expr PLUS Term");
    ajouter_regle("Expr", "Expr MINUS Term");
    ajouter_regle("Expr", "Term");
    ajouter_regle("Term", "Term MUL Factor");
    ajouter_regle("Term", "Term DIV Factor");
    ajouter_regle("Term", "Factor");
    ajouter_regle("Factor", "IDENTIFIER");
    ajouter_regle("Factor", "INT");
    ajouter_regle("Factor", "FLOAT");
    ajouter_regle("Factor", "LPAREN Expr RPAREN");

    axiome = symbole("Programme");
    fin = symbole("#");
}

int main(int argc, char **argv) {
    definir_grammaire();
    afficher_grammaire("GRAMMAIRE DE DEPART");

    eliminer_recursivite_gauche();
    afficher_grammaire("APRES ELIMINATION DE LA RECURSIVITE A GAUCHE");

    factoriser();
    afficher_grammaire("APRES FACTORISATION (LEGENDE DES REGLES)");

    calculer_debut();
    calculer_suivant();
    afficher_ensembles();

    bool ll1 = construire_table();
    afficher_table();
    if (ll1) printf("\nAucune case ne contient plus d'une regle : la grammaire est LL(1).\n");
    else     printf("\nLa table contient des conflits : la grammaire n'est pas LL(1).\n");

    /* analyse du fichier donne en argument */
    if (argc < 2) return 0;
    yyin = fopen(argv[1], "r");
    if (!yyin) { printf("Impossible d'ouvrir le fichier '%s'\n", argv[1]); return 1; }
    nom_fichier = argv[1];

    bool ok = analyser();
    fclose(yyin);

    afficher_ts();
    if (ok && nb_erreurs == 0) printf("\nProgramme syntaxiquement correct.\n");
    else printf("\nProgramme incorrect : %d erreur(s) lexicale(s), %s.\n",
                nb_erreurs, ok ? "aucune erreur syntaxique" : "1 erreur syntaxique");
    return 0;
}