// An extremely simple x86 emulator to test my compiler.
// This implements a simple stack-based machine
// It only implement the small subset of x86 opcodes,
// those that the code generator uses.

// EAX is the "top of stack" TOS
// EBP is the "data stack" pointer
// ESP is the "return stack" pointer

#include <stdio.h>
#include <stdint.h>

#define VM_SZ     10000
#define DSTK_SZ     128

#define BTWI(n,l,h) ((l<=n)&&(n<=h))
typedef uint8_t byte;
typedef void (*voidfn_t)();
typedef struct { uint8_t val, mod, r, m; } MODRM_T;

// #define _DEBUG_ 1

#ifdef _DEBUG_
    #define DBG(str) printf("-%s-", str)
    #define DBG1(str, num) printf("-%s%d-", str, num)
    int dbg = 1;
#else 
    #define DBG(str)
    #define DBG1(str, num)
    int dbg = 0;
#endif

#define EAX reg[0]
#define ECX reg[1]
#define EDX reg[2]
#define EBX reg[3]
#define ESP reg[4]
#define EBP reg[5]
#define ESI reg[6]
#define EDI reg[7]

uint8_t vm[VM_SZ];
int32_t reg[8], disp, arg1, memBase, EBPbase;
uint32_t ip, here, *src, *tgt;
uint8_t ir, flags[8], stkDepth;
MODRM_T modrm;

#define ACASE    goto again; case
#define BCASE    break; case
#define RCASE    return; case

void initVM() {
    memBase = 0x08048000; // Default Linux code start address
    ESP = memBase + VM_SZ;
    EBPbase = ESP-(DSTK_SZ*4);
    EBP = EBPbase - 4;
    ip = 0;
    here = memBase;
}

static void    s1(int32_t a, int32_t v) { vm[a-memBase] = (v&0xff); }
//static void    s2(int32_t a, int32_t v) { *(int16_t*)(&vm[a-memBase]) = (v&0xffff); }
static void    s4(int32_t a, int32_t v) { *(int32_t*)(&vm[a-memBase]) = v; }
static int32_t f1(int32_t a) { return vm[a-memBase]; }
//static int32_t f2(int32_t a) { return *(int16_t*)(&vm[a-memBase]); }
static int32_t f4(int32_t a) { return *(int32_t*)(&vm[a-memBase]); }
static int32_t ip4() { int32_t x = f4(ip); ip += 4; return x; }

// mod/rm
void toModRM() {
    uint8_t v = f1(ip++);
    modrm.val = v;
    modrm.mod = (v >> 6) & 0x03;  // bits 6-7 - mode
    modrm.r =   (v >> 3) & 0x07;  // bits 3-5 - reg
    modrm.m =   (v >> 0) & 0x07;  // bits 0-2 - reg/mem
#ifdef _DEBUG_
    printf(" ModRM: (%02x) mod=%d r=%d m=%d", v, modrm.mod, modrm.r, modrm.m);
#endif // _DEBUG_
}


void push(uint32_t v) { ESP -= 4; s4(ESP, v); }
uint32_t pop() { ESP += 4; return f4(ESP-4); }

