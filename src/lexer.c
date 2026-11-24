#include <ctype.h>
#include <string.h>

#include "lexer.h"
#include "erros.h"
#include "simbolos.h"

static const char *atual;
static int linha;

static const struct {
	const char *palavra;
	TipoToken tipo;
} reservadas[] = {
	{ "and",      TK_AND      },
	{ "break",    TK_BREAK    },
	{ "do",       TK_DO       },
	{ "else",     TK_ELSE     },
	{ "elseif",   TK_ELSEIF   },
	{ "end",      TK_END      },
	{ "false",    TK_FALSE    },
	{ "for",      TK_FOR      },
	{ "function", TK_FUNCTION },
	{ "goto",     TK_GOTO     },
	{ "if",       TK_IF       },
	{ "in",       TK_IN       },
	{ "local",    TK_LOCAL    },
	{ "nil",      TK_NIL      },
	{ "not",      TK_NOT      },
	{ "or",       TK_OR       },
	{ "repeat",   TK_REPEAT   },
	{ "return",   TK_RETURN   },
	{ "then",     TK_THEN     },
	{ "true",     TK_TRUE     },
	{ "until",    TK_UNTIL    },
	{ "while",    TK_WHILE    },
};

#define QTD_RESERVADAS (sizeof(reservadas) / sizeof(reservadas[0]))

void lexer_iniciar(const char *fonte) {
	atual = fonte;
	linha = 1;
}

static Token criar_token(TipoToken tipo, const char *inicio, size_t tamanho, int linha_token) {
	Token tk;
	tk.tipo = tipo;
	tk.linha = linha_token;

	if (tamanho > TAM_LEXEMA - 1) {
		tamanho = TAM_LEXEMA - 1;
	}
	memcpy(tk.lexema, inicio, tamanho);
	tk.lexema[tamanho] = '\0';

	for (size_t i = 0; i < tamanho; i++) {
		if (tk.lexema[i] == '\n' || tk.lexema[i] == '\r') {
			tk.lexema[i] = ' ';
		}
	}

	return tk;
}

static int nivel_colchete_longo(void) {
	const char *p = atual + 1;
	while (*p == '=') {
		p++;
	}
	return *p == '[' ? (int) (p - atual - 1) : -1;
}

static int pular_colchete_longo(int nivel) {
	atual += nivel + 2;

	while (*atual != '\0') {
		if (*atual == ']') {
			const char *p = atual + 1;
			int iguais = 0;
			while (*p == '=') {
				p++;
				iguais++;
			}
			if (*p == ']' && iguais == nivel) {
				atual = p + 1;
				return 1;
			}
			atual = p;
			continue;
		}
		if (*atual == '\n') {
			linha++;
		}
		atual++;
	}
	return 0;
}

static void pular_comentario(void) {
	int linha_inicio = linha;
	atual += 2;

	if (*atual == '[') {
		int nivel = nivel_colchete_longo();
		if (nivel >= 0) {
			if (!pular_colchete_longo(nivel)) {
				erro_registrar("LEXICO", linha_inicio, "--[[", "comentario nao fechado");
			}
			return;
		}
	}
	while (*atual != '\n' && *atual != '\0') {
		atual++;
	}
}

static void pular_espacos_e_comentarios(void) {
	for (;;) {
		char c = *atual;

		if (c == '\n') {
			linha++;
			atual++;
		} else if (c == ' ' || c == '\t' || c == '\r') {
			atual++;
		} else if (c == '-' && atual[1] == '-') {
			pular_comentario();
		} else {
			return;
		}
	}
}

static int inicio_de_nome(char c) {
	return isalpha((unsigned char) c) || c == '_';
}

static int parte_de_nome(char c) {
	return isalnum((unsigned char) c) || c == '_';
}

static Token ler_nome(void) {
	const char *inicio = atual;
	while (parte_de_nome(*atual)) {
		atual++;
	}
	size_t tamanho = (size_t) (atual - inicio);

	for (size_t i = 0; i < QTD_RESERVADAS; i++) {
		if (strlen(reservadas[i].palavra) == tamanho
				&& strncmp(reservadas[i].palavra, inicio, tamanho) == 0) {
			return criar_token(reservadas[i].tipo, inicio, tamanho, linha);
		}
	}
	return criar_token(TK_ID, inicio, tamanho, linha);
}

static int eh_digito(char c, int hexa) {
	return hexa ? isxdigit((unsigned char) c) : isdigit((unsigned char) c);
}

