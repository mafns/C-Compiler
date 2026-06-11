#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#define BUFFER_SIZE 100

typedef enum {
    T_INT, T_FLOAT, T_IF, T_ELSE, T_WHILE, T_PRINT,
    T_ID, T_NUM, T_ASSIGN, T_PLUS, T_MINUS, T_MUL, T_DIV, T_MOD,
    T_LT, T_GT, T_LE, T_GE, T_EQ, T_NEQ, T_AND, T_OR, T_NOT,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_SEMI, T_EOF, T_ERROR
} TokenType;

TokenType current_token;
char tokenBuffer[BUFFER_SIZE];
FILE *inputFile;

char impwords[][10] = {"int", "float", "if", "else", "while", "print"};
int totalImpwords = 6;

int checkImpword(char *str) { 
    for(int idx = 0; idx < totalImpwords; idx++) {
        if(strcmp(str, impwords[idx]) == 0) return 1;
    }
    return 0;
}

typedef struct {
    char name[50];
    char value[50];
    int type;           
    int children[30];   
    int num_children;
} Node;

Node tree[5000];        
int next_node_id = 0;   
int target_statement_id = -1; 

void triggerError(const char* message) {
    printf("\n>>> SYNTAX ERROR: %s (near '%s') <<<\n\n", message, tokenBuffer);
    exit(1);
}

