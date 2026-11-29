#include <stdio.h>
#include <stdlib.h>

#include "semantico.h"
#include "lexer.h"
#include "variaveis.h"
#include "erros.h"

#define MAX_NOMES     32
#define TAM_MENSAGEM  128

typedef enum {
	PREFIXO_NOME,
	PREFIXO_CAMPO,
	PREFIXO_CHAMADA,
	PREFIXO_PARENTESES
} TipoPrefixo;

static Token tk;
static int linha_anterior;
static int linha_bloco;

static int ifs_abertos;
static int repeats_abertos;
static int lacos_abertos;
static int funcoes_abertas;
static int aceita_reticencias;

static Token *pendentes = NULL;
static int qtd_pendentes = 0;
static int capacidade_pendentes = 0;

static void comando(void);
static int expressao(void);
static int corpo_funcao(int linha_function, int metodo);

static void avancar(void) {
	linha_anterior = tk.linha;
	tk = lexer_proximo();
}

static int erro_sintatico(const char *mensagem) {
	if (tk.tipo != TK_ERRO) {
		erro_registrar("SINTATICO", tk.linha, tk.tipo == TK_EOF ? "EOF" : tk.lexema, mensagem);
	}
	return 0;
}

static int exigir(TipoToken tipo, const char *mensagem) {
	if (tk.tipo != tipo) {
		return erro_sintatico(mensagem);
	}
	avancar();
	return 1;
}

static int eh_palavra_de_fechamento(TipoToken tipo) {
	return tipo == TK_END || tipo == TK_ELSE || tipo == TK_ELSEIF || tipo == TK_UNTIL;
}

static void sincronizar(void) {
	int linha = linha_anterior;
	while (tk.tipo != TK_EOF && tk.linha == linha) {
		if (linha == linha_bloco && eh_palavra_de_fechamento(tk.tipo)) {
			return;
		}
		avancar();
	}
}

static void usar_variavel(Token nome) {
	if (variaveis_existe(nome.lexema)) {
		return;
	}
	if (funcoes_abertas == 0) {
		erro_registrar("SEMANTICO", nome.linha, nome.lexema, "variavel nao declarada");
		return;
	}

	if (qtd_pendentes == capacidade_pendentes) {
		int nova_capacidade = capacidade_pendentes == 0 ? 32 : capacidade_pendentes * 2;
		Token *nova_lista = realloc(pendentes, (size_t) nova_capacidade * sizeof(Token));
		if (nova_lista == NULL) {
			fprintf(stderr, "Sem memoria para a analise semantica\n");
			exit(EXIT_FAILURE);
		}
		pendentes = nova_lista;
		capacidade_pendentes = nova_capacidade;
	}
	pendentes[qtd_pendentes++] = nome;
}

static void verificar_pendentes(void) {
	for (int i = 0; i < qtd_pendentes; i++) {
		if (!variaveis_existe_global(pendentes[i].lexema)) {
			erro_registrar("SEMANTICO", pendentes[i].linha, pendentes[i].lexema, "variavel nao declarada");
		}
	}
	free(pendentes);
	pendentes = NULL;
	qtd_pendentes = 0;
	capacidade_pendentes = 0;
}

static int eh_operador_binario(TipoToken tipo) {
	switch (tipo) {
	case TK_MAIS:
	case TK_MENOS:
	case TK_MULT:
	case TK_DIV:
	case TK_DIV_INT:
	case TK_MOD:
	case TK_POT:
	case TK_CONCAT:
	case TK_IGUAL:
	case TK_DIFERENTE:
	case TK_MENOR:
	case TK_MAIOR:
	case TK_MENOR_IGUAL:
	case TK_MAIOR_IGUAL:
	case TK_AND:
	case TK_OR:
		return 1;
	default:
		return 0;
	}
}

static int lista_expressoes(void) {
	int qtd = 0;
	for (;;) {
		if (!expressao()) {
			return 0;
		}
		qtd++;
		if (tk.tipo != TK_VIRGULA) {
			return qtd;
		}
		avancar();
	}
}

static int indice(void) {
	avancar();
	return expressao() && exigir(TK_FECHA_COL, "']' esperado");
}

