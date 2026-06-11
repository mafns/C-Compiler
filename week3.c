/*Expression → Term  
Term → Factor * Factor  
Factor → NUM | (Expression)*/

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <stdarg.h>

#define BUFFER_SIZE 100

typedef enum {
    T_INT, T_FLOAT, T_IF, T_ELSE, T_WHILE, T_PRINT,
    T_ID, T_NUM, T_ASSIGN, T_PLUS, T_MINUS, T_MUL, T_DIV, T_MOD,
    T_LT, T_GT, T_LE, T_GE, T_EQ, T_NEQ, T_AND, T_OR, T_NOT,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_SEMI, T_EOF, T_ERROR
} TokenType;


typedef struct {
    TokenType type;
    char      value[BUFFER_SIZE];
    int       line;   
    int       col;    
} Token;

#define MAX_TOKENS 16384
static Token tokens[MAX_TOKENS];
static int   token_count = 0;
static int   tok_pos     = 0;   

TokenType current_token;
char tokenBuffer[BUFFER_SIZE];
FILE *inputFile;

static int lex_line = 1;
static int lex_col  = 1;

char impwords[][10] = {"int", "float", "if", "else", "while", "print"};
int totalImpwords = 6;

int checkImpword(char *str) {
    for (int idx = 0; idx < totalImpwords; idx++) {
        if (strcmp(str, impwords[idx]) == 0) return 1;
    }
    return 0;
}

typedef struct {
    char name[50];
    char value[50];
    int  type;           
    int  children[30];
    int  num_children;
    int  is_error;       
} Node;

Node tree[5000];
int  next_node_id = 0;
int  target_statement_id = -1;

#define MAX_ERRORS 512
static char error_messages[MAX_ERRORS][512];
static int  error_count  = 0;
static int  parse_failed = 0;

void triggerError(const char *message) {
    if (error_count < MAX_ERRORS) {
        int line = (tok_pos > 0 && tok_pos <= token_count)
                   ? tokens[tok_pos - 1].line : lex_line;
        int col  = (tok_pos > 0 && tok_pos <= token_count)
                   ? tokens[tok_pos - 1].col  : lex_col;
        snprintf(error_messages[error_count++], 512,
                 "Line %d, col %d: %s (near '%s')",
                 line, col, message, tokenBuffer);
    }
    parse_failed = 1;
    
}

int createNode(const char *name, int type, const char *value) {
    if (next_node_id >= 5000) {
        printf("\n>>> COMPILER LIMIT REACHED: Program too large! <<<\n");
        exit(1);
    }
    int id = next_node_id++;
    strcpy(tree[id].name,  name);
    strcpy(tree[id].value, value);
    tree[id].type         = type;
    tree[id].num_children = 0;
    tree[id].is_error     = 0;   
    return id;
}

void addChild(int parent_id, int child_id) {
    if (parent_id >= 0 && child_id >= 0) {
        if (tree[parent_id].num_children >= 30) {
            printf("\n>>> COMPILER LIMIT: Too many items in one block <<<\n");
            exit(1);
        }
        tree[parent_id].children[tree[parent_id].num_children++] = child_id;
    }
}

static void error_location(int *out_line, int *out_col) {
    if (tok_pos > 0 && tok_pos < token_count) {
        Token *cur  = &tokens[tok_pos];
        Token *prev = &tokens[tok_pos - 1];
        if (prev->line < cur->line) {
            *out_line = prev->line;
            *out_col  = prev->col + (int)strlen(prev->value);
            return;
        }
    }
    if (tok_pos < token_count) {
        *out_line = tokens[tok_pos].line;
        *out_col  = tokens[tok_pos].col;
    } else {
        *out_line = lex_line;
        *out_col  = lex_col;
    }
}

static int is_stmt_start_type(TokenType t) {
    return t == T_INT || t == T_FLOAT ||
           t == T_ID  ||
           t == T_IF  || t == T_WHILE || t == T_PRINT;
}

static int is_expr_start(TokenType t) {
    return t == T_NUM || t == T_ID ||
           t == T_LPAREN || t == T_MINUS ||
           t == T_NOT;   
}

static int is_bool_factor_start(TokenType t) {
    return is_expr_start(t) || t == T_NOT;
}

static int is_real_stmt_start(void) {
    if (tok_pos >= token_count) return 0;
    TokenType t   = tokens[tok_pos].type;
    TokenType nxt = (tok_pos + 1 < token_count)
                    ? tokens[tok_pos + 1].type : T_EOF;
    if (t == T_ID)
        return nxt == T_ASSIGN || nxt == T_SEMI;
    if (t == T_IF || t == T_WHILE || t == T_PRINT)
        return nxt == T_LPAREN;
    if (t == T_INT || t == T_FLOAT)
        return nxt == T_ID;
    return 0;
}

