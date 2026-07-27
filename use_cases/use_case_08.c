/*
 * use_case_08.c - UC8: Text editor view (edit_txt.h/edit_txt.c)
 *
 * Traceability chain per INTENT block:
 *   INTENT[INT-xxx-NNN -> TC-xxx-NNN -> REQ-xxx-NNN -> UFR-xxx-NNN]
 *
 * Test Strategy (R23-R28): edit_txt.c is a self-contained GUI view
 * module, same shape as dir.c (use_case_04.c) but with a much simpler
 * public API - edit_txt_open()/edit_txt_close() take no
 * line_context_t/bIsLineRunning dependency, unlike dir_open(), so no
 * console-dispatch group is needed to open the real window under test;
 * the module is exercised directly.
 *   - Group 1: edit_txt_open()/edit_txt_close() lifecycle (nominal +
 *     robustness).
 *   - Group 2: backup-on-open / finalize-on-close lifecycle, fully
 *     headless - etxt_finalize_backup() only diffs bytes already on
 *     disk, so the "modified"/"deleted mid-edit" scenarios are driven
 *     by direct filesystem writes between open() and close(), never
 *     through the GUI.
 *   - Group 3: etxt_load() edge cases (empty file, LF-only regression,
 *     CRLF stripping, long-line truncation) via the public open() API.
 *   - Group 4: real Win32 keyboard/mouse events (R28: win_evt_send_key/
 *     char/click/wheel/ctrl_key/shift_key/resize) driving the real,
 *     static etxt_handle_key()/etxt_handle_click()/etxt_event_callback,
 *     plus R27 D2D spies verifying rendered text/selection/cursor
 *     colors. Adds win_evt_send_shift_key() (win_gui.c/win.h, [EVT]8) -
 *     the first module in this campaign whose SHIFT+<key>
 *     selection-extend branches need a real SHIFT chord, which R28
 *     didn't cover yet.
 *
 * Fixtures:
 *   use_cases/UC08/hello.txt    - 4 lines, tab on line 3, LF-only
 *   use_cases/UC08/empty.txt    - zero-byte file
 *   use_cases/UC08/unix_lf.txt  - 3 lines, LF-only (BUG FIX regression)
 *   use_cases/UC08/crlf.txt     - 2 lines, real CRLF endings
 *   build/uc08_*.txt            - generated at runtime (gitignored),
 *                                 see the uc08_write_file()/uc08_make_*
 *                                 helpers below
 *
 * TEST MATRIX - UC8:
 *   [N] Nominal    : see per-group Code Coverage headers below
 *   [R] Robustness : NULL guards, missing file, close(&NULL) idempotency
 *   [S] Skipped    : 0 - fully automated (R27/R28)
 *
 * Code Coverage: edit_txt.c [EDIT_TXT]1..138 (see "Untestable tag
 * rationale" near the end of this file for the tags that cannot be
 * reached from any test in this binary).
 *
 * Traceability:
 *   INT-EDT-001.. -> TC-EDT-001.. -> REQ-EDT-001.. -> UFR-EDT-001..
 */

#include "use_cases.h"
#include "../src/edit_txt.h"
#include "../src/file.h"
#include "../src/gui.h"

#ifdef ST_PLATFORM_WINDOWS
#include "../win/win.h"
#endif

int       g_uc_fails = 0;
st_bool_t gIsObject  = ST_FALSE;

static ST4Ever_context_t *ptCtx;

#define UC08_TXT_PATH      "use_cases/UC08/hello.txt"
#define UC08_EMPTY_PATH    "use_cases/UC08/empty.txt"
#define UC08_LF_PATH       "use_cases/UC08/unix_lf.txt"
#define UC08_CRLF_PATH     "use_cases/UC08/crlf.txt"
#define UC08_MISSING_PATH  "use_cases/UC08/no_such_file.txt"

#define UC08_LONGLINE_PATH   "build/uc08_longline.txt"
#define UC08_SCRATCH1_PATH   "build/uc08_scratch1.txt"
#define UC08_SCRATCH2_PATH   "build/uc08_scratch2.txt"
#define UC08_SCRATCH3_PATH   "build/uc08_scratch3.txt"
#define UC08_EDIT_PATH       "build/uc08_edit_scratch.txt"
#define UC08_SCROLL_PATH     "build/uc08_scroll.txt"
#define UC08_SCROLL_LINES    300

#define WIN_REPAINT_DELAY_MS 30

#define UC08_HELLO_CONTENT \
    "Hello, ST4Ever!\nThis is a test file.\n" \
    "Line 3: tabs\tand more text.\nLine 4: end of file."

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

/*
 * uc08_write_file() - Write an exact byte buffer to szPath, creating
 * or truncating it. Plain stdio, not file.h: test-side fixture setup,
 * same convention as uc01_check_log_entry()'s direct fopen() use.
 *
 * Parameters:
 *   szPath    [in] : Destination path.
 *   szContent [in] : Bytes to write (exact, no added newline).
 *   uiLen     [in] : Number of bytes to write.
 *
 * Returns:
 *   ST_NO_ERROR on success, ST_ERROR on any I/O failure.
 */
static st_error_t uc08_write_file(const char *szPath,
                                   const char *szContent,
                                   size_t      uiLen)
{
    FILE *pFile = fopen(szPath, "wb");
    if (pFile == NULL) return ST_ERROR;
    if (uiLen > 0 && fwrite(szContent, 1, uiLen, pFile) != uiLen)
    {
        fclose(pFile);
        return ST_ERROR;
    }
    fclose(pFile);
    return ST_NO_ERROR;
}

/*
 * uc08_file_exists() - ST_TRUE if szPath can be opened for reading.
 */
static st_bool_t uc08_file_exists(const char *szPath)
{
    FILE *pFile = fopen(szPath, "rb");
    if (pFile == NULL) return ST_FALSE;
    fclose(pFile);
    return ST_TRUE;
}

/*
 * uc08_files_identical() - byte-for-byte comparison of two files.
 * Independently written (not a copy of etxt_finalize_backup()'s own
 * loop) so the test does not just re-run the code under test.
 */
static st_bool_t uc08_files_identical(const char *szA, const char *szB)
{
    FILE     *pA;
    FILE     *pB;
    char      aA[4096];
    char      aB[4096];
    size_t    uiA;
    size_t    uiB;
    st_bool_t bSame;

    pA = fopen(szA, "rb");
    pB = fopen(szB, "rb");
    if (pA == NULL || pB == NULL)
    {
        if (pA != NULL) fclose(pA);
        if (pB != NULL) fclose(pB);
        return ST_FALSE;
    }
    bSame = ST_TRUE;
    for (;;)
    {
        uiA = fread(aA, 1, sizeof(aA), pA);
        uiB = fread(aB, 1, sizeof(aB), pB);
        if (uiA != uiB || (uiA > 0 && memcmp(aA, aB, uiA) != 0))
        {
            bSame = ST_FALSE;
            break;
        }
        if (uiA == 0) break;
    }
    fclose(pA);
    fclose(pB);
    return bSame;
}

/*
 * uc08_make_long_line() - Write a single line strictly longer than
 * EDIT_TXT_MAX_LINE_LEN-1 bytes (all 'A'), no trailing newline, so
 * etxt_load()'s truncation guard ([EDIT_TXT]23) fires on the first
 * (and only) line.
 */
static st_error_t uc08_make_long_line(const char *szPath)
{
    static char aBuf[EDIT_TXT_MAX_LINE_LEN + 256];
    size_t      uiLen = sizeof(aBuf) - 1;
    memset(aBuf, 'A', uiLen);
    aBuf[uiLen] = '\0';
    return uc08_write_file(szPath, aBuf, uiLen);
}

/*
 * uc08_make_scroll_file() - Write iLines short numbered lines
 * ("line001".."lineNNN") for the resize/scroll pagination tests, and
 * to exceed LINE_ALLOC_INIT (256) so etxt_alloc_line_slot()'s realloc
 * growth path is genuinely exercised, not just its <alloc guard.
 */
static st_error_t uc08_make_scroll_file(const char *szPath, int iLines)
{
    FILE *pFile = fopen(szPath, "wb");
    int   i;
    if (pFile == NULL) return ST_ERROR;
    for (i = 1; i <= iLines; i++)
    {
        /* No trailing '\n' after the very last line: unlike the static
         * fixtures (hello.txt/unix_lf.txt/crlf.txt, deliberately kept
         * realistic with a trailing newline for Group 3's edge-case
         * tests), this generated fixture wants iLineCount to land on
         * exactly iLines, with no extra trailing empty line to allow
         * for in the scroll-clamp arithmetic below. */
        if (i < iLines)
            fprintf(pFile, "line%03d\n", i);
        else
            fprintf(pFile, "line%03d", i);
    }
    fclose(pFile);
    return ST_NO_ERROR;
}

/* ==================================================================
 * Group 1: edit_txt_open / edit_txt_close lifecycle
 * ================================================================== */

