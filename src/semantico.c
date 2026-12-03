#include <stdio.h>
#include <stdlib.h>

#include "semantico.h"
#include "lexer.h"
#include "variaveis.h"
#include "erros.h"

#define MAX_NOMES     32 /* maximo de nomes por lista */
#define TAM_MENSAGEM  128

typedef enum {
	PREFIXO_NOME, /* so um nome: x */
	PREFIXO_CAMPO, /* campo: a.b ou a[1] */
	PREFIXO_CHAMADA, /* chamada: f() */
	PREFIXO_PARENTESES /* entre parenteses: (x) */
} TipoPrefixo;

static Token tk; /* token atual */
static int linha_anterior; /* linha do ultimo token consumido */
static int linha_bloco; /* linha onde o bloco atual abriu */

static int ifs_abertos; /* ifs ainda nao fechados */
static int repeats_abertos; /* repeats ainda nao fechados */
static int lacos_abertos; /* lacos ainda nao fechados */
static int funcoes_abertas; /* funcoes ainda nao fechadas */
static int aceita_reticencias; /* 1 se ... e permitido aqui */

static Token *pendentes = NULL; /* nomes a verificar no fim do arquivo */
static int qtd_pendentes = 0;
static int capacidade_pendentes = 0;

static void comando(void); /* avisa antes, pois uma chama a outra */
static int expressao(void);
static int corpo_funcao(int linha_function, int metodo);

static void avancar(void) { /* vai para o proximo token */
	linha_anterior = tk.linha; /* guarda a linha antes de trocar o token */
	tk = lexer_proximo();
}

static int erro_sintatico(const char *mensagem) { /* registra erro e devolve 0 */
	if (tk.tipo != TK_ERRO) { /* erro lexico ja foi registrado */
		erro_registrar("SINTATICO", tk.linha, tk.tipo == TK_EOF ? "EOF" : tk.lexema, mensagem);
	}
	return 0;
}

static int exigir(TipoToken tipo, const char *mensagem) { /* obriga o token a ser desse tipo */
	if (tk.tipo != tipo) { /* confere o token e, se certo, avanca */
		return erro_sintatico(mensagem); /* nao era o esperado */
	}
	avancar();
	return 1;
}

static int eh_palavra_de_fechamento(TipoToken tipo) { /* fecha um bloco? */
	return tipo == TK_END || tipo == TK_ELSE || tipo == TK_ELSEIF || tipo == TK_UNTIL;
}

static void sincronizar(void) { /* recupera depois de um erro */
	int linha = linha_anterior; /* linha do erro */
	while (tk.tipo != TK_EOF && tk.linha == linha) { /* descarta o resto da linha com erro */
		if (linha == linha_bloco && eh_palavra_de_fechamento(tk.tipo)) { /* para no fim do bloco aberto na mesma linha */
			return;
		}
		avancar();
	}
}

static void usar_variavel(Token nome) { /* confere se a variavel existe */
	if (variaveis_existe(nome.lexema)) { /* ja declarada: tudo certo */
		return;
	}
	if (funcoes_abertas == 0) { /* fora de funcao: ja e erro */
		erro_registrar("SEMANTICO", nome.linha, nome.lexema, "variavel nao declarada");
		return;
	}

	if (qtd_pendentes == capacidade_pendentes) { /* lista cheia: dobra a capacidade */
		int nova_capacidade = capacidade_pendentes == 0 ? 32 : capacidade_pendentes * 2; /* comeca com 32 e depois dobra */
		Token *nova_lista = realloc(pendentes, (size_t) nova_capacidade * sizeof(Token)); /* aumenta mantendo os dados */
		if (nova_lista == NULL) {
			fprintf(stderr, "Sem memoria para a analise semantica\n");
			exit(EXIT_FAILURE);
		}
		pendentes = nova_lista;
		capacidade_pendentes = nova_capacidade;
	}
	pendentes[qtd_pendentes++] = nome; /* a global pode ser criada depois */
}