void uOP() { printf("\n-opcode:%02X/%d?-", ir, ir); }
void op00() { uOP(); } // ADD r/m8, r8
void op01() { toModRM(); // ADD r/m32, r32
    if (modrm.val == 0xd8) { DBG("ADD EBX"); EAX += EBX; }
}
void op02() { uOP(); } // ADD r8, r/m8
void op03() { uOP(); } // ADD r32, r/m32
void op04() { uOP(); } // ADD AL, imm8
void op05() { uOP(); } // ADD EAX, imm32
void op06() { uOP(); } // PUSH ES
void op07() { uOP(); } // POP ES
void op08() { uOP(); } // OR r/m8, r8
void op09() { toModRM(); // OR r/m32, r32
    if (modrm.val == 0xd8) { DBG("OR EAX, EBX"); EAX |= EBX; }
}
void op0A() { uOP(); } // OR r8, r/m8
void op0B() { uOP(); } // OR r32, r/m32
void op0C() { uOP(); } // OR AL, imm8
void op0D() { uOP(); } // OR EAX, imm32
void op0E() { uOP(); } // PUSH CS
void op0F() { uOP(); } // two-byte opcode escape (0F xx)
void op10() { uOP(); } // ADC r/m8, r8
void op11() { uOP(); } // ADC r/m32, r32
void op12() { uOP(); } // ADC r8, r/m8
void op13() { uOP(); } // ADC r32, r/m32
void op14() { uOP(); } // ADC AL, imm8
void op15() { uOP(); } // ADC EAX, imm32
void op16() { uOP(); } // PUSH SS
void op17() { uOP(); } // POP SS
void op18() { uOP(); } // SBB r/m8, r8
void op19() { uOP(); } // SBB r/m32, r32
void op1A() { uOP(); } // SBB r8, r/m8
void op1B() { uOP(); } // SBB r32, r/m32
void op1C() { uOP(); } // SBB AL, imm8
void op1D() { uOP(); } // SBB EAX, imm32
void op1E() { uOP(); } // PUSH DS
void op1F() { uOP(); } // POP DS
void op20() { uOP(); } // AND r/m8, r8
void op21() { toModRM(); // AND r/m32, r32
    if (modrm.val == 0xd8) { DBG("AND EBX"); EAX &= EBX; }
}
void op22() { uOP(); } // AND r8, r/m8
void op23() { uOP(); } // AND r32, r/m32
void op24() { uOP(); } // AND AL, imm8
void op25() { uOP(); } // AND EAX, imm32
void op26() { uOP(); } // ES segment override prefix
void op27() { uOP(); } // DAA
void op28() { uOP(); } // SUB r/m8, r8
void op29() { toModRM(); // SUB r/m32, r32
    if (modrm.val == 0xd8) { DBG("SUB EBX"); EAX -= EBX; }
}
void op2A() { uOP(); } // SUB r8, r/m8
void op2B() { uOP(); } // SUB r32, r/m32
void op2C() { uOP(); } // SUB AL, imm8
void op2D() { uOP(); } // SUB EAX, imm32
void op2E() { uOP(); } // CS segment override prefix
void op2F() { uOP(); } // DAS
void op30() { uOP(); } // XOR r/m8, r8
void op31() { toModRM(); // XOR r/m32, r32
    if (modrm.val == 0xd8) { DBG("XOR EAX, EBX"); EAX ^= EBX; }
    if (modrm.val == 0xc0) { DBG("XOR EAX, EAX"); EAX ^= EAX; }
}
void op32() { uOP(); } // XOR r8, r/m8
void op33() { uOP(); } // XOR r32, r/m32
void op34() { uOP(); } // XOR AL, imm8
void op35() { uOP(); } // XOR EAX, imm32
void op36() { uOP(); } // SS segment override prefix
void op37() { uOP(); } // AAA
void op38() { uOP(); } // CMP r/m8, r8
void op39() { uOP(); } // CMP r/m32, r32
void op3A() { uOP(); } // CMP r8, r/m8
void op3B() { uOP(); } // CMP r32, r/m32
void op3C() { uOP(); } // CMP AL, imm8
void op3D() { uOP(); } // CMP EAX, imm32
void op3E() { uOP(); } // DS segment override prefix
void op3F() { uOP(); } // AAS
void op40() { uOP(); } // INC EAX
void op41() { uOP(); } // INC ECX
void op42() { uOP(); } // INC EDX
void op43() { uOP(); } // INC EBX
void op44() { uOP(); } // INC ESP
void op45() { uOP(); } // INC EBP
void op46() { uOP(); } // INC ESI
void op47() { uOP(); } // INC EDI
void op48() { uOP(); } // DEC EAX
void op49() { uOP(); } // DEC ECX
void op4A() { uOP(); } // DEC EDX
void op4B() { uOP(); } // DEC EBX
void op4C() { uOP(); } // DEC ESP
void op4D() { uOP(); } // DEC EBP
void op4E() { uOP(); } // DEC ESI
void op4F() { uOP(); } // DEC EDI
void op50() { DBG("PUSH EAX"); push(EAX); } // PUSH EAX
void op51() { DBG("PUSH ECX"); push(ECX); } // PUSH ECX
void op52() { DBG("PUSH EDX"); push(EDX); } // PUSH EDX
void op53() { DBG("PUSH EBX"); push(EBX); } // PUSH EBX
void op54() { DBG("PUSH ESP"); push(ESP); } // PUSH ESP
void op55() { DBG("PUSH EBP"); push(EBP); } // PUSH EBP
void op56() { DBG("PUSH ESI"); push(ESI); } // PUSH ESI
void op57() { DBG("PUSH EDI"); push(EDI); } // PUSH EDI
void op58() { DBG("POP EAX"); EAX = pop(); } // POP EAX
void op59() { DBG("POP ECX"); ECX = pop(); } // POP ECX
void op5A() { DBG("POP EDX"); EDX = pop(); } // POP EDX
void op5B() { DBG("POP EBX"); EBX = pop(); } // POP EBX
void op5C() { DBG("POP ESP"); ESP = pop(); } // POP ESP
void op5D() { DBG("POP EBP"); EBP = pop(); } // POP EBP
void op5E() { DBG("POP ESI"); ESI = pop(); } // POP ESI
void op5F() { DBG("POP EDI"); EDI = pop(); } // POP EDI
void op60() { uOP(); } // PUSHA
void op61() { uOP(); } // POPA
void op62() { uOP(); } // BOUND r32, m32&32
void op63() { uOP(); } // ARPL r/m16, r16
void op64() { uOP(); } // FS segment override prefix
void op65() { uOP(); } // GS segment override prefix
void op66() { uOP(); } // operand-size override prefix
void op67() { uOP(); } // address-size override prefix
void op68() { uOP(); } // PUSH imm32
void op69() { uOP(); } // IMUL r32, r/m32, imm32
void op6A() { uOP(); } // PUSH imm8
void op6B() { uOP(); } // IMUL r32, r/m32, imm8
void op6C() { uOP(); } // INSB (INS m8, DX)
void op6D() { uOP(); } // INSD (INS m32, DX)
void op6E() { uOP(); } // OUTSB (OUTS DX, m8)
void op6F() { uOP(); } // OUTSD (OUTS DX, m32)
void op70() { uOP(); } // JO rel8
void op71() { uOP(); } // JNO rel8
void op72() { uOP(); } // JB/JC/JNAE rel8
void op73() { uOP(); } // JAE/JNB/JNC rel8
void op74() { uOP(); } // JE/JZ rel8
void op75() { uOP(); } // JNE/JNZ rel8
void op76() { uOP(); } // JBE/JNA rel8
void op77() { uOP(); } // JA/JNBE rel8
void op78() { uOP(); } // JS rel8
void op79() { uOP(); } // JNS rel8
void op7A() { uOP(); } // JP/JPE rel8
void op7B() { uOP(); } // JNP/JPO rel8
void op7C() { uOP(); } // JL/JNGE rel8
void op7D() { uOP(); } // JGE/JNL rel8
void op7E() { uOP(); } // JLE/JNG rel8
void op7F() { uOP(); } // JG/JNLE rel8
void op80() { uOP(); } // Group 1 r/m8, imm8
void op81() { uOP(); } // Group 1 r/m32, imm32
void op82() { uOP(); } // Group 1 r/m8, imm8 (alias of 80, invalid in 64-bit)
void op83() { toModRM(); // Group 1 r/m32, imm8 (ADD/SUB)
    if (modrm.val == 0x45) { // ADD dword [EBP+disp8], imm8
        int32_t addr = EBP + (int8_t)f1(ip++);
        int32_t imm = (int8_t)f1(ip++);
        DBG("ADD [EBP+x], #");
        s4(addr, f4(addr) + imm);
    }
    else if (modrm.val == 0xc5) { DBG1("ADD EBP #", f1(ip)); EBP += f1(ip++); }
    else if (modrm.val == 0xed) { DBG1("SUB EBP #", f1(ip)); EBP -= f1(ip++); }
}
void op84() { uOP(); } // TEST r/m8, r8
void op85() { uOP(); } // TEST r/m32, r32
void op86() { uOP(); } // XCHG r/m8, r8
void op87() { toModRM();  // XCHG r/m32, r32
    arg1 = reg[modrm.m];
    reg[modrm.m] = reg[modrm.r];
    reg[modrm.r] = arg1;
}
void op88() { uOP(); } // MOV r/m8, r8
void op89() { toModRM(); // MOV r/m32, r32
    if (modrm.val == 0x45) { DBG("MOV [EBP+x], EAX"); s4(EBP+(int8_t)f1(ip++), EAX); }
    else if (modrm.val == 0xc1) { DBG("MOV ECX, EAX"); ECX = EAX; }
    else if (modrm.val == 0xc2) { DBG("MOV EDX, EAX"); EDX = EAX; }
    else if (modrm.val == 0xc3) { DBG("MOV EBX, EAX"); EBX = EAX; }
    else if (modrm.val == 0xc8) { DBG("MOV EAX, ECX"); EAX = ECX; }
    else if (modrm.val == 0xd0) { DBG("MOV EAX, EDX"); EAX = EDX; }
    else if (modrm.val == 0xd8) { DBG("MOV EAX, EBX"); EAX = EBX; }
    // EAX = f4(EBP); ip += 2;
}
void op8A() { uOP(); } // MOV r8, r/m8
void op8B() { toModRM(); // MOV r32, r/m32
    if (modrm.val == 0x45) { DBG("MOV EAX, [EBP+x]"); EAX = f4(EBP+(int8_t)f1(ip++)); }
    // s4(EBP, EAX); ip += 2;
}  // mov mem/reg to REG - 8B 45 00 - mov eax, [ebp]
void op8C() { uOP(); } // MOV r/m16, Sreg
void op8D() { uOP(); } // LEA r32, m
void op8E() { uOP(); } // MOV Sreg, r/m16
void op8F() { uOP(); } // POP r/m32
void op90() { DBG("NOP"); } // NOP
void op91() { DBG("xchg EAX, ECX"); } // XCHG EAX, ECX
void op92() { DBG("xchg EAX, EDX"); } // XCHG EAX, EDX
void op93() { DBG("xchg EAX, EBX"); } // XCHG EAX, EBX
void op94() { DBG("xchg EAX, ESP"); } // XCHG EAX, ESP
void op95() { DBG("xchg EAX, EBP"); } // XCHG EAX, EBP
void op96() { DBG("xchg EAX, ESI"); } // XCHG EAX, ESI
void op97() { DBG("xchg EAX, EDI"); } // XCHG EAX, EDI
void op98() { uOP(); } // CBW/CWDE
void op99() { uOP(); } // CWD/CDQ
void op9A() { uOP(); } // CALL ptr16:32 (far)
void op9B() { uOP(); } // WAIT/FWAIT
void op9C() { uOP(); } // PUSHF/PUSHFD
void op9D() { uOP(); } // POPF/POPFD
void op9E() { uOP(); } // SAHF
void op9F() { uOP(); } // LAHF
void opA0() { byte *x = (byte *)&EAX; x[0] = f1(ip4()); } // mov AL, [mem]
void opA1() { EAX = f4(ip4()); } // mov EAX, [mem]
void opA2() { s1(ip4(), EAX&0xff); }  // mov [mem], AL
void opA3() { s4(ip4(), EAX); }       // mov [mem], EAX
void opA4() { uOP(); } // MOVSB
void opA5() { uOP(); } // MOVSD
void opA6() { uOP(); } // CMPSB
void opA7() { uOP(); } // CMPSD
void opA8() { uOP(); } // TEST AL, imm8
void opA9() { uOP(); } // TEST EAX, imm32
void opAA() { uOP(); } // STOSB
void opAB() { uOP(); } // STOSD
void opAC() { uOP(); } // LODSB
void opAD() { uOP(); } // LODSD
void opAE() { uOP(); } // SCASB
void opAF() { uOP(); } // SCASD
void opB0() { uOP(); } // MOV AL, imm8
void opB1() { uOP(); } // MOV CL, imm8
void opB2() { uOP(); } // MOV DL, imm8
void opB3() { uOP(); } // MOV BL, imm8
void opB4() { uOP(); } // MOV AH, imm8
void opB5() { uOP(); } // MOV CH, imm8
void opB6() { uOP(); } // MOV DH, imm8
void opB7() { uOP(); } // MOV BH, imm8
void opB8() { DBG1("MOV EAX #", f4(ip));  EAX = ip4(); }  // mov EAX, <imm>
void opB9() { DBG1("MOV ECX #", f4(ip));  ECX = ip4(); }  // mov ECX, <imm>
void opBA() { DBG1("MOV EDX #", f4(ip));  EDX = ip4(); }  // mov EDX, <imm>
void opBB() { DBG1("MOV EBX #", f4(ip));  EBX = ip4(); }  // mov EBX, <imm>
void opBC() { DBG1("MOV ESP #", f4(ip));  ESP = ip4(); }  // mov ESP, <imm>
void opBD() { DBG1("MOV EBP #", f4(ip));  EBP = ip4(); }  // mov EBP, <imm>
void opBE() { DBG1("MOV ESI #", f4(ip));  ESI = ip4(); }  // mov ESI, <imm>
void opBF() { DBG1("MOV EDI #", f4(ip));  EDI = ip4(); }  // mov EDI, <imm>
void opC0() { uOP(); } // Group 2 r/m8, imm8 (shifts/rotates)
void opC1() { uOP(); } // Group 2 r/m32, imm8 (shifts/rotates)
void opC2() { uOP(); } // RET imm16
void opC3() { uOP(); } // RET
void opC4() { uOP(); } // LES r32, m16:32
void opC5() { uOP(); } // LDS r32, m16:32
void opC6() { uOP(); } // MOV r/m8, imm8
void opC7() { uOP(); } // MOV r/m32, imm32
void opC8() { uOP(); } // ENTER imm16, imm8
void opC9() { uOP(); } // LEAVE
void opCA() { uOP(); } // RETF imm16
void opCB() { uOP(); } // RETF
void opCC() { uOP(); } // INT3
void opCD() { uOP(); } // INT imm8
void opCE() { uOP(); } // INTO
void opCF() { uOP(); } // IRET
void opD0() { uOP(); } // Group 2 r/m8, 1 (shifts/rotates)
void opD1() { uOP(); } // Group 2 r/m32, 1 (shifts/rotates)
void opD2() { uOP(); } // Group 2 r/m8, CL (shifts/rotates)
void opD3() { uOP(); } // Group 2 r/m32, CL (shifts/rotates)
void opD4() { uOP(); } // AAM imm8
void opD5() { uOP(); } // AAD imm8
void opD6() { uOP(); } // SALC (undocumented)
void opD7() { uOP(); } // XLAT/XLATB
void opD8() { uOP(); } // x87 floating-point escape
void opD9() { uOP(); } // x87 floating-point escape
void opDA() { uOP(); } // x87 floating-point escape
void opDB() { uOP(); } // x87 floating-point escape
void opDC() { uOP(); } // x87 floating-point escape
void opDD() { uOP(); } // x87 floating-point escape
void opDE() { uOP(); } // x87 floating-point escape
void opDF() { uOP(); } // x87 floating-point escape
void opE0() { uOP(); } // LOOPNE/LOOPNZ rel8
void opE1() { uOP(); } // LOOPE/LOOPZ rel8
void opE2() { uOP(); } // LOOP rel8
void opE3() { uOP(); } // JECXZ rel8
void opE4() { uOP(); } // IN AL, imm8
void opE5() { uOP(); } // IN EAX, imm8
void opE6() { uOP(); } // OUT imm8, AL
void opE7() { uOP(); } // OUT imm8, EAX
void opE8() { uOP(); } // CALL rel32
void opE9() { uOP(); } // JMP rel32
void opEA() { uOP(); } // JMP ptr16:32 (far)
void opEB() { uOP(); } // JMP rel8
void opEC() { uOP(); } // IN AL, DX
void opED() { uOP(); } // IN EAX, DX
void opEE() { uOP(); } // OUT DX, AL
void opEF() { uOP(); } // OUT DX, EAX
void opF0() { uOP(); } // LOCK prefix
void opF1() { uOP(); } // INT1/ICEBP (undocumented)
void opF2() { uOP(); } // REPNE/REPNZ prefix
void opF3() { uOP(); } // REP/REPE/REPZ prefix
void opF4() { uOP(); } // HLT
void opF5() { uOP(); } // CMC
void opF6() { uOP(); } // Group 3 r/m8 (TEST/NOT/NEG/MUL/IMUL/DIV/IDIV)
void opF7() { toModRM();  // Group 3 r/m32 (IMUL/IDIV)
    if (modrm.val == 0xeb) { DBG("IMUL EBX"); EAX *= EBX; }
    else if (modrm.val == 0xfb) { DBG("IDIV EBX"); EAX /= EBX; }
}
void opF8() { uOP(); } // CLC
void opF9() { uOP(); } // STC
void opFA() { uOP(); } // CLI
void opFB() { uOP(); } // STI
void opFC() { uOP(); } // CLD
void opFD() { uOP(); } // STD
void opFE() { uOP(); } // Group 4 INC/DEC r/m8
void opFF() { uOP(); } // Group 5 INC/DEC/CALL/JMP/PUSH r/m32