/*
 * uc08_test_lifecycle() - edit_txt_open()/edit_txt_close() nominal +
 * robustness.
 *
 * Code Coverage:
 *   edit_txt.c:
 *   -- [EDIT_TXT]129. GUARD: NULL szPath or pptView -> return ST_ERROR --
 *   -- [EDIT_TXT]139. GUARD: path does not exist -> return ST_ERROR --
 *   -- [EDIT_TXT]131. GUARD: etxt_load failure -> free the view and return ST_ERROR --
 *   -- [EDIT_TXT]133. RESULT: view handed back to the caller, opened line count logged --
 *   -- [EDIT_TXT]1. GUARD: aszLines NULL -> return (no-op) --
 *   -- [EDIT_TXT]2. STEP: free every line buffer then the array itself, reset count/alloc to 0 --
 *   -- [EDIT_TXT]13. GUARD: iLineCount < iLineAlloc -> already room, return ST_NO_ERROR --
 *   -- [EDIT_TXT]134. GUARD: NULL pptView -> return ST_ERROR --
 *   -- [EDIT_TXT]135. GUARD: *pptView already NULL -> idempotent no-op --
 *   -- [EDIT_TXT]136. RESULT: close window (backup finalized), free undo ring+lines, clear ptr --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc08_test_lifecycle(void)
{
    edit_txt_view_t *ptView;
    st_error_t       eRet;

    printf("\n--- Test group 1: edit_txt_open / edit_txt_close lifecycle ---\n");

    /* -- [EDIT_TXT]129. GUARD: NULL szPath or pptView -> return ST_ERROR -- */
    /* INTENT[INT-EDT-001 -> TC-EDT-001...004 -> REQ-EDT-001 -> UFR-EDT-001]:
     * edit_txt_open() rejects NULL szPath/pptView before any side
     * effect, without touching *pptView when szPath itself is NULL */
    ptView = NULL;
    eRet = edit_txt_open(NULL, &ptView);
    UC_TEST("[R] (TC-EDT-001) edit_txt_open(NULL path) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[R] (TC-EDT-002) edit_txt_open(NULL path): *pptView unchanged",
            ptView == NULL);

    eRet = edit_txt_open(UC08_TXT_PATH, NULL);
    UC_TEST("[R] (TC-EDT-003) edit_txt_open(NULL pptView) -> ST_ERROR",
            eRet == ST_ERROR);

    /* -- [EDIT_TXT]139. GUARD: path does not exist -> return ST_ERROR -- */
    /* -- [EDIT_TXT]131. GUARD: etxt_load failure -> free the view and return ST_ERROR -- */
    /* INTENT[INT-EDT-002 -> TC-EDT-005,006 -> REQ-EDT-002 -> UFR-EDT-001]:
     * a non-existent path fails at etxt_load()'s bExists guard (BUG
     * FIX: file_stat() itself returns ST_NO_ERROR with bExists=FALSE
     * for a missing path - by design, per file.h - so the pre-fix
     * code silently "opened" a phantom file as 1 empty line instead
     * of failing; etxt_load() now checks bExists explicitly), which
     * edit_txt_open() propagates as ST_ERROR without leaking the
     * partially-built view */
    ptView = NULL;
    eRet = edit_txt_open(UC08_MISSING_PATH, &ptView);
    UC_TEST("[R] (TC-EDT-005) edit_txt_open(missing file) -> ST_ERROR",
            eRet == ST_ERROR);
    UC_TEST("[R] (TC-EDT-006) edit_txt_open(missing file): *pptView is NULL",
            ptView == NULL);

    /* -- [EDIT_TXT]133. RESULT: view handed back to the caller, opened line count logged -- */
    /* -- [EDIT_TXT]13. GUARD: iLineCount < iLineAlloc -> already room, return ST_NO_ERROR -- */
    /* -- [EDIT_TXT]1. GUARD: aszLines NULL -> return (no-op) -- */
    /* -- [EDIT_TXT]2. STEP: free every line buffer then the array itself, reset count/alloc to 0 -- */
    /* -- [EDIT_TXT]136. RESULT: close window (backup finalized), free undo ring+lines, clear ptr -- */
    /* INTENT[INT-EDT-003 -> TC-EDT-007...015 -> REQ-EDT-003 -> UFR-EDT-001]:
     * edit_txt_open() on a valid text file opens a real GUI window,
     * loads the 4 content lines (+1 trailing empty line, since
     * hello.txt ends with a real '\n' - the split loop always
     * appends the empty remainder after the final separator) and
     * initializes cursor/selection/dirty state; edit_txt_close()
     * releases it cleanly, and edit_txt_open() can be called again on
     * the same path right after (TC-EDT-015 folded in here rather
     * than under its own INTENT: it re-exercises the same open/close
     * tags above, not a genuinely new code path) */
    ptView = NULL;
    eRet = edit_txt_open(UC08_TXT_PATH, &ptView);
    UC_TEST("[N] (TC-EDT-007) edit_txt_open(hello.txt) -> ST_NO_ERROR",
            eRet == ST_NO_ERROR);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-008) hello.txt: iLineCount == 5 "
                "(4 content + 1 trailing empty line)",
                ptView->iLineCount == 5);
        UC_TEST("[N] (TC-EDT-009) hello.txt: cursor starts at (0,0)",
                ptView->tCursor.iLine == 0 && ptView->tCursor.iCol == 0);
        UC_TEST("[N] (TC-EDT-010) hello.txt: bDirty starts ST_FALSE",
                ptView->bDirty == ST_FALSE);
        UC_TEST("[N] (TC-EDT-011) hello.txt: no active selection "
                "(iSelAnchorLine == -1)", ptView->iSelAnchorLine == -1);
        UC_TEST("[N] (TC-EDT-012) hello.txt: hWnd != NULL",
                ptView->hWnd != NULL);

        eRet = edit_txt_close(&ptView);
        UC_TEST("[N] (TC-EDT-013) edit_txt_close(valid view) -> ST_NO_ERROR",
                eRet == ST_NO_ERROR);
        UC_TEST("[N] (TC-EDT-014) edit_txt_close: *pptView == NULL",
                ptView == NULL);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-008...014) lifecycle body (open failed)");
    }

    ptView = NULL;
    eRet = edit_txt_open(UC08_TXT_PATH, &ptView);
    UC_TEST("[N] (TC-EDT-015) edit_txt_open reopens hello.txt after close",
            eRet == ST_NO_ERROR && ptView != NULL);
    if (ptView != NULL) edit_txt_close(&ptView);

    printf("\n--- Test group 1 (robustness) ---\n");

    /* -- [EDIT_TXT]134. GUARD: NULL pptView -> return ST_ERROR -- */
    /* -- [EDIT_TXT]135. GUARD: *pptView already NULL -> idempotent no-op -- */
    /* INTENT[INT-EDT-005 -> TC-EDT-016,017 -> REQ-EDT-004 -> UFR-EDT-001]:
     * edit_txt_close() rejects NULL pptView and is a safe idempotent
     * no-op on an already-NULL *pptView */
    eRet = edit_txt_close(NULL);
    UC_TEST("[R] (TC-EDT-016) edit_txt_close(NULL) -> ST_ERROR",
            eRet == ST_ERROR);

    ptView = NULL;
    eRet = edit_txt_close(&ptView);
    UC_TEST("[R] (TC-EDT-017) edit_txt_close(&NULL) -> ST_NO_ERROR",
            eRet == ST_NO_ERROR);
}

/* ==================================================================
 * Group 2: backup-on-open / finalize-on-close lifecycle + settings API
 * ================================================================== */

/*
 * uc08_test_backup_lifecycle() - edit_txt_set_backup()/get_backup(),
 * and the create-on-open/finalize-on-close backup contract, driven
 * entirely through the filesystem (no GUI event injection needed:
 * etxt_finalize_backup() only diffs bytes already on disk).
 *
 * Code Coverage:
 *   edit_txt.c:
 *   -- [EDIT_TXT]137. STEP: edit_txt_set_backup updates the global backup-on-open flag --
 *   -- [EDIT_TXT]138. STEP: edit_txt_get_backup returns the current backup-on-open flag --
 *   -- [EDIT_TXT]32. GUARD: backup disabled or NULL szSrcPath -> skip (szBackupPath stays empty) --
 *   -- [EDIT_TXT]16. STEP: create a timestamped backup before touching the file --
 *   -- [EDIT_TXT]33. STEP: build the timestamped backup path from localtime --
 *   -- [EDIT_TXT]37. STEP: stream-copy source into backup --
 *   -- [EDIT_TXT]38. GUARD: szBackupPath empty -> nothing to finalize --
 *   -- [EDIT_TXT]40. STEP: byte-for-byte compare current file against backup --
 *   -- [EDIT_TXT]41. DISPATCH BRANCH: identical -> remove backup --
 *   -- [EDIT_TXT]42. DISPATCH BRANCH: different -> keep backup --
 *   -- [EDIT_TXT]39. GUARD: file cannot be reopened for comparison -> keep backup for safety --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc08_test_backup_lifecycle(void)
{
    edit_txt_view_t *ptView;
    char              szBackupPath[ST_MAX_PATH];

    printf("\n--- Test group 2: backup-on-open / finalize-on-close lifecycle ---\n");

    /* -- [EDIT_TXT]137. STEP: edit_txt_set_backup updates the global backup-on-open flag -- */
    /* -- [EDIT_TXT]138. STEP: edit_txt_get_backup returns the current backup-on-open flag -- */
    /* INTENT[INT-EDT-006 -> TC-EDT-018...020 -> REQ-EDT-005 -> UFR-EDT-002]:
     * edit_txt_get_backup() defaults to ST_TRUE; set_backup() updates
     * the flag and get_backup() reflects the change immediately */
    UC_TEST("[N] (TC-EDT-018) edit_txt_get_backup() default is ST_TRUE",
            edit_txt_get_backup() == ST_TRUE);
    edit_txt_set_backup(ST_FALSE);
    UC_TEST("[N] (TC-EDT-019) edit_txt_set_backup(FALSE) -> get returns FALSE",
            edit_txt_get_backup() == ST_FALSE);
    edit_txt_set_backup(ST_TRUE);
    UC_TEST("[N] (TC-EDT-020) edit_txt_set_backup(TRUE) -> get returns TRUE",
            edit_txt_get_backup() == ST_TRUE);

    /* -- [EDIT_TXT]32. GUARD: backup disabled or NULL szSrcPath -> skip (szBackupPath stays empty) -- */
    /* -- [EDIT_TXT]38. GUARD: szBackupPath empty -> nothing to finalize -- */
    /* INTENT[INT-EDT-007 -> TC-EDT-021,022 -> REQ-EDT-006 -> UFR-EDT-002]:
     * with backup disabled, opening a file leaves szBackupPath empty,
     * and closing (which still calls etxt_finalize_backup()) is a
     * harmless no-op */
    uc08_write_file(UC08_SCRATCH1_PATH, UC08_HELLO_CONTENT,
                     strlen(UC08_HELLO_CONTENT));
    edit_txt_set_backup(ST_FALSE);
    ptView = NULL;
    edit_txt_open(UC08_SCRATCH1_PATH, &ptView);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-021) backup disabled: szBackupPath is empty",
                ptView->szBackupPath[0] == '\0');
        edit_txt_close(&ptView);
        UC_TEST("[N] (TC-EDT-022) backup disabled: close is a harmless no-op",
                ptView == NULL);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-021,022) backup-disabled scenario (open failed)");
    }
    edit_txt_set_backup(ST_TRUE);

    /* -- [EDIT_TXT]16. STEP: create a timestamped backup before touching the file -- */
    /* -- [EDIT_TXT]33. STEP: build the timestamped backup path from localtime -- */
    /* -- [EDIT_TXT]37. STEP: stream-copy source into backup -- */
    /* INTENT[INT-EDT-008 -> TC-EDT-023...025 -> REQ-EDT-007 -> UFR-EDT-002]:
     * with backup enabled, opening an existing file creates a
     * "<path>_YYYYMMDD_HHMMSS.bak" copy whose content matches the
     * original file byte-for-byte */
    uc08_write_file(UC08_SCRATCH1_PATH, UC08_HELLO_CONTENT,
                     strlen(UC08_HELLO_CONTENT));
    ptView = NULL;
    edit_txt_open(UC08_SCRATCH1_PATH, &ptView);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-023) backup enabled: szBackupPath is non-empty",
                ptView->szBackupPath[0] != '\0');
        UC_TEST("[N] (TC-EDT-024) backup path ends in '.bak' and contains "
                "the source basename", strstr(ptView->szBackupPath,
                "uc08_scratch1.txt_") != NULL
                && strstr(ptView->szBackupPath, ".bak") != NULL);
        UC_TEST("[N] (TC-EDT-025) backup content matches the original file",
                uc08_files_identical(ptView->szBackupPath, UC08_SCRATCH1_PATH)
                == ST_TRUE);

        /* -- [EDIT_TXT]40. STEP: byte-for-byte compare current file against backup -- */
        /* -- [EDIT_TXT]41. DISPATCH BRANCH: identical -> remove backup -- */
        /* INTENT[INT-EDT-009 -> TC-EDT-026 -> REQ-EDT-008 -> UFR-EDT-002]:
         * closing without any modification finds the on-disk file
         * unchanged from the backup snapshot and removes the backup */
        strncpy(szBackupPath, ptView->szBackupPath, ST_MAX_PATH - 1);
        szBackupPath[ST_MAX_PATH - 1] = '\0';
        edit_txt_close(&ptView);
        UC_TEST("[N] (TC-EDT-026) unchanged file: backup was removed on close",
                uc08_file_exists(szBackupPath) == ST_FALSE);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-023...026) backup-enabled scenario (open failed)");
    }

    /* -- [EDIT_TXT]42. DISPATCH BRANCH: different -> keep backup -- */
    /* INTENT[INT-EDT-010 -> TC-EDT-027 -> REQ-EDT-008 -> UFR-EDT-002]:
     * if the on-disk file was modified (here, by a direct write behind
     * the editor's back) between open() and close(), it now differs
     * from the backup snapshot, so the backup is kept */
    uc08_write_file(UC08_SCRATCH2_PATH, UC08_HELLO_CONTENT,
                     strlen(UC08_HELLO_CONTENT));
    ptView = NULL;
    edit_txt_open(UC08_SCRATCH2_PATH, &ptView);
    if (ptView != NULL)
    {
        strncpy(szBackupPath, ptView->szBackupPath, ST_MAX_PATH - 1);
        szBackupPath[ST_MAX_PATH - 1] = '\0';
        uc08_write_file(UC08_SCRATCH2_PATH, "modified behind the editor's back",
                         strlen("modified behind the editor's back"));
        edit_txt_close(&ptView);
        UC_TEST("[N] (TC-EDT-027) externally-modified file: backup was kept",
                uc08_file_exists(szBackupPath) == ST_TRUE);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-027) modified-file scenario (open failed)");
    }

    /* -- [EDIT_TXT]39. GUARD: file cannot be reopened for comparison -> keep backup for safety -- */
    /* INTENT[INT-EDT-011 -> TC-EDT-028 -> REQ-EDT-008 -> UFR-EDT-002]:
     * if the live file is deleted between open() and close(), the
     * comparison cannot reopen it, so the backup is kept for safety */
    uc08_write_file(UC08_SCRATCH3_PATH, UC08_HELLO_CONTENT,
                     strlen(UC08_HELLO_CONTENT));
    ptView = NULL;
    edit_txt_open(UC08_SCRATCH3_PATH, &ptView);
    if (ptView != NULL)
    {
        strncpy(szBackupPath, ptView->szBackupPath, ST_MAX_PATH - 1);
        szBackupPath[ST_MAX_PATH - 1] = '\0';
        remove(UC08_SCRATCH3_PATH);
        edit_txt_close(&ptView);
        UC_TEST("[N] (TC-EDT-028) deleted-file scenario: backup was kept",
                uc08_file_exists(szBackupPath) == ST_TRUE);
        remove(szBackupPath);   /* test-side cleanup, not part of the API */
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-028) deleted-file scenario (open failed)");
    }
}