static int tabela(void) {
	avancar();

	while (tk.tipo != TK_FECHA_CHAVE) {
		if (tk.tipo == TK_ABRE_COL) {
			if (!indice() || !exigir(TK_ATRIB, "'=' esperado") || !expressao()) {
				return 0;
			}
		} else if (tk.tipo == TK_ID && lexer_vem_atribuicao()) {
			avancar();
			avancar();
			if (!expressao()) {
				return 0;
			}
		} else if (!expressao()) {
			return 0;
		}

		if (tk.tipo == TK_VIRGULA || tk.tipo == TK_PONTO_VIRGULA) {
			avancar();
		} else if (tk.tipo != TK_FECHA_CHAVE) {
			return erro_sintatico("'}' esperado");
		}
	}
	avancar();
	return 1;
}

static int argumentos(void) {
	if (tk.tipo == TK_STRING) {
		avancar();
		return 1;
	}
	if (tk.tipo == TK_ABRE_CHAVE) {
		return tabela();
	}
	if (!exigir(TK_ABRE_PAR, "argumentos da chamada esperados")) {
		return 0;
	}
	if (tk.tipo != TK_FECHA_PAR && !lista_expressoes()) {
		return 0;
	}
	return exigir(TK_FECHA_PAR, "')' esperado");
}

static int expressao_prefixo(TipoPrefixo *tipo, Token *nome) {
	if (tk.tipo == TK_ID) {
		*tipo = PREFIXO_NOME;
		*nome = tk;
		avancar();
	} else {
		*tipo = PREFIXO_PARENTESES;
		avancar();
		if (!expressao() || !exigir(TK_FECHA_PAR, "')' esperado")) {
			return 0;
		}
	}

	for (;;) {
		TipoPrefixo novo;
		int ok;

		switch (tk.tipo) {
		case TK_PONTO:
		case TK_ABRE_COL:
			novo = PREFIXO_CAMPO;
			break;
		case TK_DOIS_PONTOS:
		case TK_ABRE_PAR:
		case TK_STRING:
		case TK_ABRE_CHAVE:
			novo = PREFIXO_CHAMADA;
			break;
		default:
			return 1;
		}

		if (*tipo == PREFIXO_NOME) {
			usar_variavel(*nome);
		}
		*tipo = novo;

		switch (tk.tipo) {
		case TK_PONTO:
			avancar();
			ok = exigir(TK_ID, "nome de campo esperado");
			break;
		case TK_ABRE_COL:
			ok = indice();
			break;
		case TK_DOIS_PONTOS:
			avancar();
			ok = exigir(TK_ID, "nome de metodo esperado") && argumentos();
			break;
		default:
			ok = argumentos();
			break;
		}
		if (!ok) {
			return 0;
		}
	}
}

static int operando(void) {
	while (tk.tipo == TK_MENOS || tk.tipo == TK_NOT || tk.tipo == TK_TAMANHO) {
		avancar();
	}

	switch (tk.tipo) {
	case TK_NUMERO:
	case TK_STRING:
	case TK_TRUE:
	case TK_FALSE:
	case TK_NIL:
		avancar();
		return 1;

	case TK_RETICENCIAS:
		if (!aceita_reticencias) {
			erro_registrar("SEMANTICO", tk.linha, tk.lexema, "'...' fora de funcao com argumentos variaveis");
		}
		avancar();
		return 1;

	case TK_ID:
	case TK_ABRE_PAR: {
		TipoPrefixo tipo;
		Token nome;
		if (!expressao_prefixo(&tipo, &nome)) {
			return 0;
		}
		if (tipo == PREFIXO_NOME) {
			usar_variavel(nome);
		}
		return 1;
	}

	case TK_ABRE_CHAVE:
		return tabela();

	case TK_FUNCTION: {
		int linha_function = tk.linha;
		avancar();
		return corpo_funcao(linha_function, 0);
	}

	default:
		return erro_sintatico("expressao esperada");
	}
}

static int expressao(void) {
	if (!operando()) {
		return 0;
	}
	while (eh_operador_binario(tk.tipo)) {
		avancar();
		if (!operando()) {
			return 0;
		}
	}
	return 1;
}

