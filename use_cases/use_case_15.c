/*
 * use_case_15.c - UC15: disassembler torture test, SOURCE.PRG vs SOURCE.S
 *
 * Formerly use_case_15A.c (UC15A, 2026-06-06). The original
 * use_case_15.c (PRG fixups) was absorbed by use_case_07.c during the
 * R23-R28 campaign, which freed the number; this file takes it over.
 *
 * Fixtures (never modified):
 *   use_cases/UC15A/SOURCE.S   - 68000 torture source, DEVPAC3 syntax,
 *                                 4072 lines, the whole 68000 instruction
 *                                 set and every addressing mode, no
 *                                 directive at all
 *   use_cases/UC15A/SOURCE.PRG - SOURCE.S assembled by DEVPAC3 on a real
 *                                 ATARI ST (the byte-exact reference)
 *
 * What it checks: SOURCE.PRG is loaded through load_file(), its whole
 * .text section is disassembled with disasm_range(), and every one of
 * the 2525 instructions is compared, in sequence, with the matching
 * SOURCE.S line. There is no "accepted without comparison" category
 * any more (2026-11-11 rewrite, CLAUDE.md §7 "UC15"):
 *   MATCH : identical text once case and blanks are normalised.
 *   EQUIV : identical once both sides are reduced to a canonical form:
 *           every number evaluated ($hex, decimal, %bin), immediates
 *           masked to the operation size, displacements sign-extended,
 *           '*' and SOURCE.S labels resolved to their real address
 *           (PC-relative operands and branch targets are therefore
 *           checked to the byte), register lists turned into masks,
 *           index registers defaulted to .W, SP read as A7, PC-relative
 *           and branch targets compared in 32-bit arithmetic (a target
 *           below 0, *-32766 at $852, must read $FFFF8854 so that it
 *           reassembles directly - $FF8854, the 24-bit bus form, is a
 *           DIFF; decision Tonton Marcel 2026-11-11, [DISASM]190), plus
 *           the DEVPAC3 mnemonic aliases (ADD #imm = ADDI, unsized Bcc =
 *           Bcc.S or Bcc.W, DBF = DBRA).
 *   DIFF  : anything else. Must be 0.
 *   DC.W  : an instruction the disassembler cannot decode. Must be 0
 *           (the last 20 - MOVE USP, RESET, STOP, TRAPV, ILLEGAL - were
 *           added to disassemble.c on 2026-11-11, [DISASM]185-189,
 *           unit-tested in use_case_14.c).
 * Group 1 proves the comparator is strict: a canonical equivalence is
 * accepted, a wrong register, size, target, value or symbol is not.
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-DIS-NNN -> TC-DIS-NNN -> REQ-DIS-NNN -> UFR-HEX-005]
 *
 * Test Strategy: disassemble.c is stateless; main() bootstraps
 * ST4Ever_init() + UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX). This file is a
 * regression/robustness net over the whole disassembler, not the owner
 * of any DISASM tag: the unit tests live in use_case_11..14.c, and this
 * file only re-cites the tags its scenarios exercise as a whole.
 *
 * TEST MATRIX - UC15:
 *   [N] Nominal    : 17 tests - comparator equivalences (5), load +
 *                               disasm of the whole .text (4), SOURCE.S
 *                               parse (4), comparison results (4)
 *   [R] Robustness : 13 tests - parser edge cases (4), comparator
 *                               rejections of genuine differences (9)
 *   [S] Skipped    :  0 tests - all headless
 *
 * Code Coverage: re-citations of disassemble.c [DISASM]2 (disasm_range
 * loop), [DISASM]159,185-189 (the instructions that were DC.W) and
 * [DISASM]190 (32-bit form of the targets below 0).
 *
 * Traceability:
 *   INT-DIS-129..134 -> TC-DIS-538..567 -> REQ-DIS-005,038 ->
 *   UFR-HEX-005
 */

#include <ctype.h>
#include "use_cases.h"
#include "../src/load.h"
#include "../src/disassemble.h"

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

/* ------------------------------------------------------------------
 * Constants and fixture facts
 * ------------------------------------------------------------------ */

#define UC15_PRG_PATH      "use_cases/UC15A/SOURCE.PRG"
#define UC15_SRC_PATH      "use_cases/UC15A/SOURCE.S"
#define UC15_MAX_INSTR     3000    /* > 2525 instructions in SOURCE.S  */
#define UC15_MAX_LINE      256     /* max chars per instruction string */
#define UC15_MAX_LABELS    512     /* > 141 labels in SOURCE.S         */
#define UC15_MAX_NAME      48      /* max chars per label name         */
#define UC15_MAX_OPS       4       /* max operands per instruction     */

#define UC15_TEXT_SIZE     10218u  /* SOURCE.PRG .text size (bytes)    */
#define UC15_INSTR_COUNT   2525    /* instructions in SOURCE.PRG .text */
#define UC15_LABEL_COUNT   141     /* labels defined in SOURCE.S       */

/* Comparison categories */
#define UC15_MATCH         0
#define UC15_EQUIV         1
#define UC15_DCW           2
#define UC15_DIFF          3

/* uc15_parse_line() result flags */
#define UC15_LINE_INSTR    0x01
#define UC15_LINE_LABEL    0x02
#define UC15_LINE_DIRECT   0x04

typedef struct uc15_label_s
{
    char     szName[UC15_MAX_NAME];  /* upper-case label name           */
    int      iInstrIdx;              /* index of the next instruction   */
    st_u32_t uiAddr;                 /* resolved address (after disasm) */
} uc15_label_t;

/* ------------------------------------------------------------------
 * Shared state (filled by groups 2 and 3, read by group 4)
 * ------------------------------------------------------------------ */

static disasm_result_t g_uc15_atDis[UC15_MAX_INSTR];
static size_t          g_uc15_uiDisCount = 0;
static st_u32_t        g_uc15_uiBase     = 0;
static st_u32_t        g_uc15_uiTextSize = 0;

static char            g_uc15_aszSrc[UC15_MAX_INSTR][UC15_MAX_LINE];
static int             g_uc15_aiSrcLine[UC15_MAX_INSTR];
static int             g_uc15_iSrcCount   = 0;
static int             g_uc15_iDirectives = 0;

static uc15_label_t    g_uc15_atLbl[UC15_MAX_LABELS];
static int             g_uc15_iLblCount = 0;

static const char * const g_uc15_aszDirectives[] = {
    "DC.B", "DC.W", "DC.L", "DS.B", "DS.W", "DS.L",
    "DCB.B", "DCB.W", "DCB.L", "SECTION", "TEXT", "DATA", "BSS",
    "EVEN", "ODD", "ORG", "END", "EQU", "SET", "=",
    "INCBIN", "INCLUDE", "MACRO", "ENDM", "REPT", "ENDR", "OPT",
    NULL
};

