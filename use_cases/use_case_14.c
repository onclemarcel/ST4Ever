/*
 * use_case_14.c - UC14: 68000 disassembler - control flow, MOVEM,
 *                       Scc/DBcc, and the remaining rare instructions
 *
 * Merges the three historical pre-R23 files use_case_14.c (BRA/BSR/Bcc/
 * JMP/JSR/RTS/TRAP), use_case_14A.c (MOVEM/Scc/DBcc/MOVE-SR-CCR), and
 * use_case_14B.c (TAS/NBCD/CHK/SBCD/ABCD/MOVEP) into a single R23-R28
 * migrated file; the two source files are retired after this migration.
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-DIS-NNN -> TC-DIS-NNN -> REQ-DIS-NNN -> UFR-HEX-005]
 *
 * Test Strategy: same as use_case_11/12/13.c - disassemble.c is
 * stateless, main() bootstraps ST4Ever_init() + one
 * UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX), every test group calls
 * disasm_one()/disasm_range() directly.
 *
 * DISASM tag scope for this UC: disasm_group6() (BRA/BSR/Bcc, entirely
 * untagged before this session), disasm_misc4()'s 0x4Exx dispatch
 * (NOP/RTE/RTS/RTR/RESET/TRAPV/MOVE USP/TRAP/LINK/UNLK/JSR/JMP/STOP),
 * its MOVEM block, its
 * NBCD block, its CHK.W block, and its final group-4 catch-all ([DISASM]62,
 * already existed but untested); disasm_group5()'s sz==3 branch
 * (Scc/DBcc, previously only its sz!=3 ADDQ/SUBQ branch was UC12 scope);
 * the SBCD branch of disasm_group8() and the ABCD branch of
 * disasm_groupC() (both previously untagged, sitting next to the
 * already-tagged OR/AND fallthrough).
 *
 * TAS was already fully tagged/tested in UC12 (disasm_misc4()'s TST
 * sz==3 branch, [DISASM]78) and MOVE SR/CCR was already fully tested in
 * UC12 (the sz==3 special cases of CLR/NEGX/NEG/NOT, [DISASM]52/69/72/75)
 * - neither is retested here beyond the regression group. MOVEP's
 * dynamic Dn-indexed form was already fully tagged/tested in UC13 as
 * disasm_bit_dynamic()'s mode1 branch ([DISASM]129-133) - this UC only
 * adds the two direction/size combinations UC13 didn't exercise
 * (MOVEP.W reg->mem, MOVEP.L mem->reg), citing UC13's tags again rather
 * than introducing new ones.
 *
 * TEST MATRIX - UC14:
 *   [N] Nominal    : 173 tests - no-operand/TRAP(12), LINK/UNLK(8),
 *                               JSR/JMP(13), STOP/RESET/TRAPV/
 *                               MOVE USP/ILLEGAL(17),
 *                               BRA/BSR(9), Bcc(15), MOVEM store(12),
 *                               MOVEM load(15), Scc(12), DBcc/DBRA(24),
 *                               NBCD(6), CHK.W(4), SBCD(4), ABCD(4),
 *                               MOVEP extra(4), range(8), regression(3),
 *                               32-bit targets below 0(5),
 *                               entry-dispatch re-citations included
 *   [R] Robustness : 28 tests - STOP short buf(2), JSR/JMP EA(3),
 *                               Bcc(2), MOVEM(5),
 *                               Scc(1), DBcc(1), NBCD(2), CHK.W(1),
 *                               group-4 catch-all(1), MOVEP short buf(1),
 *                               NULL params(3), 0x4Exx unmatched(1),
 *                               24-bit target bounds(3)
 *   [S] Skipped    :  0 tests - all headless
 *
 * Code Coverage: disassemble.c [DISASM]144-190 (this UC's own scope;
 * 185-189 added 2026-11-11 for the last 5 DC.W of use_case_15.c, 190
 * the same day for the 32-bit form of the targets below 0),
 * plus re-citations of [DISASM]3,10,11,62,129,131,132,133 (already
 * tagged in UC11/UC13, or pre-existing but never cited before).
 *
 * Traceability:
 *   INT-DIS-096..128,135 -> TC-DIS-345..537,568..575 -> REQ-DIS-031..050 ->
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
static void uc14_disasm_1w(disasm_result_t *ptOut, st_u8_t b0, st_u8_t b1)
{
    st_u8_t aBuf[2];

    aBuf[0] = b0;
    aBuf[1] = b1;
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 2, 0x1000, ptOut);
}

/* ------------------------------------------------------------------
 * Group 1: No-operand misc (NOP/RTE/RTS/RTR) + TRAP
 * ------------------------------------------------------------------ */

/*
 * uc14_test_no_operand_trap() - NOP/RTE/RTS/RTR produce empty operands
 * via disasm_no_operand(); TRAP #N encodes the vector 0-15 in the
 * opcode's low nibble, displayed as decimal.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]149. DISPATCH BRANCH: top byte 0x4E -> no-op/TRAP/
 *      LINK/UNLK/JSR-JMP/STOP dispatch --
 *   -- [DISASM]150. DISPATCH BRANCH: NOP/RTE/RTS/RTR ->
 *      disasm_no_operand() --
 *   -- [DISASM]151. DISPATCH BRANCH: TRAP #N; RESULT: assemble decimal
 *      "#N" --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_no_operand_trap(void)
{
    disasm_result_t tR;

    printf("\n--- Group 1: No-operand misc + TRAP [N] ---\n");

    /* -- [DISASM]149. DISPATCH BRANCH: top byte 0x4E -> no-op/TRAP/
     * LINK/UNLK/JSR-JMP/STOP dispatch -- */
    /* -- [DISASM]150. DISPATCH BRANCH: NOP/RTE/RTS/RTR ->
     * disasm_no_operand() -- */
    /* INTENT[INT-DIS-096 -> TC-DIS-345...352 -> REQ-DIS-031 ->
     *        UFR-HEX-005]:
     * NOP/RTS/RTE/RTR are single-word instructions with empty
     * operands. */
    uc14_disasm_1w(&tR, 0x4E, 0x71); /* NOP */
    UC_TEST("[N] (TC-DIS-345) NOP mnemonic",
            strcmp(tR.szMnemonic, "NOP") == 0);
    UC_TEST("[N] (TC-DIS-346) NOP operands", strcmp(tR.szOperands, "") == 0);

    uc14_disasm_1w(&tR, 0x4E, 0x75); /* RTS */
    UC_TEST("[N] (TC-DIS-347) RTS mnemonic",
            strcmp(tR.szMnemonic, "RTS") == 0);
    UC_TEST("[N] (TC-DIS-348) RTS operands", strcmp(tR.szOperands, "") == 0);

    uc14_disasm_1w(&tR, 0x4E, 0x73); /* RTE */
    UC_TEST("[N] (TC-DIS-349) RTE mnemonic",
            strcmp(tR.szMnemonic, "RTE") == 0);
    UC_TEST("[N] (TC-DIS-350) RTE operands", strcmp(tR.szOperands, "") == 0);

    uc14_disasm_1w(&tR, 0x4E, 0x77); /* RTR */
    UC_TEST("[N] (TC-DIS-351) RTR mnemonic",
            strcmp(tR.szMnemonic, "RTR") == 0);
    UC_TEST("[N] (TC-DIS-352) RTR operands", strcmp(tR.szOperands, "") == 0);

    /* -- [DISASM]151. DISPATCH BRANCH: TRAP #N; RESULT: assemble
     * decimal "#N" -- */
    /* INTENT[INT-DIS-097 -> TC-DIS-353...356 -> REQ-DIS-032 ->
     *        UFR-HEX-005]:
     * TRAP #N encodes the vector 0-15 in the low nibble, shown as
     * decimal. */
    uc14_disasm_1w(&tR, 0x4E, 0x41); /* TRAP #1 */
    UC_TEST("[N] (TC-DIS-353) TRAP #1 mnemonic",
            strcmp(tR.szMnemonic, "TRAP") == 0);
    UC_TEST("[N] (TC-DIS-354) TRAP #1 operands",
            strcmp(tR.szOperands, "#1") == 0);

    uc14_disasm_1w(&tR, 0x4E, 0x4E); /* TRAP #14 */
    UC_TEST("[N] (TC-DIS-355) TRAP #14 mnemonic",
            strcmp(tR.szMnemonic, "TRAP") == 0);
    UC_TEST("[N] (TC-DIS-356) TRAP #14 operands",
            strcmp(tR.szOperands, "#14") == 0);
}

/* ------------------------------------------------------------------
 * Group 2: LINK / UNLK
 * ------------------------------------------------------------------ */

