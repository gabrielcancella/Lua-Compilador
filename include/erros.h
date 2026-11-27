#ifndef ERROS_H
#define ERROS_H

void erro_registrar(const char *fase, int linha, const char *lexema, const char *mensagem);
int erro_quantidade(void);
void erro_imprimir_tabela(void);

#endif