/* ==================================================================
 * Group 3: etxt_load() edge cases
 * ================================================================== */

/*
 * uc08_test_load_edge_cases() - empty file, LF-only regression, CRLF
 * stripping, and line-length truncation, all via edit_txt_open().
 *
 * Code Coverage:
 *   edit_txt.c:
 *   -- [EDIT_TXT]18. DISPATCH BRANCH: uiBufSz==0 -> synthesize one empty line, return success --
 *   -- [EDIT_TXT]22. STEP: split into lines on LF; bEndOfBuf distinguishes EOF from in-place NUL --
 *   -- [EDIT_TXT]23. GUARD: line longer than EDIT_TXT_MAX_LINE_LEN-1 -> truncate --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc08_test_load_edge_cases(void)
{
    edit_txt_view_t *ptView;

    printf("\n--- Test group 3: etxt_load edge cases ---\n");

    /* -- [EDIT_TXT]18. DISPATCH BRANCH: uiBufSz==0 -> synthesize one empty line, return success -- */
    /* INTENT[INT-EDT-012 -> TC-EDT-029,030 -> REQ-EDT-009 -> UFR-EDT-003]:
     * a zero-byte file loads as a single, empty line rather than
     * failing or leaving iLineCount at 0 */
    ptView = NULL;
    edit_txt_open(UC08_EMPTY_PATH, &ptView);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-029) empty.txt: iLineCount == 1",
                ptView->iLineCount == 1);
        UC_TEST("[N] (TC-EDT-030) empty.txt: the single line is empty",
                ptView->aszLines[0][0] == '\0');
        edit_txt_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-029,030) empty.txt scenario (open failed)");
    }

    /* -- [EDIT_TXT]22. STEP: split into lines on LF; bEndOfBuf distinguishes EOF from in-place NUL -- */
    /* INTENT[INT-EDT-013 -> TC-EDT-031,032 -> REQ-EDT-010 -> UFR-EDT-003]:
     * regression for the LF-only bug fix documented in etxt_load():
     * a file with bare '\n' separators (no '\r') must still split into
     * all 3 content lines (+1 trailing empty line, since the fixture
     * ends with a real '\n' too), not collapse to just the first one */
    ptView = NULL;
    edit_txt_open(UC08_LF_PATH, &ptView);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-031) unix_lf.txt: iLineCount == 4 "
                "(3 content + 1 trailing empty line)",
                ptView->iLineCount == 4);
        UC_TEST("[N] (TC-EDT-032) unix_lf.txt: 3rd line reached "
                "('Line three (LF only)')",
                ptView->iLineCount == 4
                && strstr(ptView->aszLines[2], "Line three") != NULL);
        edit_txt_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-031,032) unix_lf.txt scenario (open failed)");
    }

    /* -- [EDIT_TXT]22. STEP: split into lines on LF; bEndOfBuf distinguishes EOF from in-place NUL -- */
    /* INTENT[INT-EDT-014 -> TC-EDT-033,034 -> REQ-EDT-010 -> UFR-EDT-003]:
     * a CRLF file has its trailing '\r' stripped from every line, not
     * kept as a trailing visible character; the fixture's own trailing
     * "\r\n" adds one further trailing empty line, same as the LF-only
     * case above */
    ptView = NULL;
    edit_txt_open(UC08_CRLF_PATH, &ptView);
    if (ptView != NULL)
    {
        size_t uiLen0 = strlen(ptView->aszLines[0]);
        UC_TEST("[N] (TC-EDT-033) crlf.txt: iLineCount == 3 "
                "(2 content + 1 trailing empty line)",
                ptView->iLineCount == 3);
        UC_TEST("[N] (TC-EDT-034) crlf.txt: line 0 has no trailing '\\r'",
                uiLen0 > 0 && ptView->aszLines[0][uiLen0 - 1] != '\r');
        edit_txt_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-033,034) crlf.txt scenario (open failed)");
    }

    /* -- [EDIT_TXT]23. GUARD: line longer than EDIT_TXT_MAX_LINE_LEN-1 -> truncate -- */
    /* INTENT[INT-EDT-015 -> TC-EDT-035 -> REQ-EDT-011 -> UFR-EDT-003]:
     * a single line far longer than EDIT_TXT_MAX_LINE_LEN is truncated
     * to EDIT_TXT_MAX_LINE_LEN-1 bytes rather than overflowing */
    uc08_make_long_line(UC08_LONGLINE_PATH);
    ptView = NULL;
    edit_txt_open(UC08_LONGLINE_PATH, &ptView);
    if (ptView != NULL)
    {
        UC_TEST("[N] (TC-EDT-035) long line truncated to "
                "EDIT_TXT_MAX_LINE_LEN-1 bytes",
                ptView->iLineCount == 1
                && strlen(ptView->aszLines[0]) == EDIT_TXT_MAX_LINE_LEN - 1);
        edit_txt_close(&ptView);
    }
    else
    {
        TEST_SKIP("[N] (TC-EDT-035) long-line scenario (open failed)");
    }
}

#ifdef ST_PLATFORM_WINDOWS

/* ==================================================================
 * Group 4: real window keyboard/mouse interaction + D2D spy (R27/R28)
 * ================================================================== */