static void verificar_pendentes(void) { /* confere os nomes adiados */
	for (int i = 0; i < qtd_pendentes; i++) {
		if (!variaveis_existe_global(pendentes[i].lexema)) { /* nao e global nem nativa */
			erro_registrar("SEMANTICO", pendentes[i].linha, pendentes[i].lexema, "variavel nao declarada");
		}
	}
	free(pendentes); /* libera a lista */
	pendentes = NULL;
	qtd_pendentes = 0;
	capacidade_pendentes = 0;
}

static int eh_operador_binario(TipoToken tipo) { /* operador entre dois valores? */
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

static int lista_expressoes(void) { /* expressoes separadas por virgula */
	int qtd = 0;
	for (;;) {
		if (!expressao()) {
			return 0;
		}
		qtd++;
		if (tk.tipo != TK_VIRGULA) { /* sem virgula: acabou a lista */
			return qtd; /* devolve quantas leu */
		}
		avancar();
	}
}

static int indice(void) { /* le [expressao] */
	avancar(); /* pula o [ */
	return expressao() && exigir(TK_FECHA_COL, "']' esperado"); /* && para no primeiro que falhar */
}

static int tabela(void) { /* le uma tabela { } */
	avancar(); /* pula a { */

	while (tk.tipo != TK_FECHA_CHAVE) {
		if (tk.tipo == TK_ABRE_COL) {
			if (!indice() || !exigir(TK_ATRIB, "'=' esperado") || !expressao()) { /* formato [chave] = valor */
				return 0;
			}
		} else if (tk.tipo == TK_ID && lexer_vem_atribuicao()) { /* formato nome = valor */
			avancar(); /* pula o nome */
			avancar(); /* pula o = */
			if (!expressao()) {
				return 0;
			}
		} else if (!expressao()) { /* so valor, ex: {1, 2} */
			return 0;
		}

		if (tk.tipo == TK_VIRGULA || tk.tipo == TK_PONTO_VIRGULA) { /* separador entre itens */
			avancar();
		} else if (tk.tipo != TK_FECHA_CHAVE) { /* nem separador nem fim */
			return erro_sintatico("'}' esperado");
		}
	}
	avancar();
	return 1;
}

static int argumentos(void) { /* le os argumentos da chamada */
	if (tk.tipo == TK_STRING) { /* chamada sem parenteses: f "texto" */
		avancar();
		return 1;
	}
	if (tk.tipo == TK_ABRE_CHAVE) { /* chamada sem parenteses: f {tabela} */
		return tabela();
	}
	if (!exigir(TK_ABRE_PAR, "argumentos da chamada esperados")) { /* senao, precisa do ( */
		return 0;
	}
	if (tk.tipo != TK_FECHA_PAR && !lista_expressoes()) { /* lista pode ser vazia: f() */
		return 0;
	}
	return exigir(TK_FECHA_PAR, "')' esperado");
}

static int expressao_prefixo(TipoPrefixo *tipo, Token *nome) { /* le nome, campo ou chamada */
	if (tk.tipo == TK_ID) {
		*tipo = PREFIXO_NOME;
		*nome = tk; /* guarda o nome para conferir */
		avancar();
	} else {
		*tipo = PREFIXO_PARENTESES;
		avancar(); /* pula o ( */
		if (!expressao() || !exigir(TK_FECHA_PAR, "')' esperado")) {
			return 0;
		}
	}

	for (;;) { /* le encadeados, ex: a.b[1]:c() */
		TipoPrefixo novo;
		int ok;

		switch (tk.tipo) {
		case TK_PONTO:
		case TK_ABRE_COL: /* a.b ou a[1] */
			novo = PREFIXO_CAMPO;
			break;
		case TK_DOIS_PONTOS:
		case TK_ABRE_PAR:
		case TK_STRING:
		case TK_ABRE_CHAVE: /* algum tipo de chamada */
			novo = PREFIXO_CHAMADA;
			break;
		default:
			return 1; /* acabou o prefixo */
		}

		if (*tipo == PREFIXO_NOME) { /* a base precisa existir, ex: a em a.b */
			usar_variavel(*nome);
		}
		*tipo = novo; /* passa a ser campo ou chamada */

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
			ok = exigir(TK_ID, "nome de metodo esperado") && argumentos(); /* a:b(): nome e argumentos */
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

static int operando(void) { /* le um valor */
	while (tk.tipo == TK_MENOS || tk.tipo == TK_NOT || tk.tipo == TK_TAMANHO) { /* pula operadores unarios */
		avancar();
	}

	switch (tk.tipo) {
	case TK_NUMERO:
	case TK_STRING:
	case TK_TRUE:
	case TK_FALSE:
	case TK_NIL:
		avancar(); /* valor simples */
		return 1;

	case TK_RETICENCIAS:
		if (!aceita_reticencias) { /* aqui ... nao e permitido */
			erro_registrar("SEMANTICO", tk.linha, tk.lexema, "'...' fora de funcao com argumentos variaveis");
		}
		avancar();
		return 1;

	case TK_ID:
	case TK_ABRE_PAR: {
		TipoPrefixo tipo;
		Token nome;
		if (!expressao_prefixo(&tipo, &nome)) { /* & envia o endereco para preencher */
			return 0;
		}
		if (tipo == PREFIXO_NOME) { /* nome sozinho: verifica se existe */
			usar_variavel(nome);
		}
		return 1;
	}

	case TK_ABRE_CHAVE:
		return tabela();

	case TK_FUNCTION: { /* funcao sem nome */
		int linha_function = tk.linha;
		avancar();
		return corpo_funcao(linha_function, 0); /* 0 = nao e metodo */
	}

	default:
		return erro_sintatico("expressao esperada");
	}
}

static int expressao(void) { /* le uma expressao inteira */
	if (!operando()) {
		return 0;
	}
	while (eh_operador_binario(tk.tipo)) { /* alterna operador e operando */
		avancar();
		if (!operando()) {
			return 0;
		}
	}
	return 1;
}

static int lista_nomes(Token nomes[], int *qtd) { /* nomes separados por virgula */
	*qtd = 0;
	for (;;) {
		if (tk.tipo != TK_ID) {
			return erro_sintatico("nome de variavel esperado");
		}
		if (*qtd < MAX_NOMES) { /* nao passa do limite do vetor */
			nomes[(*qtd)++] = tk; /* guarda no vetor e soma em qtd */
		}
		avancar();

		if (tk.tipo != TK_VIRGULA) { /* sem virgula: acabou a lista */
			return 1;
		}
		avancar();
	}
}

static int fim_de_bloco(void) { /* o bloco termina aqui? */
	switch (tk.tipo) {
	case TK_EOF:
	case TK_END:
		return 1;
	case TK_ELSE:
	case TK_ELSEIF:
		return ifs_abertos > 0; /* so fecha se houver if aberto */
	case TK_UNTIL:
		return repeats_abertos > 0; /* so fecha se houver repeat aberto */
	default:
		return 0;
	}
}

static void comandos(void) { /* le comandos ate o fim do bloco */
	int linha_externa = linha_bloco; /* salva para restaurar no fim */
	linha_bloco = linha_anterior;
	while (!fim_de_bloco()) { /* repete ate o bloco acabar */
		comando();
	}
	linha_bloco = linha_externa; /* volta ao valor anterior */
}

static void bloco(void) { /* comandos com escopo proprio */
	variaveis_abrir_escopo();
	comandos();
	variaveis_fechar_escopo();
}

static void abrir_bloco(int cabecalho_ok, TipoToken tipo, const char *mensagem) { /* procura then, do ou ) */
	if (cabecalho_ok && tk.tipo != tipo) { /* evita repetir erro do cabecalho */
		erro_sintatico(mensagem);
	}
	while (tk.tipo != tipo && tk.tipo != TK_EOF && tk.linha == linha_anterior /* procura a palavra no resto da linha */
			&& !eh_palavra_de_fechamento(tk.tipo)) {
		avancar();
	}
	if (tk.tipo == tipo) { /* achou: consome */
		avancar();
	}
}

static int fechar_bloco(const char *comando_aberto, int linha_abertura) { /* exige o end */
	if (tk.tipo != TK_END) {
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem), "'end' esperado para fechar o '%s' da linha %d", /* monta o texto da mensagem */
				comando_aberto, linha_abertura);
		return erro_sintatico(mensagem); /* mostra onde o bloco abriu */
	}
	avancar();
	return 1;
}

static int corpo_funcao(int linha_function, int metodo) { /* parametros e corpo da funcao */
	Token parametros[MAX_NOMES];
	int qtd = 0;
	int reticencias = 0; /* 1 se tiver ... */
	int ok = exigir(TK_ABRE_PAR, "'(' esperado");

	if (ok && tk.tipo != TK_FECHA_PAR) { /* tem parametros */
		for (;;) {
			if (tk.tipo == TK_RETICENCIAS) { /* ... deve ser o ultimo parametro */
				reticencias = 1;
				avancar();
				break;
			}
			if (tk.tipo != TK_ID) {
				ok = erro_sintatico("nome de parametro esperado");
				break;
			}
			if (qtd < MAX_NOMES) { /* guarda o parametro */
				parametros[qtd++] = tk;
			}
			avancar();
			if (tk.tipo != TK_VIRGULA) { /* sem virgula: acabaram os parametros */
				break;
			}
			avancar();
		}
	}
	abrir_bloco(ok, TK_FECHA_PAR, "')' esperado");

	int lacos_externos = lacos_abertos; /* salva o estado de fora */
	int reticencias_externas = aceita_reticencias;
	lacos_abertos = 0; /* break nao atravessa funcao */
	aceita_reticencias = reticencias; /* so se a funcao tiver ... */
	funcoes_abertas++; /* entrou em uma funcao */

	variaveis_abrir_escopo();
	if (metodo) { /* metodo com : recebe self */
		variaveis_declarar_local("self", linha_function); /* self e uma local do metodo */
	}
	for (int i = 0; i < qtd; i++) {
		variaveis_declarar_local(parametros[i].lexema, parametros[i].linha); /* parametros sao locais */
	}
	comandos();
	variaveis_fechar_escopo();

	funcoes_abertas--; /* saiu da funcao */
	lacos_abertos = lacos_externos; /* restaura o estado de fora */
	aceita_reticencias = reticencias_externas;

	return fechar_bloco("function", linha_function);
}

static int comando_local_function(void) { /* local function nome() */
	int linha_function = tk.linha;
	avancar();

	if (tk.tipo == TK_ID) {
		variaveis_declarar_local(tk.lexema, tk.linha); /* declara antes para permitir recursao */
		avancar();
	} else {
		erro_sintatico("nome de funcao esperado");
	}
	return corpo_funcao(linha_function, 0);
}

static int comando_function(void) { /* function nome() */
	int linha_function = tk.linha;
	int metodo = 0;
	avancar();

	if (tk.tipo != TK_ID) {
		erro_sintatico("nome de funcao esperado");
		return corpo_funcao(linha_function, 0); /* analisa o corpo mesmo com erro */
	}

	Token nome = tk;
	avancar();
	if (tk.tipo != TK_PONTO && tk.tipo != TK_DOIS_PONTOS) { /* nome simples vira variavel */
		variaveis_atribuir(nome.lexema, nome.linha); /* cria global se nao existir */
	} else {
		usar_variavel(nome); /* em a.b, o a precisa existir */
		while (!metodo && (tk.tipo == TK_PONTO || tk.tipo == TK_DOIS_PONTOS)) { /* depois de : nao aceita mais nomes */
			metodo = tk.tipo == TK_DOIS_PONTOS; /* com : e metodo */
			avancar();
			if (!exigir(TK_ID, "nome de funcao esperado")) {
				break;
			}
		}
	}
	return corpo_funcao(linha_function, metodo);
}

static int comando_local(void) { /* local x = valor */
	Token nomes[MAX_NOMES];
	int qtd;
	int ok = 1;

	avancar();
	if (tk.tipo == TK_FUNCTION) { /* e local function */
		return comando_local_function();
	}
	if (!lista_nomes(nomes, &qtd)) {
		return 0;
	}

	if (tk.tipo == TK_ATRIB) { /* tem valor inicial */
		avancar();
		ok = lista_expressoes();
	}

	for (int i = 0; i < qtd; i++) { /* so depois: em local x = x, usa o x antigo */
		variaveis_declarar_local(nomes[i].lexema, nomes[i].linha); /* cria as locais */
	}
	return ok;
}

static int comando_atribuicao_ou_chamada(void) { /* x = 1 ou f() */
	Token nomes[MAX_NOMES];
	int qtd = 0;
	int primeiro = 1; /* ainda e o primeiro item */

	for (;;) {
		TipoPrefixo tipo;
		Token nome;

		if (tk.tipo != TK_ID && tk.tipo != TK_ABRE_PAR) {
			return erro_sintatico("nome de variavel esperado");
		}
		if (!expressao_prefixo(&tipo, &nome)) {
			return 0;
		}
		if (tipo == PREFIXO_CHAMADA && primeiro && tk.tipo != TK_ATRIB && tk.tipo != TK_VIRGULA) { /* chamada sozinha e um comando valido */
			return 1;
		}
		if (tipo == PREFIXO_CHAMADA || tipo == PREFIXO_PARENTESES) { /* nao da para atribuir a f() ou (x) */
			return erro_sintatico("so e possivel atribuir a uma variavel ou campo");
		}
		if (tipo == PREFIXO_NOME && qtd < MAX_NOMES) { /* campo nao cria variavel */
			nomes[qtd++] = nome; /* guarda para declarar depois */
		}
		primeiro = 0; /* proximo ja nao e o primeiro */

		if (tk.tipo != TK_VIRGULA) { /* sem virgula: acabaram os nomes */
			break;
		}
		avancar();
	}

	if (!exigir(TK_ATRIB, "'=' esperado")) {
		return 0;
	}

	int ok = lista_expressoes();

	for (int i = 0; i < qtd; i++) { /* declara apos analisar os valores */
		variaveis_atribuir(nomes[i].lexema, nomes[i].linha);
	}
	return ok;
}

static int comando_if(void) { /* if ... elseif ... else ... end */
	int linha_if = tk.linha;
	int linha_else = 0; /* 0 = ainda nao teve else */
	int else_if = 0;

	ifs_abertos++; /* entrou em um if */
	avancar();
	abrir_bloco(expressao(), TK_THEN, "'then' esperado depois da condicao do 'if'"); /* analisa a condicao e exige o then */
	bloco(); /* comandos do if */

	while (tk.tipo == TK_ELSEIF || tk.tipo == TK_ELSE) { /* le cada elseif e else */
		if (linha_else > 0) { /* nada pode vir depois do else */
			char mensagem[TAM_MENSAGEM];
			snprintf(mensagem, sizeof(mensagem), "'%s' depois do 'else' da linha %d", tk.lexema, linha_else);
			erro_sintatico(mensagem);
		}

		if (tk.tipo == TK_ELSEIF) {
			avancar();
			abrir_bloco(expressao(), TK_THEN, "'then' esperado depois da condicao do 'elseif'");
		} else {
			linha_else = tk.linha; /* guarda onde esta o else */
			avancar();
			else_if = tk.tipo == TK_IF && tk.linha == linha_else; /* detecta else if na mesma linha */
		}
		bloco();
	}
	ifs_abertos--; /* saiu do if */

	if (tk.tipo != TK_END && else_if) { /* faltou end por causa do else if */
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem),
				"'end' esperado para fechar o 'if' da linha %d ('else if' abre outro 'if'; use 'elseif')", linha_if);
		return erro_sintatico(mensagem);
	}
	return fechar_bloco("if", linha_if);
}

