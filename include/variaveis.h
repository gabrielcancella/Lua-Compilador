#ifndef VARIAVEIS_H
#define VARIAVEIS_H

void variaveis_abrir_escopo(void);
void variaveis_fechar_escopo(void);
void variaveis_declarar_local(const char *nome, int linha);
void variaveis_atribuir(const char *nome, int linha);
int variaveis_existe(const char *nome);
int variaveis_existe_global(const char *nome);
void variaveis_imprimir(void);
void variaveis_liberar(void);

#endif
