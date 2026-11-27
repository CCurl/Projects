// tc.c - A extended verion of the 'Tiny C' Compiler
// Copyright (C) 2001 by Marc Feeley, All Rights Reserved.
// Modified and enhanced by Chris Curl

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * This is a compiler for Tiny-C, a stripped down version of C.
 * The compiler reads the program from standard input and prints out
 * the value of the variables that are not zero.
 * The grammar of Tiny-C in EBNF is:
 *
 *  <program> ::= <global_defs> <function_defs> <main_def>
 *  <main_def> ::= "int" "main" "(" ")" <block>
 *  <defs> ::= <def> | <def> <def>
 *  <def> ::= <func_def> | <var_def>
 *  <func_def> ::= <func_type> <id> "(" <parameters> ")" <block>
 *  <func_type> ::= "void" | <var_type> [ "*" ]
 *  <parameters> ::= [ <parameter> { "," <parameter> } ]
 *  <parameter> ::= <var_type> [ "*" ] <id>
 *  <var_def> ::= <var_type> <var_decl> { "," <var_decl> } ";"
 *  <var_type> ::= "int" | "char" 
 *  <var_decl> ::= [ "*" ] <id> [ "[" <int> "]" ]
 *  <block> ::= "{" { <block_item> } "}"
 *  <block_item> ::= <var_def> | <statement>
 *  <statement> ::= <void_func_call> ";" |
 *                  "return" <expr> ";" |        (non-void functions only)
 *                  "return" ";" |               (void functions only)
 *                  "if" <paren_expr> <statement> |
 *                  "if" <paren_expr> <statement> "else" <statement> |
 *                  "while" <paren_expr> <statement> |
 *                  "do" <statement> "while" <paren_expr> ";" |
 *                  <block> |
 *                  <incdec> ";" |
 *                  <expr> ";" |
 *                  ";"
 *  <paren_expr> ::= "(" <expr> ")"
 *  <expr> ::= <test> | <id> "=" <expr> | <id> "[" <expr> "]" "=" <expr>
 *  <test> ::= <math> | <math> "<" <math> | <math> ">" <math> |
 *             <math> "==" <math> | <math> "<=" <math> | <math> ">=" <math>
 *  <math> ::= <term> | <math> <math_op> <term>
 *  <math_op> ::= "+" | "-" | "*" | "/"
 *  <term> ::= <id> | <int_func_call> | <id> "[" <expr> "]" | <array_ref> | <int> | <paren_expr> | "-" <term>
 * <incdec> ::= <id> "++" | <id> "--" | "++" <id> | "--" <id>
 *  <int_func_call> ::= <int_func_id> "(" [ <expr> { "," <expr> } ] ")"
 *  <void_func_call> ::= <void_func_id> "(" [ <expr> { "," <expr> } ] ")"
 *  <array_ref> ::= <global_array_id> | <array_parameter_id>
 *  <int_func_id> and <void_func_id> are IDs of functions with the
 *  corresponding return type. Void calls are statements, not terms.
 *  <id> ::= [A-Z|a-z|_][A-Z|a-z|0-9|_]*
 *  <int> ::= <a_decimal_integer>
 * Array parameters pass global-array base slots by reference.
 * Array indexes are unchecked at runtime.
 *
 * The compiler does a minimal amount of error checking to help
 * highlight the structure of the compiler.
 */

/*---------------------------------------------------------------------------*/
/* Lexer. */

#define BTWI(n,l,h) ((l<=n)&&(n<=h))

FILE *input_fp = NULL;
int ch = ' ', sym_len;
int int_val = 0, sym, err_no = 0;
char sym_id[64], sym_str[256];

int isAlpha(int ch) { return BTWI(ch,'A','Z') || BTWI(ch,'a','z') || (ch=='_'); }
int isNum(int ch) { return BTWI(ch,'0','9'); }
int isAlphaNum(int ch) { return isAlpha(ch) || isNum(ch); }

int next_ch() {
    if (input_fp) { ch = fgetc(input_fp); }
    else { ch = getchar(); }
    return ch;
}

enum {
    SYM_EOI, SYM_RETURN, SYM_IF, SYM_ELSE, SYM_WHILE, SYM_VOID, SYM_INT, SYM_CHAR,
    SYM_ID, SYM_STR, SYM_INTVAL, SYM_CHARVAL, TYPE_INT, TYPE_CHAR, TYPE_VOID,
    SYM_EQU, SYM_LEQ, SYM_GEQ, SYM_INC, SYM_DEC
};

char *key_words[] = { "", "return", "if", "else", "while", "void", "int", "char", NULL };

int next_is(int chk, int is_val, int not_val) {
    int nc = next_ch();
    if (nc == chk) { next_ch(); return is_val; }
    return not_val;
}

