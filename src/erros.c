#include <stdio.h>

#include "erros.h"

#define MAX_ERROS     100
#define TAM_LEXEMA_E  64
#define TAM_MENSAGEM  128

typedef struct {
	const char *fase; /* LEXICO, SINTATICO ou SEMANTICO */
	int linha;
	char lexema[TAM_LEXEMA_E];
	char mensagem[TAM_MENSAGEM];
} Erro;

static Erro erros[MAX_ERROS]; /* tabela de erros */
static int qtd_guardados = 0; /* quantos estao na tabela */
static int qtd_total = 0; /* quantos aconteceram ao todo */

void erro_registrar(const char *fase, int linha, const char *lexema, const char *mensagem) { /* guarda um erro na tabela */
	qtd_total++; /* conta mesmo se nao couber */

	if (qtd_guardados == MAX_ERROS) { /* lista cheia: so conta, nao guarda */
		return;
	}

	int pos = qtd_guardados++; /* comeca na ultima posicao livre */
	while (pos > 0 && erros[pos - 1].linha > linha) { /* insere ja ordenado por linha */
		erros[pos] = erros[pos - 1]; /* empurra o erro uma posicao a frente */
		pos--; /* recua ate achar o lugar certo */
	}

	Erro *e = &erros[pos]; /* posicao onde o erro vai ficar */
	e->fase = fase;
	e->linha = linha;
	snprintf(e->lexema, sizeof(e->lexema), "%s", lexema); /* copia sem estourar o tamanho */
	snprintf(e->mensagem, sizeof(e->mensagem), "%s", mensagem);
}

int erro_quantidade(void) { /* total de erros encontrados */
	return qtd_total;
}

void erro_imprimir_tabela(void) {
	if (qtd_total == 0) {
		printf("Nenhum erro encontrado.\n");
		return;
	}

	printf("%-10s %-6s %-24s %s\n", "FASE", "LINHA", "LEXEMA", "MENSAGEM"); /* %-10s: alinha a esquerda em 10 colunas */
	printf("%-10s %-6s %-24s %s\n", "----", "-----", "------", "--------");

	for (int i = 0; i < qtd_guardados; i++) {
		printf("%-10s %-6d %-24s %s\n",
				erros[i].fase, erros[i].linha, erros[i].lexema, erros[i].mensagem);
	}

	if (qtd_total > qtd_guardados) { /* alguns erros nao couberam na tabela */
		printf("... e mais %d erro(s) nao exibidos.\n", qtd_total - qtd_guardados); /* quantos ficaram de fora */
	}
	printf("Total: %d erro(s).\n", qtd_total);
}
