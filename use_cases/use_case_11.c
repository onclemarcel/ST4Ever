/*
 * use_case_11.c - UC11: 68000 disassembler - MOVE/MOVEQ/LEA/CLR/EXG/SWAP/PEA
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-DIS-NNN -> TC-DIS-NNN -> REQ-DIS-NNN -> UFR-HEX-005]
 *
 * Test Strategy: like FILE/LOAD/SECTOR_ANALYZE, disassemble.c has no
 * context structure and is not part of ST4Ever_context_t's init chain -
 * its only two public functions (disasm_one/disasm_range) are stateless
 * st_error_t calls over an explicit disasm_result_t* buffer. main() still
 * bootstraps via ST4Ever_init() for the standard trace/log setup and a
 * single UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX) sanity check, but every test
 * group calls disasm_one()/disasm_range() directly, with no further
 * UC_CHECK_OBJ gating.
 *
 * DISASM tag scope for this UC: disasm_one()'s dispatch, the shared
 * low-level helpers, disasm_fmt_ea() (all 8 EA modes), disasm_move(),
 * disasm_moveq(), disasm_unary_ea(), disasm_exg(), and only the
 * CLR/LEA/SWAP/PEA branches of disasm_misc4() + the EXG dispatch branch
 * of disasm_groupC() - matching the historical "UC11:" comments already
 * present in disassemble.c. NEGX/NEG/NOT/TST/EXT (UC12), shifts/bit ops
 * (UC13), branches/JMP/JSR/TRAP (UC14), MOVEM/Scc/DBcc/MOVE SR-CCR
 * (UC14A), TAS/NBCD/CHK/ABCD (UC14B), and every other dispatch group
 * (0x0/0x5/0x6/0x8/0x9/0xB/0xD/0xE) remain untagged/MISSING here - they
 * are picked up when UC12/13/14/14A/14B are migrated to this same
 * DISASM tag space (see CLAUDE.md R24.2 - one module's tags can span
 * several use_case_NN.c files, same precedent as EDIT_HEX/09+10).
 *
 * TEST MATRIX - UC11:
 *   [N] Nominal    : 87 tests - MOVE reg-reg(8), MOVE EA modes(27),
 *                               MOVEA+invalid(5), MOVEQ(6), LEA(17),
 *                               CLR(10), SWAP(6), PEA(9), EXG(10),
 *                               EA indexed d8(An,Xn)(9), disasm_range
 *                               mixed(6), UC1 regression(4)
 *   [R] Robustness : 16 tests - NULL params, short buffer, unknown
 *                               opcodes (0x0000/0xFFFF), zero-length
 *                               range, invalid src/dst EA (mode7 reg5)
 *   [S] Skipped    :  0 tests - all headless
 *
 * Code Coverage: disassemble.c [DISASM]1,2 (disasm_range, re-cited from
 * use_case_01.c), 3-19 (disasm_one dispatch, partial - only branches
 * this UC reaches), 20-24 (shared helpers), 25-40 (disasm_fmt_ea, all
 * EA modes; 40 is rationale), 41-50 (disasm_move/moveq/unary_ea),
 * 51-62 (disasm_misc4: CLR/LEA/SWAP/PEA only; 62 left MISSING, see
 * header note above), 63-67 (disasm_exg + groupC EXG dispatch).
 *
 * Traceability:
 *   INT-DIS-003..043 -> TC-DIS-007..139 -> REQ-DIS-005..006,
 *   REQ-DIS-010..014 -> UFR-HEX-005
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
static void uc11_disasm_1w(disasm_result_t *ptOut, st_u8_t b0, st_u8_t b1)
{
    st_u8_t aBuf[2];

    aBuf[0] = b0;
    aBuf[1] = b1;
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 2, 0x1000, ptOut);
}

/* ------------------------------------------------------------------
 * Group 1: MOVE register-to-register (all 3 sizes)
 * ------------------------------------------------------------------ */