voidfn_t opcodes[256] = {
op00, op01, op02, op03, op04, op05, op06, op07, op08, op09, op0A, op0B, op0C, op0D, op0E, op0F,
op10, op11, op12, op13, op14, op15, op16, op17, op18, op19, op1A, op1B, op1C, op1D, op1E, op1F,
op20, op21, op22, op23, op24, op25, op26, op27, op28, op29, op2A, op2B, op2C, op2D, op2E, op2F,
op30, op31, op32, op33, op34, op35, op36, op37, op38, op39, op3A, op3B, op3C, op3D, op3E, op3F,
op40, op41, op42, op43, op44, op45, op46, op47, op48, op49, op4A, op4B, op4C, op4D, op4E, op4F,
op50, op51, op52, op53, op54, op55, op56, op57, op58, op59, op5A, op5B, op5C, op5D, op5E, op5F,
op60, op61, op62, op63, op64, op65, op66, op67, op68, op69, op6A, op6B, op6C, op6D, op6E, op6F,
op70, op71, op72, op73, op74, op75, op76, op77, op78, op79, op7A, op7B, op7C, op7D, op7E, op7F,
op80, op81, op82, op83, op84, op85, op86, op87, op88, op89, op8A, op8B, op8C, op8D, op8E, op8F,
op90, op91, op92, op93, op94, op95, op96, op97, op98, op99, op9A, op9B, op9C, op9D, op9E, op9F,
opA0, opA1, opA2, opA3, opA4, opA5, opA6, opA7, opA8, opA9, opAA, opAB, opAC, opAD, opAE, opAF,
opB0, opB1, opB2, opB3, opB4, opB5, opB6, opB7, opB8, opB9, opBA, opBB, opBC, opBD, opBE, opBF,
opC0, opC1, opC2, opC3, opC4, opC5, opC6, opC7, opC8, opC9, opCA, opCB, opCC, opCD, opCE, opCF,
opD0, opD1, opD2, opD3, opD4, opD5, opD6, opD7, opD8, opD9, opDA, opDB, opDC, opDD, opDE, opDF,
opE0, opE1, opE2, opE3, opE4, opE5, opE6, opE7, opE8, opE9, opEA, opEB, opEC, opED, opEE, opEF,
opF0, opF1, opF2, opF3, opF4, opF5, opF6, opF7, opF8, opF9, opFA, opFB, opFC, opFD, opFE, opFF
};