static void skip_block(void) {
    if (tok_pos >= token_count || tokens[tok_pos].type != T_LBRACE) return;
    int depth = 0;
    while (tok_pos < token_count && tokens[tok_pos].type != T_EOF) {
        if      (tokens[tok_pos].type == T_LBRACE) depth++;
        else if (tokens[tok_pos].type == T_RBRACE) {
            depth--;
            if (depth == 0) { tok_pos++; return; }
        }
        tok_pos++;
    }
}

static void (*_skip_block_ref)(void) __attribute__((unused)) = skip_block;
static void parse_stmt_list_inner(int parent_id);
static int  Statement(void);

static void scan_block_for_errors(void) {
    if (tok_pos >= token_count || tokens[tok_pos].type != T_LBRACE) return;
    tok_pos++;   

    int tmp = createNode("_scan_block_tmp", 0, "");
    parse_stmt_list_inner(tmp);

    if (tok_pos < token_count && tokens[tok_pos].type == T_RBRACE) {
        tok_pos++;   
    } else if (tok_pos < token_count && tokens[tok_pos].type != T_EOF) {
        int line, col;
        error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: expected '}' to close block but got '%s'",
                     line, col, tokens[tok_pos].value);
    }
}

static void synchronise(void) {
    while (tok_pos < token_count) {
        TokenType t = tokens[tok_pos].type;

        if (t == T_EOF)    return;
        if (t == T_RBRACE) return;   

        if (t == T_SEMI) {
            tok_pos++;
            if (tok_pos >= token_count) return;
            TokenType nxt = tokens[tok_pos].type;
            if (nxt == T_EOF || nxt == T_RBRACE)                    return;
            if (is_stmt_start_type(nxt) && is_real_stmt_start())    return;
            continue;
        }

        if (t == T_LBRACE) {
            scan_block_for_errors();
            if (tok_pos >= token_count) return;
            TokenType nxt = tokens[tok_pos].type;
            if (nxt == T_EOF || nxt == T_RBRACE)                    return;
            if (is_stmt_start_type(nxt) && is_real_stmt_start())    return;
            continue;
        }

        if (is_stmt_start_type(t) && is_real_stmt_start()) return;

        tok_pos++;
    }
}

static int assert_expr_start(void) {
    if (tok_pos < token_count && is_expr_start(tokens[tok_pos].type))
        return 1;
    int line, col;
    error_location(&line, &col);
    if (error_count < MAX_ERRORS)
        snprintf(error_messages[error_count++], 512,
                 "Line %d, col %d: unexpected token in expression: '%s'",
                 line, col,
                 tok_pos < token_count ? tokens[tok_pos].value : "EOF");
    parse_failed = 1;
    return 0;
}

static int assert_bool_factor_start(void) {
    if (tok_pos < token_count && is_bool_factor_start(tokens[tok_pos].type))
        return 1;
    int line, col;
    error_location(&line, &col);
    if (error_count < MAX_ERRORS)
        snprintf(error_messages[error_count++], 512,
                 "Line %d, col %d: unexpected token in condition: '%s'",
                 line, col,
                 tok_pos < token_count ? tokens[tok_pos].value : "EOF");
    parse_failed = 1;
    return 0;
}

#define MAX_LOOKAHEAD 512
static int lookahead_is_bool(void) {
    int depth = 0;
    int i = tok_pos;
    int limit = tok_pos + MAX_LOOKAHEAD;
    if (limit > token_count) limit = token_count;

    while (i < limit) {
        TokenType t = tokens[i].type;

        if (t == T_EOF || t == T_LBRACE) return 0;

        if (t == T_LPAREN) {
            depth++;
        }
        else if (t == T_RPAREN) {
            depth--;
            if (depth == 0) {
                TokenType nxt = (i + 1 < token_count)
                                ? tokens[i + 1].type : T_EOF;

                
                if (nxt == T_AND || nxt == T_OR ||
                    nxt == T_RPAREN || nxt == T_EOF ||
                    nxt == T_LBRACE)
                    return 1;

                return 0;
            }
        }
        else {
            
            if (t == T_LT  || t == T_GT  || t == T_LE  ||
                t == T_GE  || t == T_EQ  || t == T_NEQ ||
                t == T_AND || t == T_OR  || t == T_NOT) {
                return 1;
            }
        }

        i++;
    }

    return 0;
}

static int lex_fgetc(void) {
    int c = fgetc(inputFile);
    if (c == '\n') { lex_line++; lex_col = 1; }
    else if (c != EOF) { lex_col++; }
    return c;
}

static void lex_ungetc(int c) {
    ungetc(c, inputFile);
    if (c == '\n') lex_line--;
    else           lex_col--;
}