static int comando_while(void) { /* while ... do ... end */
	int linha_while = tk.linha;

	avancar();
	abrir_bloco(expressao(), TK_DO, "'do' esperado depois da condicao do 'while'");

	lacos_abertos++; /* entrou em um laco */
	bloco();
	lacos_abertos--; /* saiu do laco */

	return fechar_bloco("while", linha_while);
}

static int cabecalho_for(Token nomes[], int *qtd) { /* parte antes do do */
	if (!lista_nomes(nomes, qtd)) {
		return 0;
	}

	if (tk.tipo == TK_ATRIB && *qtd == 1) { /* for numerico: i = inicio, fim, passo */
		Token igual = tk;
		avancar();
		int valores = lista_expressoes(); /* quantos valores vieram */
		if (valores == 1 || valores > 3) { /* precisa de 2 ou 3 valores */
			erro_registrar("SINTATICO", igual.linha, nomes[0].lexema, "'for' numerico precisa de inicio, fim e passo opcional");
		}
		return valores > 0; /* 0 = erro na lista */
	}
	return exigir(TK_IN, *qtd == 1 ? "'=' ou 'in' esperado" : "'in' esperado") && lista_expressoes(); /* for generico: k, v in lista */
}

static int comando_for(void) { /* for ... do ... end */
	Token nomes[MAX_NOMES];
	int qtd;
	int linha_for = tk.linha;

	avancar();
	abrir_bloco(cabecalho_for(nomes, &qtd), TK_DO, "'do' esperado no 'for'");

	lacos_abertos++; /* entrou em um laco */
	variaveis_abrir_escopo(); /* escopo das variaveis do for */
	for (int i = 0; i < qtd; i++) { /* declara as variaveis do for no escopo */
		variaveis_declarar_local(nomes[i].lexema, nomes[i].linha);
	}
	comandos();
	variaveis_fechar_escopo();
	lacos_abertos--;

	return fechar_bloco("for", linha_for);
}

