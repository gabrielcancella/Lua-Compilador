#ifndef SIMBOLOS_H
#define SIMBOLOS_H

#include "lexer.h"

void simbolos_adicionar(Token tk); /* guarda um token na tabela */
void simbolos_imprimir(void); /* mostra a tabela */
void simbolos_liberar(void); /* libera a memoria */

#endif