/*
 * uc14_test_link_unlk() - LINK An,#disp16 is 2 words with a signed
 * displacement ("#-$N" / "#$N"); UNLK An is 1 word.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]152. DISPATCH BRANCH: LINK An,#disp16 --
 *   -- [DISASM]153. GUARD: <4 bytes remain -> DC.W --
 *   -- [DISASM]154. STEP: decode disp16, format signed; RESULT:
 *      assemble+format --
 *   -- [DISASM]155. DISPATCH BRANCH: UNLK An; RESULT: assemble
 *      "UNLK An" --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_link_unlk(void)
{
    disasm_result_t tR;

    printf("\n--- Group 2: LINK / UNLK [N] ---\n");

    /* -- [DISASM]152. DISPATCH BRANCH: LINK An,#disp16 -- */
    /* -- [DISASM]153. GUARD: <4 bytes remain -> DC.W -- */
    /* -- [DISASM]154. STEP: decode disp16, format signed; RESULT:
     * assemble+format -- */
    /* INTENT[INT-DIS-098 -> TC-DIS-357...362 -> REQ-DIS-033 ->
     *        UFR-HEX-005]:
     * LINK An,#disp16 is 2 words; negative displacement shown as
     * "#-$N", zero/positive as "#$N". */
    {
        static const st_u8_t aBuf[4] = { 0x4E, 0x56, 0xFF, 0xF8 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-357) LINK A6,#-8 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-358) LINK A6,#-8 mnemonic",
                strcmp(tR.szMnemonic, "LINK") == 0);
        UC_TEST("[N] (TC-DIS-359) LINK A6,#-8 operands",
                strcmp(tR.szOperands, "A6,#-$8") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x4E, 0x50, 0x00, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-360) LINK A0,#$0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-361) LINK A0,#$0 mnemonic",
                strcmp(tR.szMnemonic, "LINK") == 0);
        UC_TEST("[N] (TC-DIS-362) LINK A0,#$0 operands",
                strcmp(tR.szOperands, "A0,#$0") == 0);
    }

    /* -- [DISASM]155. DISPATCH BRANCH: UNLK An; RESULT: assemble
     * "UNLK An" -- */
    /* INTENT[INT-DIS-099 -> TC-DIS-363,364 -> REQ-DIS-033 ->
     *        UFR-HEX-005]:
     * UNLK An is a single word with just the register operand. */
    uc14_disasm_1w(&tR, 0x4E, 0x5E); /* UNLK A6 */
    UC_TEST("[N] (TC-DIS-363) UNLK A6 mnemonic",
            strcmp(tR.szMnemonic, "UNLK") == 0);
    UC_TEST("[N] (TC-DIS-364) UNLK A6 operands",
            strcmp(tR.szOperands, "A6") == 0);
}

/* ------------------------------------------------------------------
 * Group 3: JSR / JMP
 * ------------------------------------------------------------------ */