/* ==================================================================
 * Helpers - text
 * ================================================================== */

/*
 * uc15_normalize() - upper-case, collapse blanks to one space, drop the
 * blanks around commas and the leading/trailing ones.
 *
 * Parameters:
 *   szIn  [in]  : source text
 *   szOut [out] : normalised text
 *   uiMax [in]  : size of szOut
 *
 * Returns:
 *   Void
 */
static void uc15_normalize(const char *szIn, char *szOut, size_t uiMax)
{
    size_t iIn       = 0;
    size_t iOut      = 0;
    int    bWasSpace = 1;
    char   c;

    while (szIn[iIn] && iOut + 1 < uiMax)
    {
        c = (char)toupper((unsigned char)szIn[iIn]);
        if (c == ' ' || c == '\t')
        {
            if (!bWasSpace)
                szOut[iOut++] = ' ';
            bWasSpace = 1;
        }
        else if (c == ',')
        {
            while (iOut > 0 && szOut[iOut - 1] == ' ')
                iOut--;
            szOut[iOut++] = ',';
            bWasSpace = 1;
        }
        else
        {
            szOut[iOut++] = c;
            bWasSpace = 0;
        }
        iIn++;
    }
    while (iOut > 0 && szOut[iOut - 1] == ' ')
        iOut--;
    szOut[iOut] = '\0';
}

/*
 * uc15_is_directive() - ST_TRUE if szMnem (any case) is an assembler
 * directive rather than a 68000 instruction.
 *
 * Parameters:
 *   szMnem [in] : mnemonic token
 *
 * Returns:
 *   ST_TRUE / ST_FALSE
 */
static st_bool_t uc15_is_directive(const char *szMnem)
{
    char szUp[16];
    int  i;

    for (i = 0; szMnem[i] && i < 15; i++)
        szUp[i] = (char)toupper((unsigned char)szMnem[i]);
    szUp[i] = '\0';
    for (i = 0; g_uc15_aszDirectives[i]; i++)
        if (strcmp(szUp, g_uc15_aszDirectives[i]) == 0)
            return ST_TRUE;
    return ST_FALSE;
}

/*
 * uc15_parse_line() - split one SOURCE.S line into its optional label
 * and its optional instruction (normalised, comment stripped).
 *
 * A label is a token starting in column 0 (with or without a trailing
 * ':'); ';' starts a comment anywhere, '*' in column 0 is a comment
 * line. Directives are reported, not returned as instructions.
 *
 * Parameters:
 *   szLine  [in]  : raw line, without its end-of-line characters
 *   szLabel [out] : label name (upper case), "" if none
 *   szInstr [out] : normalised instruction, "" if none
 *
 * Returns:
 *   OR of UC15_LINE_LABEL / UC15_LINE_INSTR / UC15_LINE_DIRECT
 */
static int uc15_parse_line(const char *szLine, char *szLabel,
                           char *szInstr)
{
    const char *p      = szLine;
    int         iFlags = 0;
    int         i;
    char        szMnem[16];
    char        szTmp[UC15_MAX_LINE];
    size_t      uiLen;

    szLabel[0] = '\0';
    szInstr[0] = '\0';
    if (*p == '*' || *p == ';' || *p == '\0')
        return 0;

    /* Label: a token starting in column 0 */
    if (*p != ' ' && *p != '\t')
    {
        for (i = 0; p[i] && p[i] != ':' && p[i] != ' ' && p[i] != '\t'
                    && p[i] != ';' && i < UC15_MAX_NAME - 1; i++)
            szLabel[i] = (char)toupper((unsigned char)p[i]);
        szLabel[i] = '\0';
        p += i;
        if (*p == ':')
            p++;
        if (szLabel[0])
            iFlags |= UC15_LINE_LABEL;
    }

    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == '\0' || *p == ';')
        return iFlags;

    /* Instruction text up to the comment */
    uiLen = 0;
    while (p[uiLen] && p[uiLen] != ';' && uiLen < sizeof(szTmp) - 1)
        uiLen++;
    memcpy(szTmp, p, uiLen);
    szTmp[uiLen] = '\0';

    for (i = 0; szTmp[i] && szTmp[i] != ' ' && szTmp[i] != '\t'
                && i < 15; i++)
        szMnem[i] = szTmp[i];
    szMnem[i] = '\0';
    if (uc15_is_directive(szMnem))
        return iFlags | UC15_LINE_DIRECT;

    uc15_normalize(szTmp, szInstr, UC15_MAX_LINE);
    if (szInstr[0])
        iFlags |= UC15_LINE_INSTR;
    return iFlags;
}

/* ==================================================================
 * Helpers - labels and expressions
 * ================================================================== */

/*
 * uc15_label_add() - append a label to the table.
 *
 * Parameters:
 *   szName    [in] : upper-case name
 *   iInstrIdx [in] : index of the instruction it labels (-1 = none)
 *   uiAddr    [in] : address, if already known (0 otherwise)
 *
 * Returns:
 *   Void
 */
static void uc15_label_add(const char *szName, int iInstrIdx,
                           st_u32_t uiAddr)
{
    uc15_label_t *ptL;

    if (g_uc15_iLblCount >= UC15_MAX_LABELS)
        return;
    ptL = &g_uc15_atLbl[g_uc15_iLblCount++];
    snprintf(ptL->szName, sizeof(ptL->szName), "%s", szName);
    ptL->iInstrIdx = iInstrIdx;
    ptL->uiAddr    = uiAddr;
}

/*
 * uc15_label_find() - look a label up by name (upper case).
 *
 * Parameters:
 *   szName  [in]  : upper-case name
 *   puiAddr [out] : its address
 *
 * Returns:
 *   ST_TRUE if found, ST_FALSE otherwise
 */
static st_bool_t uc15_label_find(const char *szName, st_u32_t *puiAddr)
{
    int i;

    for (i = 0; i < g_uc15_iLblCount; i++)
        if (strcmp(g_uc15_atLbl[i].szName, szName) == 0)
        {
            *puiAddr = g_uc15_atLbl[i].uiAddr;
            return ST_TRUE;
        }
    return ST_FALSE;
}

/*
 * uc15_eval() - evaluate "[-]term{(+|-)term}", term = '*' (address of
 * the current instruction), $hex, %bin, decimal or a label name.
 *
 * Parameters:
 *   szExpr [in]  : upper-case expression, no blanks
 *   uiPC   [in]  : address of the instruction being compared
 *   plVal  [out] : value
 *
 * Returns:
 *   ST_TRUE on success, ST_FALSE on empty/malformed text or an unknown
 *   symbol (a comparison involving it is then a DIFF, never a pass)
 */