/*
 * uc11_test_move_reg_reg() - MOVE.B/W/L Dn,Dn all use the correct
 * mnemonic and source/destination register names.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]41. STEP: decode size bits + src/dst mode+reg fields --
 *   -- [DISASM]25. DISPATCH BRANCH: mode 0 -> Dn --
 *   -- [DISASM]45. DISPATCH BRANCH: dst mode1 -> MOVEA, else MOVE --
 *   -- [DISASM]46. RESULT: assemble "src,dst" operands, format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_move_reg_reg(void)
{
    disasm_result_t tR;

    printf("\n--- Group 1: MOVE register-to-register [N] ---\n");

    /* -- [DISASM]41. STEP: decode size bits + src/dst mode+reg fields -- */
    /* -- [DISASM]25. DISPATCH BRANCH: mode 0 -> Dn -- */
    /* -- [DISASM]45. DISPATCH BRANCH: dst mode1 -> MOVEA, else MOVE -- */
    /* -- [DISASM]46. RESULT: assemble "src,dst" operands, format line -- */
    /* INTENT[INT-DIS-003 -> TC-DIS-007...014 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * MOVE Dn,Dn for all three sizes uses the correct mnemonic and
     * source/destination register names. */
    uc11_disasm_1w(&tR, 0x12, 0x00);
    UC_TEST("[N] (TC-DIS-007) MOVE.B D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.B") == 0);
    UC_TEST("[N] (TC-DIS-008) MOVE.B D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc11_disasm_1w(&tR, 0x32, 0x00);
    UC_TEST("[N] (TC-DIS-009) MOVE.W D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);
    UC_TEST("[N] (TC-DIS-010) MOVE.W D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc11_disasm_1w(&tR, 0x22, 0x00);
    UC_TEST("[N] (TC-DIS-011) MOVE.L D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.L") == 0);
    UC_TEST("[N] (TC-DIS-012) MOVE.L D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc11_disasm_1w(&tR, 0x3C, 0x07);
    UC_TEST("[N] (TC-DIS-013) MOVE.W D7,D6 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);
    UC_TEST("[N] (TC-DIS-014) MOVE.W D7,D6 operands",
            strcmp(tR.szOperands, "D7,D6") == 0);
}

/* ------------------------------------------------------------------
 * Group 2: MOVE source addressing modes
 * ------------------------------------------------------------------ */

/*
 * uc11_test_move_ea_modes() - every source EA mode produces the
 * correct DEVPAC3 syntax; word counts match the extension words
 * consumed. Each addressing mode is its own scenario/INTENT since
 * each one exercises a distinct disasm_fmt_ea() DISPATCH BRANCH tag.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) --
 *   -- [DISASM]28. DISPATCH BRANCH: mode 3 -> (An)+ --
 *   -- [DISASM]29. DISPATCH BRANCH: mode 4 -> -(An) --
 *   -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
 *      bytes remain --
 *   -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
 *      if bit15 set --
 *   -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext words);
 *      -1 if <4 bytes remain --
 *   -- [DISASM]36. DISPATCH BRANCH: mode7 reg4 iSz=0 -> #imm byte;
 *      -1 if <2 bytes remain --
 *   -- [DISASM]37. DISPATCH BRANCH: mode7 reg4 iSz=1 -> #imm word;
 *      -1 if <2 bytes remain --
 *   -- [DISASM]38. DISPATCH BRANCH: mode7 reg4 iSz=2 -> #imm long
 *      (2 ext words) --
 *   -- [DISASM]43. STEP: format source EA; DC.W fallback if invalid --
 *   -- [DISASM]44. STEP: format dst EA (past src's ext words); DC.W
 *      fallback if invalid --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_move_ea_modes(void)
{
    disasm_result_t tR;

    printf("\n--- Group 2: MOVE source EA modes [N] ---\n");

    /* -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) -- */
    /* -- [DISASM]43. STEP: format source EA; DC.W fallback if invalid -- */
    /* -- [DISASM]44. STEP: format dst EA (past src's ext words); DC.W
     * fallback if invalid -- */
    /* INTENT[INT-DIS-004 -> TC-DIS-015,016 -> REQ-DIS-010,011 ->
     *        UFR-HEX-005]:
     * mode 2 (An) source produces "(An),Dn" syntax with 0 extension
     * words. */
    uc11_disasm_1w(&tR, 0x30, 0x10); /* MOVE.W (A0),D0 */
    UC_TEST("[N] (TC-DIS-015) MOVE.W (A0),D0 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);
    UC_TEST("[N] (TC-DIS-016) MOVE.W (A0),D0 operands",
            strcmp(tR.szOperands, "(A0),D0") == 0);

    /* -- [DISASM]28. DISPATCH BRANCH: mode 3 -> (An)+ -- */
    /* INTENT[INT-DIS-005 -> TC-DIS-017,018 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode 3 (An)+ source produces "(An)+,Dn" syntax. */
    uc11_disasm_1w(&tR, 0x30, 0x18); /* MOVE.W (A0)+,D0 */
    UC_TEST("[N] (TC-DIS-017) MOVE.W (A0)+,D0 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);
    UC_TEST("[N] (TC-DIS-018) MOVE.W (A0)+,D0 operands",
            strcmp(tR.szOperands, "(A0)+,D0") == 0);

    /* -- [DISASM]29. DISPATCH BRANCH: mode 4 -> -(An) -- */
    /* INTENT[INT-DIS-006 -> TC-DIS-019,020 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode 4 -(An) source produces "-(An),Dn" syntax. */
    uc11_disasm_1w(&tR, 0x30, 0x20); /* MOVE.W -(A0),D0 */
    UC_TEST("[N] (TC-DIS-019) MOVE.W -(A0),D0 mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);
    UC_TEST("[N] (TC-DIS-020) MOVE.W -(A0),D0 operands",
            strcmp(tR.szOperands, "-(A0),D0") == 0);

    /* -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
     * bytes remain -- */
    /* INTENT[INT-DIS-007 -> TC-DIS-021...023 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode 5 d16(An) source consumes 1 extension word and produces
     * "$disp(An),Dn" syntax. */
    {
        static const st_u8_t aBuf[4] = { 0x30, 0x28, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-021) MOVE.W d(A0),D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-022) MOVE.W d(A0),D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-023) MOVE.W d(A0),D0 operands",
                strcmp(tR.szOperands, "$10(A0),D0") == 0);
    }

    /* -- [DISASM]37. DISPATCH BRANCH: mode7 reg4 iSz=1 -> #imm word;
     * -1 if <2 bytes remain -- */
    /* INTENT[INT-DIS-008 -> TC-DIS-024...026 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode7/reg4 with a word-size destination reads a #imm word
     * extension. */
    {
        static const st_u8_t aBuf[4] = { 0x30, 0x3C, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-024) MOVE.W #imm,D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-025) MOVE.W #imm,D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-026) MOVE.W #imm,D0 operands",
                strcmp(tR.szOperands, "#$1234,D0") == 0);
    }

    /* -- [DISASM]38. DISPATCH BRANCH: mode7 reg4 iSz=2 -> #imm long
     * (2 ext words) -- */
    /* INTENT[INT-DIS-009 -> TC-DIS-027...029 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode7/reg4 with a long-size destination reads a #imm long
     * (2 extension words). */
    {
        static const st_u8_t aBuf[6] =
            { 0x20, 0x3C, 0x12, 0x34, 0x56, 0x78 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-027) MOVE.L #imm32,D0 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-028) MOVE.L #imm32,D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.L") == 0);
        UC_TEST("[N] (TC-DIS-029) MOVE.L #imm32,D0 operands",
                strcmp(tR.szOperands, "#$12345678,D0") == 0);
    }

    /* -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
     * if bit15 set -- */
    /* INTENT[INT-DIS-010 -> TC-DIS-030...032 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode7/reg0 abs.W sign-extends a bit15-set word to a full
     * 32-bit $FFFFxxxx address (DEVPAC3 rejects $FFxxxx.W). */
    {
        /* MOVE.W $8200.W,D0 - abs.W sign-extends to $FFFF8200 */
        static const st_u8_t aBuf[4] = { 0x30, 0x38, 0x82, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-030) MOVE.W abs.W,D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-031) MOVE.W abs.W,D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-032) MOVE.W abs.W,D0 operands",
                strcmp(tR.szOperands, "$FFFF8200.W,D0") == 0);
    }

    /* -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext
     * words); -1 if <4 bytes remain -- */
    /* INTENT[INT-DIS-011 -> TC-DIS-033...035 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode7/reg1 abs.L reads 2 extension words for a full 32-bit
     * address. */
    {
        static const st_u8_t aBuf[6] =
            { 0x20, 0x39, 0x12, 0x34, 0x56, 0x78 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-033) MOVE.L abs.L,D0 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-034) MOVE.L abs.L,D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.L") == 0);
        UC_TEST("[N] (TC-DIS-035) MOVE.L abs.L,D0 operands",
                strcmp(tR.szOperands, "$12345678,D0") == 0);
    }

    /* -- [DISASM]36. DISPATCH BRANCH: mode7 reg4 iSz=0 -> #imm byte;
     * -1 if <2 bytes remain -- */
    /* INTENT[INT-DIS-012 -> TC-DIS-036...038 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * mode7/reg4 with a byte-size destination reads a #imm word
     * extension but only the low byte is significant. */
    {
        /* MOVE.B #$42,D0 = 0x103C + ext 0x0042 (only low byte used) */
        static const st_u8_t aBuf[4] = { 0x10, 0x3C, 0x00, 0x42 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-036) MOVE.B #imm,D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-037) MOVE.B #imm,D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.B") == 0);
        UC_TEST("[N] (TC-DIS-038) MOVE.B #imm,D0 operands",
                strcmp(tR.szOperands, "#$42,D0") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 3: MOVEA
 * ------------------------------------------------------------------ */

/*
 * uc11_test_movea() - MOVE.W/L to An uses the MOVEA mnemonic;
 * MOVE.B to An is not a valid 68000 encoding.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]26. DISPATCH BRANCH: mode 1 -> An --
 *   -- [DISASM]45. DISPATCH BRANCH: dst mode1 -> MOVEA, else MOVE --
 *   -- [DISASM]42. GUARD: MOVE.B to An (dst mode1) invalid -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_movea(void)
{
    disasm_result_t tR;

    printf("\n--- Group 3: MOVEA [N] ---\n");

    /* -- [DISASM]26. DISPATCH BRANCH: mode 1 -> An -- */
    /* -- [DISASM]45. DISPATCH BRANCH: dst mode1 -> MOVEA, else MOVE -- */
    /* INTENT[INT-DIS-013 -> TC-DIS-039...042 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * MOVE.W/L to An uses the MOVEA mnemonic. */
    uc11_disasm_1w(&tR, 0x30, 0x40); /* MOVEA.W D0,A0 */
    UC_TEST("[N] (TC-DIS-039) MOVEA.W D0,A0 mnemonic",
            strcmp(tR.szMnemonic, "MOVEA.W") == 0);
    UC_TEST("[N] (TC-DIS-040) MOVEA.W D0,A0 operands",
            strcmp(tR.szOperands, "D0,A0") == 0);

    uc11_disasm_1w(&tR, 0x22, 0x40); /* MOVEA.L D0,A1 */
    UC_TEST("[N] (TC-DIS-041) MOVEA.L D0,A1 mnemonic",
            strcmp(tR.szMnemonic, "MOVEA.L") == 0);
    UC_TEST("[N] (TC-DIS-042) MOVEA.L D0,A1 operands",
            strcmp(tR.szOperands, "D0,A1") == 0);

    /* -- [DISASM]42. GUARD: MOVE.B to An (dst mode1) invalid -> DC.W -- */
    /* INTENT[INT-DIS-014 -> TC-DIS-043 -> REQ-DIS-010 -> UFR-HEX-005]:
     * MOVE.B to An is not a valid 68000 instruction (MOVEA has no byte
     * form) -> DC.W. */
    uc11_disasm_1w(&tR, 0x10, 0x40); /* MOVE.B src,An - invalid */
    UC_TEST("[N] (TC-DIS-043) MOVE.B to An -> DC.W (invalid)",
            tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 4: MOVEQ
 * ------------------------------------------------------------------ */

/*
 * uc11_test_moveq() - MOVEQ sign-extends 8-bit data to 32 bits at
 * runtime; the disassembler shows signed decimal for negative values
 * and unsigned hex otherwise. Opcode bit8=1 is not a valid MOVEQ
 * encoding.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]47. STEP: decode destination Dn field, init result --
 *   -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ --
 *   -- [DISASM]48. DISPATCH BRANCH: negative byte -> signed decimal,
 *      else hex --
 *   -- [DISASM]14. DISPATCH BRANCH: group 0x7 bit8=1 -> not a valid
 *      MOVEQ encoding -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_moveq(void)
{
    disasm_result_t tR;

    printf("\n--- Group 4: MOVEQ [N] ---\n");

    /* -- [DISASM]47. STEP: decode destination Dn field, init result -- */
    /* -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ -- */
    /* INTENT[INT-DIS-015 -> TC-DIS-044,045 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * MOVEQ #$42,D0 uses the correct mnemonic and unsigned hex
     * operand. */
    uc11_disasm_1w(&tR, 0x70, 0x42); /* MOVEQ #$42,D0 */
    UC_TEST("[N] (TC-DIS-044) MOVEQ #$42,D0 mnemonic",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);
    UC_TEST("[N] (TC-DIS-045) MOVEQ #$42,D0 operands",
            strcmp(tR.szOperands, "#$42,D0") == 0);

    /* -- [DISASM]48. DISPATCH BRANCH: negative byte -> signed decimal,
     * else hex -- */
    /* ADAPTED: UC30B - sign-extends 0xFF to #-1 (signed dec for
     * negatives) */
    /* INTENT[INT-DIS-016 -> TC-DIS-046,047 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * MOVEQ sign-extends 8-bit data to 32 bits at runtime; the
     * disassembler shows the value as signed decimal when negative. */
    uc11_disasm_1w(&tR, 0x7E, 0xFF); /* MOVEQ #$FF,D7 */
    UC_TEST("[N] (TC-DIS-046) MOVEQ #$FF,D7 mnemonic ADAPTED(UC30B)",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);
    UC_TEST("[N] (TC-DIS-047) MOVEQ #$FF,D7 operands ADAPTED(UC30B)",
            strcmp(tR.szOperands, "#-1,D7") == 0);

    /* -- [DISASM]48. DISPATCH BRANCH: negative byte -> signed decimal,
     * else hex -- */
    /* INTENT[INT-DIS-017 -> TC-DIS-048,049 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * MOVEQ #0,D3 uses unsigned hex notation for a zero value. */
    uc11_disasm_1w(&tR, 0x76, 0x00); /* MOVEQ #0,D3 */
    UC_TEST("[N] (TC-DIS-048) MOVEQ #0,D3 mnemonic",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);
    UC_TEST("[N] (TC-DIS-049) MOVEQ #0,D3 operands",
            strcmp(tR.szOperands, "#$00,D3") == 0);

    /* -- [DISASM]14. DISPATCH BRANCH: group 0x7 bit8=1 -> not a valid
     * MOVEQ encoding -> DC.W -- */
    /* INTENT[INT-DIS-018 -> TC-DIS-050 -> REQ-DIS-010 -> UFR-HEX-005]:
     * opcode 0x7100 (bit8=1) is not a valid MOVEQ encoding -> DC.W. */
    uc11_disasm_1w(&tR, 0x71, 0x00); /* bit8=1 -> not MOVEQ */
    UC_TEST("[N] (TC-DIS-050) 0x7100 bit8=1 -> not MOVEQ -> DC.W",
            tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 5: LEA
 * ------------------------------------------------------------------ */

/*
 * uc11_test_lea() - LEA uses control-addressing source modes only;
 * destination is always An. Covers every control-addressing EA mode,
 * including d8(PC,Xn) which no other UC11 scenario exercises.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]54. DISPATCH BRANCH: LEA pattern; DC.W if source EA
 *      is invalid --
 *   -- [DISASM]55. RESULT: assemble "EA,An" operands, format line --
 *   -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) --
 *   -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
 *      if bit15 set --
 *   -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext words);
 *      -1 if <4 bytes remain --
 *   -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
 *      bytes remain --
 *   -- [DISASM]34. DISPATCH BRANCH: mode7 reg2 -> d16(PC), resolved to
 *      absolute target --
 *   -- [DISASM]35. DISPATCH BRANCH: mode7 reg3 -> d8(PC,Xn), resolved
 *      to absolute target --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_lea(void)
{
    disasm_result_t tR;

    printf("\n--- Group 5: LEA [N] ---\n");

    /* -- [DISASM]54. DISPATCH BRANCH: LEA pattern; DC.W if source EA
     * is invalid -- */
    /* -- [DISASM]55. RESULT: assemble "EA,An" operands, format line -- */
    /* -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) -- */
    /* -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
     * if bit15 set -- */
    /* -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext
     * words); -1 if <4 bytes remain -- */
    /* -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
     * bytes remain -- */
    /* INTENT[INT-DIS-019 -> TC-DIS-051...061 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * LEA with control-addressing source (An)/(abs.W)/(abs.L)/d16(An);
     * destination is always An. */
    uc11_disasm_1w(&tR, 0x43, 0xD0); /* LEA (A0),A1 */
    UC_TEST("[N] (TC-DIS-051) LEA (A0),A1 mnemonic",
            strcmp(tR.szMnemonic, "LEA") == 0);
    UC_TEST("[N] (TC-DIS-052) LEA (A0),A1 operands",
            strcmp(tR.szOperands, "(A0),A1") == 0);

    {
        static const st_u8_t aBuf[4] = { 0x41, 0xF8, 0x82, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-053) LEA abs.W,A0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-054) LEA abs.W,A0 mnemonic",
                strcmp(tR.szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-055) LEA abs.W,A0 operands",
                strcmp(tR.szOperands, "$FFFF8200.W,A0") == 0);
    }

    {
        static const st_u8_t aBuf[6] =
            { 0x45, 0xF9, 0x12, 0x34, 0x56, 0x78 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-056) LEA abs.L,A2 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-057) LEA abs.L,A2 mnemonic",
                strcmp(tR.szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-058) LEA abs.L,A2 operands",
                strcmp(tR.szOperands, "$12345678,A2") == 0);
    }

    {
        /* LEA $10(A0),A3 = 0x47E8 + ext 0x0010 */
        static const st_u8_t aBuf[4] = { 0x47, 0xE8, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-059) LEA d(A0),A3 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-060) LEA d(A0),A3 mnemonic",
                strcmp(tR.szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-061) LEA d(A0),A3 operands",
                strcmp(tR.szOperands, "$10(A0),A3") == 0);
    }

    /* -- [DISASM]34. DISPATCH BRANCH: mode7 reg2 -> d16(PC), resolved
     * to absolute target -- */
    /* INTENT[INT-DIS-020 -> TC-DIS-062...064 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * LEA d16(PC) resolves to the absolute target address relative to
     * the extension word's own PC value. */
    {
        /* LEA d(PC),A4: opcode 0x49FA + ext 0x0010; PC for ext =
         * $1002, EA = $1002+$10 = $1012 */
        static const st_u8_t aBuf[4] = { 0x49, 0xFA, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-062) LEA d(PC),A4 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-063) LEA d(PC),A4 mnemonic",
                strcmp(tR.szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-064) LEA d(PC),A4 operands",
                strcmp(tR.szOperands, "$001012(PC),A4") == 0);
    }

    /* -- [DISASM]35. DISPATCH BRANCH: mode7 reg3 -> d8(PC,Xn), resolved
     * to absolute target -- */
    /* INTENT[INT-DIS-021 -> TC-DIS-065...067 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * LEA d8(PC,Xn) resolves to the absolute target address, index
     * register D0.W included in the operand text. */
    {
        /* LEA d(PC,D0.W),A5: opcode 0x4BFB (An=5, mode7 reg3) + ext
         * 0x0010 (Dn=D0, .W, disp=$10); PC for ext = $1002,
         * EA = $1002+$10 = $1012 */
        static const st_u8_t aBuf[4] = { 0x4B, 0xFB, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-065) LEA d(PC,Xn),A5 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-066) LEA d(PC,Xn),A5 mnemonic",
                strcmp(tR.szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-067) LEA d(PC,Xn),A5 operands",
                strcmp(tR.szOperands, "$001012(PC,D0.W),A5") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 6: CLR
 * ------------------------------------------------------------------ */