/*---------------------------------------------------------------------------*/
// CPU loop.

void GotoRC(int r, int c) { printf("\x1B[%d;%dH", r, c); }
void CLS() { GotoRC(1,1); printf("\x1B[2J"); }

void seeCPU() {
    char *x[8] = {"EAX", "ECX" , "EDX" , "EBX" , "ESP" , "EBP" , "ESI" , "EDI" };
    int y[8] = { 0,3,1,2,4,5,6,7 };
    char *clr = "\x1B[K";
    printf("\x1B[s"); // Save cursor
    for (int i = 0; i < 8; i++) {
        GotoRC(i+1, 80);
        printf("%s: 0x%x/%d%s", x[y[i]], reg[y[i]], reg[y[i]], clr);
    }
    int depth = (EBP<EBPbase) ? 0 : (EBP - EBPbase) / 4;
    GotoRC(10, 80); printf(" IP: 0x%x/%d%s", ip, ip, clr);
    GotoRC(11, 80); printf(" IR: 0x%x/%d%s", f1(ip), f1(ip), clr);
    GotoRC(12, 80); printf("TOS: 0x%x (%d)%s", f4(EBP), depth, clr);
    GotoRC(13, 80); printf("  H: 0x%x/%d%s", here, here-memBase, clr);
    printf("\x1B[u"); // Restore cursor

    //if (BTWI(ip, 0, here)) {
    //    y[0]++; // break here if wanted
    //}
}

