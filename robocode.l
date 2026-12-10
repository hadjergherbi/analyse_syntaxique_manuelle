%option nounput noinput

%{
/*
 Langage RoboCode - Analyseur Lexical

 Compilation :
   analyse lexicale seule :
     flex robocode.l
     gcc -Wall lex.yy.c -o lexer_test
     ./lexer_test test.rc
   avec l'analyse syntaxique (le main de ce fichier est alors ignore) :
     gcc -DSYNTAXE lex.yy.c analyse_syntaxique.c -o analyseur
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* codes des entites (258 = premier code libre, comme dans Bison) */
enum {
    TOK_ROBOT = 258, TOK_DEFINE, TOK_START, TOK_END,
    TOK_TYPE_INT, TOK_TYPE_FLOAT, TOK_TYPE_BOOL, TOK_TYPE_CHAR, TOK_TYPE_STRING, TOK_CONST,
    TOK_TRUE, TOK_FALSE,
    TOK_IF, TOK_THEN, TOK_ELSE, TOK_ENDIF,
    TOK_WHILE, TOK_DO, TOK_ENDWHILE, TOK_FOR, TOK_FROM, TOK_TO, TOK_STEP, TOK_ENDFOR, TOK_REPEAT, TOK_UNTIL,
    TOK_READ, TOK_PRINT,
    TOK_AND, TOK_OR, TOK_NOT, TOK_MOD,
    TOK_ID, TOK_INT, TOK_FLOAT, TOK_CHAR, TOK_STRING,
    TOK_ASSIGN, TOK_EQ, TOK_NEQ, TOK_LEQ, TOK_GEQ, TOK_LT, TOK_GT,
    TOK_PLUS, TOK_MINUS, TOK_MUL, TOK_DIV,
    TOK_SEMICOLON, TOK_COMMA, TOK_LPAREN, TOK_RPAREN, TOK_LBRACKET, TOK_RBRACKET,
    TOK_ERROR
};

int line_num = 1;
int col_num  = 1;
int comment_start_line = 0, comment_start_col = 0;
int nb_erreurs = 0;
const char *nom_fichier = "stdin";

void update_position(void) {
    col_num += (int)yyleng;
}

/* message d'erreur au format impose par l'enonce :
   File "Test", line 4, character 56: lexical error: ...           */
void lexical_error(const char *msg, const char *lexeme) {
    printf("File \"%s\", line %d, character %d: lexical error: %s ('%s')\n",
           nom_fichier, line_num, col_num - (int)yyleng, msg, lexeme);
    nb_erreurs++;
}

/*  table des symboles  */
typedef struct {
    char nom[260];      /* lexeme                                   */
    char code[16];      /* IDENTIFIER, INT, FLOAT, CHAR, STRING     */
    char type[8];       /* type (connu pour les constantes)         */
    int  ligne;         /* ligne de la premiere apparition          */
} Symbole;

Symbole ts[500];
int nb_symboles = 0;

int rechercher(const char *nom) {
    for (int i = 0; i < nb_symboles; i++)
        if (strcmp(ts[i].nom, nom) == 0) return i;
    return -1;
}

void inserer(const char *nom, const char *code, const char *type) {
    if (rechercher(nom) != -1 || nb_symboles >= 500) return;   /* deja present */
    strncpy(ts[nb_symboles].nom, nom, 259);
    strcpy(ts[nb_symboles].code, code);
    strcpy(ts[nb_symboles].type, type);
    ts[nb_symboles].ligne = line_num;
    nb_symboles++;
}

void afficher_ts(void) {
    printf("\n+----------------------+------------+--------+-------+\n");
    printf("| Nom                  | Code       | Type   | Ligne |\n");
    printf("+----------------------+------------+--------+-------+\n");
    for (int i = 0; i < nb_symboles; i++)
        printf("| %-20.20s | %-10s | %-6s | %5d |\n",
               ts[i].nom, ts[i].code, ts[i].type[0] ? ts[i].type : "?", ts[i].ligne);
    printf("+----------------------+------------+--------+-------+\n");
    printf("('?' : type connu apres l'analyse syntaxico-semantique)\n");
}
%}