int get_sym() {
  startOver:
  sym_len = 0; int_val = 0;
  while (BTWI(ch,1,32)) { next_ch(); }
  int c = ch;
  switch (ch) {
      case EOF: return SYM_EOI;
      case '{': next_ch(); return c;
      case '}': next_ch(); return c;
      case '(': next_ch(); return c;
      case ')': next_ch(); return c;
      case '+': return next_is('+', SYM_INC, c);
      case '-': return next_is('-', SYM_DEC, c);
      case '*': next_ch(); return c;
      case '<': return next_is('=', SYM_LEQ, c);
      case '=': return next_is('=', SYM_EQU, c);
      case '>': return next_is('=', SYM_GEQ, c);
      case ';': next_ch(); return c;
      case '[': next_ch(); return c;
      case ']': next_ch(); return c;
      case ',': next_ch(); return c;
      case '/':
        if (next_ch() == '/') {
            while (ch != EOF && ch != '\n' && ch != '\r') { next_ch(); }
            goto startOver;
        }
        return c;
      default:
        if (isNum(ch)) {
            int_val = 0; /* missing overflow check */
            while (isNum(ch)) { int_val = int_val*10 + (ch - '0'); next_ch(); }
            return SYM_INTVAL;
        }
        if (ch == '"') {
            int len = 0;
            next_ch();
            while (ch != EOF && ch != '"') {
                if (len >= 255) { printf("-string too long-"); return -1; }
                sym_str[len++] = ch;
                next_ch();
            }
            if (ch == '"') { next_ch(); }
            sym_str[len] = 0;
            return SYM_STR;
        }
        if (isAlpha(ch)) {
            int len = 0;
            while (isAlphaNum(ch)) {
                if (len >= 63) { printf("-identifier too long-"); return -1; }
                sym_id[len++]=ch;
                next_ch();
            }
            sym_id[len] = 0;
            int i = 1;
            while (key_words[i] != NULL) { 
                if (strcmp(sym_id, key_words[i]) == 0) { return i; }
                i++;
            }
            return SYM_ID; /* default symbol type for identifiers */
        }
    }
    printf("-unknown symbol at '%c'-\n", ch);
    next_ch();
    return -1;
}

int dumpSym = 0;
void dump_sym() {
    if (dumpSym) {
        printf("(sym:%d/%c/%d)", sym, sym>31?sym:0, int_val);
    }
}

int next_sym() {
    sym = get_sym();
    sym_len = strlen(sym_id);
    // dump_sym();
    return sym;
}

// ---------------------------------------------------------------------------
// Error functions
// ---------------------------------------------------------------------------
int err_expected(const char *expected) {
    printf("-expected '%s', got ", expected);
    dump_sym(); printf("-\n");
    err_no = 1;
    return -1;
}

int error(char *msg) {
    if (msg == NULL) { msg = "-syntax error-"; }
    printf("-error: '%s', sym=", msg);
    dump_sym(); printf("\n");
    err_no = 1;
    return -1;
}

int expect_sym(int sym_val, const char *expected) {
    if (sym != sym_val) { return err_expected(expected); }
    next_sym();
    return 1;
}

int expect_next(int sym_val, const char *expected) {
    next_sym();
    return expect_sym(sym_val, expected);
}

// ---------------------------------------------------------------------------
// Parsing functions
// ---------------------------------------------------------------------------
int stmt_block();
int statement();
int do_def(int type);
int expr();
int math();
int term();

int do_call(char *id, int is_expr) {
    printf("-do_call: %s/is_expr:%d-\n", id, is_expr);
    expect_next(')', ")");
    if (!is_expr) { expect_sym(';', ";"); }
    return 0;
}

int expr_array() {
    printf("-expr_array-");
    next_sym();
    return 0;
}

int expr_assign(char *id) {
    printf("-expr_assign: %s-\n", id);
    next_sym();
    if (expr() == -1) { return -1; }
    expect_sym(';', ";");
    return 0;
}

int expr_incdec(char *id, int sy) {
    char my_id[64];
    int is_pre = id == NULL;
    if (is_pre) {
        next_sym();
        if (sym != SYM_ID) { return err_expected("identifier"); }
        strcpy(my_id, sym_id);
        id = my_id;
    }
    printf("-expr_incdec:%s/sym:%d/pre:%d-\n", id, sy, is_pre);
    expect_next(';', ";");
    return 0;
}

int expr_num(int val) {
    printf("-expr_num: %d-\n", val);
    next_sym();
    return 0;
}

int expr() {
    if (err_no) { return -1; }
    if (sym == ';') { return 0; }
    return 0;
}

int math() {
    if (term() == -1) { return -1; }
    if (sym == '+') { printf("-math: '+'-\n"); next_sym(); math(); }
    if (sym == '-') { printf("-math: '-'-\n"); next_sym(); math(); }
    if (sym == '*') { printf("-math: '*'-\n"); next_sym(); math(); }
    if (sym == '/') { printf("-math: '/'-\n"); next_sym(); math(); }
    return 0;
}

