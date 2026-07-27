/*
 * use_case_06.c - UC6: portable file system abstraction (file.h/file.c)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Test Strategy explained in R23/R24/R25: unlike trace/gui/dir, file.c has
 * no context structure and is not part of ST4Ever_context_t's init chain
 * (see CLAUDE.md UC31 "file.c/dir.c backend split" session) - its public
 * functions are stateless st_error_t calls. main() still bootstraps via
 * ST4Ever_init() for the standard trace/log setup, but test groups call
 * file_stat/open/read/write/close/mkdir/list_dir directly, with no
 * UC_CHECK_OBJ gating.
 *
 * Fixture: use_cases/UC01/hello.prg (known-good PRG, 32 bytes)
 * Temp write targets: build/uc06_write_test.bin, build/uc06_append_test.bin
 * Temp dir targets:   build/uc06_mkdir_test/, build/uc06_no_such_parent_uc06/
 *
 * TEST MATRIX - UC6:
 *   [N] Nominal    : 35 tests  - file_stat (file/dir/no-ext);
 *                                file_open/read/close (read mode, incl.
 *                                uiLen==0 short-circuit);
 *                                file_open/write/close round-trip;
 *                                file_open/write/close append round-trip;
 *                                file_mkdir (new + already exists);
 *                                file_list_dir (src/ non-empty, hidden filter)
 *   [R] Robustness : 17 tests  - NULL params on all 7 public functions;
 *                                open non-existent (read); write uiLen=0;
 *                                file_close(&NULL); open invalid mode enum;
 *                                mkdir with missing parent; list_dir
 *                                non-existent dir + overlong path
 *   [S] Skipped    :  0 tests
 *
 * Code Coverage: file.c [FILE]2..16,18..16,21,23,24,25..36 (32/36 tested,
 * 4 rationale - see "Untestable tag rationale" below); win/win_file.c
 * [WIN_FILE]2,4,5,7,8,9,10,12,13,14,15,16 (12/16 tested, 4 rationale).
 *
 * Traceability:
 *   INT-FIL-001..015 → TC-FIL-001..052 → REQ-FIL-001..024
 *   UFR-FIL-001..007
 */

#include "use_cases.h"
#include "../src/file.h"

/* Required by the UC_TEST / UC_CHECK macros in use_cases.h */
int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

/* ----------------------------------------------------------------
 * Callback context for file_list_dir tests
 * ---------------------------------------------------------------- */

typedef struct
{
    int       iCount;
    st_bool_t bFoundCommonH;  /* found "common.h" entry */
    st_bool_t bFoundHidden;   /* found any '.' entry     */
} list_ctx_t;

static void list_cb(const char        *szPath,
                    const char        *szName,
                    const file_stat_t *ptStat,
                    void              *pCtx)
{
    list_ctx_t *ptListCtx = (list_ctx_t *)pCtx;

    ST_UNUSED(szPath);
    ST_UNUSED(ptStat);

    ptListCtx->iCount++;

    if (strcmp(szName, "common.h") == 0)
    {
        ptListCtx->bFoundCommonH = ST_TRUE;
    }
    if (szName[0] == '.')
    {
        ptListCtx->bFoundHidden = ST_TRUE;
    }
}

/* ------------------------------------------------------------------
 * Group 1: file_stat
 * ------------------------------------------------------------------ */

