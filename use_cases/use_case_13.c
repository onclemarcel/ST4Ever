/*
 * use_case_13.c - UC13: 68000 disassembler - shifts/rotations
 *                       (ASL/ASR/LSL/LSR/ROXL/ROXR/ROL/ROR) + bit ops
 *                       (BTST/BCHG/BCLR/BSET, static and dynamic)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-DIS-NNN -> TC-DIS-NNN -> REQ-DIS-NNN -> UFR-HEX-005]
 *
 * Test Strategy: same as use_case_11.c/use_case_12.c - disassemble.c is
 * stateless (disasm_one()/disasm_range() only), main() bootstraps
 * ST4Ever_init() for the standard trace/log setup + one
 * UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX), every test group calls
 * disasm_one()/disasm_range() directly.
 *
 * DISASM tag scope for this UC: disasm_groupE() (shifts/rotations, both
 * register and memory forms), disasm_bit_static()/disasm_bit_dynamic()
 * (BTST/BCHG/BCLR/BSET, plus the MOVEP branch nested inside
 * disasm_bit_dynamic() - conceptually a UC14B instruction, but its
 * dispatch/guard/format code physically lives in this UC13 function so
 * it is tagged and tested here), and disasm_group0()'s nibble-0x8/
 * default dispatch cases that route to these two helpers (its ORI/ANDI/
 * SUBI/ADDI/EORI/CMPI cases are UC12 scope, already tagged/tested).
 *
 * Pre-R23 bug fixed while migrating (not a stub-vs-real mismatch, a
 * genuine mislabeling): the old use_case_13.c's "Register shifts --
 * immediate count" section actually used bit5=1 (register-count mode)
 * for every opcode, and its "register count Dn" section used bit5=0
 * (immediate mode) - the reverse of what the section headers claimed.
 * ADAPTED comments in the old file papered over this by renaming the
 * expected mnemonic/operand strings to match the actual (swapped)
 * decode, rather than fixing the opcodes. This migration re-derives
 * every opcode from disasm_groupE()'s own field layout so each section
 * now genuinely tests what its name says.
 *
 * TEST MATRIX - UC13:
 *   [N] Nominal    : 74 tests - reg shift imm(16), reg shift Dn(6),
 *                               mem shift incl. abs.W ext(19),
 *                               bit static(12), bit dynamic(8),
 *                               MOVEP mem->reg/reg->mem(4),
 *                               disasm_range mixed sequence(7),
 *                               UC11/UC12 regression(2)
 *   [R] Robustness : 10 tests - mem shift Dn/An dest/bit11 set -> DC.W(3),
 *                               bit static An mode + truncated buf -> DC.W(2),
 *                               MOVEP truncated buf -> DC.W(1),
 *                               group0 nibble 0xE -> DC.W(1), NULL params(3)
 *   [S] Skipped    :  0 tests - all headless
 *
 * Code Coverage: disassemble.c [DISASM]120-143 (this UC's own scope),
 * plus re-citations of [DISASM]2,3 (disasm_range/disasm_one guards,
 * already tagged in UC11).
 *
 * Traceability:
 *   INT-DIS-083..095 -> TC-DIS-261..344 -> REQ-DIS-024..030 ->
 *   UFR-HEX-005
 */

#include "use_cases.h"
#include "../src/disassemble.h"

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

/* ------------------------------------------------------------------
 * Helper: disassemble a 2-byte instruction at $1000 into *ptOut
 * ------------------------------------------------------------------ */
static void uc13_disasm_1w(disasm_result_t *ptOut, st_u8_t b0, st_u8_t b1)
{
    st_u8_t aBuf[2];

    aBuf[0] = b0;
    aBuf[1] = b1;
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 2, 0x1000, ptOut);
}

/* ------------------------------------------------------------------
 * Helper: disassemble a 4-byte instruction (1 extension word) at
 * $1000 into *ptOut
 * ------------------------------------------------------------------ */
static void uc13_disasm_4b(disasm_result_t *ptOut,
                            st_u8_t b0, st_u8_t b1,
                            st_u8_t b2, st_u8_t b3)
{
    st_u8_t aBuf[4];

    aBuf[0] = b0;
    aBuf[1] = b1;
    aBuf[2] = b2;
    aBuf[3] = b3;
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 4, 0x1000, ptOut);
}

/* ------------------------------------------------------------------
 * Group 1: Register shifts - immediate count
 * ------------------------------------------------------------------ */