static void push_token(TokenType type, const char *val, int line, int col) {
    if (token_count >= MAX_TOKENS) {
        fprintf(stderr, "FATAL: token buffer exhausted\n");
        exit(1);
    }
    tokens[token_count].type = type;
    tokens[token_count].line = line;
    tokens[token_count].col  = col;
    strncpy(tokens[token_count].value, val, BUFFER_SIZE - 1);
    tokens[token_count].value[BUFFER_SIZE - 1] = '\0';
    token_count++;
}

TokenType getNextToken(void) {
    int currentChar;
    while ((currentChar = lex_fgetc()) != EOF) {

        if (isspace(currentChar)) continue;

        int tok_line = lex_line;
        int tok_col  = lex_col - 1;

        if (isalpha(currentChar) || currentChar == '_') {
            int pos = 0;
            tokenBuffer[pos++] = currentChar;
            while (isalnum(currentChar = lex_fgetc()) || currentChar == '_') {
                tokenBuffer[pos++] = currentChar;
            }
            tokenBuffer[pos] = '\0';
            lex_ungetc(currentChar);

            if (checkImpword(tokenBuffer)) {
                printf("Keyword: %s\n", tokenBuffer);
                TokenType ktype = T_ERROR;
                if (strcmp(tokenBuffer, "int")   == 0) ktype = T_INT;
                if (strcmp(tokenBuffer, "float") == 0) ktype = T_FLOAT;
                if (strcmp(tokenBuffer, "if")    == 0) ktype = T_IF;
                if (strcmp(tokenBuffer, "else")  == 0) ktype = T_ELSE;
                if (strcmp(tokenBuffer, "while") == 0) ktype = T_WHILE;
                if (strcmp(tokenBuffer, "print") == 0) ktype = T_PRINT;
                push_token(ktype, tokenBuffer, tok_line, tok_col);
                return ktype;
            } else {
                printf("Identifier: %s\n", tokenBuffer);
                push_token(T_ID, tokenBuffer, tok_line, tok_col);
                return T_ID;
            }
        }

        if (isdigit(currentChar)) {
            int pos = 0, dotCounter = 0, isError = 0;
            tokenBuffer[pos++] = currentChar;
            while (isdigit(currentChar = lex_fgetc()) || currentChar == '.') {
                if (currentChar == '.') dotCounter++;
                tokenBuffer[pos++] = currentChar;
            }
            if (isalpha(currentChar) || currentChar == '_') {
                isError = 1;
                while (isalnum(currentChar) || currentChar == '_') {
                    tokenBuffer[pos++] = currentChar;
                    currentChar = lex_fgetc();
                }
            }
            tokenBuffer[pos] = '\0';
            lex_ungetc(currentChar);

            if (isError) {
                printf("Lexical error: Invalid identifier/literal: %s\n", tokenBuffer);
                push_token(T_ERROR, tokenBuffer, tok_line, tok_col);
                triggerError("Invalid numeric literal format");
                return T_ERROR;
            } else if (dotCounter > 1) {
                printf("Invalid Literal: %s\n", tokenBuffer);
                push_token(T_ERROR, tokenBuffer, tok_line, tok_col);
                triggerError("Multiple decimal points in number");
                return T_ERROR;
            } else if (dotCounter == 1) {
                printf("Float value: %s\n", tokenBuffer);
                push_token(T_NUM, tokenBuffer, tok_line, tok_col);
                return T_NUM;
            } else {
                printf("Integer value: %s\n", tokenBuffer);
                push_token(T_NUM, tokenBuffer, tok_line, tok_col);
                return T_NUM;
            }
        }

        if (currentChar == '=' || currentChar == '!' ||
            currentChar == '<' || currentChar == '>') {
            int nextChar = lex_fgetc();
            if (nextChar == '=') {
                printf("Relational operator: %c=\n", currentChar);
                tokenBuffer[0] = currentChar; tokenBuffer[1] = '='; tokenBuffer[2] = '\0';
                TokenType rtype = T_ERROR;
                if (currentChar == '=') rtype = T_EQ;
                if (currentChar == '!') rtype = T_NEQ;
                if (currentChar == '<') rtype = T_LE;
                if (currentChar == '>') rtype = T_GE;
                push_token(rtype, tokenBuffer, tok_line, tok_col);
                return rtype;
            } else {
                lex_ungetc(nextChar);
                tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
                if (currentChar == '=') {
                    printf("Assignment operator: =\n");
                    push_token(T_ASSIGN, "=", tok_line, tok_col);
                    return T_ASSIGN;
                } else if (currentChar == '!') {
                    printf("Logical operator: !\n");
                    push_token(T_NOT, "!", tok_line, tok_col);
                    return T_NOT;
                } else if (currentChar == '<') {
                    printf("Relational operator: <\n");
                    push_token(T_LT, "<", tok_line, tok_col);
                    return T_LT;
                } else {
                    printf("Relational operator: >\n");
                    push_token(T_GT, ">", tok_line, tok_col);
                    return T_GT;
                }
            }
        }

        if (currentChar == '&') {
            int nextChar = lex_fgetc();
            if (nextChar == '&') {
                printf("Logical operator: &&\n");
                strcpy(tokenBuffer, "&&");
                push_token(T_AND, "&&", tok_line, tok_col);
                return T_AND;
            } else {
                printf("Invalid operator: &\n");
                lex_ungetc(nextChar);
                push_token(T_ERROR, "&", tok_line, tok_col);
                triggerError("Expected '&&'");
                return T_ERROR;
            }
        }

        if (currentChar == '|') {
            int nextChar = lex_fgetc();
            if (nextChar == '|') {
                printf("Logical operator: ||\n");
                strcpy(tokenBuffer, "||");
                push_token(T_OR, "||", tok_line, tok_col);
                return T_OR;
            } else {
                printf("Invalid operator: |\n");
                lex_ungetc(nextChar);
                push_token(T_ERROR, "|", tok_line, tok_col);
                triggerError("Expected '||'");
                return T_ERROR;
            }
        }

        if (currentChar == '+' || currentChar == '-' || currentChar == '*' ||
            currentChar == '/' || currentChar == '%') {
            printf("Arithmetic operator: %c\n", currentChar);
            tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
            TokenType atype = T_ERROR;
            if (currentChar == '+') atype = T_PLUS;
            if (currentChar == '-') atype = T_MINUS;
            if (currentChar == '*') atype = T_MUL;
            if (currentChar == '/') atype = T_DIV;
            if (currentChar == '%') atype = T_MOD;
            push_token(atype, tokenBuffer, tok_line, tok_col);
            return atype;
        }

        if (currentChar == '(' || currentChar == ')' ||
            currentChar == '{' || currentChar == '}' || currentChar == ';') {
            printf("Delimiter: %c\n", currentChar);
            tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
            TokenType dtype = T_ERROR;
            if (currentChar == '(') dtype = T_LPAREN;
            if (currentChar == ')') dtype = T_RPAREN;
            if (currentChar == '{') dtype = T_LBRACE;
            if (currentChar == '}') dtype = T_RBRACE;
            if (currentChar == ';') dtype = T_SEMI;
            push_token(dtype, tokenBuffer, tok_line, tok_col);
            return dtype;
        }

        printf("Lexical error: Unknown character identified: %c\n", currentChar);
        tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
        push_token(T_ERROR, tokenBuffer, tok_line, tok_col);
        triggerError("Unrecognized character");
        return T_ERROR;
    }

    push_token(T_EOF, "EOF", lex_line, lex_col);
    return T_EOF;
}

