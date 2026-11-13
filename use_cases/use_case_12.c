/*
 * use_case_12.c - UC12: 68000 disassembler - ADD/SUB/CMP/MUL/DIV/AND/OR/
 *                       EOR/NOT/NEG + ADDQ/SUBQ/ADDX/SUBX/ADDI/SUBI/CMPI/
 *                       ANDI/ORI/EORI/TST/EXT
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-DIS-NNN -> TC-DIS-NNN -> REQ-DIS-NNN -> UFR-HEX-005]
 *
 * Test Strategy: same as use_case_11.c - disassemble.c is stateless
 * (disasm_one()/disasm_range() only), main() bootstraps ST4Ever_init()
 * for the standard trace/log setup + one UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX),
 * every test group calls disasm_one()/disasm_range() directly.
 *
 * DISASM tag scope for this UC: disasm_dreg_ea()/disasm_x_a()/
 * disasm_addq_subq()/disasm_addx_subx()/disasm_imm_ea()/disasm_mul_div()/
 * disasm_cmpm() (the shared UC12 arithmetic helpers), the NEGX/NEG/NOT/
 * TST/EXT.W/EXT.L branches of disasm_misc4(), the ORI/ANDI/SUBI/ADDI/
 * EORI/CMPI dispatch cases of disasm_group0() (its bit-op cases are
 * UC13 scope), the sz!=3 ADDQ/SUBQ dispatch of disasm_group5() (its
 * Scc/DBcc branches are UC14A scope), and the ADD/SUB/CMP/AND/OR/MUL/
 * DIV dispatch branches of disasm_group8()/group9()/groupB()/groupC()/
 * groupD() (their SBCD/ABCD/EXG branches are UC11/UC14B scope, already
 * tagged or left for later).
 *
 * TEST MATRIX - UC12:
 *   [N] Nominal    : 47 tests - ORI/ANDI/SUBI/ADDI/EORI/CMPI incl.
 *                               CCR/SR special-case(24), ADDQ/SUBQ(9),
 *                               ADD/SUB/CMP(14), ADDA/SUBA/CMPA(8),
 *                               ADDX/SUBX(6), AND/OR/EOR(8),
 *                               MULU/MULS/DIVU/DIVS(8), NEG/NOT/NEGX/
 *                               TST/EXT(19), NOT sz==3 MOVE.W D0,SR(1),
 *                               CMPM(2), disasm_range PRG sequence(9),
 *                               UC11 regression(2)
 *   [R] Robustness :  9 tests - NULL params, reserved sz==3 (imm_ea),
 *                               NOT sz==3/mode1 reject, NEGX/TST sz==3
 *                               own branches, ADAPTED UC14A/UC14B
 *                               neighbor-branch smoke checks
 *   [S] Skipped    :  0 tests - all headless
 *
 * Code Coverage: disassemble.c [DISASM]68-119 (this UC's own scope),
 * plus re-citations of [DISASM]1,2,3,13 (disasm_range/disasm_one,
 * already tagged in UC11).
 *
 * Traceability:
 *   INT-DIS-044..082 -> TC-DIS-140..260 -> REQ-DIS-015..023 ->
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
static void uc12_disasm_1w(disasm_result_t *ptOut, st_u8_t b0, st_u8_t b1)
{
    st_u8_t aBuf[2];

    aBuf[0] = b0;
    aBuf[1] = b1;
    memset(ptOut, 0, sizeof(*ptOut));
    disasm_one(aBuf, 2, 0x1000, ptOut);
}

/* ------------------------------------------------------------------
 * Group 1: Immediate arithmetic (group 0x0 dispatch + disasm_imm_ea)
 * ------------------------------------------------------------------ */