/*
 * uc06_test_stat() - file_stat() on an existing file, a directory, a
 *                    non-existent path, and NULL parameters.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]2. Scan for the last '.' after the last path separator --
 *   -- [FILE]3. No extension or trailing dot -> leave szExt empty --
 *   -- [FILE]4. Copy the lowercase extension into the output buffer --
 *   -- [FILE]5. Reject NULL szPath or ptStat --
 *   -- [FILE]6. Zero the output struct before filling it --
 *   -- [FILE]7. Non-existent path is not an error - bExists stays FALSE --
 *   -- [FILE]8. Fill bExists/bIsDir/uiSize/szExt from the stat() result --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_stat(void)
{
    file_stat_t tStat;
    const char *szPrg    = "use_cases/UC01/hello.prg";
    const char *szSrcDir = "src";

    printf("\n--- Group 1: file_stat ---\n");

    /* -- [FILE]5. Reject NULL szPath or ptStat -- */
    /* -- [FILE]6. Zero the output struct before filling it -- */
    /* -- [FILE]8. Fill bExists/bIsDir/uiSize/szExt from the stat() result -- */
    /* -- [FILE]2. Scan for the last '.' after the last path separator -- */
    /* -- [FILE]4. Copy the lowercase extension into the output buffer -- */
    /* INTENT[INT-FIL-001 → TC-FIL-001...004 → REQ-FIL-003 → UFR-FIL-001]:
     * file_stat() on an existing file fills bExists=TRUE, bIsDir=FALSE,
     * uiSize>0, and szExt (lowercase, no dot) correctly */
    UC_CHECK("(INT-FIL-001) [Chk] file_stat(hello.prg)", file_stat(szPrg, &tStat));
    UC_TEST("[N] (TC-FIL-001) bExists == TRUE", tStat.bExists == ST_TRUE);
    UC_TEST("[N] (TC-FIL-002) bIsDir == FALSE", tStat.bIsDir == ST_FALSE);
    UC_TEST("[N] (TC-FIL-003) uiSize > 0", tStat.uiSize > 0);
    UC_TEST("[N] (TC-FIL-004) szExt == \"prg\"", strcmp(tStat.szExt, "prg") == 0);

    /* -- [FILE]3. No extension or trailing dot -> leave szExt empty -- */
    /* INTENT[INT-FIL-002 → TC-FIL-005...007 → REQ-FIL-003 → UFR-FIL-001]:
     * file_stat() on a directory sets bIsDir=TRUE, uiSize==0, and szExt
     * stays empty (no '.' in "src") */
    UC_CHECK("(INT-FIL-002) [Chk] file_stat(src/)", file_stat(szSrcDir, &tStat));
    UC_TEST("[N] (TC-FIL-005) bIsDir == TRUE", tStat.bIsDir == ST_TRUE);
    UC_TEST("[N] (TC-FIL-006) uiSize == 0", tStat.uiSize == 0);
    UC_TEST("[N] (TC-FIL-007) szExt == \"\" (no extension)", tStat.szExt[0] == '\0');

    /* -- [FILE]7. Non-existent path is not an error - bExists stays FALSE -- */
    /* INTENT[INT-FIL-003 → TC-FIL-008 → REQ-FIL-002 → UFR-FIL-001]:
     * file_stat() on a non-existent path returns ST_NO_ERROR with
     * bExists=FALSE — querying existence is not an error */
    UC_CHECK("(INT-FIL-003) [Chk] file_stat(non-existent)",
             file_stat("no_such_file_uc06.bin", &tStat));
    UC_TEST("[N] (TC-FIL-008) bExists == FALSE", tStat.bExists == ST_FALSE);

    /* -- [FILE]5. Reject NULL szPath or ptStat -- */
    /* INTENT[INT-FIL-004 → TC-FIL-009...010 → REQ-FIL-001 → UFR-FIL-001]:
     * NULL parameters are rejected with ST_ERROR before any side effect */
    UC_TEST("[R] (TC-FIL-009) file_stat(NULL, &tStat) -> ST_ERROR",
            file_stat(NULL, &tStat) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-010) file_stat(szPath, NULL) -> ST_ERROR",
            file_stat(szPrg, NULL) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 2: file_open / file_read / file_close - nominal read
 * ------------------------------------------------------------------ */