void runCPU(uint32_t st) {
    ip = st;
    while (ip < here) {
        if (dbg) { seeCPU(); }
        ir = f1(ip++);
        if (dbg) { printf("\nIP: %08X, IR: %02x ", ip-1, ir); }
        opcodes[ir]();
    }
    if (dbg) { seeCPU(); printf("\n"); }
}


/*---------------------------------------------------------------------------*/
// Tests
void g1(int n) { s1(here++, n); }
void g2(int n) { g1(n); g1(n >> 8); }
void g4(int n) { g2(n); g2(n >> 16); }
void gN(int n, char *bytes) { for (int i = 0; i < n; i++) { g1(bytes[i]); } }

// https://yozan233.github.io/Online-Assembler-Disassembler/

// Push EAX
void gPushEAX() {
    gN(2, "\x87\xe5");   // xchg ebp, esp
    g1(0x50);            // push eax
    gN(2, "\x87\xe5");   // xchg ebp, esp
}

// Generate code to push a value
void gPush(int val) {
    gPushEAX();
    g1(0xb8); g4(val);   // mov eax, <val>
}

// Generate code to drop TOS
void gPop() {
    gN(2, "\x87\xe5");   // xchg ebp, esp
    g1(0x58);            // pop eax
    gN(2, "\x87\xe5");   // xchg ebp, esp
}