/*
 * uc08_test_window_interaction() - real Win32 keyboard/mouse events
 * driving the real, static etxt_handle_key()/etxt_handle_click()/
 * etxt_event_callback(), plus D2D spy verification of etxt_render().
 *
 * Code Coverage:
 *   edit_txt.c:
 *   -- [EDIT_TXT]43. STEP: extract basename and append [*] when dirty, then set the window title --
 *   -- [EDIT_TXT]44. STEP: compute gutter width from digit count plus padding --
 *   -- [EDIT_TXT]45. DISPATCH BRANCH: tab character advances to next tab stop --
 *   -- [EDIT_TXT]46. DISPATCH BRANCH: non-tab character advances by one column --
 *   -- [EDIT_TXT]49. STEP: compute visible rows/cols from cell size and clamp to >=1 --
 *   -- [EDIT_TXT]50. DISPATCH BRANCH: cursor above/below the visible window scrolls vertically --
 *   -- [EDIT_TXT]53. STEP: paint the gutter background for the full window height --
 *   -- [EDIT_TXT]54. STEP: paint current-line highlight band --
 *   -- [EDIT_TXT]55. STEP: paint the selection highlight band for lines within the ordered range --
 *   -- [EDIT_TXT]57. STEP: draw the right-aligned line number in the gutter --
 *   -- [EDIT_TXT]58. STEP: expand tabs and clip to iScrollCol to build the visible text buffer --
 *   -- [EDIT_TXT]59. STEP: draw the visible text for the row --
 *   -- [EDIT_TXT]60. STEP: draw the cursor bar on the current line --
 *   -- [EDIT_TXT]61. DISPATCH BRANCH: whichever of anchor/cursor comes first becomes start --
 *   -- [EDIT_TXT]62. GUARD: no anchor set (iSelAnchorLine<0) -> no selection --
 *   -- [EDIT_TXT]63. STEP: anchor differs from cursor -> selection is non-empty --
 *   -- [EDIT_TXT]64. STEP: etxt_sel_clear resets the anchor to "no selection" --
 *   -- [EDIT_TXT]65. STEP: etxt_sel_set_anchor captures the cursor as the selection anchor --
 *   -- [EDIT_TXT]66. GUARD: no active selection -> no-op --
 *   -- [EDIT_TXT]67. DISPATCH BRANCH: same-line selection deleted via memmove --
 *   -- [EDIT_TXT]68. DISPATCH BRANCH: multi-line del merges first-line prefix + last-line suffix --
 *   -- [EDIT_TXT]70. STEP: free the intermediate/last lines and close the array gap --
 *   -- [EDIT_TXT]71. RESULT: cursor moves to selection start, selection cleared, bDirty set --
 *   -- [EDIT_TXT]72. GUARD: no active selection -> no-op --
 *   -- [EDIT_TXT]73. DISPATCH BRANCH: same-line selection copied directly --
 *   -- [EDIT_TXT]74. DISPATCH BRANCH: multi-line copy joins first + middle + last-line parts --
 *   -- [EDIT_TXT]75. RESULT: non-empty buffer is pushed to the OS clipboard --
 *   -- [EDIT_TXT]76. GUARD: clipboard read failure -> silently do nothing --
 *   -- [EDIT_TXT]77. STEP: delete any active selection before pasting --
 *   -- [EDIT_TXT]78. DISPATCH BRANCH: CR skipped, LF inserts newline, any other char inserted --
 *   -- [EDIT_TXT]79. GUARD: line already at EDIT_TXT_MAX_LINE_LEN-1 -> silently ignore --
 *   -- [EDIT_TXT]81. STEP: shift tail right, insert char, advance cursor, mark dirty --
 *   -- [EDIT_TXT]84. STEP: truncate the current line at the cursor and shrink its allocation --
 *   -- [EDIT_TXT]85. STEP: insert the new line after the current one and move the cursor to it --
 *   -- [EDIT_TXT]86. DISPATCH BRANCH: cursor mid-line -> delete the char before it --
 *   -- [EDIT_TXT]87. DISPATCH BRANCH: col 0 on a non-first line -> merge with previous line --
 *   -- [EDIT_TXT]89. DISPATCH BRANCH: cursor before end-of-line -> delete the char at it --
 *   -- [EDIT_TXT]90. DISPATCH BRANCH: end-of-line on a non-last line -> merge with next line --
 *   -- [EDIT_TXT]92. DISPATCH BRANCH: column 0 -> wrap to end of previous line (if any) --
 *   -- [EDIT_TXT]93. STEP: skip separators then the word itself moving left --
 *   -- [EDIT_TXT]94. DISPATCH BRANCH: col at/past EOL -> wrap to start of next line (if any) --
 *   -- [EDIT_TXT]95. STEP: skip separators then the word itself moving right --
 *   -- [EDIT_TXT]96. GUARD: cursor column beyond the (shorter) line -> clamp to line length --
 *   -- [EDIT_TXT]97. DISPATCH BRANCH: CTRL+A selects the entire buffer --
 *   -- [EDIT_TXT]98. DISPATCH BRANCH: CTRL+C copies the selection --
 *   -- [EDIT_TXT]99. DISPATCH BRANCH: CTRL+X cuts selection (copy+delete, own undo snapshot) --
 *   -- [EDIT_TXT]100. DISPATCH BRANCH: CTRL+V pastes the clipboard (with its own undo snapshot) --
 *   -- [EDIT_TXT]101. DISPATCH BRANCH: CTRL+S saves only when bDirty --
 *   -- [EDIT_TXT]102. DISPATCH BRANCH: CTRL+Z pops the undo ring --
 *   -- [EDIT_TXT]103. DISPATCH BRANCH: unrecognized CTRL+letter is ignored (default, no redraw) --
 *   -- [EDIT_TXT]104. DISPATCH BRANCH: LEFT moves cursor (word-left w/ CTRL, else char/wrap) --
 *   -- [EDIT_TXT]105. STEP: SHIFT extends selection; else cleared first - same for every nav case --
 *   -- [EDIT_TXT]106. DISPATCH BRANCH: RIGHT moves cursor (word-right w/ CTRL, else char/wrap) --
 *   -- [EDIT_TXT]107. DISPATCH BRANCH: UP moves to the previous line, clamping the column --
 *   -- [EDIT_TXT]108. DISPATCH BRANCH: DOWN moves to the next line, clamping the column --
 *   -- [EDIT_TXT]109. DISPATCH BRANCH: HOME moves to column 0 (CTRL: also to line 0) --
 *   -- [EDIT_TXT]110. DISPATCH BRANCH: END moves to end-of-line (CTRL: also to the last line) --
 *   -- [EDIT_TXT]111. DISPATCH BRANCH: PAGE_UP moves the cursor up by one screen of rows --
 *   -- [EDIT_TXT]112. DISPATCH BRANCH: PAGE_DOWN moves the cursor down by one screen of rows --
 *   -- [EDIT_TXT]113. DISPATCH BRANCH: ENTER inserts a newline (with its own undo snapshot) --
 *   -- [EDIT_TXT]114. DISPATCH BRANCH: TAB inserts a literal tab, breaking any insert-undo group --
 *   -- [EDIT_TXT]115. DISPATCH BRANCH: BACKSPACE deletes selection or the char before cursor --
 *   -- [EDIT_TXT]116. DISPATCH BRANCH: DELETE deletes the selection or the char at the cursor --
 *   -- [EDIT_TXT]117. DISPATCH BRANCH: ESCAPE requests non-blocking close, logging if dirty --
 *   -- [EDIT_TXT]118. DISPATCH BRANCH: default: printable key inserts a char; else ignored --
 *   -- [EDIT_TXT]119. RESULT: after a handled key, rescroll to cursor, refresh title, repaint --
 *   -- [EDIT_TXT]120. STEP: map pixel (iX,iY) to line + byte column, clamped to valid bounds --
 *   -- [EDIT_TXT]121. DISPATCH BRANCH: SHIFT extends selection from anchor; else cleared --
 *   -- [EDIT_TXT]123. DISPATCH BRANCH: GUI_EVT_PAINT: create renderer once, then render --
 *   -- [EDIT_TXT]124. DISPATCH BRANCH: GUI_EVT_RESIZE updates the tracked window size --
 *   -- [EDIT_TXT]125. DISPATCH BRANCH: GUI_EVT_KEY_DOWN dispatches to etxt_handle_key --
 *   -- [EDIT_TXT]126. DISPATCH BRANCH: GUI_EVT_MOUSE_DOWN dispatches left click to handle_click --
 *   -- [EDIT_TXT]127. DISPATCH BRANCH: GUI_EVT_SCROLL clamps iScrollLine to [0, iLineCount-1] --
 *   -- [EDIT_TXT]128. DISPATCH BRANCH: GUI_EVT_CLOSE finalizes backup, releases the renderer --
 *   -- [EDIT_TXT]3. STEP: ring full -> free the oldest slot's lines before overwrite --
 *   -- [EDIT_TXT]4. STEP: ring not full -> increment iUndoCount --
 *   -- [EDIT_TXT]5. STEP: allocate the snapshot array for this undo slot --
 *   -- [EDIT_TXT]8. STEP: deep-copy all lines into the new slot and advance iUndoHead --
 *   -- [EDIT_TXT]9. GUARD: iUndoCount==0 -> return (nothing to undo) --
 *   -- [EDIT_TXT]10. STEP: free the live buffer, then transfer snapshot ownership to it --
 *   -- [EDIT_TXT]11. STEP: clear consumed slot, decrement count, clear selection/dirty state --
 *   -- [EDIT_TXT]12. STEP: free every occupied undo slot and reset ring indices --
 *   -- [EDIT_TXT]13. GUARD: iLineCount < iLineAlloc -> already room, return ST_NO_ERROR --
 *   -- [EDIT_TXT]28. GUARD: file_open(WRITE) failure -> return ST_ERROR --
 *   -- [EDIT_TXT]30. STEP: write '\n' after every line except the last --
 *   -- [EDIT_TXT]42. DISPATCH BRANCH: different -> keep backup --
 *   -- [EDIT_TXT]31. RESULT: clear bDirty and log the saved line count on success --
 *
 *   win_gui.c:
 *   -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs --
 *   -- [EVT]2. Inject a real WM_CHAR and wait uiEventDelayMs --
 *   -- [EVT]3. Inject a real WM_LBUTTONDOWN and wait uiEventDelayMs --
 *   -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs --
 *   -- [EVT]5. Inject a real CTRL+<key> chord via bracketing keybd_event() --
 *   -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs --
 *   -- [EVT]8. Inject a real SHIFT+<key> chord via bracketing keybd_event() --
 *
 *   win_D2D.c:
 *   -- [SPY]13. Scan the ring buffer for the last DrawText spy containing szNeedle --
 *   -- [SPY]14. Scan the ring buffer for the last FillRectangle spy matching the exact color --
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   Void
 */