/*
 * uc11_test_clr() - CLR in all three sizes, delegated to the shared
 * disasm_unary_ea() helper; size field 3 does not mean CLR at all -
 * it decodes as MOVE.W CCR,<ea> instead (68010+ instruction reusing
 * this opcode slot).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]51. DISPATCH BRANCH: opcode matches CLR's group-4
 *      pattern (0x4200 mask) --
 *   -- [DISASM]53. RESULT: sz 0-2 -> genuine CLR, delegate to
 *      disasm_unary_ea() --
 *   -- [DISASM]49. STEP: format EA operand; DC.W fallback if invalid --
 *   -- [DISASM]50. RESULT: assemble "MNEM.sz EA", backfill extension
 *      words, format the final line --
 *   -- [DISASM]52. DISPATCH BRANCH: CLR sz==3 is not CLR - decodes as
 *      MOVE.W CCR,<ea> --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_clr(void)
{
    disasm_result_t tR;

    printf("\n--- Group 6: CLR [N] ---\n");

    /* -- [DISASM]51. DISPATCH BRANCH: opcode matches CLR's group-4
     * pattern (0x4200 mask) -- */
    /* -- [DISASM]53. RESULT: sz 0-2 -> genuine CLR, delegate to
     * disasm_unary_ea() -- */
    /* -- [DISASM]49. STEP: format EA operand; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]50. RESULT: assemble "MNEM.sz EA", backfill extension
     * words, format the final line -- */
    /* INTENT[INT-DIS-022 -> TC-DIS-068...075 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * CLR in all three sizes, delegated to the shared unary-EA
     * formatter. */
    uc11_disasm_1w(&tR, 0x42, 0x00); /* CLR.B D0 */
    UC_TEST("[N] (TC-DIS-068) CLR.B D0 mnemonic",
            strcmp(tR.szMnemonic, "CLR.B") == 0);
    UC_TEST("[N] (TC-DIS-069) CLR.B D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc11_disasm_1w(&tR, 0x42, 0x45); /* CLR.W D5 */
    UC_TEST("[N] (TC-DIS-070) CLR.W D5 mnemonic",
            strcmp(tR.szMnemonic, "CLR.W") == 0);
    UC_TEST("[N] (TC-DIS-071) CLR.W D5 operands",
            strcmp(tR.szOperands, "D5") == 0);

    uc11_disasm_1w(&tR, 0x42, 0x87); /* CLR.L D7 */
    UC_TEST("[N] (TC-DIS-072) CLR.L D7 mnemonic",
            strcmp(tR.szMnemonic, "CLR.L") == 0);
    UC_TEST("[N] (TC-DIS-073) CLR.L D7 operands",
            strcmp(tR.szOperands, "D7") == 0);

    uc11_disasm_1w(&tR, 0x42, 0x51); /* CLR.W (A1) */
    UC_TEST("[N] (TC-DIS-074) CLR.W (A1) mnemonic",
            strcmp(tR.szMnemonic, "CLR.W") == 0);
    UC_TEST("[N] (TC-DIS-075) CLR.W (A1) operands",
            strcmp(tR.szOperands, "(A1)") == 0);

    /* -- [DISASM]52. DISPATCH BRANCH: CLR sz==3 is not CLR - decodes
     * as MOVE.W CCR,<ea> -- */
    /* ADAPTED: UC14A - 0x42C0 (CLR group sz=3) now decodes as
     * MOVE.W CCR,<ea> */
    /* INTENT[INT-DIS-023 -> TC-DIS-076,077 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * CLR's size field 3 does not mean CLR - it decodes as
     * MOVE.W CCR,<ea> instead (68010+ instruction reusing this
     * opcode slot). */
    uc11_disasm_1w(&tR, 0x42, 0xC0);
    UC_TEST("[N] (TC-DIS-076) 0x42C0 = MOVE.W CCR,D0 bValid "
            "ADAPTED(UC14A)", tR.bValid == ST_TRUE);
    UC_TEST("[N] (TC-DIS-077) 0x42C0 = MOVE.W CCR,D0 mnemonic "
            "ADAPTED(UC14A)", strcmp(tR.szMnemonic, "MOVE.W") == 0);
}