/*
 * uc12_test_imm_ea() - immediate-to-EA instructions use the correct
 * mnemonic, size suffix, and immediate formatting; mode7/reg4 in the
 * destination field is the CCR (byte)/SR (word) special case; size
 * field 3 is reserved.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]102. DISPATCH BRANCH: nibble 0x6 -> ADDI --
 *   -- [DISASM]91. GUARD: sz==3 (reserved size field) -> DC.W --
 *   -- [DISASM]92. STEP: format the immediate source (mode7/reg4);
 *      DC.W fallback if invalid --
 *   -- [DISASM]93. DISPATCH BRANCH: dest mode7/reg4 -> CCR/SR
 *      special-case, else a normal EA --
 *   -- [DISASM]94. STEP: format the dest EA; DC.W fallback if
 *      invalid --
 *   -- [DISASM]95. RESULT: assemble "imm,dst" operands, format line --
 *   -- [DISASM]101. DISPATCH BRANCH: nibble 0x4 -> SUBI --
 *   -- [DISASM]104. DISPATCH BRANCH: nibble 0xC -> CMPI --
 *   -- [DISASM]99. DISPATCH BRANCH: nibble 0x0 -> ORI --
 *   -- [DISASM]100. DISPATCH BRANCH: nibble 0x2 -> ANDI --
 *   -- [DISASM]103. DISPATCH BRANCH: nibble 0xA -> EORI --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_imm_ea(void)
{
    disasm_result_t tR;

    printf("\n--- Group 1: Immediate arithmetic [N] ---\n");

    /* -- [DISASM]102. DISPATCH BRANCH: nibble 0x6 -> ADDI -- */
    /* -- [DISASM]91. GUARD: sz==3 (reserved size field) -> DC.W -- */
    /* -- [DISASM]92. STEP: format the immediate source (mode7/reg4);
     * DC.W fallback if invalid -- */
    /* -- [DISASM]93. DISPATCH BRANCH: dest mode7/reg4 -> CCR/SR
     * special-case, else a normal EA -- */
    /* -- [DISASM]94. STEP: format the dest EA; DC.W fallback if
     * invalid -- */
    /* -- [DISASM]95. RESULT: assemble "imm,dst" operands, format line -- */
    /* INTENT[INT-DIS-044 -> TC-DIS-140...145 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * ADDI.B/W to Dn shows the correct size suffix and immediate/dest
     * operands (Dn is a normal, non-CCR/SR destination). */
    {
        static const st_u8_t aBuf[4] = { 0x06, 0x00, 0x00, 0x42 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-140) ADDI.B #$42,D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-141) ADDI.B #$42,D0 mnemonic",
                strcmp(tR.szMnemonic, "ADDI.B") == 0);
        UC_TEST("[N] (TC-DIS-142) ADDI.B #$42,D0 operands",
                strcmp(tR.szOperands, "#$42,D0") == 0);
    }
    {
        static const st_u8_t aBuf[4] = { 0x06, 0x41, 0x12, 0x34 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-143) ADDI.W #$1234,D1 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-144) ADDI.W #$1234,D1 mnemonic",
                strcmp(tR.szMnemonic, "ADDI.W") == 0);
        UC_TEST("[N] (TC-DIS-145) ADDI.W #$1234,D1 operands",
                strcmp(tR.szOperands, "#$1234,D1") == 0);
    }

    /* -- [DISASM]101. DISPATCH BRANCH: nibble 0x4 -> SUBI -- */
    /* INTENT[INT-DIS-045 -> TC-DIS-146...148 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * SUBI.W to Dn. */
    {
        static const st_u8_t aBuf[4] = { 0x04, 0x40, 0x00, 0x01 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-146) SUBI.W #$0001,D0 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-147) SUBI.W #$0001,D0 mnemonic",
                strcmp(tR.szMnemonic, "SUBI.W") == 0);
        UC_TEST("[N] (TC-DIS-148) SUBI.W #$0001,D0 operands",
                strcmp(tR.szOperands, "#$0001,D0") == 0);
    }

    /* -- [DISASM]104. DISPATCH BRANCH: nibble 0xC -> CMPI -- */
    /* INTENT[INT-DIS-046 -> TC-DIS-149...151 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * CMPI.L with a 32-bit immediate (2 extension words). */
    {
        static const st_u8_t aBuf[6] = { 0x0C, 0x80, 0x12, 0x34, 0x56, 0x78 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-149) CMPI.L #imm32,D0 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-150) CMPI.L #imm32,D0 mnemonic",
                strcmp(tR.szMnemonic, "CMPI.L") == 0);
        UC_TEST("[N] (TC-DIS-151) CMPI.L #imm32,D0 operands",
                strcmp(tR.szOperands, "#$12345678,D0") == 0);
    }

    /* -- [DISASM]99. DISPATCH BRANCH: nibble 0x0 -> ORI -- */
    /* INTENT[INT-DIS-047 -> TC-DIS-152...154 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * ORI.W to a memory destination ((A0), not Dn/CCR/SR). */
    {
        static const st_u8_t aBuf[4] = { 0x00, 0x50, 0x00, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-152) ORI.W #$00FF,(A0) wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-153) ORI.W #$00FF,(A0) mnemonic",
                strcmp(tR.szMnemonic, "ORI.W") == 0);
        UC_TEST("[N] (TC-DIS-154) ORI.W #$00FF,(A0) operands",
                strcmp(tR.szOperands, "#$00FF,(A0)") == 0);
    }

    /* -- [DISASM]100. DISPATCH BRANCH: nibble 0x2 -> ANDI -- */
    /* INTENT[INT-DIS-048 -> TC-DIS-155...157 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * ANDI.B to Dn. */
    {
        static const st_u8_t aBuf[4] = { 0x02, 0x03, 0x00, 0x0F };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-155) ANDI.B #$0F,D3 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-156) ANDI.B #$0F,D3 mnemonic",
                strcmp(tR.szMnemonic, "ANDI.B") == 0);
        UC_TEST("[N] (TC-DIS-157) ANDI.B #$0F,D3 operands",
                strcmp(tR.szOperands, "#$0F,D3") == 0);
    }

    /* -- [DISASM]103. DISPATCH BRANCH: nibble 0xA -> EORI -- */
    /* INTENT[INT-DIS-049 -> TC-DIS-158...160 -> REQ-DIS-015 ->
     *        UFR-HEX-005]:
     * EORI.W to Dn. */
    {
        static const st_u8_t aBuf[4] = { 0x0A, 0x47, 0xFF, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-158) EORI.W #$FFFF,D7 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-159) EORI.W #$FFFF,D7 mnemonic",
                strcmp(tR.szMnemonic, "EORI.W") == 0);
        UC_TEST("[N] (TC-DIS-160) EORI.W #$FFFF,D7 operands",
                strcmp(tR.szOperands, "#$FFFF,D7") == 0);
    }

    /* -- [DISASM]93. DISPATCH BRANCH: dest mode7/reg4 -> CCR/SR
     * special-case, else a normal EA -- */
    /* INTENT[INT-DIS-050 -> TC-DIS-161...163 -> REQ-DIS-016 ->
     *        UFR-HEX-005]:
     * ORI.B #imm,CCR is the mode7/reg4 dest CCR special case
     * (classic "ORI to CCR" opcode 0x003C). */
    {
        static const st_u8_t aBuf[4] = { 0x00, 0x3C, 0x00, 0x01 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-161) ORI.B #imm,CCR wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-162) ORI.B #imm,CCR mnemonic",
                strcmp(tR.szMnemonic, "ORI.B") == 0);
        UC_TEST("[N] (TC-DIS-163) ORI.B #imm,CCR operands",
                strcmp(tR.szOperands, "#$01,CCR") == 0);
    }

    /* -- [DISASM]93. DISPATCH BRANCH: dest mode7/reg4 -> CCR/SR
     * special-case, else a normal EA -- */
    /* INTENT[INT-DIS-051 -> TC-DIS-164...166 -> REQ-DIS-016 ->
     *        UFR-HEX-005]:
     * ANDI.W #imm,SR is the mode7/reg4 dest SR special case
     * (classic "ANDI to SR" opcode 0x027C). */
    {
        static const st_u8_t aBuf[4] = { 0x02, 0x7C, 0xF8, 0xFF };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-164) ANDI.W #imm,SR wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-165) ANDI.W #imm,SR mnemonic",
                strcmp(tR.szMnemonic, "ANDI.W") == 0);
        UC_TEST("[N] (TC-DIS-166) ANDI.W #imm,SR operands",
                strcmp(tR.szOperands, "#$F8FF,SR") == 0);
    }

    /* -- [DISASM]91. GUARD: sz==3 (reserved size field) -> DC.W -- */
    /* INTENT[INT-DIS-052 -> TC-DIS-167 -> REQ-DIS-016 -> UFR-HEX-005]:
     * size field 3 (reserved) on any immediate-to-EA opcode -> DC.W. */
    {
        /* SUBI with sz=3 (reserved): nibble=0x4, sz bits=11 */
        static const st_u8_t aBuf[2] = { 0x04, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-167) immediate-EA sz==3 -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 2: ADDQ / SUBQ
 * ------------------------------------------------------------------ */

/*
 * uc12_test_addq_subq() - ADDQ/SUBQ show immediate as decimal (1-8);
 * 0 in the opcode field means 8. size field 3 never reaches
 * disasm_addq_subq() at all (disasm_group5() diverts it to Scc/DBcc).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]105. DISPATCH BRANCH: sz!=3 -> disasm_addq_subq() --
 *   -- [DISASM]87. STEP: format EA operand; DC.W fallback if invalid --
 *   -- [DISASM]88. RESULT: assemble "#data,EA" (decimal), format line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_addq_subq(void)
{
    disasm_result_t tR;

    printf("\n--- Group 2: ADDQ / SUBQ [N] ---\n");

    /* -- [DISASM]105. DISPATCH BRANCH: sz!=3 -> disasm_addq_subq() -- */
    /* -- [DISASM]87. STEP: format EA operand; DC.W fallback if invalid -- */
    /* -- [DISASM]88. RESULT: assemble "#data,EA" (decimal), format
     * line -- */
    /* INTENT[INT-DIS-053 -> TC-DIS-168...175 -> REQ-DIS-017 ->
     *        UFR-HEX-005]:
     * ADDQ/SUBQ show the 3-bit immediate as decimal; 0 in the opcode
     * field means 8. */
    uc12_disasm_1w(&tR, 0x58, 0x40); /* ADDQ.W #4,D0 */
    UC_TEST("[N] (TC-DIS-168) ADDQ.W #4,D0 mnemonic",
            strcmp(tR.szMnemonic, "ADDQ.W") == 0);
    UC_TEST("[N] (TC-DIS-169) ADDQ.W #4,D0 operands",
            strcmp(tR.szOperands, "#4,D0") == 0);

    uc12_disasm_1w(&tR, 0x52, 0x88); /* ADDQ.L #1,A0 */
    UC_TEST("[N] (TC-DIS-170) ADDQ.L #1,A0 mnemonic",
            strcmp(tR.szMnemonic, "ADDQ.L") == 0);
    UC_TEST("[N] (TC-DIS-171) ADDQ.L #1,A0 operands",
            strcmp(tR.szOperands, "#1,A0") == 0);

    uc12_disasm_1w(&tR, 0x50, 0x10); /* ADDQ.B #8,(A0) - data=0 means 8 */
    UC_TEST("[N] (TC-DIS-172) ADDQ.B #8,(A0) operands",
            strcmp(tR.szOperands, "#8,(A0)") == 0);

    uc12_disasm_1w(&tR, 0x55, 0x45); /* SUBQ.W #2,D5 */
    UC_TEST("[N] (TC-DIS-173) SUBQ.W #2,D5 mnemonic",
            strcmp(tR.szMnemonic, "SUBQ.W") == 0);
    UC_TEST("[N] (TC-DIS-174) SUBQ.W #2,D5 operands",
            strcmp(tR.szOperands, "#2,D5") == 0);

    uc12_disasm_1w(&tR, 0x59, 0x89); /* SUBQ.L #4,A1 */
    UC_TEST("[N] (TC-DIS-175) SUBQ.L #4,A1 operands",
            strcmp(tR.szOperands, "#4,A1") == 0);

    /* ADAPTED: UC14A - 0x51C0 (group5 cond=1 sz=3 mode=0) decodes as
     * SF D0, a neighboring branch of the same dispatch this group
     * exercises - confirms ADDQ/SUBQ's sz!=3 diversion doesn't swallow
     * the sz==3 Scc/DBcc territory. No DISASM tag of this UC's own
     * scope documents SF itself (UC14A). */
    {
        static const st_u8_t aBuf[2] = { 0x51, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-176) 0x51C0 = SF D0 ADAPTED(UC14A)",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "SF") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 3: ADD / SUB / CMP (register <-> EA)
 * ------------------------------------------------------------------ */

/*
 * uc12_test_add_sub_cmp() - ADD/SUB/CMP in both directions (EA->Dn and
 * Dn->EA), dispatched from groups 0xD/0x9/0xB via the shared
 * disasm_dreg_ea() helper.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]119. RESULT: fallthrough -> disasm_dreg_ea() ADD --
 *   -- [DISASM]82. STEP: format EA operand; DC.W fallback if invalid --
 *   -- [DISASM]83. DISPATCH BRANCH: iDir==0 -> "EA,Dn", else "Dn,EA" --
 *   -- [DISASM]110. RESULT: fallthrough -> disasm_dreg_ea() SUB --
 *   -- [DISASM]114. RESULT: dir==0 -> disasm_dreg_ea() CMP --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_add_sub_cmp(void)
{
    disasm_result_t tR;

    printf("\n--- Group 3: ADD / SUB / CMP [N] ---\n");

    /* -- [DISASM]119. RESULT: fallthrough -> disasm_dreg_ea() ADD -- */
    /* -- [DISASM]82. STEP: format EA operand; DC.W fallback if invalid -- */
    /* -- [DISASM]83. DISPATCH BRANCH: iDir==0 -> "EA,Dn", else "Dn,EA" -- */
    /* INTENT[INT-DIS-054 -> TC-DIS-177...180 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * ADD.W both directions (EA->Dn and Dn->EA). */
    uc12_disasm_1w(&tR, 0xD2, 0x40); /* ADD.W D0,D1 (EA->Dn) */
    UC_TEST("[N] (TC-DIS-177) ADD.W D0,D1 (EA->Dn) mnemonic",
            strcmp(tR.szMnemonic, "ADD.W") == 0);
    UC_TEST("[N] (TC-DIS-178) ADD.W D0,D1 (EA->Dn) operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc12_disasm_1w(&tR, 0xD1, 0x50); /* ADD.W D0,(A0) (Dn->EA) */
    UC_TEST("[N] (TC-DIS-179) ADD.W D0,(A0) (Dn->EA) mnemonic",
            strcmp(tR.szMnemonic, "ADD.W") == 0);
    UC_TEST("[N] (TC-DIS-180) ADD.W D0,(A0) (Dn->EA) operands",
            strcmp(tR.szOperands, "D0,(A0)") == 0);

    /* -- [DISASM]110. RESULT: fallthrough -> disasm_dreg_ea() SUB -- */
    /* INTENT[INT-DIS-055 -> TC-DIS-181,182 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * SUB.L (EA->Dn). */
    uc12_disasm_1w(&tR, 0x9A, 0x83); /* SUB.L D3,D5 (EA->Dn) */
    UC_TEST("[N] (TC-DIS-181) SUB.L D3,D5 (EA->Dn) mnemonic",
            strcmp(tR.szMnemonic, "SUB.L") == 0);
    UC_TEST("[N] (TC-DIS-182) SUB.L D3,D5 (EA->Dn) operands",
            strcmp(tR.szOperands, "D3,D5") == 0);

    /* -- [DISASM]114. RESULT: dir==0 -> disasm_dreg_ea() CMP -- */
    /* INTENT[INT-DIS-056 -> TC-DIS-183,184 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * CMP.B (EA->Dn only - CMP has no Dn->EA direction). */
    uc12_disasm_1w(&tR, 0xB4, 0x10); /* CMP.B (A0),D2 */
    UC_TEST("[N] (TC-DIS-183) CMP.B (A0),D2 mnemonic",
            strcmp(tR.szMnemonic, "CMP.B") == 0);
    UC_TEST("[N] (TC-DIS-184) CMP.B (A0),D2 operands",
            strcmp(tR.szOperands, "(A0),D2") == 0);

    /* -- [DISASM]82. STEP: format EA operand; DC.W fallback if invalid -- */
    /* INTENT[INT-DIS-057 -> TC-DIS-185...187 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * ADD.L with an immediate source (2 extension words) - a second
     * exercise of disasm_dreg_ea()'s EA formatting via mode7/reg4,
     * independent from disasm_imm_ea()'s own ADDI path. */
    {
        static const st_u8_t aBuf[6] = { 0xD0, 0xBC, 0x12, 0x34, 0x56, 0x78 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 6, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-185) ADD.L #imm32,D0 wordCount",
                tR.iWordCount == 3);
        UC_TEST("[N] (TC-DIS-186) ADD.L #imm32,D0 mnemonic",
                strcmp(tR.szMnemonic, "ADD.L") == 0);
        UC_TEST("[N] (TC-DIS-187) ADD.L #imm32,D0 operands",
                strcmp(tR.szOperands, "#$12345678,D0") == 0);
    }

    /* -- [DISASM]82. STEP: format EA operand; DC.W fallback if invalid -- */
    /* INTENT[INT-DIS-058 -> TC-DIS-188...190 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * SUB.W with a d16(An) source (1 extension word). */
    {
        static const st_u8_t aBuf[4] = { 0x92, 0x68, 0x00, 0x10 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-188) SUB.W $10(A0),D1 wordCount",
                tR.iWordCount == 2);
        UC_TEST("[N] (TC-DIS-189) SUB.W $10(A0),D1 mnemonic",
                strcmp(tR.szMnemonic, "SUB.W") == 0);
        UC_TEST("[N] (TC-DIS-190) SUB.W $10(A0),D1 operands",
                strcmp(tR.szOperands, "$10(A0),D1") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 4: ADDA / SUBA / CMPA
 * ------------------------------------------------------------------ */

/*
 * uc12_test_x_a(void) - ADDA/SUBA/CMPA: An destination, EA source,
 * word or long.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]117. DISPATCH BRANCH: sz==3 -> disasm_x_a() ADDA --
 *   -- [DISASM]84. STEP: format EA operand; DC.W fallback if invalid --
 *   -- [DISASM]85. RESULT: assemble "EA,An" operands, format line --
 *   -- [DISASM]108. DISPATCH BRANCH: sz==3 -> disasm_x_a() SUBA --
 *   -- [DISASM]111. DISPATCH BRANCH: sz==3 -> disasm_x_a() CMPA --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_x_a(void)
{
    disasm_result_t tR;

    printf("\n--- Group 4: ADDA / SUBA / CMPA [N] ---\n");

    /* -- [DISASM]117. DISPATCH BRANCH: sz==3 -> disasm_x_a() ADDA -- */
    /* -- [DISASM]84. STEP: format EA operand; DC.W fallback if invalid -- */
    /* -- [DISASM]85. RESULT: assemble "EA,An" operands, format line -- */
    /* INTENT[INT-DIS-059 -> TC-DIS-191...194 -> REQ-DIS-019 ->
     *        UFR-HEX-005]:
     * ADDA.W/L: An destination, EA source. */
    uc12_disasm_1w(&tR, 0xD2, 0xC0); /* ADDA.W D0,A1 */
    UC_TEST("[N] (TC-DIS-191) ADDA.W D0,A1 mnemonic",
            strcmp(tR.szMnemonic, "ADDA.W") == 0);
    UC_TEST("[N] (TC-DIS-192) ADDA.W D0,A1 operands",
            strcmp(tR.szOperands, "D0,A1") == 0);

    uc12_disasm_1w(&tR, 0xD3, 0xD0); /* ADDA.L (A0),A1 */
    UC_TEST("[N] (TC-DIS-193) ADDA.L (A0),A1 mnemonic",
            strcmp(tR.szMnemonic, "ADDA.L") == 0);
    UC_TEST("[N] (TC-DIS-194) ADDA.L (A0),A1 operands",
            strcmp(tR.szOperands, "(A0),A1") == 0);

    /* -- [DISASM]108. DISPATCH BRANCH: sz==3 -> disasm_x_a() SUBA -- */
    /* INTENT[INT-DIS-060 -> TC-DIS-195,196 -> REQ-DIS-019 ->
     *        UFR-HEX-005]:
     * SUBA.W. */
    uc12_disasm_1w(&tR, 0x90, 0xC0); /* SUBA.W D0,A0 */
    UC_TEST("[N] (TC-DIS-195) SUBA.W D0,A0 mnemonic",
            strcmp(tR.szMnemonic, "SUBA.W") == 0);
    UC_TEST("[N] (TC-DIS-196) SUBA.W D0,A0 operands",
            strcmp(tR.szOperands, "D0,A0") == 0);

    /* -- [DISASM]111. DISPATCH BRANCH: sz==3 -> disasm_x_a() CMPA -- */
    /* INTENT[INT-DIS-061 -> TC-DIS-197,198 -> REQ-DIS-019 ->
     *        UFR-HEX-005]:
     * CMPA.L. */
    uc12_disasm_1w(&tR, 0xB7, 0xC7); /* CMPA.L D7,A3 */
    UC_TEST("[N] (TC-DIS-197) CMPA.L D7,A3 mnemonic",
            strcmp(tR.szMnemonic, "CMPA.L") == 0);
    UC_TEST("[N] (TC-DIS-198) CMPA.L D7,A3 operands",
            strcmp(tR.szOperands, "D7,A3") == 0);
}

/* ------------------------------------------------------------------
 * Group 5: ADDX / SUBX
 * ------------------------------------------------------------------ */

/*
 * uc12_test_addx_subx() - ADDX/SUBX in register (Dx,Dy) and memory
 * predecrement (-(Ax),-(Ay)) forms.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]118. DISPATCH BRANCH: ADDX pattern ->
 *      disasm_addx_subx() --
 *   -- [DISASM]89. STEP: decode dst/sz/bMem/src fields, init result --
 *   -- [DISASM]90. DISPATCH BRANCH: bMem -> "-(Ax),-(Ay)", else
 *      "Dx,Dy" --
 *   -- [DISASM]109. DISPATCH BRANCH: SUBX pattern ->
 *      disasm_addx_subx() --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_addx_subx(void)
{
    disasm_result_t tR;

    printf("\n--- Group 5: ADDX / SUBX [N] ---\n");

    /* -- [DISASM]118. DISPATCH BRANCH: ADDX pattern ->
     * disasm_addx_subx() -- */
    /* -- [DISASM]89. STEP: decode dst/sz/bMem/src fields, init result -- */
    /* -- [DISASM]90. DISPATCH BRANCH: bMem -> "-(Ax),-(Ay)", else
     * "Dx,Dy" -- */
    /* INTENT[INT-DIS-062 -> TC-DIS-199,200 -> REQ-DIS-020 ->
     *        UFR-HEX-005]:
     * ADDX.W register form (Dx,Dy). */
    uc12_disasm_1w(&tR, 0xD3, 0x40); /* ADDX.W D0,D1 */
    UC_TEST("[N] (TC-DIS-199) ADDX.W D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "ADDX.W") == 0);
    UC_TEST("[N] (TC-DIS-200) ADDX.W D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    /* -- [DISASM]90. DISPATCH BRANCH: bMem -> "-(Ax),-(Ay)", else
     * "Dx,Dy" -- */
    /* INTENT[INT-DIS-063 -> TC-DIS-201,202 -> REQ-DIS-020 ->
     *        UFR-HEX-005]:
     * ADDX.L memory predecrement form (-(Ax),-(Ay)). */
    uc12_disasm_1w(&tR, 0xD3, 0x88); /* ADDX.L -(A0),-(A1) */
    UC_TEST("[N] (TC-DIS-201) ADDX.L -(A0),-(A1) mnemonic",
            strcmp(tR.szMnemonic, "ADDX.L") == 0);
    UC_TEST("[N] (TC-DIS-202) ADDX.L -(A0),-(A1) operands",
            strcmp(tR.szOperands, "-(A0),-(A1)") == 0);

    /* -- [DISASM]109. DISPATCH BRANCH: SUBX pattern ->
     * disasm_addx_subx() -- */
    /* INTENT[INT-DIS-064 -> TC-DIS-203,204 -> REQ-DIS-020 ->
     *        UFR-HEX-005]:
     * SUBX.B register form. */
    uc12_disasm_1w(&tR, 0x9B, 0x03); /* SUBX.B D3,D5 */
    UC_TEST("[N] (TC-DIS-203) SUBX.B D3,D5 mnemonic",
            strcmp(tR.szMnemonic, "SUBX.B") == 0);
    UC_TEST("[N] (TC-DIS-204) SUBX.B D3,D5 operands",
            strcmp(tR.szOperands, "D3,D5") == 0);
}

/* ------------------------------------------------------------------
 * Group 6: AND / OR / EOR
 * ------------------------------------------------------------------ */

/*
 * uc12_test_and_or_eor() - AND/OR/EOR in both directions; EOR is
 * always Dn->EA (dir bit forced by the encoding, no EA->Dn form).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]116. RESULT: fallthrough (after ABCD check) ->
 *      disasm_dreg_ea() AND --
 *   -- [DISASM]107. RESULT: fallthrough (after SBCD check) ->
 *      disasm_dreg_ea() OR --
 *   -- [DISASM]113. RESULT: dir==1, else -> disasm_dreg_ea() EOR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_and_or_eor(void)
{
    disasm_result_t tR;

    printf("\n--- Group 6: AND / OR / EOR [N] ---\n");

    /* -- [DISASM]116. RESULT: fallthrough (after ABCD check) ->
     * disasm_dreg_ea() AND -- */
    /* INTENT[INT-DIS-065 -> TC-DIS-205...208 -> REQ-DIS-021 ->
     *        UFR-HEX-005]:
     * AND.W both directions (EA->Dn and Dn->EA). */
    uc12_disasm_1w(&tR, 0xC2, 0x40); /* AND.W D0,D1 (EA->Dn) */
    UC_TEST("[N] (TC-DIS-205) AND.W D0,D1 (EA->Dn) mnemonic",
            strcmp(tR.szMnemonic, "AND.W") == 0);
    UC_TEST("[N] (TC-DIS-206) AND.W D0,D1 (EA->Dn) operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc12_disasm_1w(&tR, 0xC1, 0x50); /* AND.W D0,(A0) (Dn->EA) */
    UC_TEST("[N] (TC-DIS-207) AND.W D0,(A0) (Dn->EA) mnemonic",
            strcmp(tR.szMnemonic, "AND.W") == 0);
    UC_TEST("[N] (TC-DIS-208) AND.W D0,(A0) (Dn->EA) operands",
            strcmp(tR.szOperands, "D0,(A0)") == 0);

    /* -- [DISASM]107. RESULT: fallthrough (after SBCD check) ->
     * disasm_dreg_ea() OR -- */
    /* INTENT[INT-DIS-066 -> TC-DIS-209,210 -> REQ-DIS-021 ->
     *        UFR-HEX-005]:
     * OR.L (EA->Dn). */
    uc12_disasm_1w(&tR, 0x86, 0x82); /* OR.L D2,D3 (EA->Dn) */
    UC_TEST("[N] (TC-DIS-209) OR.L D2,D3 (EA->Dn) mnemonic",
            strcmp(tR.szMnemonic, "OR.L") == 0);
    UC_TEST("[N] (TC-DIS-210) OR.L D2,D3 (EA->Dn) operands",
            strcmp(tR.szOperands, "D2,D3") == 0);

    /* -- [DISASM]113. RESULT: dir==1, else -> disasm_dreg_ea() EOR -- */
    /* INTENT[INT-DIS-067 -> TC-DIS-211,212 -> REQ-DIS-021 ->
     *        UFR-HEX-005]:
     * EOR.W (Dn->EA - EOR's only direction). */
    uc12_disasm_1w(&tR, 0xB1, 0x41); /* EOR.W D0,D1 (Dn->EA) */
    UC_TEST("[N] (TC-DIS-211) EOR.W D0,D1 (Dn->EA) mnemonic",
            strcmp(tR.szMnemonic, "EOR.W") == 0);
    UC_TEST("[N] (TC-DIS-212) EOR.W D0,D1 (Dn->EA) operands",
            strcmp(tR.szOperands, "D0,D1") == 0);
}

/* ------------------------------------------------------------------
 * Group 7: MULU / MULS / DIVU / DIVS
 * ------------------------------------------------------------------ */

/*
 * uc12_test_mul_div() - MUL/DIV: .W suffix, EA source word,
 * Dn destination.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]115. DISPATCH BRANCH: sz==3 -> disasm_mul_div()
 *      (MULS/MULU) --
 *   -- [DISASM]96. STEP: format the word-sized source EA; DC.W
 *      fallback if invalid --
 *   -- [DISASM]97. RESULT: assemble "EA,Dn" operands (mnemonic gains
 *      a ".W" suffix), format line --
 *   -- [DISASM]106. DISPATCH BRANCH: sz==3 -> disasm_mul_div()
 *      (DIVU/DIVS) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_mul_div(void)
{
    disasm_result_t tR;

    printf("\n--- Group 7: MULU / MULS / DIVU / DIVS [N] ---\n");

    /* -- [DISASM]115. DISPATCH BRANCH: sz==3 -> disasm_mul_div()
     * (MULS/MULU) -- */
    /* -- [DISASM]96. STEP: format the word-sized source EA; DC.W
     * fallback if invalid -- */
    /* -- [DISASM]97. RESULT: assemble "EA,Dn" operands (mnemonic gains
     * a ".W" suffix), format line -- */
    /* INTENT[INT-DIS-068 -> TC-DIS-213,214 -> REQ-DIS-022 ->
     *        UFR-HEX-005]:
     * MULU.W/MULS.W: Dn destination, word EA source. */
    uc12_disasm_1w(&tR, 0xC2, 0xC0); /* MULU.W D0,D1 */
    UC_TEST("[N] (TC-DIS-213) MULU.W D0,D1 mnemonic",
            strcmp(tR.szMnemonic, "MULU.W") == 0);
    UC_TEST("[N] (TC-DIS-214) MULU.W D0,D1 operands",
            strcmp(tR.szOperands, "D0,D1") == 0);

    uc12_disasm_1w(&tR, 0xC5, 0xC0); /* MULS.W D0,D2 */
    UC_TEST("[N] (TC-DIS-215) MULS.W D0,D2 mnemonic",
            strcmp(tR.szMnemonic, "MULS.W") == 0);
    UC_TEST("[N] (TC-DIS-216) MULS.W D0,D2 operands",
            strcmp(tR.szOperands, "D0,D2") == 0);

    /* -- [DISASM]106. DISPATCH BRANCH: sz==3 -> disasm_mul_div()
     * (DIVU/DIVS) -- */
    /* INTENT[INT-DIS-069 -> TC-DIS-217,218 -> REQ-DIS-022 ->
     *        UFR-HEX-005]:
     * DIVU.W/DIVS.W. */
    uc12_disasm_1w(&tR, 0x80, 0xC1); /* DIVU.W D1,D0 */
    UC_TEST("[N] (TC-DIS-217) DIVU.W D1,D0 mnemonic",
            strcmp(tR.szMnemonic, "DIVU.W") == 0);
    UC_TEST("[N] (TC-DIS-218) DIVU.W D1,D0 operands",
            strcmp(tR.szOperands, "D1,D0") == 0);

    uc12_disasm_1w(&tR, 0x81, 0xD0); /* DIVS.W (A0),D0 */
    UC_TEST("[N] (TC-DIS-219) DIVS.W (A0),D0 mnemonic",
            strcmp(tR.szMnemonic, "DIVS.W") == 0);
    UC_TEST("[N] (TC-DIS-220) DIVS.W (A0),D0 operands",
            strcmp(tR.szOperands, "(A0),D0") == 0);
}

/* ------------------------------------------------------------------
 * Group 8: NEG / NOT / NEGX / TST / EXT
 * ------------------------------------------------------------------ */

/*
 * uc12_test_unary_ops() - unary operations: NEG/NOT/NEGX/TST on EA;
 * EXT.W/L on Dn; each size field 3 slot reuses the opcode for a
 * MOVE.W <-> SR/CCR variant instead (68010+ instructions - ADAPTED
 * regressions confirming the group-4 partition still holds).
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]71. DISPATCH BRANCH: opcode matches NEG's group-4
 *      pattern (0x4400 mask) --
 *   -- [DISASM]73. RESULT: sz 0-2 -> genuine NEG, delegate to
 *      disasm_unary_ea() --
 *   -- [DISASM]74. DISPATCH BRANCH: opcode matches NOT's group-4
 *      pattern (0x4600 mask) --
 *   -- [DISASM]76. RESULT: sz 0-2 -> genuine NOT, delegate to
 *      disasm_unary_ea() --
 *   -- [DISASM]68. DISPATCH BRANCH: opcode matches NEGX's group-4
 *      pattern (0x4000 mask) --
 *   -- [DISASM]70. RESULT: sz 0-2 -> genuine NEGX, delegate to
 *      disasm_unary_ea() --
 *   -- [DISASM]77. DISPATCH BRANCH: opcode matches TST's group-4
 *      pattern (0x4A00 mask) --
 *   -- [DISASM]79. RESULT: sz 0-2 -> genuine TST, delegate to
 *      disasm_unary_ea() --
 *   -- [DISASM]80. DISPATCH BRANCH: EXT.W pattern; RESULT: assemble
 *      "EXT.W Dn" --
 *   -- [DISASM]81. DISPATCH BRANCH: EXT.L pattern; RESULT: assemble
 *      "EXT.L Dn" --
 *   -- [DISASM]72. DISPATCH BRANCH: NEG sz==3 is not NEG - decodes as
 *      MOVE.W <ea>,CCR --
 *   -- [DISASM]75. DISPATCH BRANCH: NOT sz==3 is not NOT - decodes as
 *      MOVE.W <ea>,SR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_unary_ops(void)
{
    disasm_result_t tR;

    printf("\n--- Group 8: NEG / NOT / NEGX / TST / EXT [N] ---\n");

    /* -- [DISASM]71. DISPATCH BRANCH: opcode matches NEG's group-4
     * pattern (0x4400 mask) -- */
    /* -- [DISASM]73. RESULT: sz 0-2 -> genuine NEG, delegate to
     * disasm_unary_ea() -- */
    /* INTENT[INT-DIS-070 -> TC-DIS-221...224 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * NEG.B/W on Dn/EA. */
    uc12_disasm_1w(&tR, 0x44, 0x00); /* NEG.B D0 */
    UC_TEST("[N] (TC-DIS-221) NEG.B D0 mnemonic",
            strcmp(tR.szMnemonic, "NEG.B") == 0);
    UC_TEST("[N] (TC-DIS-222) NEG.B D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    uc12_disasm_1w(&tR, 0x44, 0x50); /* NEG.W (A0) */
    UC_TEST("[N] (TC-DIS-223) NEG.W (A0) mnemonic",
            strcmp(tR.szMnemonic, "NEG.W") == 0);
    UC_TEST("[N] (TC-DIS-224) NEG.W (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    /* -- [DISASM]74. DISPATCH BRANCH: opcode matches NOT's group-4
     * pattern (0x4600 mask) -- */
    /* -- [DISASM]76. RESULT: sz 0-2 -> genuine NOT, delegate to
     * disasm_unary_ea() -- */
    /* INTENT[INT-DIS-071 -> TC-DIS-225...228 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * NOT.L/W on Dn. */
    uc12_disasm_1w(&tR, 0x46, 0x83); /* NOT.L D3 */
    UC_TEST("[N] (TC-DIS-225) NOT.L D3 mnemonic",
            strcmp(tR.szMnemonic, "NOT.L") == 0);
    UC_TEST("[N] (TC-DIS-226) NOT.L D3 operands",
            strcmp(tR.szOperands, "D3") == 0);

    uc12_disasm_1w(&tR, 0x46, 0x40); /* NOT.W D0 */
    UC_TEST("[N] (TC-DIS-227) NOT.W D0 mnemonic",
            strcmp(tR.szMnemonic, "NOT.W") == 0);
    UC_TEST("[N] (TC-DIS-228) NOT.W D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    /* -- [DISASM]68. DISPATCH BRANCH: opcode matches NEGX's group-4
     * pattern (0x4000 mask) -- */
    /* -- [DISASM]70. RESULT: sz 0-2 -> genuine NEGX, delegate to
     * disasm_unary_ea() -- */
    /* INTENT[INT-DIS-072 -> TC-DIS-229,230 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * NEGX.B on Dn. */
    uc12_disasm_1w(&tR, 0x40, 0x00); /* NEGX.B D0 */
    UC_TEST("[N] (TC-DIS-229) NEGX.B D0 mnemonic",
            strcmp(tR.szMnemonic, "NEGX.B") == 0);
    UC_TEST("[N] (TC-DIS-230) NEGX.B D0 operands",
            strcmp(tR.szOperands, "D0") == 0);

    /* -- [DISASM]77. DISPATCH BRANCH: opcode matches TST's group-4
     * pattern (0x4A00 mask) -- */
    /* -- [DISASM]79. RESULT: sz 0-2 -> genuine TST, delegate to
     * disasm_unary_ea() -- */
    /* INTENT[INT-DIS-073 -> TC-DIS-231...234 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * TST.W/L on Dn/EA. */
    uc12_disasm_1w(&tR, 0x4A, 0x45); /* TST.W D5 */
    UC_TEST("[N] (TC-DIS-231) TST.W D5 mnemonic",
            strcmp(tR.szMnemonic, "TST.W") == 0);
    UC_TEST("[N] (TC-DIS-232) TST.W D5 operands",
            strcmp(tR.szOperands, "D5") == 0);

    uc12_disasm_1w(&tR, 0x4A, 0x90); /* TST.L (A0) */
    UC_TEST("[N] (TC-DIS-233) TST.L (A0) mnemonic",
            strcmp(tR.szMnemonic, "TST.L") == 0);
    UC_TEST("[N] (TC-DIS-234) TST.L (A0) operands",
            strcmp(tR.szOperands, "(A0)") == 0);

    /* -- [DISASM]80. DISPATCH BRANCH: EXT.W pattern; RESULT: assemble
     * "EXT.W Dn" -- */
    /* INTENT[INT-DIS-074 -> TC-DIS-235,236 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * EXT.W on Dn. */
    uc12_disasm_1w(&tR, 0x48, 0x82); /* EXT.W D2 */
    UC_TEST("[N] (TC-DIS-235) EXT.W D2 mnemonic",
            strcmp(tR.szMnemonic, "EXT.W") == 0);
    UC_TEST("[N] (TC-DIS-236) EXT.W D2 operands",
            strcmp(tR.szOperands, "D2") == 0);

    /* -- [DISASM]81. DISPATCH BRANCH: EXT.L pattern; RESULT: assemble
     * "EXT.L Dn" -- */
    /* INTENT[INT-DIS-075 -> TC-DIS-237,238 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * EXT.L on Dn. */
    uc12_disasm_1w(&tR, 0x48, 0xC5); /* EXT.L D5 */
    UC_TEST("[N] (TC-DIS-237) EXT.L D5 mnemonic",
            strcmp(tR.szMnemonic, "EXT.L") == 0);
    UC_TEST("[N] (TC-DIS-238) EXT.L D5 operands",
            strcmp(tR.szOperands, "D5") == 0);

    /* -- [DISASM]72. DISPATCH BRANCH: NEG sz==3 is not NEG - decodes
     * as MOVE.W <ea>,CCR -- */
    /* ADAPTED: UC14A - 0x44C0 (NEG group sz=3 mode=0) now decodes as
     * MOVE.W D0,CCR */
    /* INTENT[INT-DIS-076 -> TC-DIS-239 -> REQ-DIS-023 -> UFR-HEX-005]:
     * NEG's size field 3 does not mean NEG - it decodes as
     * MOVE.W <ea>,CCR instead. */
    {
        static const st_u8_t aBuf[2] = { 0x44, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-239) 0x44C0 = MOVE.W D0,CCR "
                "ADAPTED(UC14A)",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "MOVE.W") == 0);
    }

    /* -- [DISASM]75. DISPATCH BRANCH: NOT sz==3 is not NOT - decodes
     * as MOVE.W <ea>,SR -- */
    /* INTENT[INT-DIS-077 -> TC-DIS-240,241 -> REQ-DIS-023 ->
     *        UFR-HEX-005]:
     * NOT's size field 3 does not mean NOT - it decodes as
     * MOVE.W <ea>,SR instead; An (mode1) source is rejected -> DC.W. */
    {
        /* NOT sz=3, mode=0(Dn),reg=0 -> MOVE.W D0,SR */
        static const st_u8_t aBuf[2] = { 0x46, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-240) 0x46C0 = MOVE.W D0,SR",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "MOVE.W") == 0
                && strcmp(tR.szOperands, "D0,SR") == 0);
    }
    {
        /* NOT sz=3, mode=1(An),reg=0 -> rejected -> DC.W */
        static const st_u8_t aBuf[2] = { 0x46, 0xC8 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-241) 0x46C8 (An src) -> DC.W",
                tR.bValid == ST_FALSE);
    }
}

