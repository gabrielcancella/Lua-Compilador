#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "variaveis.h"

typedef struct {
	char nome[TAM_LEXEMA];
	int local;
	int nivel;
	int linha;
	int visivel;
} Variavel;

static const char *nativas[] = {
	"_G", "_VERSION", "arg", "assert", "collectgarbage", "coroutine", "debug",
	"dofile", "error", "getmetatable", "io", "ipairs", "load", "loadfile",
	"math", "next", "os", "package", "pairs", "pcall", "print", "rawequal",
	"rawget", "rawlen", "rawset", "require", "select", "setmetatable", "string",
	"table", "tonumber", "tostring", "type", "utf8", "xpcall",
};

#define QTD_NATIVAS (sizeof(nativas) / sizeof(nativas[0]))

static Variavel *vars = NULL;
static int qtd = 0;
static int capacidade = 0;
static int nivel_atual = 0;

static void adicionar(const char *nome, int local, int linha) {
	if (qtd == capacidade) {
		int nova_capacidade = capacidade == 0 ? 32 : capacidade * 2;
		Variavel *nova_lista = realloc(vars, (size_t) nova_capacidade * sizeof(Variavel));
		if (nova_lista == NULL) {
			fprintf(stderr, "Sem memoria para a tabela de variaveis\n");
			exit(EXIT_FAILURE);
		}
		vars = nova_lista;
		capacidade = nova_capacidade;
	}

	Variavel *v = &vars[qtd++];
	snprintf(v->nome, sizeof(v->nome), "%s", nome);
	v->local = local;
	v->nivel = local ? nivel_atual : 0;
	v->linha = linha;
	v->visivel = 1;
}

static Variavel *buscar_local(const char *nome) {
	for (int i = qtd - 1; i >= 0; i--) {
		if (vars[i].local && vars[i].visivel && strcmp(vars[i].nome, nome) == 0) {
			return &vars[i];
		}
	}
	return NULL;
}

static Variavel *buscar_global(const char *nome) {
	for (int i = 0; i < qtd; i++) {
		if (!vars[i].local && strcmp(vars[i].nome, nome) == 0) {
			return &vars[i];
		}
	}
	return NULL;
}

static int eh_nativa(const char *nome) {
	for (size_t i = 0; i < QTD_NATIVAS; i++) {
		if (strcmp(nativas[i], nome) == 0) {
			return 1;
		}
	}
	return 0;
}

void variaveis_abrir_escopo(void) {
	nivel_atual++;
}

void variaveis_fechar_escopo(void) {
	for (int i = 0; i < qtd; i++) {
		if (vars[i].local && vars[i].nivel == nivel_atual) {
			vars[i].visivel = 0;
		}
	}
	nivel_atual--;
}

void variaveis_declarar_local(const char *nome, int linha) {
	adicionar(nome, 1, linha);
}

void variaveis_atribuir(const char *nome, int linha) {
	if (buscar_local(nome) == NULL && buscar_global(nome) == NULL) {
		adicionar(nome, 0, linha);
	}
}

int variaveis_existe(const char *nome) {
	return buscar_local(nome) != NULL || variaveis_existe_global(nome);
}

int variaveis_existe_global(const char *nome) {
	return buscar_global(nome) != NULL || eh_nativa(nome);
}

void variaveis_imprimir(void) {
	if (qtd == 0) {
		printf("Nenhuma variavel declarada.\n");
		return;
	}

	printf("%-24s %-8s %-6s %s\n", "VARIAVEL", "ESCOPO", "NIVEL", "LINHA");
	printf("%-24s %-8s %-6s %s\n", "--------", "------", "-----", "-----");

	for (int i = 0; i < qtd; i++) {
		if (vars[i].local) {
			printf("%-24s %-8s %-6d %d\n", vars[i].nome, "LOCAL", vars[i].nivel, vars[i].linha);
		} else {
			printf("%-24s %-8s %-6s %d\n", vars[i].nome, "GLOBAL", "-", vars[i].linha);
		}
	}
}

void variaveis_liberar(void) {
	free(vars);
	vars = NULL;
	qtd = 0;
	capacidade = 0;
	nivel_atual = 0;
}