void gMath(int op, int modrm) {
    gN(2, "\x89\xC3");      // mov ebx, eax
    gN(3, "\x8b\x45\x00");  // mov eax, [ebp]
    g1(op); g1(modrm);      // -see below-
    gN(3, "\x83\xED\x04");  // sub ebp, 4
}

void gAdd() { gMath(0x01, 0xd8); }  // add  : op01, mod/rm=xd8
void gSub() { gMath(0x29, 0xd8); }  // sub  : op29, mod/rm=xd8
void gMul() { gMath(0xf7, 0xeb); }  // imul : opf7, mod/rm=xeb
void gDiv() { gMath(0xf7, 0xfb); }  // idiv : opf7, mod/rm=xfb
void gAnd() { gMath(0x21, 0xd8); }  // and  : op21, mod/rm=xd8
void gOr()  { gMath(0x09, 0xd8); }  // or   : op09, mod/rm=xd8
void gXor() { gMath(0x31, 0xd8); }  // xor  : op31, mod/rm=xd8

void gFetch1(uint32_t addr) { g1(0xa0); g4(addr); } // mov al, [addr]
void gFetch4(uint32_t addr) { g1(0xa1); g4(addr); } // mov eax, [addr]
void gStore1(uint32_t addr) { g1(0xa2); g4(addr); } // mov [addr], al
void gStore4(uint32_t addr) { g1(0xa3); g4(addr); } // mov [addr], eax