int match(TokenType expected, const char *expected_str) {
    if (tok_pos < token_count && tokens[tok_pos].type == expected) {
        const char *val = (expected == T_ID || expected == T_NUM)
                          ? tokens[tok_pos].value : expected_str;
        int id = createNode(expected_str, 1, val);
        strncpy(tokenBuffer, tokens[tok_pos].value, BUFFER_SIZE - 1);
        tok_pos++;
        return id;
    } else {
        const char *got = (tok_pos < token_count) ? tokens[tok_pos].value : "EOF";
        int line, col;
        error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: expected '%s' but got '%s'",
                     line, col, expected_str, got);
        parse_failed = 1;
        return -1;
    }
}

int Expression(void);
int Statement(void);
int BoolExpr(void);

int Factor(void) {
    if (!assert_expr_start()) return -1;   

    int id = createNode("Factor", 0, "");
    if (tok_pos < token_count && tokens[tok_pos].type == T_ID) {
        int r = match(T_ID, "ID");
        if (r < 0) return -1;
        addChild(id, r);
    } else if (tok_pos < token_count && tokens[tok_pos].type == T_NUM) {
        int r = match(T_NUM, "NUM");
        if (r < 0) return -1;
        addChild(id, r);
    } else if (tok_pos < token_count && tokens[tok_pos].type == T_LPAREN) {
        int r = match(T_LPAREN, "(");
        if (r < 0) return -1;
        addChild(id, r);
        
        if (!assert_bool_factor_start()) return -1;
        int sub = lookahead_is_bool() ? BoolExpr() : Expression();
        if (sub < 0) return -1;
        addChild(id, sub);
        int rp = match(T_RPAREN, ")");
        if (rp < 0) return -1;
        addChild(id, rp);
    } else if (tok_pos < token_count && tokens[tok_pos].type == T_NOT) {
            int r = match(T_NOT, "!");
            if (r < 0) return -1;
            addChild(id, r);

            if (tok_pos < token_count && tokens[tok_pos].type == T_LPAREN) {
                int lp = match(T_LPAREN, "(");
                if (lp < 0) return -1;
                addChild(id, lp);

                int sub = BoolExpr();   
                if (sub < 0) return -1;
                addChild(id, sub);

                int rp = match(T_RPAREN, ")");
                if (rp < 0) return -1;
                addChild(id, rp);
            } else {
                int sub = Factor();
                if (sub < 0) return -1;
                addChild(id, sub);
            }
        
    } else if (tok_pos < token_count && tokens[tok_pos].type == T_MINUS) {
        int r = match(T_MINUS, "-");
        if (r < 0) return -1;
        addChild(id, r);
        if (!assert_expr_start()) return -1;   
        int sub = Factor();
        if (sub < 0) return -1;
        addChild(id, sub);
    } else {
        int line, col; error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: Expected ID, NUM, '-', '!' or '(' but got '%s'",
                     line, col,
                     tok_pos < token_count ? tokens[tok_pos].value : "EOF");
        parse_failed = 1;
        return -1;
    }
    return id;
}

