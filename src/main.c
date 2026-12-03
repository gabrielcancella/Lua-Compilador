#include <stdio.h>
#include <stdlib.h>

#include "compilador.h"
#include "lexer.h"
#include "erros.h"
#include "simbolos.h"
#include "variaveis.h"
#include "semantico.h"

int main(int argc, char *argv[]) {
	if (argc < 2) { /* falta o nome do arquivo */
		fprintf(stderr, "Uso: %s <arquivo.lua>\n", argv[0]);
		return EXIT_FAILURE;
	}

	char *fonte = ler_arquivo(argv[1]); /* le o codigo lua */
	if (fonte == NULL) {
		return EXIT_FAILURE; /* erro ao abrir ou ler */
	}

	lexer_iniciar(fonte); /* prepara o lexer */
	semantico_analisar(); /* pede os tokens ao lexer e analisa */

	simbolos_imprimir(); /* tabela de simbolos */
	printf("\n");
	variaveis_imprimir(); /* tabela de variaveis */
	printf("\n");
	erro_imprimir_tabela(); /* tabela de erros */

	simbolos_liberar();
	variaveis_liberar();
	free(fonte); /* libera o texto lido */
	return EXIT_SUCCESS;
}
