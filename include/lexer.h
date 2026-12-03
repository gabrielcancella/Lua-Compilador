#ifndef LEXER_H
#define LEXER_H

#define TAM_LEXEMA 64 /* tamanho maximo do texto de um token */

typedef enum {
	TK_AND,
	TK_BREAK,
	TK_DO,
	TK_ELSE,
	TK_ELSEIF,
	TK_END,
	TK_FALSE,
	TK_FOR,
	TK_FUNCTION,
	TK_GOTO,
	TK_IF,
	TK_IN,
	TK_LOCAL,
	TK_NIL,
	TK_NOT,
	TK_OR,
	TK_REPEAT,
	TK_RETURN,
	TK_THEN,
	TK_TRUE,
	TK_UNTIL,
	TK_WHILE,

	TK_ID, /* nome de variavel ou funcao */
	TK_NUMERO,
	TK_STRING,

	TK_ATRIB, /* = */
	TK_MAIS,
	TK_MENOS,
	TK_MULT,
	TK_DIV,
	TK_DIV_INT, /* divisao inteira */
	TK_MOD, /* % */
	TK_POT, /* ^ */
	TK_TAMANHO, /* # */
	TK_CONCAT, /* .. */
	TK_IGUAL, /* == */
	TK_DIFERENTE, /* ~= */
	TK_MENOR,
	TK_MAIOR,
	TK_MENOR_IGUAL,
	TK_MAIOR_IGUAL,

	TK_ABRE_PAR,
	TK_FECHA_PAR,
	TK_ABRE_CHAVE,
	TK_FECHA_CHAVE,
	TK_ABRE_COL,
	TK_FECHA_COL,
	TK_VIRGULA,
	TK_PONTO_VIRGULA,
	TK_DOIS_PONTOS,
	TK_PONTO,
	TK_RETICENCIAS, /* ... */

	TK_EOF, /* fim do arquivo */
	TK_ERRO /* token invalido */
} TipoToken;

typedef struct {
	TipoToken tipo; /* categoria do token */
	char lexema[TAM_LEXEMA]; /* texto do token */
	int linha; /* linha onde aparece */
} Token;

void lexer_iniciar(const char *fonte); /* prepara a leitura do texto */
Token lexer_proximo(void); /* devolve o proximo token */
int lexer_vem_atribuicao(void); /* ve se o proximo e um = sem consumir */
const char *token_nome(TipoToken tipo); /* nome do token para imprimir */

#endif