/*
 * uc13_test_reg_shift_imm() - ASL/ASR/LSL/LSR/ROXL/ROXR/ROL/ROR with an
 * immediate count (iIR==0 in disasm_groupE()'s field layout): operand
 * is "#count,Dn"; a count field of 0 is displayed as 8.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]141. STEP: decode count/dir/iIR/type/Dn fields --
 *   -- [DISASM]142. DISPATCH BRANCH: iIR==1 -> Dn count, else #imm
 *      count (0->8) --
 *   -- [DISASM]143. RESULT: assemble mnemonic+operands, format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_reg_shift_imm(void)
{
    disasm_result_t tR;

    printf("\n--- Group 1: Register shifts, immediate count [N] ---\n");

    /* -- [DISASM]141. STEP: decode count/dir/iIR/type/Dn fields -- */
    /* -- [DISASM]142. DISPATCH BRANCH: iIR==1 -> Dn count, else #imm
     * count (0->8) -- */
    /* -- [DISASM]143. RESULT: assemble mnemonic+operands, format
     * line -- */
    /* INTENT[INT-DIS-083 -> TC-DIS-261...276 -> REQ-DIS-024 ->
     *        UFR-HEX-005]:
     * ASL/ASR/LSL/LSR/ROXL/ROXR/ROL/ROR with an immediate count show
     * "#count,Dn" operands across all three sizes and both directions;
     * a count field of 0 means 8. */
    uc13_disasm_1w(&tR, 0xE5, 0x43); /* ASL.W #2,D3 */
    UC_TEST("[N] (TC-DIS-261) ASL.W #2,D3 mnemonic",
            strcmp(tR.szMnemonic, "ASL.W") == 0);
    UC_TEST("[N] (TC-DIS-262) ASL.W #2,D3 operands",
            strcmp(tR.szOperands, "#2,D3") == 0);

    uc13_disasm_1w(&tR, 0xE6, 0x40); /* ASR.W #3,D0 */
    UC_TEST("[N] (TC-DIS-263) ASR.W #3,D0 mnemonic",
            strcmp(tR.szMnemonic, "ASR.W") == 0);
    UC_TEST("[N] (TC-DIS-264) ASR.W #3,D0 operands",
            strcmp(tR.szOperands, "#3,D0") == 0);

    uc13_disasm_1w(&tR, 0xE3, 0x09); /* LSL.B #1,D1 */
    UC_TEST("[N] (TC-DIS-265) LSL.B #1,D1 mnemonic",
            strcmp(tR.szMnemonic, "LSL.B") == 0);
    UC_TEST("[N] (TC-DIS-266) LSL.B #1,D1 operands",
            strcmp(tR.szOperands, "#1,D1") == 0);

    uc13_disasm_1w(&tR, 0xE8, 0x8A); /* LSR.L #4,D2 */
    UC_TEST("[N] (TC-DIS-267) LSR.L #4,D2 mnemonic",
            strcmp(tR.szMnemonic, "LSR.L") == 0);
    UC_TEST("[N] (TC-DIS-268) LSR.L #4,D2 operands",
            strcmp(tR.szOperands, "#4,D2") == 0);

    uc13_disasm_1w(&tR, 0xE3, 0x55); /* ROXL.W #1,D5 */
    UC_TEST("[N] (TC-DIS-269) ROXL.W #1,D5 mnemonic",
            strcmp(tR.szMnemonic, "ROXL.W") == 0);
    UC_TEST("[N] (TC-DIS-270) ROXL.W #1,D5 operands",
            strcmp(tR.szOperands, "#1,D5") == 0);

    uc13_disasm_1w(&tR, 0xE4, 0x14); /* ROXR.B #2,D4 */
    UC_TEST("[N] (TC-DIS-271) ROXR.B #2,D4 mnemonic",
            strcmp(tR.szMnemonic, "ROXR.B") == 0);
    UC_TEST("[N] (TC-DIS-272) ROXR.B #2,D4 operands",
            strcmp(tR.szOperands, "#2,D4") == 0);

    uc13_disasm_1w(&tR, 0xE1, 0x9F); /* ROL.L #8,D7 (count field 0 -> 8) */
    UC_TEST("[N] (TC-DIS-273) ROL.L #8,D7 mnemonic",
            strcmp(tR.szMnemonic, "ROL.L") == 0);
    UC_TEST("[N] (TC-DIS-274) ROL.L #8,D7 operands",
            strcmp(tR.szOperands, "#8,D7") == 0);

    uc13_disasm_1w(&tR, 0xE2, 0x58); /* ROR.W #1,D0 */
    UC_TEST("[N] (TC-DIS-275) ROR.W #1,D0 mnemonic",
            strcmp(tR.szMnemonic, "ROR.W") == 0);
    UC_TEST("[N] (TC-DIS-276) ROR.W #1,D0 operands",
            strcmp(tR.szOperands, "#1,D0") == 0);
}