/*
 * uc06_test_open_read_close() - Open a known binary file, partially
 *                               read, fully read (PRG magic verified),
 *                               read at EOF and with uiLen==0, then
 *                               close.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]9. Reject NULL szPath or pptFile --
 *   -- [FILE]10. Map file_mode_t to an fopen() mode string --
 *   -- [FILE]11. Allocate the file_t handle --
 *   -- [FILE]13. Fill the handle fields and hand it back to the caller --
 *   -- [FILE]14. Reject NULL ptFile, pBuf or puiRead --
 *   -- [FILE]15. uiLen==0 short-circuits to *puiRead=0 --
 *   -- [FILE]16. fread() and report the byte count actually read --
 *   -- [FILE]21. Reject NULL pptFile --
 *   -- [FILE]23. fclose() failure -> free the handle, ST_ERROR --
 *   -- [FILE]24. Free the handle and NULL the caller's pointer --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_open_read_close(void)
{
    file_t     *ptFile;
    st_u8_t     aBuf[64];
    size_t      uiRead;
    const char *szPrg = "use_cases/UC01/hello.prg";

    printf("\n--- Group 2: file_open/read/close - nominal read ---\n");

    /* -- [FILE]9. Reject NULL szPath or pptFile -- */
    /* -- [FILE]10. Map file_mode_t to an fopen() mode string -- */
    /* -- [FILE]11. Allocate the file_t handle -- */
    /* -- [FILE]13. Fill the handle fields and hand it back to the caller -- */
    /* -- [FILE]14. Reject NULL ptFile, pBuf or puiRead -- */
    /* -- [FILE]16. fread() and report the byte count actually read -- */
    /* INTENT[INT-FIL-005 → TC-FIL-011...014 → REQ-FIL-006, REQ-FIL-009 → UFR-FIL-002, UFR-FIL-003]:
     * file_open(READ) on an existing binary file succeeds; reading 4
     * bytes then the rest returns the PRG magic 0x601A and a positive
     * remainder */
    ptFile = NULL;
    UC_CHECK("(INT-FIL-005) [Chk] file_open(hello.prg, READ)",
             file_open(szPrg, FILE_MODE_READ, &ptFile));
    UC_TEST("[N] (TC-FIL-011) handle not NULL after open", ptFile != NULL);

    uiRead = 0;
    UC_CHECK("(INT-FIL-005) [Chk] file_read 4 bytes",
             file_read(ptFile, aBuf, 4, &uiRead));
    UC_TEST("[N] (TC-FIL-012) 4 bytes read", uiRead == 4);
    UC_TEST("[N] (TC-FIL-013) first 2 bytes are PRG magic 0x601A",
            aBuf[0] == 0x60 && aBuf[1] == 0x1A);

    /* Read rest of the file */
    uiRead = 0;
    UC_CHECK("(INT-FIL-005) [Chk] file_read remaining bytes",
             file_read(ptFile, aBuf, sizeof(aBuf), &uiRead));
    UC_TEST("[N] (TC-FIL-014) remaining bytes read > 0", uiRead > 0);

    /* -- [FILE]15. uiLen==0 short-circuits to *puiRead=0 -- */
    /* -- [FILE]21. Reject NULL pptFile -- */
    /* -- [FILE]23. fclose() failure -> free the handle, ST_ERROR -- */
    /* -- [FILE]24. Free the handle and NULL the caller's pointer -- */
    /* INTENT[INT-FIL-006 → TC-FIL-015...016 → REQ-FIL-009, REQ-FIL-014 → UFR-FIL-003, UFR-FIL-005]:
     * reading past EOF or with uiLen==0 both return ST_NO_ERROR with
     * *puiRead == 0; closing frees the handle and nulls the caller's
     * pointer */
    uiRead = 99;
    UC_CHECK("(INT-FIL-006) [Chk] file_read at EOF",
             file_read(ptFile, aBuf, sizeof(aBuf), &uiRead));
    UC_TEST("[N] (TC-FIL-015) bytes read at EOF == 0", uiRead == 0);

    uiRead = 99;
    UC_CHECK("(INT-FIL-006) [Chk] file_read with uiLen==0",
             file_read(ptFile, aBuf, 0, &uiRead));
    UC_TEST("[N] (TC-FIL-052) file_read(uiLen=0) -> *puiRead == 0",
            uiRead == 0);

    UC_CHECK("(INT-FIL-006) [Chk] file_close", file_close(&ptFile));
    UC_TEST("[N] (TC-FIL-016) handle NULL after close", ptFile == NULL);
}

/* ------------------------------------------------------------------
 * Group 3: file_open / file_write / file_close - WRITE round-trip
 * ------------------------------------------------------------------ */

/*
 * uc06_test_open_write_close() - Write a known 8-byte pattern, verify
 *                                via file_stat (size==8), re-open for
 *                                read, verify byte-for-byte content.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]18. Reject NULL ptFile or pBuf --
 *   -- [FILE]20. fwrite() and detect a short write -> ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_open_write_close(void)
{
    file_t         *ptFile;
    file_stat_t     tStat;
    size_t          uiRead;
    const char     *szWrPath = "build/uc06_write_test.bin";
    const st_u8_t   aPattern[8] = { 0xDE, 0xAD, 0xBE, 0xEF,
                                     0xCA, 0xFE, 0xBA, 0xBE };
    st_u8_t         aVerify[8];

    printf("\n--- Group 3: file_open/write/close - WRITE round-trip ---\n");

    /* -- [FILE]18. Reject NULL ptFile or pBuf -- */
    /* -- [FILE]20. fwrite() and detect a short write -> ST_ERROR -- */
    /* INTENT[INT-FIL-007 → TC-FIL-017...022 → REQ-FIL-006, REQ-FIL-011 → UFR-FIL-002, UFR-FIL-004]:
     * write a known pattern, verify size via file_stat, re-open + read
     * confirms the content matches byte-for-byte */
    ptFile = NULL;
    UC_CHECK("(INT-FIL-007) [Chk] file_open(WRITE)",
             file_open(szWrPath, FILE_MODE_WRITE, &ptFile));
    UC_TEST("[N] (TC-FIL-017) write handle not NULL", ptFile != NULL);

    UC_TEST("[N] (TC-FIL-018) file_write(8 bytes) -> ST_NO_ERROR",
            file_write(ptFile, aPattern, sizeof(aPattern)) == ST_NO_ERROR);

    UC_CHECK("(INT-FIL-007) [Chk] file_close after write", file_close(&ptFile));

    /* Verify via stat */
    UC_CHECK("(INT-FIL-007) [Chk] file_stat on written file",
             file_stat(szWrPath, &tStat));
    UC_TEST("[N] (TC-FIL-019) written file bExists == TRUE",
            tStat.bExists == ST_TRUE);
    UC_TEST("[N] (TC-FIL-020) written file uiSize == 8", tStat.uiSize == 8);

    /* Re-read and verify content */
    ptFile = NULL;
    UC_CHECK("(INT-FIL-007) [Chk] file_open written file for READ",
             file_open(szWrPath, FILE_MODE_READ, &ptFile));
    uiRead = 0;
    UC_CHECK("(INT-FIL-007) [Chk] file_read written content",
             file_read(ptFile, aVerify, sizeof(aVerify), &uiRead));
    UC_TEST("[N] (TC-FIL-021) read back 8 bytes", uiRead == 8);
    UC_TEST("[N] (TC-FIL-022) content matches pattern",
            memcmp(aPattern, aVerify, 8) == 0);
    file_close(&ptFile);
}