static int numero_valido(const char *p, const char *fim) {
	int hexa = p[0] == '0' && (p[1] == 'x' || p[1] == 'X');
	int digitos = 0;

	if (hexa) {
		p += 2;
	}
	while (p < fim && eh_digito(*p, hexa)) {
		p++;
		digitos++;
	}
	if (p < fim && *p == '.') {
		p++;
		while (p < fim && eh_digito(*p, hexa)) {
			p++;
			digitos++;
		}
	}
	if (digitos == 0) {
		return 0;
	}

	if (p < fim && tolower((unsigned char) *p) == (hexa ? 'p' : 'e')) {
		p++;
		if (p < fim && (*p == '+' || *p == '-')) {
			p++;
		}
		if (p == fim || !isdigit((unsigned char) *p)) {
			return 0;
		}
		while (p < fim && isdigit((unsigned char) *p)) {
			p++;
		}
	}
	return p == fim;
}

static Token ler_numero(void) {
	const char *inicio = atual;
	int hexa = atual[0] == '0' && (atual[1] == 'x' || atual[1] == 'X');

	while (parte_de_nome(*atual) || *atual == '.') {
		int expoente = tolower((unsigned char) *atual) == (hexa ? 'p' : 'e');
		atual++;
		if (expoente && (*atual == '+' || *atual == '-')) {
			atual++;
		}
	}

	size_t tamanho = (size_t) (atual - inicio);
	if (!numero_valido(inicio, atual)) {
		Token tk = criar_token(TK_ERRO, inicio, tamanho, linha);
		erro_registrar("LEXICO", tk.linha, tk.lexema, "numero malformado");
		return tk;
	}
	return criar_token(TK_NUMERO, inicio, tamanho, linha);
}

static Token ler_string(void) {
	const char *inicio = atual;
	int linha_inicio = linha;
	char aspa = *atual;
	atual++;

	while (*atual != aspa) {
		if (*atual == '\n' || *atual == '\0') {
			Token tk = criar_token(TK_ERRO, inicio, (size_t) (atual - inicio), linha_inicio);
			erro_registrar("LEXICO", tk.linha, tk.lexema, "string nao fechada");
			return tk;
		}
		if (*atual == '\\' && atual[1] != '\0') {
			atual++;
			if (*atual == '\r' && atual[1] == '\n') {
				atual++;
			}
			if (*atual == '\n') {
				linha++;
			}
		}
		atual++;
	}
	atual++;

	return criar_token(TK_STRING, inicio, (size_t) (atual - inicio), linha_inicio);
}

static Token ler_string_longa(int nivel) {
	const char *inicio = atual;
	int linha_inicio = linha;

	if (!pular_colchete_longo(nivel)) {
		Token tk = criar_token(TK_ERRO, inicio, (size_t) nivel + 2, linha_inicio);
		erro_registrar("LEXICO", tk.linha, tk.lexema, "string nao fechada");
		return tk;
	}
	return criar_token(TK_STRING, inicio, (size_t) (atual - inicio), linha_inicio);
}

static Token ler_simbolo(TipoToken tipo, size_t tamanho) {
	Token tk = criar_token(tipo, atual, tamanho, linha);
	atual += tamanho;
	return tk;
}

static Token ler_token(void) {
	pular_espacos_e_comentarios();

	char c = *atual;

	if (c == '\0') {
		return criar_token(TK_EOF, "", 0, linha);
	}
	if (inicio_de_nome(c)) {
		return ler_nome();
	}
	if (isdigit((unsigned char) c) || (c == '.' && isdigit((unsigned char) atual[1]))) {
		return ler_numero();
	}
	if (c == '"' || c == '\'') {
		return ler_string();
	}
	char prox = atual[1];

	switch (c) {
	case '+': return ler_simbolo(TK_MAIS, 1);
	case '-': return ler_simbolo(TK_MENOS, 1);
	case '*': return ler_simbolo(TK_MULT, 1);
	case '%': return ler_simbolo(TK_MOD, 1);
	case '^': return ler_simbolo(TK_POT, 1);
	case '(': return ler_simbolo(TK_ABRE_PAR, 1);
	case ')': return ler_simbolo(TK_FECHA_PAR, 1);
	case '{': return ler_simbolo(TK_ABRE_CHAVE, 1);
	case '}': return ler_simbolo(TK_FECHA_CHAVE, 1);
	case ']': return ler_simbolo(TK_FECHA_COL, 1);
	case ',': return ler_simbolo(TK_VIRGULA, 1);
	case ';': return ler_simbolo(TK_PONTO_VIRGULA, 1);
	case ':': return ler_simbolo(TK_DOIS_PONTOS, 1);
	case '#': return ler_simbolo(TK_TAMANHO, 1);
	case '[': {
		int nivel = nivel_colchete_longo();
		return nivel >= 0 ? ler_string_longa(nivel) : ler_simbolo(TK_ABRE_COL, 1);
	}
	case '/':
		return prox == '/' ? ler_simbolo(TK_DIV_INT, 2) : ler_simbolo(TK_DIV, 1);
	case '=':
		return prox == '=' ? ler_simbolo(TK_IGUAL, 2) : ler_simbolo(TK_ATRIB, 1);
	case '<':
		return prox == '=' ? ler_simbolo(TK_MENOR_IGUAL, 2) : ler_simbolo(TK_MENOR, 1);
	case '>':
		return prox == '=' ? ler_simbolo(TK_MAIOR_IGUAL, 2) : ler_simbolo(TK_MAIOR, 1);
	case '~':
		if (prox == '=') {
			return ler_simbolo(TK_DIFERENTE, 2);
		}
		break;
	case '.':
		if (prox == '.') {
			return atual[2] == '.' ? ler_simbolo(TK_RETICENCIAS, 3) : ler_simbolo(TK_CONCAT, 2);
		}
		return ler_simbolo(TK_PONTO, 1);
	}

	atual++;
	Token tk = criar_token(TK_ERRO, atual - 1, 1, linha);
	erro_registrar("LEXICO", tk.linha, tk.lexema, "caractere invalido");
	return tk;
}