/* ------------------------------------------------------------------
 * Group 2: Register shifts - register count (Dn)
 * ------------------------------------------------------------------ */

/*
 * uc13_test_reg_shift_reg() - shift/rotate with the count taken from a
 * data register (iIR==1): operand is "Dx,Dy" where Dx holds the count.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]142. DISPATCH BRANCH: iIR==1 -> Dn count, else #imm
 *      count (0->8) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_reg_shift_reg(void)
{
    disasm_result_t tR;

    printf("\n--- Group 2: Register shifts, register count [N] ---\n");

    /* -- [DISASM]142. DISPATCH BRANCH: iIR==1 -> Dn count, else #imm
     * count (0->8) -- */
    /* INTENT[INT-DIS-084 -> TC-DIS-277...282 -> REQ-DIS-025 ->
     *        UFR-HEX-005]:
     * shift/rotate with the count held in a data register shows
     * "Dx,Dy" operands (Dx is the count register, Dy the destination). */
    uc13_disasm_1w(&tR, 0xE7, 0x60); /* ASL.W D3,D0 */
    UC_TEST("[N] (TC-DIS-277) ASL.W D3,D0 mnemonic",
            strcmp(tR.szMnemonic, "ASL.W") == 0);
    UC_TEST("[N] (TC-DIS-278) ASL.W D3,D0 operands",
            strcmp(tR.szOperands, "D3,D0") == 0);

    uc13_disasm_1w(&tR, 0xE4, 0x29); /* LSR.B D2,D1 */
    UC_TEST("[N] (TC-DIS-279) LSR.B D2,D1 mnemonic",
            strcmp(tR.szMnemonic, "LSR.B") == 0);
    UC_TEST("[N] (TC-DIS-280) LSR.B D2,D1 operands",
            strcmp(tR.szOperands, "D2,D1") == 0);

    uc13_disasm_1w(&tR, 0xE0, 0xBD); /* ROR.L D0,D5 */
    UC_TEST("[N] (TC-DIS-281) ROR.L D0,D5 mnemonic",
            strcmp(tR.szMnemonic, "ROR.L") == 0);
    UC_TEST("[N] (TC-DIS-282) ROR.L D0,D5 operands",
            strcmp(tR.szOperands, "D0,D5") == 0);
}

/* ------------------------------------------------------------------
 * Group 3: Memory shifts (word only, count=1)
 * ------------------------------------------------------------------ */

