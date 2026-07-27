/*
 * use_case_07.c - UC7: file load into emulated ST RAM (load.h/load.c)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Test Strategy explained in R23/R24/R25: load.c is a lifecycle module
 * (like trace/dir), owned by ST4Ever_context_t via ptCtx->ptSTLoadCtx.
 * INT-LOD-001/TC-LOD-001..002 (load_init nominal/robustness) are already
 * covered in use_case_00.c ("Init 'load' command" test group), and
 * INT-LOD-002/TC-LOD-003 (hello.prg dispatch through the real load.c
 * path) is already covered in use_case_01.c's CPU test group - this file
 * does not duplicate either, it continues the TC-LOD/INT-LOD numbering
 * from there (INT-LOD-003+, TC-LOD-004+) to close the remaining gaps.
 *
 * This pass absorbs the intent of two files, both retired:
 *   - The pre-R23 use_case_07.c (binary/PRG/robustness scenarios, old
 *     TEST MATRIX N/R/S style, no inline tag citations).
 *   - use_case_15.c (fixup/BSS/absolute-flag/multi-fixup/bad-fixup
 *     scenarios) - that file called the pre-refactor API directly
 *     (load_init(&tMachine), load_get_state(), tMachine.aRam[...]) which
 *     no longer exists in load.c (load_init(st_u64_t)/load_get_context()
 *     today) and was never part of `make tests`' UC_FILES - genuinely
 *     dead code, not a regression risk to remove. Its fixtures
 *     (use_cases/UC15/ *.prg) are reused here unchanged.
 *
 * Fixtures:
 *   use_cases/UC01/hello.prg        - valid PRG, no fixups, 4-byte .text
 *   use_cases/UC07/hello.txt        - plain text, ~70 bytes
 *   use_cases/UC07/hello.bin        - raw binary, 16 bytes (0x00..0x0F)
 *   use_cases/UC07/bad_magic.prg    - PRG with wrong magic (0xDEAD)
 *   use_cases/UC07/test.st          - fake disk image (extension check)
 *   use_cases/UC07/noext            - no extension at all (8 bytes)
 *   use_cases/UC07/symtab.prg       - text=2, sym_sz=8 (nominal symtab skip)
 *   use_cases/UC07/badsym.prg       - text=2, sym_sz=100, truncated (short-read)
 *   use_cases/UC07/skip254.prg      - fixup 0x01 long-distance-skip -> OOR
 *   use_cases/UC07/eofnoterm.prg    - fixup list ends at EOF, no 0x00
 *   use_cases/UC07/short_header.prg - 10 bytes total (< 28-byte header)
 *   use_cases/UC07/huge_footprint.prg - bss_sz alone > ST_LOAD_MAX_SIZE
 *   use_cases/UC07/short_body.prg   - text_sz=100, only 5 bytes present
 *   use_cases/UC15/fixup.prg        - 1 fixup: JMP abs.L $0 -> relocated
 *   use_cases/UC15/bss.prg          - .text=RTS, bss=16, no fixups
 *   use_cases/UC15/absolute.prg     - abs_flag=1, no fixup table in file
 *   use_cases/UC15/multi_fixup.prg  - 2 fixups at offsets 2 and 8
 *   use_cases/UC15/bad_fixup.prg    - fixup offset=100 out of range
 *   build/uc07_huge.bin             - generated at runtime, > ST_LOAD_MAX_SIZE
 *
 * TEST MATRIX - UC7:
 *   [N] Nominal    : ~55 tests - see per-group Code Coverage headers below
 *   [R] Robustness : ~15 tests - NULL/non-existent/oversized/truncated/
 *                                out-of-range fixup scenarios
 *   [S] Skipped    :   0 tests
 *
 * Code Coverage: load.c [LOAD]1..40 (38/40 tested + retro-cited, 2
 * rationale - see "Untestable tag rationale" below).
 *
 * Traceability:
 *   INT-LOD-003..025 -> TC-LOD-004..073 -> REQ-LOD-001..022 -> UFR-LOD-001..008
 */

#include "use_cases.h"
#include "../src/load.h"
#include "../src/file.h"

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC07_TXT_PATH        "use_cases/UC07/hello.txt"
#define UC07_BIN_PATH        "use_cases/UC07/hello.bin"
#define UC07_BADPRG_PATH     "use_cases/UC07/bad_magic.prg"
#define UC07_ST_PATH         "use_cases/UC07/test.st"
#define UC07_NOEXT_PATH      "use_cases/UC07/noext"
#define UC07_SYMTAB_PATH     "use_cases/UC07/symtab.prg"
#define UC07_BADSYM_PATH     "use_cases/UC07/badsym.prg"
#define UC07_SKIP254_PATH    "use_cases/UC07/skip254.prg"
#define UC07_EOFNOTERM_PATH  "use_cases/UC07/eofnoterm.prg"
#define UC07_SHORTHDR_PATH   "use_cases/UC07/short_header.prg"
#define UC07_HUGEFOOT_PATH   "use_cases/UC07/huge_footprint.prg"
#define UC07_SHORTBODY_PATH  "use_cases/UC07/short_body.prg"
#define UC07_HUGEBIN_PATH    "build/uc07_huge.bin"
#define UC01_PRG_PATH        "use_cases/UC01/hello.prg"
#define UC15_FIXUP_PATH      "use_cases/UC15/fixup.prg"
#define UC15_BSS_PATH        "use_cases/UC15/bss.prg"
#define UC15_ABS_PATH        "use_cases/UC15/absolute.prg"
#define UC15_MULTI_PATH      "use_cases/UC15/multi_fixup.prg"
#define UC15_BADFX_PATH      "use_cases/UC15/bad_fixup.prg"

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