%x COMMENT

DIGIT       [0-9]
LETTER      [a-zA-Z]
ID_CHAR     [a-zA-Z0-9_]
CAR_CHAR    [\x20-\x26\x28-\x5B\x5D-\x7E]
CAR_STRING  [\x20\x21\x23-\x5B\x5D-\x7E]
ECHAP       \\[0nt'"\\]
WHITESPACE  [ \t\r]+

%%

    /* ================= 1. COMMENTAIRES ================= */
"#".*                   { update_position(); }

"/*"                    {
                          comment_start_line = line_num;
                          comment_start_col  = col_num;
                          update_position();
                          BEGIN(COMMENT);
                        }
<COMMENT>"*/"           { update_position(); BEGIN(INITIAL); }
<COMMENT>\n             { line_num++; col_num = 1; }
<COMMENT>.              { update_position(); }
<COMMENT><<EOF>>        {
                          printf("File \"%s\", line %d, character %d: lexical error: commentaire non ferme avant la fin du fichier\n",
                                 nom_fichier, comment_start_line, comment_start_col);
                          nb_erreurs++;
                          BEGIN(INITIAL);
                          yyterminate();
                        }

    /* ================= 2. SEPARATEURS (BLANCS) ================= */
{WHITESPACE}            { update_position(); }
\n                      { line_num++; col_num = 1; }

    /* ================= 3. MOTS-CLES RESERVES (avant les identificateurs) ================= */
"ROBOT"                 { update_position(); return TOK_ROBOT; }
"DEFINE"                { update_position(); return TOK_DEFINE; }
"START"                 { update_position(); return TOK_START; }
"END"                   { update_position(); return TOK_END; }

"INT"                   { update_position(); return TOK_TYPE_INT; }
"FLOAT"                 { update_position(); return TOK_TYPE_FLOAT; }
"BOOL"                  { update_position(); return TOK_TYPE_BOOL; }
"CHAR"                  { update_position(); return TOK_TYPE_CHAR; }
"STRING"                { update_position(); return TOK_TYPE_STRING; }
"CONST"                 { update_position(); return TOK_CONST; }

"TRUE"                  { update_position(); return TOK_TRUE; }
"FALSE"                 { update_position(); return TOK_FALSE; }

"IF"                    { update_position(); return TOK_IF; }
"THEN"                  { update_position(); return TOK_THEN; }
"ELSE"                  { update_position(); return TOK_ELSE; }
"ENDIF"                 { update_position(); return TOK_ENDIF; }

"WHILE"                 { update_position(); return TOK_WHILE; }
"DO"                    { update_position(); return TOK_DO; }
"ENDWHILE"              { update_position(); return TOK_ENDWHILE; }
"FOR"                   { update_position(); return TOK_FOR; }
"FROM"                  { update_position(); return TOK_FROM; }
"TO"                    { update_position(); return TOK_TO; }
"STEP"                  { update_position(); return TOK_STEP; }
"ENDFOR"                { update_position(); return TOK_ENDFOR; }
"REPEAT"                { update_position(); return TOK_REPEAT; }
"UNTIL"                 { update_position(); return TOK_UNTIL; }

"READ"                  { update_position(); return TOK_READ; }
"PRINT"                 { update_position(); return TOK_PRINT; }

"AND"                   { update_position(); return TOK_AND; }
"OR"                    { update_position(); return TOK_OR; }
"NOT"                   { update_position(); return TOK_NOT; }
"MOD"                   { update_position(); return TOK_MOD; }

    /* ================= 4. LITTERAUX ================= */
{DIGIT}+"."{DIGIT}+     {
                          update_position();
                          inserer(yytext, "FLOAT", "FLOAT");
                          return TOK_FLOAT;
                        }

{DIGIT}+                {
                          update_position();
                          /* 32768 tolere : -32768 s'ecrit "-" puis "32768" (verifie en semantique) */
                          if (yyleng > 6 || atol(yytext) > 32768) {
                              lexical_error("constante entiere hors de la plage INT [-32768, 32767]", yytext);
                              return TOK_ERROR;
                          }
                          inserer(yytext, "INT", "INT");
                          return TOK_INT;
                        }

'({CAR_CHAR}|{ECHAP})'  {
                          update_position();
                          inserer(yytext, "CHAR", "CHAR");
                          return TOK_CHAR;
                        }

\"({CAR_STRING}|{ECHAP})*\" {
                          update_position();
                          if ((int)yyleng - 2 > 255) {
                              lexical_error("chaine de caracteres trop longue (max 255)", yytext);
                              return TOK_ERROR;
                          }
                          inserer(yytext, "STRING", "STRING");
                          return TOK_STRING;
                        }

    /* ================= 5. IDENTIFICATEURS ================= */
{LETTER}{ID_CHAR}*      {
                          update_position();
                          if ((int)yyleng > 20) {
                              lexical_error("identificateur trop long (max 20 caracteres)", yytext);
                              return TOK_ERROR;
                          }
                          inserer(yytext, "IDENTIFIER", "");
                          return TOK_ID;
                        }

    /* ================= 6. OPERATEURS ET DELIMITEURS ================= */