/*
 * uc13_test_mem_shift() - the 8 memory-shift mnemonics (bits 10-8 select
 * the mnemonic when sz==3) always operate on a word EA with an implicit
 * count of 1, incl. a mode7/reg0 (abs.W) EA with its own extension word.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]136. DISPATCH BRANCH: sz==3 -> memory shift form --
 *   -- [DISASM]139. STEP: format EA operand; DC.W fallback if
 *      invalid --
 *   -- [DISASM]140. RESULT: assemble "MNEM.W EA", format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_mem_shift(void)
{
    disasm_result_t tR;

    printf("\n--- Group 3: Memory shifts [N] ---\n");

    /* -- [DISASM]136. DISPATCH BRANCH: sz==3 -> memory shift form -- */
    /* -- [DISASM]139. STEP: format EA operand; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]140. RESULT: assemble "MNEM.W EA", format line -- */
    /* INTENT[INT-DIS-085 -> TC-DIS-283...301 -> REQ-DIS-026 ->
     *        UFR-HEX-005]:
     * all 8 memory-shift mnemonics produce a ".W" suffix and the EA
     * operand, including a mode7/reg0 (abs.W) EA with its own
     * extension word. */
    uc13_disasm_1w(&tR, 0xE0, 0xD0); /* ASR.W (A0) */
    UC_TEST("[N] (TC-DIS-283) ASR.W (A0) mnemonic",
            strcmp(tR.szMnemonic, "ASR.W") == 0);
    UC_TEST("[N] (TC-DIS-284) ASR.W (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    uc13_disasm_1w(&tR, 0xE1, 0xD1); /* ASL.W (A1) */
    UC_TEST("[N] (TC-DIS-285) ASL.W (A1) mnemonic",
            strcmp(tR.szMnemonic, "ASL.W") == 0);
    UC_TEST("[N] (TC-DIS-286) ASL.W (A1) operands",
            strcmp(tR.szOperands, "(A1)") == 0);

    uc13_disasm_1w(&tR, 0xE2, 0xDA); /* LSR.W (A2)+ */
    UC_TEST("[N] (TC-DIS-287) LSR.W (A2)+ mnemonic",
            strcmp(tR.szMnemonic, "LSR.W") == 0);
    UC_TEST("[N] (TC-DIS-288) LSR.W (A2)+ operands",
            strcmp(tR.szOperands, "(A2)+") == 0);

    uc13_disasm_1w(&tR, 0xE3, 0xE3); /* LSL.W -(A3) */
    UC_TEST("[N] (TC-DIS-289) LSL.W -(A3) mnemonic",
            strcmp(tR.szMnemonic, "LSL.W") == 0);
    UC_TEST("[N] (TC-DIS-290) LSL.W -(A3) operands",
            strcmp(tR.szOperands, "-(A3)") == 0);

    uc13_disasm_1w(&tR, 0xE4, 0xD4); /* ROXR.W (A4) */
    UC_TEST("[N] (TC-DIS-291) ROXR.W (A4) mnemonic",
            strcmp(tR.szMnemonic, "ROXR.W") == 0);
    UC_TEST("[N] (TC-DIS-292) ROXR.W (A4) operands",
            strcmp(tR.szOperands, "(A4)") == 0);

    uc13_disasm_1w(&tR, 0xE5, 0xD5); /* ROXL.W (A5) */
    UC_TEST("[N] (TC-DIS-293) ROXL.W (A5) mnemonic",
            strcmp(tR.szMnemonic, "ROXL.W") == 0);
    UC_TEST("[N] (TC-DIS-294) ROXL.W (A5) operands",
            strcmp(tR.szOperands, "(A5)") == 0);

    uc13_disasm_1w(&tR, 0xE6, 0xD6); /* ROR.W (A6) */
    UC_TEST("[N] (TC-DIS-295) ROR.W (A6) mnemonic",
            strcmp(tR.szMnemonic, "ROR.W") == 0);
    UC_TEST("[N] (TC-DIS-296) ROR.W (A6) operands",
            strcmp(tR.szOperands, "(A6)") == 0);

    uc13_disasm_1w(&tR, 0xE7, 0xDF); /* ROL.W (A7)+ */
    UC_TEST("[N] (TC-DIS-297) ROL.W (A7)+ mnemonic",
            strcmp(tR.szMnemonic, "ROL.W") == 0);
    UC_TEST("[N] (TC-DIS-298) ROL.W (A7)+ operands",
            strcmp(tR.szOperands, "(A7)+") == 0);

    /* ROXR.W $1234.W: mode7/reg0 (abs.W) EA, own extension word */
    {
        static const st_u8_t aBuf[4] = { 0xE4, 0xF8, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-299) ROXR.W $1234.W wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-300) ROXR.W $1234.W mnemonic",
                strcmp(tR.szMnemonic, "ROXR.W") == 0);
        UC_TEST("[N] (TC-DIS-301) ROXR.W $1234.W operands",
                strcmp(tR.szOperands, "$1234.W") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 4: Memory shift robustness
 * ------------------------------------------------------------------ */

/*
 * uc13_test_mem_shift_robustness() - a memory-shift opcode is only
 * valid for control/alterable-memory EAs: Dn, An, and bit11 set (an
 * undefined encoding on the 68000) all fall back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]137. GUARD: bit11 set -> invalid encoding -> DC.W --
 *   -- [DISASM]138. GUARD: dest Dn/An/PC-rel/immediate -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_mem_shift_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 4: Memory shift robustness [R] ---\n");

    /* -- [DISASM]138. GUARD: dest Dn/An/PC-rel/immediate -> DC.W -- */
    /* -- [DISASM]137. GUARD: bit11 set -> invalid encoding -> DC.W -- */
    /* INTENT[INT-DIS-086 -> TC-DIS-302...304 -> REQ-DIS-026 ->
     *        UFR-HEX-005]:
     * a memory-shift opcode whose EA is Dn, An, or has bit11 set (an
     * undefined encoding) falls back to DC.W. */
    uc13_disasm_1w(&tR, 0xE0, 0xC0); /* mode0 (Dn) dest -> DC.W */
    UC_TEST("[R] (TC-DIS-302) mem shift Dn dest -> DC.W",
            tR.bValid == ST_FALSE);

    uc13_disasm_1w(&tR, 0xE0, 0xC8); /* mode1 (An) dest -> DC.W */
    UC_TEST("[R] (TC-DIS-303) mem shift An dest -> DC.W",
            tR.bValid == ST_FALSE);

    uc13_disasm_1w(&tR, 0xE8, 0xD0); /* bit11 set -> DC.W */
    UC_TEST("[R] (TC-DIS-304) mem shift bit11 set -> DC.W",
            tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 5: Bit ops static (#imm)
 * ------------------------------------------------------------------ */

/*
 * uc13_test_bit_static() - BTST/BCHG/BCLR/BSET with an immediate bit
 * number produce "#N,EA" operands and a wordCount of 2 (opcode +
 * extension word) plus any extra EA extension words.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]120. DISPATCH BRANCH: nibble 0x8 -> disasm_bit_static() --
 *   -- [DISASM]125. STEP: read ext word, extract bit number --
 *   -- [DISASM]126. STEP: format EA operand; DC.W fallback if
 *      invalid --
 *   -- [DISASM]127. RESULT: assemble "#bit,EA" operands, format
 *      line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_bit_static(void)
{
    disasm_result_t tR;

    printf("\n--- Group 5: Bit ops static (#imm) [N] ---\n");

    /* -- [DISASM]120. DISPATCH BRANCH: nibble 0x8 ->
     * disasm_bit_static() -- */
    /* -- [DISASM]125. STEP: read ext word, extract bit number -- */
    /* -- [DISASM]126. STEP: format EA operand; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]127. RESULT: assemble "#bit,EA" operands, format
     * line -- */
    /* INTENT[INT-DIS-087 -> TC-DIS-305...316 -> REQ-DIS-027 ->
     *        UFR-HEX-005]:
     * BTST/BCHG/BCLR/BSET with an immediate bit number produce
     * "#N,EA" operands; wordCount accounts for the extension word. */
    uc13_disasm_4b(&tR, 0x08, 0x03, 0x00, 0x05); /* BTST #5,D3 */
    UC_TEST("[N] (TC-DIS-305) BTST #5,D3 wordCount", tR.iWordCount == 2);
    UC_TEST("[N] (TC-DIS-306) BTST #5,D3 mnemonic",
            strcmp(tR.szMnemonic, "BTST") == 0);
    UC_TEST("[N] (TC-DIS-307) BTST #5,D3 operands",
            strcmp(tR.szOperands, "#5,D3") == 0);

    uc13_disasm_4b(&tR, 0x08, 0x51, 0x00, 0x00); /* BCHG #0,(A1) */
    UC_TEST("[N] (TC-DIS-308) BCHG #0,(A1) wordCount", tR.iWordCount == 2);
    UC_TEST("[N] (TC-DIS-309) BCHG #0,(A1) mnemonic",
            strcmp(tR.szMnemonic, "BCHG") == 0);
    UC_TEST("[N] (TC-DIS-310) BCHG #0,(A1) operands",
            strcmp(tR.szOperands, "#0,(A1)") == 0);

    uc13_disasm_4b(&tR, 0x08, 0x9A, 0x00, 0x07); /* BCLR #7,(A2)+ */
    UC_TEST("[N] (TC-DIS-311) BCLR #7,(A2)+ wordCount", tR.iWordCount == 2);
    UC_TEST("[N] (TC-DIS-312) BCLR #7,(A2)+ mnemonic",
            strcmp(tR.szMnemonic, "BCLR") == 0);
    UC_TEST("[N] (TC-DIS-313) BCLR #7,(A2)+ operands",
            strcmp(tR.szOperands, "#7,(A2)+") == 0);

    uc13_disasm_4b(&tR, 0x08, 0xC7, 0x00, 0x0F); /* BSET #15,D7 */
    UC_TEST("[N] (TC-DIS-314) BSET #15,D7 wordCount", tR.iWordCount == 2);
    UC_TEST("[N] (TC-DIS-315) BSET #15,D7 mnemonic",
            strcmp(tR.szMnemonic, "BSET") == 0);
    UC_TEST("[N] (TC-DIS-316) BSET #15,D7 operands",
            strcmp(tR.szOperands, "#15,D7") == 0);
}

/* ------------------------------------------------------------------
 * Group 6: Bit ops static robustness
 * ------------------------------------------------------------------ */

/*
 * uc13_test_bit_static_robustness() - An (mode1) is not a valid bit-op
 * destination; a truncated buffer (<4 bytes, the extension word
 * missing) also falls back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]123. GUARD: <4 bytes remain -> DC.W --
 *   -- [DISASM]124. GUARD: dest mode1 (An) invalid for bit ops ->
 *      DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_bit_static_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 6: Bit ops static robustness [R] ---\n");

    /* -- [DISASM]124. GUARD: dest mode1 (An) invalid for bit ops ->
     * DC.W -- */
    /* -- [DISASM]123. GUARD: <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-088 -> TC-DIS-317,318 -> REQ-DIS-027 ->
     *        UFR-HEX-005]:
     * An (mode1) destination is rejected; a truncated buffer (missing
     * the extension word) also falls back to DC.W. */
    uc13_disasm_4b(&tR, 0x08, 0x08, 0x00, 0x00); /* BTST #n,A0 -> DC.W */
    UC_TEST("[R] (TC-DIS-317) bit static An mode -> DC.W",
            tR.bValid == ST_FALSE);

    {
        /* BTST #5,D3 opcode, but only 2 bytes available (ext word
         * truncated away) */
        static const st_u8_t aBuf[2] = { 0x08, 0x03 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-318) bit static truncated buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 7: Bit ops dynamic (Dn)
 * ------------------------------------------------------------------ */

/*
 * uc13_test_bit_dynamic() - BTST/BCHG/BCLR/BSET with the bit number in
 * a data register produce "Dn,EA" operands and a wordCount of 1 (no
 * extension word for the bit number itself).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]121. DISPATCH BRANCH: bit8==1 -> disasm_bit_dynamic() --
 *   -- [DISASM]128. STEP: decode Dn/op/mode/reg fields --
 *   -- [DISASM]134. STEP: format EA operand; DC.W fallback if
 *      invalid --
 *   -- [DISASM]135. RESULT: assemble "Dn,EA" operands, format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_bit_dynamic(void)
{
    disasm_result_t tR;

    printf("\n--- Group 7: Bit ops dynamic (Dn) [N] ---\n");

    /* -- [DISASM]121. DISPATCH BRANCH: bit8==1 ->
     * disasm_bit_dynamic() -- */
    /* -- [DISASM]128. STEP: decode Dn/op/mode/reg fields -- */
    /* -- [DISASM]134. STEP: format EA operand; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]135. RESULT: assemble "Dn,EA" operands, format
     * line -- */
    /* INTENT[INT-DIS-089 -> TC-DIS-319...326 -> REQ-DIS-028 ->
     *        UFR-HEX-005]:
     * BTST/BCHG/BCLR/BSET with the bit number in a data register
     * produce "Dn,EA" operands, wordCount==1. */
    uc13_disasm_1w(&tR, 0x01, 0x03); /* BTST D0,D3 */
    UC_TEST("[N] (TC-DIS-319) BTST D0,D3 mnemonic",
            strcmp(tR.szMnemonic, "BTST") == 0);
    UC_TEST("[N] (TC-DIS-320) BTST D0,D3 operands",
            strcmp(tR.szOperands, "D0,D3") == 0);

    uc13_disasm_1w(&tR, 0x03, 0x50); /* BCHG D1,(A0) */
    UC_TEST("[N] (TC-DIS-321) BCHG D1,(A0) mnemonic",
            strcmp(tR.szMnemonic, "BCHG") == 0);
    UC_TEST("[N] (TC-DIS-322) BCHG D1,(A0) operands",
            strcmp(tR.szOperands, "D1,(A0)") == 0);

    uc13_disasm_1w(&tR, 0x0F, 0x85); /* BCLR D7,D5 */
    UC_TEST("[N] (TC-DIS-323) BCLR D7,D5 mnemonic",
            strcmp(tR.szMnemonic, "BCLR") == 0);
    UC_TEST("[N] (TC-DIS-324) BCLR D7,D5 operands",
            strcmp(tR.szOperands, "D7,D5") == 0);

    uc13_disasm_1w(&tR, 0x07, 0xDA); /* BSET D3,(A2)+ */
    UC_TEST("[N] (TC-DIS-325) BSET D3,(A2)+ mnemonic",
            strcmp(tR.szMnemonic, "BSET") == 0);
    UC_TEST("[N] (TC-DIS-326) BSET D3,(A2)+ operands",
            strcmp(tR.szOperands, "D3,(A2)+") == 0);
}

/* ------------------------------------------------------------------
 * Group 8: MOVEP (nested in disasm_bit_dynamic()'s mode1 branch)
 * ------------------------------------------------------------------ */

/*
 * uc13_test_movep() - MOVEP.W/L: a mode1 (An) EA in the dynamic bit-op
 * encoding is not a bit op at all - it is MOVEP (a UC14B mnemonic), but
 * its dispatch/decode/format code lives physically inside this UC13
 * function, so it is tagged and tested here. Both directions
 * (mem->reg, reg->mem) and both sizes are exercised.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]129. DISPATCH BRANCH: mode1 -> MOVEP (UC14B, not a bit
 *      op) --
 *   -- [DISASM]131. STEP: decode d16 displacement, format d16(An) --
 *   -- [DISASM]132. DISPATCH BRANCH: dir bit -> mem->reg or reg->mem
 *      operand order --
 *   -- [DISASM]133. RESULT: assemble MOVEP operands, format line --
 *   -- [DISASM]130. GUARD: <4 bytes remain -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_movep(void)
{
    disasm_result_t tR;

    printf("\n--- Group 8: MOVEP (ADAPTED UC14B) [N] ---\n");

    /* -- [DISASM]129. DISPATCH BRANCH: mode1 -> MOVEP (UC14B, not a
     * bit op) -- */
    /* -- [DISASM]131. STEP: decode d16 displacement, format d16(An) -- */
    /* -- [DISASM]132. DISPATCH BRANCH: dir bit -> mem->reg or reg->mem
     * operand order -- */
    /* -- [DISASM]133. RESULT: assemble MOVEP operands, format line -- */
    /* INTENT[INT-DIS-090 -> TC-DIS-327...330 -> REQ-DIS-028 ->
     *        UFR-HEX-005]:
     * MOVEP.W (mem->reg) and MOVEP.L (reg->mem) both format the d16(An)
     * displacement operand in the correct position for their
     * direction. ADAPTED(UC14B): MOVEP is a UC14B mnemonic, tested here
     * because its guard/dispatch code lives inside disasm_bit_dynamic(). */
    uc13_disasm_4b(&tR, 0x01, 0x0B, 0x00, 0x00); /* MOVEP.W $0(A3),D0 */
    UC_TEST("[N] (TC-DIS-327) MOVEP.W $0(A3),D0 mnemonic "
            "ADAPTED(UC14B)",
            strcmp(tR.szMnemonic, "MOVEP.W") == 0);
    UC_TEST("[N] (TC-DIS-328) MOVEP.W $0(A3),D0 operands",
            strcmp(tR.szOperands, "$0(A3),D0") == 0);

    uc13_disasm_4b(&tR, 0x05, 0xCD, 0x00, 0x20); /* MOVEP.L D2,$20(A5) */
    UC_TEST("[N] (TC-DIS-329) MOVEP.L D2,$20(A5) mnemonic "
            "ADAPTED(UC14B)",
            strcmp(tR.szMnemonic, "MOVEP.L") == 0);
    UC_TEST("[N] (TC-DIS-330) MOVEP.L D2,$20(A5) operands",
            strcmp(tR.szOperands, "D2,$20(A5)") == 0);

    /* -- [DISASM]130. GUARD: <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-091 -> TC-DIS-331 -> REQ-DIS-028 -> UFR-HEX-005]:
     * a truncated buffer (displacement word missing) falls back to
     * DC.W. */
    {
        static const st_u8_t aBuf[2] = { 0x01, 0x0B };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-331) MOVEP truncated buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 9: disasm_group0() dispatch robustness
 * ------------------------------------------------------------------ */

/*
 * uc13_test_group0_robustness() - within disasm_group0()'s default
 * case, nibble 0xE (bit8==0) matches neither a static nor a dynamic
 * bit-op pattern and falls back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]122. RESULT: bit8==0 (nibble 0xE, no valid pattern) ->
 *      DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_group0_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 9: group0 dispatch robustness [R] ---\n");

    /* -- [DISASM]122. RESULT: bit8==0 (nibble 0xE, no valid pattern) ->
     * DC.W -- */
    /* INTENT[INT-DIS-092 -> TC-DIS-332 -> REQ-DIS-006 -> UFR-HEX-005]:
     * opcode 0x0Exx (nibble 0xE) matches neither a static nor a
     * dynamic bit-op pattern (its bit8 is 0, unlike every genuine
     * dynamic bit-op nibble) and falls back to DC.W. */
    uc13_disasm_1w(&tR, 0x0E, 0x00);
    UC_TEST("[R] (TC-DIS-332) opcode 0x0E00 -> DC.W",
            tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 10: disasm_range on a mixed UC13 sequence
 * ------------------------------------------------------------------ */

/*
 * uc13_test_range() - disasm_range() correctly advances by iWordCount
 * over a sequence mixing a 1-word register shift, a 2-word static bit
 * op, and a 1-word register-count shift.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]2. Disassemble each instruction until end of buffer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_range(void)
{
    st_error_t eRet;

    printf("\n--- Group 10: disasm_range mixed sequence [N] ---\n");

    /* -- [DISASM]2. Disassemble each instruction until end of
     * buffer -- */
    /* INTENT[INT-DIS-093 -> TC-DIS-333...339 -> REQ-DIS-029 ->
     *        UFR-HEX-005]:
     * ASL.W #2,D3 (1W) / BTST #5,D3 (2W) / LSR.B D2,D1 (1W register
     * count) decode as 3 lines with correct accumulated addresses. */
    {
        static const st_u8_t aSeq[8] =
        {
            0xE5, 0x43,             /* ASL.W #2,D3      */
            0x08, 0x03, 0x00, 0x05, /* BTST #5,D3       */
            0xE4, 0x29              /* LSR.B D2,D1      */
        };
        disasm_result_t aR[4];
        size_t          uiN = 0;

        memset(aR, 0, sizeof(aR));
        eRet = disasm_range(aSeq, 8, 0x2000, aR, 4, &uiN);
        UC_TEST("[N] (TC-DIS-333) mixed sequence -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[N] (TC-DIS-334) mixed sequence -> 3 lines", uiN == 3);
        UC_TEST("[N] (TC-DIS-335) line0 = ASL.W",
                strcmp(aR[0].szMnemonic, "ASL.W") == 0);
        UC_TEST("[N] (TC-DIS-336) line1 = BTST",
                strcmp(aR[1].szMnemonic, "BTST") == 0);
        UC_TEST("[N] (TC-DIS-337) line1 wordCount = 2",
                aR[1].iWordCount == 2);
        UC_TEST("[N] (TC-DIS-338) line2 = LSR.B",
                strcmp(aR[2].szMnemonic, "LSR.B") == 0);
        UC_TEST("[N] (TC-DIS-339) line2 addr = $2006",
                aR[2].uiAddr == 0x2006);
    }
}

/* ------------------------------------------------------------------
 * Group 11: UC11/UC12 regression
 * ------------------------------------------------------------------ */

/*
 * uc13_test_regression() - MOVEQ (UC11) and ADD.W (UC12) still decode
 * correctly after UC13's changes to disassemble.c.
 *
 * Code Coverage:
 *   None (regression continuity only - no new DISASM tag; MOVEQ/ADD
 *   are already fully covered by use_case_11.c/use_case_12.c).
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_regression(void)
{
    disasm_result_t tR;

    printf("\n--- Group 11: UC11/UC12 regression [N] ---\n");

    uc13_disasm_1w(&tR, 0x70, 0x2A); /* MOVEQ #42,D0 */
    UC_TEST("[N] (TC-DIS-340) MOVEQ #42,D0 (regression) mnemonic",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);

    uc13_disasm_1w(&tR, 0xD2, 0x40); /* ADD.W D0,D1 */
    UC_TEST("[N] (TC-DIS-341) ADD.W D0,D1 (regression) mnemonic",
            strcmp(tR.szMnemonic, "ADD.W") == 0);
}

/* ------------------------------------------------------------------
 * Group 12: Robustness - NULL parameters
 * ------------------------------------------------------------------ */

/*
 * uc13_test_robustness() - NULL pBuf/ptResult/puiLines -> ST_ERROR.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR --
 *   -- [DISASM]1. Reject any NULL pointer in parameter with ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc13_test_robustness(void)
{
    disasm_result_t tR;
    st_error_t      eRet;

    printf("\n--- Group 12: Robustness [R] ---\n");

    /* -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR -- */
    /* INTENT[INT-DIS-094 -> TC-DIS-342,343 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * disasm_one() rejects NULL pBuf/ptResult with ST_ERROR. */
    eRet = disasm_one(NULL, 4, 0x1000, &tR);
    UC_TEST("[R] (TC-DIS-342) disasm_one(NULL buf) -> ST_ERROR",
            eRet == ST_ERROR);

    eRet = disasm_one((const st_u8_t *)"\xE5\x43", 4, 0x1000, NULL);
    UC_TEST("[R] (TC-DIS-343) disasm_one(NULL result) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [DISASM]1. Reject any NULL pointer in parameter with ST_ERROR -- */
    /* INTENT[INT-DIS-095 -> TC-DIS-344 -> REQ-DIS-005 -> UFR-HEX-005]:
     * disasm_range() rejects a NULL puiLines out-param. */
    {
        static const st_u8_t aBuf[2] = { 0xE5, 0x43 };
        eRet = disasm_range(aBuf, 2, 0x1000, &tR, 1, NULL);
        UC_TEST("[R] (TC-DIS-344) disasm_range(NULL puiLines) -> "
                "ST_ERROR",
                eRet == ST_ERROR);
    }
}

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC13" };

    printf("================================================================\n");
    printf(" ST4Ever UC13 - 68000 disassembler: shifts/rotations + bit ops\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC13) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc13_test_reg_shift_imm();
        uc13_test_reg_shift_reg();
        uc13_test_mem_shift();
        uc13_test_mem_shift_robustness();
        uc13_test_bit_static();
        uc13_test_bit_static_robustness();
        uc13_test_bit_dynamic();
        uc13_test_movep();
        uc13_test_group0_robustness();
        uc13_test_range();
        uc13_test_regression();
        uc13_test_robustness();
    } else printf("  [SKIP] (UC13) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC13 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC13 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