int term() {
    if (sym == SYM_INC) { expr_incdec(0, sym); }
    else if (sym == SYM_DEC) { expr_incdec(0, sym); }
    else if (sym != SYM_ID) { error("stmt: expected identifier"); }
    else if (sym == '(') { do_call(sym_id, 1); }
    else if (sym == '[') { expr_array(); }
    else if (sym == '=') { next_sym(); expr_assign(sym_id); }
    else if (sym == SYM_INC) { expr_incdec(sym_id, sym); }
    else if (sym == SYM_DEC) { expr_incdec(sym_id, sym); }
    else if (sym == SYM_INTVAL) { expr_num(int_val); }
    return 0;
}

int paren_expr() {
    expect_next('(', "(");
    if (expr() == -1) { return -1; }
    return expect_sym(')', ")");
}

int if_stmt() {
    printf("-if_stmt-");
    if (paren_expr() == -1) { return -1; }
    if (stmt_block() == -1) { return -1; }
    return 0;
}

int return_stmt() {
    printf("-return_stmt-");
    return 0;
}

int while_stmt() {
    printf("-while_stmt-");
    if (paren_expr() == -1) { return -1; }
    if (stmt_block() == -1) { return -1; }
    return 0;
}
    
int statement() {
    if (sym == ';') { next_sym(); return 0; }
    else if (sym == SYM_EOI) { return error("unexpected end of input"); }
    else if (sym == SYM_INT) { return do_def(SYM_INT); }
    else if (sym == SYM_CHAR) { return do_def(SYM_CHAR); }
    else if (sym == SYM_VOID) { return do_def(SYM_VOID); }
    else if (sym == SYM_WHILE) { return while_stmt(); }
    else if (sym == SYM_IF) { return if_stmt(); }
    else if (sym == SYM_RETURN) { return return_stmt(); }
    return expr();
}

int stmt_block() {
    if (expect_sym('{', "{") == -1) { return -1; }
    while (err_no == 0 && sym != '}') {
        if (statement() == -1) { return -1; }
    }
    next_sym(); // Skip the closing '}'
    return 0;
}

int def_array_sz() {
    if (sym != SYM_INTVAL) { return err_expected("a number"); }
    int array_size = int_val;
    if (array_size <= 0) {
        printf("-expected a number > 0-\n");
        return -1;
    }
    if (!expect_next(']', "]")) { return -1; }
    return array_size;
}

int def_function() {
    printf("def function ...\n");
    if (expect_sym(')', ")") == -1) { return -1; }
    return stmt_block();
}

int do_def(int type) {
    printf("type (%d): ", type);
    if (type == SYM_VOID) { return error("void not supported"); }
    int is_done = 0;
    char identifier[64];
    while (!is_done && !err_no) {
        int is_pointer = 0;
        next_sym();
        if (sym == '*') {
            is_pointer = 1;
            next_sym();
        }
        if (sym != SYM_ID) {
            return err_expected("identifier");
        }
        strcpy(identifier, sym_id);
        printf("%s%s, ", identifier, is_pointer ? ", (pointer)" : "");
        next_sym();
        if (sym == '(') {
            next_sym(); // Skip the '('
            return def_function();
        }
        printf("variable");
        if (sym == '[') {
            next_sym(); // Skip the '['
            int array_size = def_array_sz();
            if (array_size == -1) { return error("invalid array size"); }
            printf(" [array %d]", array_size);
            // next_sym();
        }
        printf("\n");
        if (sym == ';') {
            next_sym();
            return 0;
        }
        if (sym != ',') {
            printf("-unexpected symbol '%c/%d'-\n", sym, sym);
            return err_expected(", or ;");
        }
        printf("  ");
    }
    return 0;
}

void parse() {
    next_sym();
    while (err_no == 0) {
        if (sym == SYM_EOI) { return; }
        if (sym == SYM_INT)  { do_def(sym); }
        else if (sym == SYM_CHAR) { do_def(sym); }
        else if (sym == SYM_VOID) { do_def(sym); }
        else { printf("-syntax error (def): '%c/%d'-\n", sym>31?sym:0, sym); next_sym(); }
    }
}

// ---------------------------------------------------------------------------
// Code generation functions
// ---------------------------------------------------------------------------
void generate() {
}

// ---------------------------------------------------------------------------
// Output functions
// ---------------------------------------------------------------------------
void output() {
}

// --------------------------------------------------------------------------
//  Main program.

int main(int argc, char *argv[]) {
    if (argc>1) { input_fp = fopen(argv[1], "rt"); }
    else { input_fp = fopen("test.tc", "rt"); }
    err_no = 0;
    parse();     if (err_no) { return err_no; }
    generate();  if (err_no) { return err_no; }
    output();    if (err_no) { return err_no; }
    printf("\n");

    return 0;
}