"<-"                    { update_position(); return TOK_ASSIGN; }
"=="                    { update_position(); return TOK_EQ; }
"!="                    { update_position(); return TOK_NEQ; }
"<="                    { update_position(); return TOK_LEQ; }
">="                    { update_position(); return TOK_GEQ; }
"<"                     { update_position(); return TOK_LT; }
">"                     { update_position(); return TOK_GT; }

"+"                     { update_position(); return TOK_PLUS; }
"-"                     { update_position(); return TOK_MINUS; }
"*"                     { update_position(); return TOK_MUL; }
"/"                     { update_position(); return TOK_DIV; }

";"                     { update_position(); return TOK_SEMICOLON; }
","                     { update_position(); return TOK_COMMA; }
"("                     { update_position(); return TOK_LPAREN; }
")"                     { update_position(); return TOK_RPAREN; }
"["                     { update_position(); return TOK_LBRACKET; }
"]"                     { update_position(); return TOK_RBRACKET; }

    /* ================= 7. ERREURS LEXICALES ================= */
{DIGIT}+({LETTER}|_){ID_CHAR}* { update_position(); lexical_error("identificateur invalide : il doit commencer par une lettre", yytext); return TOK_ERROR; }
"_"{ID_CHAR}*           { update_position(); lexical_error("identificateur invalide : il doit commencer par une lettre", yytext); return TOK_ERROR; }
{DIGIT}+"."             { update_position(); lexical_error("reel mal forme : chiffre attendu apres le point", yytext); return TOK_ERROR; }
"."{DIGIT}+             { update_position(); lexical_error("reel mal forme : partie entiere manquante", yytext); return TOK_ERROR; }
'[^'\n]*'               { update_position(); lexical_error("constante caractere invalide : un seul caractere attendu", yytext); return TOK_ERROR; }
'[^'\n]*                { update_position(); lexical_error("constante caractere non fermee", yytext); return TOK_ERROR; }
\"[^"\n]*               { update_position(); lexical_error("chaine non fermee", yytext); return TOK_ERROR; }
"="                     { update_position(); lexical_error("operateur inconnu : utiliser <- (affectation) ou == (comparaison)", yytext); return TOK_ERROR; }
"!"                     { update_position(); lexical_error("operateur inconnu : utiliser != ou NOT", yytext); return TOK_ERROR; }
.                       { update_position(); lexical_error("caractere non reconnu", yytext); return TOK_ERROR; }

%%

int yywrap(void) {
    return 1;
}

