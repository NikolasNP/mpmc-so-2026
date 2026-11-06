#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "../include/common.h"
#include "../include/shell.h"

#define MAX_TOKENS 8

/* Converte s em inteiro, rejeitando lixo como "3x" ou "". */
static int parse_int(const char *s, int *out) {
    char *fim;
    long v;
    errno = 0;
    v = strtol(s, &fim, 10);
    if (errno != 0 || fim == s || *fim != '\0' || v < INT_MIN || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

static void set_erro(comando_t *c, const char *msg) {
    c->tipo = CMD_ERRO;
    snprintf(c->erro, sizeof c->erro, "%s", msg);
}

int shell_ler(comando_t *c, int P, int paradigma) {
    char linha[256];
    char *tok[MAX_TOKENS];
    char *salva = NULL;
    int n = 0;

    memset(c, 0, sizeof *c);
    c->tipo = CMD_VAZIO;

    printf(">> ");
    fflush(stdout);

    errno = 0;
    if (!fgets(linha, sizeof linha, stdin)) {
        if (errno == EINTR) { clearerr(stdin); return SHELL_INTR; }
        return SHELL_EOF;
    }

    /* linha maior que o buffer: descarta o resto e avisa */
    if (!strchr(linha, '\n') && !feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) ;
        set_erro(c, "linha muito longa");
        return SHELL_OK;
    }

    /* o "&" no fim e aceito e ignorado (o fork ja deixa em segundo plano) */
    {
        size_t len = strlen(linha);
        while (len > 0 && (linha[len-1] == '\n' || linha[len-1] == ' ' ||
                           linha[len-1] == '\t' || linha[len-1] == '\r'))
            len--;
        if (len > 0 && linha[len-1] == '&') len--;
        linha[len] = '\0';
    }

    for (char *t = strtok_r(linha, " \t\r\n", &salva);
         t != NULL;
         t = strtok_r(NULL, " \t\r\n", &salva)) {
        if (n == MAX_TOKENS) { n++; break; }
        tok[n++] = t;
    }

    if (n == 0) return SHELL_OK;                 /* CMD_VAZIO */

    if (strcmp(tok[0], "shutdown") == 0) {
        if (n != 1) { set_erro(c, "uso: shutdown"); return SHELL_OK; }
        c->tipo = CMD_SHUTDOWN;
        return SHELL_OK;
    }

    if (strcmp(tok[0], "produz") == 0 || strcmp(tok[0], "consome") == 0) {
        int produz = (tok[0][0] == 'p');
        int idx, nm, ack;

        if (n != 4) {
            c->tipo = CMD_ERRO;
            snprintf(c->erro, sizeof c->erro, "uso: %s p n_msgs ack", tok[0]);
            return SHELL_OK;
        }
        if (parse_int(tok[1], &idx) || parse_int(tok[2], &nm) || parse_int(tok[3], &ack)) {
            set_erro(c, "p, n_msgs e ack devem ser numeros inteiros");
            return SHELL_OK;
        }
        if (nm < 1 || nm > MAX_MSGS) {
            set_erro(c, "n_msgs deve estar entre 1 e 1024");
            return SHELL_OK;
        }
        if (ack != 1 && ack != 2) {
            set_erro(c, "ack deve ser 1 (sim) ou 2 (nao)");
            return SHELL_OK;
        }
        {
            int min = produz ? 0 : 1;
            if (idx < min || idx > P) {
                c->tipo = CMD_ERRO;
                snprintf(c->erro, sizeof c->erro, "%s %d nao existe (validos: %d a %d)",
                         paradigma == PARADIGMA_MSG ? "fila" : "memoria compartilhada",
                         idx, min, P);
                return SHELL_OK;
            }
        }
        c->tipo   = produz ? CMD_PRODUZ : CMD_CONSOME;
        c->idx    = idx;
        c->n_msgs = nm;
        c->ack    = ack;
        return SHELL_OK;
    }

    c->tipo = CMD_ERRO;
    snprintf(c->erro, sizeof c->erro, "comando desconhecido: %s", tok[0]);
    return SHELL_OK;
}