static int lista_nomes(Token nomes[], int *qtd) {
	*qtd = 0;
	for (;;) {
		if (tk.tipo != TK_ID) {
			return erro_sintatico("nome de variavel esperado");
		}
		if (*qtd < MAX_NOMES) {
			nomes[(*qtd)++] = tk;
		}
		avancar();

		if (tk.tipo != TK_VIRGULA) {
			return 1;
		}
		avancar();
	}
}

static int fim_de_bloco(void) {
	switch (tk.tipo) {
	case TK_EOF:
	case TK_END:
		return 1;
	case TK_ELSE:
	case TK_ELSEIF:
		return ifs_abertos > 0;
	case TK_UNTIL:
		return repeats_abertos > 0;
	default:
		return 0;
	}
}

static void comandos(void) {
	int linha_externa = linha_bloco;
	linha_bloco = linha_anterior;
	while (!fim_de_bloco()) {
		comando();
	}
	linha_bloco = linha_externa;
}

static void bloco(void) {
	variaveis_abrir_escopo();
	comandos();
	variaveis_fechar_escopo();
}

static void abrir_bloco(int cabecalho_ok, TipoToken tipo, const char *mensagem) {
	if (cabecalho_ok && tk.tipo != tipo) {
		erro_sintatico(mensagem);
	}
	while (tk.tipo != tipo && tk.tipo != TK_EOF && tk.linha == linha_anterior
			&& !eh_palavra_de_fechamento(tk.tipo)) {
		avancar();
	}
	if (tk.tipo == tipo) {
		avancar();
	}
}

static int fechar_bloco(const char *comando_aberto, int linha_abertura) {
	if (tk.tipo != TK_END) {
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem), "'end' esperado para fechar o '%s' da linha %d",
				comando_aberto, linha_abertura);
		return erro_sintatico(mensagem);
	}
	avancar();
	return 1;
}

static int corpo_funcao(int linha_function, int metodo) {
	Token parametros[MAX_NOMES];
	int qtd = 0;
	int reticencias = 0;
	int ok = exigir(TK_ABRE_PAR, "'(' esperado");

	if (ok && tk.tipo != TK_FECHA_PAR) {
		for (;;) {
			if (tk.tipo == TK_RETICENCIAS) {
				reticencias = 1;
				avancar();
				break;
			}
			if (tk.tipo != TK_ID) {
				ok = erro_sintatico("nome de parametro esperado");
				break;
			}
			if (qtd < MAX_NOMES) {
				parametros[qtd++] = tk;
			}
			avancar();
			if (tk.tipo != TK_VIRGULA) {
				break;
			}
			avancar();
		}
	}
	abrir_bloco(ok, TK_FECHA_PAR, "')' esperado");

	int lacos_externos = lacos_abertos;
	int reticencias_externas = aceita_reticencias;
	lacos_abertos = 0;
	aceita_reticencias = reticencias;
	funcoes_abertas++;

	variaveis_abrir_escopo();
	if (metodo) {
		variaveis_declarar_local("self", linha_function);
	}
	for (int i = 0; i < qtd; i++) {
		variaveis_declarar_local(parametros[i].lexema, parametros[i].linha);
	}
	comandos();
	variaveis_fechar_escopo();

	funcoes_abertas--;
	lacos_abertos = lacos_externos;
	aceita_reticencias = reticencias_externas;

	return fechar_bloco("function", linha_function);
}

static int comando_local_function(void) {
	int linha_function = tk.linha;
	avancar();

	if (tk.tipo == TK_ID) {
		variaveis_declarar_local(tk.lexema, tk.linha);
		avancar();
	} else {
		erro_sintatico("nome de funcao esperado");
	}
	return corpo_funcao(linha_function, 0);
}