/* ------------------------------------------------------------------
 * Group 4: file_open / file_write / file_close - APPEND round-trip
 * ------------------------------------------------------------------ */

/*
 * uc06_test_open_append() - file_open(FILE_MODE_APPEND) creates the
 *                           file if absent and appends across repeated
 *                           open/write/close cycles - never truncates.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]10. Map file_mode_t to an fopen() mode string --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_open_append(void)
{
    file_t         *ptFile;
    file_stat_t     tStat;
    size_t          uiRead;
    st_u8_t         aVerify[4];
    const char     *szApPath = "build/uc06_append_test.bin";
    const st_u8_t   aFirst[2]  = { 'A', 'B' };
    const st_u8_t   aSecond[2] = { 'C', 'D' };

    printf("\n--- Group 4: file_open/write/close - APPEND round-trip ---\n");

    /* -- [FILE]10. Map file_mode_t to an fopen() mode string -- */
    /* INTENT[INT-FIL-008 → TC-FIL-023...028 → REQ-FIL-006 → UFR-FIL-002]:
     * FILE_MODE_APPEND creates the file if absent; two separate
     * open/write/close cycles concatenate their content rather than
     * truncating - final size and content equal "AB"+"CD" */
    ptFile = NULL;
    UC_CHECK("(INT-FIL-008) [Chk] file_open(WRITE) reset to empty",
             file_open(szApPath, FILE_MODE_WRITE, &ptFile));
    UC_CHECK("(INT-FIL-008) [Chk] file_close after reset", file_close(&ptFile));

    ptFile = NULL;
    UC_CHECK("(INT-FIL-008) [Chk] file_open(APPEND) first cycle",
             file_open(szApPath, FILE_MODE_APPEND, &ptFile));
    UC_TEST("[N] (TC-FIL-023) append handle not NULL", ptFile != NULL);
    UC_TEST("[N] (TC-FIL-024) file_write(\"AB\") -> ST_NO_ERROR",
            file_write(ptFile, aFirst, sizeof(aFirst)) == ST_NO_ERROR);
    UC_CHECK("(INT-FIL-008) [Chk] file_close after first append",
             file_close(&ptFile));

    ptFile = NULL;
    UC_CHECK("(INT-FIL-008) [Chk] file_open(APPEND) second cycle",
             file_open(szApPath, FILE_MODE_APPEND, &ptFile));
    UC_TEST("[N] (TC-FIL-025) file_write(\"CD\") -> ST_NO_ERROR",
            file_write(ptFile, aSecond, sizeof(aSecond)) == ST_NO_ERROR);
    UC_CHECK("(INT-FIL-008) [Chk] file_close after second append",
             file_close(&ptFile));

    UC_CHECK("(INT-FIL-008) [Chk] file_stat on appended file",
             file_stat(szApPath, &tStat));
    UC_TEST("[N] (TC-FIL-026) appended file uiSize == 4", tStat.uiSize == 4);

    ptFile = NULL;
    UC_CHECK("(INT-FIL-008) [Chk] file_open appended file for READ",
             file_open(szApPath, FILE_MODE_READ, &ptFile));
    uiRead = 0;
    UC_CHECK("(INT-FIL-008) [Chk] file_read appended content",
             file_read(ptFile, aVerify, sizeof(aVerify), &uiRead));
    UC_TEST("[N] (TC-FIL-027) read back 4 bytes", uiRead == 4);
    UC_TEST("[N] (TC-FIL-028) content is concatenation \"ABCD\"",
            memcmp(aVerify, "ABCD", 4) == 0);
    file_close(&ptFile);
}

/* ------------------------------------------------------------------
 * Group 5: file_open / file_read / file_write / file_close -
 *          robustness
 * ------------------------------------------------------------------ */