/* ------------------------------------------------------------------
 * Group 9: CMPM
 * ------------------------------------------------------------------ */

/*
 * uc12_test_cmpm() - CMPM uses postincrement addressing for both
 * operands.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]112. DISPATCH BRANCH: dir==1, mode==1 ->
 *      disasm_cmpm() --
 *   -- [DISASM]98. RESULT: assemble "(Ax)+,(Ay)+" operands, format
 *      line --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_cmpm(void)
{
    disasm_result_t tR;

    printf("\n--- Group 9: CMPM [N] ---\n");

    /* -- [DISASM]112. DISPATCH BRANCH: dir==1, mode==1 ->
     * disasm_cmpm() -- */
    /* -- [DISASM]98. RESULT: assemble "(Ax)+,(Ay)+" operands, format
     * line -- */
    /* INTENT[INT-DIS-078 -> TC-DIS-242,243 -> REQ-DIS-018 ->
     *        UFR-HEX-005]:
     * CMPM.W uses postincrement addressing for both operands. */
    uc12_disasm_1w(&tR, 0xB3, 0x48); /* CMPM.W (A0)+,(A1)+ */
    UC_TEST("[N] (TC-DIS-242) CMPM.W (A0)+,(A1)+ mnemonic",
            strcmp(tR.szMnemonic, "CMPM.W") == 0);
    UC_TEST("[N] (TC-DIS-243) CMPM.W (A0)+,(A1)+ operands",
            strcmp(tR.szOperands, "(A0)+,(A1)+") == 0);
}