void assert(int32_t exp, char *msg) {
    if (dbg) { CLS(); }
    runCPU(memBase);
    seeCPU();
    if (EAX != exp) { printf("\nFAIL: %s, expected %d, got %d", msg, exp, EAX); }
    else { printf("\nPASS: %s", msg); }
    here = memBase; ESP = EBPbase;
}

void runTests() {
    gPush(0x4); gPush(0x5); gAdd(); assert( 9, "add");
    gPush(0x7); gPush(0x8); gSub(); assert(-1, "sub");
    gPush(0x6); gPush(0x6); gMul(); assert(36, "mult");
    gPush(0x9); gPush(0x2); gDiv(); assert( 4, "div");
    gPush(0xa); gPush(0x7); gAnd(); assert( 2, "and");
    gPush(0x1); gPush(0x2); gOr();  assert( 3, "or");
    gPush(0xa); gPush(0xa); gXor(); assert( 0, "xor");

    printf("\n");
}

/*---------------------------------------------------------------------------*/
// Main program.

int main(int argc, char *argv[]) {
    char *fn = (argc > 1) ? argv[1] : "tc.out";
    FILE *fp = fopen(fn, "rb");
    initVM();
    runTests();
    return 0;
    if (!fp) { printf("can't open program"); }
    else {
        here = (int)fread(vm, 1, VM_SZ, fp);
        fclose(fp);
        //fp = fopen("vm-lin.lst", "wt");
        //fclose(fp);
        // runCPU(0);
    }
    return 0;
}
