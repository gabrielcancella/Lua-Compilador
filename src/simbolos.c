#include <stdio.h>
#include <stdlib.h>

#include "simbolos.h"

static Token *lista = NULL; /* vetor de tokens */
static int qtd = 0; /* quantos tem */
static int capacidade = 0; /* quantos cabem */

void simbolos_adicionar(Token tk) { /* guarda um token na tabela */
	if (qtd == capacidade) { /* lista cheia: dobra a capacidade */
		int nova_capacidade = capacidade == 0 ? 64 : capacidade * 2; /* comeca com 64 */
		Token *nova_lista = realloc(lista, (size_t) nova_capacidade * sizeof(Token)); /* aumenta mantendo os dados */
		if (nova_lista == NULL) { /* sem memoria: encerra */
			fprintf(stderr, "Sem memoria para a tabela de simbolos\n");
			exit(EXIT_FAILURE);
		}
		lista = nova_lista; /* passa a usar o vetor novo */
		capacidade = nova_capacidade;
	}
	lista[qtd++] = tk; /* guarda e soma em qtd */
}

void simbolos_imprimir(void) { /* mostra a tabela */
	printf("%-24s %-16s %s\n", "LEXEMA", "TOKEN", "LINHA");
	printf("%-24s %-16s %s\n", "------", "-----", "-----");

	for (int i = 0; i < qtd; i++) {
		printf("%-24s %-16s %d\n", lista[i].lexema, token_nome(lista[i].tipo), lista[i].linha);
	}
}

void simbolos_liberar(void) { /* libera e zera tudo */
	free(lista);
	lista = NULL;
	qtd = 0;
	capacidade = 0;
}