int createNode(const char* name, int type, const char* value) {
    if (next_node_id >= 5000) {
        printf("\n>>> COMPILER LIMIT REACHED: Program too large! <<<\n");
        exit(1);
    }
    int id = next_node_id++;
    strcpy(tree[id].name, name);
    strcpy(tree[id].value, value);
    tree[id].type = type;
    tree[id].num_children = 0;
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

TokenType getNextToken() {
    int currentChar;
    while((currentChar = fgetc(inputFile)) != EOF) {
        
        if(isspace(currentChar)) continue;

        if(isalpha(currentChar) || currentChar == '_') { 
            int pos = 0;
            tokenBuffer[pos++] = currentChar;
            while(isalnum(currentChar = fgetc(inputFile)) || currentChar == '_') { 
                tokenBuffer[pos++] = currentChar; 
            }
            tokenBuffer[pos] = '\0';
            ungetc(currentChar, inputFile);

            if(checkImpword(tokenBuffer)) {
                printf("Keyword: %s\n", tokenBuffer);
                if(strcmp(tokenBuffer, "int") == 0) return T_INT;
                if(strcmp(tokenBuffer, "float") == 0) return T_FLOAT;
                if(strcmp(tokenBuffer, "if") == 0) return T_IF;
                if(strcmp(tokenBuffer, "else") == 0) return T_ELSE;
                if(strcmp(tokenBuffer, "while") == 0) return T_WHILE;
                if(strcmp(tokenBuffer, "print") == 0) return T_PRINT;
            } else {
                printf("Identifier: %s\n", tokenBuffer);
                return T_ID;
            }
        }

        if(isdigit(currentChar)) { 
            int pos = 0;
            int dotCounter = 0;
            int isError = 0; 
            tokenBuffer[pos++] = currentChar;

            while(isdigit(currentChar = fgetc(inputFile)) || currentChar == '.') {
                if(currentChar == '.') dotCounter++;
                tokenBuffer[pos++] = currentChar;
            }
            
            if(isalpha(currentChar) || currentChar == '_') {
                isError = 1;
                while(isalnum(currentChar) || currentChar == '_') {
                    tokenBuffer[pos++] = currentChar;
                    currentChar = fgetc(inputFile);
                }
            }

            tokenBuffer[pos] = '\0';
            ungetc(currentChar, inputFile);

            if(isError) {
                printf("Lexical error: Invalid identifier/literal: %s\n", tokenBuffer);
                triggerError("Invalid numeric literal format");
            }
            else if(dotCounter > 1) {
                printf("Invalid Literal: %s\n", tokenBuffer);
                triggerError("Multiple decimal points in number");
            }
            else if(dotCounter == 1) {
                printf("Float value: %s\n", tokenBuffer);
                return T_NUM;
            }
            else {
                printf("Integer value: %s\n", tokenBuffer);
                return T_NUM;
            }
        }

        if (currentChar == '=' || currentChar == '!' || currentChar == '<' || currentChar == '>') { 
            int nextChar = fgetc(inputFile);
            if (nextChar == '=') { 
                printf("Relational operator: %c=\n", currentChar);
                tokenBuffer[0] = currentChar; tokenBuffer[1] = '='; tokenBuffer[2] = '\0';
                if (currentChar == '=') return T_EQ;
                if (currentChar == '!') return T_NEQ;
                if (currentChar == '<') return T_LE;
                if (currentChar == '>') return T_GE;
            } else {
                ungetc(nextChar, inputFile); 
                tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
                if (currentChar == '=') { printf("Assignment operator: =\n"); return T_ASSIGN; }
                else if (currentChar == '!') { printf("Logical operator: !\n"); return T_NOT; }
                else if (currentChar == '<') { printf("Relational operator: <\n"); return T_LT; }
                else if (currentChar == '>') { printf("Relational operator: >\n"); return T_GT; }
            }
        }

        if (currentChar == '&') { 
            int nextChar = fgetc(inputFile);
            if (nextChar == '&') {
                printf("Logical operator: &&\n");
                strcpy(tokenBuffer, "&&");
                return T_AND;
            } else { 
                printf("Invalid operator: &\n"); ungetc(nextChar, inputFile); 
                triggerError("Expected '&&'");
            }
        }

        if (currentChar == '|') { 
            int nextChar = fgetc(inputFile);
            if (nextChar == '|') {
                printf("Logical operator: ||\n");
                strcpy(tokenBuffer, "||");
                return T_OR;
            } else { 
                printf("Invalid operator: |\n"); ungetc(nextChar, inputFile); 
                triggerError("Expected '||'");
            }
        }

        if (currentChar == '+' || currentChar == '-' || currentChar == '*' || currentChar == '/' || currentChar == '%') {
            printf("Arithmetic operator: %c\n", currentChar); 
            tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
            if (currentChar == '+') return T_PLUS;
            if (currentChar == '-') return T_MINUS;
            if (currentChar == '*') return T_MUL;
            if (currentChar == '/') return T_DIV;
            if (currentChar == '%') return T_MOD;
        }

        if (currentChar == '(' || currentChar == ')' || currentChar == '{' || currentChar == '}' || currentChar == ';') {
            printf("Delimiter: %c\n", currentChar); 
            tokenBuffer[0] = currentChar; tokenBuffer[1] = '\0';
            if (currentChar == '(') return T_LPAREN;
            if (currentChar == ')') return T_RPAREN;
            if (currentChar == '{') return T_LBRACE;
            if (currentChar == '}') return T_RBRACE;
            if (currentChar == ';') return T_SEMI;
        }

        printf("Lexical error: Unknown character identified: %c\n", currentChar);
        triggerError("Unrecognized character");
    }
    return T_EOF;
}

int match(TokenType expected, const char* expected_str) {
    if (current_token == expected) {
        const char* val = (expected == T_ID || expected == T_NUM) ? tokenBuffer : expected_str;
        int id = createNode(expected_str, 1, val);
        current_token = getNextToken();
        return id;
    } else {
        triggerError("Unexpected token or missing delimiter");
        return -1;
    }
}

int Expression();
int Statement();
int BoolExpr();  

int Factor() {
    int id = createNode("Factor", 0, "");
    if (current_token == T_ID) addChild(id, match(T_ID, "ID"));
    else if (current_token == T_NUM) addChild(id, match(T_NUM, "NUM"));
    else if (current_token == T_LPAREN) {
        addChild(id, match(T_LPAREN, "("));
        
        addChild(id, BoolExpr()); 
        
        addChild(id, match(T_RPAREN, ")"));
    } else if (current_token == T_NOT) {
        addChild(id, match(T_NOT, "!"));
        addChild(id, Factor());
    } 
    else if (current_token == T_MINUS) {
        addChild(id, match(T_MINUS, "-"));
        addChild(id, Factor());
    } 
    else triggerError("Expected ID, NUM, '-', '!', or '('");
    return id;
}

int Term() {
    int id = createNode("Term", 0, "");
    addChild(id, Factor());
    while (current_token == T_MUL || current_token == T_DIV || current_token == T_MOD) {
        if (current_token == T_MUL) addChild(id, match(T_MUL, "*"));
        else if (current_token == T_DIV) addChild(id, match(T_DIV, "/"));
        else addChild(id, match(T_MOD, "%"));
        addChild(id, Factor());
    }
    return id;
}

int Expression() {
    int id = createNode("Expression", 0, "");
    addChild(id, Term());
    while (current_token == T_PLUS || current_token == T_MINUS) {
        if (current_token == T_PLUS) addChild(id, match(T_PLUS, "+"));
        else addChild(id, match(T_MINUS, "-"));
        addChild(id, Term());
    }
    return id;
}

int RelationalExpr() {
    int id = createNode("RelationalExpr", 0, "");
    addChild(id, Expression());
    if (current_token >= T_LT && current_token <= T_NEQ) {
        if (current_token == T_LT) addChild(id, match(T_LT, "<"));
        else if (current_token == T_GT) addChild(id, match(T_GT, ">"));
        else if (current_token == T_LE) addChild(id, match(T_LE, "<="));
        else if (current_token == T_GE) addChild(id, match(T_GE, ">="));
        else if (current_token == T_EQ) addChild(id, match(T_EQ, "=="));
        else addChild(id, match(T_NEQ, "!="));
        addChild(id, Expression());
    }
    return id;
}

int BoolExpr() {
    int id = createNode("BoolExpr", 0, "");
    addChild(id, RelationalExpr());
    while (current_token == T_AND || current_token == T_OR) {
        if (current_token == T_AND) addChild(id, match(T_AND, "&&"));
        else addChild(id, match(T_OR, "||"));
        addChild(id, RelationalExpr());
    }
    return id;
}

int Statement() {
    int id = createNode("Statement", 0, "");
    int is_non_trivial = 0; 
    
    if (current_token == T_INT || current_token == T_FLOAT) {
        int decl = createNode("Declaration", 0, "");
        if (current_token == T_INT) addChild(decl, match(T_INT, "int"));
        else addChild(decl, match(T_FLOAT, "float"));
        
        addChild(decl, match(T_ID, "ID")); 
        
        if (current_token == T_ASSIGN) {
            addChild(decl, match(T_ASSIGN, "="));
            addChild(decl, Expression());
            is_non_trivial = 1; 
        }
        
        addChild(decl, match(T_SEMI, ";"));
        addChild(id, decl);
    } 
    else if (current_token == T_ID) {
        int assign = createNode("Assignment", 0, "");
        addChild(assign, match(T_ID, "ID")); addChild(assign, match(T_ASSIGN, "="));
        addChild(assign, Expression()); addChild(assign, match(T_SEMI, ";"));
        addChild(id, assign);
        is_non_trivial = 1; 
    } 
    else if (current_token == T_WHILE) {
        int wh = createNode("WhileLoop", 0, "");
        addChild(wh, match(T_WHILE, "while")); addChild(wh, match(T_LPAREN, "("));
        addChild(wh, BoolExpr()); addChild(wh, match(T_RPAREN, ")"));
        addChild(wh, match(T_LBRACE, "{"));
        while (current_token != T_RBRACE && current_token != T_EOF) addChild(wh, Statement());
        addChild(wh, match(T_RBRACE, "}"));
        addChild(id, wh);
    } 
    else if (current_token == T_IF) {
        int ifst = createNode("IfStatement", 0, "");
        addChild(ifst, match(T_IF, "if")); addChild(ifst, match(T_LPAREN, "("));
        addChild(ifst, BoolExpr()); addChild(ifst, match(T_RPAREN, ")"));
        addChild(ifst, match(T_LBRACE, "{"));
        while (current_token != T_RBRACE && current_token != T_EOF) addChild(ifst, Statement());
        addChild(ifst, match(T_RBRACE, "}"));
        if (current_token == T_ELSE) {
            addChild(ifst, match(T_ELSE, "else")); addChild(ifst, match(T_LBRACE, "{"));
            while (current_token != T_RBRACE && current_token != T_EOF) addChild(ifst, Statement());
            addChild(ifst, match(T_RBRACE, "}"));
        }
        addChild(id, ifst);
    }
    else if (current_token == T_PRINT) {
        int pr = createNode("PrintStatement", 0, "");
        addChild(pr, match(T_PRINT, "print")); addChild(pr, match(T_LPAREN, "("));
        addChild(pr, Expression()); 
        addChild(pr, match(T_RPAREN, ")"));
        addChild(pr, match(T_SEMI, ";"));
        addChild(id, pr);
    }
    else triggerError("Unrecognized statement");
    
    if (is_non_trivial && target_statement_id == -1) {
        target_statement_id = id;
    }
    
    return id;
}

int Program() {
    int id = createNode("Program", 0, "");
    while (current_token != T_EOF) addChild(id, Statement());
    return id;
}

void printTree(int node_id, int depth) {
    if (node_id < 0) return;
    for(int i=0; i<depth; i++) printf("  | ");
    
    if (tree[node_id].type == 0) printf("[%s]\n", tree[node_id].name);
    else printf("'%s'\n", tree[node_id].value);
    
    for(int i=0; i<tree[node_id].num_children; i++) {
        printTree(tree[node_id].children[i], depth+1);
    }
}

void generateDerivation(int root_id, int isLMD) {
    int derivation[1000]; 
    int length = 1;
    derivation[0] = root_id;

    while(1) {
        printf("           => ");
        for(int i=0; i<length; i++) {
            int n_id = derivation[i];
            if(tree[n_id].type == 1) printf("%s ", tree[n_id].value);
            else printf("%s ", tree[n_id].name);
        }
        printf("\n");

        int target_idx = -1;
        if (isLMD) {
            for(int i=0; i<length; i++) {
                if(tree[derivation[i]].type == 0 && tree[derivation[i]].num_children > 0) {
                    target_idx = i; break;
                }
            }
        } else {
            for(int i = length - 1; i >= 0; i--) {
                if(tree[derivation[i]].type == 0 && tree[derivation[i]].num_children > 0) {
                    target_idx = i; break;
                }
            }
        }

        if(target_idx == -1) break; 

        int nt_id = derivation[target_idx];
        int shift = tree[nt_id].num_children - 1;
        for(int i = length - 1; i > target_idx; i--) derivation[i + shift] = derivation[i];
        for(int i = 0; i < tree[nt_id].num_children; i++) derivation[target_idx + i] = tree[nt_id].children[i];
        length += shift;
    }
}

int main() {
    inputFile = fopen("input.txt", "r");
    if (!inputFile) { printf("Error: Could not open input.txt\n"); return 1; }

    printf("\n=========================================\n");
    printf("1. LEXICAL ANALYSIS (Token Stream)\n");
    printf("=========================================\n");
    
    current_token = getNextToken();
    int root_id = Program(); 
    
    printf("\n=========================================\n");
    printf("STATUS: >>> VALID SOURCE CODE <<<\n");
    printf("=========================================\n\n");

    printf("2. FULL PARSE TREE:\n");
    printf("-----------------------------------------\n");
    printTree(root_id, 0);

    if (target_statement_id != -1) {
        printf("\n=========================================\n");
        printf("3. LEFTMOST DERIVATION (First Non-Trivial)\n");
        printf("=========================================\n");
        generateDerivation(target_statement_id, 1);

        printf("\n=========================================\n");
        printf("4. RIGHTMOST DERIVATION (First Non-Trivial)\n");
        printf("=========================================\n");
        generateDerivation(target_statement_id, 0);
    }

    fclose(inputFile);
    return 0;
}