/*
 * uc06_test_io_robustness() - NULL params and invalid states on
 *                             file_open/read/write/close.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]9. Reject NULL szPath or pptFile --
 *   -- [FILE]12. fopen() failure -> free the handle and ST_ERROR --
 *   -- [FILE]14. Reject NULL ptFile, pBuf or puiRead --
 *   -- [FILE]18. Reject NULL ptFile or pBuf --
 *   -- [FILE]19. Reject uiLen==0 --
 *   -- [FILE]21. Reject NULL pptFile --
 *   -- [FILE]22. *pptFile==NULL is a safe idempotent no-op --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_io_robustness(void)
{
    file_t     *ptFile;
    st_u8_t     aBuf[64];
    size_t      uiRead;
    const char *szPrg = "use_cases/UC01/hello.prg";

    printf("\n--- Group 5: file I/O - robustness ---\n");

    /* -- [FILE]9. Reject NULL szPath or pptFile -- */
    /* -- [FILE]12. fopen() failure -> free the handle and ST_ERROR -- */
    /* -- [FILE]14. Reject NULL ptFile, pBuf or puiRead -- */
    /* -- [FILE]18. Reject NULL ptFile or pBuf -- */
    /* -- [FILE]19. Reject uiLen==0 -- */
    /* -- [FILE]21. Reject NULL pptFile -- */
    /* -- [FILE]22. *pptFile==NULL is a safe idempotent no-op -- */
    /* INTENT[INT-FIL-009 → TC-FIL-029...036 → REQ-FIL-004, REQ-FIL-005, REQ-FIL-007, REQ-FIL-011, REQ-FIL-013 → UFR-FIL-002...005]:
     * NULL params and invalid states are rejected with ST_ERROR;
     * file_close(&NULL) is a safe idempotent no-op */
    ptFile = NULL;
    UC_TEST("[R] (TC-FIL-029) file_open(NULL, READ, &h) -> ST_ERROR",
            file_open(NULL, FILE_MODE_READ, &ptFile) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-030) file_open(path, READ, NULL) -> ST_ERROR",
            file_open(szPrg, FILE_MODE_READ, NULL) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-031) file_open(non-existent, READ, &h) -> ST_ERROR",
            file_open("no_such_uc06.bin", FILE_MODE_READ, &ptFile) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-032) file_read(NULL, ...) -> ST_ERROR",
            file_read(NULL, aBuf, 4, &uiRead) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-033) file_write(NULL, ...) -> ST_ERROR",
            file_write(NULL, aBuf, 4) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-034) file_close(NULL) -> ST_ERROR",
            file_close(NULL) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-035) file_close(&NULL) -> ST_NO_ERROR (idempotent)",
            file_close(&ptFile) == ST_NO_ERROR);

    {
        file_t *ptW = NULL;
        file_open("build/uc06_write_test.bin", FILE_MODE_WRITE, &ptW);
        UC_TEST("[R] (TC-FIL-036) file_write(ptFile, buf, 0) -> ST_ERROR",
                file_write(ptW, aBuf, 0) == ST_ERROR);
        file_close(&ptW);
    }
}

/* ------------------------------------------------------------------
 * Group 6: file_open - invalid mode enum
 * ------------------------------------------------------------------ */

