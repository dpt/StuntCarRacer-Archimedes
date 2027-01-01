/**
 * swi.h
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * The few RISC OS calls we use, without a C library
 */

#ifndef SWI_H
#define SWI_H

#define OS_WriteC            0x00
#define OS_Byte              0x06
#define OS_File              0x08
#define OS_GBPB              0x0C
#define OS_Find              0x0D
#define OS_ChangeDynamicArea 0x2A
#define OS_ReadVduVariables  0x31
#define OS_ReadMonotonicTime 0x42
#define Sound_Configure      0x40140
#define Sound_Enable         0x40141
#define Sound_Stereo         0x40142
#define Sound_SoundLog       0x40181
#define Joystick_Read        0x43F40

typedef struct
{
  int r[6];
} swi_regs;

/* Every call uses the X form. Returns non-zero (V set) on error. */
#define SWI(num, regs)                                                         \
  ({                                                                           \
    register int r0_ __asm__("r0") = (regs)->r[0];                             \
    register int r1_ __asm__("r1") = (regs)->r[1];                             \
    register int r2_ __asm__("r2") = (regs)->r[2];                             \
    register int r3_ __asm__("r3") = (regs)->r[3];                             \
    register int r4_ __asm__("r4") = (regs)->r[4];                             \
    register int r5_ __asm__("r5") = (regs)->r[5];                             \
    int          v_;                                                           \
    __asm__ volatile("swi %[n]\n\tmov %[v], #0\n\tmovvs %[v], #1"              \
                     : "+r"(r0_),                                              \
                       "+r"(r1_),                                              \
                       "+r"(r2_),                                              \
                       "+r"(r3_),                                              \
                       "+r"(r4_),                                              \
                       "+r"(r5_),                                              \
                       [v] "=&r"(v_)                                           \
                     : [n] "i"((num) | 0x20000)                                \
                     : "lr", "cc", "memory");                                  \
    (regs)->r[0] = r0_;                                                        \
    (regs)->r[1] = r1_;                                                        \
    (regs)->r[2] = r2_;                                                        \
    (regs)->r[3] = r3_;                                                        \
    (regs)->r[4] = r4_;                                                        \
    (regs)->r[5] = r5_;                                                        \
    v_;                                                                        \
  })

#endif /* SWI_H */