int Term(void) {
    if (!assert_expr_start()) return -1;   

    int id = createNode("Term", 0, "");
    int f = Factor();
    if (f < 0) return -1;
    addChild(id, f);
    while (tok_pos < token_count &&
           (tokens[tok_pos].type == T_MUL ||
            tokens[tok_pos].type == T_DIV ||
            tokens[tok_pos].type == T_MOD)) {
        int op = -1;
        if      (tokens[tok_pos].type == T_MUL) op = match(T_MUL, "*");
        else if (tokens[tok_pos].type == T_DIV) op = match(T_DIV, "/");
        else                                    op = match(T_MOD, "%");
        if (op < 0) return -1;
        addChild(id, op);
        if (!assert_expr_start()) return -1;   
        int f2 = Factor();
        if (f2 < 0) return -1;
        addChild(id, f2);
    }
    return id;
}

int Expression(void) {
    if (!assert_expr_start()) return -1;   

    int id = createNode("Expression", 0, "");
    int t = Term();
    if (t < 0) return -1;
    addChild(id, t);

    while (tok_pos < token_count &&
           (tokens[tok_pos].type == T_PLUS ||
            tokens[tok_pos].type == T_MINUS)) {
        int op = (tokens[tok_pos].type == T_PLUS)
                 ? match(T_PLUS, "+") : match(T_MINUS, "-");
        if (op < 0) return -1;
        addChild(id, op);
        if (!assert_expr_start()) return -1;   
        int t2 = Term();
        if (t2 < 0) return -1;
        addChild(id, t2);
    }
    return id;
}

int RelationalExpr(void) {
    int id = createNode("RelationalExpr", 0, "");

    if (!assert_expr_start()) return -1;   
    int left = Expression();
    if (left < 0) return -1;
    addChild(id, left);

    if (tok_pos < token_count &&
        tokens[tok_pos].type >= T_LT && tokens[tok_pos].type <= T_NEQ) {
        int op = -1;
        if      (tokens[tok_pos].type == T_LT)  op = match(T_LT,  "<");
        else if (tokens[tok_pos].type == T_GT)  op = match(T_GT,  ">");
        else if (tokens[tok_pos].type == T_LE)  op = match(T_LE,  "<=");
        else if (tokens[tok_pos].type == T_GE)  op = match(T_GE,  ">=");
        else if (tokens[tok_pos].type == T_EQ)  op = match(T_EQ,  "==");
        else                                    op = match(T_NEQ, "!=");
        if (op < 0) return -1;
        addChild(id, op);
        if (!assert_expr_start()) return -1;   
        int right = Expression();
        if (right < 0) return -1;
        addChild(id, right);
    }
    return id;
}

int BoolExpr(void) {
    if (!assert_bool_factor_start()) return -1;   

    int id = createNode("BoolExpr", 0, "");
    int rel = RelationalExpr();
    if (rel < 0) return -1;
    addChild(id, rel);

    while (tok_pos < token_count &&
           (tokens[tok_pos].type == T_AND || tokens[tok_pos].type == T_OR)) {
        int op = (tokens[tok_pos].type == T_AND)
                 ? match(T_AND, "&&") : match(T_OR, "||");
        if (op < 0) return -1;
        addChild(id, op);
        if (!assert_bool_factor_start()) return -1;   
        int rel2 = RelationalExpr();
        if (rel2 < 0) return -1;
        addChild(id, rel2);
    }
    return id;
}

static void parse_stmt_list_inner(int parent_id) {
    while (tok_pos < token_count &&
           tokens[tok_pos].type != T_RBRACE &&
           tokens[tok_pos].type != T_EOF) {
        int s = Statement();
        if (s >= 0) addChild(parent_id, s);
    }
}