/* ------------------------------------------------------------------
 * Group 7: SWAP
 * ------------------------------------------------------------------ */

/*
 * uc11_test_swap() - SWAP Dn operates on all 8 data registers.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]56. DISPATCH BRANCH: SWAP pattern (before PEA/EXT) --
 *   -- [DISASM]57. RESULT: assemble "SWAP Dn", format the line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_swap(void)
{
    disasm_result_t tR;

    printf("\n--- Group 7: SWAP [N] ---\n");

    /* -- [DISASM]56. DISPATCH BRANCH: SWAP pattern (before PEA/EXT) -- */
    /* -- [DISASM]57. RESULT: assemble "SWAP Dn", format the line -- */
    /* INTENT[INT-DIS-024 -> TC-DIS-078...083 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * SWAP Dn operates on all 8 data registers. */
    uc11_disasm_1w(&tR, 0x48, 0x40);
    UC_TEST("[N] (TC-DIS-078) SWAP D0 mnemonic",
            strcmp(tR.szMnemonic, "SWAP") == 0);
    UC_TEST("[N] (TC-DIS-079) SWAP D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc11_disasm_1w(&tR, 0x48, 0x43);
    UC_TEST("[N] (TC-DIS-080) SWAP D3 mnemonic",
            strcmp(tR.szMnemonic, "SWAP") == 0);
    UC_TEST("[N] (TC-DIS-081) SWAP D3 operands",
            strcmp(tR.szOperands, "D3") == 0);

    uc11_disasm_1w(&tR, 0x48, 0x47);
    UC_TEST("[N] (TC-DIS-082) SWAP D7 mnemonic",
            strcmp(tR.szMnemonic, "SWAP") == 0);
    UC_TEST("[N] (TC-DIS-083) SWAP D7 operands",
            strcmp(tR.szOperands, "D7") == 0);
}