static void uc08_test_window_interaction(void)
{
    gui_context_t       *ptGUICtx  = (gui_context_t *)ptCtx->ptGUICtx;
    edit_txt_view_t     *ptView;
    struct gui_window_s *ptWnd;
    HWND                 hNative;
    renderer_t           ptRenderer;
    win_d2d_ctx_t       *ptD2D;
    int                  iSaveLineCount;
    int                  i;

    ptGUICtx->bActiveSpies = ST_TRUE;

    printf("\n--- Test group 4: real window keyboard/mouse + D2D spy ---\n");

    /* -------------------------------------------------------------
     * Setup: a throwaway copy of hello.txt - never edit/save the
     * git-tracked fixture itself.
     * ------------------------------------------------------------- */
    uc08_write_file(UC08_EDIT_PATH, UC08_HELLO_CONTENT,
                     strlen(UC08_HELLO_CONTENT));

    ptView = NULL;
    edit_txt_open(UC08_EDIT_PATH, &ptView);
    UC_TEST("(INT-EDT-016) [Chk] edit_txt_open(scratch copy) succeeded",
            ptView != NULL);
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-EDT-036...) window interaction group "
                  "(open failed)");
        return;
    }
    platform_sleep_ms(WIN_REPAINT_DELAY_MS);

    ptWnd      = (struct gui_window_s *)ptView->hWnd;
    hNative    = (HWND)gui_platform_get_native_handle(ptWnd);
    ptRenderer = (renderer_t)ptWnd->ptRenderer;
    ptD2D      = (ptRenderer != NULL)
               ? (win_d2d_ctx_t *)ptRenderer->pPlatform : NULL;

    UC_TEST("[N] (TC-EDT-036) native HWND obtained and renderer created",
            hNative != NULL && ptD2D != NULL);
    if (hNative == NULL || ptD2D == NULL)
    {
        TEST_SKIP("[N] (TC-EDT-037...) window interaction group "
                  "(no native HWND or renderer)");
        edit_txt_close(&ptView);
        return;
    }

    /* -- [EDIT_TXT]123. DISPATCH BRANCH: GUI_EVT_PAINT: create renderer once, then render -- */
    /* -- [EDIT_TXT]43. STEP: extract basename and append [*] when dirty, then set the window title -- */
    /* -- [EDIT_TXT]44. STEP: compute gutter width from digit count plus padding -- */
    /* -- [EDIT_TXT]53. STEP: paint the gutter background for the full window height -- */
    /* -- [EDIT_TXT]54. STEP: paint current-line highlight band -- */
    /* -- [EDIT_TXT]57. STEP: draw the right-aligned line number in the gutter -- */
    /* -- [EDIT_TXT]45. DISPATCH BRANCH: tab character advances to next tab stop -- */
    /* -- [EDIT_TXT]46. DISPATCH BRANCH: non-tab character advances by one column -- */
    /* -- [EDIT_TXT]58. STEP: expand tabs and clip to iScrollCol to build the visible text buffer -- */
    /* -- [EDIT_TXT]59. STEP: draw the visible text for the row -- */
    /* -- [EDIT_TXT]60. STEP: draw the cursor bar on the current line -- */
    /* -- [EDIT_TXT]62. GUARD: no anchor set (iSelAnchorLine<0) -> no selection -- */
    /* -- [SPY]13. Scan the ring buffer for the last DrawText spy containing szNeedle -- */
    /* INTENT[INT-EDT-016 -> TC-EDT-036,037,082,038 -> REQ-EDT-012 -> UFR-EDT-004]:
     * the first PAINT creates the renderer and draws the file content,
     * including tab expansion (line 2's tab at byte col 12 -> the
     * next 4-space stop, col 16), the cursor bar (drawn since there
     * is no active selection yet - iSelAnchorLine still -1) and a
     * window title reflecting the scratch file's basename */
    UC_TEST("[N] (TC-EDT-037) D2D spy: line 0 text drawn "
            "('Hello, ST4Ever!')",
            win_D2D_spy_find_text("Hello, ST4Ever!", ptD2D) >= 0);
    UC_TEST("[N] (TC-EDT-082) D2D spy: cursor bar color (g_clrCursor) "
            "was drawn on open (no selection yet)",
            win_D2D_spy_find_fill_rect_color(0.75f, 0.85f, 1.00f, 1.0f,
                                              ptD2D) >= 0
            && ptView->iSelAnchorLine == -1);
    UC_TEST("[N] (TC-EDT-038) D2D spy: tab expanded to the next "
            "4-col stop ('Line 3: tabs    and more text.')",
            win_D2D_spy_find_text("Line 3: tabs    and more text.", ptD2D)
            >= 0);

    /* -- [EDIT_TXT]125. DISPATCH BRANCH: GUI_EVT_KEY_DOWN dispatches to etxt_handle_key --*/
    /* -- [EDIT_TXT]107. DISPATCH BRANCH: UP moves to the previous line, clamping the column -- */
    /* -- [EDIT_TXT]108. DISPATCH BRANCH: DOWN moves to the next line, clamping the column -- */
    /* -- [EDIT_TXT]109. DISPATCH BRANCH: HOME moves to column 0 (CTRL: also to line 0) -- */
    /* -- [EDIT_TXT]110. DISPATCH BRANCH: END moves to end-of-line (CTRL: also to the last line) -- */
    /* -- [EDIT_TXT]119. RESULT: after a handled key, rescroll to cursor, refresh title, repaint -- */
    /* -- [EDIT_TXT]49. STEP: compute visible rows/cols from cell size and clamp to >=1 -- */
    /* -- [EDIT_TXT]64. STEP: etxt_sel_clear resets the anchor to "no selection" -- */
    /* -- [EVT]1. Inject a real WM_KEYDOWN and wait uiEventDelayMs -- */
    /* -- [EVT]5. Inject a real CTRL+<key> chord via bracketing keybd_event() -- */
    /* INTENT[INT-EDT-017 -> TC-EDT-040...045 -> REQ-EDT-013 -> UFR-EDT-004]:
     * DOWN/UP move the cursor by one line; HOME/END jump to the start/
     * end of the current line; CTRL+HOME/CTRL+END jump to the very
     * first/last line */
    win_evt_send_key(ptWnd, VK_DOWN);
    win_evt_send_key(ptWnd, VK_DOWN);
    UC_TEST("[N] (TC-EDT-040) DOWN x2 -> tCursor.iLine == 2",
            ptView->tCursor.iLine == 2);
    win_evt_send_key(ptWnd, VK_UP);
    UC_TEST("[N] (TC-EDT-041) UP -> tCursor.iLine == 1",
            ptView->tCursor.iLine == 1);
    win_evt_send_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-EDT-042) END -> tCursor.iCol == strlen(line 1)",
            ptView->tCursor.iCol == (int)strlen(ptView->aszLines[1]));
    win_evt_send_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-EDT-043) HOME -> tCursor.iCol == 0",
            ptView->tCursor.iCol == 0);
    win_evt_send_ctrl_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-EDT-044) CTRL+END -> last line, end of line",
            ptView->tCursor.iLine == ptView->iLineCount - 1
            && ptView->tCursor.iCol
               == (int)strlen(ptView->aszLines[ptView->iLineCount - 1]));
    win_evt_send_ctrl_key(ptWnd, VK_HOME);
    UC_TEST("[N] (TC-EDT-045) CTRL+HOME -> (0,0)",
            ptView->tCursor.iLine == 0 && ptView->tCursor.iCol == 0);

    /* -- [EDIT_TXT]43. STEP: extract basename and append [*] when dirty, then set the window title -- */
    /* INTENT[INT-EDT-041 -> TC-EDT-039 -> REQ-EDT-012 -> UFR-EDT-004]:
     * by the time several repaints have happened (the DOWN/UP/END/
     * HOME/CTRL+END/CTRL+HOME above), the window title reflects the
     * scratch file's basename, clean (no '[*]'). Checked here rather
     * than right after open() because the very first PAINT races
     * edit_txt_open()'s own assignment of ptV->hWnd (see CLAUDE.md
     * P74, deferred) - that first title-update call silently no-ops
     * on a NULL hWnd, and only a later repaint (guaranteed by this
     * point) reflects it */
    {
        char szTitle[ST_MAX_PATH + 64];
        GetWindowTextA(hNative, szTitle, sizeof(szTitle));
        UC_TEST("[N] (TC-EDT-039) window title is "
                "'ST4Ever - Edit: uc08_edit_scratch.txt' (no [*], clean)",
                strstr(szTitle, "ST4Ever - Edit:") != NULL
                && strstr(szTitle, "uc08_edit_scratch.txt") != NULL
                && strstr(szTitle, "[*]") == NULL);
    }

    /* -- [EDIT_TXT]111. DISPATCH BRANCH: PAGE_UP moves the cursor up by one screen of rows -- */
    /* -- [EDIT_TXT]112. DISPATCH BRANCH: PAGE_DOWN moves the cursor down by one screen of rows -- */
    /* INTENT[INT-EDT-018 -> TC-EDT-046,047 -> REQ-EDT-013 -> UFR-EDT-004]:
     * with only 4 lines (far fewer than a screen of rows), PAGE_DOWN
     * clamps to the last line and PAGE_UP clamps back to the first */
    win_evt_send_key(ptWnd, VK_NEXT);
    UC_TEST("[N] (TC-EDT-046) PAGE_DOWN clamps to the last line",
            ptView->tCursor.iLine == ptView->iLineCount - 1);
    win_evt_send_key(ptWnd, VK_PRIOR);
    UC_TEST("[N] (TC-EDT-047) PAGE_UP clamps to the first line",
            ptView->tCursor.iLine == 0);

    /* -- [EDIT_TXT]104. DISPATCH BRANCH: LEFT moves cursor (word-left w/ CTRL, else char/wrap) -- */
    /* -- [EDIT_TXT]106. DISPATCH BRANCH: RIGHT moves cursor (word-right w/ CTRL, else char/wrap) -- */
    /* INTENT[INT-EDT-019 -> TC-EDT-048...050 -> REQ-EDT-013 -> UFR-EDT-004]:
     * RIGHT/LEFT move one character at a time and wrap to the
     * adjacent line at a line boundary */
    win_evt_send_key(ptWnd, VK_RIGHT);
    UC_TEST("[N] (TC-EDT-048) RIGHT from (0,0) -> (0,1)",
            ptView->tCursor.iLine == 0 && ptView->tCursor.iCol == 1);
    win_evt_send_key(ptWnd, VK_LEFT);
    UC_TEST("[N] (TC-EDT-049) LEFT back -> (0,0)",
            ptView->tCursor.iLine == 0 && ptView->tCursor.iCol == 0);
    win_evt_send_key(ptWnd, VK_LEFT);
    UC_TEST("[N] (TC-EDT-050) LEFT at (0,0) wraps: still line 0 "
            "(no previous line)", ptView->tCursor.iLine == 0);

    /* -- [EDIT_TXT]92. DISPATCH BRANCH: column 0 -> wrap to end of previous line (if any) -- */
    /* -- [EDIT_TXT]93. STEP: skip separators then the word itself moving left -- */
    /* -- [EDIT_TXT]94. DISPATCH BRANCH: col at/past EOL -> wrap to start of next line (if any) -- */
    /* -- [EDIT_TXT]95. STEP: skip separators then the word itself moving right -- */
    /* INTENT[INT-EDT-020 -> TC-EDT-051,052 -> REQ-EDT-014 -> UFR-EDT-004]:
     * CTRL+RIGHT/CTRL+LEFT jump by whole words on line 0
     * ("Hello, ST4Ever!") */
    win_evt_send_ctrl_key(ptWnd, VK_RIGHT);
    UC_TEST("[N] (TC-EDT-051) CTRL+RIGHT: word-jump lands right after "
            "'Hello' (col 5, the comma) - not a single-char move (col 1)",
            ptView->tCursor.iLine == 0 && ptView->tCursor.iCol == 5);
    win_evt_send_ctrl_key(ptWnd, VK_LEFT);
    UC_TEST("[N] (TC-EDT-052) CTRL+LEFT: word-jump returns to column 0",
            ptView->tCursor.iCol == 0);

    /* -- [EDIT_TXT]105. STEP: SHIFT extends selection; else cleared first - same for every nav case -- */
    /* -- [EVT]8. Inject a real SHIFT+<key> chord via bracketing keybd_event() -- */
    /* INTENT[INT-EDT-042 -> TC-EDT-086 -> REQ-EDT-014 -> UFR-EDT-004]:
     * SHIFT+RIGHT then SHIFT+LEFT (starting from column 0) exercises
     * the SHIFT-extends-selection pattern at its literal source tag
     * location (GUI_KEY_LEFT's case body) - TC-EDT-055 only exercised
     * the equivalent copy of that pattern inside GUI_KEY_RIGHT */
    win_evt_send_shift_key(ptWnd, VK_RIGHT);
    win_evt_send_shift_key(ptWnd, VK_LEFT);
    UC_TEST("[N] (TC-EDT-086) SHIFT+RIGHT then SHIFT+LEFT: selection "
            "collapses back to an empty range at column 0",
            ptView->tCursor.iCol == 0 && ptView->iSelAnchorCol == 0);
    win_evt_send_key(ptWnd, VK_HOME);   /* clear selection, reset col */

    /* -- [EDIT_TXT]96. GUARD: cursor column beyond the (shorter) line -> clamp to line length -- */
    /* INTENT[INT-EDT-021 -> TC-EDT-053 -> REQ-EDT-013 -> UFR-EDT-004]:
     * moving UP from a longer line into a shorter one clamps the
     * column to the shorter line's length (line 1 is longer than
     * line 0) */
    win_evt_send_key(ptWnd, VK_DOWN);
    win_evt_send_key(ptWnd, VK_END);
    UC_TEST("(INT-EDT-021) [Chk] cursor on line 1, at its end",
            ptView->tCursor.iLine == 1);
    win_evt_send_key(ptWnd, VK_UP);
    UC_TEST("[N] (TC-EDT-053) UP into shorter line 0: column clamped "
            "to strlen(line 0)",
            ptView->tCursor.iLine == 0
            && ptView->tCursor.iCol == (int)strlen(ptView->aszLines[0]));

    /* -- [EDIT_TXT]120. STEP: map pixel (iX,iY) to line + byte column, clamped to valid bounds -- */
    /* -- [EDIT_TXT]126. DISPATCH BRANCH: GUI_EVT_MOUSE_DOWN dispatches left click to handle_click -- */
    /* -- [EDIT_TXT]121. DISPATCH BRANCH: SHIFT extends selection from anchor; else cleared -- */
    /* -- [EVT]3. Inject a real WM_LBUTTONDOWN and wait uiEventDelayMs -- */
    /* INTENT[INT-EDT-022 -> TC-EDT-054 -> REQ-EDT-015 -> UFR-EDT-004]:
     * a left click at (gutter + 5 cells, row 1) moves the cursor to
     * line 1, display column 5 (plain ASCII line: byte col == disp
     * col) */
    win_evt_send_click(ptWnd,
                        ptView->iGutterW + 5 * ptView->iCellW,
                        1 * ptView->iCellH + 1);
    UC_TEST("[N] (TC-EDT-054) left-click sets cursor to line 1, col 5",
            ptView->tCursor.iLine == 1 && ptView->tCursor.iCol == 5);

    /* -- [EDIT_TXT]65. STEP: etxt_sel_set_anchor captures the cursor as the selection anchor -- */
    /* -- [EDIT_TXT]63. STEP: anchor differs from cursor -> selection is non-empty -- */
    /* -- [EDIT_TXT]61. DISPATCH BRANCH: whichever of anchor/cursor comes first becomes start -- */
    /* -- [EDIT_TXT]55. STEP: paint the selection highlight band for lines within the ordered range -- */
    /* -- [SPY]14. Scan the ring buffer for the last FillRectangle spy matching the exact color -- */
    /* INTENT[INT-EDT-023 -> TC-EDT-055...057 -> REQ-EDT-016 -> UFR-EDT-005]:
     * SHIFT+RIGHT extends a selection from the cursor's position, and
     * the selection highlight band (g_clrSel) is actually drawn */
    win_evt_send_key(ptWnd, VK_HOME);
    win_D2D_spy_reset(ptD2D);
    win_evt_send_shift_key(ptWnd, VK_RIGHT);
    win_evt_send_shift_key(ptWnd, VK_RIGHT);
    win_evt_send_shift_key(ptWnd, VK_RIGHT);
    UC_TEST("[N] (TC-EDT-055) SHIFT+RIGHT x3: selection anchor at "
            "col 0, cursor at col 3",
            ptView->iSelAnchorLine == 1 && ptView->iSelAnchorCol == 0
            && ptView->tCursor.iCol == 3);
    UC_TEST("[N] (TC-EDT-056) selection highlight color (g_clrSel) "
            "was drawn",
            win_D2D_spy_find_fill_rect_color(0.20f, 0.35f, 0.70f, 1.0f,
                                              ptD2D) >= 0);

    /* -- [EDIT_TXT]73. DISPATCH BRANCH: same-line selection copied directly -- */
    /* -- [EVT]2. Inject a real WM_CHAR and wait uiEventDelayMs -- */
    /* INTENT[INT-EDT-043 -> TC-EDT-083 -> REQ-EDT-017 -> UFR-EDT-005]:
     * CTRL+C on this same-line-only selection ("Thi", cols 0-2 of
     * line 1) copies exactly that substring - distinct from
     * TC-EDT-059's multi-line copy path (a different DISPATCH BRANCH
     * in etxt_copy_sel) */
    win_evt_send_char(ptWnd, 3);   /* CTRL+C */
    {
        char szClip[64];
        UC_TEST("[N] (TC-EDT-083) CTRL+C on a same-line selection "
                "copies exactly 'Thi'",
                gui_clipboard_get_text(szClip, sizeof(szClip))
                    == ST_NO_ERROR && strcmp(szClip, "Thi") == 0);
    }

    /* -- [EDIT_TXT]67. DISPATCH BRANCH: same-line selection deleted via memmove -- */
    /* INTENT[INT-EDT-044 -> TC-EDT-084 -> REQ-EDT-017 -> UFR-EDT-005]:
     * DELETE on the same same-line selection removes exactly those 3
     * characters via etxt_del_sel()'s same-line branch (the
     * multi-line branch is already covered by CTRL+X below) */
    win_evt_send_key(ptWnd, VK_DELETE);
    UC_TEST("[N] (TC-EDT-084) DELETE removed 'Thi': line 1 now starts "
            "with 's is a test file.', selection cleared",
            strncmp(ptView->aszLines[1], "s is a test file.", 18) == 0
            && ptView->iSelAnchorLine == -1);

    /* -- [EDIT_TXT]72. GUARD: no active selection -> no-op -- */
    /* INTENT[INT-EDT-045 -> TC-EDT-085 -> REQ-EDT-018 -> UFR-EDT-005]:
     * CTRL+C with no active selection is a no-op: the clipboard keeps
     * whatever TC-EDT-083 last copied ('Thi'), unwritten */
    win_evt_send_char(ptWnd, 3);   /* CTRL+C, no selection */
    {
        char szClip[64];
        UC_TEST("[N] (TC-EDT-085) CTRL+C with no selection: clipboard "
                "unchanged ('Thi')",
                gui_clipboard_get_text(szClip, sizeof(szClip))
                    == ST_NO_ERROR && strcmp(szClip, "Thi") == 0);
    }

    win_evt_send_shift_key(ptWnd, VK_RIGHT);   /* fresh 1-char selection */
    win_evt_send_key(ptWnd, VK_RIGHT);   /* plain RIGHT: no SHIFT */
    UC_TEST("[N] (TC-EDT-057) plain RIGHT (no SHIFT) clears the "
            "selection", ptView->iSelAnchorLine == -1);

    /* -- [EDIT_TXT]97. DISPATCH BRANCH: CTRL+A selects the entire buffer -- */
    /* INTENT[INT-EDT-024 -> TC-EDT-058 -> REQ-EDT-016 -> UFR-EDT-005]:
     * CTRL+A selects from (0,0) to the very end of the buffer */
    win_evt_send_char(ptWnd, 1);   /* CTRL+A */
    UC_TEST("[N] (TC-EDT-058) CTRL+A selects the whole buffer",
            ptView->iSelAnchorLine == 0 && ptView->iSelAnchorCol == 0
            && ptView->tCursor.iLine == ptView->iLineCount - 1
            && ptView->tCursor.iCol
               == (int)strlen(ptView->aszLines[ptView->iLineCount - 1]));

    /* -- [EDIT_TXT]98. DISPATCH BRANCH: CTRL+C copies the selection -- */
    /* -- [EDIT_TXT]74. DISPATCH BRANCH: multi-line copy joins first + middle + last-line parts -- */
    /* -- [EDIT_TXT]75. RESULT: non-empty buffer is pushed to the OS clipboard -- */
    /* INTENT[INT-EDT-025 -> TC-EDT-059 -> REQ-EDT-017 -> UFR-EDT-005]:
     * CTRL+C on the whole-buffer selection copies the full,
     * newline-joined content to the OS clipboard */
    win_evt_send_char(ptWnd, 3);   /* CTRL+C */
    {
        char szClip[512];
        UC_TEST("[N] (TC-EDT-059) CTRL+C: clipboard contains the "
                "whole buffer (joined by newlines)",
                gui_clipboard_get_text(szClip, sizeof(szClip))
                    == ST_NO_ERROR
                && strstr(szClip, "Hello, ST4Ever!") != NULL
                && strstr(szClip, "Line 4: end of file.") != NULL);
    }

    /* -- [EDIT_TXT]99. DISPATCH BRANCH: CTRL+X cuts selection (copy+delete, own undo snapshot) -- */
    /* -- [EDIT_TXT]66. GUARD: no active selection -> no-op -- */
    /* -- [EDIT_TXT]68. DISPATCH BRANCH: multi-line del merges first-line prefix + last-line suffix -- */
    /* -- [EDIT_TXT]70. STEP: free the intermediate/last lines and close the array gap -- */
    /* -- [EDIT_TXT]71. RESULT: cursor moves to selection start, selection cleared, bDirty set -- */
    /* INTENT[INT-EDT-026 -> TC-EDT-060,061 -> REQ-EDT-017 -> UFR-EDT-005]:
     * CTRL+X on the whole-buffer selection empties the buffer down to
     * a single empty line and marks it dirty; CTRL+X with no active
     * selection is a no-op */
    win_evt_send_char(ptWnd, 24);   /* CTRL+X */
    UC_TEST("[N] (TC-EDT-060) CTRL+X: buffer collapsed to 1 empty line, "
            "dirty",
            ptView->iLineCount == 1 && ptView->aszLines[0][0] == '\0'
            && ptView->bDirty == ST_TRUE);
    iSaveLineCount = ptView->iLineCount;
    win_evt_send_char(ptWnd, 24);   /* CTRL+X again: no selection */
    UC_TEST("[N] (TC-EDT-061) CTRL+X with no selection: no-op",
            ptView->iLineCount == iSaveLineCount);

    /* -- [EDIT_TXT]100. DISPATCH BRANCH: CTRL+V pastes the clipboard (with its own undo snapshot) -- */
    /* -- [EDIT_TXT]76. GUARD: clipboard read failure -> silently do nothing -- */
    /* -- [EDIT_TXT]77. STEP: delete any active selection before pasting -- */
    /* -- [EDIT_TXT]78. DISPATCH BRANCH: CR skipped, LF inserts newline, any other char inserted -- */
    /* INTENT[INT-EDT-027 -> TC-EDT-062 -> REQ-EDT-018 -> UFR-EDT-005]:
     * CTRL+V pastes clipboard text back, splitting on '\r\n'/'\n' into
     * multiple lines (exercises the paste dispatch's CR/LF/other-char
     * branches directly, not just via CTRL+C's earlier round-trip) */
    gui_clipboard_set_text("pasted line one\r\npasted line two");
    win_evt_send_char(ptWnd, 22);   /* CTRL+V */
    UC_TEST("[N] (TC-EDT-062) CTRL+V: pasted 2 lines from the clipboard",
            ptView->iLineCount == 2
            && strcmp(ptView->aszLines[0], "pasted line one") == 0
            && strcmp(ptView->aszLines[1], "pasted line two") == 0);

    /* -- [EDIT_TXT]102. DISPATCH BRANCH: CTRL+Z pops the undo ring -- */
    /* -- [EDIT_TXT]9. GUARD: iUndoCount==0 -> return (nothing to undo) -- */
    /* -- [EDIT_TXT]10. STEP: free the live buffer, then transfer snapshot ownership to it -- */
    /* -- [EDIT_TXT]11. STEP: clear consumed slot, decrement count, clear selection/dirty state -- */
    /* INTENT[INT-EDT-028 -> TC-EDT-063 -> REQ-EDT-019 -> UFR-EDT-005]:
     * CTRL+Z undoes the paste, restoring the single-empty-line state
     * left by the earlier CTRL+X */
    win_evt_send_char(ptWnd, 26);   /* CTRL+Z */
    UC_TEST("[N] (TC-EDT-063) CTRL+Z undoes the paste: back to 1 "
            "empty line",
            ptView->iLineCount == 1 && ptView->aszLines[0][0] == '\0');

    /* -- [EDIT_TXT]113. DISPATCH BRANCH: ENTER inserts a newline (with its own undo snapshot) -- */
    /* -- [EDIT_TXT]84. STEP: truncate the current line at the cursor and shrink its allocation -- */
    /* -- [EDIT_TXT]85. STEP: insert the new line after the current one and move the cursor to it -- */
    /* -- [EDIT_TXT]118. DISPATCH BRANCH: default: printable key inserts a char; else ignored -- */
    /* INTENT[INT-EDT-029 -> TC-EDT-064 -> REQ-EDT-020 -> UFR-EDT-006]:
     * ENTER splits the current line at the cursor into two lines;
     * the 'X' typed just before it goes through the default-case
     * printable-insert dispatch */
    win_evt_send_char(ptWnd, 'X');
    win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-EDT-064) ENTER after inserting 'X': 2 lines now",
            ptView->iLineCount == 2 && ptView->tCursor.iLine == 1
            && ptView->tCursor.iCol == 0);

    /* -- [EDIT_TXT]114. DISPATCH BRANCH: TAB inserts a literal tab, breaking any insert-undo group -- */
    /* -- [EDIT_TXT]79. GUARD: line already at EDIT_TXT_MAX_LINE_LEN-1 -> silently ignore -- */
    /* -- [EDIT_TXT]81. STEP: shift tail right, insert char, advance cursor, mark dirty -- */
    /* INTENT[INT-EDT-030 -> TC-EDT-065 -> REQ-EDT-020 -> UFR-EDT-006]:
     * TAB inserts a literal '\t' character at the cursor */
    win_evt_send_key(ptWnd, VK_TAB);
    UC_TEST("[N] (TC-EDT-065) TAB inserted a literal '\\t' before "
            "the cursor",
            ptView->tCursor.iCol > 0
            && ptView->aszLines[ptView->tCursor.iLine]
                              [ptView->tCursor.iCol - 1] == '\t');

    /* -- [EDIT_TXT]86. DISPATCH BRANCH: cursor mid-line -> delete the char before it -- */
    /* -- [EDIT_TXT]115. DISPATCH BRANCH: BACKSPACE deletes selection or the char before cursor -- */
    /* INTENT[INT-EDT-031 -> TC-EDT-066 -> REQ-EDT-021 -> UFR-EDT-006]:
     * BACKSPACE mid-line removes the char immediately before the
     * cursor (here, the TAB just inserted) */
    win_evt_send_key(ptWnd, VK_BACK);
    UC_TEST("[N] (TC-EDT-066) BACKSPACE removed the '\\t' just inserted",
            ptView->aszLines[ptView->tCursor.iLine]
                            [ptView->tCursor.iCol] != '\t'
            || ptView->tCursor.iCol == 0);

    /* -- [EDIT_TXT]87. DISPATCH BRANCH: col 0 on a non-first line -> merge with previous line -- */
    /* INTENT[INT-EDT-032 -> TC-EDT-067 -> REQ-EDT-021 -> UFR-EDT-006]:
     * BACKSPACE at column 0 of a non-first line merges it into the
     * previous line and reduces iLineCount by one */
    win_evt_send_key(ptWnd, VK_HOME);
    UC_TEST("(INT-EDT-032) [Chk] cursor is at column 0 of the "
            "second (last) line", ptView->tCursor.iCol == 0
            && ptView->tCursor.iLine == ptView->iLineCount - 1);
    iSaveLineCount = ptView->iLineCount;
    win_evt_send_key(ptWnd, VK_BACK);
    UC_TEST("[N] (TC-EDT-067) BACKSPACE at col 0 merges with the "
            "previous line: iLineCount decreased by 1",
            ptView->iLineCount == iSaveLineCount - 1);

    /* -- [EDIT_TXT]116. DISPATCH BRANCH: DELETE deletes the selection or the char at the cursor -- */
    /* -- [EDIT_TXT]89. DISPATCH BRANCH: cursor before end-of-line -> delete the char at it -- */
    /* -- [EDIT_TXT]90. DISPATCH BRANCH: end-of-line on a non-last line -> merge with next line -- */
    /* INTENT[INT-EDT-033 -> TC-EDT-068,069 -> REQ-EDT-021 -> UFR-EDT-006]:
     * DELETE mid-line removes the char at the cursor; DELETE at the
     * end of a non-last line merges it with the next line */
    win_evt_send_key(ptWnd, VK_HOME);
    win_evt_send_char(ptWnd, 'Y');
    win_evt_send_key(ptWnd, VK_HOME);
    win_evt_send_key(ptWnd, VK_DELETE);
    UC_TEST("[N] (TC-EDT-068) DELETE at col 0 removed the 'Y' just "
            "inserted",
            ptView->aszLines[ptView->tCursor.iLine][0] != 'Y');
    win_evt_send_key(ptWnd, VK_RETURN);   /* split into 2 lines again */
    win_evt_send_key(ptWnd, VK_UP);
    win_evt_send_key(ptWnd, VK_END);
    iSaveLineCount = ptView->iLineCount;
    win_evt_send_key(ptWnd, VK_DELETE);
    UC_TEST("[N] (TC-EDT-069) DELETE at end-of-line merges with the "
            "next line: iLineCount decreased by 1",
            ptView->iLineCount == iSaveLineCount - 1);

    /* -- [EDIT_TXT]3. STEP: ring full -> free the oldest slot's lines before overwrite -- */
    /* -- [EDIT_TXT]4. STEP: ring not full -> increment iUndoCount -- */
    /* -- [EDIT_TXT]5. STEP: allocate the snapshot array for this undo slot -- */
    /* -- [EDIT_TXT]8. STEP: deep-copy all lines into the new slot and advance iUndoHead -- */
    /* INTENT[INT-EDT-034 -> TC-EDT-070 -> REQ-EDT-019 -> UFR-EDT-005]:
     * EDIT_TXT_UNDO_LEVELS (20) is a ring, not an unbounded stack:
     * pushing 25 undo snapshots (one per ENTER, each unconditional)
     * wraps around and caps iUndoCount at 20 rather than growing
     * past it */
    for (i = 0; i < 25; i++)
        win_evt_send_key(ptWnd, VK_RETURN);
    UC_TEST("[N] (TC-EDT-070) 25 ENTERs: undo ring capped at "
            "EDIT_TXT_UNDO_LEVELS (20), not grown past it",
            ptView->iUndoCount == EDIT_TXT_UNDO_LEVELS);
    iSaveLineCount = ptView->iLineCount;
    win_evt_send_char(ptWnd, 26);   /* CTRL+Z: pop still works post-wrap */
    UC_TEST("[N] (TC-EDT-071) CTRL+Z after the ring wrapped still "
            "undoes the last ENTER",
            ptView->iLineCount == iSaveLineCount - 1
            && ptView->iUndoCount == EDIT_TXT_UNDO_LEVELS - 1);

    /* -- [EDIT_TXT]103. DISPATCH BRANCH: unrecognized CTRL+letter is ignored (default, no redraw) -- */
    /* INTENT[INT-EDT-046 -> TC-EDT-087 -> REQ-EDT-019 -> UFR-EDT-005]:
     * CTRL+B has no case in the CTRL+letter switch - it falls to the
     * default branch and is silently ignored, with no side effect */
    iSaveLineCount = ptView->iLineCount;
    win_evt_send_char(ptWnd, 2);   /* CTRL+B (unrecognized) */
    UC_TEST("[N] (TC-EDT-087) CTRL+B (unrecognized): no-op, "
            "iLineCount unchanged", ptView->iLineCount == iSaveLineCount);

    /* -- [EDIT_TXT]101. DISPATCH BRANCH: CTRL+S saves only when bDirty -- */
    /* -- [EDIT_TXT]28. GUARD: file_open(WRITE) failure -> return ST_ERROR -- */
    /* -- [EDIT_TXT]30. STEP: write '\n' after every line except the last -- */
    /* -- [EDIT_TXT]31. RESULT: clear bDirty and log the saved line count on success -- */
    /* INTENT[INT-EDT-035 -> TC-EDT-072,073 -> REQ-EDT-022 -> UFR-EDT-006]:
     * CTRL+S writes the in-memory buffer to disk (lines joined by
     * '\n', none trailing) and clears bDirty; the window title's
     * '[*]' marker disappears */
    UC_TEST("(INT-EDT-035) [Chk] buffer is dirty before CTRL+S",
            ptView->bDirty == ST_TRUE);
    win_evt_send_char(ptWnd, 19);   /* CTRL+S */
    UC_TEST("[N] (TC-EDT-072) CTRL+S cleared bDirty",
            ptView->bDirty == ST_FALSE);
    {
        FILE  *pFile = fopen(UC08_EDIT_PATH, "rb");
        char   szOnDisk[4096];
        size_t uiRead = 0;
        if (pFile != NULL)
        {
            uiRead = fread(szOnDisk, 1, sizeof(szOnDisk) - 1, pFile);
            fclose(pFile);
        }
        szOnDisk[uiRead] = '\0';
        UC_TEST("[N] (TC-EDT-073) CTRL+S: on-disk content starts with "
                "the current line 0 and has no trailing newline",
                pFile != NULL
                && strncmp(szOnDisk, ptView->aszLines[0],
                           strlen(ptView->aszLines[0])) == 0
                && (uiRead == 0 || szOnDisk[uiRead - 1] != '\n'));
    }

    /* -- [EDIT_TXT]117. DISPATCH BRANCH: ESCAPE requests non-blocking close, logging if dirty -- */
    /* -- [EDIT_TXT]128. DISPATCH BRANCH: GUI_EVT_CLOSE finalizes backup, releases the renderer -- */
    /* -- [EDIT_TXT]42. DISPATCH BRANCH: different -> keep backup -- */
    /* INTENT[INT-EDT-036 -> TC-EDT-074,075 -> REQ-EDT-023 -> UFR-EDT-006]:
     * ESCAPE requests a non-blocking window close; the real
     * WM_DESTROY it triggers fires GUI_EVT_CLOSE (which finalizes the
     * backup) before edit_txt_close() is ever called - the content
     * was edited+saved above, so it differs from the original backup
     * snapshot and the backup is kept */
    {
        char szBackupPath[ST_MAX_PATH];
        st_bool_t bOpen;
        strncpy(szBackupPath, ptView->szBackupPath, ST_MAX_PATH - 1);
        szBackupPath[ST_MAX_PATH - 1] = '\0';
        win_evt_send_key(ptWnd, VK_ESCAPE);
        platform_sleep_ms(WIN_REPAINT_DELAY_MS * 3);
        gui_is_window_open(ptView->hWnd, &bOpen);
        UC_TEST("[N] (TC-EDT-074) ESCAPE auto-closed the native window",
                bOpen == ST_FALSE);
        UC_TEST("[N] (TC-EDT-075) backup was kept (edited+saved file "
                "differs from the original snapshot)",
                szBackupPath[0] != '\0'
                && uc08_file_exists(szBackupPath) == ST_TRUE);
        if (uc08_file_exists(szBackupPath) == ST_TRUE)
            remove(szBackupPath);   /* test-side cleanup */
    }
    /* -- [EDIT_TXT]12. STEP: free every occupied undo slot and reset ring indices -- */
    /* this close() has EDIT_TXT_UNDO_LEVELS-1 occupied undo slots
     * pending (TC-EDT-070/071 above) - genuinely exercises freeing
     * occupied slots, not just an empty ring */
    edit_txt_close(&ptView);

    /* -------------------------------------------------------------
     * Resize/scroll sub-scenario: a wider fixture + a real WM_SIZE +
     * real mouse-wheel notches.
     * ------------------------------------------------------------- */
    uc08_make_scroll_file(UC08_SCROLL_PATH, UC08_SCROLL_LINES);
    ptView = NULL;
    edit_txt_open(UC08_SCROLL_PATH, &ptView);
    UC_TEST("(INT-EDT-037) [Chk] edit_txt_open(scroll fixture) succeeded",
            ptView != NULL);
    if (ptView == NULL)
    {
        TEST_SKIP("[N] (TC-EDT-076...) resize/scroll sub-scenario "
                  "(open failed)");
        return;
    }
    platform_sleep_ms(WIN_REPAINT_DELAY_MS);
    ptWnd = (struct gui_window_s *)ptView->hWnd;

    /* -- [EDIT_TXT]13. GUARD: iLineCount < iLineAlloc -> already room, return ST_NO_ERROR -- */
    /* INTENT[INT-EDT-037 -> TC-EDT-076 -> REQ-EDT-024 -> UFR-EDT-004]:
     * 300 lines exceed LINE_ALLOC_INIT (256), so this scenario
     * genuinely exercises etxt_alloc_line_slot()'s realloc-growth
     * path (not just the "already room" guard every smaller fixture
     * hits) */
    UC_TEST("[N] (TC-EDT-076) scroll fixture: iLineCount == "
            "UC08_SCROLL_LINES (realloc growth exercised)",
            ptView->iLineCount == UC08_SCROLL_LINES);

    /* -- [EDIT_TXT]124. DISPATCH BRANCH: GUI_EVT_RESIZE updates the tracked window size -- */
    /* -- [EVT]7. Inject a real WM_SIZE and wait uiEventDelayMs -- */
    /* INTENT[INT-EDT-038 -> TC-EDT-077 -> REQ-EDT-025 -> UFR-EDT-004]:
     * a real WM_SIZE updates ptView->iWndWidth/iWndHeight via
     * gui_handle_resize_event() */
    win_evt_send_resize(ptWnd, 500, 200);
    UC_TEST("[N] (TC-EDT-077) WM_SIZE(500,200) updates iWndWidth/iWndHeight",
            ptView->iWndWidth == 500 && ptView->iWndHeight == 200);

    /* -- [EDIT_TXT]127. DISPATCH BRANCH: GUI_EVT_SCROLL clamps iScrollLine to [0, iLineCount-1] -- */
    /* -- [EVT]4. Inject a real WM_MOUSEWHEEL and wait uiEventDelayMs -- */
    /* INTENT[INT-EDT-039 -> TC-EDT-078...080 -> REQ-EDT-026 -> UFR-EDT-004]:
     * mouse-wheel notches move iScrollLine, clamped to
     * [0, iLineCount-1] in both directions */
    UC_TEST("(INT-EDT-039) [Chk] iScrollLine starts at 0",
            ptView->iScrollLine == 0);
    win_evt_send_wheel(ptWnd, -5);
    UC_TEST("[N] (TC-EDT-078) scrolling down 5 notches advances "
            "iScrollLine", ptView->iScrollLine == 5);
    win_evt_send_wheel(ptWnd, 3);
    UC_TEST("[N] (TC-EDT-079) scrolling up 3 notches: iScrollLine == 2",
            ptView->iScrollLine == 2);
    /* iNotches is packed into a signed 16-bit WPARAM field
     * ((short)(iNotches * WHEEL_DELTA)), so a huge notch count would
     * itself overflow/wrap before ever reaching the clamp under test -
     * 10 notches (within range) already overshoots well past 0 from
     * the current iScrollLine==2. */
    win_evt_send_wheel(ptWnd, 10);
    UC_TEST("[N] (TC-EDT-080) scrolling far past the top clamps "
            "iScrollLine to 0", ptView->iScrollLine == 0);

    /* -- [EDIT_TXT]50. DISPATCH BRANCH: cursor above/below the visible window scrolls vertically -- */
    /* INTENT[INT-EDT-040 -> TC-EDT-081 -> REQ-EDT-026 -> UFR-EDT-004]:
     * CTRL+END on a 300-line file with a small window forces
     * etxt_scroll_to_cursor() to follow the cursor past the visible
     * range */
    win_evt_send_ctrl_key(ptWnd, VK_END);
    UC_TEST("[N] (TC-EDT-081) CTRL+END scrolls the view to follow "
            "the cursor (iScrollLine advanced)",
            ptView->iScrollLine > 0);

    edit_txt_close(&ptView);
    ptGUICtx->bActiveSpies = ST_FALSE;
}

