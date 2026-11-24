#include <stdio.h>
#include <stdlib.h>

#include "simbolos.h"

static Token *lista = NULL;
static int qtd = 0;
static int capacidade = 0;

void simbolos_adicionar(Token tk) {
	if (qtd == capacidade) {
		int nova_capacidade = capacidade == 0 ? 64 : capacidade * 2;
		Token *nova_lista = realloc(lista, (size_t) nova_capacidade * sizeof(Token));
		if (nova_lista == NULL) {
			fprintf(stderr, "Sem memoria para a tabela de simbolos\n");
			exit(EXIT_FAILURE);
		}
		lista = nova_lista;
		capacidade = nova_capacidade;
	}
	lista[qtd++] = tk;
}

void simbolos_imprimir(void) {
	printf("%-24s %-16s %s\n", "LEXEMA", "TOKEN", "LINHA");
	printf("%-24s %-16s %s\n", "------", "-----", "-----");

	for (int i = 0; i < qtd; i++) {
		printf("%-24s %-16s %d\n", lista[i].lexema, token_nome(lista[i].tipo), lista[i].linha);
	}
}

void simbolos_liberar(void) {
	free(lista);
	lista = NULL;
	qtd = 0;
	capacidade = 0;
}
