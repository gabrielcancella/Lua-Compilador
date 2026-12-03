#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "variaveis.h"

typedef struct {
	char nome[TAM_LEXEMA];
	int local; /* 1 = local, 0 = global */
	int nivel; /* profundidade do bloco */
	int linha; /* linha da declaracao */
	int visivel; /* 0 = escopo ja fechou */
} Variavel;

static const char *nativas[] = { /* nomes que ja existem no lua */
	"_G", "_VERSION", "arg", "assert", "collectgarbage", "coroutine", "debug",
	"dofile", "error", "getmetatable", "io", "ipairs", "load", "loadfile",
	"math", "next", "os", "package", "pairs", "pcall", "print", "rawequal",
	"rawget", "rawlen", "rawset", "require", "select", "setmetatable", "string",
	"table", "tonumber", "tostring", "type", "utf8", "xpcall",
};

#define QTD_NATIVAS (sizeof(nativas) / sizeof(nativas[0])) /* quantidade de itens do vetor */

static Variavel *vars = NULL; /* tabela de variaveis */
static int qtd = 0;
static int capacidade = 0;
static int nivel_atual = 0; /* bloco atual (0 = fora de tudo) */

static void adicionar(const char *nome, int local, int linha) { /* poe uma variavel na tabela */
	if (qtd == capacidade) { /* lista cheia: dobra a capacidade */
		int nova_capacidade = capacidade == 0 ? 32 : capacidade * 2; /* comeca com 32 */
		Variavel *nova_lista = realloc(vars, (size_t) nova_capacidade * sizeof(Variavel)); /* aumenta mantendo os dados */
		if (nova_lista == NULL) { /* sem memoria: encerra */
			fprintf(stderr, "Sem memoria para a tabela de variaveis\n");
			exit(EXIT_FAILURE);
		}
		vars = nova_lista;
		capacidade = nova_capacidade;
	}

	Variavel *v = &vars[qtd++]; /* pega a proxima posicao livre */
	snprintf(v->nome, sizeof(v->nome), "%s", nome); /* copia sem estourar o tamanho */
	v->local = local;
	v->nivel = local ? nivel_atual : 0; /* global fica sempre no nivel 0 */
	v->linha = linha;
	v->visivel = 1; /* comeca visivel */
}

static Variavel *buscar_local(const char *nome) { /* procura uma local ativa */
	for (int i = qtd - 1; i >= 0; i--) { /* de tras para frente: acha a mais interna */
		if (vars[i].local && vars[i].visivel && strcmp(vars[i].nome, nome) == 0) { /* strcmp 0 = nomes iguais */
			return &vars[i]; /* devolve o endereco da variavel */
		}
	}
	return NULL; /* nao achou */
}

static Variavel *buscar_global(const char *nome) { /* procura uma global */
	for (int i = 0; i < qtd; i++) {
		if (!vars[i].local && strcmp(vars[i].nome, nome) == 0) { /* nao local = global */
			return &vars[i];
		}
	}
	return NULL;
}

static int eh_nativa(const char *nome) { /* nome que ja vem no lua? */
	for (size_t i = 0; i < QTD_NATIVAS; i++) {
		if (strcmp(nativas[i], nome) == 0) {
			return 1;
		}
	}
	return 0;
}

void variaveis_abrir_escopo(void) {
	nivel_atual++; /* entra um nivel */
}

void variaveis_fechar_escopo(void) {
	for (int i = 0; i < qtd; i++) {
		if (vars[i].local && vars[i].nivel == nivel_atual) { /* locais do escopo que esta fechando */
			vars[i].visivel = 0; /* so esconde, pois ainda sera impressa */
		}
	}
	nivel_atual--; /* volta um nivel */
}

void variaveis_declarar_local(const char *nome, int linha) {
	adicionar(nome, 1, linha); /* 1 = local */
}

void variaveis_atribuir(const char *nome, int linha) {
	if (buscar_local(nome) == NULL && buscar_global(nome) == NULL) { /* nome novo sem local vira global */
		adicionar(nome, 0, linha); /* 0 = global */
	}
}

int variaveis_existe(const char *nome) {
	return buscar_local(nome) != NULL || variaveis_existe_global(nome); /* local, global ou nativa */
}

int variaveis_existe_global(const char *nome) {
	return buscar_global(nome) != NULL || eh_nativa(nome); /* global ou nativa */
}

void variaveis_imprimir(void) {
	if (qtd == 0) {
		printf("Nenhuma variavel declarada.\n");
		return;
	}

	printf("%-24s %-8s %-6s %s\n", "VARIAVEL", "ESCOPO", "NIVEL", "LINHA");
	printf("%-24s %-8s %-6s %s\n", "--------", "------", "-----", "-----");

	for (int i = 0; i < qtd; i++) {
		if (vars[i].local) { /* local mostra o nivel */
			printf("%-24s %-8s %-6d %d\n", vars[i].nome, "LOCAL", vars[i].nivel, vars[i].linha);
		} else {
			printf("%-24s %-8s %-6s %d\n", vars[i].nome, "GLOBAL", "-", vars[i].linha); /* global nao tem nivel */
		}
	}
}

void variaveis_liberar(void) {
	free(vars); /* libera a tabela */
	vars = NULL;
	qtd = 0;
	capacidade = 0;
	nivel_atual = 0;
}