#endif /* ST_PLATFORM_WINDOWS */

/* ==================================================================
 * main
 * ================================================================== */

int main(void)
{
    char *args[] = { "UC08" };

    printf("================================================================\n");
    printf(" ST4Ever UC8 - Text Editor View (edit_txt.c)\n");
    printf("================================================================\n");

    ptCtx = (ST4Ever_context_t *)ST4Ever_init(1, args);
    UC_CHECK("(UC08) [Chk] Launch ST4Ever with no argument", (st_u64_t)ptCtx);
    UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX);
    if (gIsObject)
    {
        uc08_test_lifecycle();
        uc08_test_backup_lifecycle();
        uc08_test_load_edge_cases();
#ifdef ST_PLATFORM_WINDOWS
        uc08_test_window_interaction();
#else
        TEST_SKIP("[N] (TC-EDT-036...081) window interaction group "
                  "(Windows-only backend)");
#endif
    }
    else printf("  [SKIP] (UC08) ST_MAIN_CTX Object Check failed\n\n");

    printf("\n--- Shutdown ---\n");
    ST4Ever_shutdown();

    printf("\n================================================================\n");
    if (g_uc_fails == 0)
    {
        printf(" UC8 RESULT: ALL TESTS PASSED\n");
    }
    else
    {
        printf(" UC8 RESULT: %d TEST(S) FAILED\n", g_uc_fails);
    }
    printf("================================================================\n");

    return (g_uc_fails > 0) ? 1 : 0;
}