static int comando_function(void) {
	int linha_function = tk.linha;
	int metodo = 0;
	avancar();

	if (tk.tipo != TK_ID) {
		erro_sintatico("nome de funcao esperado");
		return corpo_funcao(linha_function, 0);
	}

	Token nome = tk;
	avancar();
	if (tk.tipo != TK_PONTO && tk.tipo != TK_DOIS_PONTOS) {
		variaveis_atribuir(nome.lexema, nome.linha);
	} else {
		usar_variavel(nome);
		while (!metodo && (tk.tipo == TK_PONTO || tk.tipo == TK_DOIS_PONTOS)) {
			metodo = tk.tipo == TK_DOIS_PONTOS;
			avancar();
			if (!exigir(TK_ID, "nome de funcao esperado")) {
				break;
			}
		}
	}
	return corpo_funcao(linha_function, metodo);
}

static int comando_local(void) {
	Token nomes[MAX_NOMES];
	int qtd;
	int ok = 1;

	avancar();
	if (tk.tipo == TK_FUNCTION) {
		return comando_local_function();
	}
	if (!lista_nomes(nomes, &qtd)) {
		return 0;
	}

	if (tk.tipo == TK_ATRIB) {
		avancar();
		ok = lista_expressoes();
	}

	for (int i = 0; i < qtd; i++) {
		variaveis_declarar_local(nomes[i].lexema, nomes[i].linha);
	}
	return ok;
}

static int comando_atribuicao_ou_chamada(void) {
	Token nomes[MAX_NOMES];
	int qtd = 0;
	int primeiro = 1;

	for (;;) {
		TipoPrefixo tipo;
		Token nome;

		if (tk.tipo != TK_ID && tk.tipo != TK_ABRE_PAR) {
			return erro_sintatico("nome de variavel esperado");
		}
		if (!expressao_prefixo(&tipo, &nome)) {
			return 0;
		}
		if (tipo == PREFIXO_CHAMADA && primeiro && tk.tipo != TK_ATRIB && tk.tipo != TK_VIRGULA) {
			return 1;
		}
		if (tipo == PREFIXO_CHAMADA || tipo == PREFIXO_PARENTESES) {
			return erro_sintatico("so e possivel atribuir a uma variavel ou campo");
		}
		if (tipo == PREFIXO_NOME && qtd < MAX_NOMES) {
			nomes[qtd++] = nome;
		}
		primeiro = 0;

		if (tk.tipo != TK_VIRGULA) {
			break;
		}
		avancar();
	}

	if (!exigir(TK_ATRIB, "'=' esperado")) {
		return 0;
	}

	int ok = lista_expressoes();

	for (int i = 0; i < qtd; i++) {
		variaveis_atribuir(nomes[i].lexema, nomes[i].linha);
	}
	return ok;
}

static int comando_if(void) {
	int linha_if = tk.linha;
	int linha_else = 0;
	int else_if = 0;

	ifs_abertos++;
	avancar();
	abrir_bloco(expressao(), TK_THEN, "'then' esperado depois da condicao do 'if'");
	bloco();

	while (tk.tipo == TK_ELSEIF || tk.tipo == TK_ELSE) {
		if (linha_else > 0) {
			char mensagem[TAM_MENSAGEM];
			snprintf(mensagem, sizeof(mensagem), "'%s' depois do 'else' da linha %d", tk.lexema, linha_else);
			erro_sintatico(mensagem);
		}

		if (tk.tipo == TK_ELSEIF) {
			avancar();
			abrir_bloco(expressao(), TK_THEN, "'then' esperado depois da condicao do 'elseif'");
		} else {
			linha_else = tk.linha;
			avancar();
			else_if = tk.tipo == TK_IF && tk.linha == linha_else;
		}
		bloco();
	}
	ifs_abertos--;

	if (tk.tipo != TK_END && else_if) {
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem),
				"'end' esperado para fechar o 'if' da linha %d ('else if' abre outro 'if'; use 'elseif')", linha_if);
		return erro_sintatico(mensagem);
	}
	return fechar_bloco("if", linha_if);
}

static int comando_while(void) {
	int linha_while = tk.linha;

	avancar();
	abrir_bloco(expressao(), TK_DO, "'do' esperado depois da condicao do 'while'");

	lacos_abertos++;
	bloco();
	lacos_abertos--;

	return fechar_bloco("while", linha_while);
}