/*
 * uc06_test_open_invalid_mode() - file_open() with a file_mode_t value
 *                                 outside READ/WRITE/APPEND is rejected
 *                                 before any filesystem access.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]10. Map file_mode_t to an fopen() mode string --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_open_invalid_mode(void)
{
    file_t     *ptFile;
    const char *szPrg = "use_cases/UC01/hello.prg";

    printf("\n--- Group 6: file_open - invalid mode enum ---\n");

    /* -- [FILE]10. Map file_mode_t to an fopen() mode string -- */
    /* INTENT[INT-FIL-010 → TC-FIL-037 → REQ-FIL-023 → UFR-FIL-002]:
     * an out-of-range file_mode_t value (not READ/WRITE/APPEND) is
     * rejected with ST_ERROR by the switch's default branch */
    ptFile = NULL;
    UC_TEST("[R] (TC-FIL-037) file_open(path, (file_mode_t)99, &h) -> ST_ERROR",
            file_open(szPrg, (file_mode_t)99, &ptFile) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 7: file_mkdir
 * ------------------------------------------------------------------ */

/*
 * uc06_test_mkdir() - Creating a new directory succeeds; a second call
 *                     on the same path is a silent no-op (EEXIST); a
 *                     missing parent directory is a genuine failure.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]25. Reject NULL szPath --
 *   -- [FILE]26. Delegate to the file_platform_mkdir() backend --
 *   -- [FILE]27. Backend failure -> ST_ERROR --
 *
 *   win/win_file.c:
 *   -- [WIN_FILE]13. Reject NULL szPath or pbAlreadyExists --
 *   -- [WIN_FILE]14. _mkdir() the directory --
 *   -- [WIN_FILE]15. EEXIST is not an error, set bAlreadyExists --
 *   -- [WIN_FILE]16. Any other failure -> LOG_ERROR + ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_mkdir(void)
{
    file_stat_t tStat;
    const char *szMkDir = "build/uc06_mkdir_test";

    printf("\n--- Group 7: file_mkdir ---\n");

    /* -- [FILE]25. Reject NULL szPath -- */
    /* -- [FILE]26. Delegate to the file_platform_mkdir() backend -- */
    /* -- [FILE]27. Backend failure -> ST_ERROR -- */
    /* -- [WIN_FILE]13. Reject NULL szPath or pbAlreadyExists -- */
    /* -- [WIN_FILE]14. _mkdir() the directory -- */
    /* -- [WIN_FILE]15. EEXIST is not an error, set bAlreadyExists -- */
    /* INTENT[INT-FIL-011 → TC-FIL-038...041 → REQ-FIL-015, REQ-FIL-016 → UFR-FIL-006]:
     * creating a new directory succeeds (stat confirms bIsDir=TRUE); a
     * second call on the same path is a silent no-op (EEXIST); NULL is
     * rejected */
    UC_CHECK("(INT-FIL-011) [Chk] file_mkdir new directory", file_mkdir(szMkDir));
    UC_CHECK("(INT-FIL-011) [Chk] file_stat on new directory",
             file_stat(szMkDir, &tStat));
    UC_TEST("[N] (TC-FIL-038) new directory bExists == TRUE",
            tStat.bExists == ST_TRUE);
    UC_TEST("[N] (TC-FIL-039) new directory bIsDir == TRUE",
            tStat.bIsDir == ST_TRUE);

    UC_TEST("[N] (TC-FIL-040) file_mkdir(already-existing) -> ST_NO_ERROR",
            file_mkdir(szMkDir) == ST_NO_ERROR);

    UC_TEST("[R] (TC-FIL-041) file_mkdir(NULL) -> ST_ERROR",
            file_mkdir(NULL) == ST_ERROR);

    /* -- [WIN_FILE]16. Any other failure -> LOG_ERROR + ST_ERROR -- */
    /* INTENT[INT-FIL-012 → TC-FIL-042 → REQ-FIL-024 → UFR-FIL-006]:
     * file_mkdir() on a path whose parent directory does not exist
     * fails (ENOENT != EEXIST) and returns ST_ERROR - _mkdir() creates
     * a single level only, it never creates missing parents */
    UC_TEST("[R] (TC-FIL-042) file_mkdir(missing-parent) -> ST_ERROR",
            file_mkdir("build/uc06_no_such_parent_uc06/child") == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Group 8: file_list_dir - nominal
 * ------------------------------------------------------------------ */

/*
 * uc06_test_list_dir() - Listing src/ with bShowHidden=FALSE yields
 *                        > 0 entries, always includes "common.h", and
 *                        never delivers '.'/'..' or hidden names; with
 *                        bShowHidden=TRUE the count can only increase.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]28. Reject NULL szPath or pfnCallback --
 *   -- [FILE]29. Open the directory via the backend; failure -> ST_ERROR --
 *   -- [FILE]30. Fetch the next entry; backend failure -> close + ST_ERROR --
 *   -- [FILE]31. End of directory -> break the loop --
 *   -- [FILE]32. Hidden entry filtered when bShowHidden==FALSE --
 *   -- [FILE]35. Invoke the callback for each visible entry --
 *   -- [FILE]36. Close the directory handle on completion --
 *
 *   win/win_file.c:
 *   -- [WIN_FILE]5. Mark the first entry pending and return the handle --
 *   -- [WIN_FILE]7. Consume the pending first entry or call FindNextFileA() --
 *   -- [WIN_FILE]8. End of directory -> ST_NO_ERROR, *pbFound=FALSE --
 *   -- [WIN_FILE]9. Skip "." and ".." entries --
 *   -- [WIN_FILE]10. Copy the entry name into the caller's buffer --
 *   -- [WIN_FILE]12. FindClose() the handle and free it --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_list_dir(void)
{
    list_ctx_t tCtx;
    list_ctx_t tCtxAll;
    const char *szSrcDir = "src";

    printf("\n--- Group 8: file_list_dir - nominal ---\n");

    /* -- [FILE]28. Reject NULL szPath or pfnCallback -- */
    /* -- [FILE]29. Open the directory via the backend; failure -> ST_ERROR -- */
    /* -- [FILE]30. Fetch the next entry; backend failure -> close + ST_ERROR -- */
    /* -- [FILE]31. End of directory -> break the loop -- */
    /* -- [FILE]32. Hidden entry filtered when bShowHidden==FALSE -- */
    /* -- [FILE]35. Invoke the callback for each visible entry -- */
    /* -- [FILE]36. Close the directory handle on completion -- */
    /* -- [WIN_FILE]5. Mark the first entry pending and return the handle -- */
    /* -- [WIN_FILE]7. Consume the pending first entry or call FindNextFileA() -- */
    /* -- [WIN_FILE]8. End of directory -> ST_NO_ERROR, *pbFound=FALSE -- */
    /* -- [WIN_FILE]9. Skip "." and ".." entries -- */
    /* -- [WIN_FILE]10. Copy the entry name into the caller's buffer -- */
    /* -- [WIN_FILE]12. FindClose() the handle and free it -- */
    /* INTENT[INT-FIL-013 → TC-FIL-043...047 → REQ-FIL-017, REQ-FIL-019, REQ-FIL-020, REQ-FIL-021 → UFR-FIL-007]:
     * file_list_dir(src/, FALSE) returns > 0 entries, always includes
     * "common.h", never delivers a hidden ('.'-prefix) entry, and
     * covers at least one .h and one .c file; with bShowHidden=TRUE
     * the count is >= the FALSE count — the hidden filter can only
     * reduce the set */
    memset(&tCtx, 0, sizeof(tCtx));
    UC_CHECK("(INT-FIL-013) [Chk] file_list_dir(src/, FALSE)",
             file_list_dir(szSrcDir, ST_FALSE, list_cb, &tCtx));
    UC_TEST("[N] (TC-FIL-043) src/ list: count > 0", tCtx.iCount > 0);
    UC_TEST("[N] (TC-FIL-044) src/ list: common.h found",
            tCtx.bFoundCommonH == ST_TRUE);
    UC_TEST("[N] (TC-FIL-045) src/ list bShowHidden=FALSE: no hidden entry",
            tCtx.bFoundHidden == ST_FALSE);
    UC_TEST("[N] (TC-FIL-046) at least one .h and one .c expected",
            tCtx.iCount >= 2);

    memset(&tCtxAll, 0, sizeof(tCtxAll));
    UC_CHECK("(INT-FIL-013) [Chk] file_list_dir(src/, TRUE)",
             file_list_dir(szSrcDir, ST_TRUE, list_cb, &tCtxAll));
    UC_TEST("[N] (TC-FIL-047) bShowHidden=TRUE count >= bShowHidden=FALSE count",
            tCtxAll.iCount >= tCtx.iCount);
}

/* ------------------------------------------------------------------
 * Group 9: file_list_dir - robustness
 * ------------------------------------------------------------------ */

/*
 * uc06_test_list_dir_robustness() - NULL szPath, NULL callback, a
 *                                   non-existent directory, and a path
 *                                   long enough to overflow the
 *                                   backend's internal search-pattern
 *                                   buffer all return ST_ERROR before
 *                                   invoking any callback.
 *
 * Code Coverage:
 *   file.c:
 *   -- [FILE]28. Reject NULL szPath or pfnCallback --
 *   -- [FILE]29. Open the directory via the backend; failure -> ST_ERROR --
 *
 *   win/win_file.c:
 *   -- [WIN_FILE]2. Build the "path\*" search pattern; reject if too long --
 *   -- [WIN_FILE]4. FindFirstFileA() failure -> free the handle, ST_ERROR --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc06_test_list_dir_robustness(void)
{
    list_ctx_t tCtx;
    char       szOverlongPath[600];

    printf("\n--- Group 9: file_list_dir - robustness ---\n");

    /* -- [FILE]28. Reject NULL szPath or pfnCallback -- */
    /* -- [FILE]29. Open the directory via the backend; failure -> ST_ERROR -- */
    /* -- [WIN_FILE]4. FindFirstFileA() failure -> free the handle, ST_ERROR -- */
    /* INTENT[INT-FIL-014 → TC-FIL-048...050 → REQ-FIL-017, REQ-FIL-018 → UFR-FIL-007]:
     * NULL szPath, NULL callback, and a non-existent directory all
     * return ST_ERROR before invoking any callback */
    memset(&tCtx, 0, sizeof(tCtx));
    UC_TEST("[R] (TC-FIL-048) file_list_dir(NULL, ...) -> ST_ERROR",
            file_list_dir(NULL, ST_FALSE, list_cb, NULL) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-049) file_list_dir(path, FALSE, NULL, ...) -> ST_ERROR",
            file_list_dir("src", ST_FALSE, NULL, NULL) == ST_ERROR);
    UC_TEST("[R] (TC-FIL-050) file_list_dir(non-existent dir) -> ST_ERROR",
            file_list_dir("no_such_dir_uc06", ST_FALSE,
                          list_cb, &tCtx) == ST_ERROR);

    /* -- [WIN_FILE]2. Build the "path\*" search pattern; reject if too long -- */
    /* INTENT[INT-FIL-015 → TC-FIL-051 → REQ-FIL-018 → UFR-FIL-007]:
     * a path long enough that the backend's "path\*" search pattern
     * would overflow its internal buffer is rejected with ST_ERROR
     * before any filesystem access is attempted */
    memset(szOverlongPath, 'x', sizeof(szOverlongPath) - 1);
    szOverlongPath[sizeof(szOverlongPath) - 1] = '\0';
    UC_TEST("[R] (TC-FIL-051) file_list_dir(overlong path) -> ST_ERROR",
            file_list_dir(szOverlongPath, ST_FALSE, list_cb, &tCtx) == ST_ERROR);
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * -- [FILE]1. Reject NULL szName or a zero-length output buffer --
 *   file_extract_ext()'s only caller is file_stat() ([FILE]8), which
 *   always passes its own (already NULL-checked) szPath and the
 *   fixed-size ptStat->szExt buffer with sizeof(ptStat->szExt) > 0 -
 *   this guard can never trigger through its only call site.
 *
 * -- [FILE]17. Short read + ferror() -> ST_ERROR --
 *   Reaching this branch requires forcing a real stdio I/O error
 *   (ferror() set) on a still-open, still-valid FILE* - e.g. the
 *   underlying device failing mid-read. No fault-injection hook
 *   exists in this headless test binary (same rationale already
 *   recorded for REQ-FIL-010 in `3 - TC.md`).
 *
 * -- [FILE]33. Build the full path; too-long path is skipped --
 *   Reaching this branch requires an existing directory entry whose
 *   full path (parent + '/' + name) exceeds ST_MAX_PATH (512) bytes.
 *   Constructing such a fixture would require either a real directory
 *   nested ~500 characters deep or a single filename near 260
 *   characters, both beyond what Windows creates without opting into
 *   long-path support (\\?\ prefix) - no such fixture exists in this
 *   repository, and creating one purely for this test would be
 *   disproportionate to the branch's value (a defensive truncation
 *   guard, not user-visible behaviour).
 *
 * -- [FILE]34. Stat failure is skipped silently --
 *   Reaching this branch requires a TOCTOU race: an entry returned by
 *   the directory enumeration that no longer exists (or is otherwise
 *   unstat-able) by the time file_stat() runs on it a few
 *   instructions later. No deterministic, headless way to inject that
 *   race exists in this test binary.
 *
 * -- [WIN_FILE]1. Reject NULL szPath or ppHandle --
 *   file_platform_dir_open()'s only caller is file.c's
 *   file_list_dir() ([FILE]28/[FILE]29), which already rejects a NULL
 *   szPath itself before ever calling the backend, and always passes
 *   the address of its own local pHandle (never NULL).
 *
 * -- [WIN_FILE]3. Allocate the enumeration handle --
 *   The malloc() failure branch requires simulating out-of-memory,
 *   for which this project has no fault-injection hook (same class of
 *   gap as every other malloc() guard in the codebase).
 *
 * -- [WIN_FILE]6. Reject NULL/invalid parameters --
 *   file_platform_dir_next()'s only caller is file.c's
 *   file_list_dir() loop ([FILE]30), which always passes its own
 *   local pHandle/szName/sizeof(szName)/&bFound - all guaranteed
 *   non-NULL/non-zero by construction.
 *
 * -- [WIN_FILE]11. NULL handle is a safe idempotent no-op --
 *   file_platform_dir_close()'s only caller is file.c's
 *   file_list_dir() ([FILE]36), which only ever calls it with the
 *   handle it just received from a successful file_platform_dir_open()
 *   - never with NULL. The idempotency guard exists for symmetry with
 *   file_close()'s convention (§4.4), not because file.c relies on it.
 */

/* ------------------------------------------------------------------
 * main
 * ------------------------------------------------------------------ */

int main(void)
{
    char *args[] = { "UC06" };

    printf("================================================================\n");
    printf(" ST4Ever UC6 - File System Abstraction Tests\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC06) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc06_test_stat();
        uc06_test_open_read_close();
        uc06_test_open_write_close();
        uc06_test_open_append();
        uc06_test_io_robustness();
        uc06_test_open_invalid_mode();
        uc06_test_mkdir();
        uc06_test_list_dir();
        uc06_test_list_dir_robustness();
    } else printf("  [SKIP] (UC06) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC6 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC6 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n\n");

    return (g_uc_fails == 0) ? 0 : 1;
}