/* ------------------------------------------------------------------
 * Group 8: PEA
 * ------------------------------------------------------------------ */

/*
 * uc11_test_pea() - PEA with control addressing modes; Dn source is
 * claimed by SWAP's narrower pattern first (0x4840-0x4847), so PEA's
 * own reject guard is only reachable via An/(An)+/-(An)/#imm - and via
 * a truncated buffer on an otherwise-valid control-addressing mode.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]58. DISPATCH BRANCH: PEA pattern (after SWAP/EXT) --
 *   -- [DISASM]61. RESULT: assemble "PEA EA", format the line --
 *   -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) --
 *   -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
 *      if bit15 set --
 *   -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext
 *      words); -1 if <4 bytes remain --
 *   -- [DISASM]56. DISPATCH BRANCH: SWAP pattern (before PEA/EXT) --
 *   -- [DISASM]59. GUARD: PEA needs control addressing - reject
 *      Dn/An/(An)+/-(An)/#imm -> DC.W --
 *   -- [DISASM]60. GUARD: EA formatter reports invalid/truncated
 *      encoding -> DC.W --
 *   -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
 *      bytes remain --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_pea(void)
{
    disasm_result_t tR;

    printf("\n--- Group 8: PEA [N] ---\n");

    /* -- [DISASM]58. DISPATCH BRANCH: PEA pattern (after SWAP/EXT) -- */
    /* -- [DISASM]61. RESULT: assemble "PEA EA", format the line -- */
    /* -- [DISASM]27. DISPATCH BRANCH: mode 2 -> (An) -- */
    /* INTENT[INT-DIS-025 -> TC-DIS-084...091 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * PEA with control addressing modes (An)/(abs.W)/(abs.L). */
    uc11_disasm_1w(&tR, 0x48, 0x50); /* PEA (A0) */
    UC_TEST("[N] (TC-DIS-084) PEA (A0) mnemonic",
            strcmp(tR.szMnemonic, "PEA") == 0);
    UC_TEST("[N] (TC-DIS-085) PEA (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    /* -- [DISASM]32. DISPATCH BRANCH: mode7 reg0 -> abs.W, sign-extends
     * if bit15 set -- */
    {
        static const st_u8_t aBuf[4] = { 0x48, 0x78, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-086) PEA abs.W wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-087) PEA abs.W mnemonic",
                strcmp(tR.szMnemonic, "PEA") == 0);
        UC_TEST("[N] (TC-DIS-088) PEA abs.W operands",
                strcmp(tR.szOperands, "$1234.W") == 0);
    }

    /* -- [DISASM]33. DISPATCH BRANCH: mode7 reg1 -> abs.L (2 ext
     * words); -1 if <4 bytes remain -- */
    {
        static const st_u8_t aBuf[6] =
            { 0x48, 0x79, 0x00, 0x00, 0x10, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-089) PEA abs.L wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-090) PEA abs.L mnemonic",
                strcmp(tR.szMnemonic, "PEA") == 0);
        UC_TEST("[N] (TC-DIS-091) PEA abs.L operands",
                strcmp(tR.szOperands, "$00001000") == 0);
    }

    /* -- [DISASM]56. DISPATCH BRANCH: SWAP pattern (before PEA/EXT) -- */
    /* INTENT[INT-DIS-026 -> TC-DIS-092 -> REQ-DIS-010 -> UFR-HEX-005]:
     * PEA's own encoding for an EA mode-0 (Dn) source is bit-identical
     * to SWAP's pattern (0x4840-0x4847) - SWAP is checked first, so
     * this combination always decodes as SWAP, never as PEA. */
    uc11_disasm_1w(&tR, 0x48, 0x40); /* 0x4840: SWAP D0, not PEA */
    UC_TEST("[N] (TC-DIS-092) 0x4840 -> SWAP D0 (not PEA)",
            strcmp(tR.szMnemonic, "SWAP") == 0);

    /* -- [DISASM]59. GUARD: PEA needs control addressing - reject
     * Dn/An/(An)+/-(An)/#imm -> DC.W -- */
    /* INTENT[INT-DIS-027 -> TC-DIS-093 -> REQ-DIS-014 -> UFR-HEX-005]:
     * PEA An (mode 1, not claimed by SWAP) is rejected -> DC.W. */
    uc11_disasm_1w(&tR, 0x48, 0x48); /* PEA A0 - invalid (mode1/An) */
    UC_TEST("[R] (TC-DIS-093) PEA A0 (An) -> DC.W (invalid)",
            tR.bValid == ST_FALSE);

    /* -- [DISASM]60. GUARD: EA formatter reports invalid/truncated
     * encoding -> DC.W -- */
    /* -- [DISASM]30. DISPATCH BRANCH: mode 5 -> d16(An); -1 if <2 ext
     * bytes remain -- */
    /* INTENT[INT-DIS-028 -> TC-DIS-094 -> REQ-DIS-014 -> UFR-HEX-005]:
     * PEA d16(A0) (mode5, otherwise valid control addressing) with the
     * extension word truncated away -> DC.W via the EA formatter's own
     * short-buffer guard. */
    {
        static const st_u8_t aBuf[2] = { 0x48, 0x68 }; /* PEA d16(A0) */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-094) PEA d16(A0) truncated -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 9: EXG
 * ------------------------------------------------------------------ */

