#include "ULA_PF.h"
#include <stdio.h>
#define MAX_LINHAS 200

int lerArquivo(float (*operandos)[2]);

static void printBitsPontoFlutuante(uint32_t val) {
    printf("(");
    //bit de sinal
    printf("%d ", (val >> 31) & 1);
    
    //bits de expoente
    for (int i = 30; i >= 23; i--) {
        printf("%d", (val >> i) & 1);
    }
    printf(" ");
    
    //bits de mantissa
    for (int i = 22; i >= 0; i--) {
        printf("%d", (val >> i) & 1);
    }
    printf(")");
}

int main() {
    printf("\n\t\t\t==============================================\n");
    printf("\t\t\t SIMULADOR DE ULA - v1.0  by Prof. Reuber \n");
    printf("\t\t\t      ARITMETICA EM PONTO FLUTUANTE      \n");
    printf("\t\t\t==============================================\n\n");

    float operandos[MAX_LINHAS][2];
    int linhas = lerArquivo(operandos);

    for(int i = 0; i < linhas; i++) {
        uint8_t overflow = 0, underflow = 0;
        float a = operandos[i][0];
        float b = operandos[i][1];
        uint32_t A = *(uint32_t*)&a;
        uint32_t B = *(uint32_t*)&b;

        printf("\n----------------------------------------------\n");
        printf("Operando A: (%10.6f)_10 = ", a);
        printBitsPontoFlutuante(A);
        printf("_IEEE754\n");
        
        printf("Operando B: (%10.6f)_10 = ", b);
        printBitsPontoFlutuante(B);
        printf("_IEEE754\n");

        //operações
        uint32_t temp;
        float res;
        
        //adicao
        temp = A;
        ULA_ADD_PF(&temp, &B, &overflow, &underflow);
        res = *(float*)&temp;
        printf("ADD:   Resultado: (%10.6f)_10 = ", res);
        printBitsPontoFlutuante(temp);
        printf("_IEEE754 \tOverflow:%d \tUnderflow:%d\n", overflow, underflow);
        
        //subtracao
        temp = A;
        ULA_SUB_PF(&temp, &B, &overflow, &underflow);
        res = *(float*)&temp;
        printf("SUB:   Resultado: (%10.6f)_10 = ", res);
        printBitsPontoFlutuante(temp);
        printf("_IEEE754 \tOverflow:%d \tUnderflow:%d\n", overflow, underflow);
        
        //multiplicacao
        temp = A;
        ULA_MUL_PF(&temp, &B, &overflow, &underflow);
        res = *(float*)&temp;
        printf("MUL:   Resultado: (%10.6f)_10 = ", res);
        printBitsPontoFlutuante(temp);
        printf("_IEEE754 \tOverflow:%d \tUnderflow:%d\n", overflow, underflow);
        
        //divisão
        temp = A;
        ULA_DIV_PF(&temp, &B, &overflow, &underflow);
        res = *(float*)&temp;
        printf("DIV:   Resultado: (%10.6f)_10 = ", res);
        printBitsPontoFlutuante(temp);
        printf("_IEEE754 \tOverflow:%d \tUnderflow:%d\n", overflow, underflow);
    }
    return 0;
}

int lerArquivo(float (*op)[2]) {
    FILE *arquivo = fopen("operandos.txt", "r");
    if (arquivo == NULL) {
        perror("Erro ao abrir o arquivo");
        return 0;
    }

    int linhas = 0;
    while (linhas < MAX_LINHAS && fscanf(arquivo, "%f %f", &op[linhas][0], &op[linhas][1]) == 2) {
        linhas++;
    }
    fclose(arquivo);
    return linhas;
}