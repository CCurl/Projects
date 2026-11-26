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
 *                  <expr> ";" |
 *                  ";"
 *  <paren_expr> ::= "(" <expr> ")"
 *  <expr> ::= <test> | <id> "=" <expr> | <id> "[" <expr> "]" "=" <expr>
 *  <test> ::= <math> | <math> "<" <math> | <math> ">" <math>
 *  <math> ::= <term> | <math> <math_op> <term>
 *  <math_op> ::= "+" | "-" | "*" | "/"
 *  <term> ::= <id> | <int_func_call> | <id> "[" <expr> "]" | <array_ref> | <int> | <paren_expr> | "-" <term>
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
int int_val = 0, sym;
char sym_str[64], str_val[256];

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
    SYM_ID, SYM_STR, SYM_INTVAL, SYM_CHARVAL, TYPE_INT, TYPE_CHAR, TYPE_VOID
};

char *key_words[] = { "", "return", "if", "else", "while", "void", "int", "char", NULL };

int get_sym() {
  startOver:
  sym_len = 0; int_val = 0;
  sym_str[0] = 0; sym_str[1] = 0;
  while (BTWI(ch,1,32)) { next_ch(); }
  int c = ch;
  switch (ch) {
      case EOF: return SYM_EOI;
      case '{': next_ch(); return c;
      case '}': next_ch(); return c;
      case '(': next_ch(); return c;
      case ')': next_ch(); return c;
      case '+': next_ch(); return c;
      case '-': next_ch(); return c;
      case '*': next_ch(); return c;
      case '<': next_ch(); return c;
      case '>': next_ch(); return c;
      case ';': next_ch(); return c;
      case '=': next_ch(); return c;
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
            next_ch();
            while (ch != EOF && ch != '"') {
                if (sym_len >= 255) { printf("-string too long-"); return -1; }
                str_val[sym_len++] = ch;
                next_ch();
            }
            if (ch == '"') { next_ch(); }
            str_val[sym_len] = 0;
            return SYM_STR;
        }
        if (isAlpha(ch)) {
            while (isAlphaNum(ch)) {
                if (sym_len >= 63) { printf("-identifier too long-"); return -1; }
                sym_str[sym_len++]=ch;
                next_ch();
            }
            sym_str[sym_len] = 0;
            int i = 1;
            while (key_words[i] != NULL) { 
                if (strcmp(sym_str, key_words[i]) == 0) { return i; }
                i++;
            }
            return SYM_ID; /* default symbol type for identifiers */
        }
    }
    printf("-unknown symbol %s-\n", sym_str);
    next_ch();
    return -1;
}

int next_sym() {
    sym = get_sym();
    sym_len = strlen(sym_str);
    // printf("-sym_str:%d/%d/%s/%d-", sym_len, sym_str[0], sym_str, int_val);
    return sym;
}

// ---------------------------------------------------------------------------
// Parsing functions
// ---------------------------------------------------------------------------
int err_expected(const char *expected) {
    printf("-expected '%s'-\n", expected);
    return -1;
}

int expect_next(int sym_val, const char *expected) {
    if (next_sym() != sym_val) {
        printf("-expected '%s'-\n", expected);
        return 0;
    }
    return 1;
}

int error(const char *msg) {
    printf("-error: '%s'-\n", msg);
    return -1;
}

int statement() {
    while (sym != '}') {
        if (sym == SYM_EOI) { return error("unexpected end of input"); }
        printf("-sym:%c/%d-", sym>31?sym:0, sym);
        next_sym();
        // return error("statement not implemented");
    }
    return 0;
}

int do_array() {
    // next_sym(); // Skip the '['
    if (!expect_next(SYM_INTVAL, "a number")) { return -1; }
    int array_size = int_val;
    if (!expect_next(']', "]")) { return -1; }
    if (array_size <= 0) {
        printf("-expected a number > 0-\n");
        return -1;
    }
    return array_size;
}

int do_function() {
    next_sym();
    if (sym != ')') { return err_expected(")"); }
    next_sym();
    if (sym != '{') { return err_expected("{"); }
    next_sym();
    if (statement() == -1) { return -1; }
    if (sym != '}') { return err_expected("}"); }
    next_sym();
    return 0;
}

int do_def(int type) {
    printf("type (%d): ", type);
    int is_done = 0;
    char identifier[64];
    while (!is_done) {
        int is_pointer = 0;
        next_sym();
        if (sym == '*') {
            if (type == SYM_VOID) { return error("void pointer not allowed"); }
            is_pointer = 1;
            next_sym();
        }
        if (sym != SYM_ID) {
            return err_expected("identifier");
        }
        strcpy(identifier, sym_str);
        printf("%s%s, ", identifier, is_pointer ? ", (pointer)" : "");
        next_sym();
        if (sym == '(') {
            printf("function ...\n");
            return do_function();
        }
        if (type == SYM_VOID) { return error("void variable not allowed"); }
        printf("variable");
        if (sym == '[') {
            int array_size = do_array();
            if (array_size == -1) { return error("invalid array size"); }
            printf(" [array %d]", array_size);
            next_sym();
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
    while (1) {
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
    parse();
    generate();
    output();
    printf("\n");

    return 0;
}