/*
 * uc14_test_jsr_jmp() - JSR/JMP <ea>: register-indirect is 1 word,
 * abs.W is 2 words, abs.L is 3 words, d16(PC) is 2 words; non-control
 * EAs (Dn/An/(An)+/-(An)/#imm) are rejected.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]156. DISPATCH BRANCH: JSR/JMP <ea> --
 *   -- [DISASM]157. GUARD: reject Dn/An/(An)+/-(An)/#imm -> DC.W --
 *   -- [DISASM]158. STEP: format EA; DC.W fallback if invalid; RESULT:
 *      assemble+format --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_jsr_jmp(void)
{
    disasm_result_t tR;

    printf("\n--- Group 3: JSR / JMP [N][R] ---\n");

    /* -- [DISASM]156. DISPATCH BRANCH: JSR/JMP <ea> -- */
    /* -- [DISASM]158. STEP: format EA; DC.W fallback if invalid;
     * RESULT: assemble+format -- */
    /* INTENT[INT-DIS-100 -> TC-DIS-365...377 -> REQ-DIS-034 ->
     *        UFR-HEX-005]:
     * JSR (An) is 1 word; JSR abs.W is 2 words; JMP (An) is 1 word;
     * JMP abs.L is 3 words; JMP d16(PC) is 2 words. */
    uc14_disasm_1w(&tR, 0x4E, 0x90); /* JSR (A0) */
    UC_TEST("[N] (TC-DIS-365) JSR (A0) mnemonic",
            strcmp(tR.szMnemonic, "JSR") == 0);
    UC_TEST("[N] (TC-DIS-366) JSR (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    {
        static const st_u8_t aBuf[4] = { 0x4E, 0xB8, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-367) JSR $1234.W wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-368) JSR $1234.W mnemonic",
                strcmp(tR.szMnemonic, "JSR") == 0);
        UC_TEST("[N] (TC-DIS-369) JSR $1234.W operands",
                strcmp(tR.szOperands, "$1234.W") == 0);
    }

    uc14_disasm_1w(&tR, 0x4E, 0xD1); /* JMP (A1) */
    UC_TEST("[N] (TC-DIS-370) JMP (A1) mnemonic",
            strcmp(tR.szMnemonic, "JMP") == 0);
    UC_TEST("[N] (TC-DIS-371) JMP (A1) operands",
            strcmp(tR.szOperands, "(A1)") == 0);

    {
        static const st_u8_t aBuf[6] =
            { 0x4E, 0xF9, 0x00, 0xFF, 0x88, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-372) JMP $00FF8800 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-373) JMP $00FF8800 mnemonic",
                strcmp(tR.szMnemonic, "JMP") == 0);
        UC_TEST("[N] (TC-DIS-374) JMP $00FF8800 operands",
                strcmp(tR.szOperands, "$00FF8800") == 0);
    }

    /* JMP $1234(PC): addr=0x1000, extPC=0x1002, target=0x1002+0x1234 */
    {
        static const st_u8_t aBuf[4] = { 0x4E, 0xFA, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-375) JMP $002236(PC) wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-376) JMP $002236(PC) mnemonic",
                strcmp(tR.szMnemonic, "JMP") == 0);
        UC_TEST("[N] (TC-DIS-377) JMP $002236(PC) operands",
                strcmp(tR.szOperands, "$002236(PC)") == 0);
    }

    /* -- [DISASM]157. GUARD: reject Dn/An/(An)+/-(An)/#imm -> DC.W -- */
    /* INTENT[INT-DIS-101 -> TC-DIS-378...380 -> REQ-DIS-034 ->
     *        UFR-HEX-005]:
     * Dn/An/-(An) are not valid control-flow EAs for JSR/JMP. */
    uc14_disasm_1w(&tR, 0x4E, 0xC0); /* JMP Dn (mode0) -> DC.W */
    UC_TEST("[R] (TC-DIS-378) JMP Dn -> DC.W", tR.bValid == ST_FALSE);

    uc14_disasm_1w(&tR, 0x4E, 0x88); /* JSR An (mode1) -> DC.W */
    UC_TEST("[R] (TC-DIS-379) JSR An -> DC.W", tR.bValid == ST_FALSE);

    uc14_disasm_1w(&tR, 0x4E, 0xA0); /* JSR -(An) (mode4) -> DC.W */
    UC_TEST("[R] (TC-DIS-380) JSR -(An) -> DC.W", tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 4: STOP / RESET / TRAPV / MOVE USP / ILLEGAL + unmatched
 *          0x4Exx / group-4 patterns
 * ------------------------------------------------------------------ */

/*
 * uc14_test_stop_and_unmatched() - the privileged/trap 68000
 * instructions of the 0x4Exx row (STOP #imm, RESET, TRAPV, MOVE USP)
 * and the official ILLEGAL opcode 0x4AFC decode as their own mnemonic
 * (until 2026-11-11 they all fell back to DC.W - the last 20 DC.W of
 * the SOURCE.PRG torture test, use_case_15.c); STOP needs its SR-value
 * extension word and falls back to DC.W on a 1-word buffer. Any 0x4Exx
 * opcode matching none of the named sub-patterns (e.g. 0x4E74 RTD,
 * 68010+ only), and any group-4 opcode matching none of disasm_misc4()'s
 * patterns at all, still fall back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]159. DISPATCH BRANCH: STOP #imm (0x4E72) --
 *   -- [DISASM]188. GUARD: <4 bytes remain (no SR word) -> DC.W --
 *   -- [DISASM]189. RESULT: format the 16-bit SR value as a word
 *      immediate -> "STOP #$XXXX" --
 *   -- [DISASM]186. DISPATCH BRANCH: RESET/TRAPV -> disasm_no_operand()
 *      --
 *   -- [DISASM]187. DISPATCH BRANCH: MOVE USP 0x4E6x (bit 3: 1 =
 *      USP->An); RESULT: MOVE.L form --
 *   -- [DISASM]185. DISPATCH BRANCH: 0x4AFC = official ILLEGAL opcode
 *      (TAS #imm slot) --
 *   -- [DISASM]160. RESULT: no 0x4Exx sub-pattern matched -> DC.W --
 *   -- [DISASM]62. RESULT: no group-4 sub-pattern matched -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_stop_and_unmatched(void)
{
    disasm_result_t tR;

    printf("\n--- Group 4: STOP/RESET/TRAPV/USP/ILLEGAL + unmatched "
           "[N][R] ---\n");

    /* -- [DISASM]159. DISPATCH BRANCH: STOP #imm (0x4E72) -- */
    /* -- [DISASM]188. GUARD: <4 bytes remain (no SR word) -> DC.W -- */
    /* -- [DISASM]189. RESULT: format the 16-bit SR value as a word
     * immediate -> "STOP #$XXXX" -- */
    /* INTENT[INT-DIS-102 -> TC-DIS-381...384, TC-DIS-536,537 ->
     *        REQ-DIS-038 -> UFR-HEX-005]:
     * STOP #imm is 2 words (opcode + SR value), the SR value shown as a
     * 4-digit word immediate; without its extension word in the buffer
     * it falls back to a 1-word DC.W. */
    {
        static const st_u8_t aBuf[2] = { 0x4E, 0x72 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-381) STOP short buffer -> DC.W",
                strcmp(tR.szMnemonic, "DC.W") == 0);
        UC_TEST("[R] (TC-DIS-382) STOP short buffer wordCount 1",
                tR.iWordCount == 1);
    }
    {
        static const st_u8_t aBuf[4] = { 0x4E, 0x72, 0x27, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-383) STOP #$2700 mnemonic",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "STOP") == 0);
        UC_TEST("[N] (TC-DIS-384) STOP #$2700 wordCount 2",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-536) STOP #$2700 operands",
                strcmp(tR.szOperands, "#$2700") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x4E, 0x72, 0x00, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-537) STOP #$0000 operands (zero-padded)",
                strcmp(tR.szOperands, "#$0000") == 0);
    }

    /* -- [DISASM]186. DISPATCH BRANCH: RESET/TRAPV -> disasm_no_operand()
     * -- */
    /* INTENT[INT-DIS-126 -> TC-DIS-523...526 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * RESET and TRAPV are single-word instructions with empty
     * operands. */
    uc14_disasm_1w(&tR, 0x4E, 0x70); /* RESET */
    UC_TEST("[N] (TC-DIS-523) RESET mnemonic",
            strcmp(tR.szMnemonic, "RESET") == 0);
    UC_TEST("[N] (TC-DIS-524) RESET operands",
            tR.iWordCount == 1 && strcmp(tR.szOperands, "") == 0);
    uc14_disasm_1w(&tR, 0x4E, 0x76); /* TRAPV */
    UC_TEST("[N] (TC-DIS-525) TRAPV mnemonic",
            strcmp(tR.szMnemonic, "TRAPV") == 0);
    UC_TEST("[N] (TC-DIS-526) TRAPV operands",
            tR.iWordCount == 1 && strcmp(tR.szOperands, "") == 0);

    /* -- [DISASM]187. DISPATCH BRANCH: MOVE USP 0x4E6x (bit 3: 1 =
     * USP->An); RESULT: MOVE.L form -- */
    /* INTENT[INT-DIS-127 -> TC-DIS-527...532 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * MOVE USP is one word; bit 3 selects the direction and bits 0-2
     * the address register; written MOVE.L as in DEVPAC3 sources. */
    uc14_disasm_1w(&tR, 0x4E, 0x60); /* MOVE.L A0,USP */
    UC_TEST("[N] (TC-DIS-527) 0x4E60 mnemonic MOVE.L",
            tR.bValid == ST_TRUE && strcmp(tR.szMnemonic, "MOVE.L") == 0);
    UC_TEST("[N] (TC-DIS-528) 0x4E60 operands A0,USP",
            strcmp(tR.szOperands, "A0,USP") == 0);
    UC_TEST("[N] (TC-DIS-529) 0x4E60 wordCount 1", tR.iWordCount == 1);
    uc14_disasm_1w(&tR, 0x4E, 0x6F); /* MOVE.L USP,A7 */
    UC_TEST("[N] (TC-DIS-530) 0x4E6F mnemonic MOVE.L",
            tR.bValid == ST_TRUE && strcmp(tR.szMnemonic, "MOVE.L") == 0);
    UC_TEST("[N] (TC-DIS-531) 0x4E6F operands USP,A7",
            strcmp(tR.szOperands, "USP,A7") == 0);
    uc14_disasm_1w(&tR, 0x4E, 0x67); /* MOVE.L A7,USP */
    UC_TEST("[N] (TC-DIS-532) 0x4E67 operands A7,USP",
            strcmp(tR.szOperands, "A7,USP") == 0);

    /* -- [DISASM]185. DISPATCH BRANCH: 0x4AFC = official ILLEGAL opcode
     * (TAS #imm slot) -- */
    /* INTENT[INT-DIS-128 -> TC-DIS-533...535 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * 0x4AFC (the TAS #imm slot, never a valid TAS) is the official
     * ILLEGAL instruction: one word, no operand, a valid decode. */
    uc14_disasm_1w(&tR, 0x4A, 0xFC);
    UC_TEST("[N] (TC-DIS-533) 0x4AFC mnemonic ILLEGAL",
            strcmp(tR.szMnemonic, "ILLEGAL") == 0);
    UC_TEST("[N] (TC-DIS-534) 0x4AFC operands empty",
            strcmp(tR.szOperands, "") == 0);
    UC_TEST("[N] (TC-DIS-535) 0x4AFC bValid, wordCount 1",
            tR.bValid == ST_TRUE && tR.iWordCount == 1);

    /* -- [DISASM]160. RESULT: no 0x4Exx sub-pattern matched -> DC.W -- */
    /* INTENT[INT-DIS-103 -> TC-DIS-385 -> REQ-DIS-038 -> UFR-HEX-005]:
     * a 0x4Exx opcode matching none of NOP/RTE/RTS/RTR/RESET/TRAPV/
     * MOVE USP/TRAP/LINK/UNLK/JSR/JMP/STOP (e.g. 0x4E74 RTD, 68010+
     * only) falls back to DC.W. Until 2026-11-11 this test used 0x4E76,
     * which is TRAPV and now decodes (TC-DIS-525). */
    uc14_disasm_1w(&tR, 0x4E, 0x74);
    UC_TEST("[R] (TC-DIS-385) opcode 0x4E74 (RTD) -> DC.W",
            tR.bValid == ST_FALSE);

    /* -- [DISASM]62. RESULT: no group-4 sub-pattern matched -> DC.W -- */
    /* INTENT[INT-DIS-104 -> TC-DIS-386 -> REQ-DIS-038 -> UFR-HEX-005]:
     * a group-4 opcode (e.g. 0x4100) matching none of NEGX/CLR/NEG/
     * NOT/LEA/TST/SWAP/EXT/PEA/0x4Exx/MOVEM/NBCD/CHK.W falls back to
     * DC.W - the true catch-all at the end of disasm_misc4(). */
    uc14_disasm_1w(&tR, 0x41, 0x00);
    UC_TEST("[R] (TC-DIS-386) opcode 0x4100 -> DC.W", tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 5: BRA / BSR
 * ------------------------------------------------------------------ */

/*
 * uc14_test_bra_bsr() - short form (disp8!=0): mnemonic.S, 1 word;
 * long form (disp8==0): mnemonic, 2 words, disp16 extension word.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]10. DISPATCH BRANCH: group 0x6 -> disasm_group6()
 *      (BRA/BSR/Bcc) --
 *   -- [DISASM]144. GUARD: disp8==0xFF (32-bit disp, 68020+ only) ->
 *      DC.W --
 *   -- [DISASM]145. DISPATCH BRANCH: disp8==0x00 -> 16-bit ext-word
 *      form, else 8-bit short form --
 *   -- [DISASM]146. GUARD: 16-bit form, <4 bytes remain -> DC.W --
 *   -- [DISASM]147. STEP: decode ext disp16, compute target; assemble
 *      mnemonic (no suffix) --
 *   -- [DISASM]148. RESULT: 8-bit form, compute target, assemble
 *      mnemonic.S --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_bra_bsr(void)
{
    disasm_result_t tR;

    printf("\n--- Group 5: BRA / BSR [N] ---\n");

    /* -- [DISASM]10. DISPATCH BRANCH: group 0x6 -> disasm_group6()
     * (BRA/BSR/Bcc) -- */
    /* -- [DISASM]144. GUARD: disp8==0xFF (32-bit disp, 68020+ only) ->
     * DC.W -- */
    /* -- [DISASM]145. DISPATCH BRANCH: disp8==0x00 -> 16-bit ext-word
     * form, else 8-bit short form -- */
    /* -- [DISASM]146. GUARD: 16-bit form, <4 bytes remain -> DC.W -- */
    /* -- [DISASM]147. STEP: decode ext disp16, compute target; assemble
     * mnemonic (no suffix) -- */
    /* -- [DISASM]148. RESULT: 8-bit form, compute target, assemble
     * mnemonic.S -- */
    /* INTENT[INT-DIS-105 -> TC-DIS-387...395 -> REQ-DIS-035,036 ->
     *        UFR-HEX-005]:
     * short branch (disp8!=0): mnemonic.S, 1 word; long branch
     * (disp8==0): mnemonic, 2 words, target from the disp16 extension
     * word. */
    {
        static const st_u8_t aBuf[2] = { 0x60, 0x04 }; /* BRA.S +4 */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-387) BRA.S +4 wordCount", tR.iWordCount == 1);
        UC_TEST("[N] (TC-DIS-388) BRA.S +4 mnemonic",
                strcmp(tR.szMnemonic, "BRA.S") == 0);
        UC_TEST("[N] (TC-DIS-389) BRA.S +4 operands",
                strcmp(tR.szOperands, "$001006") == 0);
    }
    {
        static const st_u8_t aBuf[4] =
            { 0x60, 0x00, 0x01, 0x00 }; /* BRA $001102 */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-390) BRA $001102 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-391) BRA $001102 mnemonic",
                strcmp(tR.szMnemonic, "BRA") == 0);
        UC_TEST("[N] (TC-DIS-392) BRA $001102 operands",
                strcmp(tR.szOperands, "$001102") == 0);
    }
    {
        static const st_u8_t aBuf[2] =
            { 0x61, 0xFE }; /* BSR.S $001000 (loop to self) */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-393) BSR.S $001000 wordCount",
                tR.iWordCount == 1);
        UC_TEST("[N] (TC-DIS-394) BSR.S $001000 mnemonic",
                strcmp(tR.szMnemonic, "BSR.S") == 0);
        UC_TEST("[N] (TC-DIS-395) BSR.S $001000 operands",
                strcmp(tR.szOperands, "$001000") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 6: Bcc - conditional branches
 * ------------------------------------------------------------------ */

/*
 * uc14_test_bcc() - all 14 real conditions share disasm_group6()'s
 * short/long dispatch already exercised by BRA/BSR; disp8==0xFF (a
 * 68020-only 32-bit displacement) and a truncated 16-bit-form buffer
 * both fall back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]144. GUARD: disp8==0xFF (32-bit disp, 68020+ only) ->
 *      DC.W --
 *   -- [DISASM]145. DISPATCH BRANCH: disp8==0x00 -> 16-bit ext-word
 *      form, else 8-bit short form --
 *   -- [DISASM]146. GUARD: 16-bit form, <4 bytes remain -> DC.W --
 *   -- [DISASM]147. STEP: decode ext disp16, compute target; assemble
 *      mnemonic (no suffix) --
 *   -- [DISASM]148. RESULT: 8-bit form, compute target, assemble
 *      mnemonic.S --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_bcc(void)
{
    disasm_result_t tR;

    printf("\n--- Group 6: Bcc [N][R] ---\n");

    /* -- [DISASM]145. DISPATCH BRANCH: disp8==0x00 -> 16-bit ext-word
     * form, else 8-bit short form -- */
    /* -- [DISASM]147. STEP: decode ext disp16, compute target; assemble
     * mnemonic (no suffix) -- */
    /* -- [DISASM]148. RESULT: 8-bit form, compute target, assemble
     * mnemonic.S -- */
    /* INTENT[INT-DIS-106 -> TC-DIS-396...410 -> REQ-DIS-037 ->
     *        UFR-HEX-005]:
     * conditions decode to the correct mnemonic; short and long forms
     * both work for a conditional branch, forward and backward. */
    {
        static const st_u8_t aBuf[2] = { 0x66, 0x08 }; /* BNE.S +8 */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-396) BNE.S +8 wordCount", tR.iWordCount == 1);
        UC_TEST("[N] (TC-DIS-397) BNE.S +8 mnemonic",
                strcmp(tR.szMnemonic, "BNE.S") == 0);
        UC_TEST("[N] (TC-DIS-398) BNE.S +8 operands",
                strcmp(tR.szOperands, "$00100A") == 0);
    }
    {
        static const st_u8_t aBuf[4] =
            { 0x67, 0x00, 0x02, 0x00 }; /* BEQ $001202 */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-399) BEQ $001202 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-400) BEQ $001202 mnemonic",
                strcmp(tR.szMnemonic, "BEQ") == 0);
        UC_TEST("[N] (TC-DIS-401) BEQ $001202 operands",
                strcmp(tR.szOperands, "$001202") == 0);
    }
    {
        static const st_u8_t aBuf[2] =
            { 0x6A, 0xF6 }; /* BPL.S backward */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-402) BPL.S backward wordCount",
                tR.iWordCount == 1);
        UC_TEST("[N] (TC-DIS-403) BPL.S backward mnemonic",
                strcmp(tR.szMnemonic, "BPL.S") == 0);
        UC_TEST("[N] (TC-DIS-404) BPL.S backward operands",
                strcmp(tR.szOperands, "$000FF8") == 0);
    }
    {
        static const st_u8_t aBuf[2] = { 0x64, 0x10 }; /* BCC.S */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-405) BCC.S mnemonic",
                strcmp(tR.szMnemonic, "BCC.S") == 0);
        UC_TEST("[N] (TC-DIS-406) BCC.S operands",
                strcmp(tR.szOperands, "$001012") == 0);
    }
    {
        static const st_u8_t aBuf[2] = { 0x6E, 0xFC }; /* BGT.S */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-407) BGT.S mnemonic",
                strcmp(tR.szMnemonic, "BGT.S") == 0);
        UC_TEST("[N] (TC-DIS-408) BGT.S operands",
                strcmp(tR.szOperands, "$000FFE") == 0);
    }
    /* Fill remaining declared range with a 6th condition to exercise
     * more of the 14-entry g_aszBcc[] table. */
    {
        static const st_u8_t aBuf[2] = { 0x6C, 0x02 }; /* BGE.S */
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-409) BGE.S mnemonic",
                strcmp(tR.szMnemonic, "BGE.S") == 0);
        UC_TEST("[N] (TC-DIS-410) BGE.S operands",
                strcmp(tR.szOperands, "$001004") == 0);
    }

    /* -- [DISASM]144. GUARD: disp8==0xFF (32-bit disp, 68020+ only) ->
     * DC.W -- */
    /* -- [DISASM]146. GUARD: 16-bit form, <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-107 -> TC-DIS-411,412 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * a 68020-only 32-bit displacement (disp8==0xFF) and a truncated
     * 16-bit-form buffer both fall back to DC.W. */
    uc14_disasm_1w(&tR, 0x60, 0xFF); /* BRA disp8=0xFF -> DC.W */
    UC_TEST("[R] (TC-DIS-411) BRA disp8=0xFF -> DC.W",
            tR.bValid == ST_FALSE);

    {
        static const st_u8_t aBuf[2] = { 0x60, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-412) BRA 16-bit short buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 7: MOVEM store (registers -> memory)
 * ------------------------------------------------------------------ */

/*
 * uc14_test_movem_store() - MOVEM store: mask word follows the opcode;
 * -(An) predecrement uses reversed bit order (bit15=D0...bit0=A7),
 * every other mode uses normal order (bit0=D0...bit15=A7).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]161. DISPATCH BRANCH: opcode matches MOVEM pattern
 *      (bit7 set, 0x4880/0x4C80 mask) --
 *   -- [DISASM]162. STEP: decode dir/sz/mode/reg fields --
 *   -- [DISASM]166. STEP: read mask word, format reglist (reversed for
 *      -(An) store) --
 *   -- [DISASM]167. STEP: format EA operand; DC.W fallback if
 *      invalid --
 *   -- [DISASM]168. DISPATCH BRANCH: store "reglist,EA" vs load
 *      "EA,reglist" operand order --
 *   -- [DISASM]169. RESULT: assemble operands, format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_movem_store(void)
{
    disasm_result_t tR;

    printf("\n--- Group 7: MOVEM store [N] ---\n");

    /* -- [DISASM]161. DISPATCH BRANCH: opcode matches MOVEM pattern
     * (bit7 set, 0x4880/0x4C80 mask) -- */
    /* -- [DISASM]162. STEP: decode dir/sz/mode/reg fields -- */
    /* -- [DISASM]166. STEP: read mask word, format reglist (reversed
     * for -(An) store) -- */
    /* -- [DISASM]167. STEP: format EA operand; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]168. DISPATCH BRANCH: store "reglist,EA" vs load
     * "EA,reglist" operand order -- */
    /* -- [DISASM]169. RESULT: assemble operands, format line -- */
    /* INTENT[INT-DIS-108 -> TC-DIS-413...424 -> REQ-DIS-039,041 ->
     *        UFR-HEX-005]:
     * MOVEM store puts the register list before the EA; -(An)
     * predecrement uses reversed mask bit order, every other valid
     * mode uses normal order. */
    {
        /* MOVEM.L D0-D7/A0-A7,-(A7): mask 0xFFFF (reversed) = all regs */
        static const st_u8_t aBuf[4] = { 0x48, 0xE7, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-413) MOVEM.L D0-D7/A0-A7,-(A7) wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-414) MOVEM.L D0-D7/A0-A7,-(A7) mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-415) MOVEM.L D0-D7/A0-A7,-(A7) operands",
                strcmp(tR.szOperands, "D0-D7/A0-A7,-(A7)") == 0);
    }
    {
        /* MOVEM.L D0/A6,-(A7): reversed mask D0=bit15,A6=bit1 = 0x8002 */
        static const st_u8_t aBuf[4] = { 0x48, 0xE7, 0x80, 0x02 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-416) MOVEM.L D0/A6,-(A7) wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-417) MOVEM.L D0/A6,-(A7) mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-418) MOVEM.L D0/A6,-(A7) operands",
                strcmp(tR.szOperands, "D0/A6,-(A7)") == 0);
    }
    {
        /* MOVEM.W D0-D3,(A0): normal mask D0-D3 = bits0-3 = 0x000F */
        static const st_u8_t aBuf[4] = { 0x48, 0x90, 0x00, 0x0F };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-419) MOVEM.W D0-D3,(A0) wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-420) MOVEM.W D0-D3,(A0) mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.W") == 0);
        UC_TEST("[N] (TC-DIS-421) MOVEM.W D0-D3,(A0) operands",
                strcmp(tR.szOperands, "D0-D3,(A0)") == 0);
    }
    {
        /* MOVEM.L A0-A7,$20(A5): normal mask A0-A7 = bits8-15 = 0xFF00 */
        static const st_u8_t aBuf[6] =
            { 0x48, 0xED, 0xFF, 0x00, 0x00, 0x20 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-422) MOVEM.L A0-A7,$20(A5) wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-423) MOVEM.L A0-A7,$20(A5) mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-424) MOVEM.L A0-A7,$20(A5) operands",
                strcmp(tR.szOperands, "A0-A7,$20(A5)") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 8: MOVEM load (memory -> registers)
 * ------------------------------------------------------------------ */