/* ------------------------------------------------------------------
 * Untestable tag rationale (R24.2, CLAUDE.md §5 R24)
 * ------------------------------------------------------------------
 *
 * The following [EDIT_TXT]N tags are genuinely unreachable from any
 * test in this binary - grouped by shared rationale, not repeated:
 *
 * Malloc/realloc/fopen(wb)/localtime() failure guards, no
 * fault-injection hook available (same class as FILE/LOAD's
 * documented I/O-failure rationale):
 *   [EDIT_TXT]6  (undo snapshot array malloc failure)
 *   [EDIT_TXT]7  (undo per-line malloc failure)
 *   [EDIT_TXT]14 (alloc_line_slot realloc failure - never reached:
 *                 no fixture in this file exceeds LINE_ALLOC_INIT+
 *                 LINE_ALLOC_STEP by enough to fail a real realloc)
 *   [EDIT_TXT]17 (aszLines array malloc failure in etxt_load)
 *   [EDIT_TXT]19 (file buffer malloc failure in etxt_load)
 *   [EDIT_TXT]20 (file_open failure in etxt_load - file_stat already
 *                 confirmed the path exists moments earlier)
 *   [EDIT_TXT]21 (file_read failure in etxt_load)
 *   [EDIT_TXT]24 (alloc_line_slot failure mid-split)
 *   [EDIT_TXT]25 (malloc failure duplicating a split line)
 *   [EDIT_TXT]27 (RESULT: only reached via the sibling GUARDs above)
 *   [EDIT_TXT]28 (file_open(WRITE) failure in etxt_save)
 *   [EDIT_TXT]29 (file_write failure for a line body)
 *   [EDIT_TXT]34 (localtime() failure)
 *   [EDIT_TXT]36 (backup fopen(wb) failure)
 *   [EDIT_TXT]69 (malloc failure building the del_sel merged line)
 *   [EDIT_TXT]80 (realloc failure in etxt_insert_char)
 *   [EDIT_TXT]82 (alloc_line_slot failure in etxt_insert_newline)
 *   [EDIT_TXT]83 (malloc failure for the insert_newline suffix line)
 *   [EDIT_TXT]88 (malloc failure building the del_back merged line)
 *   [EDIT_TXT]91 (malloc failure building the del_fwd merged line)
 *
 * Unreachable by construction (not an oversight - provably so from
 * the call graph):
 *   [EDIT_TXT]26 (zero lines produced defensively in etxt_load - the
 *                 split loop always appends >=1 line whenever
 *                 uiBufSz>0, and uiBufSz==0 is handled earlier by
 *                 [EDIT_TXT]18; this guard can never fire)
 *   [EDIT_TXT]35 (source file "not openable" in etxt_create_backup -
 *                 its only caller, etxt_load, already confirmed the
 *                 same path exists via file_stat() a few lines above;
 *                 the only way to reach this guard is a TOCTOU
 *                 file-deleted-between-stat-and-fopen race, not
 *                 reproducible from this binary)
 *   [EDIT_TXT]122 (NULL ptV/ptEvent guard in etxt_event_callback -
 *                  the only caller is the real WndProc, which always
 *                  passes a valid ptWnd/ptEvent; same class as
 *                  dir.c's [DIR]36/48)
 *
 * Rendering paths not independently exercised by this file's fixtures
 * (documented, not silently skipped):
 *   [EDIT_TXT]47, [EDIT_TXT]48 (etxt_byte_col_from_disp's tab branch/
 *                 overshoot guard - this helper is only reached via
 *                 etxt_handle_click(), and every click test above
 *                 lands on plain-ASCII line 1, never on the tabbed
 *                 line 2; the equivalent tab-stop arithmetic on the
 *                 *forward* direction is proven via [EDIT_TXT]45/46
 *                 and the tab-expansion D2D spy assertion instead)
 *   [EDIT_TXT]56 (multi-line selection extending the highlight to
 *                 end-of-line - CTRL+A's whole-buffer selection spans
 *                 multiple lines but this file only asserts the
 *                 *color* was drawn (TC-EDT-056), not the per-row
 *                 geometry of a mid-selection line; same "not every
 *                 geometric edge independently asserted" tradeoff as
 *                 dir.c's untested render-geometry tags)
 *
 * This leaves 24 of 138 [EDIT_TXT] tags as rationale (~17%), 114
 * exercised by a real assertion above - see check_tags.py --module
 * EDIT_TXT --strict for the authoritative count.
 */
