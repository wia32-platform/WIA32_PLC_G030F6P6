#ifndef COMMANDSTABLE_H
#define COMMANDSTABLE_H
#include <stdint.h>

#define PSHR        4
#define POPR        5

#define GET_CONTEXT_FROM_MEMORY        0
#define SET_CONTEXT_TO_MEMORY         1
#define GETSTATUS                 2
#define SETSTATUS                3
#define CONTINUE_PROGRAM         1

/* VM states (cpu.State), the target of the MODE instruction. Numbers that are not listed here are unassigned:
 * MODE n with such n is MODEERROR (and an image containing it is rejected by vm_verify_image()). */
#define MODERUN_          0
#define MODETASKMANAGER_  1
#define MODENOTASKS_      2
#define UPDATE_           3
#define MODEERROR_        4
#define MODEPREEMPTWAIT_  7   /* internal: quantum expired, waiting for PC to leave the core (not available via MODE) */
#define MODEUARTRX_       8
#define PROGRAM_          13

#define NOP_ 0
#define ADDRH_ 1
#define ADDRL_ 2
#define LDR_ 3
#define LDW_ 4
#define LDB_ 5
#define LDRI_ 6
#define LDWI_ 7
#define LDBI_ 8
#define LDPHY_ 9
#define SDR_ 10
#define SDW_ 11
#define SDB_ 12
#define SDRI_ 13
#define SDWI_ 14
#define SDBI_ 15
#define SDPHY_ 16
#define AND_ 17
#define ANDI_ 18
#define ANDM_ 19
#define NANDM_ 20
#define OR_ 21
#define ORI_ 22
#define ORM_ 23
#define XOR_ 24
#define XORI_ 25
#define XORM_ 26
#define NOT_ 27
#define SHL_ 28
#define SHLI_ 29
#define SHR_ 30
#define SHRI_ 31
#define SAR_ 32
#define SARI_ 33
#define SBIT_ 34
#define CBIT_ 35
#define RBIT_ 36
#define ADD_ 37
#define ADDI_ 38
#define ADDM_ 39
#define SUB_ 40
#define SUBI_ 41
#define SUBM_ 42
#define MUL_ 43
#define MULI_ 44
#define MULM_ 45
#define DIV_ 46
#define DIVI_ 47
#define DIVM_ 48
#define ADDF_ 49
#define ADDFI_ 50
#define ADDFM_ 51
#define SUBF_ 52
#define SUBFI_ 53
#define SUBFM_ 54
#define MULF_ 55
#define MULFI_ 56
#define MULFM_ 57
#define DIVF_ 58
#define DIVFI_ 59
#define DIVFM_ 60
#define MOV_ 61
#define MOVI_ 62
#define MOVF_ 63
#define MOVIF_ 64
#define MOVRF_ 65
#define MOVFR_ 66
#define MOVARR_ 67
#define JMPI_ 68
#define JMP_ 69
#define JTRUE_ 70
#define JFLSE_ 71
#define JISBIT_ 72
#define JNOBIT_ 73
#define JISMSK_ 74
#define JNEQL_ 75
#define JGRE_ 76
#define JGREF_ 77
#define JGEQ_ 78
#define JGEQF_ 79
#define JLEQ_ 80
#define JLEQF_ 81
#define RWCNTX_ 82
#define PUSH_ 83
#define POP_ 84
#define CALL_ 85
#define RET_ 86
#define EXTFN_ 87
#define MODE_ 88

uint8_t MODERUN (void);
uint8_t MODETASKMANAGER (void);
uint8_t MODEPREEMPTWAIT (void);   /* preemption pending: run the core until PC is back in task code, then switch */
uint8_t MODEPREEMPT (void);        /* preemption from the 1 ms tick (VM_Tick1ms): deferred if PC is already in the core */
uint8_t MODENOTASKS (void);
uint8_t UPDATE (void);
uint8_t MODEERROR (void);
uint8_t MODEUARTRX (void);
uint8_t PROGRAM (void);

void NOP(void);
void ADDRH(void);
void ADDRL(void);
void LDR(void);
void LDW(void);
void LDB(void);
void LDRI(void);
void LDWI(void);
void LDBI(void);
void LDPHY(void);
void SDR(void);
void SDW(void);
void SDB(void);
void SDRI(void);
void SDWI(void);
void SDBI(void);
void SDPHY(void);
void AND(void);
void ANDI(void);
void ANDM(void);
void NANDM(void);
void OR(void);
void ORI(void);
void ORM(void);
void XOR(void);
void XORI(void);
void XORM(void);
void NOT(void);
void SHL(void);
void SHLI(void);
void SHR(void);
void SHRI(void);
void SAR(void);
void SARI(void);
void SBIT(void);
void CBIT(void);
void RBIT(void);
void ADD(void);
void ADDI(void);
void ADDM(void);
void SUB(void);
void SUBI(void);
void SUBM(void);
void MUL(void);
void MULI(void);
void MULM(void);
void DIV(void);
void DIVI(void);
void DIVM(void);
void ADDFI(void);
void SUBFI(void);
void MOV(void);
void MOVI(void);
void MOVFR(void);
void MOVARR(void);
void JMPI(void);
void JMP(void);
void JTRUE(void);
void JFLSE(void);
void JISBIT(void);
void JNOBIT(void);
void JISMSK(void);
void JNEQL(void);
void JGRE(void);
void JGREF(void);
void JGEQ(void);
void JGEQF(void);
void JLEQ(void);
void JLEQF(void);
void RWCNTX(void);
void PUSH(void);
void POP(void);
void CALL(void);
void RET(void);
void EXTFN(void);
void MODE(void);

#endif
