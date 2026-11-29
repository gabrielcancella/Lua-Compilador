#include <stdio.h>
#include <stdlib.h>

#include "compilador.h"
#include "lexer.h"
#include "erros.h"
#include "simbolos.h"
#include "variaveis.h"
#include "semantico.h"

int main(int argc, char *argv[]) {
	if (argc < 2) {
		fprintf(stderr, "Uso: %s <arquivo.lua>\n", argv[0]);
		return EXIT_FAILURE;
	}

	char *fonte = ler_arquivo(argv[1]);
	if (fonte == NULL) {
		return EXIT_FAILURE;
	}

	lexer_iniciar(fonte);
	semantico_analisar();

	simbolos_imprimir();
	printf("\n");
	variaveis_imprimir();
	printf("\n");
	erro_imprimir_tabela();

	simbolos_liberar();
	variaveis_liberar();
	free(fonte);
	return EXIT_SUCCESS;
}