/*
 * uc07_check_log_entry() - Verify a tag and message appear on the same
 *                          line in TRACE_LOGFILE (same helper shape as
 *                          use_case_01.c's uc01_check_log_entry()).
 *
 * Parameters:
 *   szTag     [in] : Tag string to find, e.g. "[ERR ]".
 *   szContent [in] : Message fragment that must appear on the same line.
 *
 * Returns:
 *   ST_TRUE  if at least one line contains both szTag and szContent.
 *   ST_FALSE otherwise (file missing, tag absent, or content absent).
 */
static st_bool_t uc07_check_log_entry(const char *szTag,
                                       const char *szContent)
{
    FILE     *pFile;
    char      szLine[TRACE_VIEW_LINE_LEN];
    st_bool_t bFound;

    if (szTag == NULL || szContent == NULL)
    {
        return ST_FALSE;
    }

    bFound = ST_FALSE;
    pFile  = fopen(TRACE_LOGFILE, "r");
    if (pFile == NULL)
    {
        return ST_FALSE;
    }

    while (fgets(szLine, (int)sizeof(szLine), pFile) != NULL)
    {
        if (strstr(szLine, szTag)     != NULL
        &&  strstr(szLine, szContent) != NULL)
        {
            bFound = ST_TRUE;
        }
    }

    fclose(pFile);
    return bFound;
}

/*
 * uc07_make_huge_bin() - Generate a raw file strictly larger than
 *                        ST_LOAD_MAX_SIZE under build/ (gitignored, not
 *                        a committed fixture - see CLAUDE.md R24/R25
 *                        precedent of runtime temp files in build/).
 *
 * Parameters:
 *   szPath [in] : Destination path.
 *
 * Returns:
 *   ST_NO_ERROR on success, ST_ERROR on any I/O failure.
 */
static st_error_t uc07_make_huge_bin(const char *szPath)
{
    file_t  *ptFile;
    st_u8_t  aBuf[4096];
    size_t   uiTotal;

    memset(aBuf, 0, sizeof(aBuf));
    ptFile  = NULL;
    uiTotal = 0;

    if (file_open(szPath, FILE_MODE_WRITE, &ptFile) != ST_NO_ERROR)
        return ST_ERROR;

    while (uiTotal <= (size_t)ST_LOAD_MAX_SIZE)
    {
        if (file_write(ptFile, aBuf, sizeof(aBuf)) != ST_NO_ERROR)
        {
            file_close(&ptFile);
            return ST_ERROR;
        }
        uiTotal += sizeof(aBuf);
    }

    file_close(&ptFile);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Group 1: load_shutdown lifecycle + load_file before init + re-init
 * ------------------------------------------------------------------ */

/*
 * uc07_test_lifecycle() - load_shutdown() reset/idempotency,
 *                         load_file() before load_init(), and re-init
 *                         to restore the module for the remaining groups.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]33. Reset context to zero and restore the object header --
 *   -- [LOAD]35. Reject calls before load_init() attached a machine --
 *   -- [LOAD]1. Attach an existing ST machine --
 *   -- [LOAD]2. Init returns context sructure --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_lifecycle(void)
{
    load_context_t *ptLoadCtx;

    printf("\n--- Group 1: load_shutdown lifecycle + re-init ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]33. Reset context to zero and restore the object header -- */
    /* INTENT[INT-LOD-003 → TC-LOD-004...007 → REQ-LOD-001,REQ-LOD-013 → UFR-LOD-001]:
     * load_shutdown() resets state to bLoaded=FALSE and is idempotent;
     * load_file() called after shutdown (module detached) fails cleanly. */
    UC_CHECK("(INT-LOD-003) [Chk] load_shutdown()", load_shutdown());
    UC_TEST("[N] (TC-LOD-004) load_shutdown() -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-005) bLoaded==FALSE after shutdown",
            ptLoadCtx->bLoaded == ST_FALSE);

    /* -- [LOAD]35. Reject calls before load_init() attached a machine -- */
    UC_TEST("[R] (TC-LOD-006) load_file() after shutdown -> ST_ERROR",
            load_file(UC07_TXT_PATH) == ST_ERROR);

    UC_TEST("[R] (TC-LOD-007) double load_shutdown() -> ST_NO_ERROR",
            load_shutdown() == ST_NO_ERROR);

    /* -- [LOAD]1. Attach an existing ST machine -- */
    /* -- [LOAD]2. Init returns context sructure -- */
    /* INTENT[INT-LOD-004 → TC-LOD-008...009 → REQ-LOD-001 → UFR-LOD-001]:
     * re-attaching a valid ST machine restores the module for the rest
     * of this file's tests (same pointer address as ptCtx->ptSTLoadCtx,
     * only the singleton's fields are reset - see load_shutdown() above). */
    UC_CHECK("(INT-LOD-004) [Chk] load_init(ptSTMachineCtx) re-attach",
             load_init(ptCtx->ptSTMachineCtx));
    UC_TEST("[N] (TC-LOD-008) load_init() re-attach -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-009) bIsMachineOn==TRUE after re-init",
            ptLoadCtx->bIsMachineOn == ST_TRUE);
}

/* ------------------------------------------------------------------
 * Group 2: load_file guards - NULL / non-existent / no-extension
 * ------------------------------------------------------------------ */

