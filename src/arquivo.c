#include <stdio.h>
#include <stdlib.h>

#include "compilador.h"

char *ler_arquivo(const char *caminho) { /* devolve o conteudo do arquivo */
	FILE *f = fopen(caminho, "rb"); // Abre o arquivo com modo leitura em byte
	if (f == NULL) { /* nao conseguiu abrir */
		perror(caminho); /* mostra o motivo do erro */
		return NULL;
	}

	fseek(f, 0, SEEK_END); /* vai ate o fim para medir o tamanho */
	long tamanho = ftell(f); /* posicao no fim = tamanho */
	rewind(f); /* volta ao inicio */

	char *buffer = malloc((size_t) tamanho + 1); /* +1 para o terminador da string */
	if (buffer == NULL) { /* faltou memoria */
		fprintf(stderr, "Sem memoria para ler %s\n", caminho);
		fclose(f); /* fecha antes de sair */
		return NULL;
	}

	size_t lidos = fread(buffer, 1, (size_t) tamanho, f); /* copia o arquivo para o buffer */
	buffer[lidos] = '\0'; /* marca o fim do texto */

	fclose(f);
	return buffer; /* quem chamou deve liberar */
}
