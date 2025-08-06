#include "ULA_PF.h"
#include <stdint.h>
#include <stdbool.h>

//funções auxiliares
static void extrairComponentes(uint32_t val, uint8_t* sinal, uint8_t* expoente, uint32_t* significando) {
    *sinal = (val >> 31) & 1;
    *expoente = (val >> 23) & 0xFF;
    *significando = val & 0x7FFFFF;
}

static uint32_t montarFloat(uint8_t sinal, uint8_t expoente, uint32_t significando) {
    return (sinal << 31) | (expoente << 23) | (significando & 0x7FFFFF);
}

//adição em ponto flutuante
int ULA_ADD_PF(uint32_t * A, uint32_t * B, uint8_t * overflow, uint8_t * underflow) {
    *overflow = 0;
    *underflow = 0;
    
    uint8_t sinalA, expA, sinalB, expB;
    uint32_t sigA, sigB;
    
    extrairComponentes(*A, &sinalA, &expA, &sigA);
    extrairComponentes(*B, &sinalB, &expB, &sigB);
    
    //casos especiais
    if (expA == 0 && sigA == 0) {
        *A = *B;
        return 0;
    }
    if (expB == 0 && sigB == 0) {
        return 0;
    }
    
    //adiciona bit implícito
    bool isDenormA = (expA == 0);
    bool isDenormB = (expB == 0);
    uint32_t sigA_full = sigA | (isDenormA ? 0 : 0x800000);
    uint32_t sigB_full = sigB | (isDenormB ? 0 : 0x800000);
    
    //expoentes efetivos
    int expA_ef = (expA == 0) ? -126 : expA - 127;
    int expB_ef = (expB == 0) ? -126 : expB - 127;
    
    //aliinha expoentes
    int diff = expA_ef - expB_ef;
    uint32_t sticky = 0;
    
    if (diff > 0) {
        // desloca B
        if (diff > 31) diff = 31;
        sticky = (sigB_full << (32 - diff)) != 0;
        sigB_full = (sigB_full >> diff) | sticky;
        expB_ef = expA_ef;
    } else if (diff < 0) {
        //desloca A
        diff = -diff;
        if (diff > 31) diff = 31;
        sticky = (sigA_full << (32 - diff)) != 0;
        sigA_full = (sigA_full >> diff) | sticky;
        expA_ef = expB_ef;
    }
    
    //sinal do resultado
    uint8_t sinalRes = sinalA;
    int64_t sigRes;
    
    if (sinalA == sinalB) {
        sigRes = (int64_t)sigA_full + (int64_t)sigB_full;
    } else {
        if (sigA_full >= sigB_full) {
            sigRes = (int64_t)sigA_full - (int64_t)sigB_full;
        } else {
            sigRes = (int64_t)sigB_full - (int64_t)sigA_full;
            sinalRes = sinalB;
        }
    }
    
    //resultado zero
    if (sigRes == 0) {
        *A = (sinalRes << 31); // ±0.0
        return 0;
    }
    
    //normalização
    int expRes = expA_ef;
    
    //normaliza para a direita (overflow)
    while (sigRes > 0x1FFFFFF) {
        sticky = sigRes & 1;
        sigRes >>= 1;
        sigRes |= sticky;
        expRes++;
    }
    
    //normaliza para a esquerda 
    while (sigRes != 0 && (sigRes & 0x800000) == 0 && expRes > -126) {
        sigRes <<= 1;
        expRes--;
    }
    
    //vrrifica overflow
    if (expRes >= 128) {
        *overflow = 1;
        *A = (sinalRes << 31) | (0xFF << 23); //infinito
        return 0;
    }
    
    //verifica underflow
    if (expRes <= -127) {
        *underflow = 1;
        int shift = -126 - expRes;
        if (shift >= 32) {
            *A = (sinalRes << 31); //zero
        } else {
            sigRes >>= shift;
            *A = montarFloat(sinalRes, 0, sigRes); //desnormalizado
        }
        return 0;
    }
    
    //remove bit implícito e monta
    uint32_t sigRes_normalized = sigRes & 0x7FFFFF;
    uint8_t expRes_arm = (expRes + 127);
    *A = montarFloat(sinalRes, expRes_arm, sigRes_normalized);
    return 0;
}

//subtração 
int ULA_SUB_PF(uint32_t * A, uint32_t * B, uint8_t * overflow, uint8_t * underflow) {
    uint32_t B_temp = *B ^ 0x80000000;  //knverte sinal
    int res = ULA_ADD_PF(A, &B_temp, overflow, underflow);
    return res;
}