/*
 * uc14_test_movem_load() - MOVEM load: normal mask order (bit0=D0...
 * bit15=A7); (An)+ postincrement is valid; a mask of 0x0000 still
 * decodes, formatting the empty register list as "(none)".
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]161. DISPATCH BRANCH: opcode matches MOVEM pattern
 *      (bit7 set, 0x4880/0x4C80 mask) --
 *   -- [DISASM]168. DISPATCH BRANCH: store "reglist,EA" vs load
 *      "EA,reglist" operand order --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_movem_load(void)
{
    disasm_result_t tR;

    printf("\n--- Group 8: MOVEM load [N] ---\n");

    /* -- [DISASM]161. DISPATCH BRANCH: opcode matches MOVEM pattern
     * (bit7 set, 0x4880/0x4C80 mask) -- */
    /* -- [DISASM]168. DISPATCH BRANCH: store "reglist,EA" vs load
     * "EA,reglist" operand order -- */
    /* INTENT[INT-DIS-109 -> TC-DIS-425...439 -> REQ-DIS-040,041 ->
     *        UFR-HEX-005]:
     * MOVEM load puts the EA before the register list, always in
     * normal (non-reversed) mask bit order; a mask of 0x0000 decodes
     * as an empty "(none)" register list rather than failing. */
    {
        /* MOVEM.L (A0)+,D0-D7: normal mask D0-D7 = bits0-7 = 0x00FF */
        static const st_u8_t aBuf[4] = { 0x4C, 0xD8, 0x00, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-425) MOVEM.L (A0)+,D0-D7 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-426) MOVEM.L (A0)+,D0-D7 mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-427) MOVEM.L (A0)+,D0-D7 operands",
                strcmp(tR.szOperands, "(A0)+,D0-D7") == 0);
    }
    {
        /* MOVEM.W (A7)+,D0-D7/A0-A7: mask 0xFFFF = all regs */
        static const st_u8_t aBuf[4] = { 0x4C, 0x9F, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-428) MOVEM.W (A7)+,D0-D7/A0-A7 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-429) MOVEM.W (A7)+,D0-D7/A0-A7 mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.W") == 0);
        UC_TEST("[N] (TC-DIS-430) MOVEM.W (A7)+,D0-D7/A0-A7 operands",
                strcmp(tR.szOperands, "(A7)+,D0-D7/A0-A7") == 0);
    }
    {
        /* MOVEM.L (A0),D3/A5: normal mask D3=bit3,A5=bit13 = 0x2008 */
        static const st_u8_t aBuf[4] = { 0x4C, 0xD0, 0x20, 0x08 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-431) MOVEM.L (A0),D3/A5 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-432) MOVEM.L (A0),D3/A5 mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-433) MOVEM.L (A0),D3/A5 operands",
                strcmp(tR.szOperands, "(A0),D3/A5") == 0);
    }
    {
        /* MOVEM.L $1234.W,D0-D3: abs.W EA, normal mask D0-D3 = 0x000F */
        static const st_u8_t aBuf[6] =
            { 0x4C, 0xF8, 0x00, 0x0F, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-434) MOVEM.L $1234.W,D0-D3 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-435) MOVEM.L $1234.W,D0-D3 mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-436) MOVEM.L $1234.W,D0-D3 operands",
                strcmp(tR.szOperands, "$1234.W,D0-D3") == 0);
    }
    {
        /* MOVEM.L (A0)+,(none) - mask 0x0000, empty register list */
        static const st_u8_t aBuf[4] = { 0x4C, 0xD8, 0x00, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-437) MOVEM empty mask wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-438) MOVEM empty mask mnemonic",
                strcmp(tR.szMnemonic, "MOVEM.L") == 0);
        UC_TEST("[N] (TC-DIS-439) MOVEM empty mask operands",
                strcmp(tR.szOperands, "(A0)+,(none)") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 9: MOVEM robustness
 * ------------------------------------------------------------------ */

/*
 * uc14_test_movem_robustness() - Dn/An/#imm destinations, store with
 * (An)+, load with -(An), and a truncated buffer (missing the mask
 * word) all fall back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]163. GUARD: reject Dn/An/#imm dest -> DC.W --
 *   -- [DISASM]164. GUARD: store+(An)+ or load+-(An) invalid -> DC.W --
 *   -- [DISASM]165. GUARD: <4 bytes remain -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_movem_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 9: MOVEM robustness [R] ---\n");

    /* -- [DISASM]163. GUARD: reject Dn/An/#imm dest -> DC.W -- */
    /* -- [DISASM]164. GUARD: store+(An)+ or load+-(An) invalid ->
     * DC.W -- */
    /* -- [DISASM]165. GUARD: <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-110 -> TC-DIS-440...444 -> REQ-DIS-039,040 ->
     *        UFR-HEX-005]:
     * An destination, store with (An)+, load with -(An), and a
     * truncated buffer (mask word missing) all fall back to DC.W. */
    {
        static const st_u8_t aBuf[4] = { 0x48, 0xC8, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-440) MOVEM.L store An dest -> DC.W",
                tR.bValid == ST_FALSE);
    }
    {
        static const st_u8_t aBuf[4] = { 0x48, 0x88, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-441) MOVEM.W store An dest -> DC.W",
                tR.bValid == ST_FALSE);
    }
    {
        static const st_u8_t aBuf[4] = { 0x48, 0x98, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-442) MOVEM store (An)+ -> DC.W",
                tR.bValid == ST_FALSE);
    }
    {
        static const st_u8_t aBuf[4] = { 0x4C, 0xA0, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-443) MOVEM load -(An) -> DC.W",
                tR.bValid == ST_FALSE);
    }
    {
        static const st_u8_t aBuf[2] = { 0x48, 0xE7 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-444) MOVEM short buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 10: Scc - byte set-on-condition
 * ------------------------------------------------------------------ */

/*
 * uc14_test_scc() - Scc: condition in bits 11-8, EA in bits 5-0, 16
 * mnemonics; #imm destination (mode7,reg4) is rejected.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]180. STEP: format EA; DC.W fallback if invalid; RESULT:
 *      assemble+format --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_scc(void)
{
    disasm_result_t tR;

    printf("\n--- Group 10: Scc [N][R] ---\n");

    /* -- [DISASM]180. STEP: format EA; DC.W fallback if invalid;
     * RESULT: assemble+format -- */
    /* INTENT[INT-DIS-111 -> TC-DIS-445...456 -> REQ-DIS-042 ->
     *        UFR-HEX-005]:
     * Scc's condition field selects one of 16 mnemonics; the EA is
     * formatted the same way as any other byte-sized destination. */
    uc14_disasm_1w(&tR, 0x50, 0xC0); /* ST D0 */
    UC_TEST("[N] (TC-DIS-445) ST D0 mnemonic",
            strcmp(tR.szMnemonic, "ST") == 0);
    UC_TEST("[N] (TC-DIS-446) ST D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc14_disasm_1w(&tR, 0x51, 0xC0); /* SF D0 */
    UC_TEST("[N] (TC-DIS-447) SF D0 mnemonic",
            strcmp(tR.szMnemonic, "SF") == 0);
    UC_TEST("[N] (TC-DIS-448) SF D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc14_disasm_1w(&tR, 0x56, 0xC3); /* SNE D3 */
    UC_TEST("[N] (TC-DIS-449) SNE D3 mnemonic",
            strcmp(tR.szMnemonic, "SNE") == 0);
    UC_TEST("[N] (TC-DIS-450) SNE D3 operands",
            strcmp(tR.szOperands, "D3") == 0);

    uc14_disasm_1w(&tR, 0x57, 0xC5); /* SEQ D5 */
    UC_TEST("[N] (TC-DIS-451) SEQ D5 mnemonic",
            strcmp(tR.szMnemonic, "SEQ") == 0);
    UC_TEST("[N] (TC-DIS-452) SEQ D5 operands",
            strcmp(tR.szOperands, "D5") == 0);

    uc14_disasm_1w(&tR, 0x5C, 0xC2); /* SGE D2 */
    UC_TEST("[N] (TC-DIS-453) SGE D2 mnemonic",
            strcmp(tR.szMnemonic, "SGE") == 0);
    UC_TEST("[N] (TC-DIS-454) SGE D2 operands",
            strcmp(tR.szOperands, "D2") == 0);

    uc14_disasm_1w(&tR, 0x5F, 0xD8); /* SLE (A0)+ */
    UC_TEST("[N] (TC-DIS-455) SLE (A0)+ mnemonic",
            strcmp(tR.szMnemonic, "SLE") == 0);
    UC_TEST("[N] (TC-DIS-456) SLE (A0)+ operands",
            strcmp(tR.szOperands, "(A0)+") == 0);
}

/* ------------------------------------------------------------------
 * Group 11: Scc robustness
 * ------------------------------------------------------------------ */

/*
 * uc14_test_scc_robustness() - #imm (mode7,reg4) is not a valid Scc
 * destination.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]179. GUARD: Scc #imm dest (mode7,reg4) -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_scc_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 11: Scc robustness [R] ---\n");

    /* -- [DISASM]179. GUARD: Scc #imm dest (mode7,reg4) -> DC.W -- */
    /* INTENT[INT-DIS-112 -> TC-DIS-457 -> REQ-DIS-042 -> UFR-HEX-005]:
     * #imm (mode7,reg4) is not a valid Scc destination. */
    {
        static const st_u8_t aBuf[4] = { 0x56, 0xFC, 0x00, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-457) SNE #imm -> DC.W", tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 12: DBcc / DBRA
 * ------------------------------------------------------------------ */

/*
 * uc14_test_dbcc() - DBcc: mode 001 (Dn direct) in disasm_group5()'s
 * sz==3 branch; cond=1 uses the "DBRA" alias; target = addr+2+disp16
 * masked to 24 bits, displayed as 6 hex digits.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]176. DISPATCH BRANCH: mode==1 (Dn direct) -> DBcc --
 *   -- [DISASM]178. STEP: decode disp16, compute target; RESULT:
 *      assemble+format --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_dbcc(void)
{
    disasm_result_t tR;

    printf("\n--- Group 12: DBcc / DBRA [N] ---\n");

    /* -- [DISASM]176. DISPATCH BRANCH: mode==1 (Dn direct) -> DBcc -- */
    /* -- [DISASM]178. STEP: decode disp16, compute target; RESULT:
     * assemble+format -- */
    /* INTENT[INT-DIS-113 -> TC-DIS-458...481 -> REQ-DIS-043 ->
     *        UFR-HEX-005]:
     * cond=1 uses the "DBRA" alias, not "DBF"; target is masked to 24
     * bits and shown as 6 hex digits; both positive and negative
     * displacements work. */
    {
        static const st_u8_t aBuf[4] = { 0x51, 0xC8, 0x00, 0x0E };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-458) DBRA D0,$001010 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-459) DBRA D0,$001010 mnemonic",
                strcmp(tR.szMnemonic, "DBRA") == 0);
        UC_TEST("[N] (TC-DIS-460) DBRA D0,$001010 operands",
                strcmp(tR.szOperands, "D0,$001010") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x51, 0xCD, 0xFF, 0xEE };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-461) DBRA D5,$000FF0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-462) DBRA D5,$000FF0 mnemonic",
                strcmp(tR.szMnemonic, "DBRA") == 0);
        UC_TEST("[N] (TC-DIS-463) DBRA D5,$000FF0 operands",
                strcmp(tR.szOperands, "D5,$000FF0") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x50, 0xC8, 0x00, 0x0E };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-464) DBT D0,$001010 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-465) DBT D0,$001010 mnemonic",
                strcmp(tR.szMnemonic, "DBT") == 0);
        UC_TEST("[N] (TC-DIS-466) DBT D0,$001010 operands",
                strcmp(tR.szOperands, "D0,$001010") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x56, 0xCB, 0x00, 0x1E };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-467) DBNE D3,$001020 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-468) DBNE D3,$001020 mnemonic",
                strcmp(tR.szMnemonic, "DBNE") == 0);
        UC_TEST("[N] (TC-DIS-469) DBNE D3,$001020 operands",
                strcmp(tR.szOperands, "D3,$001020") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x57, 0xCF, 0xFF, 0xF6 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-470) DBEQ D7,$000FF8 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-471) DBEQ D7,$000FF8 mnemonic",
                strcmp(tR.szMnemonic, "DBEQ") == 0);
        UC_TEST("[N] (TC-DIS-472) DBEQ D7,$000FF8 operands",
                strcmp(tR.szOperands, "D7,$000FF8") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x5D, 0xC8, 0x00, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-473) DBLT D0,$001002 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-474) DBLT D0,$001002 mnemonic",
                strcmp(tR.szMnemonic, "DBLT") == 0);
        UC_TEST("[N] (TC-DIS-475) DBLT D0,$001002 operands",
                strcmp(tR.szOperands, "D0,$001002") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x5E, 0xCA, 0x00, 0x0A };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-476) DBGT D2,$00100C wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-477) DBGT D2,$00100C mnemonic",
                strcmp(tR.szMnemonic, "DBGT") == 0);
        UC_TEST("[N] (TC-DIS-478) DBGT D2,$00100C operands",
                strcmp(tR.szOperands, "D2,$00100C") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x5F, 0xC9, 0x00, 0x06 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-479) DBLE D1,$001008 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-480) DBLE D1,$001008 mnemonic",
                strcmp(tR.szMnemonic, "DBLE") == 0);
        UC_TEST("[N] (TC-DIS-481) DBLE D1,$001008 operands",
                strcmp(tR.szOperands, "D1,$001008") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 13: DBcc robustness
 * ------------------------------------------------------------------ */

/*
 * uc14_test_dbcc_robustness() - a truncated buffer (displacement word
 * missing) falls back to DC.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]177. GUARD: <4 bytes remain -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_dbcc_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 13: DBcc robustness [R] ---\n");

    /* -- [DISASM]177. GUARD: <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-114 -> TC-DIS-482 -> REQ-DIS-043 -> UFR-HEX-005]:
     * a truncated buffer (displacement word missing) falls back to
     * DC.W. */
    {
        static const st_u8_t aBuf[2] = { 0x51, 0xC8 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-482) DBRA D0 short buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 14: NBCD
 * ------------------------------------------------------------------ */

/*
 * uc14_test_nbcd() - NBCD <ea>: byte, no size suffix, data-alterable EA
 * modes only.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]170. DISPATCH BRANCH: opcode matches NBCD pattern
 *      (0x4800 mask) --
 *   -- [DISASM]172. STEP: format EA; DC.W fallback if invalid; RESULT:
 *      assemble+format --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_nbcd(void)
{
    disasm_result_t tR;

    printf("\n--- Group 14: NBCD [N] ---\n");

    /* -- [DISASM]170. DISPATCH BRANCH: opcode matches NBCD pattern
     * (0x4800 mask) -- */
    /* -- [DISASM]172. STEP: format EA; DC.W fallback if invalid;
     * RESULT: assemble+format -- */
    /* INTENT[INT-DIS-115 -> TC-DIS-483...488 -> REQ-DIS-046 ->
     *        UFR-HEX-005]:
     * NBCD is byte-only (no size suffix) and works on any data-
     * alterable EA. */
    uc14_disasm_1w(&tR, 0x48, 0x00); /* NBCD D0 */
    UC_TEST("[N] (TC-DIS-483) NBCD D0 mnemonic",
            strcmp(tR.szMnemonic, "NBCD") == 0);
    UC_TEST("[N] (TC-DIS-484) NBCD D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc14_disasm_1w(&tR, 0x48, 0x10); /* NBCD (A0) */
    UC_TEST("[N] (TC-DIS-485) NBCD (A0) mnemonic",
            strcmp(tR.szMnemonic, "NBCD") == 0);
    UC_TEST("[N] (TC-DIS-486) NBCD (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    uc14_disasm_1w(&tR, 0x48, 0x23); /* NBCD -(A3) */
    UC_TEST("[N] (TC-DIS-487) NBCD -(A3) mnemonic",
            strcmp(tR.szMnemonic, "NBCD") == 0);
    UC_TEST("[N] (TC-DIS-488) NBCD -(A3) operands",
            strcmp(tR.szOperands, "-(A3)") == 0);
}

/* ------------------------------------------------------------------
 * Group 15: NBCD robustness
 * ------------------------------------------------------------------ */

/*
 * uc14_test_nbcd_robustness() - An (mode1) and #imm (mode7,reg4) are
 * invalid NBCD destinations.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]171. GUARD: reject An/#imm -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_nbcd_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 15: NBCD robustness [R] ---\n");

    /* -- [DISASM]171. GUARD: reject An/#imm -> DC.W -- */
    /* INTENT[INT-DIS-116 -> TC-DIS-489,490 -> REQ-DIS-046 ->
     *        UFR-HEX-005]:
     * An and #imm are not valid NBCD destinations. */
    uc14_disasm_1w(&tR, 0x48, 0x08); /* NBCD An -> DC.W */
    UC_TEST("[R] (TC-DIS-489) NBCD An -> DC.W", tR.bValid == ST_FALSE);

    uc14_disasm_1w(&tR, 0x48, 0x3C); /* NBCD #imm -> DC.W */
    UC_TEST("[R] (TC-DIS-490) NBCD #imm -> DC.W", tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 16: CHK.W
 * ------------------------------------------------------------------ */

/*
 * uc14_test_chk(void) - CHK.W <ea>,Dn: data-addressing EA source
 * (no An), Dn destination field in bits 11-9.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]173. DISPATCH BRANCH: opcode matches CHK.W pattern
 *      (0x4180 mask) --
 *   -- [DISASM]175. STEP: format EA; DC.W fallback if invalid; RESULT:
 *      assemble "EA,Dn"+format --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_chk(void)
{
    disasm_result_t tR;

    printf("\n--- Group 16: CHK.W [N] ---\n");

    /* -- [DISASM]173. DISPATCH BRANCH: opcode matches CHK.W pattern
     * (0x4180 mask) -- */
    /* -- [DISASM]175. STEP: format EA; DC.W fallback if invalid;
     * RESULT: assemble "EA,Dn"+format -- */
    /* INTENT[INT-DIS-117 -> TC-DIS-491...494 -> REQ-DIS-047 ->
     *        UFR-HEX-005]:
     * CHK.W's Dn destination comes from bits 11-9, the EA source uses
     * data addressing modes only. */
    uc14_disasm_1w(&tR, 0x45, 0x81); /* CHK.W D1,D2 */
    UC_TEST("[N] (TC-DIS-491) CHK.W D1,D2 mnemonic",
            strcmp(tR.szMnemonic, "CHK.W") == 0);
    UC_TEST("[N] (TC-DIS-492) CHK.W D1,D2 operands",
            strcmp(tR.szOperands, "D1,D2") == 0);

    uc14_disasm_1w(&tR, 0x47, 0x90); /* CHK.W (A0),D3 */
    UC_TEST("[N] (TC-DIS-493) CHK.W (A0),D3 mnemonic",
            strcmp(tR.szMnemonic, "CHK.W") == 0);
    UC_TEST("[N] (TC-DIS-494) CHK.W (A0),D3 operands",
            strcmp(tR.szOperands, "(A0),D3") == 0);
}

/* ------------------------------------------------------------------
 * Group 17: CHK.W robustness
 * ------------------------------------------------------------------ */

/*
 * uc14_test_chk_robustness() - An (mode1) is not a valid CHK.W source.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]174. GUARD: reject An source (mode1) -> DC.W --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_chk_robustness(void)
{
    disasm_result_t tR;

    printf("\n--- Group 17: CHK.W robustness [R] ---\n");

    /* -- [DISASM]174. GUARD: reject An source (mode1) -> DC.W -- */
    /* INTENT[INT-DIS-118 -> TC-DIS-495 -> REQ-DIS-047 -> UFR-HEX-005]:
     * An is not a valid CHK.W source. */
    uc14_disasm_1w(&tR, 0x41, 0x88); /* CHK.W A0,D0 -> DC.W */
    UC_TEST("[R] (TC-DIS-495) CHK.W An src -> DC.W", tR.bValid == ST_FALSE);
}

/* ------------------------------------------------------------------
 * Group 18: SBCD
 * ------------------------------------------------------------------ */

/*
 * uc14_test_sbcd() - SBCD Ry,Rx (mode=0) or SBCD -(Ay),-(Ax) (mode=1),
 * checked before disasm_group8()'s OR fallthrough.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]11. DISPATCH BRANCH: group 0x8 -> disasm_group8()
 *      (OR/DIVU/DIVS/SBCD) --
 *   -- [DISASM]181. DISPATCH BRANCH: SBCD pattern (dir=1,sz=0, mode0/1)
 *      before OR fallthrough --
 *   -- [DISASM]182. DISPATCH BRANCH: mode==0 -> Dy,Dx register form,
 *      else -(Ay),-(Ax) memory form --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_sbcd(void)
{
    disasm_result_t tR;

    printf("\n--- Group 18: SBCD [N] ---\n");

    /* -- [DISASM]11. DISPATCH BRANCH: group 0x8 -> disasm_group8()
     * (OR/DIVU/DIVS/SBCD) -- */
    /* -- [DISASM]181. DISPATCH BRANCH: SBCD pattern (dir=1,sz=0,
     * mode0/1) before OR fallthrough -- */
    /* -- [DISASM]182. DISPATCH BRANCH: mode==0 -> Dy,Dx register form,
     * else -(Ay),-(Ax) memory form -- */
    /* INTENT[INT-DIS-119 -> TC-DIS-496...499 -> REQ-DIS-048 ->
     *        UFR-HEX-005]:
     * SBCD's register form (Ry,Rx) and memory predecrement form
     * (-(Ay),-(Ax)) are both checked before disasm_group8() falls
     * through to OR. */
    uc14_disasm_1w(&tR, 0x85, 0x01); /* SBCD D1,D2 */
    UC_TEST("[N] (TC-DIS-496) SBCD D1,D2 mnemonic",
            strcmp(tR.szMnemonic, "SBCD") == 0);
    UC_TEST("[N] (TC-DIS-497) SBCD D1,D2 operands",
            strcmp(tR.szOperands, "D1,D2") == 0);

    uc14_disasm_1w(&tR, 0x85, 0x09); /* SBCD -(A1),-(A2) */
    UC_TEST("[N] (TC-DIS-498) SBCD -(A1),-(A2) mnemonic",
            strcmp(tR.szMnemonic, "SBCD") == 0);
    UC_TEST("[N] (TC-DIS-499) SBCD -(A1),-(A2) operands",
            strcmp(tR.szOperands, "-(A1),-(A2)") == 0);
}

/* ------------------------------------------------------------------
 * Group 19: ABCD
 * ------------------------------------------------------------------ */

/*
 * uc14_test_abcd() - ABCD Ry,Rx (mode=0) or ABCD -(Ay),-(Ax) (mode=1),
 * checked before disasm_groupC()'s AND fallthrough - same pattern as
 * SBCD in group8, one bit8 apart.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]183. DISPATCH BRANCH: ABCD pattern (dir=1,sz=0, mode0/1)
 *      before AND fallthrough --
 *   -- [DISASM]184. DISPATCH BRANCH: mode==0 -> Dy,Dx register form,
 *      else -(Ay),-(Ax) memory form --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_abcd(void)
{
    disasm_result_t tR;

    printf("\n--- Group 19: ABCD [N] ---\n");

    /* -- [DISASM]183. DISPATCH BRANCH: ABCD pattern (dir=1,sz=0,
     * mode0/1) before AND fallthrough -- */
    /* -- [DISASM]184. DISPATCH BRANCH: mode==0 -> Dy,Dx register form,
     * else -(Ay),-(Ax) memory form -- */
    /* INTENT[INT-DIS-120 -> TC-DIS-500...503 -> REQ-DIS-049 ->
     *        UFR-HEX-005]:
     * ABCD's register form and memory predecrement form are both
     * checked before disasm_groupC() falls through to AND - the same
     * pattern as SBCD in disasm_group8(), one bit8 apart. */
    uc14_disasm_1w(&tR, 0xC9, 0x03); /* ABCD D3,D4 */
    UC_TEST("[N] (TC-DIS-500) ABCD D3,D4 mnemonic",
            strcmp(tR.szMnemonic, "ABCD") == 0);
    UC_TEST("[N] (TC-DIS-501) ABCD D3,D4 operands",
            strcmp(tR.szOperands, "D3,D4") == 0);

    uc14_disasm_1w(&tR, 0xC3, 0x08); /* ABCD -(A0),-(A1) */
    UC_TEST("[N] (TC-DIS-502) ABCD -(A0),-(A1) mnemonic",
            strcmp(tR.szMnemonic, "ABCD") == 0);
    UC_TEST("[N] (TC-DIS-503) ABCD -(A0),-(A1) operands",
            strcmp(tR.szOperands, "-(A0),-(A1)") == 0);
}