static st_bool_t uc15_eval(const char *szExpr, st_u32_t uiPC,
                           st_i64_t *plVal)
{
    const char *p      = szExpr;
    char       *pEnd   = NULL;
    st_i64_t    lAcc   = 0;
    st_i64_t    lTerm  = 0;
    int         iSign  = 1;
    int         bFirst = 1;
    char        szName[UC15_MAX_NAME];
    int         i;
    st_u32_t    uiAddr;

    if (*p == '\0')
        return ST_FALSE;
    while (*p)
    {
        iSign = 1;
        if (*p == '+' || *p == '-')
        {
            iSign = (*p == '-') ? -1 : 1;
            p++;
        }
        else if (!bFirst)
            return ST_FALSE;

        if (*p == '*')
        {
            lTerm = (st_i64_t)uiPC;
            p++;
        }
        else if (*p == '$' && isxdigit((unsigned char)p[1]))
        {
            lTerm = (st_i64_t)strtoull(p + 1, &pEnd, 16);
            p = pEnd;
        }
        else if (*p == '%' && (p[1] == '0' || p[1] == '1'))
        {
            lTerm = (st_i64_t)strtoull(p + 1, &pEnd, 2);
            p = pEnd;
        }
        else if (isdigit((unsigned char)*p))
        {
            lTerm = (st_i64_t)strtoull(p, &pEnd, 10);
            p = pEnd;
        }
        else if (isalpha((unsigned char)*p) || *p == '_' || *p == '.')
        {
            for (i = 0; (isalnum((unsigned char)*p) || *p == '_'
                         || *p == '.') && i < UC15_MAX_NAME - 1; i++)
                szName[i] = *p++;
            szName[i] = '\0';
            if (!uc15_label_find(szName, &uiAddr))
                return ST_FALSE;
            lTerm = (st_i64_t)uiAddr;
        }
        else
            return ST_FALSE;

        lAcc  += iSign * lTerm;
        bFirst = 0;
    }
    *plVal = lAcc;
    return ST_TRUE;
}

/* ==================================================================
 * Helpers - canonical form
 * ================================================================== */

/*
 * uc15_reg_num() - register number 0-15 (D0-D7, A0-A7, SP = A7) of the
 * register name at szTok (exactly two chars, or "SP"), -1 otherwise.
 *
 * Parameters:
 *   szTok [in] : upper-case token start
 *   iLen  [in] : token length
 *
 * Returns:
 *   0-15, or -1
 */
static int uc15_reg_num(const char *szTok, int iLen)
{
    if (iLen == 2 && szTok[0] == 'S' && szTok[1] == 'P')
        return 15;
    if (iLen == 2 && (szTok[0] == 'D' || szTok[0] == 'A')
        && szTok[1] >= '0' && szTok[1] <= '7')
        return (szTok[0] == 'A' ? 8 : 0) + (szTok[1] - '0');
    return -1;
}

/*
 * uc15_reglist_mask() - turn "D0-D3/A0/A6-A7" (or a single register)
 * into a 16-bit mask (bit 0 = D0 ... bit 15 = A7).
 *
 * Parameters:
 *   szOp   [in]  : upper-case operand
 *   puMask [out] : mask
 *
 * Returns:
 *   ST_TRUE if szOp is a register list, ST_FALSE otherwise
 */
static st_bool_t uc15_reglist_mask(const char *szOp, st_u16_t *puMask)
{
    const char *p     = szOp;
    st_u16_t    uMask = 0;
    int         iFrom;
    int         iTo;
    int         i;

    while (*p)
    {
        iFrom = uc15_reg_num(p, 2);
        if (iFrom < 0)
            return ST_FALSE;
        p += 2;
        iTo = iFrom;
        if (*p == '-')
        {
            iTo = uc15_reg_num(p + 1, 2);
            if (iTo < iFrom)
                return ST_FALSE;
            p += 3;
        }
        for (i = iFrom; i <= iTo; i++)
            uMask |= (st_u16_t)(1u << i);
        if (*p == '/')
            p++;
        else if (*p)
            return ST_FALSE;
    }
    *puMask = uMask;
    return ST_TRUE;
}

/*
 * uc15_canon_base() - canonical "(An)", "(An,Xn.S)", "(PC,Xn.S)": SP
 * read as A7, an unsized index register defaults to .W.
 *
 * Parameters:
 *   szIn   [in]  : "(...)" text, upper case
 *   szOut  [out] : canonical text
 *   uiMax  [in]  : size of szOut
 *   pbIdx  [out] : ST_TRUE if an index register is present
 *   pbPC   [out] : ST_TRUE if the base register is PC
 *
 * Returns:
 *   ST_TRUE on success, ST_FALSE if malformed
 */
static st_bool_t uc15_canon_base(const char *szIn, char *szOut,
                                 size_t uiMax, st_bool_t *pbIdx,
                                 st_bool_t *pbPC)
{
    const char *pComma;
    const char *pClose;
    int         iBase;
    int         iIdx;
    char        cSz = 'W';
    static const char * const aszReg[16] = {
        "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
        "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7"
    };

    *pbIdx = ST_FALSE;
    *pbPC  = ST_FALSE;
    pClose = strchr(szIn, ')');
    if (szIn[0] != '(' || !pClose)
        return ST_FALSE;
    pComma = strchr(szIn, ',');
    if (pComma && pComma > pClose)
        pComma = NULL;

    if (szIn[1] == 'P' && szIn[2] == 'C')
    {
        *pbPC = ST_TRUE;
        iBase = -1;
    }
    else
    {
        iBase = uc15_reg_num(szIn + 1, 2);
        if (iBase < 8)
            return ST_FALSE;
    }
    if (!pComma)
    {
        snprintf(szOut, uiMax, "(%s)%s", *pbPC ? "PC" : aszReg[iBase],
                 pClose + 1);
        return ST_TRUE;
    }
    iIdx = uc15_reg_num(pComma + 1, 2);
    if (iIdx < 0)
        return ST_FALSE;
    if (pComma[3] == '.')
        cSz = pComma[4];
    *pbIdx = ST_TRUE;
    snprintf(szOut, uiMax, "(%s,%s.%c)%s", *pbPC ? "PC" : aszReg[iBase],
             aszReg[iIdx], cSz, pClose + 1);
    return ST_TRUE;
}