/*
 * uc11_test_exg() - three EXG modes (Dx,Dy / Ax,Ay / Dx,Ay), none
 * with extension words; dispatched from disasm_groupC() (opcode
 * group 0xC), which also owns MULS/MULU/ABCD/AND (out of scope here).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]67. DISPATCH BRANCH: opcode matches an EXG pattern ->
 *      delegate to disasm_exg() --
 *   -- [DISASM]16. DISPATCH BRANCH: group 0xC -> disasm_groupC()
 *      (EXG/MULS/MULU/ABCD/AND) --
 *   -- [DISASM]63. STEP: decode Rx/Ry register fields, init result --
 *   -- [DISASM]64. DISPATCH BRANCH: Dx,Dy pattern (0xC140) --
 *   -- [DISASM]65. DISPATCH BRANCH: Ax,Ay pattern - DEVPAC3 swaps
 *      order, first An is iRy not iRx --
 *   -- [DISASM]66. DISPATCH BRANCH: Dx,Ay pattern (else, 0xC188) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_exg(void)
{
    disasm_result_t tR;

    printf("\n--- Group 9: EXG [N] ---\n");

    /* -- [DISASM]67. DISPATCH BRANCH: opcode matches an EXG pattern ->
     * delegate to disasm_exg() -- */
    /* -- [DISASM]16. DISPATCH BRANCH: group 0xC -> disasm_groupC()
     * (EXG/MULS/MULU/ABCD/AND) -- */
    /* -- [DISASM]63. STEP: decode Rx/Ry register fields, init result -- */
    /* -- [DISASM]64. DISPATCH BRANCH: Dx,Dy pattern (0xC140) -- */
    /* INTENT[INT-DIS-029 -> TC-DIS-095...098 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * EXG Dx,Dy - no extension words, dispatched via opcode group
     * 0xC. */
    uc11_disasm_1w(&tR, 0xC1, 0x41); /* EXG D0,D1 */
    UC_TEST("[N] (TC-DIS-095) EXG D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "EXG") == 0);
    UC_TEST("[N] (TC-DIS-096) EXG D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc11_disasm_1w(&tR, 0xC7, 0x47); /* EXG D3,D7 */
    UC_TEST("[N] (TC-DIS-097) EXG D3,D7 mnemonic",
            strcmp(tR.szMnemonic, "EXG") == 0);
    UC_TEST("[N] (TC-DIS-098) EXG D3,D7 operands",
            strcmp(tR.szOperands, "D3,D7") == 0);

    /* -- [DISASM]65. DISPATCH BRANCH: Ax,Ay pattern - DEVPAC3 swaps
     * order, first An is iRy not iRx -- */
    /* ADAPTED:UC15A - DEVPAC3 puts first source operand in bits2-0
     * (iRy), so disassembler outputs A{iRy},A{iRx} = A1,A0 */
    /* INTENT[INT-DIS-030 -> TC-DIS-099...102 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * EXG Ax,Ay swaps operand order per DEVPAC3 convention. */
    uc11_disasm_1w(&tR, 0xC1, 0x49); /* EXG A0,A1 -> "A1,A0" */
    UC_TEST("[N] (TC-DIS-099) EXG A1,A0 mnemonic ADAPTED(UC15A)",
            strcmp(tR.szMnemonic, "EXG") == 0);
    UC_TEST("[N] (TC-DIS-100) EXG A1,A0 operands ADAPTED(UC15A)",
            strcmp(tR.szOperands, "A1,A0") == 0);

    uc11_disasm_1w(&tR, 0xC7, 0x4D); /* EXG A3,A5 -> "A5,A3" */
    UC_TEST("[N] (TC-DIS-101) EXG A5,A3 mnemonic ADAPTED(UC15A)",
            strcmp(tR.szMnemonic, "EXG") == 0);
    UC_TEST("[N] (TC-DIS-102) EXG A5,A3 operands ADAPTED(UC15A)",
            strcmp(tR.szOperands, "A5,A3") == 0);

    /* -- [DISASM]66. DISPATCH BRANCH: Dx,Ay pattern (else, 0xC188) -- */
    /* INTENT[INT-DIS-031 -> TC-DIS-103,104 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * EXG Dx,Ay is the fallback (else) branch. */
    uc11_disasm_1w(&tR, 0xC1, 0x89); /* EXG D0,A1 */
    UC_TEST("[N] (TC-DIS-103) EXG D0,A1 mnemonic",
            strcmp(tR.szMnemonic, "EXG") == 0);
    UC_TEST("[N] (TC-DIS-104) EXG D0,A1 operands",
            strcmp(tR.szOperands, "D0,A1") == 0);
}

/* ------------------------------------------------------------------
 * Group 10: EA indexed d8(An,Xn) modes
 * ------------------------------------------------------------------ */

/*
 * uc11_test_ea_indexed() - the brief extension word format for
 * d8(An,Xn) correctly decodes the index register, its size, and the
 * signed 8-bit displacement (both positive and negative).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]31. DISPATCH BRANCH: mode 6 -> d8(An,Xn) brief ext
 *      word; -1 if <2 ext bytes remain --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_ea_indexed(void)
{
    disasm_result_t tR;

    printf("\n--- Group 10: EA indexed modes [N] ---\n");

    /* -- [DISASM]31. DISPATCH BRANCH: mode 6 -> d8(An,Xn) brief ext
     * word; -1 if <2 ext bytes remain -- */
    /* INTENT[INT-DIS-032 -> TC-DIS-105...113 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * brief extension word format for d8(An,Xn): register, size,
     * displacement correctly decoded. */
    {
        /* MOVE.W $5(A0,D1.W),D0: opcode 0x3030, ext 0x1005 */
        static const st_u8_t aBuf[4] = { 0x30, 0x30, 0x10, 0x05 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-105) MOVE.W d8(A0,D1.W),D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-106) MOVE.W d8(A0,D1.W),D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-107) MOVE.W d8(A0,D1.W),D0 operands",
                strcmp(tR.szOperands, "$5(A0,D1.W),D0") == 0);
    }

    {
        /* MOVE.W $0(A0,A1.L),D0: opcode 0x3030, ext 0x9800 */
        static const st_u8_t aBuf[4] = { 0x30, 0x30, 0x98, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-108) MOVE.W $0(A0,A1.L),D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-109) MOVE.W $0(A0,A1.L),D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-110) MOVE.W $0(A0,A1.L),D0 operands",
                strcmp(tR.szOperands, "$0(A0,A1.L),D0") == 0);
    }

    {
        /* MOVE.W -$8(A2,D3.W),D0: opcode 0x3032, ext 0x30F8 */
        static const st_u8_t aBuf[4] = { 0x30, 0x32, 0x30, 0xF8 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-111) MOVE.W -$8(A2,D3.W),D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-112) MOVE.W -$8(A2,D3.W),D0 mnemonic",
                strcmp(tR.szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-113) MOVE.W -$8(A2,D3.W),D0 operands",
                strcmp(tR.szOperands, "-$8(A2,D3.W),D0") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 11: disasm_range with mixed instructions
 * ------------------------------------------------------------------ */