static int cabecalho_for(Token nomes[], int *qtd) {
	if (!lista_nomes(nomes, qtd)) {
		return 0;
	}

	if (tk.tipo == TK_ATRIB && *qtd == 1) {
		Token igual = tk;
		avancar();
		int valores = lista_expressoes();
		if (valores == 1 || valores > 3) {
			erro_registrar("SINTATICO", igual.linha, nomes[0].lexema, "'for' numerico precisa de inicio, fim e passo opcional");
		}
		return valores > 0;
	}
	return exigir(TK_IN, *qtd == 1 ? "'=' ou 'in' esperado" : "'in' esperado") && lista_expressoes();
}

static int comando_for(void) {
	Token nomes[MAX_NOMES];
	int qtd;
	int linha_for = tk.linha;

	avancar();
	abrir_bloco(cabecalho_for(nomes, &qtd), TK_DO, "'do' esperado no 'for'");

	lacos_abertos++;
	variaveis_abrir_escopo();
	for (int i = 0; i < qtd; i++) {
		variaveis_declarar_local(nomes[i].lexema, nomes[i].linha);
	}
	comandos();
	variaveis_fechar_escopo();
	lacos_abertos--;

	return fechar_bloco("for", linha_for);
}

static int comando_repeat(void) {
	int linha_repeat = tk.linha;
	int ok;

	avancar();
	variaveis_abrir_escopo();
	lacos_abertos++;
	repeats_abertos++;
	comandos();
	repeats_abertos--;
	lacos_abertos--;

	if (tk.tipo == TK_UNTIL) {
		avancar();
		ok = expressao();
	} else {
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem), "'until' esperado para fechar o 'repeat' da linha %d", linha_repeat);
		ok = erro_sintatico(mensagem);
		if (tk.tipo == TK_END) {
			avancar();
		}
	}
	variaveis_fechar_escopo();
	return ok;
}

static int comando_do(void) {
	int linha_do = tk.linha;

	erro_sintatico("'do' sem 'while' ou 'for'");
	avancar();
	bloco();
	return fechar_bloco("do", linha_do);
}

static int comando_break(void) {
	if (lacos_abertos == 0) {
		erro_registrar("SEMANTICO", tk.linha, tk.lexema, "'break' fora de um laco");
	}
	avancar();
	return 1;
}

static int comando_return(void) {
	avancar();
	if (!fim_de_bloco() && tk.tipo != TK_PONTO_VIRGULA && !lista_expressoes()) {
		return 0;
	}
	if (tk.tipo == TK_PONTO_VIRGULA) {
		avancar();
	}
	if (!fim_de_bloco()) {
		return erro_sintatico("'return' deve ser o ultimo comando do bloco");
	}
	return 1;
}

static void comando(void) {
	int ok;

	switch (tk.tipo) {
	case TK_LOCAL: // local x = y -> Busca o nome da variável, o = e o valor da variável
		ok = comando_local();
		break;
	case TK_ID: // Quando recebe apenas um nome de variável, depois ele
	case TK_ABRE_PAR:
		ok = comando_atribuicao_ou_chamada();
		break;
	case TK_IF:
		ok = comando_if();
		break;
	case TK_WHILE:
		ok = comando_while();
		break;
	case TK_FOR:
		ok = comando_for();
		break;
	case TK_REPEAT:
		ok = comando_repeat();
		break;
	case TK_FUNCTION:
		ok = comando_function();
		break;
	case TK_DO:
		ok = comando_do();
		break;
	case TK_BREAK:
		ok = comando_break();
		break;
	case TK_RETURN:
		ok = comando_return();
		break;
	case TK_PONTO_VIRGULA:
		avancar();
		return;
	case TK_ERRO:
		avancar();
		sincronizar();
		return;
	default:
		erro_sintatico("comando invalido");
		avancar();
		sincronizar();
		return;
	}

	if (!ok) {
		sincronizar();
	}
}

void semantico_analisar(void) {
	ifs_abertos = 0;
	repeats_abertos = 0;
	lacos_abertos = 0;
	funcoes_abertas = 0;
	aceita_reticencias = 1;
	linha_bloco = 0;

	tk = lexer_proximo();
	linha_anterior = tk.linha;

	while (tk.tipo != TK_EOF) {
		comando();
	}
	verificar_pendentes();
}
