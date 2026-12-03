#include <ctype.h>
#include <string.h>

#include "lexer.h"
#include "erros.h"
#include "simbolos.h"

static const char *atual; /* posicao atual no texto fonte */
static int linha; /* linha atual */

static const struct { /* palavra e seu token */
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

#define QTD_RESERVADAS (sizeof(reservadas) / sizeof(reservadas[0])) /* quantidade de itens do vetor */

void lexer_iniciar(const char *fonte) { /* prepara a leitura do texto */
	atual = fonte;
	linha = 1; /* linhas comecam em 1 */
}

static Token criar_token(TipoToken tipo, const char *inicio, size_t tamanho, int linha_token) { /* monta um token */
	Token tk;
	tk.tipo = tipo;
	tk.linha = linha_token;

	if (tamanho > TAM_LEXEMA - 1) { /* corta lexema grande demais */
		tamanho = TAM_LEXEMA - 1; /* deixa espaco para o fim da string */
	}
	memcpy(tk.lexema, inicio, tamanho); /* copia o texto do token */
	tk.lexema[tamanho] = '\0'; /* marca o fim da string */

	for (size_t i = 0; i < tamanho; i++) {
		if (tk.lexema[i] == '\n' || tk.lexema[i] == '\r') { /* troca quebra de linha por espaco */
			tk.lexema[i] = ' ';
		}
	}

	return tk;
}

static int nivel_colchete_longo(void) { /* nivel de [[ ou [=[ (-1 se nao for) */
	const char *p = atual + 1; /* olha depois do [ sem avancar */
	while (*p == '=') { /* conta os '=' de [==[ */
		p++;
	}
	return *p == '[' ? (int) (p - atual - 1) : -1; /* nivel = qtd de =; -1 se nao for [[ */
}

static int pular_colchete_longo(int nivel) { /* avanca ate o ]] correspondente */
	atual += nivel + 2; /* pula os dois '[' e os '=' */

	while (*atual != '\0') {
		if (*atual == ']') { /* pode ser o fechamento */
			const char *p = atual + 1;
			int iguais = 0; /* conta os = do fechamento */
			while (*p == '=') {
				p++;
				iguais++;
			}
			if (*p == ']' && iguais == nivel) { /* fecha so com a mesma qtd de = */
				atual = p + 1; /* passa do ultimo ] */
				return 1; /* fechou certo */
			}
			atual = p; /* nao fechou: continua do proximo caractere */
			continue;
		}
		if (*atual == '\n') { /* conta linhas dentro do texto */
			linha++;
		}
		atual++;
	}
	return 0; /* acabou o arquivo sem fechar */
}

static void pular_comentario(void) {
	int linha_inicio = linha; /* linha para avisar em caso de erro */
	atual += 2; /* pula o -- */

	if (*atual == '[') {
		int nivel = nivel_colchete_longo(); /* ve se e comentario longo */
		if (nivel >= 0) { /* comentario longo --[[ ]] */
			if (!pular_colchete_longo(nivel)) { /* nao achou o fechamento */
				erro_registrar("LEXICO", linha_inicio, "--[[", "comentario nao fechado");
			}
			return;
		}
	}
	while (*atual != '\n' && *atual != '\0') { /* comentario comum: vai ate o fim da linha */
		atual++;
	}
}

static void pular_espacos_e_comentarios(void) { /* ignora o que nao e token */
	for (;;) {
		char c = *atual;

		if (c == '\n') { /* nova linha */
			linha++;
			atual++;
		} else if (c == ' ' || c == '\t' || c == '\r') {
			atual++;
		} else if (c == '-' && atual[1] == '-') { /* achou -- */
			pular_comentario();
		} else {
			return; /* achou o inicio de um token */
		}
	}
}

static int inicio_de_nome(char c) { /* letra ou _ */
	return isalpha((unsigned char) c) || c == '_'; /* cast evita erro com char negativo */
}

static int parte_de_nome(char c) { /* letra, numero ou _ */
	return isalnum((unsigned char) c) || c == '_';
}

static Token ler_nome(void) { /* le nome ou palavra reservada */
	const char *inicio = atual;
	while (parte_de_nome(*atual)) { /* anda ate o fim do nome */
		atual++;
	}
	size_t tamanho = (size_t) (atual - inicio); /* diferenca dos ponteiros = tamanho */

	for (size_t i = 0; i < QTD_RESERVADAS; i++) {
		if (strlen(reservadas[i].palavra) == tamanho /* mesmo tamanho evita casar so o prefixo */
				&& strncmp(reservadas[i].palavra, inicio, tamanho) == 0) { /* 0 = textos iguais */
			return criar_token(reservadas[i].tipo, inicio, tamanho, linha); /* e palavra reservada */
		}
	}
	return criar_token(TK_ID, inicio, tamanho, linha); /* nao e reservada: e um nome */
}

static int eh_digito(char c, int hexa) { /* digito decimal ou hexa */
	return hexa ? isxdigit((unsigned char) c) : isdigit((unsigned char) c); /* hexa aceita tambem de a ate f */
}

static int numero_valido(const char *p, const char *fim) { /* confere o formato do numero */
	int hexa = p[0] == '0' && (p[1] == 'x' || p[1] == 'X'); /* comeca com 0x */
	int digitos = 0; /* conta os digitos lidos */

	if (hexa) {
		p += 2; /* pula o 0x */
	}
	while (p < fim && eh_digito(*p, hexa)) { /* parte inteira */
		p++;
		digitos++;
	}
	if (p < fim && *p == '.') { /* parte decimal */
		p++;
		while (p < fim && eh_digito(*p, hexa)) {
			p++;
			digitos++;
		}
	}
	if (digitos == 0) { /* precisa de ao menos um digito */
		return 0;
	}

	if (p < fim && tolower((unsigned char) *p) == (hexa ? 'p' : 'e')) { /* expoente: p no hexa, e no decimal */
		p++;
		if (p < fim && (*p == '+' || *p == '-')) { /* sinal do expoente */
			p++;
		}
		if (p == fim || !isdigit((unsigned char) *p)) { /* expoente sem digito e invalido */
			return 0;
		}
		while (p < fim && isdigit((unsigned char) *p)) { /* digitos do expoente */
			p++;
		}
	}
	return p == fim; /* valido se leu tudo */
}

static Token ler_numero(void) { /* le um numero */
	const char *inicio = atual;
	int hexa = atual[0] == '0' && (atual[1] == 'x' || atual[1] == 'X'); /* comeca com 0x */

	while (parte_de_nome(*atual) || *atual == '.') { /* le tudo que esta grudado, ex: 3abc */
		int expoente = tolower((unsigned char) *atual) == (hexa ? 'p' : 'e'); /* e a letra do expoente? */
		atual++;
		if (expoente && (*atual == '+' || *atual == '-')) { /* sinal do expoente, ex: 1e-5 */
			atual++;
		}
	}

	size_t tamanho = (size_t) (atual - inicio);
	if (!numero_valido(inicio, atual)) { /* formato errado */
		Token tk = criar_token(TK_ERRO, inicio, tamanho, linha);
		erro_registrar("LEXICO", tk.linha, tk.lexema, "numero malformado");
		return tk;
	}
	return criar_token(TK_NUMERO, inicio, tamanho, linha);
}

static Token ler_string(void) { /* le string entre aspas */
	const char *inicio = atual;
	int linha_inicio = linha; /* linha onde a string comeca */
	char aspa = *atual; /* guarda qual aspa abriu */
	atual++; /* pula a aspa inicial */

	while (*atual != aspa) { /* anda ate a aspa que fecha */
		if (*atual == '\n' || *atual == '\0') { /* acabou a linha sem fechar */
			Token tk = criar_token(TK_ERRO, inicio, (size_t) (atual - inicio), linha_inicio);
			erro_registrar("LEXICO", tk.linha, tk.lexema, "string nao fechada");
			return tk;
		}
		if (*atual == '\\' && atual[1] != '\0') { /* escape: pula o caractere seguinte */
			atual++;
			if (*atual == '\r' && atual[1] == '\n') { /* quebra de linha do Windows */
				atual++;
			}
			if (*atual == '\n') {
				linha++; /* string continua na outra linha */
			}
		}
		atual++;
	}
	atual++; /* pula a aspa final */

	return criar_token(TK_STRING, inicio, (size_t) (atual - inicio), linha_inicio);
}

static Token ler_string_longa(int nivel) { /* le string entre [[ ]] */
	const char *inicio = atual;
	int linha_inicio = linha;

	if (!pular_colchete_longo(nivel)) { /* nao achou o fechamento */
		Token tk = criar_token(TK_ERRO, inicio, (size_t) nivel + 2, linha_inicio);
		erro_registrar("LEXICO", tk.linha, tk.lexema, "string nao fechada");
		return tk;
	}
	return criar_token(TK_STRING, inicio, (size_t) (atual - inicio), linha_inicio);
}

static Token ler_simbolo(TipoToken tipo, size_t tamanho) { /* cria o token e avanca */
	Token tk = criar_token(tipo, atual, tamanho, linha);
	atual += tamanho;
	return tk;
}

static Token ler_token(void) { /* descobre qual e o proximo token */
	pular_espacos_e_comentarios();

	char c = *atual;

	if (c == '\0') { /* fim do arquivo */
		return criar_token(TK_EOF, "", 0, linha);
	}
	if (inicio_de_nome(c)) { /* letra: nome ou reservada */
		return ler_nome();
	}
	if (isdigit((unsigned char) c) || (c == '.' && isdigit((unsigned char) atual[1]))) { /* aceita tambem .5 */
		return ler_numero();
	}
	if (c == '"' || c == '\'') { /* aspas: string */
		return ler_string();
	}
	char prox = atual[1]; /* espia o proximo caractere */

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
		int nivel = nivel_colchete_longo(); /* ve se e [[ ou so [ */
		return nivel >= 0 ? ler_string_longa(nivel) : ler_simbolo(TK_ABRE_COL, 1); /* [[ e string longa; [ e simbolo */
	}
	case '/':
		return prox == '/' ? ler_simbolo(TK_DIV_INT, 2) : ler_simbolo(TK_DIV, 1); /* // ou / */
	case '=':
		return prox == '=' ? ler_simbolo(TK_IGUAL, 2) : ler_simbolo(TK_ATRIB, 1); /* == ou = */
	case '<':
		return prox == '=' ? ler_simbolo(TK_MENOR_IGUAL, 2) : ler_simbolo(TK_MENOR, 1); /* <= ou < */
	case '>':
		return prox == '=' ? ler_simbolo(TK_MAIOR_IGUAL, 2) : ler_simbolo(TK_MAIOR, 1); /* >= ou > */
	case '~':
		if (prox == '=') { /* ~ so vale como ~= */
			return ler_simbolo(TK_DIFERENTE, 2);
		}
		break;
	case '.':
		if (prox == '.') {
			return atual[2] == '.' ? ler_simbolo(TK_RETICENCIAS, 3) : ler_simbolo(TK_CONCAT, 2); /* ... ou .. */
		}
		return ler_simbolo(TK_PONTO, 1);
	}

	atual++; /* pula o invalido para nao travar */
	Token tk = criar_token(TK_ERRO, atual - 1, 1, linha); /* caractere desconhecido */
	erro_registrar("LEXICO", tk.linha, tk.lexema, "caractere invalido");
	return tk;
}

Token lexer_proximo(void) { /* entrega o proximo token */
	Token tk = ler_token();
	if (tk.tipo != TK_ERRO && tk.tipo != TK_EOF) { /* so token valido vai para a tabela */
		simbolos_adicionar(tk); /* guarda na tabela de simbolos */
	}
	return tk;
}

int lexer_vem_atribuicao(void) { /* ve se o proximo e = sem consumir */
	pular_espacos_e_comentarios(); /* vai ate o proximo token */
	return *atual == '=' && atual[1] != '='; /* espia se vem = (e nao ==) */
}

const char *token_nome(TipoToken tipo) { /* nome do token para imprimir */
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