const char *token_name(int tok) {
    switch (tok) {
        case TOK_ROBOT:       return "ROBOT";
        case TOK_DEFINE:      return "DEFINE";
        case TOK_START:       return "START";
        case TOK_END:         return "END";
        case TOK_TYPE_INT:    return "TYPE_INT";
        case TOK_TYPE_FLOAT:  return "TYPE_FLOAT";
        case TOK_TYPE_BOOL:   return "TYPE_BOOL";
        case TOK_TYPE_CHAR:   return "TYPE_CHAR";
        case TOK_TYPE_STRING: return "TYPE_STRING";
        case TOK_CONST:       return "CONST";
        case TOK_TRUE:        return "TRUE";
        case TOK_FALSE:       return "FALSE";
        case TOK_IF:          return "IF";
        case TOK_THEN:        return "THEN";
        case TOK_ELSE:        return "ELSE";
        case TOK_ENDIF:       return "ENDIF";
        case TOK_WHILE:       return "WHILE";
        case TOK_DO:          return "DO";
        case TOK_ENDWHILE:    return "ENDWHILE";
        case TOK_FOR:         return "FOR";
        case TOK_FROM:        return "FROM";
        case TOK_TO:          return "TO";
        case TOK_STEP:        return "STEP";
        case TOK_ENDFOR:      return "ENDFOR";
        case TOK_REPEAT:      return "REPEAT";
        case TOK_UNTIL:       return "UNTIL";
        case TOK_READ:        return "READ";
        case TOK_PRINT:       return "PRINT";
        case TOK_AND:         return "AND";
        case TOK_OR:          return "OR";
        case TOK_NOT:         return "NOT";
        case TOK_MOD:         return "MOD";
        case TOK_ID:          return "IDENTIFIER";
        case TOK_INT:         return "INT";
        case TOK_FLOAT:       return "FLOAT";
        case TOK_CHAR:        return "CHAR";
        case TOK_STRING:      return "STRING";
        case TOK_ASSIGN:      return "ASSIGN";
        case TOK_EQ:          return "EQ";
        case TOK_NEQ:         return "NEQ";
        case TOK_LEQ:         return "LEQ";
        case TOK_GEQ:         return "GEQ";
        case TOK_LT:          return "LT";
        case TOK_GT:          return "GT";
        case TOK_PLUS:        return "PLUS";
        case TOK_MINUS:       return "MINUS";
        case TOK_MUL:         return "MUL";
        case TOK_DIV:         return "DIV";
        case TOK_SEMICOLON:   return "SEMICOLON";
        case TOK_COMMA:       return "COMMA";
        case TOK_LPAREN:      return "LPAREN";
        case TOK_RPAREN:      return "RPAREN";
        case TOK_LBRACKET:    return "LBRACKET";
        case TOK_RBRACKET:    return "RBRACKET";
        default:              return "UNKNOWN";
    }
}

#ifndef SYNTAXE   /* ce main sert seulement a tester l'analyseur lexical seul */
int main(int argc, char **argv) {
    if (argc > 1) {
        yyin = fopen(argv[1], "r");
        if (!yyin) {
            fprintf(stderr, "Impossible d'ouvrir le fichier '%s'\n", argv[1]);
            return 1;
        }
        nom_fichier = argv[1];
    } else {
        yyin = stdin;
        printf("Entrez le code RoboCode (Ctrl+D pour terminer) :\n");
    }

    int token, nb_tokens = 0;
    while ((token = yylex()) != 0) {
        if (token != TOK_ERROR) {      /* les erreurs sont deja affichees par lexical_error */
            printf("Accepte : %-12s '%s' ligne %d, colonne %d\n",
                   token_name(token), yytext, line_num, col_num - (int)yyleng);
            nb_tokens++;
        }
    }

    afficher_ts();
    printf("\nBilan : %d entites reconnues, %d erreur(s) lexicale(s).\n", nb_tokens, nb_erreurs);

    if (yyin != stdin) {
        fclose(yyin);
    }
    return 0;
}
#endif
