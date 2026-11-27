#include <stdio.h>

#include "erros.h"

#define MAX_ERROS     100
#define TAM_LEXEMA_E  64
#define TAM_MENSAGEM  128

typedef struct {
	const char *fase;
	int linha;
	char lexema[TAM_LEXEMA_E];
	char mensagem[TAM_MENSAGEM];
} Erro;

static Erro erros[MAX_ERROS];
static int qtd_guardados = 0;
static int qtd_total = 0;

void erro_registrar(const char *fase, int linha, const char *lexema, const char *mensagem) {
	qtd_total++;

	if (qtd_guardados == MAX_ERROS) {
		return;
	}

	int pos = qtd_guardados++;
	while (pos > 0 && erros[pos - 1].linha > linha) {
		erros[pos] = erros[pos - 1];
		pos--;
	}

	Erro *e = &erros[pos];
	e->fase = fase;
	e->linha = linha;
	snprintf(e->lexema, sizeof(e->lexema), "%s", lexema);
	snprintf(e->mensagem, sizeof(e->mensagem), "%s", mensagem);
}

int erro_quantidade(void) {
	return qtd_total;
}

void erro_imprimir_tabela(void) {
	if (qtd_total == 0) {
		printf("Nenhum erro encontrado.\n");
		return;
	}

	printf("%-10s %-6s %-24s %s\n", "FASE", "LINHA", "LEXEMA", "MENSAGEM");
	printf("%-10s %-6s %-24s %s\n", "----", "-----", "------", "--------");

	for (int i = 0; i < qtd_guardados; i++) {
		printf("%-10s %-6d %-24s %s\n",
				erros[i].fase, erros[i].linha, erros[i].lexema, erros[i].mensagem);
	}

	if (qtd_total > qtd_guardados) {
		printf("... e mais %d erro(s) nao exibidos.\n", qtd_total - qtd_guardados);
	}
	printf("Total: %d erro(s).\n", qtd_total);
}