/*
 * uc15_canon_operand() - reduce one operand to its canonical form (see
 * the file header): "#$<masked hex>", "<signed dec>(base)",
 * "$<target>(PC...)", "$<hex>[.W]", "RL$<mask>", or the register text.
 *
 * Parameters:
 *   szOp     [in]  : upper-case operand
 *   iImmBits [in]  : immediate width (8/16/32) from the operation size
 *   bTarget  [in]  : ST_TRUE for a branch/DBcc target operand
 *   uiPC     [in]  : address of the instruction
 *   szOut    [out] : canonical text
 *   uiMax    [in]  : size of szOut
 *
 * Returns:
 *   ST_TRUE on success, ST_FALSE if an expression cannot be evaluated
 */
static st_bool_t uc15_canon_operand(const char *szOp, int iImmBits,
                                    st_bool_t bTarget, st_u32_t uiPC,
                                    char *szOut, size_t uiMax)
{
    char       szExpr[UC15_MAX_LINE];
    char       szBase[64];
    const char *pParen;
    size_t     uiLen;
    st_i64_t   lVal   = 0;
    st_u64_t   ulMask;
    st_u16_t   uRegs;
    st_bool_t  bIdx;
    st_bool_t  bPC;
    char       cAbsSz = 'L';

    /* Immediate */
    if (szOp[0] == '#')
    {
        if (!uc15_eval(szOp + 1, uiPC, &lVal))
            return ST_FALSE;
        ulMask = (iImmBits >= 32) ? 0xFFFFFFFFull
                                  : ((1ull << iImmBits) - 1ull);
        snprintf(szOut, uiMax, "#$%llX",
                 (unsigned long long)((st_u64_t)lVal & ulMask));
        return ST_TRUE;
    }

    /* Pre-decrement / plain register-indirect / indexed without disp */
    if (szOp[0] == '-' && szOp[1] == '(')
    {
        if (!uc15_canon_base(szOp + 1, szBase, sizeof(szBase),
                             &bIdx, &bPC))
            return ST_FALSE;
        snprintf(szOut, uiMax, "-%s", szBase);
        return ST_TRUE;
    }

    /* Register list or single register */
    if (uc15_reglist_mask(szOp, &uRegs))
    {
        if (strchr(szOp, '/') || strchr(szOp, '-'))
            snprintf(szOut, uiMax, "RL$%04X", (unsigned)uRegs);
        else
            snprintf(szOut, uiMax, "%s",
                     strcmp(szOp, "SP") == 0 ? "A7" : szOp);
        return ST_TRUE;
    }
    if (strcmp(szOp, "SR") == 0 || strcmp(szOp, "CCR") == 0
        || strcmp(szOp, "USP") == 0)
    {
        snprintf(szOut, uiMax, "%s", szOp);
        return ST_TRUE;
    }

    /* Displacement(base) */
    pParen = strchr(szOp, '(');
    if (pParen)
    {
        if (!uc15_canon_base(pParen, szBase, sizeof(szBase), &bIdx, &bPC))
            return ST_FALSE;
        uiLen = (size_t)(pParen - szOp);
        memcpy(szExpr, szOp, uiLen);
        szExpr[uiLen] = '\0';
        if (uiLen == 0)
            lVal = 0;
        else if (!uc15_eval(szExpr, uiPC, &lVal))
            return ST_FALSE;
        if (uiLen == 0 && !bIdx && !bPC)
        {
            snprintf(szOut, uiMax, "%s", szBase);    /* (An) / (An)+ */
            return ST_TRUE;
        }
        if (bPC)                       /* 32-bit target address   */
            snprintf(szOut, uiMax, "$%llX%s",
                     (unsigned long long)((st_u64_t)lVal & 0xFFFFFFFFull),
                     szBase);
        else if (bIdx)                 /* d8: sign-extend 8 bits  */
            snprintf(szOut, uiMax, "%d%s",
                     (int)(signed char)(lVal & 0xFF), szBase);
        else                           /* d16: sign-extend 16 bits */
            snprintf(szOut, uiMax, "%d%s",
                     (int)(st_i16_t)(lVal & 0xFFFF), szBase);
        return ST_TRUE;
    }

    /* Absolute address or branch target, optional .W / .L suffix */
    uiLen = strlen(szOp);
    if (uiLen >= sizeof(szExpr))
        return ST_FALSE;
    memcpy(szExpr, szOp, uiLen + 1);
    if (uiLen > 2 && szExpr[uiLen - 2] == '.'
        && (szExpr[uiLen - 1] == 'W' || szExpr[uiLen - 1] == 'L'))
    {
        cAbsSz = szExpr[uiLen - 1];
        szExpr[uiLen - 2] = '\0';
    }
    if (!uc15_eval(szExpr, uiPC, &lVal))
        return ST_FALSE;
    if (cAbsSz == 'W' && !bTarget)
        snprintf(szOut, uiMax, "$%X.W",
                 (unsigned)(st_u32_t)(st_i32_t)(st_i16_t)(lVal & 0xFFFF));
    else                               /* abs.L or branch target  */
        snprintf(szOut, uiMax, "$%llX",
                 (unsigned long long)((st_u64_t)lVal & 0xFFFFFFFFull));
    return ST_TRUE;
}

/*
 * uc15_split() - split a normalised "MNEM op1,op2" into its mnemonic
 * and its top-level operands (commas inside parentheses kept).
 *
 * Parameters:
 *   szInstr  [in]  : normalised instruction
 *   szMnem   [out] : mnemonic (16 chars)
 *   aszOps   [out] : operands
 *   piOps    [out] : operand count
 *
 * Returns:
 *   ST_TRUE on success, ST_FALSE if too many operands
 */
static st_bool_t uc15_split(const char *szInstr, char *szMnem,
                            char aszOps[UC15_MAX_OPS][UC15_MAX_LINE],
                            int *piOps)
{
    const char *p     = szInstr;
    int         i     = 0;
    int         iDep  = 0;
    size_t      uiPos = 0;

    while (*p && *p != ' ' && i < 15)
        szMnem[i++] = *p++;
    szMnem[i] = '\0';
    *piOps = 0;
    while (*p == ' ')
        p++;
    if (*p == '\0')
        return ST_TRUE;
    *piOps = 1;
    for (; *p; p++)
    {
        if (*p == '(')
            iDep++;
        else if (*p == ')')
            iDep--;
        if (*p == ',' && iDep == 0)
        {
            aszOps[*piOps - 1][uiPos] = '\0';
            if (*piOps >= UC15_MAX_OPS)
                return ST_FALSE;
            (*piOps)++;
            uiPos = 0;
            continue;
        }
        if (*p != ' ' && uiPos + 1 < UC15_MAX_LINE)
            aszOps[*piOps - 1][uiPos++] = *p;
    }
    aszOps[*piOps - 1][uiPos] = '\0';
    return ST_TRUE;
}