static int comando_repeat(void) { /* repeat ... until */
	int linha_repeat = tk.linha;
	int ok;

	avancar();
	variaveis_abrir_escopo();
	lacos_abertos++; /* break e permitido */
	repeats_abertos++; /* until e permitido */
	comandos();
	repeats_abertos--;
	lacos_abertos--;

	if (tk.tipo == TK_UNTIL) { /* fechou certo */
		avancar();
		ok = expressao(); /* until ainda ve as locais do bloco */
	} else {
		char mensagem[TAM_MENSAGEM];
		snprintf(mensagem, sizeof(mensagem), "'until' esperado para fechar o 'repeat' da linha %d", linha_repeat);
		ok = erro_sintatico(mensagem);
		if (tk.tipo == TK_END) { /* consome o end usado no lugar de until */
			avancar();
		}
	}
	variaveis_fechar_escopo(); /* so fecha depois da condicao */
	return ok;
}

static int comando_do(void) {
	int linha_do = tk.linha;

	erro_sintatico("'do' sem 'while' ou 'for'"); /* do solto e tratado como erro */
	avancar();
	bloco(); /* analisa o bloco mesmo assim */
	return fechar_bloco("do", linha_do);
}

static int comando_break(void) { /* break */
	if (lacos_abertos == 0) { /* nao esta em um laco */
		erro_registrar("SEMANTICO", tk.linha, tk.lexema, "'break' fora de um laco");
	}
	avancar();
	return 1;
}