/*
 * uc07_test_path_guards() - load_file(NULL), a non-existent path, and a
 *                           file with no extension at all (empty szExt
 *                           reaches both load_is_prg_ext() and
 *                           load_is_image_ext()'s guard).
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]34. Reject a NULL szPath --
 *   -- [LOAD]37. Path does not exist --
 *   -- [LOAD]8. Reject NULL/empty extension before any comparison --
 *   -- [LOAD]10. Reject NULL/empty extension before any comparison --
 *   -- [LOAD]40. Fallback: verbatim raw/binary copy --
 *   -- [LOAD]38. Path is a directory -> use 'mount' instead --
 *   -- [LOAD]11. Match against the known disk-image extensions --
 *   -- [LOAD]39. Path is a disk image extension -> use 'mount' instead --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_path_guards(void)
{
    load_context_t *ptLoadCtx;

    printf("\n--- Group 2: load_file path guards ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]34. Reject a NULL szPath -- */
    /* -- [LOAD]37. Path does not exist -- */
    /* INTENT[INT-LOD-005 → TC-LOD-010...011 → REQ-LOD-003,REQ-LOD-004 → UFR-LOD-001]:
     * NULL szPath and a non-existent path are both rejected with
     * ST_ERROR before any file I/O is attempted. */
    UC_TEST("[R] (TC-LOD-010) load_file(NULL) -> ST_ERROR",
            load_file(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-LOD-011) load_file(non-existent) -> ST_ERROR",
            load_file("use_cases/UC07/no_such_file.bin") == ST_ERROR);

    /* -- [LOAD]8. Reject NULL/empty extension before any comparison -- */
    /* -- [LOAD]10. Reject NULL/empty extension before any comparison -- */
    /* -- [LOAD]40. Fallback: verbatim raw/binary copy -- */
    /* INTENT[INT-LOD-006 → TC-LOD-012...013 → REQ-xxx-yyy → UFR-LOD-002,UFR-LOD-003]:
     * A path with no extension at all (empty szExt from file_stat())
     * reaches the empty-string branch of both load_is_prg_ext() and
     * load_is_image_ext(), neither of which match - the file falls
     * through to the verbatim binary loader. */
    UC_CHECK("(INT-LOD-006) [Chk] load_file(noext)", load_file(UC07_NOEXT_PATH));
    UC_TEST("[N] (TC-LOD-012) load_file(noext) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-013) noext: eType==LOAD_TYPE_BINARY",
            ptLoadCtx->eType == LOAD_TYPE_BINARY);

    /* -- [LOAD]38. Path is a directory -> use 'mount' instead -- */
    /* -- [LOAD]11. Match against the known disk-image extensions -- */
    /* -- [LOAD]39. Path is a disk image extension -> use 'mount' instead -- */
    /* INTENT[INT-LOD-026 → TC-LOD-074...075 → REQ-LOD-010,REQ-LOD-011 → UFR-LOD-002]:
     * A directory path, and a path whose extension matches a known disk
     * image type (.st/.msa/.stx), are both rejected with ST_ERROR and a
     * "use mount" message - load_file() never touches RAM for either. */
    UC_TEST("[N] (TC-LOD-074) load_file(directory) -> ST_ERROR",
            load_file("use_cases/UC07") == ST_ERROR);
    UC_TEST("[N] (TC-LOD-075) load_file(test.st disk image) -> ST_ERROR",
            load_file(UC07_ST_PATH) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 3: binary / raw load (nominal + oversized)
 * ------------------------------------------------------------------ */

/*
 * uc07_test_binary_load() - hello.bin / hello.txt verbatim load, and a
 *                           runtime-generated file larger than
 *                           ST_LOAD_MAX_SIZE.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]23. Open failure -> ST_ERROR --
 *   -- [LOAD]24. Streaming read error -> close + ST_ERROR --
 *   -- [LOAD]26. Update load state for a successful binary/text load --
 *   -- [LOAD]22. Reject a file larger than ST_LOAD_MAX_SIZE --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_binary_load(void)
{
    load_context_t *ptLoadCtx;
    st_u8_t          uByte;

    printf("\n--- Group 3: binary / raw load ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]23. Open failure -> ST_ERROR -- */
    /* -- [LOAD]24. Streaming read error -> close + ST_ERROR -- */
    /* -- [LOAD]26. Update load state for a successful binary/text load -- */
    /* INTENT[INT-LOD-007 → TC-LOD-014...022 → REQ-LOD-005,REQ-LOD-006 → UFR-LOD-002,UFR-LOD-003]:
     * hello.bin (16 bytes, 0x00..0x0F) is copied verbatim to RAM at
     * ST_LOAD_BASE; state fields (path/addr/size) and RAM content match. */
    UC_CHECK("(INT-LOD-007) [Chk] load_file(hello.bin)", load_file(UC07_BIN_PATH));
    UC_TEST("[N] (TC-LOD-014) load_file(hello.bin) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-015) binary: bLoaded==TRUE", ptLoadCtx->bLoaded == ST_TRUE);
    UC_TEST("[N] (TC-LOD-016) binary: eType==LOAD_TYPE_BINARY",
            ptLoadCtx->eType == LOAD_TYPE_BINARY);
    UC_TEST("[N] (TC-LOD-017) binary: uiLoadAddr==ST_LOAD_BASE",
            ptLoadCtx->uiLoadAddr == ST_LOAD_BASE);
    UC_TEST("[N] (TC-LOD-018) binary: uiSize==16", ptLoadCtx->uiSize == 16u);
    UC_TEST("[N] (TC-LOD-019) binary: szPath contains 'hello.bin'",
            strstr(ptLoadCtx->szPath, "hello.bin") != NULL);
    st_read_byte(ST_LOAD_BASE, &uByte);
    UC_TEST("[N] (TC-LOD-020) binary: RAM[LOAD_BASE+0]==0x00", uByte == 0x00u);
    st_read_byte(ST_LOAD_BASE + 7, &uByte);
    UC_TEST("[N] (TC-LOD-021) binary: RAM[LOAD_BASE+7]==0x07", uByte == 0x07u);
    st_read_byte(ST_LOAD_BASE + 15, &uByte);
    UC_TEST("[N] (TC-LOD-022) binary: RAM[LOAD_BASE+15]==0x0F", uByte == 0x0Fu);

    /* -- [LOAD]26. Update load state for a successful binary/text load -- */
    /* INTENT[INT-LOD-008 → TC-LOD-023...025 → REQ-LOD-005 → UFR-LOD-002,UFR-LOD-003]:
     * A text file (no special extension handling) is treated as
     * LOAD_TYPE_BINARY the same way; RAM[LOAD_BASE] holds its first byte. */
    UC_CHECK("(INT-LOD-008) [Chk] load_file(hello.txt)", load_file(UC07_TXT_PATH));
    UC_TEST("[N] (TC-LOD-023) load_file(hello.txt) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-024) txt: eType==LOAD_TYPE_BINARY",
            ptLoadCtx->eType == LOAD_TYPE_BINARY);
    st_read_byte(ST_LOAD_BASE, &uByte);
    UC_TEST("[N] (TC-LOD-025) txt: RAM[LOAD_BASE]=='H' (start of 'Hello')",
            uByte == 'H');

    /* -- [LOAD]22. Reject a file larger than ST_LOAD_MAX_SIZE -- */
    /* INTENT[INT-LOD-009 → TC-LOD-026 → REQ-LOD-012 → UFR-LOD-003]:
     * A raw file whose on-disk size (via file_stat()) exceeds
     * ST_LOAD_MAX_SIZE is rejected with ST_ERROR before any RAM copy. */
    UC_CHECK("(INT-LOD-009) [Chk] generate build/uc07_huge.bin (> ST_LOAD_MAX_SIZE)",
             uc07_make_huge_bin(UC07_HUGEBIN_PATH));
    UC_TEST("[R] (TC-LOD-026) load_file(oversized raw file) -> ST_ERROR",
            load_file(UC07_HUGEBIN_PATH) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 4: PRG header parsing - nominal + guard scenarios
 * ------------------------------------------------------------------ */

/*
 * uc07_test_prg_header() - hello.prg nominal load; bad magic; header
 *                          truncated below 28 bytes; declared footprint
 *                          exceeding RAM; declared .text/.data larger
 *                          than the bytes actually present in the file.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]4. Validate the 0x601A magic header --
 *   -- [LOAD]5. Read .text + .data into ST RAM at ST_LOAD_BASE --
 *   -- [LOAD]7. Update load state with loaded PRG metadata --
 *   -- [LOAD]9. Match against the known PRG-type extensions --
 *   -- [LOAD]15. uiOffset==0 is the conventional "no fixups" signal --
 *   -- [LOAD]27. File too short for the 28-byte header --
 *   -- [LOAD]28. Total footprint (.text+.data+.bss) exceeds RAM --
 *   -- [LOAD]29. Short read while loading .text+.data --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_prg_header(void)
{
    load_context_t *ptLoadCtx;
    st_u8_t          uByte;

    printf("\n--- Group 4: PRG header parsing ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]4. Validate the 0x601A magic header -- */
    /* -- [LOAD]5. Read .text + .data into ST RAM at ST_LOAD_BASE -- */
    /* -- [LOAD]7. Update load state with loaded PRG metadata -- */
    /* -- [LOAD]9. Match against the known PRG-type extensions -- */
    /* -- [LOAD]15. uiOffset==0 is the conventional "no fixups" signal -- */
    /* INTENT[INT-LOD-010 → TC-LOD-027...034 → REQ-LOD-007,REQ-LOD-015 → UFR-LOD-004]:
     * hello.prg (magic 0x601A, 4-byte .text, no fixups) loads cleanly:
     * eType=PRG, uiSize=4, uiFixupCount=0, and RAM holds the MOVEQ #42
     * opcode unchanged. */
    UC_CHECK("(INT-LOD-010) [Chk] load_file(hello.prg)", load_file(UC01_PRG_PATH));
    UC_TEST("[N] (TC-LOD-027) load_file(hello.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-028) PRG: eType==LOAD_TYPE_PRG",
            ptLoadCtx->eType == LOAD_TYPE_PRG);
    UC_TEST("[N] (TC-LOD-029) PRG: bLoaded==TRUE", ptLoadCtx->bLoaded == ST_TRUE);
    UC_TEST("[N] (TC-LOD-030) PRG: uiLoadAddr==ST_LOAD_BASE",
            ptLoadCtx->uiLoadAddr == ST_LOAD_BASE);
    UC_TEST("[N] (TC-LOD-031) PRG: uiSize==4 (.text only, no .data/.bss)",
            ptLoadCtx->uiSize == 4u);
    UC_TEST("[N] (TC-LOD-032) PRG: uiFixupCount==0 (hello.prg has none)",
            ptLoadCtx->uiFixupCount == 0u);
    st_read_byte(ST_LOAD_BASE, &uByte);
    UC_TEST("[N] (TC-LOD-033) PRG: RAM[LOAD_BASE+0]==0x70 (MOVEQ opcode hi)",
            uByte == 0x70u);
    st_read_byte(ST_LOAD_BASE + 1, &uByte);
    UC_TEST("[N] (TC-LOD-034) PRG: RAM[LOAD_BASE+1]==0x2A (MOVEQ #42)",
            uByte == 0x2Au);

    /* -- [LOAD]4. Validate the 0x601A magic header -- */
    /* INTENT[INT-LOD-011 → TC-LOD-035...036 → REQ-LOD-008 → UFR-LOD-004]:
     * A PRG with the wrong magic (0xDEAD) is rejected; the previously
     * loaded state (hello.prg) is left completely unchanged. */
    UC_TEST("[R] (TC-LOD-035) load_file(bad_magic.prg) -> ST_ERROR",
            load_file(UC07_BADPRG_PATH) == ST_ERROR);
    UC_TEST("[N] (TC-LOD-036) state unchanged after bad magic (still hello.prg)",
            ptLoadCtx->eType == LOAD_TYPE_PRG && ptLoadCtx->uiTextSize == 4u);

    /* -- [LOAD]27. File too short for the 28-byte header -- */
    /* INTENT[INT-LOD-012 → TC-LOD-037 → REQ-xxx-yyy → UFR-LOD-004]:
     * A file shorter than the mandatory 28-byte PRG header is rejected
     * with ST_ERROR before any header field is interpreted. */
    UC_TEST("[R] (TC-LOD-037) load_file(short_header.prg) -> ST_ERROR",
            load_file(UC07_SHORTHDR_PATH) == ST_ERROR);

    /* -- [LOAD]28. Total footprint (.text+.data+.bss) exceeds RAM -- */
    /* INTENT[INT-LOD-013 → TC-LOD-038 → REQ-xxx-yyy → UFR-LOD-004]:
     * A PRG whose declared .bss alone exceeds ST_LOAD_MAX_SIZE is
     * rejected with ST_ERROR before any content byte is read (the
     * declared size in the header is enough to reject it). */
    UC_TEST("[R] (TC-LOD-038) load_file(huge_footprint.prg) -> ST_ERROR",
            load_file(UC07_HUGEFOOT_PATH) == ST_ERROR);

    /* -- [LOAD]29. Short read while loading .text+.data -- */
    /* INTENT[INT-LOD-014 → TC-LOD-039 → REQ-xxx-yyy → UFR-LOD-004]:
     * A PRG declaring a .text size larger than the bytes actually
     * present in the file is rejected with ST_ERROR (short read). */
    UC_TEST("[R] (TC-LOD-039) load_file(short_body.prg) -> ST_ERROR",
            load_file(UC07_SHORTBODY_PATH) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 5: symbol table skip - nominal + short-read
 * ------------------------------------------------------------------ */

/*
 * uc07_test_symtab_skip() - symtab.prg (uiSymSize>0, exactly matching
 *                           bytes present) and badsym.prg (uiSymSize
 *                           larger than the bytes actually available).
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]12. Discard uiCount bytes in bounded chunks --
 *   -- [LOAD]31. Skip the symbol table before the fixup table --
 *   -- [LOAD]13. Short read while skipping -> ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_symtab_skip(void)
{
    load_context_t *ptLoadCtx;
    st_u8_t          uByte;

    printf("\n--- Group 5: symbol table skip ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]12. Discard uiCount bytes in bounded chunks -- */
    /* -- [LOAD]31. Skip the symbol table before the fixup table -- */
    /* INTENT[INT-LOD-015 → TC-LOD-040...042 → REQ-LOD-016 → UFR-LOD-004]:
     * symtab.prg (2-byte .text, 8-byte symbol table, no fixups) must
     * skip past the 8 symtab bytes cleanly and still load the .text
     * content correctly - load_skip_bytes() is exercised for real here
     * (every other fixture in this file has uiSymSize==0). */
    UC_CHECK("(INT-LOD-015) [Chk] load_file(symtab.prg)", load_file(UC07_SYMTAB_PATH));
    UC_TEST("[N] (TC-LOD-040) load_file(symtab.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-041) symtab.prg: uiFixupCount==0 (no fixups)",
            ptLoadCtx->uiFixupCount == 0u);
    st_read_byte(ST_LOAD_BASE, &uByte);
    UC_TEST("[N] (TC-LOD-042) symtab.prg: RAM[LOAD_BASE+0..1]==RTS",
            uByte == 0x4Eu);

    /* -- [LOAD]13. Short read while skipping -> ST_ERROR -- */
    /* INTENT[INT-LOD-016 → TC-LOD-043 → REQ-xxx-yyy → UFR-LOD-004]:
     * badsym.prg declares uiSymSize=100 but the file ends right after
     * the 2-byte .text - load_skip_bytes() must fail with ST_ERROR
     * instead of reading past EOF. */
    UC_TEST("[R] (TC-LOD-043) load_file(badsym.prg) -> ST_ERROR",
            load_file(UC07_BADSYM_PATH) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 6: fixup relocation table
 * ------------------------------------------------------------------ */

/*
 * uc07_test_fixups() - single fixup, multiple fixups, absolute flag
 *                      (no relocation), out-of-range offset (state
 *                      preserved), 0x01 long-distance-skip branch, and
 *                      EOF-without-terminator.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]14. Read the first fixup offset (4 bytes big-endian) --
 *   -- [LOAD]16. Validate the fixup longword fits in .text+.data --
 *   -- [LOAD]17. Relocate the longword by adding ST_LOAD_BASE --
 *   -- [LOAD]19. Explicit 0x00 terminator -> end of fixup list --
 *   -- [LOAD]21. Any other byte -> normal advance by N --
 *   -- [LOAD]32. abs_flag!=0 -> fixup processing entirely skipped --
 *   -- [LOAD]20. 0x01 -> long-distance skip (+254) --
 *   -- [LOAD]18. EOF without an explicit 0x00 terminator -> end --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_fixups(void)
{
    load_context_t *ptLoadCtx;
    st_u8_t          uByte0, uByte1, uByte2, uByte3;

    printf("\n--- Group 6: fixup relocation table ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]14. Read the first fixup offset (4 bytes big-endian) -- */
    /* -- [LOAD]16. Validate the fixup longword fits in .text+.data -- */
    /* -- [LOAD]17. Relocate the longword by adding ST_LOAD_BASE -- */
    /* -- [LOAD]19. Explicit 0x00 terminator -> end of fixup list -- */
    /* INTENT[INT-LOD-017 → TC-LOD-044...048 → REQ-LOD-020,REQ-LOD-016,REQ-LOD-017 → UFR-LOD-004]:
     * fixup.prg has 1 fixup at .text offset 2 (JMP abs.L $0). After
     * relocation, RAM[ST_LOAD_BASE+2..5] must equal 0x00000800
     * (0x00000000 + ST_LOAD_BASE); the JMP opcode itself is untouched. */
    UC_CHECK("(INT-LOD-017) [Chk] load_file(fixup.prg)", load_file(UC15_FIXUP_PATH));
    UC_TEST("[N] (TC-LOD-044) load_file(fixup.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-045) fixup.prg: uiTextSize==6, uiDataSize==0",
            ptLoadCtx->uiTextSize == 6u && ptLoadCtx->uiDataSize == 0u);
    UC_TEST("[N] (TC-LOD-046) fixup.prg: uiFixupCount==1",
            ptLoadCtx->uiFixupCount == 1u);
    st_read_byte(ST_LOAD_BASE,     &uByte0);
    st_read_byte(ST_LOAD_BASE + 1, &uByte1);
    UC_TEST("[N] (TC-LOD-047) fixup.prg: RAM[LOAD_BASE+0..1]==JMP opcode unchanged",
            uByte0 == 0x4Eu && uByte1 == 0xF9u);
    st_read_byte(ST_LOAD_BASE + 2, &uByte0);
    st_read_byte(ST_LOAD_BASE + 3, &uByte1);
    st_read_byte(ST_LOAD_BASE + 4, &uByte2);
    st_read_byte(ST_LOAD_BASE + 5, &uByte3);
    UC_TEST("[N] (TC-LOD-048) fixup.prg: RAM[LOAD_BASE+2..5]==0x00000800 (relocated)",
            uByte0 == 0x00u && uByte1 == 0x00u && uByte2 == 0x08u && uByte3 == 0x00u);

    /* -- [LOAD]21. Any other byte -> normal advance by N -- */
    /* INTENT[INT-LOD-018 → TC-LOD-049...053 → REQ-LOD-020 → UFR-LOD-004]:
     * multi_fixup.prg has 2 fixups (offsets 2 and 8, advance byte 6
     * between them); each longword is relocated independently and the
     * opcode bytes between the two fixups are left untouched. */
    UC_CHECK("(INT-LOD-018) [Chk] load_file(multi_fixup.prg)", load_file(UC15_MULTI_PATH));
    UC_TEST("[N] (TC-LOD-049) load_file(multi_fixup.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-050) multi_fixup.prg: uiFixupCount==2",
            ptLoadCtx->uiFixupCount == 2u);
    st_read_byte(ST_LOAD_BASE + 2, &uByte0);
    st_read_byte(ST_LOAD_BASE + 3, &uByte1);
    st_read_byte(ST_LOAD_BASE + 4, &uByte2);
    st_read_byte(ST_LOAD_BASE + 5, &uByte3);
    UC_TEST("[N] (TC-LOD-051) multi_fixup: RAM[LOAD_BASE+2..5]==0x00000800",
            uByte0 == 0x00u && uByte1 == 0x00u && uByte2 == 0x08u && uByte3 == 0x00u);
    st_read_byte(ST_LOAD_BASE +  8, &uByte0);
    st_read_byte(ST_LOAD_BASE +  9, &uByte1);
    st_read_byte(ST_LOAD_BASE + 10, &uByte2);
    st_read_byte(ST_LOAD_BASE + 11, &uByte3);
    UC_TEST("[N] (TC-LOD-052) multi_fixup: RAM[LOAD_BASE+8..11]==0x00000806",
            uByte0 == 0x00u && uByte1 == 0x00u && uByte2 == 0x08u && uByte3 == 0x06u);
    st_read_byte(ST_LOAD_BASE + 6, &uByte0);
    st_read_byte(ST_LOAD_BASE + 7, &uByte1);
    UC_TEST("[N] (TC-LOD-053) multi_fixup: RAM[LOAD_BASE+6..7]==JMP opcode unchanged",
            uByte0 == 0x4Eu && uByte1 == 0xF9u);

    /* -- [LOAD]32. abs_flag!=0 -> fixup processing entirely skipped -- */
    /* INTENT[INT-LOD-019 → TC-LOD-054...056 → REQ-LOD-017,REQ-LOD-019 → UFR-LOD-004]:
     * absolute.prg (abs_flag=1) has no fixup table in the file at all;
     * load_do_prg() must skip fixup processing entirely, uiFixupCount
     * stays 0, and the .text content loads unchanged. */
    UC_CHECK("(INT-LOD-019) [Chk] load_file(absolute.prg)", load_file(UC15_ABS_PATH));
    UC_TEST("[N] (TC-LOD-054) load_file(absolute.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-055) absolute.prg: uiFixupCount==0 (abs, no fixups)",
            ptLoadCtx->uiFixupCount == 0u);
    st_read_byte(ST_LOAD_BASE,     &uByte0);
    st_read_byte(ST_LOAD_BASE + 1, &uByte1);
    UC_TEST("[N] (TC-LOD-056) absolute.prg: RAM[LOAD_BASE+0..1]==RTS",
            uByte0 == 0x4Eu && uByte1 == 0x75u);

    /* -- [LOAD]16. Validate the fixup longword fits in .text+.data -- */
    /* INTENT[INT-LOD-020 → TC-LOD-057...059 → REQ-LOD-021 → UFR-LOD-004]:
     * bad_fixup.prg has a single fixup offset (100) that is out of
     * range for its 2-byte .text - load_do_prg() must return ST_ERROR
     * and leave the previously-loaded state (hello.prg) untouched. */
    UC_CHECK("(INT-LOD-020) [Chk] load_file(hello.prg) - known state", load_file(UC01_PRG_PATH));
    UC_TEST("[N] (TC-LOD-057) known-state load succeeds", ST_TRUE);
    UC_TEST("[R] (TC-LOD-058) load_file(bad_fixup.prg) -> ST_ERROR",
            load_file(UC15_BADFX_PATH) == ST_ERROR);
    UC_TEST("[R] (TC-LOD-059) state unchanged after bad fixup (still hello.prg)",
            ptLoadCtx->eType == LOAD_TYPE_PRG && ptLoadCtx->uiTextSize == 4u);

    /* -- [LOAD]20. 0x01 -> long-distance skip (+254) -- */
    /* INTENT[INT-LOD-021 → TC-LOD-060...061 → REQ-LOD-020 → UFR-LOD-004]:
     * skip254.prg has a first fixup at offset 2 (relocated OK), then a
     * 0x01 advance byte (+254): the resulting offset (2+254=256=0x100)
     * is out of range for the 10-byte .text - the specific 0x100 value
     * in the error log proves the 0x01 branch actually fired, distinct
     * from bad_fixup.prg's direct offset=100 (0x64) out-of-range case. */
    UC_TEST("[R] (TC-LOD-060) load_file(skip254.prg) -> ST_ERROR",
            load_file(UC07_SKIP254_PATH) == ST_ERROR);
    UC_TEST("[R] (TC-LOD-061) error log shows offset 0x000100 (2+254 applied)",
            uc07_check_log_entry("[ERR ]", "0x000100"));

    /* -- [LOAD]18. EOF without an explicit 0x00 terminator -> end -- */
    /* INTENT[INT-LOD-022 → TC-LOD-062...064 → REQ-LOD-022 → UFR-LOD-004]:
     * eofnoterm.prg has a single fixup at offset 2 with the file ending
     * immediately after (no 0x00 terminator byte at all) - EOF must be
     * treated as the end of the fixup list, not an error. */
    UC_CHECK("(INT-LOD-022) [Chk] load_file(eofnoterm.prg)", load_file(UC07_EOFNOTERM_PATH));
    UC_TEST("[N] (TC-LOD-062) load_file(eofnoterm.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-063) eofnoterm.prg: uiFixupCount==1",
            ptLoadCtx->uiFixupCount == 1u);
    st_read_byte(ST_LOAD_BASE + 2, &uByte0);
    st_read_byte(ST_LOAD_BASE + 3, &uByte1);
    st_read_byte(ST_LOAD_BASE + 4, &uByte2);
    st_read_byte(ST_LOAD_BASE + 5, &uByte3);
    UC_TEST("[N] (TC-LOD-064) eofnoterm.prg: RAM[LOAD_BASE+2..5]==0x00000800 (relocated)",
            uByte0 == 0x00u && uByte1 == 0x00u && uByte2 == 0x08u && uByte3 == 0x00u);
}

/* ------------------------------------------------------------------
 * Group 7: BSS zeroing + state replace + get_context
 * ------------------------------------------------------------------ */

/*
 * uc07_test_bss_and_state() - bss.prg (BSS area zeroed regardless of
 *                             prior RAM content), a new load replacing
 *                             the entire previous state, and
 *                             load_get_context() always non-NULL.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]30. Zero the .bss area regardless of prior RAM content --
 *   -- [LOAD]26. Update load state for a successful binary/text load --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_bss_and_state(void)
{
    load_context_t *ptLoadCtx;
    st_u8_t          uByte0, uByte1;
    st_u8_t          uByte;
    int              i;
    st_bool_t        bBssOk;

    printf("\n--- Group 7: BSS zeroing + state replace ---\n");

    ptLoadCtx = (load_context_t *)ptCtx->ptSTLoadCtx;

    /* -- [LOAD]30. Zero the .bss area regardless of prior RAM content -- */
    /* INTENT[INT-LOD-023 → TC-LOD-065...069 → REQ-LOD-018 → UFR-LOD-006]:
     * bss.prg (.text=RTS, 16-byte .bss, no fixups) must zero the BSS
     * area even though the RAM was pre-filled with a non-zero sentinel
     * (0xFF) before the load. */
    memset(st_get_ram_pointer(0), 0xFF, ST_RAM_SIZE);
    UC_CHECK("(INT-LOD-023) [Chk] load_file(bss.prg)", load_file(UC15_BSS_PATH));
    UC_TEST("[N] (TC-LOD-065) load_file(bss.prg) -> ST_NO_ERROR", ST_TRUE);
    UC_TEST("[N] (TC-LOD-066) bss.prg: uiTextSize==2, uiBssSize==16",
            ptLoadCtx->uiTextSize == 2u && ptLoadCtx->uiBssSize == 16u);
    UC_TEST("[N] (TC-LOD-067) bss.prg: uiSize==18 (text+data+bss)",
            ptLoadCtx->uiSize == 18u);
    st_read_byte(ST_LOAD_BASE,     &uByte0);
    st_read_byte(ST_LOAD_BASE + 1, &uByte1);
    UC_TEST("[N] (TC-LOD-068) bss.prg: RAM[LOAD_BASE+0..1]==RTS",
            uByte0 == 0x4Eu && uByte1 == 0x75u);

    bBssOk = ST_TRUE;
    for (i = 2; i < 18; i++)
    {
        st_read_byte(ST_LOAD_BASE + i, &uByte);
        if (uByte != 0x00u)
        {
            bBssOk = ST_FALSE;
            break;
        }
    }
    UC_TEST("[N] (TC-LOD-069) bss.prg: BSS area (offsets 2..17) all zeroed",
            bBssOk == ST_TRUE);

    /* -- [LOAD]26. Update load state for a successful binary/text load -- */
    /* INTENT[INT-LOD-024 → TC-LOD-070...071 → REQ-LOD-009,REQ-LOD-002 → UFR-LOD-001]:
     * A new successful load_file() replaces the entire previous load
     * state; load_get_context() never returns NULL, regardless of
     * whether a load has ever succeeded. */
    UC_CHECK("(INT-LOD-024) [Chk] load_file(hello.bin) replaces bss.prg state",
             load_file(UC07_BIN_PATH));
    UC_TEST("[N] (TC-LOD-070) state is now BINARY (replaced PRG)",
            ptLoadCtx->eType == LOAD_TYPE_BINARY);
    UC_TEST("[N] (TC-LOD-071) load_get_context() never returns NULL",
            load_get_context() != NULL);
}

/* ------------------------------------------------------------------
 * Group 8: final shutdown
 * ------------------------------------------------------------------ */

/*
 * uc07_test_shutdown_final() - Final load_shutdown() and load_file()
 *                              rejected once the module is detached
 *                              again, mirroring uc07_test_lifecycle()'s
 *                              opening scenario as the file's closing
 *                              bookend.
 *
 * Code Coverage:
 *   load.c:
 *   -- [LOAD]33. Reset context to zero and restore the object header --
 *   -- [LOAD]35. Reject calls before load_init() attached a machine --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc07_test_shutdown_final(void)
{
    printf("\n--- Group 8: final shutdown ---\n");

    /* -- [LOAD]33. Reset context to zero and restore the object header -- */
    /* -- [LOAD]35. Reject calls before load_init() attached a machine -- */
    /* INTENT[INT-LOD-025 → TC-LOD-072...073 → REQ-LOD-013,REQ-LOD-003 → UFR-LOD-001]:
     * load_shutdown() succeeds one final time and load_file() is
     * rejected again afterwards - symmetric with the file's opening
     * scenario (INT-LOD-003), confirming the module can be torn down
     * and probed repeatedly without leaking state. */
    UC_TEST("[N] (TC-LOD-072) load_shutdown() final -> ST_NO_ERROR",
            load_shutdown() == ST_NO_ERROR);
    UC_TEST("[R] (TC-LOD-073) load_file() after final shutdown -> ST_ERROR",
            load_file(UC15_FIXUP_PATH) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * -- [LOAD]25. Defensive re-check: streamed total over the max --
 *   load_do_raw()'s upfront guard ([LOAD]22) already rejects any file
 *   whose file_stat()-reported size exceeds ST_LOAD_MAX_SIZE before the
 *   streaming loop ever starts. Reaching this second, inner guard would
 *   require the file to grow on disk between the file_stat() call and
 *   the read loop (a TOCTOU race) - not reproducible deterministically
 *   in this headless test binary (same class of gap as FILE module's
 *   [FILE]34, CLAUDE.md test-tagging-campaign memory).
 *
 * -- [LOAD]36. Propagate a genuine file_stat() I/O failure --
 *   file_stat() only returns ST_ERROR on a real stat()/GetFileAttributes
 *   failure other than "does not exist" (which is a normal, non-error
 *   result per file.c's own [FILE]7 contract). Forcing that specific
 *   failure (e.g. a permissions error or a device disappearing mid-call)
 *   has no fault-injection hook in this repository, same rationale as
 *   file.c's own untested I/O-failure branches.
 */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = { "UC07" };

    printf("================================================================\n");
    printf(" ST4Ever UC7 - File Load into Emulated ST RAM (load.c)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC07) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc07_test_lifecycle();
        uc07_test_path_guards();
        uc07_test_binary_load();
        uc07_test_prg_header();
        uc07_test_symtab_skip();
        uc07_test_fixups();
        uc07_test_bss_and_state();
        uc07_test_shutdown_final();
    } else printf("  [SKIP] (UC07) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC7 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC7 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
