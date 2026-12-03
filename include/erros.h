#ifndef ERROS_H
#define ERROS_H

void erro_registrar(const char *fase, int linha, const char *lexema, const char *mensagem); /* guarda um erro na tabela */
int erro_quantidade(void); /* total de erros encontrados */
void erro_imprimir_tabela(void); /* mostra a tabela de erros */

#endif