static int comando_return(void) { /* return valores */
	avancar();
	if (!fim_de_bloco() && tk.tipo != TK_PONTO_VIRGULA && !lista_expressoes()) { /* return pode vir sem valores */
		return 0;
	}
	if (tk.tipo == TK_PONTO_VIRGULA) {
		avancar();
	}
	if (!fim_de_bloco()) { /* nada pode vir depois do return */
		return erro_sintatico("'return' deve ser o ultimo comando do bloco");
	}
	return 1;
}

static void comando(void) { /* decide qual comando e */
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
	case TK_PONTO_VIRGULA: /* ; sozinho e ignorado */
		avancar();
		return;
	case TK_ERRO: /* erro ja registrado pelo lexer */
		avancar();
		sincronizar();
		return;
	default:
		erro_sintatico("comando invalido"); /* nenhum comando comeca assim */
		avancar(); /* avanca para nao travar */
		sincronizar();
		return;
	}

	if (!ok) {
		sincronizar(); /* pula o resto da linha */
	}
}

void semantico_analisar(void) { /* analisa o programa inteiro */
	ifs_abertos = 0; /* zera os contadores */
	repeats_abertos = 0;
	lacos_abertos = 0;
	funcoes_abertas = 0;
	aceita_reticencias = 1; /* arquivo principal aceita ... */
	linha_bloco = 0;

	tk = lexer_proximo(); /* le o primeiro token */
	linha_anterior = tk.linha;

	while (tk.tipo != TK_EOF) { /* ate o fim do arquivo */
		comando();
	}
	verificar_pendentes(); /* confere os nomes usados em funcoes */
}