/* ------------------------------------------------------------------
 * Group 20: MOVEP additional coverage (regression from UC13)
 * ------------------------------------------------------------------ */

/*
 * uc14_test_movep_extra() - MOVEP's dynamic Dn-indexed form was fully
 * tagged/tested in UC13 as disasm_bit_dynamic()'s mode1 branch
 * ([DISASM]129-133, MOVEP.W mem->reg and MOVEP.L reg->mem). This group
 * completes the 2x2 direction/size matrix with MOVEP.W reg->mem and
 * MOVEP.L mem->reg, and one more truncated-buffer case on a different
 * direction/size combination - no new DISASM tags, pure regression
 * continuity on already-tested code.
 *
 * Code Coverage:
 *   disassemble.c (re-citation only - see use_case_13.c for the
 *   original tests of these tags):
 *   -- [DISASM]129. DISPATCH BRANCH: mode1 -> MOVEP (UC14B, not a bit
 *      op) --
 *   -- [DISASM]130. GUARD: <4 bytes remain -> DC.W --
 *   -- [DISASM]132. DISPATCH BRANCH: dir bit -> mem->reg or reg->mem
 *      operand order --
 *   -- [DISASM]133. RESULT: assemble MOVEP operands, format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_movep_extra(void)
{
    disasm_result_t tR;

    printf("\n--- Group 20: MOVEP additional coverage [N][R] ---\n");

    /* -- [DISASM]129. DISPATCH BRANCH: mode1 -> MOVEP (UC14B, not a bit
     * op) -- */
    /* -- [DISASM]132. DISPATCH BRANCH: dir bit -> mem->reg or reg->mem
     * operand order -- */
    /* -- [DISASM]133. RESULT: assemble MOVEP operands, format line -- */
    /* INTENT[INT-DIS-121 -> TC-DIS-504...507 -> REQ-DIS-028 ->
     *        UFR-HEX-005]:
     * MOVEP.W reg->mem and MOVEP.L mem->reg complete the direction/
     * size matrix UC13 started (MOVEP.W mem->reg, MOVEP.L reg->mem). */
    {
        /* MOVEP.W D2,-$2(A1): dir=1,sz=0 */
        static const st_u8_t aBuf[4] = { 0x05, 0x89, 0xFF, 0xFE };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-504) MOVEP.W D2,-$2(A1) mnemonic",
                strcmp(tR.szMnemonic, "MOVEP.W") == 0);
        UC_TEST("[N] (TC-DIS-505) MOVEP.W D2,-$2(A1) operands",
                strcmp(tR.szOperands, "D2,-$2(A1)") == 0);
    }
    {
        /* MOVEP.L $10(A2),D3: dir=0,sz=1 */
        static const st_u8_t aBuf[4] = { 0x07, 0x4A, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-506) MOVEP.L $10(A2),D3 mnemonic",
                strcmp(tR.szMnemonic, "MOVEP.L") == 0);
        UC_TEST("[N] (TC-DIS-507) MOVEP.L $10(A2),D3 operands",
                strcmp(tR.szOperands, "$10(A2),D3") == 0);
    }

    /* -- [DISASM]130. GUARD: <4 bytes remain -> DC.W -- */
    /* INTENT[INT-DIS-122 -> TC-DIS-508 -> REQ-DIS-028 -> UFR-HEX-005]:
     * a truncated buffer on the reg->mem direction also falls back to
     * DC.W (UC13 only exercised this guard on the mem->reg direction). */
    {
        static const st_u8_t aBuf[2] = { 0x05, 0x89 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-508) MOVEP.W reg->mem short buffer -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 21: disasm_range on a small PRG-like fragment
 * ------------------------------------------------------------------ */

/*
 * uc14_test_range() - disasm_range() correctly walks a mixed
 * instruction stream: MOVE.W #1,D0 / TST.W D0 / BEQ.S / NOP / BRA.S
 * (loop) / RTS.
 *
 * Code Coverage:
 *   disassemble.c (re-citation only - disasm_range()'s own loop is
 *   already fully covered by use_case_11.c/12.c/13.c):
 *   -- [DISASM]2. Disassemble each instruction until end of buffer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_range(void)
{
    printf("\n--- Group 21: disasm_range PRG-like fragment [N] ---\n");

    /* -- [DISASM]2. Disassemble each instruction until end of buffer -- */
    /* INTENT[INT-DIS-123 -> TC-DIS-509...516 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * a realistic mix of control-flow and data instructions decodes
     * as 6 lines with correct accumulated addresses. */
    {
        /*
         * $1000: MOVE.W #1,D0   0x30,0x3C,0x00,0x01  (2 words)
         * $1004: TST.W D0       0x4A,0x40            (1 word)
         * $1006: BEQ.S $100C    0x67,0x04            (1 word)
         * $1008: NOP            0x4E,0x71            (1 word)
         * $100A: BRA.S $100A    0x60,0xFE            (1 word, loop)
         * $100C: RTS            0x4E,0x75            (1 word)
         */
        static const st_u8_t aBuf[14] =
        {
            0x30, 0x3C, 0x00, 0x01,
            0x4A, 0x40,
            0x67, 0x04,
            0x4E, 0x71,
            0x60, 0xFE,
            0x4E, 0x75
        };
        disasm_result_t aR[8];
        size_t          uiN = 0;

        memset(aR, 0, sizeof(aR));
        disasm_range(aBuf, sizeof(aBuf), 0x1000, aR, 8, &uiN);
        UC_TEST("[N] (TC-DIS-509) fragment -> 6 lines", uiN == 6);
        UC_TEST("[N] (TC-DIS-510) line0 = MOVE.W",
                strcmp(aR[0].szMnemonic, "MOVE.W") == 0);
        UC_TEST("[N] (TC-DIS-511) line1 = TST.W",
                strcmp(aR[1].szMnemonic, "TST.W") == 0);
        UC_TEST("[N] (TC-DIS-512) line2 BEQ.S ops",
                strcmp(aR[2].szOperands, "$00100C") == 0);
        UC_TEST("[N] (TC-DIS-513) line3 = NOP",
                strcmp(aR[3].szMnemonic, "NOP") == 0);
        UC_TEST("[N] (TC-DIS-514) line4 BRA.S ops",
                strcmp(aR[4].szOperands, "$00100A") == 0);
        UC_TEST("[N] (TC-DIS-515) line5 = RTS",
                strcmp(aR[5].szMnemonic, "RTS") == 0);
        UC_TEST("[N] (TC-DIS-516) line5 addr = $100C",
                aR[5].uiAddr == 0x100C);
    }
}