int Statement(void) {
    int id             = createNode("Statement", 0, "");
    int is_non_trivial = 0;
    int failed         = 0;
    int saved_errors   = error_count;
    int prev_failed    = parse_failed;
    parse_failed = 0;

    if (tok_pos < token_count &&
        (tokens[tok_pos].type == T_INT || tokens[tok_pos].type == T_FLOAT)) {

        int decl = createNode("Declaration", 0, "");
        int kw   = (tokens[tok_pos].type == T_INT)
                   ? match(T_INT, "int") : match(T_FLOAT, "float");
        if (kw < 0) { failed = 1; goto recover; }
        addChild(decl, kw);

        
        if (tok_pos >= token_count || tokens[tok_pos].type != T_ID) {
            int line = tokens[tok_pos < token_count ? tok_pos : token_count-1].line;
            int col  = tokens[tok_pos < token_count ? tok_pos : token_count-1].col;
            while (tok_pos < token_count &&
                   tokens[tok_pos].type != T_SEMI   &&
                   tokens[tok_pos].type != T_EOF    &&
                   tokens[tok_pos].type != T_RBRACE)
                tok_pos++;
            if (tok_pos < token_count && tokens[tok_pos].type == T_SEMI)
                tok_pos++;
            if (error_count < MAX_ERRORS)
                snprintf(error_messages[error_count++], 512,
                         "Line %d, col %d: expected identifier after type keyword but got '%s'",
                         line, col,
                         tok_pos < token_count ? tokens[tok_pos].value : "EOF");
            parse_failed = 1; failed = 1; goto recover;
        }

        int id_node = match(T_ID, "ID");
        if (id_node < 0) { failed = 1; goto recover; }
        addChild(decl, id_node);

        if (tok_pos < token_count && tokens[tok_pos].type == T_ASSIGN) {
            int eq = match(T_ASSIGN, "=");
            if (eq < 0) { failed = 1; goto recover; }
            addChild(decl, eq);
            int ex = Expression();
            if (ex < 0) { failed = 1; goto recover; }
            addChild(decl, ex);
            is_non_trivial = 1;
        }

        int sc = match(T_SEMI, ";");
        if (sc < 0) { failed = 1; goto recover; }
        addChild(decl, sc);
        addChild(id, decl);

    } else if (tok_pos < token_count && tokens[tok_pos].type == T_ID) {
        int assign  = createNode("Assignment", 0, "");
        int id_node = match(T_ID,     "ID"); if (id_node < 0) { failed = 1; goto recover; }
        addChild(assign, id_node);
        int eq      = match(T_ASSIGN, "=");  if (eq  < 0)     { failed = 1; goto recover; }
        addChild(assign, eq);
        int ex      = Expression();          if (ex  < 0)     { failed = 1; goto recover; }
        addChild(assign, ex);
        int sc      = match(T_SEMI,   ";");  if (sc  < 0)     { failed = 1; goto recover; }
        addChild(assign, sc);
        addChild(id, assign);
        is_non_trivial = 1;

    } else if (tok_pos < token_count && tokens[tok_pos].type == T_WHILE) {
        int wh = createNode("WhileLoop", 0, "");
        int kw = match(T_WHILE,  "while"); if (kw < 0) { failed = 1; goto recover; }
        addChild(wh, kw);
        int lp = match(T_LPAREN, "(");     if (lp < 0) { failed = 1; goto recover; }
        addChild(wh, lp);
        int be = BoolExpr();               if (be < 0) { failed = 1; goto recover; }
        addChild(wh, be);
        int rp = match(T_RPAREN, ")");     if (rp < 0) { failed = 1; goto recover; }
        addChild(wh, rp);
        int lb = match(T_LBRACE, "{");     if (lb < 0) { failed = 1; goto recover; }
        addChild(wh, lb);
        parse_stmt_list_inner(wh);
        if (parse_failed) { failed = 1; goto recover; }
        int rb = match(T_RBRACE, "}");     if (rb < 0) { failed = 1; goto recover; }
        addChild(wh, rb);
        addChild(id, wh);

    } else if (tok_pos < token_count && tokens[tok_pos].type == T_IF) {
        int ifst = createNode("IfStatement", 0, "");
        int kw = match(T_IF,     "if");    if (kw < 0) { failed = 1; goto recover; }
        addChild(ifst, kw);
        int lp = match(T_LPAREN, "(");     if (lp < 0) { failed = 1; goto recover; }
        addChild(ifst, lp);
        int be = BoolExpr();               if (be < 0) { failed = 1; goto recover; }
        addChild(ifst, be);
        int rp = match(T_RPAREN, ")");     if (rp < 0) { failed = 1; goto recover; }
        addChild(ifst, rp);
        int lb = match(T_LBRACE, "{");     if (lb < 0) { failed = 1; goto recover; }
        addChild(ifst, lb);
        parse_stmt_list_inner(ifst);
        if (parse_failed) { failed = 1; goto recover; }
        int rb = match(T_RBRACE, "}");     if (rb < 0) { failed = 1; goto recover; }
        addChild(ifst, rb);
        if (tok_pos < token_count && tokens[tok_pos].type == T_ELSE) {
            int el  = match(T_ELSE,   "else"); if (el  < 0) { failed = 1; goto recover; }
            addChild(ifst, el);
            int lb2 = match(T_LBRACE, "{");    if (lb2 < 0) { failed = 1; goto recover; }
            addChild(ifst, lb2);
            parse_stmt_list_inner(ifst);
            if (parse_failed) { failed = 1; goto recover; }
            int rb2 = match(T_RBRACE, "}");    if (rb2 < 0) { failed = 1; goto recover; }
            addChild(ifst, rb2);
        }
        addChild(id, ifst);

    } else if (tok_pos < token_count && tokens[tok_pos].type == T_PRINT) {
        int pr = createNode("PrintStatement", 0, "");
        int kw = match(T_PRINT,  "print"); if (kw < 0) { failed = 1; goto recover; }
        addChild(pr, kw);
        int lp = match(T_LPAREN, "(");     if (lp < 0) { failed = 1; goto recover; }
        addChild(pr, lp);
        int ex = Expression();             if (ex < 0) { failed = 1; goto recover; }
        addChild(pr, ex);
        int rp = match(T_RPAREN, ")");     if (rp < 0) { failed = 1; goto recover; }
        addChild(pr, rp);

        if (tok_pos >= token_count || tokens[tok_pos].type != T_SEMI) {
            Token *prev = (tok_pos > 0) ? &tokens[tok_pos - 1] : &tokens[0];
            if (error_count < MAX_ERRORS)
                snprintf(error_messages[error_count++], 512,
                         "Line %d, col %d: expected ';' after print statement but got '%s'",
                         prev->line,
                         prev->col + (int)strlen(prev->value),
                         tok_pos < token_count ? tokens[tok_pos].value : "EOF");
            parse_failed = 1; failed = 1; goto recover;
        }
        int sc = match(T_SEMI, ";");       if (sc < 0) { failed = 1; goto recover; }
        addChild(pr, sc);
        addChild(id, pr);

    } else {
        int line, col; error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: unrecognized statement starting with '%s'",
                     line, col,
                     tok_pos < token_count ? tokens[tok_pos].value : "EOF");
        parse_failed = 1;
        failed = 1;
    }

    
    if (!failed) {
        parse_failed = prev_failed;
        if (is_non_trivial && target_statement_id == -1)
            target_statement_id = id;
        return id;
    }