//multiplicação
int ULA_MUL_PF(uint32_t * A, uint32_t * B, uint8_t * overflow, uint8_t * underflow) {
    *overflow = 0;
    *underflow = 0;
    
    uint8_t sinalA, expA, sinalB, expB;
    uint32_t sigA, sigB;
    
    extrairComponentes(*A, &sinalA, &expA, &sigA);
    extrairComponentes(*B, &sinalB, &expB, &sigB);
    
    //casos especiais zero
    if ((expA == 0 && sigA == 0) || (expB == 0 && sigB == 0)) {
        *A = (sinalA ^ sinalB) << 31; //zero com sinal
        return 0;
    }
    
    //bit implícito
    bool isDenormA = (expA == 0);
    bool isDenormB = (expB == 0);
    uint32_t sigA_full = sigA | (isDenormA ? 0 : 0x800000);
    uint32_t sigB_full = sigB | (isDenormB ? 0 : 0x800000);
    
    //expoentes efetivos
    int expA_ef = (expA == 0) ? -126 : expA - 127;
    int expB_ef = (expB == 0) ? -126 : expB - 127;
    int expRes = expA_ef + expB_ef + 127; 
    
    //multiplica significandos
    uint64_t sigRes = (uint64_t)sigA_full * (uint64_t)sigB_full;
    
    //normalização
    if (sigRes & 0x800000000000) { //se bit 47 está setado
        sigRes >>= 1;
        expRes++;
    }
    
    //arredondamento 
    uint64_t guard = (sigRes >> 22) & 1;
    uint64_t round = (sigRes >> 21) & 1;
    uint64_t sticky = sigRes & 0x1FFFFF;
    sigRes >>= 23;
    
    if (guard && (round || sticky)) {
        sigRes++;
    }
    
    //overflow
    if (expRes >= 0xFF) {
        *overflow = 1;
        *A = ((sinalA ^ sinalB) << 31) | (0xFF << 23);
        return 0;
    }
    
    //underflow
    if (expRes <= 0) {
        *underflow = 1;
        int shift = 1 - expRes;
        if (shift >= 24) {
            *A = (sinalA ^ sinalB) << 31;
        } else {
            sigRes >>= shift;
            *A = montarFloat(sinalA ^ sinalB, 0, sigRes);
        }
        return 0;
    }
    
    //mknta resultado
    *A = montarFloat(sinalA ^ sinalB, expRes, sigRes & 0x7FFFFF);
    return 0;
}

//divisão
int ULA_DIV_PF(uint32_t * A, uint32_t * B, uint8_t * overflow, uint8_t * underflow) {
    *overflow = 0;
    *underflow = 0;
    
    uint8_t sinalA, expA, sinalB, expB;
    uint32_t sigA, sigB;
    
    extrairComponentes(*A, &sinalA, &expA, &sigA);
    extrairComponentes(*B, &sinalB, &expB, &sigB);
    
    //divisao por zero
    if (expB == 0 && sigB == 0) {
        *overflow = 1;
        *A = ((sinalA ^ sinalB) << 31) | (0xFF << 23); // Infinito
        return 0;
    }
    
    //caso zero e não-zero
    if (expA == 0 && sigA == 0) {
        *A = (sinalA ^ sinalB) << 31; // zero com sinal
        return 0;
    }
    
    //bit implícito
    bool isDenormA = (expA == 0);
    bool isDenormB = (expB == 0);
    uint32_t sigA_full = sigA | (isDenormA ? 0 : 0x800000);
    uint32_t sigB_full = sigB | (isDenormB ? 0 : 0x800000);
    
    //expoentes efetivos
    int expA_ef = (expA == 0) ? -126 : expA - 127;
    int expB_ef = (expB == 0) ? -126 : expB - 127;
    int expRes = expA_ef - expB_ef + 127;
    
    //divisão com alta precisão
    uint64_t dividend = (uint64_t)sigA_full << 24;
    uint64_t divisor = sigB_full;
    uint64_t sigRes = dividend / divisor;
    uint64_t remainder = dividend % divisor;
    
    //normalização
    if ((sigRes & 0x800000) == 0) {
        sigRes <<= 1;
        expRes--;
    }
    
    //arredondamento 
    if (remainder != 0) {
        sigRes |= 1;
    }
    
    //overflow
    if (expRes >= 0xFF) {
        *overflow = 1;
        *A = ((sinalA ^ sinalB) << 31) | (0xFF << 23);
        return 0;
    }
    
    //underflow
    if (expRes <= 0) {
        *underflow = 1;
        int shift = 1 - expRes;
        if (shift >= 24) {
            *A = (sinalA ^ sinalB) << 31;
        } else {
            sigRes >>= shift;
            *A = montarFloat(sinalA ^ sinalB, 0, sigRes);
        }
        return 0;
    }
    
    //monta resultado
    *A = montarFloat(sinalA ^ sinalB, expRes, sigRes & 0x7FFFFF);
    return 0;
}