/* ------------------------------------------------------------------
 * Group 22: UC11/UC12/UC13 regression
 * ------------------------------------------------------------------ */

/*
 * uc14_test_regression() - MOVEQ (UC11), ADD.W (UC12), and ASL.W
 * (UC13) still decode correctly after UC14's changes to disassemble.c.
 *
 * Code Coverage:
 *   None (regression continuity only).
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_regression(void)
{
    disasm_result_t tR;

    printf("\n--- Group 22: UC11/UC12/UC13 regression [N] ---\n");

    uc14_disasm_1w(&tR, 0x70, 0x2A); /* MOVEQ #42,D0 */
    UC_TEST("[N] (TC-DIS-517) MOVEQ (regression) mnemonic",
            strcmp(tR.szMnemonic, "MOVEQ") == 0);

    uc14_disasm_1w(&tR, 0xD2, 0x40); /* ADD.W D0,D1 */
    UC_TEST("[N] (TC-DIS-518) ADD.W (regression) mnemonic",
            strcmp(tR.szMnemonic, "ADD.W") == 0);

    uc14_disasm_1w(&tR, 0xE5, 0x43); /* ASL.W #2,D3 */
    UC_TEST("[N] (TC-DIS-519) ASL.W (regression) mnemonic",
            strcmp(tR.szMnemonic, "ASL.W") == 0);
}

