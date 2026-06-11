#include <stdio.h>
#include <ctype.h>
#include <string.h>

#define BUFFER_SIZE 100

char impwords[][10] = {"int", "float", "if", "else", "while", "print"}; // The keywords
int totalImpwords = 6;

int checkImpword(char *str) { // function to check if the word is a keyword
    for(int idx = 0; idx < totalImpwords; idx++) {
        if(strcmp(str, impwords[idx]) == 0) return 1;
    }
    return 0;
}

void lexAnalyzer(FILE *inputFile) { // lexical analyser
    int currentChar;
    char tokenBuffer[BUFFER_SIZE]; // a buffer to store the tokens

    while((currentChar = fgetc(inputFile)) != EOF) {
        if(isspace(currentChar))  // removing spaces
        continue;

        if(isalpha(currentChar) || currentChar == '_') { // functions for words as words might start with letter or underscore
            int pos = 0;
            tokenBuffer[pos++] = currentChar;
            while(isalnum(currentChar = fgetc(inputFile)) || currentChar == '_') { 
                tokenBuffer[pos++] = currentChar; // basically adding the characters of a particular word to the buffer
            }
            tokenBuffer[pos] = '\0';
            ungetc(currentChar, inputFile);

            if(checkImpword(tokenBuffer)) printf("Keyword: %s\n", tokenBuffer); // check for keywords
            else printf("Identifier: %s\n", tokenBuffer);
            continue;
        }

        if(isdigit(currentChar)) { // to check if the token is a number
            int pos = 0;
            int dotCounter = 0;
            tokenBuffer[pos++] = currentChar;

            while(isdigit(currentChar = fgetc(inputFile)) || currentChar == '.') {
                if(currentChar == '.') dotCounter++;
                tokenBuffer[pos++] = currentChar;
            }
            tokenBuffer[pos] = '\0';
            ungetc(currentChar, inputFile);

            if(dotCounter > 1) printf("Invalid Literal: %s\n", tokenBuffer); // if more than 1 dot, invalid number
            else if(dotCounter == 1) printf("Float value: %s\n", tokenBuffer);
            else printf("Integer value: %s\n", tokenBuffer);
            continue;
        }

        if (currentChar == '=' || currentChar == '!' || currentChar == '<' || currentChar == '>') { // for the operators
            int nextChar = fgetc(inputFile);
            if (nextChar == '=') { // if the next character is = then it becomes a relational symbol else a regular operator
                printf("Relational operator: %c=\n", currentChar);
            } else {
                ungetc(nextChar, inputFile); // if the next character is not = then we put it back in the file
                if (currentChar == '=') printf("Assignment operator: =\n");
                else if (currentChar == '!') printf("Logical operator: !\n");
                else printf("Relational operator: %c\n", currentChar);
            }
            continue;
        }

        if (currentChar == '&') { // check for &&
            int nextChar = fgetc(inputFile);
            if (nextChar == '&') printf("Logical operator: &&\n");
            else { printf("Invalid operator: &\n"); ungetc(nextChar, inputFile); }
            continue;
        }

        if (currentChar == '|') { // check for ||
            int nextChar = fgetc(inputFile);
            if (nextChar == '|') printf("Logical operator: ||\n");
            else { printf("Invalid operator: |\n"); ungetc(nextChar, inputFile); }
            continue;
        }

        if (currentChar == '+' || currentChar == '-' || currentChar == '*' || currentChar == '/' || currentChar == '%') {
            printf("Arithmetic operator: %c\n", currentChar); // check for arithematic operators
            continue;
        }

        if (currentChar == '(' || currentChar == ')' || currentChar == '{' || currentChar == '}' || currentChar == ';') {
            printf("Delimiter: %c\n", currentChar); // check for delimiters
            continue;
        }

        printf("Lexical error: Unknown character identified: %c\n", currentChar);
    }
}

int main() {
    FILE *sourceFile = fopen("input.txt", "r");
    if(sourceFile == NULL) {
        printf("Error opening file\n");
        return 1;
    }

    lexAnalyzer(sourceFile);
    fclose(sourceFile);
    return 0;
}