/*
 * uc15_imm_bits() - immediate width implied by a mnemonic: its .B/.W/.L
 * suffix, 8 for MOVEQ, 16 when unsized (TRAP, STOP, LINK, bit numbers,
 * shift counts).
 *
 * Parameters:
 *   szMnem [in] : upper-case mnemonic
 *
 * Returns:
 *   8, 16 or 32
 */
static int uc15_imm_bits(const char *szMnem)
{
    const char *pDot = strchr(szMnem, '.');

    if (strcmp(szMnem, "MOVEQ") == 0)
        return 8;
    if (pDot && pDot[1] == 'B')
        return 8;
    if (pDot && pDot[1] == 'L')
        return 32;
    return 16;
}

/*
 * uc15_mnem_equiv() - ST_TRUE if the SOURCE.S mnemonic and the
 * disassembler's one name the same encoding: equal, a DEVPAC3
 * immediate alias (ADD/SUB/CMP/AND/OR/EOR #imm = xxxI), an unsized
 * source branch for Bcc.S/Bcc (word), Bcc.W for Bcc, DBF for DBRA.
 *
 * Parameters:
 *   szSrc     [in] : source mnemonic (upper case)
 *   szDis     [in] : disassembler mnemonic (upper case)
 *   bFirstImm [in] : ST_TRUE if the first operand is an immediate
 *
 * Returns:
 *   ST_TRUE / ST_FALSE
 */
static st_bool_t uc15_mnem_equiv(const char *szSrc, const char *szDis,
                                 st_bool_t bFirstImm)
{
    static const char * const aszImm[] = {
        "ADD", "SUB", "CMP", "AND", "OR", "EOR", NULL
    };
    char        szAlias[24];
    const char *pDot = strchr(szSrc, '.');
    size_t      uiBase;
    size_t      uiDis;
    int         i;

    if (strcmp(szSrc, szDis) == 0)
        return ST_TRUE;
    if ((strcmp(szSrc, "DBF") == 0 && strcmp(szDis, "DBRA") == 0)
        || (strcmp(szSrc, "DBRA") == 0 && strcmp(szDis, "DBF") == 0))
        return ST_TRUE;

    uiBase = pDot ? (size_t)(pDot - szSrc) : strlen(szSrc);
    if (bFirstImm && pDot)
        for (i = 0; aszImm[i]; i++)
            if (strlen(aszImm[i]) == uiBase
                && strncmp(szSrc, aszImm[i], uiBase) == 0)
            {
                snprintf(szAlias, sizeof(szAlias), "%sI%s", aszImm[i],
                         pDot);
                if (strcmp(szAlias, szDis) == 0)
                    return ST_TRUE;
            }

    /* Branches: Bcc (DEVPAC picks the size) / Bcc.W vs Bcc */
    if (szSrc[0] == 'B' && strncmp(szDis, szSrc, uiBase) == 0)
    {
        uiDis = strlen(szDis);
        if (!pDot && (uiDis == uiBase
                      || (uiDis == uiBase + 2 && szDis[uiBase] == '.'
                          && szDis[uiBase + 1] == 'S')))
            return ST_TRUE;
        if (pDot && strcmp(pDot, ".W") == 0 && uiDis == uiBase)
            return ST_TRUE;
    }
    return ST_FALSE;
}

/*
 * uc15_classify() - compare one SOURCE.S instruction with one
 * disassembler result (see the file header for the categories).
 *
 * Parameters:
 *   szSrc [in] : normalised source instruction
 *   ptD   [in] : disassembler result for the same instruction
 *
 * Returns:
 *   UC15_MATCH / UC15_EQUIV / UC15_DCW / UC15_DIFF
 */
static int uc15_classify(const char *szSrc, const disasm_result_t *ptD)
{
    char      szDisRaw[UC15_MAX_LINE];
    char      szDisN[UC15_MAX_LINE];
    char      szSM[16];
    char      szDM[16];
    char      aszSO[UC15_MAX_OPS][UC15_MAX_LINE];
    char      aszDO[UC15_MAX_OPS][UC15_MAX_LINE];
    char      szSC[UC15_MAX_LINE];
    char      szDC[UC15_MAX_LINE];
    int       iSOps = 0;
    int       iDOps = 0;
    int       iBits;
    int       i;
    st_bool_t bBranch;

    if (!ptD->bValid || strcmp(ptD->szMnemonic, "DC.W") == 0)
        return UC15_DCW;

    if (ptD->szOperands[0])
        snprintf(szDisRaw, sizeof(szDisRaw), "%s %s", ptD->szMnemonic,
                 ptD->szOperands);
    else
        snprintf(szDisRaw, sizeof(szDisRaw), "%s", ptD->szMnemonic);
    uc15_normalize(szDisRaw, szDisN, sizeof(szDisN));
    if (strcmp(szSrc, szDisN) == 0)
        return UC15_MATCH;

    if (!uc15_split(szSrc, szSM, aszSO, &iSOps)
        || !uc15_split(szDisN, szDM, aszDO, &iDOps)
        || iSOps != iDOps)
        return UC15_DIFF;
    if (!uc15_mnem_equiv(szSM, szDM,
                         (iSOps > 0 && aszSO[0][0] == '#') ? ST_TRUE
                                                           : ST_FALSE))
        return UC15_DIFF;

    iBits   = uc15_imm_bits(szDM);
    bBranch = (szDM[0] == 'B' && strncmp(szDM, "BCHG", 4) != 0
               && strncmp(szDM, "BCLR", 4) != 0
               && strncmp(szDM, "BSET", 4) != 0
               && strncmp(szDM, "BTST", 4) != 0)
              || (szDM[0] == 'D' && szDM[1] == 'B');
    for (i = 0; i < iSOps; i++)
    {
        if (!uc15_canon_operand(aszSO[i], iBits,
                                bBranch && i == iSOps - 1, ptD->uiAddr,
                                szSC, sizeof(szSC))
            || !uc15_canon_operand(aszDO[i], iBits,
                                   bBranch && i == iSOps - 1, ptD->uiAddr,
                                   szDC, sizeof(szDC))
            || strcmp(szSC, szDC) != 0)
            return UC15_DIFF;
    }
    return UC15_EQUIV;
}

/*
 * uc15_fake() - fill a disassembler result by hand, for the comparator
 * self-tests of Group 1.
 *
 * Parameters:
 *   ptD    [out] : result to fill
 *   uiAddr [in]  : instruction address
 *   szMnem [in]  : mnemonic
 *   szOps  [in]  : operands
 *
 * Returns:
 *   Pointer to ptD
 */
