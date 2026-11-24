#include <stdio.h>
#include <stdlib.h>

#include "compilador.h"

char *ler_arquivo(const char *caminho) {
	FILE *f = fopen(caminho, "rb"); // Abre o arquivo com modo leitura em byte
	if (f == NULL) {
		perror(caminho);
		return NULL;
	}

	fseek(f, 0, SEEK_END);
	long tamanho = ftell(f);
	rewind(f);

	char *buffer = malloc((size_t) tamanho + 1);
	if (buffer == NULL) {
		fprintf(stderr, "Sem memoria para ler %s\n", caminho);
		fclose(f);
		return NULL;
	}

	size_t lidos = fread(buffer, 1, (size_t) tamanho, f);
	buffer[lidos] = '\0';

	fclose(f);
	return buffer;
}