recover:
    
    if (error_count == saved_errors) {
        int line, col; error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: syntax error near '%s'",
                     line, col,
                     tok_pos < token_count ? tokens[tok_pos].value : "EOF");
    }
    synchronise();
    int err_node = createNode("ERROR", 0, "");
    tree[err_node].is_error = 1;
    addChild(id, err_node);
    parse_failed = prev_failed;
    return id;
}

int Program(void) {
    int id = createNode("Program", 0, "");

    while (tok_pos < token_count && tokens[tok_pos].type != T_EOF)
        addChild(id, Statement());

    
    while (tok_pos < token_count && tokens[tok_pos].type != T_EOF) {
        int line, col; error_location(&line, &col);
        if (error_count < MAX_ERRORS)
            snprintf(error_messages[error_count++], 512,
                     "Line %d, col %d: unexpected token '%s' at top level",
                     line, col, tokens[tok_pos].value);
        tok_pos++;
        while (tok_pos < token_count && tokens[tok_pos].type != T_EOF)
            addChild(id, Statement());
    }

    return id;
}

void printTree(int node_id, int depth) {
    if (node_id < 0) return;
    for (int i = 0; i < depth; i++) printf("  | ");

    if (tree[node_id].type == 0) printf("[%s]\n", tree[node_id].name);
    else                         printf("'%s'\n",  tree[node_id].value);

    for (int i = 0; i < tree[node_id].num_children; i++)
        printTree(tree[node_id].children[i], depth + 1);
}

void generateDerivation(int root_id, int isLMD) {
    int derivation[1000];
    int length = 1;
    derivation[0] = root_id;

    while (1) {
        printf("           => ");
        for (int i = 0; i < length; i++) {
            int n_id = derivation[i];
            if (tree[n_id].type == 1) printf("%s ", tree[n_id].value);
            else                      printf("%s ", tree[n_id].name);
        }
        printf("\n");

        int target_idx = -1;
        if (isLMD) {
            for (int i = 0; i < length; i++) {
                if (tree[derivation[i]].type == 0 &&
                    tree[derivation[i]].num_children > 0) {
                    target_idx = i; break;
                }
            }
        } else {
            for (int i = length - 1; i >= 0; i--) {
                if (tree[derivation[i]].type == 0 &&
                    tree[derivation[i]].num_children > 0) {
                    target_idx = i; break;
                }
            }
        }
        if (target_idx == -1) break;

        int nt_id = derivation[target_idx];
        int shift = tree[nt_id].num_children - 1;
        for (int i = length - 1; i > target_idx; i--)
            derivation[i + shift] = derivation[i];
        for (int i = 0; i < tree[nt_id].num_children; i++)
            derivation[target_idx + i] = tree[nt_id].children[i];
        length += shift;
    }
}