static const disasm_result_t *uc15_fake(disasm_result_t *ptD,
                                        st_u32_t uiAddr,
                                        const char *szMnem,
                                        const char *szOps)
{
    memset(ptD, 0, sizeof(*ptD));
    ptD->uiAddr = uiAddr;
    ptD->bValid = (strcmp(szMnem, "DC.W") == 0) ? ST_FALSE : ST_TRUE;
    snprintf(ptD->szMnemonic, sizeof(ptD->szMnemonic), "%s", szMnem);
    snprintf(ptD->szOperands, sizeof(ptD->szOperands), "%s", szOps);
    return ptD;
}

/* ==================================================================
 * Group 1: the comparator itself
 * ================================================================== */

/*
 * uc15_test_comparator() - the SOURCE.S parser handles blank, comment
 * and label-only lines; the comparator accepts canonical equivalences
 * (number bases, immediate masking, '*' and label resolution, DEVPAC3
 * aliases) and rejects every genuine difference - so that a "DIFF = 0"
 * in Group 4 really means "identical".
 *
 * Code Coverage:
 *   none - test-local helpers only (uc15_parse_line, uc15_classify)
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc15_test_comparator(void)
{
    disasm_result_t tD;
    char            szLabel[UC15_MAX_NAME];
    char            szInstr[UC15_MAX_LINE];
    int             iRes;

    printf("\n--- Group 1: comparator self-test [N][R] ---\n");

    /* INTENT[INT-DIS-129 -> TC-DIS-538...541 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * the SOURCE.S line parser returns nothing for blank and comment
     * lines, a label without instruction for a label-only line, and
     * both for "LABEL:instr" written without a blank. */
    iRes = uc15_parse_line("", szLabel, szInstr);
    UC_TEST("[R] (TC-DIS-538) parse blank line -> nothing", iRes == 0);
    iRes = uc15_parse_line("\t; a comment", szLabel, szInstr);
    UC_TEST("[R] (TC-DIS-539) parse comment line -> nothing", iRes == 0);
    iRes = uc15_parse_line("MOVE_ST:", szLabel, szInstr);
    UC_TEST("[R] (TC-DIS-540) parse label-only line -> label only",
            iRes == UC15_LINE_LABEL && strcmp(szLabel, "MOVE_ST") == 0);
    iRes = uc15_parse_line("L0:move.b  L0(pc) , d0 ; c", szLabel, szInstr);
    UC_TEST("[R] (TC-DIS-541) parse \"L0:instr\" -> label + normalised "
            "instruction",
            iRes == (UC15_LINE_LABEL | UC15_LINE_INSTR)
            && strcmp(szLabel, "L0") == 0
            && strcmp(szInstr, "MOVE.B L0(PC),D0") == 0);

    /* Labels used by the comparator tests below; removed afterwards */
    uc15_label_add("UC15_T", -1, 0x1010u);

    /* INTENT[INT-DIS-130 -> TC-DIS-542...545, TC-DIS-566 ->
     *        REQ-DIS-005 -> UFR-HEX-005]:
     * equivalent spellings of the same encoding are accepted as EQUIV:
     * decimal vs hex displacement, a negative word immediate vs its
     * masked hex, a '*'-relative branch and a label PC-relative operand
     * resolved to the disassembler's absolute address, ADD #imm vs
     * ADDI, a PC-relative target below 0 in its 32-bit signed form. */
    UC_TEST("[N] (TC-DIS-542) 8(A3) == $8(A3)",
            uc15_classify("MOVE.B 8(A3),D5",
                          uc15_fake(&tD, 0x1000u, "MOVE.B", "$8(A3),D5"))
            == UC15_EQUIV);
    UC_TEST("[N] (TC-DIS-543) SUBI.W #-16385,$FFFFFFFE.L == "
            "#$BFFF,$FFFFFFFE",
            uc15_classify("SUBI.W #-16385,$FFFFFFFE.L",
                          uc15_fake(&tD, 0x1000u, "SUBI.W",
                                    "#$BFFF,$FFFFFFFE"))
            == UC15_EQUIV);
    UC_TEST("[N] (TC-DIS-544) BEQ *+16 at $1000 == BEQ.S $001010",
            uc15_classify("BEQ *+16",
                          uc15_fake(&tD, 0x1000u, "BEQ.S", "$001010"))
            == UC15_EQUIV);
    UC_TEST("[N] (TC-DIS-545) ADD.W UC15_T(PC,D1),D0 / ADD.W #1 == "
            "resolved / ADDI.W",
            uc15_classify("ADD.W UC15_T(PC,D1),D0",
                          uc15_fake(&tD, 0x1000u, "ADD.W",
                                    "$001010(PC,D1.W),D0"))
            == UC15_EQUIV
            && uc15_classify("ADD.W #1,D0",
                             uc15_fake(&tD, 0x1000u, "ADDI.W",
                                       "#$0001,D0"))
            == UC15_EQUIV);
    UC_TEST("[N] (TC-DIS-566) *-32766(PC) at $852 == $FFFF8854(PC) "
            "(32-bit signed)",
            uc15_classify("LEA *-32766(PC),A3",
                          uc15_fake(&tD, 0x852u, "LEA", "$FFFF8854(PC),A3"))
            == UC15_EQUIV
            && uc15_classify("BRA.W *-32766",
                             uc15_fake(&tD, 0x852u, "BRA", "$FFFF8854"))
            == UC15_EQUIV);

    /* INTENT[INT-DIS-131 -> TC-DIS-546...553, TC-DIS-567 -> REQ-DIS-005
     *        -> UFR-HEX-005]:
     * every genuine difference is a DIFF: register, operation size,
     * PC-relative target off by 2, branch to another address, abs.W vs
     * abs.L, unknown symbol, immediate value, index register size, a
     * target below 0 in its 24-bit form; and an undecoded word is DC.W,
     * never a pass. */
    UC_TEST("[R] (TC-DIS-546) wrong register -> DIFF",
            uc15_classify("MOVE.L D0,D1",
                          uc15_fake(&tD, 0x1000u, "MOVE.L", "D0,D2"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-547) wrong size -> DIFF",
            uc15_classify("MOVE.W D0,D1",
                          uc15_fake(&tD, 0x1000u, "MOVE.L", "D0,D1"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-548) PC-relative target off by 2 -> DIFF",
            uc15_classify("LEA *+2(PC),A0",
                          uc15_fake(&tD, 0x1000u, "LEA", "$001000(PC),A0"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-549) branch to another address -> DIFF",
            uc15_classify("BNE UC15_T",
                          uc15_fake(&tD, 0x1000u, "BNE.S", "$001012"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-550) abs.W vs abs.L -> DIFF",
            uc15_classify("TST.B $1234.W",
                          uc15_fake(&tD, 0x1000u, "TST.B", "$00001234"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-551) unknown symbol -> DIFF",
            uc15_classify("LEA NOWHERE(PC),A0",
                          uc15_fake(&tD, 0x1000u, "LEA", "$001010(PC),A0"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-552) immediate value / index size -> DIFF",
            uc15_classify("MOVE.W #$1234,D0",
                          uc15_fake(&tD, 0x1000u, "MOVE.W", "#$1235,D0"))
            == UC15_DIFF
            && uc15_classify("MOVE.W 4(A0,D1.L),D0",
                             uc15_fake(&tD, 0x1000u, "MOVE.W",
                                       "$4(A0,D1.W),D0"))
            == UC15_DIFF);
    UC_TEST("[R] (TC-DIS-553) undecoded word -> DC.W, not a pass",
            uc15_classify("RESET", uc15_fake(&tD, 0x1000u, "DC.W", "$4E70"))
            == UC15_DCW);
    UC_TEST("[R] (TC-DIS-567) target below 0 in 24-bit form $FF8854 -> "
            "DIFF",
            uc15_classify("LEA *-32766(PC),A3",
                          uc15_fake(&tD, 0x852u, "LEA", "$FF8854(PC),A3"))
            == UC15_DIFF
            && uc15_classify("BRA.W *-32766",
                             uc15_fake(&tD, 0x852u, "BRA", "$FF8854"))
            == UC15_DIFF);

    g_uc15_iLblCount = 0;
}

/* ==================================================================
 * Group 2: load SOURCE.PRG and disassemble its whole .text
 * ================================================================== */

/*
 * uc15_test_load_disasm() - SOURCE.PRG loads as a PRG with the known
 * .text size, and disasm_range() walks the whole section into exactly
 * the number of instructions of SOURCE.S, the last one ending on the
 * last byte of .text.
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
static void uc15_test_load_disasm(void)
{
    load_context_t        *ptLoad;
    const disasm_result_t *ptLast;
    st_u8_t               *pText;
    st_error_t             eRet;

    printf("\n--- Group 2: load + disassemble SOURCE.PRG [N] ---\n");

    ptLoad = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [DISASM]2. Disassemble each instruction until end of buffer -- */
    /* INTENT[INT-DIS-132 -> TC-DIS-554...557 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * the DEVPAC3 reference binary loads with its 10218-byte .text and
     * disassembles, without error, into 2525 instructions that tile the
     * section exactly. */
    UC_CHECK("(INT-DIS-132) [Chk] load_file(SOURCE.PRG)",
             load_file(UC15_PRG_PATH));
    UC_TEST("[N] (TC-DIS-554) SOURCE.PRG loaded as PRG, .text 10218 bytes",
            ptLoad->bLoaded == ST_TRUE && ptLoad->eType == LOAD_TYPE_PRG
            && ptLoad->uiTextSize == UC15_TEXT_SIZE);

    g_uc15_uiBase     = ptLoad->uiLoadAddr;
    g_uc15_uiTextSize = ptLoad->uiTextSize;
    pText = (st_u8_t *)st_get_ram_pointer(g_uc15_uiBase);
    eRet = (pText != NULL)
         ? disasm_range(pText, g_uc15_uiTextSize, g_uc15_uiBase,
                        g_uc15_atDis, UC15_MAX_INSTR, &g_uc15_uiDisCount)
         : ST_ERROR;
    UC_TEST("[N] (TC-DIS-555) disasm_range(.text) -> ST_NO_ERROR",
            eRet == ST_NO_ERROR);
    UC_TEST("[N] (TC-DIS-556) disasm_range(.text) -> 2525 instructions",
            g_uc15_uiDisCount == (size_t)UC15_INSTR_COUNT);

    ptLast = (g_uc15_uiDisCount > 0)
           ? &g_uc15_atDis[g_uc15_uiDisCount - 1] : NULL;
    UC_TEST("[N] (TC-DIS-557) last instruction ends on the last .text byte",
            ptLast != NULL
            && ptLast->uiAddr + 2u * (st_u32_t)ptLast->iWordCount
               == g_uc15_uiBase + g_uc15_uiTextSize);
}

/* ==================================================================
 * Group 3: parse SOURCE.S
 * ================================================================== */

/*
 * uc15_test_parse_source() - SOURCE.S yields one instruction per
 * disassembled one, contains no directive (every line is a real 68000
 * instruction, a label, a comment or blank), and its labels all
 * resolve to an address inside .text.
 *
 * Code Coverage:
 *   none - test-local helpers only (uc15_parse_line, uc15_label_add)
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc15_test_parse_source(void)
{
    FILE     *fSrc;
    char      szLine[512];
    char      szLabel[UC15_MAX_NAME];
    char      szInstr[UC15_MAX_LINE];
    size_t    uiL;
    int       iFlags;
    int       iLine = 0;
    int       iBad  = 0;
    int       i;
    st_u32_t  uiEnd;

    printf("\n--- Group 3: parse SOURCE.S [N] ---\n");

    /* INTENT[INT-DIS-133 -> TC-DIS-558...561 -> REQ-DIS-005 ->
     *        UFR-HEX-005]:
     * SOURCE.S holds exactly the 2525 instructions of SOURCE.PRG and 141
     * labels, and no directive at all: nothing in the file is skipped by
     * the comparison. Each label resolves to the address of the
     * instruction that follows it (or to the end of .text). */
    fSrc = fopen(UC15_SRC_PATH, "r");
    UC_TEST("[N] (TC-DIS-558) SOURCE.S opens", fSrc != NULL);
    if (!fSrc)
        return;
    while (fgets(szLine, (int)sizeof(szLine), fSrc))
    {
        iLine++;
        uiL = strlen(szLine);
        while (uiL > 0 && (szLine[uiL - 1] == '\n'
                           || szLine[uiL - 1] == '\r'))
            szLine[--uiL] = '\0';
        iFlags = uc15_parse_line(szLine, szLabel, szInstr);
        if (iFlags & UC15_LINE_LABEL)
            uc15_label_add(szLabel, g_uc15_iSrcCount, 0u);
        if (iFlags & UC15_LINE_DIRECT)
        {
            g_uc15_iDirectives++;
            printf("  [DIRECTIVE] line %d: %s\n", iLine, szLine);
        }
        if ((iFlags & UC15_LINE_INSTR) && g_uc15_iSrcCount < UC15_MAX_INSTR)
        {
            snprintf(g_uc15_aszSrc[g_uc15_iSrcCount], UC15_MAX_LINE, "%s",
                     szInstr);
            g_uc15_aiSrcLine[g_uc15_iSrcCount] = iLine;
            g_uc15_iSrcCount++;
        }
    }
    fclose(fSrc);

    UC_TEST("[N] (TC-DIS-559) SOURCE.S: 2525 instructions == disasm count",
            g_uc15_iSrcCount == UC15_INSTR_COUNT
            && (size_t)g_uc15_iSrcCount == g_uc15_uiDisCount);
    UC_TEST("[N] (TC-DIS-560) SOURCE.S: 0 directive (nothing skipped)",
            g_uc15_iDirectives == 0);

    uiEnd = g_uc15_uiBase + g_uc15_uiTextSize;
    for (i = 0; i < g_uc15_iLblCount; i++)
    {
        if (g_uc15_atLbl[i].iInstrIdx < (int)g_uc15_uiDisCount)
            g_uc15_atLbl[i].uiAddr =
                g_uc15_atDis[g_uc15_atLbl[i].iInstrIdx].uiAddr;
        else
            g_uc15_atLbl[i].uiAddr = uiEnd;
        if (g_uc15_atLbl[i].uiAddr < g_uc15_uiBase
            || g_uc15_atLbl[i].uiAddr > uiEnd)
            iBad++;
    }
    UC_TEST("[N] (TC-DIS-561) SOURCE.S: 141 labels, all inside .text",
            g_uc15_iLblCount == UC15_LABEL_COUNT && iBad == 0);
}

/* ==================================================================
 * Group 4: instruction-by-instruction comparison
 * ================================================================== */

/*
 * uc15_test_compare() - every SOURCE.S instruction is MATCH or EQUIV
 * with its disassembly: no DC.W (the whole 68000 instruction set is
 * decoded, including the privileged/trap ones added on 2026-11-11), no
 * DIFF.
 *
 * Code Coverage:
 *   disassemble.c:
 *   -- [DISASM]159. DISPATCH BRANCH: STOP #imm (0x4E72) --
 *   -- [DISASM]189. RESULT: format the 16-bit SR value as a word
 *      immediate -> "STOP #$XXXX" --
 *   -- [DISASM]186. DISPATCH BRANCH: RESET/TRAPV -> disasm_no_operand()
 *      --
 *   -- [DISASM]187. DISPATCH BRANCH: MOVE USP 0x4E6x (bit 3: 1 =
 *      USP->An); RESULT: MOVE.L form --
 *   -- [DISASM]185. DISPATCH BRANCH: 0x4AFC = official ILLEGAL opcode
 *      (TAS #imm slot) --
 *   -- [DISASM]190. DISPATCH BRANCH: 0 <= target <= $FFFFFF -> $XXXXXX,
 *      else 32-bit $XXXXXXXX --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc15_test_compare(void)
{
    int iCount = g_uc15_iSrcCount < (int)g_uc15_uiDisCount
               ? g_uc15_iSrcCount : (int)g_uc15_uiDisCount;
    int aiCat[4] = { 0, 0, 0, 0 };
    int iCat;
    int i;

    printf("\n--- Group 4: SOURCE.S vs disassembly [N] ---\n");

    /* -- [DISASM]159. DISPATCH BRANCH: STOP #imm (0x4E72) -- */
    /* -- [DISASM]189. RESULT: format the 16-bit SR value as a word
     * immediate -> "STOP #$XXXX" -- */
    /* -- [DISASM]186. DISPATCH BRANCH: RESET/TRAPV -> disasm_no_operand()
     * -- */
    /* -- [DISASM]187. DISPATCH BRANCH: MOVE USP 0x4E6x (bit 3: 1 =
     * USP->An); RESULT: MOVE.L form -- */
    /* -- [DISASM]185. DISPATCH BRANCH: 0x4AFC = official ILLEGAL opcode
     * (TAS #imm slot) -- */
    /* -- [DISASM]190. DISPATCH BRANCH: 0 <= target <= $FFFFFF -> $XXXXXX,
     * else 32-bit $XXXXXXXX -- */
    /* INTENT[INT-DIS-134 -> TC-DIS-562...565 -> REQ-DIS-038 ->
     *        UFR-HEX-005]:
     * all 2525 instructions compare, none is DC.W (STOP, RESET, TRAPV,
     * MOVE USP and ILLEGAL included), none differs; each one is either
     * an exact textual MATCH or a canonical EQUIV. */
    for (i = 0; i < iCount; i++)
    {
        iCat = uc15_classify(g_uc15_aszSrc[i], &g_uc15_atDis[i]);
        aiCat[iCat]++;
        if (iCat == UC15_DIFF || iCat == UC15_DCW)
            printf("  [%s] line %d $%06X | src=%-40s | dis=%s %s\n",
                   iCat == UC15_DIFF ? "DIFF" : "DC.W",
                   g_uc15_aiSrcLine[i], (unsigned)g_uc15_atDis[i].uiAddr,
                   g_uc15_aszSrc[i], g_uc15_atDis[i].szMnemonic,
                   g_uc15_atDis[i].szOperands);
    }
    printf("  instructions %d : MATCH %d, EQUIV %d, DC.W %d, DIFF %d\n",
           iCount, aiCat[UC15_MATCH], aiCat[UC15_EQUIV], aiCat[UC15_DCW],
           aiCat[UC15_DIFF]);

    UC_TEST("[N] (TC-DIS-562) all 2525 instructions compared",
            iCount == UC15_INSTR_COUNT);
    UC_TEST("[N] (TC-DIS-563) DC.W == 0 (whole 68000 set decoded)",
            aiCat[UC15_DCW] == 0);
    UC_TEST("[N] (TC-DIS-564) DIFF == 0",
            aiCat[UC15_DIFF] == 0);
    UC_TEST("[N] (TC-DIS-565) MATCH + EQUIV == instructions compared",
            aiCat[UC15_MATCH] + aiCat[UC15_EQUIV] == iCount);
}

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC15" };

    printf("================================================================\n");
    printf(" ST4Ever UC15 - disassembler torture test: SOURCE.PRG vs\n"
           " SOURCE.S (DEVPAC3, real ATARI ST)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC15) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc15_test_comparator();
        uc15_test_load_disasm();
        uc15_test_parse_source();
        uc15_test_compare();
    } else printf("  [SKIP] (UC15) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
        printf(" UC15 RESULT: ALL TESTS PASSED\n");
    else
        printf(" UC15 RESULT: %d FAILURE(S)\n", g_uc_fails);
    printf("================================================================\n");
    return (g_uc_fails == 0) ? 0 : 1;
}