/*
 * uc11_test_range_mixed() - disasm_range() decodes a sequence of
 * different instruction types; word counts accumulate correctly
 * across multi-word instructions.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]1. Reject any NULL pointer in parameter with ST_ERROR --
 *   -- [DISASM]2. Disassemble each instruction until end of buffer --
 *   -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ --
 *   -- [DISASM]8. DISPATCH BRANCH: group 0x4 -> disasm_misc4() --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_range_mixed(void)
{
    st_error_t eRet;

    printf("\n--- Group 11: disasm_range mixed [N] ---\n");

    /* -- [DISASM]1. Reject any NULL pointer in parameter with
     * ST_ERROR -- */
    /* -- [DISASM]2. Disassemble each instruction until end of
     * buffer -- */
    /* -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ -- */
    /* -- [DISASM]8. DISPATCH BRANCH: group 0x4 -> disasm_misc4() -- */
    /* INTENT[INT-DIS-033 -> TC-DIS-114...119 -> REQ-DIS-006 ->
     *        UFR-HEX-005]:
     * disasm_range decodes a sequence of different instruction types;
     * word counts accumulate correctly across multi-word
     * instructions. */
    {
        /* MOVEQ #$42,D0 (1 word) + LEA abs.W,A0 (2 words) = 3 words */
        static const st_u8_t aSeq[6] =
        {
            0x70, 0x42,               /* MOVEQ #$42,D0 */
            0x41, 0xF8, 0x10, 0x00    /* LEA $1000.W,A0 */
        };
        disasm_result_t aR[4];
        size_t uiN = 0;

        memset(aR, 0, sizeof(aR));
        eRet = disasm_range(aSeq, 6, 0x2000, aR, 4, &uiN);

        UC_TEST("[N] (TC-DIS-114) range mixed -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[N] (TC-DIS-115) range mixed -> 2 lines", uiN == 2);
        UC_TEST("[N] (TC-DIS-116) range line0 = MOVEQ",
                strcmp(aR[0].szMnemonic, "MOVEQ") == 0);
        UC_TEST("[N] (TC-DIS-117) range line1 = LEA",
                strcmp(aR[1].szMnemonic, "LEA") == 0);
        UC_TEST("[N] (TC-DIS-118) range line1 wordCount = 2",
                aR[1].iWordCount == 2);
        UC_TEST("[N] (TC-DIS-119) range line1 addr = $2002",
                aR[1].uiAddr == 0x2002);
    }
}

/* ------------------------------------------------------------------
 * Group 12: Robustness
 * ------------------------------------------------------------------ */

/*
 * uc11_test_robustness() - NULL and boundary conditions handled
 * without crash; unknown/unassigned opcodes and invalid EA encodings
 * (mode7 reg5/6/7) fall back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR --
 *   -- [DISASM]4. STEP: buffer <2 bytes -> emit "???" DC.W placeholder,
 *      no dispatch --
 *   -- [DISASM]1. Reject any NULL pointer in parameter with ST_ERROR --
 *   -- [DISASM]6. DISPATCH BRANCH: group 0x0 -> disasm_group0() --
 *   -- [DISASM]19. DISPATCH BRANCH: group 0xA/0xF, no 68000 instruction
 *      assigned -> DC.W --
 *   -- [DISASM]2. Disassemble each instruction until end of buffer --
 *   -- [DISASM]39. DISPATCH BRANCH: mode7 reg5/6/7 -> undefined EA
 *      encoding -> -1 --
 *   -- [DISASM]43. STEP: format source EA; DC.W fallback if invalid --
 *   -- [DISASM]44. STEP: format dst EA (past src's ext words); DC.W
 *      fallback if invalid --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_robustness(void)
{
    disasm_result_t tR;
    st_error_t      eRet;
    size_t          uiLines;

    printf("\n--- Group 12: Robustness [R] ---\n");

    /* -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR -- */
    /* INTENT[INT-DIS-034 -> TC-DIS-120,121 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * disasm_one() rejects NULL pBuf/ptResult with ST_ERROR. */
    eRet = disasm_one(NULL, 4, 0x1000, &tR);
    UC_TEST("[R] (TC-DIS-120) disasm_one(NULL buf) -> ST_ERROR",
            eRet == ST_ERROR);

    memset(&tR, 0, sizeof(tR));
    eRet = disasm_one((const st_u8_t *)"\x70\x42", 4, 0x1000, NULL);
    UC_TEST("[R] (TC-DIS-121) disasm_one(NULL result) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [DISASM]4. STEP: buffer <2 bytes -> emit "???" DC.W
     * placeholder, no dispatch -- */
    /* INTENT[INT-DIS-035 -> TC-DIS-122,123 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * a 1-byte buffer (shorter than one opcode word) still returns
     * ST_NO_ERROR with wordCount 1. */
    {
        static const st_u8_t aBuf[1] = { 0x70 };
        memset(&tR, 0, sizeof(tR));
        eRet = disasm_one(aBuf, 1, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-122) 1-byte buffer -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[R] (TC-DIS-123) 1-byte buffer -> wordCount == 1",
                tR.iWordCount == 1);
    }

    /* -- [DISASM]1. Reject any NULL pointer in parameter with
     * ST_ERROR -- */
    /* INTENT[INT-DIS-036 -> TC-DIS-124...126 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * disasm_range() rejects every NULL parameter with ST_ERROR. */
    uiLines = 0;
    eRet = disasm_range(NULL, 4, 0x1000, &tR, 1, &uiLines);
    UC_TEST("[R] (TC-DIS-124) range(NULL buf) -> ST_ERROR",
            eRet == ST_ERROR);

    {
        static const st_u8_t aBuf[2] = { 0x70, 0x42 };
        eRet = disasm_range(aBuf, 2, 0x1000, NULL, 1, &uiLines);
        UC_TEST("[R] (TC-DIS-125) range(NULL results) -> ST_ERROR",
                eRet == ST_ERROR);
    }

    {
        static const st_u8_t aBuf[2] = { 0x70, 0x42 };
        eRet = disasm_range(aBuf, 2, 0x1000, &tR, 1, NULL);
        UC_TEST("[R] (TC-DIS-126) range(NULL puiLines) -> ST_ERROR",
                eRet == ST_ERROR);
    }

    /* -- [DISASM]6. DISPATCH BRANCH: group 0x0 -> disasm_group0() -- */
    /* INTENT[INT-DIS-037 -> TC-DIS-127,128 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * opcode 0x0000 reaches disasm_one()'s dispatch to
     * disasm_group0() (UC12 scope, untagged here) which currently
     * falls back to DC.W. */
    uc11_disasm_1w(&tR, 0x00, 0x00); /* group 0x0 dispatch */
    UC_TEST("[R] (TC-DIS-127) unknown opcode 0x0000 -> DC.W bValid",
            tR.bValid == ST_FALSE);
    UC_TEST("[R] (TC-DIS-128) unknown opcode 0x0000 -> DC.W mnemonic",
            strcmp(tR.szMnemonic, "DC.W") == 0);

    /* -- [DISASM]19. DISPATCH BRANCH: group 0xA/0xF, no 68000
     * instruction assigned -> DC.W -- */
    /* INTENT[INT-DIS-038 -> TC-DIS-129 -> REQ-DIS-005 -> UFR-HEX-005]:
     * opcode 0xFFFF reaches disasm_one()'s own top-level default
     * branch -> DC.W. */
    uc11_disasm_1w(&tR, 0xFF, 0xFF);
    UC_TEST("[R] (TC-DIS-129) unknown opcode 0xFFFF -> DC.W",
            tR.bValid == ST_FALSE);

    /* -- [DISASM]2. Disassemble each instruction until end of
     * buffer -- */
    /* INTENT[INT-DIS-039 -> TC-DIS-130,131 -> REQ-DIS-006 ->
     *        UFR-HEX-005]:
     * a zero-length buffer produces zero decoded lines. */
    {
        static const st_u8_t aBuf[2] = { 0x70, 0x42 };
        disasm_result_t aR[4];
        uiLines = 99;
        eRet = disasm_range(aBuf, 0, 0x1000, aR, 4, &uiLines);
        UC_TEST("[R] (TC-DIS-130) range(len=0) -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[R] (TC-DIS-131) range(len=0) -> 0 lines",
                uiLines == 0);
    }

    /* -- [DISASM]39. DISPATCH BRANCH: mode7 reg5/6/7 -> undefined EA
     * encoding -> -1 -- */
    /* -- [DISASM]43. STEP: format source EA; DC.W fallback if
     * invalid -- */
    /* INTENT[INT-DIS-040 -> TC-DIS-132,133 -> REQ-DIS-014 ->
     *        UFR-HEX-005]:
     * a source EA using the reserved mode7/reg5 encoding is rejected
     * by disasm_fmt_ea() and propagates to a DC.W fallback in
     * disasm_move(). */
    {
        /* MOVE.W <mode7reg5>,D0 = 0x303D (reserved EA) */
        static const st_u8_t aBuf[2] = { 0x30, 0x3D };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-132) MOVE.W invalid src EA -> DC.W bValid",
                tR.bValid == ST_FALSE);
        UC_TEST("[R] (TC-DIS-133) MOVE.W invalid src EA -> DC.W "
                "mnemonic", strcmp(tR.szMnemonic, "DC.W") == 0);
    }

    /* -- [DISASM]44. STEP: format dst EA (past src's ext words); DC.W
     * fallback if invalid -- */
    /* INTENT[INT-DIS-041 -> TC-DIS-134,135 -> REQ-DIS-014 ->
     *        UFR-HEX-005]:
     * a destination EA using the reserved mode7/reg5 encoding is
     * rejected by disasm_fmt_ea() and propagates to a DC.W fallback
     * in disasm_move(). */
    {
        /* MOVE.W D0,<mode7reg5> = 0x3BC0 (reserved dst EA) */
        static const st_u8_t aBuf[2] = { 0x3B, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-134) MOVE.W invalid dst EA -> DC.W bValid",
                tR.bValid == ST_FALSE);
        UC_TEST("[R] (TC-DIS-135) MOVE.W invalid dst EA -> DC.W "
                "mnemonic", strcmp(tR.szMnemonic, "DC.W") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 13: UC1 regression - stub tests now produce real results
 * ------------------------------------------------------------------ */

/*
 * uc11_test_uc1_regression() - the hello.prg bytes 0x702A and 0x4E75
 * now decode correctly (TC-DIS-001, use_case_01.c, expects bValid =
 * ST_TRUE for MOVEQ and, since UC14, RTS instead of DC.W).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ --
 *   -- [DISASM]8. DISPATCH BRANCH: group 0x4 -> disasm_misc4() --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc11_test_uc1_regression(void)
{
    disasm_result_t tR;

    printf("\n--- Group 13: UC1 regression (stub -> real) [N] ---\n");

    /* -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ -- */
    /* INTENT[INT-DIS-042 -> TC-DIS-136,137 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * 0x702A now decodes as a real MOVEQ instead of the UC1 stub. */
    uc11_disasm_1w(&tR, 0x70, 0x2A);
    UC_TEST("[N] (TC-DIS-136) 0x702A = MOVEQ #$2A,D0 bValid",
            tR.bValid == ST_TRUE);
    UC_TEST("[N] (TC-DIS-137) 0x702A mnemonic = MOVEQ",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);

    /* -- [DISASM]8. DISPATCH BRANCH: group 0x4 -> disasm_misc4() -- */
    /* ADAPTED: UC14 - RTS now decoded (bValid=TRUE, mnemonic="RTS") */
    /* INTENT[INT-DIS-043 -> TC-DIS-138,139 -> REQ-DIS-010 ->
     *        UFR-HEX-005]:
     * 0x4E75 now decodes as a real RTS instead of the UC1 stub. RTS
     * itself is dispatched from disasm_misc4()'s own 0x4Exx block,
     * which is UC14 scope and untagged here - only the disasm_one()
     * dispatch call into disasm_misc4() belongs to this UC. */
    uc11_disasm_1w(&tR, 0x4E, 0x75);
    UC_TEST("[N] (TC-DIS-138) 0x4E75 = RTS decoded bValid "
            "ADAPTED(UC14)", tR.bValid == ST_TRUE);
    UC_TEST("[N] (TC-DIS-139) 0x4E75 = RTS decoded mnemonic "
            "ADAPTED(UC14)", strcmp(tR.szMnemonic, "RTS") == 0);
}