/* ------------------------------------------------------------------
 * Group 10: disasm_range on a synthetic PRG-like sequence
 * ------------------------------------------------------------------ */

/*
 * uc12_test_range_prg_like() - a realistic sequence of instructions
 * found in an Atari ST .PRG: MOVEQ, ADDI.W, CMP.W, NEG.W, MULU.W.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]1. Reject any NULL pointer in parameter with ST_ERROR --
 *   -- [DISASM]2. Disassemble each instruction until end of buffer --
 *   -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_range_prg_like(void)
{
    st_error_t eRet;

    printf("\n--- Group 10: disasm_range on PRG-like sequence [N] ---\n");

    /* -- [DISASM]1. Reject any NULL pointer in parameter with
     * ST_ERROR -- */
    /* -- [DISASM]2. Disassemble each instruction until end of
     * buffer -- */
    /* -- [DISASM]13. DISPATCH BRANCH: group 0x7 bit8=0 -> MOVEQ -- */
    /* INTENT[INT-DIS-079 -> TC-DIS-244...252 -> REQ-DIS-006 ->
     *        UFR-HEX-005]:
     * a realistic sequence of instructions found in an Atari ST .PRG
     * (MOVEQ #0,D0 / ADDI.W #$1000,D0 / CMP.W (A0),D0 / NEG.W D0 /
     * MULU.W D0,D1) decodes as 5 lines with correct accumulated word
     * counts and addresses. */
    {
        static const st_u8_t aSeq[12] =
        {
            0x70, 0x00,               /* MOVEQ #0,D0          */
            0x06, 0x40, 0x10, 0x00,   /* ADDI.W #$1000,D0     */
            0xB0, 0x50,               /* CMP.W (A0),D0        */
            0x44, 0x40,               /* NEG.W D0             */
            0xC2, 0xC0                /* MULU.W D0,D1         */
        };
        disasm_result_t aR[8];
        size_t          uiN = 0;

        memset(aR, 0, sizeof(aR));
        eRet = disasm_range(aSeq, 12, 0x2000, aR, 8, &uiN);
        UC_TEST("[N] (TC-DIS-244) PRG sequence -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[N] (TC-DIS-245) PRG sequence -> 5 lines", uiN == 5);
        UC_TEST("[N] (TC-DIS-246) PRG line0 = MOVEQ",
                strcmp(aR[0].szMnemonic, "MOVEQ") == 0);
        UC_TEST("[N] (TC-DIS-247) PRG line1 = ADDI.W",
                strcmp(aR[1].szMnemonic, "ADDI.W") == 0);
        UC_TEST("[N] (TC-DIS-248) PRG line1 wordCount = 2",
                aR[1].iWordCount == 2);
        UC_TEST("[N] (TC-DIS-249) PRG line2 = CMP.W",
                strcmp(aR[2].szMnemonic, "CMP.W") == 0);
        UC_TEST("[N] (TC-DIS-250) PRG line2 addr = $2006",
                aR[2].uiAddr == 0x2006);
        UC_TEST("[N] (TC-DIS-251) PRG line3 = NEG.W",
                strcmp(aR[3].szMnemonic, "NEG.W") == 0);
        UC_TEST("[N] (TC-DIS-252) PRG line4 = MULU.W",
                strcmp(aR[4].szMnemonic, "MULU.W") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 11: UC11 regression
 * ------------------------------------------------------------------ */

/*
 * uc12_test_uc11_regression() - UC11 instructions still decode
 * correctly after UC12's changes to disassemble.c.
 *
 * Code Coverage:
 *   None (regression continuity only - no new DISASM tag; MOVE/LEA
 *   are already fully covered by use_case_11.c).
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_uc11_regression(void)
{
    disasm_result_t tR;

    printf("\n--- Group 11: UC11 regression [N] ---\n");

    uc12_disasm_1w(&tR, 0x32, 0x00); /* MOVE.W D0,D1 */
    UC_TEST("[N] (TC-DIS-253) MOVE.W D0,D1 (regression) mnemonic",
            strcmp(tR.szMnemonic, "MOVE.W") == 0);

    {
        static const st_u8_t aBuf[4] = { 0x41, 0xF8, 0x82, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 4, 0x1000, &tR);
        UC_TEST("[N] (TC-DIS-254) LEA abs.W (regression) operands",
                strcmp(tR.szOperands, "$FFFF8200.W,A0") == 0);
    }
}

/* ------------------------------------------------------------------
 * Group 12: Robustness
 * ------------------------------------------------------------------ */

/*
 * uc12_test_robustness() - NULL params -> ST_ERROR; NEGX's and TST's
 * own sz==3 branches (this UC's scope); ADAPTED neighbor-branch smoke
 * checks confirm UC12's own dispatch changes did not disturb UC14A/
 * UC14B territory this UC does not own.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR --
 *   -- [DISASM]69. DISPATCH BRANCH: NEGX sz==3 is not NEGX - decodes
 *      as MOVE.W SR,<ea> --
 *   -- [DISASM]78. DISPATCH BRANCH: TST sz==3 is not TST - decodes as
 *      TAS (An/#imm rejected) --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc12_test_robustness(void)
{
    disasm_result_t tR;
    st_error_t      eRet;

    printf("\n--- Group 12: Robustness [R] ---\n");

    /* -- [DISASM]3. GUARD: reject NULL pBuf/ptResult with ST_ERROR -- */
    /* INTENT[INT-DIS-080 -> TC-DIS-255,256 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * disasm_one() rejects NULL pBuf/ptResult with ST_ERROR. */
    eRet = disasm_one(NULL, 4, 0x1000, &tR);
    UC_TEST("[R] (TC-DIS-255) disasm_one(NULL buf) -> ST_ERROR",
            eRet == ST_ERROR);

    eRet = disasm_one((const st_u8_t *)"\xD2\x40", 4, 0x1000, NULL);
    UC_TEST("[R] (TC-DIS-256) disasm_one(NULL result) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [DISASM]69. DISPATCH BRANCH: NEGX sz==3 is not NEGX - decodes
     * as MOVE.W SR,<ea> -- */
    /* INTENT[INT-DIS-081 -> TC-DIS-257 -> REQ-DIS-023 -> UFR-HEX-005]:
     * NEGX's size field 3 does not mean NEGX - it decodes as
     * MOVE.W SR,<ea> instead. */
    {
        /* 0x40C0 (NEGX group sz=3 mode=0) -> MOVE.W SR,D0 */
        static const st_u8_t aBuf[2] = { 0x40, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-257) 0x40C0 = MOVE.W SR,D0",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "MOVE.W") == 0);
    }

    /* -- [DISASM]78. DISPATCH BRANCH: TST sz==3 is not TST - decodes
     * as TAS (An/#imm rejected) -- */
    /* INTENT[INT-DIS-082 -> TC-DIS-258 -> REQ-DIS-023 -> UFR-HEX-005]:
     * TST's size field 3 does not mean TST - it decodes as TAS
     * instead. */
    {
        /* 0x4AC0 (TST size=11) -> TAS D0 */
        static const st_u8_t aBuf[2] = { 0x4A, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-258) TST size=11 -> TAS D0",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "TAS") == 0);
    }

    /* ADAPTED neighbor-branch smoke checks: these opcodes sit right
     * next to UC12's own group-5/group-C branches but belong to
     * UC14A/UC14B (Scc/ABCD) - out of this UC's DISASM tag scope, kept
     * only as regression continuity from the pre-R23 file. */
    {
        /* 0xC100 -> ABCD D0,D0 */
        static const st_u8_t aBuf[2] = { 0xC1, 0x00 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-259) 0xC100 = ABCD D0,D0 "
                "ADAPTED(UC14B)",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "ABCD") == 0);
    }
    {
        /* 0x50C0 (group5 cond=0 sz=3 mode=0) -> ST D0 */
        static const st_u8_t aBuf[2] = { 0x50, 0xC0 };
        memset(&tR, 0, sizeof(tR));
        disasm_one(aBuf, 2, 0x1000, &tR);
        UC_TEST("[R] (TC-DIS-260) 0x50C0 = ST D0 ADAPTED(UC14A)",
                tR.bValid == ST_TRUE
                && strcmp(tR.szMnemonic, "ST") == 0);
    }
}

/* ==================================================================
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ==================================================================
 *
 * [DISASM]86 - disasm_addq_subq()'s own `if (iSz == 3)` guard is
 * unreachable by construction: its only caller, disasm_group5(), has
 * already diverted every sz==3 opcode to the DBcc/Scc branches
 * ([DISASM]105's own gating) before disasm_addq_subq() is ever
 * called - sz is guaranteed to be 0-2 on entry.
 */

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC12" };

    printf("================================================================\n");
    printf(" ST4Ever UC12 - 68000 disassembler: ADD/SUB/CMP/MUL/DIV/AND/OR/"
           "EOR/NOT/NEG\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC12) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc12_test_imm_ea();
        uc12_test_addq_subq();
        uc12_test_add_sub_cmp();
        uc12_test_x_a();
        uc12_test_addx_subx();
        uc12_test_and_or_eor();
        uc12_test_mul_div();
        uc12_test_unary_ops();
        uc12_test_cmpm();
        uc12_test_range_prg_like();
        uc12_test_uc11_regression();
        uc12_test_robustness();
    } else printf("  [SKIP] (UC12) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC12 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC12 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