/* ------------------------------------------------------------------
 * Group 23: Robustness - NULL parameters
 * ------------------------------------------------------------------ */

/*
 * uc14_test_robustness() - NULL pBuf/ptResult/ptResults -> ST_ERROR.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_robustness(void)
{
    disasm_result_t tR;
    st_error_t      eRet;
    size_t          uiLines = 0;

    printf("\n--- Group 23: Robustness [R] ---\n");

    /* -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR -- */
    /* INTENT[INT-DIS-125 -> TC-DIS-520...522 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * disasm_one()/disasm_range() reject NULL pBuf/ptResult/ptResults
     * with ST_ERROR. */
    eRet = disasm_one(NULL, 4, 0x1000, &tR);
    UC_TEST("[R] (TC-DIS-520) disasm_one(NULL buf) -> ST_ERROR",
            eRet == ST_ERROR);

    {
        static const st_u8_t aBuf[2] = { 0x4E, 0x75 };
        eRet = disasm_one(aBuf, 2, 0x1000, NULL);
        UC_TEST("[R] (TC-DIS-521) disasm_one(NULL result) -> ST_ERROR",
                eRet == ST_ERROR);
    }

    {
        static const st_u8_t aBuf[2] = { 0x4E, 0x75 };
        eRet = disasm_range(aBuf, 2, 0x1000, NULL, 1, &uiLines);
        UC_TEST("[R] (TC-DIS-522) disasm_range(NULL results) -> "
                "ST_ERROR",
                eRet == ST_ERROR);
    }
}