#define MAX_VALID_STMTS 1024
static int valid_stmts[MAX_VALID_STMTS];
static int valid_stmt_count = 0;

static void collect_valid_stmts(int nid) {
    if (nid < 0) return;
    if (strcmp(tree[nid].name, "Statement") == 0) {
        int has_error = 0;
        for (int i = 0; i < tree[nid].num_children; i++)
            if (tree[tree[nid].children[i]].is_error) { has_error = 1; break; }
        if (!has_error && valid_stmt_count < MAX_VALID_STMTS)
            valid_stmts[valid_stmt_count++] = nid;
        return;
    }
    for (int i = 0; i < tree[nid].num_children; i++)
        collect_valid_stmts(tree[nid].children[i]);
}

static void stmt_source(int nid, char *buf, int bufsz) {
    if (nid < 0) return;
    if (tree[nid].type == 1) {
        int cur = (int)strlen(buf);
        if (cur + 2 < bufsz) {
            strncat(buf, tree[nid].value, bufsz - cur - 2);
            strncat(buf, " ", 2);
        }
        return;
    }
    for (int i = 0; i < tree[nid].num_children; i++)
        stmt_source(tree[nid].children[i], buf, bufsz);
}

int main(void) {
    inputFile = fopen("input.txt", "r");
    if (!inputFile) { printf("Error: Could not open input.txt\n"); return 1; }

    printf("\n=========================================\n");
    printf("1. LEXICAL ANALYSIS (Token Stream)\n");
    printf("=========================================\n");
    TokenType t;

    do { t = getNextToken(); } while (t != T_EOF);
    int lex_errors = 0;
    for (int i = 0; i < token_count; i++)
        if (tokens[i].type == T_ERROR) lex_errors++;

    if (lex_errors) {
        printf("\n=========================================\n");
        printf("LEXICAL ERRORS DETECTED\n");
        printf("=========================================\n");
        for (int i = 0; i < error_count; i++)
            printf("  [%d] %s\n", i + 1, error_messages[i]);
        printf("  %d lexical error(s) — fix and re-run.\n", lex_errors);
        fclose(inputFile);
        return 1;
    }

    error_count  = 0;
    parse_failed = 0;
    tok_pos      = 0;

    int root_id = Program();

    fclose(inputFile);

    if (error_count > 0) {
        printf("\n=========================================\n");
        printf("  SYNTAX ERRORS DETECTED\n");
        printf("=========================================\n");
        for (int i = 0; i < error_count; i++)
            printf("  [%d] Syntax Error: %s\n", i + 1, error_messages[i]);
        printf("=========================================\n");
        printf("\n  X  %d syntax error(s) found. Fix the errors above and re-run.\n\n",
               error_count);
        return 1;
    }

    printf("\n=========================================\n");
    printf("STATUS: >>> VALID SOURCE CODE <<<\n");
    printf("=========================================\n\n");

    printf("2. FULL PARSE TREE:\n");
    printf("-----------------------------------------\n");
    printTree(root_id, 0);
    collect_valid_stmts(root_id);
    if (valid_stmt_count == 0 || target_statement_id == -1) {
        printf("\n  No valid statements available for derivation.\n\n");
        return 0;
    }

    printf("\n=========================================\n");
    printf("  SELECT A STATEMENT for LMD / RMD\n");
    printf("=========================================\n");
    for (int i = 0; i < valid_stmt_count; i++) {
        int sid   = valid_stmts[i];
        int inner = (tree[sid].num_children > 0) ? tree[sid].children[0] : -1;
        char src[256] = {0};
        stmt_source(sid, src, sizeof src);
        printf("  [%d]  %-18s  %s\n", i + 1,
               inner >= 0 ? tree[inner].name : "Statement", src);
    }
    printf("=========================================\n");

    int choice = -1;
    while (choice < 1 || choice > valid_stmt_count) {
        printf("\n  Enter statement number: ");
        if (scanf("%d", &choice) != 1) { choice = -1; while (getchar() != '\n'); }
        if (choice < 1 || choice > valid_stmt_count)
            printf("  Please enter a number between 1 and %d.\n", valid_stmt_count);
    }

    int sel = valid_stmts[choice - 1];

    printf("\n=========================================\n");
    printf("3. LEFTMOST DERIVATION (Selected Statement)\n");
    printf("=========================================\n");
    generateDerivation(sel, 1);

    printf("\n=========================================\n");
    printf("4. RIGHTMOST DERIVATION (Selected Statement)\n");
    printf("=========================================\n");
    generateDerivation(sel, 0);

    return 0;
}