Token lexer_proximo(void) {
	Token tk = ler_token();
	if (tk.tipo != TK_ERRO && tk.tipo != TK_EOF) {
		simbolos_adicionar(tk);
	}
	return tk;
}

int lexer_vem_atribuicao(void) {
	pular_espacos_e_comentarios();
	return *atual == '=' && atual[1] != '=';
}

const char *token_nome(TipoToken tipo) {
	switch (tipo) {
	case TK_AND:           return "TK_AND";
	case TK_BREAK:         return "TK_BREAK";
	case TK_DO:            return "TK_DO";
	case TK_ELSE:          return "TK_ELSE";
	case TK_ELSEIF:        return "TK_ELSEIF";
	case TK_END:           return "TK_END";
	case TK_FALSE:         return "TK_FALSE";
	case TK_FOR:           return "TK_FOR";
	case TK_FUNCTION:      return "TK_FUNCTION";
	case TK_GOTO:          return "TK_GOTO";
	case TK_IF:            return "TK_IF";
	case TK_IN:            return "TK_IN";
	case TK_LOCAL:         return "TK_LOCAL";
	case TK_NIL:           return "TK_NIL";
	case TK_NOT:           return "TK_NOT";
	case TK_OR:            return "TK_OR";
	case TK_REPEAT:        return "TK_REPEAT";
	case TK_RETURN:        return "TK_RETURN";
	case TK_THEN:          return "TK_THEN";
	case TK_TRUE:          return "TK_TRUE";
	case TK_UNTIL:         return "TK_UNTIL";
	case TK_WHILE:         return "TK_WHILE";
	case TK_ID:            return "TK_ID";
	case TK_NUMERO:        return "TK_NUMERO";
	case TK_STRING:        return "TK_STRING";
	case TK_ATRIB:         return "TK_ATRIB";
	case TK_MAIS:          return "TK_MAIS";
	case TK_MENOS:         return "TK_MENOS";
	case TK_MULT:          return "TK_MULT";
	case TK_DIV:           return "TK_DIV";
	case TK_DIV_INT:       return "TK_DIV_INT";
	case TK_MOD:           return "TK_MOD";
	case TK_POT:           return "TK_POT";
	case TK_TAMANHO:       return "TK_TAMANHO";
	case TK_CONCAT:        return "TK_CONCAT";
	case TK_IGUAL:         return "TK_IGUAL";
	case TK_DIFERENTE:     return "TK_DIFERENTE";
	case TK_MENOR:         return "TK_MENOR";
	case TK_MAIOR:         return "TK_MAIOR";
	case TK_MENOR_IGUAL:   return "TK_MENOR_IGUAL";
	case TK_MAIOR_IGUAL:   return "TK_MAIOR_IGUAL";
	case TK_ABRE_PAR:      return "TK_ABRE_PAR";
	case TK_FECHA_PAR:     return "TK_FECHA_PAR";
	case TK_ABRE_CHAVE:    return "TK_ABRE_CHAVE";
	case TK_FECHA_CHAVE:   return "TK_FECHA_CHAVE";
	case TK_ABRE_COL:      return "TK_ABRE_COL";
	case TK_FECHA_COL:     return "TK_FECHA_COL";
	case TK_VIRGULA:       return "TK_VIRGULA";
	case TK_PONTO_VIRGULA: return "TK_PONTO_VIRGULA";
	case TK_DOIS_PONTOS:   return "TK_DOIS_PONTOS";
	case TK_PONTO:         return "TK_PONTO";
	case TK_RETICENCIAS:   return "TK_RETICENCIAS";
	case TK_EOF:           return "TK_EOF";
	case TK_ERRO:          return "TK_ERRO";
	}
	return "TK_DESCONHECIDO";
}