/* ==================================================================
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ==================================================================
 *
 * [DISASM]40 - disasm_fmt_ea()'s outer switch default (iMode outside
 * 0-7) is unreachable by construction: iMode is always a 3-bit field
 * extracted from an opcode or extension word (`(uiOpc >> N) & 7`) at
 * every call site in disassemble.c - no caller can ever pass a value
 * outside 0-7.
 *
 * [DISASM]39's mode==0 (Dn) sub-case within PEA's own reject guard
 * ([DISASM]59) is unreachable in practice: PEA's EA mode-0 encoding
 * is bit-identical to SWAP's narrower pattern (0x4840-0x4847), and
 * SWAP is checked first in disasm_misc4() - see TC-DIS-092. The tag
 * as a whole is still TESTED (mode1/An reaches it, TC-DIS-093), so no
 * separate rationale entry is needed for it here.
 *
 * disasm_one()'s dispatch branches for opcode groups 0x5/0x6/0x8/0x9/
 * 0xB/0xD/0xE (DISASM tags 9/10/11/12/15/17/18 - deliberately not
 * bracketed here, see note below) and disasm_misc4()'s own NEGX/NEG/
 * NOT/TST/EXT/MOVEM/NBCD/CHK branches and final fallback (DISASM tag
 * 62) are deliberately left MISSING, not rationale - they belong to
 * UC12/UC13/UC14/UC14A/UC14B's own instruction families and are
 * picked up when those use_case_NN.c files are migrated to this same
 * DISASM tag space (see the header note at the top of this file).
 * Likewise disasm_groupC()'s MULS/MULU/ABCD/AND branches.
 *
 * (Tag numbers just above are deliberately spelled out without their
 * "[DISASM]N" bracket syntax: check_tags.py's rationale scan matches
 * any bare "[MODULE]N" occurring anywhere inside a comment block
 * headed "Untestable tag rationale", regardless of surrounding prose
 * - bracketing a tag here would misclassify it as RATIONALE instead
 * of the correct MISSING, silently hiding real coverage gaps.)
 */

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC11" };

    printf("================================================================\n");
    printf(" ST4Ever UC11 - 68000 disassembler: MOVE/MOVEQ/LEA/CLR/EXG/"
           "SWAP/PEA\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC11) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc11_test_move_reg_reg();
        uc11_test_move_ea_modes();
        uc11_test_movea();
        uc11_test_moveq();
        uc11_test_lea();
        uc11_test_clr();
        uc11_test_swap();
        uc11_test_pea();
        uc11_test_exg();
        uc11_test_ea_indexed();
        uc11_test_range_mixed();
        uc11_test_robustness();
        uc11_test_uc1_regression();
    } else printf("  [SKIP] (UC11) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC11 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC11 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