/* ------------------------------------------------------------------
 * Group 24: targets outside the 24-bit address space
 * ------------------------------------------------------------------ */

/*
 * uc14_disasm_2w() - disassemble a 2-word instruction at uiAddr.
 *
 * Parameters:
 *   ptOut  [out] : result
 *   uiAddr [in]  : address of the instruction
 *   uOpc   [in]  : opcode word
 *   uExt   [in]  : extension word
 *
 * Returns:
 *   Void
 */
static void uc14_disasm_2w(disasm_result_t *ptOut, st_u32_t uiAddr,
                           st_u16_t uOpc, st_u16_t uExt)
{
    st_u8_t aBuf[4];

    aBuf[0] = (st_u8_t)(uOpc >> 8);
    aBuf[1] = (st_u8_t)(uOpc & 0xFF);
    aBuf[2] = (st_u8_t)(uExt >> 8);
    aBuf[3] = (st_u8_t)(uExt & 0xFF);
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 4, uiAddr, ptOut);
}

/*
 * uc14_test_target_32bit() - a PC-relative or branch target that the
 * signed sum PC + displacement puts below 0 (or above $FFFFFF) is shown
 * in its 32-bit form so that the line reassembles directly: until
 * 2026-11-11 it was masked to 24 bits ($FF8854 for *-32766 at $852),
 * which an assembler computing in 32 bits turns into an out-of-range
 * displacement (found by use_case_15.c, decision Tonton Marcel). The
 * same helper serves Bcc.W/Bcc.S ([DISASM]147/148), DBcc ([DISASM]178),
 * d16(PC) and d8(PC,Xn) ([DISASM]34/35).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]190. DISPATCH BRANCH: 0 <= target <= $FFFFFF -> $XXXXXX,
 *      else 32-bit $XXXXXXXX --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc14_test_target_32bit(void)
{
    disasm_result_t tR;

    printf("\n--- Group 24: targets outside the 24-bit space [N][R] ---\n");

    /* -- [DISASM]190. DISPATCH BRANCH: 0 <= target <= $FFFFFF -> $XXXXXX,
     * else 32-bit $XXXXXXXX -- */
    /* INTENT[INT-DIS-135 -> TC-DIS-568...575 -> REQ-DIS-035,036 ->
     *        UFR-HEX-005]:
     * a target with 0 <= target <= $FFFFFF is printed $XXXXXX, else
     * (below 0, or $1000000 above it) in its 32-bit form $XXXXXXXX, for
     * every instruction that resolves a target: Bcc.W, Bcc.S, DBcc,
     * d16(PC), d8(PC,Xn). */
    uc14_disasm_2w(&tR, 0x852u, 0x6000, 0x8000);   /* BRA.W *-32766  */
    UC_TEST("[N] (TC-DIS-568) BRA.W at $852 disp -32768 -> $FFFF8854",
            strcmp(tR.szOperands, "$FFFF8854") == 0);
    uc14_disasm_2w(&tR, 0x0u, 0x60FC, 0x0000);     /* BRA.S *-2      */
    UC_TEST("[N] (TC-DIS-569) BRA.S at $0 disp -4 -> $FFFFFFFE",
            strcmp(tR.szMnemonic, "BRA.S") == 0
            && strcmp(tR.szOperands, "$FFFFFFFE") == 0);
    uc14_disasm_2w(&tR, 0x852u, 0x51C8, 0x8000);   /* DBRA D0,*-32766 */
    UC_TEST("[N] (TC-DIS-570) DBRA at $852 disp -32768 -> "
            "D0,$FFFF8854",
            strcmp(tR.szOperands, "D0,$FFFF8854") == 0);
    uc14_disasm_2w(&tR, 0x852u, 0x47FA, 0x8000);   /* LEA d16(PC),A3 */
    UC_TEST("[N] (TC-DIS-571) LEA d16(PC) at $852 disp -32768 -> "
            "$FFFF8854(PC),A3",
            strcmp(tR.szOperands, "$FFFF8854(PC),A3") == 0);
    uc14_disasm_2w(&tR, 0x0u, 0x41FB, 0x0080);     /* LEA d8(PC,D0.W) */
    UC_TEST("[N] (TC-DIS-572) LEA d8(PC,D0.W) at $0 disp -128 -> "
            "$FFFFFF82(PC,D0.W),A0",
            strcmp(tR.szOperands, "$FFFFFF82(PC,D0.W),A0") == 0);
    uc14_disasm_2w(&tR, 0x0u, 0x60FE, 0x0000);     /* BRA.S *+0      */
    UC_TEST("[R] (TC-DIS-573) BRA.S at $0 disp -2 -> $000000 (lower "
            "bound)",
            strcmp(tR.szOperands, "$000000") == 0);
    uc14_disasm_2w(&tR, 0xFFF000u, 0x6000, 0x0FFC);
    UC_TEST("[R] (TC-DIS-574) BRA.W to $FFFFFE -> 6 digits (upper "
            "bound)",
            strcmp(tR.szOperands, "$FFFFFE") == 0);
    uc14_disasm_2w(&tR, 0xFFF000u, 0x6000, 0x0FFE);
    UC_TEST("[R] (TC-DIS-575) BRA.W to $1000000 -> $01000000 (above "
            "24 bits)",
            strcmp(tR.szOperands, "$01000000") == 0);
}

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC14" };

    printf("================================================================\n");
    printf(" ST4Ever UC14 - 68000 disassembler: control flow, MOVEM,\n"
           " Scc/DBcc, NBCD/CHK/SBCD/ABCD\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC14) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc14_test_no_operand_trap();
        uc14_test_link_unlk();
        uc14_test_jsr_jmp();
        uc14_test_stop_and_unmatched();
        uc14_test_bra_bsr();
        uc14_test_bcc();
        uc14_test_movem_store();
        uc14_test_movem_load();
        uc14_test_movem_robustness();
        uc14_test_scc();
        uc14_test_scc_robustness();
        uc14_test_dbcc();
        uc14_test_dbcc_robustness();
        uc14_test_nbcd();
        uc14_test_nbcd_robustness();
        uc14_test_chk();
        uc14_test_chk_robustness();
        uc14_test_sbcd();
        uc14_test_abcd();
        uc14_test_movep_extra();
        uc14_test_range();
        uc14_test_regression();
        uc14_test_robustness();
        uc14_test_target_32bit();
    } else printf("  [SKIP] (UC14) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC14 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC14 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
