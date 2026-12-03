#ifndef VARIAVEIS_H
#define VARIAVEIS_H

void variaveis_abrir_escopo(void); /* entra em um bloco */
void variaveis_fechar_escopo(void); /* sai do bloco */
void variaveis_declarar_local(const char *nome, int linha); /* cria variavel local */
void variaveis_atribuir(const char *nome, int linha); /* cria global se nao existir */
int variaveis_existe(const char *nome); /* procura local, global ou nativa */
int variaveis_existe_global(const char *nome); /* procura so global ou nativa */
void variaveis_imprimir(void); /* mostra a tabela */
void variaveis_liberar(void); /* libera a memoria */

#endif
